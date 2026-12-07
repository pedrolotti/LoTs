#!/usr/bin/env python3
"""LoTs bridge: serial (ESP32 receiver) -> InfluxDB, with CSV backup.

Usage: python bridge.py [SERIAL_PORT]
  Linux:   python bridge.py /dev/ttyUSB0
  Windows: python bridge.py COM3

The receiver prints one JSON per packet:
  {"node":1,"seq":42,"raw":1523,"rssi":-87}
Lines starting with '#' are debug output and are ignored.
"""
import csv
import json
import sys
import time
from collections import deque
from datetime import datetime, timezone
from pathlib import Path

# ---- Configuration ----
PORT = sys.argv[1] if len(sys.argv) > 1 else "/dev/ttyUSB0"
BAUD = 9600
INFLUX_URL = "http://localhost:8086"
MEASUREMENT = "soil_moisture"
FIELD_MOISTURE = "moisture_gravimetric"  # was "ug"; keep "ug" if Grafana still uses it
CSV_DIR = Path(__file__).resolve().parent / "data"
MAX_PENDING = 5000  # readings kept in memory while InfluxDB is unreachable

# Gravimetric calibration (lab, SEN0308 + ESP32, soil used in the test)
# gravimetric moisture (%) = CAL_A + CAL_B * ADC
CAL_A = 24.8542
CAL_B = -0.00796363
ADC_MIN_VALID = 611     # lowest ADC value used in the fit
ADC_MAX_VALID = 2313    # highest ADC value used in the fit
ADC_OUT_OF_RANGE = 200  # below this the signal collapsed in the tests (> ~21.5 %)

# Quality flags stored with each reading
QUALITY_OK = 0            # inside the calibrated range
QUALITY_EXTRAPOLATED = 1  # outside the fitted range, value is an extrapolation
QUALITY_OUT_OF_RANGE = 2  # signal too low, no conversion
QUALITY_LABELS = {
    QUALITY_OK: "ok",
    QUALITY_EXTRAPOLATED: "extrapolated",
    QUALITY_OUT_OF_RANGE: "out of range",
}


def load_env():
    """Reads docker/.env without extra libraries."""
    env = {}
    env_file = Path(__file__).resolve().parent.parent / "docker" / ".env"
    for line in env_file.read_text().splitlines():
        line = line.strip()
        if line and not line.startswith("#") and "=" in line:
            key, value = line.split("=", 1)
            env[key] = value
    return env


def raw_to_moisture(raw):
    """Converts a raw ADC value to gravimetric moisture (%).

    Returns (moisture, quality). moisture is None when out of range.
    """
    if raw < ADC_OUT_OF_RANGE:
        return None, QUALITY_OUT_OF_RANGE

    moisture = max(0.0, CAL_A + CAL_B * raw)
    if ADC_MIN_VALID <= raw <= ADC_MAX_VALID:
        quality = QUALITY_OK
    else:
        quality = QUALITY_EXTRAPOLATED
    return moisture, quality


class PacketTracker:
    """Counts received/lost packets per node from the sequence number.

    - A gap in seq (seq > last + 1) counts as lost packets.
    - seq <= last means the transmitter rebooted (counter restarted at 0):
      the session restarts, nothing is counted as lost.
    Limitation: packets lost at the very beginning of a session or after the
    last received one cannot be detected, so the delivery rate is slightly
    optimistic.
    """

    def __init__(self):
        self.nodes = {}

    def update(self, node, seq):
        """Returns (lost_now, received, lost_total, delivery_pct, reboot)."""
        st = self.nodes.get(node)
        reboot = False
        lost_now = 0

        if st is None:
            st = {"last": seq, "received": 1, "lost": 0}
            self.nodes[node] = st
        elif seq > st["last"]:
            lost_now = seq - st["last"] - 1
            st["lost"] += lost_now
            st["received"] += 1
            st["last"] = seq
        else:
            reboot = True
            st["last"] = seq
            st["received"] += 1

        total = st["received"] + st["lost"]
        delivery = 100.0 * st["received"] / total
        return lost_now, st["received"], st["lost"], delivery, reboot


