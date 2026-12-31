
#include <WiFi.h>
#include <PubSubClient.h>
#include <DHTesp.h>
#include <ESP32Servo.h>

// ========================================
// STUDENT INFORMATION
// ========================================
const char* studentName = "NURUL NOR AIMAN";
const char* studentID = "54220225029";

// ========================================
// GPIO PIN CONFIGURATION
// ========================================
#define DHT_PIN       27
#define SWITCH_PIN    32
#define RED_LED       25
#define BLUE_LED      26
#define SERVO_PIN     33

// ========================================
// OBJECT DECLARATION
// ========================================
DHTesp dht;
Servo eggServo;

WiFiClient espClient;
PubSubClient mqtt(espClient);

// ========================================
// WIFI CONFIGURATION
// ========================================
const char* ssid = "Wokwi-GUEST";
const char* password = "";

// ========================================
// MQTT CONFIGURATION
// ========================================
const char* mqttServer = "broker.hivemq.com";
const int mqttPort = 1883;

const char* mqttTopic =
"unikl/smb36103/incubator/demo01";

// ========================================
// SENSOR VARIABLES
// ========================================
float temperature = 0.0;
float humidity = 0.0;

float targetTemp = 39.0;
float minimumHumidity = 55.0;

bool phase1 = true;
bool servoPosition = false;
bool sensorValid = false;

String phaseName = "Phase 1";

// ========================================
// TIMER VARIABLES
// ========================================
unsigned long previousSensor = 0;
unsigned long previousServo = 0;
unsigned long previousMQTT = 0;

unsigned long lowHumidityStart = 0;

const unsigned long sensorInterval = 2000;
const unsigned long servoInterval = 5000;
const unsigned long mqttInterval = 2000;
const unsigned long alarmDelay = 10000;

// ========================================
// WIFI CONNECTION
// ========================================
void connectWiFi() {

  Serial.println();
  Serial.println("Connecting to WiFi...");

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {

    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.println("WiFi Connected!");

  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());
}

// ========================================
// MQTT CONNECTION
// ========================================
void reconnectMQTT() {

  while (!mqtt.connected()) {

    Serial.print("Connecting to MQTT...");

    String clientID =
    "ESP32-Incubator-" + String(random(10000));

    if (mqtt.connect(clientID.c_str())) {

      Serial.println("MQTT Connected!");

    } else {

      Serial.print("MQTT Failed. State: ");
      Serial.println(mqtt.state());

      delay(2000);
    }
  }
}

// ========================================
// PHASE SELECTION
// ========================================
void selectPhase() {

  bool newPhase1 =
  (digitalRead(SWITCH_PIN) == HIGH);

  if (newPhase1 != phase1) {

    phase1 = newPhase1;

    previousServo = millis();
    servoPosition = false;

    Serial.println();
    Serial.println("PHASE CHANGED!");
  }

  if (phase1) {

    targetTemp = 39.0;
    minimumHumidity = 55.0;
    phaseName = "Phase 1";

  } else {

    targetTemp = 37.0;
    minimumHumidity = 70.0;
    phaseName = "Phase 2";
  }
}

// ========================================
// READ DHT22 SENSOR
// ========================================
void readSensor() {

  unsigned long now = millis();

  if (now - previousSensor >= sensorInterval) {

    previousSensor = now;

    TempAndHumidity data =
    dht.getTempAndHumidity();

    if (isnan(data.temperature) ||
        isnan(data.humidity)) {

      Serial.println("DHT22 Reading Failed!");

      sensorValid = false;
      return;
    }

    temperature = data.temperature;
    humidity = data.humidity;

    sensorValid = true;

    Serial.println();
    Serial.println("==============================");

    Serial.print("Temperature: ");
    Serial.print(temperature);
    Serial.println(" C");

    Serial.print("Humidity: ");
    Serial.print(humidity);
    Serial.println(" %");

    Serial.print("Incubation Phase: ");
    Serial.println(phaseName);

    Serial.println("==============================");
  }
}

// ========================================
// HEATER AND VENTILATION FAN CONTROL
// ========================================
void controlTemperature() {

  if (!sensorValid) {

    digitalWrite(RED_LED, LOW);
    digitalWrite(BLUE_LED, LOW);

    return;
  }

  // Temperature below target
  if (temperature < targetTemp) {

    digitalWrite(RED_LED, HIGH);
    digitalWrite(BLUE_LED, LOW);

    Serial.println("HEATER: ON");
    Serial.println("VENTILATION FAN: OFF");
  }

  // Temperature above target
  else if (temperature > targetTemp) {

    digitalWrite(RED_LED, LOW);
    digitalWrite(BLUE_LED, HIGH);

    Serial.println("HEATER: OFF");
    Serial.println("VENTILATION FAN: ON");
  }

  // Temperature reaches target
  else {

    digitalWrite(RED_LED, LOW);
    digitalWrite(BLUE_LED, LOW);

    Serial.println("HEATER: OFF");
    Serial.println("VENTILATION FAN: OFF");
  }
}

