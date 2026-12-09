/*
  AgroBot - ESP32 Smart Soil & Water Management Prototype
  Based on the uploaded project presentation:
  - ESP32 controller
  - soil moisture, soil pH and temperature sensing
  - water-arrival/flow detection
  - automatic irrigation
  - remote robot movement and pump control through a local web page

  IMPORTANT:
  This is a starter prototype, not a verified copy of the original hardware.
  Confirm sensor types, pin assignments, motor driver and relay logic before powering.
  Do not connect a pump or motors directly to ESP32 GPIO pins.
*/

#include <WiFi.h>
#include <WebServer.h>
#include <DHT.h>

// ---------- Wi-Fi: replace with your own network ----------
const char* WIFI_SSID = "YOUR_WIFI_NAME";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";

// ---------- Pin assignments (change to match your wiring) ----------
#define SOIL_MOISTURE_PIN 34  // analog output from capacitive soil sensor
#define SOIL_PH_PIN       35  // analog output from pH interface board
#define DHT_PIN           4
#define DHT_TYPE          DHT22
#define WATER_FLOW_PIN    27  // digital pulse output, if using a flow sensor

// Relay module for pump. Set according to your relay board.
#define PUMP_RELAY_PIN    26
const bool RELAY_ACTIVE_LOW = true;

// L298N motor driver pins (remove/adjust if your robot uses another driver)
#define LEFT_IN1  16
#define LEFT_IN2  17
#define RIGHT_IN1 18
#define RIGHT_IN2 19
#define LEFT_EN   21
#define RIGHT_EN  22

// ---------- Calibration / control settings ----------
const int MOISTURE_DRY_RAW = 3200; // calibrate in dry soil
const int MOISTURE_WET_RAW = 1400; // calibrate in wet soil
const int MOISTURE_WATER_ON_PERCENT = 35;
const int MOISTURE_WATER_OFF_PERCENT = 55;
const float TEMP_WATER_ON_C = 35.0; // prototype threshold; tune for crop/environment
const unsigned long MAX_PUMP_RUNTIME_MS = 15000;
const unsigned long SENSOR_INTERVAL_MS = 2000;
const unsigned long FLOW_WINDOW_MS = 1000;

// Flow sensor calibration is sensor-specific; pulse count is shown only.
volatile unsigned long flowPulses = 0;

DHT dht(DHT_PIN, DHT_TYPE);
WebServer server(80);

int moistureRaw = 0;
int moisturePercent = 0;
int phRaw = 0;
float soilPH = NAN;
float temperatureC = NAN;
unsigned long lastSensorRead = 0;
unsigned long lastFlowCalc = 0;
unsigned long pumpStartedAt = 0;
unsigned long flowPulsesPerSecond = 0;
bool pumpOn = false;
String robotDirection = "stop";

void IRAM_ATTR flowPulseISR() {
  flowPulses++;
}

int readMoisturePercent(int raw) {
  // Sensor raw values vary. Calibration constants above must be measured.
  int pct = map(raw, MOISTURE_DRY_RAW, MOISTURE_WET_RAW, 0, 100);
  return constrain(pct, 0, 100);
}

float estimatePH(int raw) {
  /*
    pH sensors require calibration using buffer solutions and their own
    interface-board equation. This placeholder conversion is NOT universal.
    Replace it with your sensor's calibrated equation before using crop advice.
  */
  float voltage = (raw / 4095.0f) * 3.3f;
  return 7.0f + ((2.50f - voltage) * 3.0f);
}

void setPump(bool on) {
  pumpOn = on;
  digitalWrite(PUMP_RELAY_PIN,
               on ? (RELAY_ACTIVE_LOW ? LOW : HIGH)
                  : (RELAY_ACTIVE_LOW ? HIGH : LOW));
  if (on) pumpStartedAt = millis();
}

