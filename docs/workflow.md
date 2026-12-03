# System Workflow

## 1. Power Supply

The DC motor receives power directly through an adapter connected to a regular electrical power source. The ESP32-based monitoring system is powered separately according to its hardware setup.

## 2. Sensor Data Collection

The sensors collect the following motor operating parameters:

- DS18B20: Motor temperature
- ACS712-05B: Motor current
- ADXL345: Motor vibration
- IR Sensor: Motor RPM

## 3. Data Processing

The ESP32 receives sensor readings and processes them using the programmed firmware.

## 4. Parameter Display

The measured parameters are displayed on the OLED screen.

## 5. Motor Condition Indication

The firmware evaluates the monitored parameters and identifies the motor condition as:

- Good
- Warning
- Danger

LEDs and a buzzer provide corresponding status indications.

## 6. Web Dashboard

The ESP32 creates a Wi-Fi Access Point. A user can connect a mobile phone or computer to this network and open:

`http://192.168.4.1`

The dashboard provides access to the available motor monitoring information.

## 7. Continuous Monitoring

The system continues collecting and displaying sensor readings while it is operating.
