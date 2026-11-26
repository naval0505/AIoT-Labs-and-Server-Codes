
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <time.h>
#include <esp_system.h>
#include <mbedtls/gcm.h>

// ============================================================
// ESP32-S3 HONEYPOT ALERT DEMONSTRATION
//
// 1. Generates a simulated threat event
// 2. AES-256-GCM encrypts the alert locally for demonstration
// 3. Prints ciphertext, nonce and authentication tag
// 4. Sends a readable notification to Discord AND Telegram
//
// The local ciphertext is NOT transmitted to the messaging APIs.
// ============================================================

// -------------------- WIFI --------------------

const char* WIFI_SSID     = "YOUR_WIFI_SSID";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";

// -------------------- DISCORD --------------------

const char* DISCORD_WEBHOOK_URL =
  "YOUR_DISCORD_WEBHOOK_URL";

// -------------------- TELEGRAM --------------------

const char* TELEGRAM_BOT_TOKEN =
  "YOUR_TELEGRAM_BOT_TOKEN";

const char* TELEGRAM_CHAT_ID =
  "YOUR_TELEGRAM_CHAT_ID";

// -------------------- TIME --------------------

const char* NTP_SERVER = "pool.ntp.org";

const long GMT_OFFSET_SEC = 19800; // IST
const int DAYLIGHT_OFFSET_SEC = 0;

// -------------------- CONFIG --------------------

const unsigned long STATS_INTERVAL_MS = 30000;

// ============================================================
// AES-256-GCM DEMO KEY
// DEMONSTRATION ONLY. DO NOT REUSE THIS KEY.
// ============================================================

const uint8_t DEMO_AES_KEY[32] = {
  0x4A, 0x91, 0x2F, 0xD8, 0x63, 0xB0, 0x75, 0xC1,
  0x9E, 0x33, 0xF6, 0x08, 0xA2, 0x47, 0x5D, 0xBC,
  0xE7, 0x10, 0x89, 0x42, 0x6C, 0xD3, 0x51, 0xAF,
  0x28, 0xB5, 0x04, 0xCE, 0x7A, 0x66, 0x19, 0xF0
};

const size_t AES_KEY_LENGTH = 32;
const size_t AES_NONCE_LENGTH = 12;
const size_t AES_TAG_LENGTH = 16;

// ============================================================
// STATISTICS
// ============================================================

uint32_t alertsGenerated  = 0;
uint32_t alertsDelivered = 0;
uint32_t alertsFailed    = 0;

uint32_t discordDelivered = 0;
uint32_t discordFailed    = 0;

uint32_t telegramDelivered = 0;
uint32_t telegramFailed   = 0;

unsigned long lastStatsTime = 0;

// ============================================================
// THREAT STRUCTURE
// ============================================================

struct ThreatData {
  String deviceID;
  String timestamp;
  String eventType;
  String sourceIP;
  uint16_t destinationPort;
  float confidence;
  String action;
  bool simulated;
};

// ============================================================
// PRINT BYTE ARRAY AS HEX
// ============================================================

void printHex(const char* label, const uint8_t* data, size_t length) {
  Serial.print(label);

  for (size_t i = 0; i < length; i++) {
    if (data[i] < 0x10) {
      Serial.print('0');
    }

    Serial.print(data[i], HEX);
  }

  Serial.println();
}

// ============================================================
// LOCAL AES-256-GCM DEMONSTRATION
// ============================================================

