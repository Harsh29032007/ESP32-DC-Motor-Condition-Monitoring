# ESP32-Based DC Motor Condition Monitoring System

A real-time DC motor condition monitoring system using ESP32, multiple sensors, OLED display, and a web-based dashboard.

## Project Overview

This project focuses on monitoring the operating condition of a DC motor using an ESP32 microcontroller. It collects important motor parameters through sensors and provides real-time information through an OLED display and a web-based dashboard.

The system also provides visual and audible indications when monitored conditions reach warning or danger levels.

## Objectives

- Monitor motor temperature, current, vibration, and RPM.
- Display sensor readings in real time.
- Provide a web dashboard for monitoring.
- Indicate abnormal operating conditions using LEDs and a buzzer.
- Explore the use of embedded systems in motor condition monitoring.

## Hardware Components

| Component | Purpose |
|---|---|
| ESP32 Development Board | Main controller |
| DS18B20 | Temperature measurement |
| ACS712-05B | Current measurement |
| ADXL345 | Vibration measurement |
| IR Sensor | RPM measurement |
| OLED SSD1306 | Displaying readings |
| Blue LED | Normal status indication |
| Red LED | Warning/danger indication |
| Buzzer | Audible indication |
| DC Motor | Motor under monitoring |
| Adapter | DC motor power supply |

## Key Features

- Real-time motor parameter monitoring.
- Temperature, current, vibration, and RPM measurement.
- OLED-based data display.
- ESP32 Wi-Fi Access Point.
- Web-based monitoring dashboard.
- LED and buzzer-based fault indication.

## Web Dashboard

The ESP32 creates its own Wi-Fi Access Point, allowing users to connect directly to the monitoring system.

**Dashboard address:** `http://192.168.4.1`

An internet connection is not required.

See the [Dashboard Guide](firmware/Motor_Monitoring_System/dashboard-guide.md) for connection instructions.

## Repository Structure

```text
ESP32-DC-Motor-Condition-Monitoring/
│
├── firmware/
│   ├── README.md
│   └── Motor_Monitoring_System/
│       ├── README.md
│       ├── Motor_Monitoring_System.ino
│       ├── secrets.example.h
│       └── dashboard-guide.md
│
├── hardware/
│   ├── pin-configuration.md
│   └── bill-of-materials.md
│
├── .gitignore
└── README.md
```

## Getting Started

1. Clone or download this repository.
2. Open the firmware folder.
3. Configure your private Wi-Fi credentials using the example configuration file.
4. Install the libraries required by the firmware.
5. Open the `.ino` file in Arduino IDE.
6. Select the appropriate ESP32 board and port.
7. Upload the firmware.
8. Connect to the ESP32 Wi-Fi Access Point and open the dashboard.

## Documentation

- [Hardware Pin Configuration](hardware/pin-configuration.md)
- [Bill of Materials](hardware/bill-of-materials.md)
- [Firmware Documentation](firmware/Motor_Monitoring_System/README.md)
- [Dashboard Guide](firmware/Motor_Monitoring_System/dashboard-guide.md)

## Project Status

Developed as an educational engineering project focused on embedded systems and DC motor condition monitoring.

## Contributors

Team members are Harsh Darji, Ashish Kumbhar, Bhavesh Divekar, Vrushali Surve.

## License

This project is available for educational and learning purposes. A formal open-source license can be added separately.
