# ESP32 Web Dashboard Guide

This project includes a web-based dashboard for monitoring DC motor conditions in real time.

## 1. Dashboard Access

The ESP32 creates its own Wi-Fi Access Point (AP). Users can connect their mobile phone or computer directly to this network.

- **Wi-Fi Network:** ESP32 Motor Monitor
- **Password:** Refer to the Wi-Fi credentials configured in the firmware.
- **Dashboard Address:** `http://192.168.4.1`

*Note: The actual Wi-Fi network name and password depend on the credentials configured in the firmware.*

## 2. How to Connect

1. Power on the ESP32-based monitoring system.
2. Open Wi-Fi settings on your mobile phone or computer.
3. Find and connect to the ESP32 Wi-Fi network.
4. Open a web browser.
5. Enter `http://192.168.4.1` in the address bar.
6. The motor monitoring dashboard should appear.

## 3. Dashboard Monitoring

The dashboard is intended to display motor-related monitoring parameters, including:

- Temperature
- Current
- Vibration
- RPM
- Motor health status

## 4. Important Notes

- An internet connection is not required to access the ESP32 Access Point dashboard.
- Stay connected to the ESP32 Wi-Fi network while using the dashboard.
- Do not share private Wi-Fi credentials in the public GitHub repository.
- Dashboard readings depend on the sensors and firmware functioning correctly.
