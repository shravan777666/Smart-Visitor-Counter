// --- 1. Define Pins and Wi-Fi Credentials ---
const int ENTRY_SENSOR_PIN = 34; // Entry sensor (Input-Only Pin)
const int EXIT_SENSOR_PIN = 21;  // Exit sensor (Standard GPIO)

// Your Wi-Fi network credentials
const char* ssid = "MCAIoTLab";
const char* password = "Ajce@2025";

// --- 2. Variables for Separate Counting ---
volatile int entryCount = 0;      
volatile int exitCount = 0;       
volatile int totalInside = 0;     // Total can be negative (or positive difference)
volatile bool entryTriggered = false;
volatile bool exitTriggered = false;
unsigned long lastEntryDebounceTime = 0; 
unsigned long lastExitDebounceTime = 0;  
const unsigned long debounceDelay = 200; // 200ms debounce

// --- 3. Server Details (Current Working IP) ---
const char* serverUrl = "https://iotmca.ajce.in/16551/webhook"; 

// --- 4. Data Transmission Variables ---
int lastSentEntry = 0;
int lastSentExit = 0;
int lastSentTotal = 0;
const long sendInterval = 10000;
long lastSendTime = 0;

// --- 5. Include Libraries ---
#include <WiFi.h>
#include <HTTPClient.h>

// --- 6. Function to Send Data to Server ---
void sendCountsToServer(int entries, int exits, int total) {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    http.begin(serverUrl);
    http.addHeader("Content-Type", "application/json");
    
    // Send all three counts
    String jsonPayload = "{\"entries\":" + String(entries) + 
                         ",\"exits\":" + String(exits) + 
                         ",\"total\":" + String(total) + "}";
    
    Serial.print("Sending JSON: ");
    Serial.println(jsonPayload);
    
    int httpResponseCode = http.POST(jsonPayload);
    
    if (httpResponseCode > 0) {
      Serial.print("[HTTP] POST Success. Response code: ");
      Serial.println(httpResponseCode);
      String response = http.getString();
      Serial.print("Response: ");
      Serial.println(response);
    } else {
      Serial.print("[HTTP] POST Error. Code: ");
      Serial.println(httpResponseCode);
    }
    http.end();
  } else {
    Serial.println("[HTTP] Wi-Fi not connected. Skipping data send.");
  }
}

// --- 7. Interrupt Service Routines ---
void IRAM_ATTR handleEntrySensor() {
  if ((millis() - lastEntryDebounceTime) > debounceDelay) {
    entryTriggered = true;
    lastEntryDebounceTime = millis();
  }
}

void IRAM_ATTR handleExitSensor() {
  if ((millis() - lastExitDebounceTime) > debounceDelay) {
    exitTriggered = true;
    lastExitDebounceTime = millis();
  }
}

// --- 8. Setup Function (Fixed GPIO Mode) ---
void setup() {
  Serial.begin(115200);

  // CRITICAL: External 10k ohm pull-up resistors are REQUIRED on both pins now.
  pinMode(ENTRY_SENSOR_PIN, INPUT); 
  pinMode(EXIT_SENSOR_PIN, INPUT);
  
  attachInterrupt(digitalPinToInterrupt(ENTRY_SENSOR_PIN), handleEntrySensor, FALLING);
  attachInterrupt(digitalPinToInterrupt(EXIT_SENSOR_PIN), handleExitSensor, FALLING);

  Serial.println("\n🚀 Smart Visitor Counter with Separate Entry/Exit");
  Serial.println("📍 Entry Sensor → People Entering");
  Serial.println("📍 Exit Sensor → People Leaving");

  // Connect to Wi-Fi
  WiFi.begin(ssid, password);
  Serial.print("Connecting to Wi-Fi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\n✅ Connected to Wi-Fi!");
  Serial.print("📡 IP Address: ");
  Serial.println(WiFi.localIP());
}

// --- 9. Main Loop with Separate Counting ---
void loop() {
  // Handle Entry Sensor
  if (entryTriggered) {
    entryTriggered = false;
    entryCount++;
    totalInside = entryCount - exitCount; 
    
    Serial.println("🎯 ENTRY DETECTED → Person Entered");
    Serial.print("    👉 Entries: "); Serial.print(entryCount);
    Serial.print(" | Exits: "); Serial.print(exitCount);
    Serial.print(" | Total Inside: "); Serial.println(totalInside);
  }

  // Handle Exit Sensor
  if (exitTriggered) {
    exitTriggered = false;
    exitCount++;
    totalInside = entryCount - exitCount; 
    
    Serial.println("🎯 EXIT DETECTED → Person Left");
    Serial.print("    👉 Entries: "); Serial.print(entryCount);
    Serial.print(" | Exits: "); Serial.print(exitCount);
    Serial.print(" | Total Inside: "); Serial.println(totalInside);
  }

  // --- Data Sending Logic ---
  bool countsChanged = (entryCount != lastSentEntry) || 
                       (exitCount != lastSentExit) || 
                       (totalInside != lastSentTotal);
  
  if (countsChanged) {
    Serial.println("🔄 Counts changed - Sending to server");
    sendCountsToServer(entryCount, exitCount, totalInside);
    lastSentEntry = entryCount;
    lastSentExit = exitCount;
    lastSentTotal = totalInside;
    lastSendTime = millis();
  }
  else if (millis() - lastSendTime > sendInterval) {
    Serial.println("⏰ Periodic update - Sending counts");
    sendCountsToServer(entryCount, exitCount, totalInside);
    lastSendTime = millis();
  }

  delay(10);
}