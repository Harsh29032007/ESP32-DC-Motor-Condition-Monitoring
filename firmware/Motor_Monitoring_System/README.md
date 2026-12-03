# ESP32 Motor Monitoring System

This folder contains the firmware for the **ESP32-Based DC Motor Condition Monitoring System**.

## Project Features

- Real-time temperature monitoring using DS18B20
- Current measurement using ACS712-05B
- Vibration monitoring using ADXL345
- RPM measurement using an IR sensor
- OLED display for monitoring readings
- LED and buzzer-based status indication
- Web-based dashboard for remote viewing over the ESP32 Wi-Fi Access Point

## Files

| File | Description |
|---|---|
| `Motor_Monitoring_System.ino` | Main ESP32 firmware |
| `secrets.example.h` | Example Wi-Fi configuration template |
| `dashboard-guide.md` | Instructions for accessing the web dashboard |

## Wi-Fi Dashboard

The ESP32 creates its own Wi-Fi Access Point.

1. Connect your phone or computer to the ESP32 Wi-Fi network.
2. Open a web browser.
3. Visit `http://192.168.4.1`.

See [Dashboard Guide](dashboard-guide.md) for detailed instructions.

## Configuration

1. Open `secrets.example.h`.
2. Follow its instructions to create your private `secrets.h` file.
3. Enter your own Wi-Fi Access Point credentials in that private file.
4. Keep `secrets.h` private. Do not upload it to GitHub.

## Uploading Firmware

1. Open `Motor_Monitoring_System.ino` in Arduino IDE.
2. Select the appropriate ESP32 board and port.
3. Install the libraries required by the firmware.
4. Compile and upload the firmware to the ESP32.

## Important Note

This firmware is developed for the ESP32-based DC motor monitoring project. Hardware connections are documented in the repository's `hardware` folder.
