# System Architecture

## 1. Overview

The ESP32-based DC Motor Condition Monitoring System monitors important operating parameters of a DC motor using multiple sensors. The ESP32 collects and processes sensor readings and provides information through an OLED display and a web-based dashboard.

## 2. System Components

The system consists of the following main sections:

- **Sensing Unit:** Collects temperature, current, vibration, and RPM readings.
- **Processing Unit:** ESP32 reads and processes sensor data.
- **Display Unit:** OLED displays the monitoring parameters.
- **Indication Unit:** LEDs and buzzer provide status indications.
- **Dashboard Unit:** A web dashboard displays monitoring information over the ESP32 Wi-Fi Access Point.

## 3. System Block Diagram

```text
       DC Motor
           |
     +-----+-----+-----+-----+
     |           |     |     |
  DS18B20     ACS712 ADXL345 IR Sensor
     |           |     |     |
     +-----------+-----+-----+
                 |
              ESP32
                 |
       +---------+---------+
       |         |         |
     OLED     LEDs      Buzzer
       |
   Wi-Fi Access Point
       |
   Web Dashboard
```

## 4. Working Principle

1. The DC motor operates using its adapter-based power supply.
2. Sensors measure temperature, current, vibration, and RPM.
3. Sensor readings are sent to the ESP32.
4. The ESP32 processes the readings and determines the motor status.
5. The OLED displays the measured parameters.
6. LEDs and buzzer provide visual and audible indications.
7. The ESP32 web dashboard makes monitoring information available through its Wi-Fi Access Point.

## 5. Monitoring Parameters

| Parameter | Sensor |
|---|---|
| Temperature | DS18B20 |
| Current | ACS712-05B |
| Vibration | ADXL345 |
| RPM | IR Sensor |

## 6. Communication

The OLED display and ADXL345 accelerometer use the I2C communication interface. The ESP32 uses Wi-Fi Access Point mode to provide access to the web dashboard.

## 7. System Status

The firmware uses three motor condition levels:

- Good
- Warning
- Danger

The corresponding status indications are provided through the LEDs and buzzer.
