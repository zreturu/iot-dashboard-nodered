#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>

// ===== WiFi (Wokwi) =====
const char* WIFI_SSID = "Wokwi-GUEST";
const char* WIFI_PASS = "";

// ===== MQTT =====
const char* MQTT_SERVER = "broker.hivemq.com";
const int   MQTT_PORT   = 1883;

const char* TOPIC_SUHU  = "iot/2410020092/sensor/suhu";
const char* TOPIC_RELAY = "iot/2410020092/aktuator/relay";
const char* TOPIC_PWM   = "iot/2410020092/aktuator/pwm";

// ===== Pin =====
#define DHT_PIN    4
#define DHT_TYPE   DHT22
#define RELAY_PIN  26
#define LED_PIN    2

// Relay aktif HIGH. Kalau modul relay kamu aktif LOW, tukar dua nilai ini.
#define RELAY_ON   HIGH
#define RELAY_OFF  LOW

// ===== PWM =====
#define PWM_FREQ 5000
#define PWM_RES  8   // 8 bit -> 0..255
#define PWM_CH   0   // dipakai di core ESP32 versi 2.x

DHT dht(DHT_PIN, DHT_TYPE);
WiFiClient espClient;
PubSubClient client(espClient);

unsigned long lastPublish = 0;
const unsigned long PUBLISH_INTERVAL = 3000; // 3 detik

void setPwm(int value) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(LED_PIN, value);
#else
  ledcWrite(PWM_CH, value);
#endif
}

void setupWiFi() {
  Serial.print("Menyambung ke WiFi");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS, 6);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi terhubung, IP: " + WiFi.localIP().toString());
}

void ensureWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;
  Serial.println("WiFi terputus, menyambung ulang...");
  WiFi.disconnect();
  delay(500);
  setupWiFi();
}

void callback(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  msg.trim();

  Serial.print("Pesan [");
  Serial.print(topic);
  Serial.print("]: ");
  Serial.println(msg);

  if (String(topic) == TOPIC_RELAY) {
    if (msg == "ON") {
      digitalWrite(RELAY_PIN, RELAY_ON);
      Serial.println("Relay: ON");
    } else if (msg == "OFF") {
      digitalWrite(RELAY_PIN, RELAY_OFF);
      Serial.println("Relay: OFF");
    }
  } else if (String(topic) == TOPIC_PWM) {
    int val = constrain(msg.toInt(), 0, 255);
    setPwm(val);
    Serial.print("PWM LED: ");
    Serial.println(val);
  }
}

void reconnectMQTT() {
  while (!client.connected()) {
    ensureWiFi();
    Serial.print("Menyambung ke MQTT...");
    String clientId = "esp32-2410020092-" + String(random(0xffff), HEX);
    if (client.connect(clientId.c_str())) {
      Serial.println("terhubung");
      client.subscribe(TOPIC_RELAY);
      client.subscribe(TOPIC_PWM);
    } else {
      Serial.print("gagal, rc=");
      Serial.print(client.state());
      Serial.println(" coba lagi 3 detik");
      delay(3000);
    }
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, RELAY_OFF);

#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(LED_PIN, PWM_FREQ, PWM_RES);
#else
  ledcSetup(PWM_CH, PWM_FREQ, PWM_RES);
  ledcAttachPin(LED_PIN, PWM_CH);
#endif
  setPwm(0);

  dht.begin();
  setupWiFi();
  client.setServer(MQTT_SERVER, MQTT_PORT);
  client.setCallback(callback);
  client.setKeepAlive(30);
  client.setSocketTimeout(5);
}

void loop() {
  ensureWiFi();
  if (!client.connected()) reconnectMQTT();
  client.loop();

  unsigned long now = millis();
  if (now - lastPublish >= PUBLISH_INTERVAL) {
    lastPublish = now;
    float t = dht.readTemperature();
    if (isnan(t)) {
      Serial.println("Gagal membaca DHT22");
      return;
    }
    char buf[10];
    dtostrf(t, 1, 1, buf);
    client.publish(TOPIC_SUHU, buf);
    Serial.print("Suhu dikirim: ");
    Serial.println(buf);
  }
}
