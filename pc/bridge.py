#!/usr/bin/env python3
import json
import sys
import time
from pathlib import Path

import serial
from influxdb_client import InfluxDBClient, Point
from influxdb_client.client.write_api import SYNCHRONOUS

# ---- Configuration ----
PORT = sys.argv[1] if len(sys.argv) > 1 else "/dev/ttyUSB0"
BAUD = 9600
INFLUX_URL = "http://localhost:8086"

# Gravimetric calibration (lab, SEN0308 + ESP32, soil used in the test)
# gravimetric moisture (%) = CAL_A + CAL_B * ADC
CAL_A = 24.854
CAL_B = -0.0079636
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


class LinkStats:
    """Packet delivery/loss statistics for one node, based on seq.

    Counted since the bridge started. A drop in seq is treated as a
    transmitter reset (the counter restarts at 0), not as packet loss.
    """

    def __init__(self):
        self.last_seq = None
        self.received = 0
        self.expected = 0
        self.resets = 0

    def update(self, seq):
        """Registers a packet. Returns False if it is a duplicate."""
        if self.last_seq is None:
            # First packet seen: earlier packets are unknown, not lost
            self.expected += 1
        elif seq == self.last_seq:
            return False
        elif seq < self.last_seq:
            # Transmitter restarted: packets 0..seq-1 of the new run were lost
            self.resets += 1
            self.expected += seq + 1
        else:
            self.expected += seq - self.last_seq

        self.received += 1
        self.last_seq = seq
        return True

    @property
    def lost(self):
        return self.expected - self.received

    @property
    def delivery_rate(self):
        return 100.0 * self.received / self.expected

    @property
    def loss_rate(self):
        return 100.0 * self.lost / self.expected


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


def main():
    env = load_env()
    client = InfluxDBClient(
        url=INFLUX_URL, token=env["INFLUX_TOKEN"], org=env["INFLUX_ORG"]
    )
    write_api = client.write_api(write_options=SYNCHRONOUS)
    bucket = env["INFLUX_BUCKET"]

    stats = {}  # node_id -> LinkStats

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
                        rssi = data.get("rssi")  # None if the field is missing
                    except (ValueError, KeyError):
                        print("invalid JSON:", line)
                        continue

                    node_stats = stats.setdefault(node, LinkStats())
                    if not node_stats.update(seq):
                        print(f"duplicate packet ignored: node={node} seq={seq}")
                        continue

                    moisture, quality = raw_to_moisture(raw)

                    point = (
                        Point("soil_moisture")
                        .tag("node_id", str(node))
                        .field("raw", raw)
                        .field("quality", quality)
                        .field("seq", seq)
                        .field("received", node_stats.received)
                        .field("expected", node_stats.expected)
                        .field("lost", node_stats.lost)
                        .field("delivery_rate", node_stats.delivery_rate)
                        .field("loss_rate", node_stats.loss_rate)
                        .field("resets", node_stats.resets)
                    )
                    if moisture is not None:
                        point = point.field("ug", moisture)
                    if rssi is not None:
                        point = point.field("rssi", int(rssi))

                    write_api.write(bucket=bucket, record=point)

                    moisture_txt = f"{moisture:.1f}%" if moisture is not None else "--"
                    rssi_txt = f"{rssi} dBm" if rssi is not None else "--"
                    print(
                        f"node={node} seq={seq} raw={raw} "
                        f"moisture={moisture_txt} [{QUALITY_LABELS[quality]}] "
                        f"rssi={rssi_txt} "
                        f"delivery={node_stats.delivery_rate:.1f}% "
                        f"lost={node_stats.lost}"
                    )
        except serial.SerialException as e:
            print("Serial error:", e, "- retrying in 5 s")
            time.sleep(5)
        except KeyboardInterrupt:
            print("Stopped.")
            break


if __name__ == "__main__":
    main()