void stopRobot() {
  digitalWrite(LEFT_IN1, LOW); digitalWrite(LEFT_IN2, LOW);
  digitalWrite(RIGHT_IN1, LOW); digitalWrite(RIGHT_IN2, LOW);
  analogWrite(LEFT_EN, 0); analogWrite(RIGHT_EN, 0);
  robotDirection = "stop";
}

void moveRobot(const String& direction) {
  const int speed = 180; // 0-255; adjust for your motor driver/robot
  if (direction == "forward") {
    digitalWrite(LEFT_IN1, HIGH); digitalWrite(LEFT_IN2, LOW);
    digitalWrite(RIGHT_IN1, HIGH); digitalWrite(RIGHT_IN2, LOW);
  } else if (direction == "backward") {
    digitalWrite(LEFT_IN1, LOW); digitalWrite(LEFT_IN2, HIGH);
    digitalWrite(RIGHT_IN1, LOW); digitalWrite(RIGHT_IN2, HIGH);
  } else if (direction == "left") {
    digitalWrite(LEFT_IN1, LOW); digitalWrite(LEFT_IN2, HIGH);
    digitalWrite(RIGHT_IN1, HIGH); digitalWrite(RIGHT_IN2, LOW);
  } else if (direction == "right") {
    digitalWrite(LEFT_IN1, HIGH); digitalWrite(LEFT_IN2, LOW);
    digitalWrite(RIGHT_IN1, LOW); digitalWrite(RIGHT_IN2, HIGH);
  } else {
    stopRobot();
    return;
  }
  analogWrite(LEFT_EN, speed);
  analogWrite(RIGHT_EN, speed);
  robotDirection = direction;
}

String cropSuggestion() {
  // Simple illustrative rules, not agronomic validation.
  if (isnan(soilPH) || isnan(temperatureC)) return "Check pH/temperature sensor";
  if (soilPH < 5.5) return "Acidic soil: test soil and consult local crop guidance";
  if (soilPH > 8.0) return "Alkaline soil: test soil and consult local crop guidance";
  if (moisturePercent < 30) return "Soil is dry: consider irrigation";
  if (temperatureC > 35) return "High temperature: monitor crop and soil moisture";
  return "Conditions measured; choose crop using local soil/crop guidance";
}

void readSensors() {
  moistureRaw = analogRead(SOIL_MOISTURE_PIN);
  moisturePercent = readMoisturePercent(moistureRaw);
  phRaw = analogRead(SOIL_PH_PIN);
  soilPH = estimatePH(phRaw);
  temperatureC = dht.readTemperature();

  // Automatic irrigation: starts when soil is dry OR temperature is high.
  // Stops at the moisture target or after a safety timeout.
  if (!pumpOn &&
      (moisturePercent <= MOISTURE_WATER_ON_PERCENT ||
       (!isnan(temperatureC) && temperatureC >= TEMP_WATER_ON_C))) {
    setPump(true);
  }

  if (pumpOn) {
    if (moisturePercent >= MOISTURE_WATER_OFF_PERCENT ||
        millis() - pumpStartedAt >= MAX_PUMP_RUNTIME_MS) {
      setPump(false);
    }
  }
}

String statusJson() {
  String json = "{";
  json += "\"moisture_raw\":" + String(moistureRaw) + ",";
  json += "\"moisture_percent\":" + String(moisturePercent) + ",";
  json += "\"ph_raw\":" + String(phRaw) + ",";
  json += "\"ph_estimate\":" + (isnan(soilPH) ? String("null") : String(soilPH, 2)) + ",";
  json += "\"temperature_c\":" + (isnan(temperatureC) ? String("null") : String(temperatureC, 1)) + ",";
  json += "\"flow_pulses_per_second\":" + String(flowPulsesPerSecond) + ",";
  json += "\"pump_on\":" + String(pumpOn ? "true" : "false") + ",";
  json += "\"robot_direction\":\"" + robotDirection + "\",";
  json += "\"crop_advice\":\"" + cropSuggestion() + "\"";
  json += "}";
  return json;
}