bool demonstrateEncryption(const String& plaintext) {
  const size_t plaintextLength = plaintext.length();

  uint8_t nonce[AES_NONCE_LENGTH];
  uint8_t tag[AES_TAG_LENGTH];

  uint8_t ciphertext[512];
  uint8_t decrypted[513];

  if (plaintextLength == 0 || plaintextLength > sizeof(ciphertext)) {
    Serial.println("[AES] Invalid message length");
    return false;
  }

  // Generate a fresh random nonce for this demonstration
  esp_fill_random(nonce, sizeof(nonce));

  mbedtls_gcm_context gcm;
  mbedtls_gcm_init(&gcm);

  int result = mbedtls_gcm_setkey(
    &gcm,
    MBEDTLS_CIPHER_ID_AES,
    DEMO_AES_KEY,
    256
  );

  if (result != 0) {
    Serial.printf("[AES] Key setup failed: -0x%04X\n", -result);
    mbedtls_gcm_free(&gcm);
    return false;
  }

  // ---------------- ENCRYPT ----------------

  result = mbedtls_gcm_crypt_and_tag(
    &gcm,
    MBEDTLS_GCM_ENCRYPT,
    plaintextLength,
    nonce,
    sizeof(nonce),
    nullptr,
    0,
    reinterpret_cast<const uint8_t*>(plaintext.c_str()),
    ciphertext,
    sizeof(tag),
    tag
  );

  if (result != 0) {
    Serial.printf("[AES] Encryption failed: -0x%04X\n", -result);
    mbedtls_gcm_free(&gcm);
    return false;
  }

  // ---------------- DISPLAY ----------------

  Serial.println();
  Serial.println("==============================================");
  Serial.println("        AES-256-GCM ENCRYPTION DEMO");
  Serial.println("==============================================");

  Serial.println("\n[PLAINTEXT]");
  Serial.println(plaintext);

  Serial.println("\n[ALGORITHM]");
  Serial.println("AES-256-GCM");

  Serial.println("\n[PARAMETERS]");
  Serial.println("Key: 256-bit demonstration key");
  Serial.println("Nonce: 96 bits");
  Serial.println("Authentication tag: 128 bits");

  printHex("\n[NONCE] ", nonce, sizeof(nonce));

  printHex("\n[CIPHERTEXT] ", ciphertext, plaintextLength);

  printHex("\n[AUTH TAG] ", tag, sizeof(tag));

  // ---------------- VERIFY LOCALLY ----------------

  result = mbedtls_gcm_auth_decrypt(
    &gcm,
    plaintextLength,
    nonce,
    sizeof(nonce),
    nullptr,
    0,
    tag,
    sizeof(tag),
    ciphertext,
    decrypted
  );

  if (result != 0) {
    Serial.printf("[AES] Verification failed: -0x%04X\n", -result);
    mbedtls_gcm_free(&gcm);
    return false;
  }

  decrypted[plaintextLength] = '\0';

  bool matches = memcmp(
    decrypted,
    plaintext.c_str(),
    plaintextLength
  ) == 0;

  Serial.println("\n[LOCAL DECRYPTION TEST]");
  Serial.println("Authentication tag: VALID");
  Serial.println("Decryption: SUCCESS");

  Serial.print("Recovered plaintext: ");
  Serial.println(reinterpret_cast<char*>(decrypted));

  Serial.print("Original/recovered match: ");
  Serial.println(matches ? "YES" : "NO");

  Serial.println("\n[DEMO RESULT]");
  Serial.println("Encryption performed successfully.");
  Serial.println("Ciphertext displayed on Serial Monitor.");
  Serial.println("Ciphertext is not sent to Discord/Telegram.");
  Serial.println("==============================================");

  mbedtls_gcm_free(&gcm);

  return matches;
}

// ============================================================
// WIFI
// ============================================================

void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) {
    return;
  }

  Serial.println("\n[WiFi] Connecting...");

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long startTime = millis();

  while (WiFi.status() != WL_CONNECTED &&
         millis() - startTime < 20000) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n[WiFi] Connected");

    Serial.print("[WiFi] IP: ");
    Serial.println(WiFi.localIP());

    Serial.print("[WiFi] RSSI: ");
    Serial.print(WiFi.RSSI());
    Serial.println(" dBm");
  } else {
    Serial.println("\n[WiFi] Connection failed");
  }
}

// ============================================================
// TIME
// ============================================================

void initializeTime() {
  configTime(
    GMT_OFFSET_SEC,
    DAYLIGHT_OFFSET_SEC,
    NTP_SERVER
  );

  Serial.println("[TIME] Synchronizing...");

  struct tm timeInfo;

  if (getLocalTime(&timeInfo, 10000)) {
    Serial.println("[TIME] Synchronization successful");
  } else {
    Serial.println("[TIME] Synchronization failed");
  }
}

String getTimestamp() {
  struct tm timeInfo;

  if (!getLocalTime(&timeInfo, 1000)) {
    return "TIME_UNAVAILABLE";
  }

  char buffer[32];

  strftime(
    buffer,
    sizeof(buffer),
    "%Y-%m-%d %H:%M:%S",
    &timeInfo
  );

  return String(buffer) + " IST";
}

// ============================================================
// SIMULATED EVENT GENERATOR
// ============================================================

