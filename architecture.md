SENSOR-TRANSMITTER MODULE:
- DFROBOT SEN0308 Moisture Sensor;
- ESP32 Devkit Microprocessor;
- LoRa E220-900T22D;
- 915MHz Antenna;
- 18650 Li-Ion Battery 3.7V 5200MHa;
- 107x61mm Solar Pannel;
- Charger Module Tp4056;
- Step Up Converter Mt3608 2A;

RECEIVER MODULE:
- ESP32 Devkit Microprocessor;
- LoRa E220-900T22D;
- 915MHz Antenna;

DEV:
- Framework: Arduino
- Language: C++
- IDE: Platform IO CLI
- Version: GitHub

To start the data aquisition from ESP32 to InfluxDB, and displaying it on Grafana, you can acess http://localhost:3000/ for Grafana interface and http://localhost:8086/ for InfluxDB interface. You will gona need the bridge program.

On /pc , run:
	source .venv/bin/activate
	python bridge.py /dev/ttyUSB0

This program will catch the data and store on /pc/data .