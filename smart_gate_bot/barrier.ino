#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <Servo.h>

WiFiClient client;
Servo barrier;

const char* ssid = "Maria";
const char* password = "12345678";
const char* server = "http://172.20.10.2:5000";

bool alreadyOpened = false;

// фильтр датчика
int stableCount = 0;
bool hasObstacle = false;

void setup() {
  Serial.begin(115200);

  barrier.attach(D2);
  barrier.write(0);

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
 
  Serial.println("\nWiFi OK");
}

void loop() {

  readSensor();
  checkCommand();

  delay(1000);
}

void readSensor() {

  int val = analogRead(A0);

  Serial.print("RAW SENSOR: ");
  Serial.println(val);

  if (val > 650) {
    stableCount++;
  } else {
    stableCount = 0;
  }

  if (stableCount > 3) {
    hasObstacle = true;
  } else {
    hasObstacle = false;
  }

  Serial.print("OBSTACLE: ");
  Serial.println(hasObstacle);
}

void checkCommand() {

  HTTPClient http;
  http.begin(client, String(server) + "/esp/command");

  int code = http.GET();

  if (code == 200) {

    String resp = http.getString();

    Serial.print("CMD RAW: ");
    Serial.println(resp);

    if (resp.indexOf("OPEN") != -1 && hasObstacle && !alreadyOpened) {

      Serial.println(">>> OPEN BARRIER <<<");

      barrier.write(90);
      delay(4000);
      barrier.write(0);

      alreadyOpened = true;
    }

    if (resp.indexOf("NONE") != -1) {
      alreadyOpened = false;
    }
  }

  http.end();
}