class CsvBackup:
    """Appends every reading to data/readings_YYYY-MM-DD.csv."""

    HEADER = ["time_utc", "node", "seq", "raw", "rssi", "moisture", "quality", "lost_now"]

    def __init__(self, directory):
        self.directory = Path(directory)
        self.directory.mkdir(parents=True, exist_ok=True)

    def write(self, ts, node, seq, raw, rssi, moisture, quality, lost_now):
        path = self.directory / f"readings_{ts:%Y-%m-%d}.csv"
        new_file = not path.exists()
        with path.open("a", newline="") as f:
            w = csv.writer(f)
            if new_file:
                w.writerow(self.HEADER)
            w.writerow([
                ts.isoformat(timespec="seconds"), node, seq, raw,
                "" if rssi is None else rssi,
                "" if moisture is None else f"{moisture:.2f}",
                quality, lost_now,
            ])


def main():
    import serial
    from influxdb_client import InfluxDBClient, Point, WritePrecision
    from influxdb_client.client.write_api import SYNCHRONOUS

    env = load_env()
    client = InfluxDBClient(
        url=INFLUX_URL, token=env["INFLUX_TOKEN"], org=env["INFLUX_ORG"]
    )
    write_api = client.write_api(write_options=SYNCHRONOUS)
    bucket = env["INFLUX_BUCKET"]

    tracker = PacketTracker()
    backup = CsvBackup(CSV_DIR)
    pending = deque(maxlen=MAX_PENDING)

    def flush_pending():
        """Tries to send everything in the buffer; keeps it if InfluxDB is down."""
        if not pending:
            return
        try:
            write_api.write(bucket=bucket, record=list(pending))
            pending.clear()
        except Exception as e:  # network down, InfluxDB restarting, etc.
            print(f"InfluxDB write failed ({e}); {len(pending)} reading(s) buffered")

    while True:
        try:
            print(f"Opening {PORT}...")
            with serial.Serial(PORT, BAUD, timeout=2) as ser:
                while True:
                    line = ser.readline().decode("utf-8", errors="ignore").strip()
                    if not line.startswith("{"):
                        if line:
                            print("ignored:", line)
                        continue

                    try:
                        data = json.loads(line)
                        node = int(data["node"])
                        seq = int(data["seq"])
                        raw = int(data["raw"])
                        rssi = int(data["rssi"]) if "rssi" in data else None
                    except (ValueError, KeyError, TypeError):
                        print("invalid JSON:", line)
                        continue

                    ts = datetime.now(timezone.utc)
                    moisture, quality = raw_to_moisture(raw)
                    lost_now, received, lost, delivery, reboot = tracker.update(node, seq)

                    point = (
                        Point(MEASUREMENT)
                        .tag("node_id", str(node))
                        .field("raw", raw)
                        .field("quality", quality)
                        .field("seq", seq)
                        .field("lost_now", lost_now)          # packets missed just before this one
                        .field("received_total", received)    # since the bridge started
                        .field("lost_total", lost)
                        .field("delivery_rate", delivery)     # % since the bridge started
                        .time(ts, WritePrecision.S)
                    )
                    if rssi is not None:
                        point = point.field("rssi", rssi)
                    if moisture is not None:
                        point = point.field(FIELD_MOISTURE, moisture)

                    pending.append(point)
                    flush_pending()
                    backup.write(ts, node, seq, raw, rssi, moisture, quality, lost_now)

                    moisture_txt = f"{moisture:.1f}%" if moisture is not None else "--"
                    rssi_txt = f"{rssi} dBm" if rssi is not None else "--"
                    extra = ""
                    if reboot:
                        extra = " | transmitter restarted (seq reset)"
                    elif lost_now:
                        extra = f" | LOST {lost_now} packet(s)"
                    print(
                        f"node={node} seq={seq} raw={raw} "
                        f"moisture={moisture_txt} [{QUALITY_LABELS[quality]}] "
                        f"rssi={rssi_txt} delivery={delivery:.1f}%{extra}"
                    )
        except serial.SerialException as e:
            print("Serial error:", e, "- retrying in 5 s")
            time.sleep(5)
        except KeyboardInterrupt:
            print("Stopped.")
            break


if __name__ == "__main__":
    main()