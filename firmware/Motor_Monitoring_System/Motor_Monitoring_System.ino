#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_ADXL345_U.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <WiFi.h>
#include <WebServer.h>
#include "secrets.h"
#include <Preferences.h>

// ==========================================
// 1. PIN ASSIGNMENTS & NETWORK CONFIG
// ==========================================
#define DS18B20_PIN      4   // GPIO4 One-Wire Temperature Probe
#define CURRENT_PIN      34  // GPIO34 ADC1 Current Sensor (4.6129k/10k divider + 100nF to GND)
#define IR_SENSOR_PIN    27  // GPIO27 Optical Speed Sensor Interrupt

#define BUZZER_PIN       26  // GPIO26 Audible Beeper
#define LED_BLUE         25  // GPIO25 Blue Status LED
#define LED_RED          32  // GPIO32 Red Status LED

#define OLED_SDA         21  // Shared I2C SDA
#define OLED_SCL         22  // Shared I2C SCL
#define OLED_ADDRESS     0x3C

// Wi-Fi Access Point credentials are defined in secrets.h (not committed to GitHub).

// ==========================================
// 2. HARDWARE & SERVER INSTANCES
// ==========================================
WebServer server(80);
Adafruit_SSD1306 display(128, 64, &Wire, -1);
Adafruit_ADXL345_Unified accel = Adafruit_ADXL345_Unified(12345);

OneWire oneWire(DS18B20_PIN);
DallasTemperature tempSensors(&oneWire);
DeviceAddress tempProbe;

Preferences prefs;   // saved calibration values (flash)

// Spinlock for ESP32 Arduino core
portMUX_TYPE timerMux = portMUX_INITIALIZER_UNLOCKED;

// ==========================================
// 3. SETTINGS & CALIBRATION VALUES
// ==========================================

// ---------- ALARM LIMITS (edit these for your motor) ----------
// Any ONE parameter above its limit raises the alarm level.
//   Warning : red/blue LEDs alternate + short beep twice per second
//   Danger  : red LED solid + continuous buzzer
const float TEMP_WARN_C    = 45.0;    // degC
const float TEMP_DANGER_C  = 60.0;    // degC
const float VIB_WARN_G     = 1.0;     // g RMS
const float VIB_DANGER_G   = 2.0;     // g RMS
const float CURR_WARN_A    = 2.5;     // amps
const float CURR_DANGER_A  = 4.0;     // amps (ACS712 5A module maxes out near 5 A)

const int   ALARM_CONFIRM_COUNT = 2;      // limit must be exceeded on this many checks in a row
                                          // (one check every 500 ms, so 2 = about 1 second)
const float ALARM_CLEAR_FACTOR  = 0.95;   // alarm clears only when value falls below 95% of limit

// ---- Speed sensor ----
const float         MAX_RPM                = 3000.0;  // motor's real maximum
const float         RPM_MARGIN             = 1.25;    // allow 25% above max before rejecting
const unsigned long MIN_PULSE_WIDTH_MICROS = 150;     // signal must stay LOW at least this long

int                    pulsesPerRev      = 1;         // calibrated with 'p' / 'n' command
volatile unsigned long minIntervalMicros = 16000;     // computed from pulsesPerRev

volatile unsigned long fallMicros          = 0;   // time signal went LOW
volatile unsigned long lastPulseTimeMicros = 0;   // time of last VALID pulse
volatile unsigned long pulseCount          = 0;   // number of valid pulses

bool          pulseCalActive = false;
unsigned long pulseCalStart  = 0;

// ---- Accelerometer (X axis pointing UP) ----
bool  accelOk    = false;
float baseX = 0, baseY = 0, baseZ = 0;   // resting (gravity) baseline in g
float vibNoiseG  = 0.0;                  // sensor noise floor (RMS, g)

// ---- Current sensor (12 V DC motor, averaged reading) ----
const float ACS_SENSITIVITY_MV_PER_A = 185.0;   // 5A module = 185, 20A = 100, 30A = 66