const char PAGE[] PROGMEM = R"HTML(
<!doctype html><html><head><meta name="viewport" content="width=device-width,initial-scale=1">
<title>AgroBot</title>
<style>
body{font-family:Arial;margin:20px;background:#f4f7f1;color:#203020}
main{max-width:650px;margin:auto}section{background:white;padding:16px;margin:12px 0;border-radius:12px}
button{padding:12px 16px;margin:5px;border:0;border-radius:8px;background:#286b3b;color:white}
#status{white-space:pre-wrap}
</style></head><body><main><h1>AgroBot Dashboard</h1>
<section><h2>Sensor status</h2><div id="status">Loading...</div></section>
<section><h2>Robot movement</h2>
<button onclick="move('forward')">Forward</button><button onclick="move('backward')">Backward</button>
<button onclick="move('left')">Left</button><button onclick="move('right')">Right</button>
<button onclick="move('stop')">Stop</button></section>
<section><h2>Irrigation</h2><button onclick="pump('on')">Pump ON</button>
<button onclick="pump('off')">Pump OFF</button></section></main>
<script>
async function refresh(){try{let r=await fetch('/api/status');let d=await r.json();
document.getElementById('status').textContent=
`Soil moisture: ${d.moisture_percent}% (raw ${d.moisture_raw})\\n`+
`pH estimate: ${d.ph_estimate}\\nTemperature: ${d.temperature_c} °C\\n`+
`Water flow pulses/sec: ${d.flow_pulses_per_second}\\nPump: ${d.pump_on?'ON':'OFF'}\\n`+
`Robot: ${d.robot_direction}\\nAdvice: ${d.crop_advice}`;
}catch(e){document.getElementById('status').textContent='Cannot connect to AgroBot';}}
async function move(d){await fetch('/robot?dir='+d);refresh();}
async function pump(s){await fetch('/pump?state='+s);refresh();}
setInterval(refresh,2500);refresh();
</script></body></html>
)HTML";

void setupWebServer() {
  server.on("/", HTTP_GET, []() {
    server.send_P(200, "text/html", PAGE);
  });
  server.on("/api/status", HTTP_GET, []() {
    server.send(200, "application/json", statusJson());
  });
  server.on("/pump", HTTP_GET, []() {
    String state = server.arg("state");
    if (state == "on") setPump(true);
    else if (state == "off") setPump(false);
    server.send(200, "text/plain", pumpOn ? "Pump ON" : "Pump OFF");
  });
  server.on("/robot", HTTP_GET, []() {
    moveRobot(server.arg("dir"));
    server.send(200, "text/plain", robotDirection);
  });
  server.begin();
}

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);

  pinMode(PUMP_RELAY_PIN, OUTPUT);
  setPump(false);

  pinMode(LEFT_IN1, OUTPUT); pinMode(LEFT_IN2, OUTPUT);
  pinMode(RIGHT_IN1, OUTPUT); pinMode(RIGHT_IN2, OUTPUT);
  pinMode(LEFT_EN, OUTPUT); pinMode(RIGHT_EN, OUTPUT);
  stopRobot();

  pinMode(WATER_FLOW_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(WATER_FLOW_PIN), flowPulseISR, FALLING);
  dht.begin();

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to Wi-Fi");
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 20000) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("AgroBot dashboard: http://");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("Wi-Fi not connected. Check credentials and restart.");
  }

  setupWebServer();
  readSensors();
}

void loop() {
  server.handleClient();

  if (millis() - lastSensorRead >= SENSOR_INTERVAL_MS) {
    lastSensorRead = millis();
    readSensors();
    Serial.println(statusJson());
  }

  if (millis() - lastFlowCalc >= FLOW_WINDOW_MS) {
    lastFlowCalc = millis();
    noInterrupts();
    unsigned long pulses = flowPulses;
    flowPulses = 0;
    interrupts();
    flowPulsesPerSecond = pulses;
  }
}
