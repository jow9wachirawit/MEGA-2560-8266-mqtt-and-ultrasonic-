#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// Configuration Constants
const String MODULE_ID = "01"; 
const String WIFI_SSID = "";
const String WIFI_PASS = "";
const String MQTT_BROKER = "broker.hivemq.com";
const int    MQTT_PORT   = 1883; 
const String MQTT_TOPIC = "academic/cmu/mickey/" + MODULE_ID;
const String MQTT_CLIENT_ID = "Mega_Device_" + MODULE_ID;

const int SLEEP_SECONDS = 15; 

#define TRIG_PIN 11
#define ECHO_PIN 12
#define SCREEN_ADDRESS 0x3C 

Adafruit_SSD1306 display(128, 32, &Wire, -1);

long cm; 
String statusWiFi = "Wait";
String statusMQTT = "Wait";

void setup() {
  Serial.begin(9600);
  Serial3.begin(115200);
  Serial3.setTimeout(100);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  if(!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
    for(;;);
  }
  
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0,0);
  display.println("Booting System...");
  display.display();
  
  initESP();
}

void loop() {
  measureAverageDistance();
  
  statusWiFi = "Unknown";
  statusMQTT = "Unknown";

  sendDataToMQTT();
  listenForResponse();
  
  updateOLED();

  Serial.println("Job Done. Sleeping...");
  delay(SLEEP_SECONDS * 1000); 
}

void measureAverageDistance() {
  long totalCm = 0;
  int validReadings = 0;

  for(int i=0; i<5; i++) {
    digitalWrite(TRIG_PIN, LOW);
    delayMicroseconds(2);
    digitalWrite(TRIG_PIN, HIGH);
    delayMicroseconds(10);
    digitalWrite(TRIG_PIN, LOW);
    
    long duration = pulseIn(ECHO_PIN, HIGH, 30000); 
    
    if (duration > 0) {
      totalCm += (duration/2) / 29.1;
      validReadings++;
    }
    delay(50);
  }

  if (validReadings > 0) cm = totalCm / validReadings;
  else cm = 0;
  
  Serial.print("Avg Dist: "); Serial.println(cm);
}

void updateOLED() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0, 0);
  
  display.print("ID:"); display.print(MODULE_ID);
  display.print(" W:"); display.print(statusWiFi == "OK" ? "O" : "X");
  display.print(" M:"); display.print(statusMQTT == "OK" ? "O" : "X");

  display.setTextSize(2);
  display.setCursor(0, 16);
  display.print(cm);
  display.print(" cm");

  display.display();
}

void sendDataToMQTT() {
  while(Serial3.available()) Serial3.read();
  
  String payload = "ID:" + MODULE_ID + ",Dist:" + String(cm);
  Serial3.print("PUB,");
  Serial3.println(payload);
}

void listenForResponse() {
  unsigned long start = millis();
  bool taskSuccess = false;

  while(millis() - start < 4000) {
    if (Serial3.available()) {
      String s = Serial3.readStringUntil('\n');
      s.trim();
      
      if (s.length() > 0) {
         Serial.println("[ESP]: " + s);
         
         if (s == "STATUS:WIFI_OK") statusWiFi = "OK";
         else if (s == "STATUS:SENT_SUCCESS") { 
           statusWiFi = "OK"; 
           statusMQTT = "OK"; 
           taskSuccess = true; 
         }
         else if (s.startsWith("ERROR:WIFI")) statusWiFi = "Fail";
         else if (s.startsWith("ERROR:MQTT") || s.startsWith("ERROR:PUB")) statusMQTT = "Fail";
      }
    }
    if(taskSuccess) break; 
  }
}

void initESP() {
  // CONF Format: SSID,PASS,BROKER,PORT,TOPIC,ID
  String cmd = "CONF," + WIFI_SSID + "," + WIFI_PASS + "," + MQTT_BROKER + "," + String(MQTT_PORT) + "," + MQTT_TOPIC + "," + MQTT_CLIENT_ID;
  Serial3.println(cmd);
  
  unsigned long start = millis();
  while(millis() - start < 10000) {
     if (Serial3.available()) {
        String s = Serial3.readStringUntil('\n');
        s.trim();
        if(s == "STATUS:READY") {
           statusWiFi = "OK";
           statusMQTT = "OK";
           break;
        }
     }
  }
}