const float CURRENT_R_TOP_OHM    = 4612.9;      // 4.6129 kohm
const float CURRENT_R_BOTTOM_OHM = 10000.0;     // 10 kohm
const float CURRENT_DIV_RATIO    = CURRENT_R_BOTTOM_OHM /
                                   (CURRENT_R_TOP_OHM + CURRENT_R_BOTTOM_OHM); // ~0.6843

const float CURRENT_DEADBAND_A      = 0.03;     // readings below this are treated as 0
const float ZERO_BOOT_TOLERANCE_MV  = 40.0;     // boot-time zero check tolerance (pin mV)
float currentZeroPinMv = 1587.0;                // saved zero point (pin mV, motor OFF)
float currentGain      = 1.0;                   // calibrated with 'i' command

// ---- Temperature ----
float tempOffsetC     = 0.0;                    // calibrated with 't' command
float rawTempC        = 0.0;
bool  tempValid       = false;
bool  tempProbeFound  = false;

// ---- Motor ON detection thresholds ----
const float RPM_ON_THRESHOLD     = 15.0;
const float CURRENT_ON_THRESHOLD = 0.04;        // amps (motor shows ON above this)
const float VIB_ON_THRESHOLD     = 0.05;        // g (noise floor already removed)

// ---- System monitoring variables ----
float motorCurrentA = 0.0;
float rawCurrentA   = 0.0;
float rawPinMv      = 0.0;
float vibrationG    = 0.0;
float motorTempC    = 0.0;
float motorRPM      = 0.0;
bool  isMotorOn     = false;

int    healthLevel  = 0;          // 0 = Good, 1 = Warning, 2 = Danger
String  healthStatus = "Good";

bool debugOn = true;

// Non-blocking timing registers
unsigned long lastOledUpdate  = 0;
unsigned long lastTempRequest = 0;
unsigned long lastAnalogRead  = 0;
unsigned long lastDebugPrint  = 0;

// ==========================================
// 4. INTERRUPT SERVICE ROUTINE (IR SENSOR)
// ==========================================
void IRAM_ATTR irSensorISR() {
  unsigned long now = micros();

  if (digitalRead(IR_SENSOR_PIN) == LOW) {
    fallMicros = now;                       // reflection started (foil or noise)
  } else {
    // Reflection ended: accept only if it lasted long enough
    // and enough time has passed since the previous valid pulse
    if (fallMicros != 0 &&
        (now - fallMicros) >= MIN_PULSE_WIDTH_MICROS &&
        (fallMicros - lastPulseTimeMicros) > minIntervalMicros) {
      portENTER_CRITICAL_ISR(&timerMux);
      lastPulseTimeMicros = fallMicros;
      pulseCount = pulseCount + 1;
      portEXIT_CRITICAL_ISR(&timerMux);
    }
    fallMicros = 0;
  }
}