ThreatData generateThreat() {
  const char* eventTypes[] = {
    "SQL_INJECTION_PATTERN",
    "PATH_TRAVERSAL_PATTERN",
    "SUSPICIOUS_REQUEST",
    "PORT_SCAN_ACTIVITY"
  };

  ThreatData threat;

  threat.deviceID = "ESP32-HONEYPOT-01";
  threat.timestamp = getTimestamp();

  threat.eventType = eventTypes[random(0, 4)];

  threat.sourceIP =
    "192.168.1." + String(random(2, 254));

  threat.destinationPort = 80;

  threat.confidence = random(50, 100) / 100.0;

  threat.action = "SIMULATED_LOG_ONLY";

  threat.simulated = true;

  return threat;
}

// ============================================================
// BUILD ALERT
// ============================================================

String buildAlert(const ThreatData& threat) {
  String message;

  message += "ESP32 HONEYPOT ALERT\n";
  message += "=====================\n";

  message += "Device: ";
  message += threat.deviceID;
  message += "\n";

  message += "Timestamp: ";
  message += threat.timestamp;
  message += "\n";

  message += "Event: ";
  message += threat.eventType;
  message += "\n";

  message += "Source IP: ";
  message += threat.sourceIP;
  message += "\n";

  message += "Destination Port: ";
  message += String(threat.destinationPort);
  message += "\n";

  message += "Confidence: ";
  message += String(threat.confidence * 100, 1);
  message += "%\n";

  message += "Action: ";
  message += threat.action;
  message += "\n";

  message += "Classification: SIMULATED EVENT\n";

  return message;
}

// ============================================================
// DISCORD
// ============================================================

bool sendDiscord(const String& message) {
  Serial.println("\n[DISCORD] Sending...");

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[DISCORD] WiFi unavailable");
    return false;
  }

  if (String(DISCORD_WEBHOOK_URL) ==
      "YOUR_DISCORD_WEBHOOK_URL") {
    Serial.println("[DISCORD] Webhook not configured");
    return false;
  }

  WiFiClientSecure client;

  // Demo only: certificate verification disabled.
  client.setInsecure();

  HTTPClient http;

  if (!http.begin(client, DISCORD_WEBHOOK_URL)) {
    Serial.println("[DISCORD] HTTP initialization failed");
    return false;
  }

  http.setTimeout(15000);
  http.addHeader("Content-Type", "application/json");

  JsonDocument doc;
  doc["content"] = message;

  String payload;
  serializeJson(doc, payload);

  int statusCode = http.POST(payload);

  Serial.printf("[DISCORD] HTTP Status: %d\n", statusCode);

  bool success = statusCode == 200 || statusCode == 204;

  if (success) {
    Serial.println("[DISCORD] Delivery successful");
  } else {
    Serial.println("[DISCORD] Delivery failed");
  }

  http.end();

  return success;
}

// ============================================================
// TELEGRAM
// ============================================================

bool sendTelegram(const String& message) {
  Serial.println("\n[TELEGRAM] Sending...");

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[TELEGRAM] WiFi unavailable");
    return false;
  }

  if (String(TELEGRAM_BOT_TOKEN) ==
        "YOUR_TELEGRAM_BOT_TOKEN" ||
      String(TELEGRAM_CHAT_ID) ==
        "YOUR_TELEGRAM_CHAT_ID") {
    Serial.println("[TELEGRAM] Credentials missing");
    return false;
  }

  WiFiClientSecure client;

  // Demo only: certificate verification disabled.
  client.setInsecure();

  HTTPClient http;

  String url =
    "https://api.telegram.org/bot" +
    String(TELEGRAM_BOT_TOKEN) +
    "/sendMessage";

  if (!http.begin(client, url)) {
    Serial.println("[TELEGRAM] HTTP initialization failed");
    return false;
  }

  http.setTimeout(15000);
  http.addHeader("Content-Type", "application/json");

  JsonDocument doc;

  doc["chat_id"] = TELEGRAM_CHAT_ID;
  doc["text"] = message;

  String payload;
  serializeJson(doc, payload);

  int statusCode = http.POST(payload);
  String response = http.getString();

  Serial.printf("[TELEGRAM] HTTP Status: %d\n", statusCode);
  Serial.println("[TELEGRAM] API Response:");
  Serial.println(response);

  bool success = false;

  if (statusCode == 200) {
    JsonDocument responseDoc;

    DeserializationError error =
      deserializeJson(responseDoc, response);

    if (!error && responseDoc["ok"] == true) {
      success = true;
    }
  }

  Serial.println(success
    ? "[TELEGRAM] Delivery successful"
    : "[TELEGRAM] Delivery failed");

  http.end();

  return success;
}