// ========================================
// SERVO MOTOR CONTROL
// ========================================
void controlServo() {

  unsigned long now = millis();

  // PHASE 1: Automatic egg turning
  if (phase1) {

    if (now - previousServo >= servoInterval) {

      previousServo = now;

      servoPosition = !servoPosition;

      if (servoPosition) {

        eggServo.write(135);

        Serial.println("SERVO: 135 DEGREES");

      } else {

        eggServo.write(45);

        Serial.println("SERVO: 45 DEGREES");
      }
    }
  }

  // PHASE 2: Servo stops at 90 degrees
  else {

    eggServo.write(90);

    servoPosition = false;
  }
}

// ========================================
// LOW HUMIDITY ALARM
// ========================================
bool checkHumidityAlarm() {

  unsigned long now = millis();

  if (!sensorValid) {

    lowHumidityStart = 0;
    return false;
  }

  bool lowHumidity =
  (humidity < minimumHumidity);

  if (lowHumidity) {

    if (lowHumidityStart == 0) {

      lowHumidityStart = now;
    }

    unsigned long duration =
    now - lowHumidityStart;

    if (duration >= alarmDelay) {

      Serial.println();
      Serial.println("!!! LOW HUMIDITY ALARM !!!");

      Serial.print("Humidity: ");
      Serial.print(humidity);
      Serial.println(" %");

      Serial.println("WARNING: HUMIDITY BELOW MINIMUM!");
      
      return true;
    }

  } else {

    lowHumidityStart = 0;
  }

  return false;
}

// ========================================
// MQTT DATA PUBLISH
// ========================================
void publishMQTT(bool alarmActive) {

  unsigned long now = millis();

  if (now - previousMQTT >= mqttInterval) {

    previousMQTT = now;

    if (!sensorValid) {
      return;
    }

    String heaterStatus =
    digitalRead(RED_LED) ? "ON" : "OFF";

    String fanStatus =
    digitalRead(BLUE_LED) ? "ON" : "OFF";

    String servoStatus =
    phase1 ? "ACTIVE" : "STOPPED";

    bool lowHumidity =
    humidity < minimumHumidity;

    unsigned long alarmDuration = 0;

    if (lowHumidity && lowHumidityStart != 0) {

      alarmDuration =
      (now - lowHumidityStart) / 1000;
    }

    // JSON PAYLOAD
    String payload = "{";

    payload += "\"temperature\":";
    payload += String(temperature, 1);

    payload += ",\"humidity\":";
    payload += String(humidity, 1);

    payload += ",\"phase\":\"";
    payload += phaseName;
    payload += "\"";

    payload += ",\"heater\":\"";
    payload += heaterStatus;
    payload += "\"";

    payload += ",\"fan\":\"";
    payload += fanStatus;
    payload += "\"";

    payload += ",\"servo\":\"";
    payload += servoStatus;
    payload += "\"";

    payload += ",\"lowHumidity\":\"";
    payload += lowHumidity ? "YES" : "NO";
    payload += "\"";

    payload += ",\"alarm\":\"";
    payload += alarmActive ? "ACTIVE" : "NORMAL";
    payload += "\"";

    payload += ",\"alarmDuration\":";
    payload += String(alarmDuration);

    payload += "}";

    mqtt.publish(mqttTopic, payload.c_str());

    Serial.println();
    Serial.println("MQTT DATA PUBLISHED:");
    Serial.println(payload);
  }
}

// ========================================
// SETUP
// ========================================
void setup() {

  Serial.begin(115200);

  Serial.println();
  Serial.println("================================");
  Serial.println("   IoT CHICKEN EGG INCUBATOR");
  Serial.println("================================");

  Serial.print("NAME: ");
  Serial.println(studentName);

  Serial.print("STUDENT ID: ");
  Serial.println(studentID);

  Serial.println("================================");

  // DHT22 INITIALIZATION
  dht.setup(DHT_PIN, DHTesp::DHT22);

  // SLIDE SWITCH
  pinMode(SWITCH_PIN, INPUT);

  // LED INITIALIZATION
  pinMode(RED_LED, OUTPUT);
  pinMode(BLUE_LED, OUTPUT);

  digitalWrite(RED_LED, LOW);
  digitalWrite(BLUE_LED, LOW);

  // SERVO INITIALIZATION
  eggServo.setPeriodHertz(50);

  eggServo.attach(SERVO_PIN, 500, 2400);

  eggServo.write(45);

  // INITIAL PHASE
  phase1 = (digitalRead(SWITCH_PIN) == HIGH);

  selectPhase();

  // WIFI CONNECTION
  connectWiFi();

  // MQTT INITIALIZATION
  mqtt.setServer(mqttServer, mqttPort);

  mqtt.setBufferSize(512);

  Serial.println();
  Serial.println("SYSTEM INITIALIZED!");
  Serial.println("Waiting for sensor readings...");
}

// ========================================
// MAIN LOOP
// ========================================
void loop() {

  // WIFI RECONNECTION
  if (WiFi.status() != WL_CONNECTED) {

    connectWiFi();
  }

  // MQTT RECONNECTION
  if (!mqtt.connected()) {

    reconnectMQTT();
  }

  mqtt.loop();

  // SELECT INCUBATION PHASE
  selectPhase();

  // READ TEMPERATURE AND HUMIDITY
  readSensor();

  // CONTROL HEATER AND FAN
  controlTemperature();

  // CONTROL SERVO MOTOR
  controlServo();

  // CHECK LOW HUMIDITY
  bool alarmActive = checkHumidityAlarm();

  // PUBLISH DATA TO NODE-RED
  publishMQTT(alarmActive);

  delay(100);
}
