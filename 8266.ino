#include <ESP8266WiFi.h>
#include <PubSubClient.h>

WiFiClient espClient;
PubSubClient client(espClient);

String ssid, pass, broker, topic, clientId;
bool configured = false;
bool ready = false;

unsigned long lastMQTTTry = 0;

void setup() {
  Serial.begin(115200);
  WiFi.mode(WIFI_OFF);
  WiFi.forceSleepBegin();
  delay(1);
}

void loop() {
  if (configured && WiFi.status() == WL_CONNECTED && !client.connected()) {
    if (millis() - lastMQTTTry > 5000) {
      lastMQTTTry = millis();
      connectMQTT();
    }
  }

  if (client.connected()) client.loop();

  if (Serial.available()) {
    String s = Serial.readStringUntil('\n');
    s.trim();
    if (s.length()) process(s);
  }
}

void process(String s) {
  int c = s.indexOf(',');
  String cmd = c < 0 ? s : s.substring(0, c);
  String p   = c < 0 ? "" : s.substring(c + 1);

  if (cmd == "CONF") config(p);
  else if (cmd == "CHECK") report();
  else if (cmd == "PUB") publish(p);
}

void config(String p) {
  int i[4];
  i[0] = p.indexOf(',');
  for (int k = 1; k < 4; k++) i[k] = p.indexOf(',', i[k - 1] + 1);
  if (i[3] < 0) return;

  ssid = p.substring(0, i[0]);
  pass = p.substring(i[0] + 1, i[1]);
  broker = p.substring(i[1] + 1, i[2]);
  topic = p.substring(i[2] + 1, i[3]);
  clientId = p.substring(i[3] + 1);

  configured = true;
  connectWiFi();
}

void connectWiFi() {
  WiFi.forceSleepWake();
  delay(1);
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid.c_str(), pass.c_str());

  unsigned long t = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t < 15000) {
    delay(500);
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("STATUS:WIFI_OK");
    client.setServer(broker.c_str(), 1883);
    connectMQTT();
  }
}

void connectMQTT() {
  if (clientId == "") clientId = "ESP-" + String(ESP.getChipId(), HEX);

  if (client.connect(clientId.c_str())) {
    ready = true;
    Serial.println("STATUS:MQTT_OK");
    Serial.println("STATUS:READY");
  } else {
    ready = false;
    Serial.println("ERROR:MQTT");
  }
}

void report() {
  if (WiFi.status() == WL_CONNECTED && client.connected()) {
    Serial.println("STATUS:READY");
  } else {
    Serial.println("STATUS:NOT_READY");
  }
}

void publish(String p) {
  if (!ready) {
    Serial.println("STATUS:NOT_READY");
    return;
  }

  int i = p.indexOf("SEQ=");
  int j = p.indexOf(',', i);
  int seq = p.substring(i + 4, j).toInt();

  if (client.publish(topic.c_str(), p.c_str())) {
    Serial.print("ACK,SEQ=");
    Serial.println(seq);
  } else {
    Serial.println("ERROR:PUB");
    ready = false;
  }
}
