
#include <WiFi.h>
#include <PubSubClient.h>
#include <DHTesp.h>
#include <ESP32Servo.h>

// =================================
// GPIO PIN
// =================================
#define DHT_PIN       4
#define SWITCH_PIN    13
#define RED_LED       18
#define BLUE_LED      19
#define SERVO_PIN     21

// =================================
// OBJECTS
// =================================
DHTesp dht;
Servo eggServo;

WiFiClient espClient;
PubSubClient mqtt(espClient);

// =================================
// WIFI
// =================================
const char* ssid = "Wokwi-GUEST";
const char* password = "";

// =================================
// MQTT
// =================================
const char* mqttServer = "broker.hivemq.com";
const int mqttPort = 1883;
const char* mqttTopic = "unikl/smb36103/incubator/demo01";

// =================================
// VARIABLES
// =================================
float temperature = 0;
float humidity = 0;

bool phase1 = true;
bool servoPosition = false;

unsigned long previousSensor = 0;
unsigned long previousServo = 0;
unsigned long previousMQTT = 0;
unsigned long lowHumidityStart = 0;

const unsigned long sensorInterval = 2000;
const unsigned long servoInterval = 5000;
const unsigned long mqttInterval = 2000;

// =================================
// WIFI CONNECTION
// =================================
void connectWiFi() {
  Serial.print("Connecting to WiFi");

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWiFi Connected!");
}

// =================================
// MQTT CONNECTION
// =================================
void reconnectMQTT() {
  while (!mqtt.connected()) {
    Serial.print("Connecting to MQTT...");

    String clientID = "ESP32-Incubator-" + String(random(10000));

    if (mqtt.connect(clientID.c_str())) {
      Serial.println("MQTT Connected!");
    } else {
      Serial.print("Failed, state = ");
      Serial.println(mqtt.state());
      delay(2000);
    }
  }
}

// =================================
// SETUP
// =================================
void setup() {
  Serial.begin(115200);

  // DHT22
  dht.setup(DHT_PIN, DHTesp::DHT22);

  // Slide switch
  pinMode(SWITCH_PIN, INPUT);

  // LEDs
  pinMode(RED_LED, OUTPUT);
  pinMode(BLUE_LED, OUTPUT);

  digitalWrite(RED_LED, LOW);
  digitalWrite(BLUE_LED, LOW);

  // Servo
  eggServo.setPeriodHertz(50);
  eggServo.attach(SERVO_PIN, 500, 2400);
  eggServo.write(45);

  // WiFi
  connectWiFi();

  // MQTT
  mqtt.setServer(mqttServer, mqttPort);

  Serial.println("==============================");
  Serial.println("CHICKEN EGG INCUBATOR SYSTEM");
  Serial.println("==============================");
}

// =================================
// MAIN LOOP
// =================================
void loop() {

  if (!mqtt.connected()) {
    reconnectMQTT();
  }

  mqtt.loop();

  unsigned long now = millis();

  // =================================
  // PHASE SELECTION
  // =================================

  phase1 = (digitalRead(SWITCH_PIN) == HIGH);

  float targetTemp;
  float minimumHumidity;
  String phaseName;

  if (phase1) {
    targetTemp = 39.0;
    minimumHumidity = 55.0;
    phaseName = "Phase 1";
  } else {
    targetTemp = 37.0;
    minimumHumidity = 70.0;
    phaseName = "Phase 2";
  }

  // =================================
  // READ DHT22
  // =================================

  if (now - previousSensor >= sensorInterval) {

    previousSensor = now;

    TempAndHumidity data = dht.getTempAndHumidity();

    if (isnan(data.temperature) || isnan(data.humidity)) {
      Serial.println("DHT22 Reading Failed!");
      return;
    }

    temperature = data.temperature;
    humidity = data.humidity;

    Serial.println("------------------------------");
    Serial.print("Temperature: ");
    Serial.print(temperature);
    Serial.println(" C");

    Serial.print("Humidity: ");
    Serial.print(humidity);
    Serial.println(" %");

    Serial.print("Phase: ");
    Serial.println(phaseName);
  }

  // =================================
  // HEATER AND FAN CONTROL
  // =================================

  if (temperature < targetTemp) {

    digitalWrite(RED_LED, HIGH);
    digitalWrite(BLUE_LED, LOW);

  } else if (temperature > targetTemp) {

    digitalWrite(RED_LED, LOW);
    digitalWrite(BLUE_LED, HIGH);

  } else {

    digitalWrite(RED_LED, LOW);
    digitalWrite(BLUE_LED, LOW);
  }

  // =================================
  // SERVO CONTROL
  // =================================

  if (phase1) {

    if (now - previousServo >= servoInterval) {

      previousServo = now;
      servoPosition = !servoPosition;

      if (servoPosition) {
        eggServo.write(135);
        Serial.println("Servo: 135 degrees");
      } else {
        eggServo.write(45);
        Serial.println("Servo: 45 degrees");
      }
    }

  } else {

    eggServo.write(90);
    servoPosition = false;
  }

  // =================================
  // LOW HUMIDITY ALARM
  // =================================

  bool lowHumidity = humidity < minimumHumidity;

  if (lowHumidity) {

    if (lowHumidityStart == 0) {
      lowHumidityStart = now;
    }

    if (now - lowHumidityStart >= 10000) {
      Serial.println("WARNING: LOW HUMIDITY!");
    }

  } else {
    lowHumidityStart = 0;
  }

  // =================================
  // MQTT PUBLISH
  // =================================

  if (now - previousMQTT >= mqttInterval) {

    previousMQTT = now;

    String heaterStatus =
      digitalRead(RED_LED) ? "ON" : "OFF";

    String fanStatus =
      digitalRead(BLUE_LED) ? "ON" : "OFF";

    String servoStatus =
      phase1 ? "ACTIVE" : "STOPPED";

    String payload = "{";

    payload += "\"temperature\":" + String(temperature, 1);
    payload += ",\"humidity\":" + String(humidity, 1);
    payload += ",\"phase\":\"" + phaseName + "\"";
    payload += ",\"heater\":\"" + heaterStatus + "\"";
    payload += ",\"fan\":\"" + fanStatus + "\"";
    payload += ",\"servo\":\"" + servoStatus + "\"";
    payload += ",\"lowHumidity\":\"";
    payload += lowHumidity ? "YES" : "NO";
    payload += "\"}";

    mqtt.publish(mqttTopic, payload.c_str());

    Serial.println("MQTT DATA:");
    Serial.println(payload);
  }

  delay(100);
}
