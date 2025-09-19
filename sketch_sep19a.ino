/*
  ESP32 Energy % Monitor (AC measured, DC = remainder)
  - AC power via PZEM-004T (Serial2: RX2=16, TX2=17)
  - DC power = TOTAL_LOAD - AC
  - Send %AC, %DC via MQTT
*/

#include <WiFi.h>
#include <PubSubClient.h>
#include "PZEM004Tv30.h"

/* --- WiFi / MQTT --- */
const char* WIFI_SSID   = "YOUR_SSID";
const char* WIFI_PASS   = "YOUR_PASS";

const char* MQTT_SERVER = "mqtt.example.com";
const uint16_t MQTT_PORT = 1883;
const char* MQTT_USER   = "mqtt_user";    // ถ้าไม่ใช้ใส่ ""
const char* MQTT_PASSWD = "mqtt_pass";    // ถ้าไม่ใช้ใส่ ""
const char* MQTT_TOPIC  = "home/energy";

/* --- Constant --- */
const float TOTAL_LOAD_WATTS = 900.0;   // โหลดรวม
const unsigned long PUBLISH_INTERVAL_MS = 5000;

/* --- PZEM --- */
#define PZEM_RX_PIN 16
#define PZEM_TX_PIN 17
HardwareSerial PZEMSerial(2);
PZEM004Tv30 pzem(PZEMSerial, PZEM_RX_PIN, PZEM_TX_PIN);

/* --- Network --- */
WiFiClient espClient;
PubSubClient mqttClient(espClient);

unsigned long lastPublish = 0;

/* --- Functions --- */
void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Connecting WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected: " + WiFi.localIP().toString());
}

void connectMQTT() {
  mqttClient.setServer(MQTT_SERVER, MQTT_PORT);
  while (!mqttClient.connected()) {
    Serial.print("Connecting MQTT...");
    if (mqttClient.connect("ESP32_Energy", MQTT_USER, MQTT_PASSWD)) {
      Serial.println("connected");
    } else {
      Serial.print(" failed, rc=");
      Serial.print(mqttClient.state());
      Serial.println(" retrying in 3s");
      delay(3000);
    }
  }
}

void publishEnergy(float acW) {
  if (isnan(acW) || acW < 0) acW = 0.0;
  if (acW > TOTAL_LOAD_WATTS) acW = TOTAL_LOAD_WATTS;

  float dcW = TOTAL_LOAD_WATTS - acW;

  float acPct = (acW / TOTAL_LOAD_WATTS) * 100.0;
  float dcPct = (dcW / TOTAL_LOAD_WATTS) * 100.0;

  char payload[200];
  snprintf(payload, sizeof(payload),
    "{\"ac_w\":%.2f,\"dc_w\":%.2f,\"ac_pct\":%.1f,\"dc_pct\":%.1f}",
    acW, dcW, acPct, dcPct);

  Serial.println(payload);

  if (!mqttClient.connected()) connectMQTT();
  mqttClient.publish(MQTT_TOPIC, payload);
}

/* --- Setup --- */
void setup() {
  Serial.begin(115200);

  // Init UART2 for PZEM
  PZEMSerial.begin(9600, SERIAL_8N1, PZEM_RX_PIN, PZEM_TX_PIN);

  connectWiFi();
  connectMQTT();

  lastPublish = millis();
}

/* --- Loop --- */
void loop() {
  mqttClient.loop();

  if (millis() - lastPublish >= PUBLISH_INTERVAL_MS) {
    lastPublish = millis();

    float acW = pzem.power();  // อ่านค่า AC
    if (isnan(acW)) {
      Serial.println("Error reading PZEM");
      acW = 0.0;
    }

    publishEnergy(acW);
  }
}
