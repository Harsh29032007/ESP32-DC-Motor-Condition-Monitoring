
# Hardware Pin Configuration

This document describes the GPIO connections used in the ESP32-based DC Motor Condition Monitoring System.

## Pin Configuration

| Component | ESP32 GPIO |
|---|---|
| DS18B20 Temperature Sensor | GPIO 4 |
| ACS712 Current Sensor | GPIO 34 |
| IR RPM Sensor | GPIO 27 |
| Buzzer | GPIO 26 |
| Blue LED | GPIO 25 |
| Red LED | GPIO 32 |
| OLED SDA | GPIO 21 |
| OLED SCL | GPIO 22 |
| ADXL345 SDA | GPIO 21 |
| ADXL345 SCL | GPIO 22 |

## I2C Configuration

The OLED display and ADXL345 accelerometer share the ESP32 I2C bus.

- SDA: GPIO 21
- SCL: GPIO 22
- OLED I2C address: 0x3C
- ADXL345 I2C address: 0x53

## Notes

- GPIO 34 is used as an analog input for current measurement.
- GPIO 27 is configured for interrupt-based RPM measurement.
- The OLED and ADXL345 share the same I2C communication lines.
