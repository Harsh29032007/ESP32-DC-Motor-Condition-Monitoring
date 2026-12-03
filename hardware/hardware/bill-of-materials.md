
# Bill of Materials (BOM)

This document lists the major electronic components used in the ESP32-based DC Motor Condition Monitoring System.

| Sr. No. | Component | Quantity | Purpose |
|---|---|---:|---|
| 1 | ESP32 Development Board | 1 | Main controller |
| 2 | DS18B20 Temperature Sensor | 1 | Motor temperature measurement |
| 3 | ACS712-05B Current Sensor | 1 | Motor current measurement |
| 4 | ADXL345 Accelerometer | 1 | Vibration measurement |
| 5 | IR Sensor Module | 1 | Motor RPM measurement |
| 6 | 0.96-inch OLED Display (SSD1306) | 1 | Displaying motor readings and status |
| 7 | Blue LED | 1 | Normal status indication |
| 8 | Red LED | 1 | Warning and danger indication |
| 9 | Buzzer | 1 | Audible fault indication |
| 10 | Resistors | As required | LED and sensor circuit connections |
| 11 | Capacitor | As required | Current sensor signal filtering |
| 12 | Connecting Wires | As required | Electrical connections |
| 13 | DC Motor | 1 | Motor under monitoring |

## Power Supply

The DC motor is powered directly through an adapter connected to a regular electrical power source.

## Additional Hardware

No separate motor driver is used in the current project setup.

## Note

The component quantities and specifications should be checked against the final physical hardware assembly.