// ==========================================
// 5. HTML / JS SCADA DASHBOARD PAGE
// ==========================================
const char HTML_PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>ESP32 SCADA Monitor</title>
  <style>
    body { font-family: Arial, sans-serif; background-color: #121212; color: #ffffff; text-align: center; margin: 0; padding: 20px; }
    h1 { color: #00bcd4; margin-bottom: 5px; }
    p.subtitle { color: #888; font-size: 14px; margin-top: 0; }
    .grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(150px, 1fr)); gap: 15px; max-width: 600px; margin: 20px auto; }
    .card { background: #1e1e1e; padding: 15px; border-radius: 10px; box-shadow: 0 4px 10px rgba(0,0,0,0.5); }
    .card h3 { margin: 0; font-size: 14px; color: #aaa; }
    .card p { font-size: 24px; font-weight: bold; margin: 10px 0 0 0; color: #fff; }
    .status-box { background: #1e1e1e; padding: 15px; border-radius: 10px; max-width: 570px; margin: 0 auto; font-size: 20px; font-weight: bold; }
    .Good { color: #00e676; }
    .Warning { color: #ffeb3b; }
    .Danger { color: #ff1744; }
  </style>
</head>
<body>
  <h1>ESP32 SCADA Dashboard</h1>
  <p class="subtitle">Real-time Motor Health Diagnostics</p>

  <div class="status-box">
    Overall Health: <span id="health" class="Good">Loading...</span>
  </div>

  <div class="grid">
    <div class="card"><h3>MOTOR STATE</h3><p id="state">--</p></div>
    <div class="card"><h3>SPEED</h3><p id="rpm">0 RPM</p></div>
    <div class="card"><h3>CURRENT</h3><p id="current">0.00 A</p></div>
    <div class="card"><h3>VIBRATION</h3><p id="vibration">0.000 g</p></div>
    <div class="card"><h3>TEMPERATURE</h3><p id="temp">0.0 &deg;C</p></div>
  </div>

  <script>
    function updateSCADA() {
      fetch('/data')
        .then(response => response.json())
        .then(data => {
          document.getElementById('state').innerText = data.state;
          document.getElementById('rpm').innerText = data.rpm.toFixed(0) + " RPM";
          document.getElementById('current').innerText = data.current.toFixed(2) + " A";
          document.getElementById('vibration').innerText = data.vibration.toFixed(3) + " g";
          document.getElementById('temp').innerText = data.temp.toFixed(1) + " \u00B0C";

          let healthElem = document.getElementById('health');
          healthElem.innerText = data.health;
          healthElem.className = data.health;
        })
        .catch(err => console.error(err));
    }
    setInterval(updateSCADA, 500);
  </script>
</body>
</html>
)rawliteral";

// ==========================================
// 6. WEBSERVER HANDLERS
// ==========================================
void handleRoot() {
  server.send(200, "text/html", HTML_PAGE);
}

void handleData() {
  String json = "{";
  json += "\"state\":\"" + String(isMotorOn ? "ON" : "OFF") + "\",";
  json += "\"rpm\":" + String(motorRPM, 1) + ",";
  json += "\"current\":" + String(motorCurrentA, 2) + ",";
  json += "\"vibration\":" + String(vibrationG, 3) + ",";
  json += "\"temp\":" + String(motorTempC, 1) + ",";
  json += "\"health\":\"" + healthStatus + "\"";
  json += "}";
  server.send(200, "application/json", json);
}

// ==========================================
// 7. HELPERS & CALIBRATION ROUTINES
// ==========================================
float readPinMilliVolts(int pin, int samples) {
  long sum = 0;
  for (int i = 0; i < samples; i++) {
    sum += analogRead(pin);
    delayMicroseconds(100);
  }
  float rawADC = sum / (float)samples;
  return (rawADC / 4095.0) * 3300.0;
}

unsigned long getPulseCount() {
  unsigned long c;
  portENTER_CRITICAL(&timerMux);
  c = pulseCount;
  portEXIT_CRITICAL(&timerMux);
  return c;
}

void applyPulseSettings() {
  unsigned long v = (unsigned long)(60000000.0 / (MAX_RPM * RPM_MARGIN * pulsesPerRev));
  portENTER_CRITICAL(&timerMux);
  minIntervalMicros = v;
  portEXIT_CRITICAL(&timerMux);
}

void loadSettings() {
  prefs.begin("scada", false);
  currentGain      = prefs.getFloat("igain", 1.0);
  currentZeroPinMv = prefs.getFloat("izero", 1587.0);
  tempOffsetC      = prefs.getFloat("toff", 0.0);
  pulsesPerRev     = prefs.getInt("ppr", 1);
  if (pulsesPerRev < 1) pulsesPerRev = 1;
  applyPulseSettings();
}

// Current zero: motor must be OFF. Saves to flash.
bool calibrateCurrentZero() {
  delay(300);
  float mv = readPinMilliVolts(CURRENT_PIN, 100);
  Serial.printf("Current zero measured: %.1f mV (expected about 1500-1650 mV)\n", mv);
  if (mv < 1400 || mv > 1800) {
    Serial.printf("Out of range. Keeping saved zero = %.1f mV. Was the motor ON? Check ACS712 supply/wiring.\n",
                  currentZeroPinMv);
    return false;
  }
  currentZeroPinMv = mv;
  prefs.putFloat("izero", mv);
  Serial.println("Current zero saved.");
  return true;
}

// Boot-time check. Never overwrites the saved zero in flash, so starting the
// ESP32 while the motor is running can no longer corrupt the calibration.
void checkCurrentZeroAtBoot() {
  delay(300);
  float mv   = readPinMilliVolts(CURRENT_PIN, 100);
  float diff = fabs(mv - currentZeroPinMv);
  Serial.printf("Boot check: current pin = %.1f mV, saved zero = %.1f mV\n", mv, currentZeroPinMv);

  if (diff <= ZERO_BOOT_TOLERANCE_MV) {
    currentZeroPinMv = mv;          // follow small supply drift (RAM only, not saved)
    Serial.println("Zero adjusted for this session (not saved).");
  } else {
    Serial.println("WARNING: pin voltage is far from the saved zero. Either the motor is running,");
    Serial.println("or the 5 V supply changed. Saved zero kept. With motor OFF send  z  to recalibrate.");
  }
}

// Average current with gain = 1 (used for gain calibration)
float averageRawAmps(int n) {
  float sum = 0;
  for (int i = 0; i < n; i++) {
    float mv = readPinMilliVolts(CURRENT_PIN, 100);
    float acsPinMv = mv / CURRENT_DIV_RATIO;
    float zeroAcsMv = currentZeroPinMv / CURRENT_DIV_RATIO;
    sum += ((acsPinMv - zeroAcsMv) / ACS_SENSITIVITY_MV_PER_A);
    delay(20);
  }
  return fabs(sum / n);
}

// Accelerometer: motor OFF and board still
void calibrateAccelBaseline() {
  if (!accelOk) {
    Serial.println("Accelerometer not available.");
    return;
  }
  const int N = 200;
  float sx = 0, sy = 0, sz = 0;

  for (int i = 0; i < N; i++) {
    sensors_event_t e;
    accel.getEvent(&e);
    sx += e.acceleration.x / 9.80665;
    sy += e.acceleration.y / 9.80665;
    sz += e.acceleration.z / 9.80665;
    delay(5);
  }
  baseX = sx / N;
  baseY = sy / N;
  baseZ = sz / N;

  // Noise floor: RMS deviation from baseline while perfectly still
  float sumSq = 0;
  for (int i = 0; i < N; i++) {
    sensors_event_t e;
    accel.getEvent(&e);
    float dx = e.acceleration.x / 9.80665 - baseX;
    float dy = e.acceleration.y / 9.80665 - baseY;
    float dz = e.acceleration.z / 9.80665 - baseZ;
    sumSq += dx * dx + dy * dy + dz * dz;
    delay(5);
  }
  vibNoiseG  = sqrt(sumSq / N);
  vibrationG = 0.0;

  Serial.printf("Accel baseline (g): X=%.3f Y=%.3f Z=%.3f | noise floor=%.4f g\n",
                baseX, baseY, baseZ, vibNoiseG);
  if (fabs(baseX) < 0.8) {
    Serial.println("Warning: X is not close to +/-1g. Is the X axis really pointing up?");
  }
  if (vibNoiseG > 0.05) {
    Serial.println("Warning: noise floor is high. Was the motor ON or the board moving?");
  }
}

void showCalibration() {
  Serial.println("------ Calibration values ------");
  Serial.printf("Current zero pin : %.1f mV\n", currentZeroPinMv);
  Serial.printf("Current gain     : %.4f\n", currentGain);
  Serial.printf("Accel baseline   : X=%.3f Y=%.3f Z=%.3f g\n", baseX, baseY, baseZ);
  Serial.printf("Vib noise floor  : %.4f g\n", vibNoiseG);
  Serial.printf("Temp offset      : %+.2f C\n", tempOffsetC);
  Serial.printf("Pulses per rev   : %d\n", pulsesPerRev);
  Serial.println("------ Alarm limits (Warn / Danger) ------");
  Serial.printf("Temperature      : %.1f / %.1f C\n", TEMP_WARN_C, TEMP_DANGER_C);
  Serial.printf("Vibration        : %.2f / %.2f g\n", VIB_WARN_G, VIB_DANGER_G);
  Serial.printf("Current          : %.2f / %.2f A\n", CURR_WARN_A, CURR_DANGER_A);
  Serial.println("------------------------------------------");
}

void printHelp() {
  Serial.println("====== Calibration commands ======");
  Serial.println("h          this help");
  Serial.println("s          show saved calibration values and alarm limits");
  Serial.println("d          toggle the 1-second debug print");
  Serial.println("z          current zero  (motor OFF)");
  Serial.println("i <amps>   current gain  (motor running, <amps> = multimeter reading)");
  Serial.println("v          vibration baseline + noise floor (motor OFF, board still)");
  Serial.println("t <degC>   temperature offset (<degC> = reference thermometer)");
  Serial.println("p          start pulse count, turn shaft by hand N turns");
  Serial.println("p <N>      finish pulse count, sets pulses per revolution");
  Serial.println("n <k>      set pulses per revolution manually");
  Serial.println("x          reset all calibration to defaults");
  Serial.println("==================================");
}

void processCommand(String cmd) {
  cmd.trim();
  if (cmd.length() == 0) return;

  char c = tolower(cmd[0]);
  String arg = cmd.substring(1);
  arg.trim();
  bool  hasArg = arg.length() > 0;
  float val    = arg.toFloat();

  if (c == 'h') {
    printHelp();

  } else if (c == 's') {
    showCalibration();

  } else if (c == 'd') {
    debugOn = !debugOn;
    Serial.println(debugOn ? "Debug print ON" : "Debug print OFF");

  } else if (c == 'z') {
    Serial.println("Calibrating current zero. Motor must be OFF...");
    calibrateCurrentZero();

  } else if (c == 'i') {
    if (!hasArg || val <= 0) {
      Serial.println("Usage: i <amps>   e.g.  i 0.45");
    } else {
      float avg = averageRawAmps(30);
      Serial.printf("Sensor measured %.3f A, reference is %.3f A\n", avg, val);
      if (avg < 0.2) {
        Serial.println("Measured current too low for gain calibration. Use a higher load (at least 0.3 A).");
      } else {
        float g = val / avg;
        if (g < 0.5 || g > 2.0) {
          Serial.printf("Gain %.3f is unreasonable. Check ACS_SENSITIVITY_MV_PER_A (5A=185, 20A=100, 30A=66) and the zero point.\n", g);
        } else {
          currentGain = g;
          prefs.putFloat("igain", g);
          Serial.printf("Current gain saved: %.4f\n", g);
        }
      }
    }

  } else if (c == 'v') {
    Serial.println("Calibrating vibration. Motor OFF, keep the board still (2 s)...");
    calibrateAccelBaseline();

  } else if (c == 't') {
    if (!hasArg) {
      Serial.println("Usage: t <reference degC>   e.g.  t 25.4");
    } else if (!tempValid) {
      Serial.println("No valid temperature reading yet. Wait a few seconds and retry.");
    } else {
      float off = val - rawTempC;
      Serial.printf("Probe reads %.2f C, reference is %.2f C, offset = %+.2f C\n", rawTempC, val, off);
      if (fabs(off) > 5.0) {
        Serial.println("Offset larger than 5 C. Probe is not at the same temperature as the reference. Not saved.");
      } else {
        tempOffsetC = off;
        prefs.putFloat("toff", off);
        motorTempC = rawTempC + tempOffsetC;
        Serial.println("Temperature offset saved.");
      }
    }

  } else if (c == 'p') {
    if (!hasArg) {
      pulseCalStart  = getPulseCount();
      pulseCalActive = true;
      Serial.println("Pulse count started. Motor OFF. Turn the shaft by hand a known number of full turns,");
      Serial.println("then send  p <turns>  (example: p 10).");
    } else if (!pulseCalActive) {
      Serial.println("Send  p  first, turn the shaft, then send  p <turns>.");
    } else if (val < 1) {
      Serial.println("Turns must be at least 1.");
    } else {
      unsigned long cnt = getPulseCount() - pulseCalStart;
      float ppr = cnt / val;
      int rounded = (int)(ppr + 0.5);
      Serial.printf("Counted %lu pulses in %.0f turns = %.2f pulses per revolution\n", cnt, val, ppr);
      if (rounded < 1 || fabs(ppr - rounded) > 0.25) {
        Serial.println("Not a clean whole number, so nothing was saved. Fix the IR sensor calibration and try again.");
      } else {
        pulsesPerRev = rounded;
        prefs.putInt("ppr", pulsesPerRev);
        applyPulseSettings();
        Serial.printf("Pulses per revolution saved: %d\n", pulsesPerRev);
      }
      pulseCalActive = false;
    }

  } else if (c == 'n') {
    if (!hasArg || val < 1 || val > 20) {
      Serial.println("Usage: n <pulses per rev, 1-20>");
    } else {
      pulsesPerRev = (int)val;
      prefs.putInt("ppr", pulsesPerRev);
      applyPulseSettings();
      Serial.printf("Pulses per revolution saved: %d\n", pulsesPerRev);
    }

  } else if (c == 'x') {
    prefs.clear();
    currentGain      = 1.0;
    currentZeroPinMv = 1587.0;
    tempOffsetC      = 0.0;
    pulsesPerRev     = 1;
    applyPulseSettings();
    Serial.println("Defaults restored. With motor OFF send z and v again.");

  } else {
    Serial.println("Unknown command. Send h for help.");
  }
}

void handleSerial() {
  static String line = "";
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n' || ch == '\r') {
      if (line.length() > 0) {
        processCommand(line);
        line = "";
      }
    } else if (line.length() < 40) {
      line += ch;
    }
  }
}

// ==========================================
// 8. SETUP ROUTINE
// ==========================================
void setup() {
  Serial.begin(115200);
  loadSettings();

  analogSetAttenuation(ADC_11db);

  pinMode(LED_BLUE, OUTPUT);
  pinMode(LED_RED, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(LED_BLUE, LOW);
  digitalWrite(LED_RED, LOW);
  digitalWrite(BUZZER_PIN, LOW);

  // Shared I2C bus (400 kHz)
  Wire.begin(OLED_SDA, OLED_SCL);
  Wire.setClock(400000);

  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
    Serial.println("Error: OLED initialization failed!");
  } else {
    display.clearDisplay();
    display.display();
  }

  // ADXL345 (X axis UP)
  if (!accel.begin(0x53)) {
    Serial.println("Error: ADXL345 accelerometer not found at 0x53!");
  } else {
    accelOk = true;
    accel.setRange(ADXL345_RANGE_4_G);
    accel.setDataRate(ADXL345_DATARATE_200_HZ);
    calibrateAccelBaseline();
  }

  // Current sensor: check against saved zero (motor should be OFF at boot)
  checkCurrentZeroAtBoot();

  // DS18B20
  tempSensors.begin();
  if (tempSensors.getAddress(tempProbe, 0)) {
    tempProbeFound = true;
    tempSensors.setResolution(tempProbe, 12);
    tempSensors.setWaitForConversion(false);
    tempSensors.requestTemperatures();
  } else {
    Serial.println("Error: DS18B20 probe not detected on GPIO4! Temperature alarm is disabled.");
  }

  // Speed sensor (attach last so noise during init is ignored)
  pinMode(IR_SENSOR_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(IR_SENSOR_PIN), irSensorISR, CHANGE);

  // Wi-Fi Access Point
  WiFi.softAP(AP_SSID, AP_PASS);
  Serial.print("Access Point Created! SSID: ");
  Serial.println(AP_SSID);
  Serial.print("SCADA Dashboard IP Address: http://");
  Serial.println(WiFi.softAPIP());

  server.on("/", handleRoot);
  server.on("/data", handleData);
  server.begin();
  Serial.println("HTTP Web Server Started!");

  showCalibration();
  Serial.println("Send h for calibration commands.");
}

// ==========================================
// 9. SENSOR READING ROUTINES
// ==========================================
void readCurrent() {
  rawPinMv = readPinMilliVolts(CURRENT_PIN, 100);

  // Reverse the voltage divider to get the ACS712 output voltage
  float acs712VoltagemV = rawPinMv / CURRENT_DIV_RATIO;
  float zeroAcsMv       = currentZeroPinMv / CURRENT_DIV_RATIO;

  // Current from ACS712 sensitivity (185 mV/A for the 5A version)
  float amps = (acs712VoltagemV - zeroAcsMv) / ACS_SENSITIVITY_MV_PER_A;
  amps = fabs(amps) * currentGain;
  rawCurrentA = amps;

  if (amps < CURRENT_DEADBAND_A) amps = 0.0;

  motorCurrentA = 0.7 * motorCurrentA + 0.3 * amps;
  if (motorCurrentA < 0.02) motorCurrentA = 0.0;
}

// RMS of dynamic acceleration over 500 ms windows, noise floor removed
void readVibration() {
  static float         sumSq   = 0;
  static unsigned long n       = 0;
  static unsigned long lastWin = 0;
  static unsigned long lastRd  = 0;

  if (!accelOk) return;

  if (micros() - lastRd >= 5000) {          // sensor updates at 200 Hz
    lastRd = micros();

    sensors_event_t event;
    accel.getEvent(&event);

    float dx = event.acceleration.x / 9.80665 - baseX;   // X = vertical (UP)
    float dy = event.acceleration.y / 9.80665 - baseY;
    float dz = event.acceleration.z / 9.80665 - baseZ;

    sumSq += dx * dx + dy * dy + dz * dz;
    n++;
  }

  if (millis() - lastWin >= 500) {
    lastWin = millis();
    if (n > 0) {
      float rms2 = sumSq / n;
      float net2 = rms2 - vibNoiseG * vibNoiseG;   // remove noise floor (quadrature)
      vibrationG = (net2 > 0) ? sqrt(net2) : 0.0;
    }
    sumSq = 0;
    n = 0;
  }
}

void processRPM() {
  static unsigned long prevCount     = 0;
  static unsigned long prevPulseTime = 0;
  static unsigned long lastCalc      = 0;

  if (millis() - lastCalc >= 200) {          // recalculate 5x per second
    lastCalc = millis();

    unsigned long cnt, lp;
    portENTER_CRITICAL(&timerMux);
    cnt = pulseCount;
    lp  = lastPulseTimeMicros;
    portEXIT_CRITICAL(&timerMux);

    if (lp == 0 || micros() - lp > 1500000) {
      motorRPM = 0.0;                        // no pulses for 1.5 s: stopped
      prevPulseTime = 0;
      prevCount = cnt;
    } else if (cnt != prevCount) {
      if (prevPulseTime != 0) {
        unsigned long dN = cnt - prevCount;
        unsigned long dT = lp - prevPulseTime;
        if (dT > 0) {
          float rpmNow = (dN * 60000000.0) / ((float)pulsesPerRev * (float)dT);
          if (rpmNow <= MAX_RPM * RPM_MARGIN) {            // reject impossible values
            motorRPM = (motorRPM < 1.0) ? rpmNow
                                        : (0.6 * motorRPM + 0.4 * rpmNow);
          }
        }
      }
      prevPulseTime = lp;
      prevCount = cnt;
    }
  }

  // Motor is ON if ANY of the three indicators says so
  isMotorOn = (motorRPM > RPM_ON_THRESHOLD ||
               motorCurrentA > CURRENT_ON_THRESHOLD ||
               vibrationG > VIB_ON_THRESHOLD);
}

void updateTemperature() {
  if (!tempProbeFound) return;

  float t = tempSensors.getTempC(tempProbe);
  if (t != DEVICE_DISCONNECTED_C && t != 85.00) {
    rawTempC   = t;
    tempValid  = true;
    motorTempC = t + tempOffsetC;
  }
  tempSensors.requestTemperatures();
}

// ==========================================
// 10. HEALTH DIAGNOSTIC & INDICATORS
// ==========================================

// Returns 0 = Good, 1 = Warning, 2 = Danger using limits multiplied by 'scale'
int computeLevel(float scale) {
  if (motorTempC    > TEMP_DANGER_C * scale ||
      vibrationG    > VIB_DANGER_G  * scale ||
      motorCurrentA > CURR_DANGER_A * scale) return 2;

  if (motorTempC    > TEMP_WARN_C * scale ||
      vibrationG    > VIB_WARN_G  * scale ||
      motorCurrentA > CURR_WARN_A * scale) return 1;

  return 0;
}

// Called every 500 ms.
//  - Raising: the limit must be exceeded ALARM_CONFIRM_COUNT checks in a row.
//  - Clearing: the value must fall below ALARM_CLEAR_FACTOR x limit (prevents chattering).
void evaluateHealth() {
  static int pending = 0;

  int up   = computeLevel(1.0);
  int keep = computeLevel(ALARM_CLEAR_FACTOR);

  if (up > healthLevel) {
    pending++;
    if (pending >= ALARM_CONFIRM_COUNT) {
      healthLevel = up;
      pending = 0;
    }
  } else {
    pending = 0;
    if (keep < healthLevel) healthLevel = keep;
  }

  if (healthLevel == 2)      healthStatus = "Danger";
  else if (healthLevel == 1) healthStatus = "Warning";
  else                       healthStatus = "Good";
}

void handleAlertIndicators() {
  unsigned long currentMillis = millis();

  if (healthLevel == 2) {
    // DANGER: red solid, continuous buzzer
    digitalWrite(BUZZER_PIN, HIGH);
    digitalWrite(LED_RED, HIGH);
    digitalWrite(LED_BLUE, LOW);
  }
  else if (healthLevel == 1) {
    // WARNING: red/blue alternate every 250 ms, 30 ms beep at the start of each 500 ms cycle
    unsigned long cycleTime = currentMillis % 500;

    if (cycleTime < 250) {
      digitalWrite(LED_RED, HIGH);
      digitalWrite(LED_BLUE, LOW);
    } else {
      digitalWrite(LED_RED, LOW);
      digitalWrite(LED_BLUE, HIGH);
    }

    digitalWrite(BUZZER_PIN, cycleTime < 30 ? HIGH : LOW);
  }
  else {
    // GOOD: blue solid, buzzer off
    digitalWrite(BUZZER_PIN, LOW);
    digitalWrite(LED_RED, LOW);
    digitalWrite(LED_BLUE, HIGH);
  }
}

// ==========================================
// 11. OLED RENDERING ENGINE
// ==========================================
void updateOLED() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  display.setCursor(0, 0);
  display.print("Motor State : ");
  display.println(isMotorOn ? "ON" : "OFF");

  display.setCursor(0, 10);
  display.print("RPM         : ");
  display.println(motorRPM, 0);

  display.setCursor(0, 20);
  display.print("Current     : ");
  display.print(motorCurrentA, 2);
  display.println(" A");

  display.setCursor(0, 30);
  display.print("Vibration   : ");
  display.print(vibrationG, 3);
  display.println(" g");

  display.setCursor(0, 40);
  display.print("Temperature : ");
  if (tempValid) {
    display.print(motorTempC, 1);
    display.write(247);
    display.println("C");
  } else {
    display.println("--");
  }

  display.setCursor(0, 50);
  display.print("Health      : ");
  display.println(healthStatus);

  display.display();
}

// ==========================================
// 12. MAIN EXECUTION LOOP
// ==========================================
void loop() {
  server.handleClient();
  handleSerial();

  unsigned long currentMillis = millis();

  readVibration();
  processRPM();
  handleAlertIndicators();

  if (currentMillis - lastAnalogRead >= 100) {
    lastAnalogRead = currentMillis;
    readCurrent();
  }

  if (currentMillis - lastTempRequest >= 2000) {
    lastTempRequest = currentMillis;
    updateTemperature();
  }

  if (currentMillis - lastOledUpdate >= 500) {
    lastOledUpdate = currentMillis;
    evaluateHealth();
    updateOLED();
  }

  if (debugOn && currentMillis - lastDebugPrint >= 1000) {
    lastDebugPrint = currentMillis;
    Serial.printf("pin=%.0fmV zero=%.0fmV rawA=%.3f | pulses=%lu RPM=%.0f | vib=%.3fg | T=%.1fC | %s | %s\n",
                  rawPinMv, currentZeroPinMv, rawCurrentA, getPulseCount(), motorRPM,
                  vibrationG, motorTempC, isMotorOn ? "ON" : "OFF", healthStatus.c_str());
  }
}