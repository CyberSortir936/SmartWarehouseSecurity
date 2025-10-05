#include <DHT.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

#define DHT_PIN 15
#define FLAME_PIN 13
#define DHTTYPE DHT22

const char* ssid = "SLAVENET";
const char* password = "threehundredbucks";

const char* serverURL = "https://json-server-o9z1.onrender.com/data/1"; // Update endpoint for the specific JSON file

float temperatureSum = 0.0;
float humiditySum = 0.0;
uint8_t fireCount = 0;
uint8_t sampleCount = 0;

DHT dht(DHT_PIN, DHTTYPE);
 
void connectWiFi() {
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print("Connecting to WiFi...");
    WiFi.begin(ssid, password);
    for (int i = 0; i < 10 && WiFi.status() != WL_CONNECTED; i++) {
      delay(500);
      Serial.print(".");
    }
  }
  Serial.println("\nWiFi connected!");
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());
}

void updateSensors() {
  float temp = dht.readTemperature();
  float hum = dht.readHumidity();
  bool fireStatus = digitalRead(FLAME_PIN);

  if (!isnan(temp) && !isnan(hum)) { // Validate readings
    temperatureSum += temp;
    humiditySum += hum;
    fireCount += fireStatus;
    sampleCount++;
  } else {
    Serial.println("Failed to read from DHT sensor!");
  }
}

void updateServerData(float avgTemp, float avgHum, bool notOnFire) {
  if (WiFi.status() != WL_CONNECTED) {
    connectWiFi();
  }

  HTTPClient client;
  client.begin(serverURL);
  client.addHeader("Content-Type", "application/json");

  // Create JSON payload
  StaticJsonDocument<200> jsonDoc;
  jsonDoc["temperature"] = avgTemp;
  jsonDoc["humidity"] = avgHum;
  jsonDoc["notOnFire"] = notOnFire;

  String jsonPayload;
  serializeJson(jsonDoc, jsonPayload);

  Serial.println("Updating JSON file on server...");
  Serial.println("Payload: " + jsonPayload);

  // Send HTTP PUT request
  int httpCode = client.PUT(jsonPayload);

  if (httpCode > 0) {
    Serial.println("HTTP PUT successful!");
    Serial.println("Response Code: " + String(httpCode));
    String responsePayload = client.getString();
    Serial.println("Response: " + responsePayload);
  } else {
    Serial.println("Error in HTTP PUT. Code: " + String(httpCode));
  }

  client.end();
}

void setup() {
  Serial.begin(115200);
  dht.begin();
  pinMode(FLAME_PIN, INPUT);
  
  Serial.println("Initializing...");
  connectWiFi();
}

void loop() {
  static unsigned long lastUpdateTime = 0;
  static unsigned long lastSendTime = 0;

  // Update sensors every second
  if (millis() - lastUpdateTime >= 1000) {
    lastUpdateTime = millis();
    updateSensors();
  }

  // Update server data every 10 seconds
  if (millis() - lastSendTime >= 10000) {
    lastSendTime = millis();

    if (sampleCount > 0) {
      float avgTemperature = temperatureSum / sampleCount;
      float avgHumidity = humiditySum / sampleCount;
      bool avgNotOnFire = (fireCount > sampleCount / 2);

      Serial.println("Sending Data to Update Server:");
      Serial.printf("Avg Temp: %.2f, Avg Humidity: %.2f, Not On Fire: %s\n",
                    avgTemperature, avgHumidity, avgNotOnFire ? "True" : "False");

      updateServerData(avgTemperature, avgHumidity, avgNotOnFire);

      // Reset accumulators
      temperatureSum = 0.0;
      humiditySum = 0.0;
      fireCount = 0;
      sampleCount = 0;
    } else {
      Serial.println("No valid samples collected. Skipping data update.");
    }
  }
}