// ============================================================
// SEND TO BOTH
// ============================================================

bool deliverToBoth(const String& message) {
  Serial.println("\n[DELIVERY] Attempting both channels");

  bool discordOK = sendDiscord(message);

  if (discordOK) {
    discordDelivered++;
  } else {
    discordFailed++;
  }

  bool telegramOK = sendTelegram(message);

  if (telegramOK) {
    telegramDelivered++;
  } else {
    telegramFailed++;
  }

  Serial.println("\n[DELIVERY RESULTS]");

  Serial.printf("Discord: %s\n",
    discordOK ? "SUCCESS" : "FAILED");

  Serial.printf("Telegram: %s\n",
    telegramOK ? "SUCCESS" : "FAILED");

  return discordOK || telegramOK;
}

// ============================================================
// PROCESS EVENT
// ============================================================

void processEvent() {
  Serial.println("\n========================================");
  Serial.println("       NEW SIMULATED THREAT EVENT");
  Serial.println("========================================");

  ThreatData threat = generateThreat();

  alertsGenerated++;

  String message = buildAlert(threat);

  // Display the readable alert
  Serial.println("\n[GENERATED ALERT]");
  Serial.println(message);

  // AES encryption demonstration
  // Ciphertext is displayed locally only
  demonstrateEncryption(message);

  // Send readable notification to both channels
  bool delivered = deliverToBoth(message);

  if (delivered) {
    alertsDelivered++;
  } else {
    alertsFailed++;
  }

  Serial.println("\n[EVENT FINISHED]");
}

// ============================================================
// STATISTICS
// ============================================================

void printStatistics() {
  Serial.println("\n========================================");
  Serial.println("          SYSTEM STATISTICS");
  Serial.println("========================================");

  Serial.printf("Alerts generated: %lu\n",
    (unsigned long)alertsGenerated);

  Serial.printf("Alerts delivered to >= 1 channel: %lu\n",
    (unsigned long)alertsDelivered);

  Serial.printf("Alerts failed on both channels: %lu\n",
    (unsigned long)alertsFailed);

  Serial.println("\n--- DISCORD ---");

  Serial.printf("Delivered: %lu\n",
    (unsigned long)discordDelivered);

  Serial.printf("Failed: %lu\n",
    (unsigned long)discordFailed);

  Serial.println("\n--- TELEGRAM ---");

  Serial.printf("Delivered: %lu\n",
    (unsigned long)telegramDelivered);

  Serial.printf("Failed: %lu\n",
    (unsigned long)telegramFailed);

  Serial.println("\n--- NETWORK ---");

  Serial.print("WiFi: ");

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("Connected");

    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());

    Serial.print("RSSI: ");
    Serial.print(WiFi.RSSI());
    Serial.println(" dBm");
  } else {
    Serial.println("Disconnected");
  }

  Serial.println("========================================");
}

// ============================================================
// SETUP
// ============================================================

void setup() {
  Serial.begin(115200);
  delay(1500);

  Serial.println("\n");
  Serial.println("========================================");
  Serial.println(" ESP32-S3 HONEYPOT ALERT SYSTEM");
  Serial.println(" Episode 05 - AES Demo + Dual Alerts");
  Serial.println("========================================");

  randomSeed(esp_random());

  connectWiFi();

  if (WiFi.status() == WL_CONNECTED) {
    initializeTime();
  }

  Serial.println("\n[SYSTEM] Ready");

  Serial.println("Press ENTER to generate an event.");

  Serial.println("========================================");
}

// ============================================================
// LOOP
// ============================================================

void loop() {
  connectWiFi();

  // Process LF only; ignore CR to avoid duplicate triggers
  while (Serial.available()) {
    char input = Serial.read();

    if (input == '\n') {
      processEvent();
    }
  }

  if (millis() - lastStatsTime >= STATS_INTERVAL_MS) {
    lastStatsTime = millis();
    printStatistics();
  }

  delay(10);
}
