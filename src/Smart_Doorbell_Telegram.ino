/*
 ESP32-CAM AI Thinker Telegram Smart Door Lock
 GPIO14 relay via BC547: HIGH=UNLOCK, LOW=LOCK.
 GPIO13 push button to GND using INPUT_PULLUP.
 Button press sends one Telegram alert; /photo remains manual.
*/
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include "esp_camera.h"
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>
#include "secrets.h"

// Enter your credentials:
const char* ssid = WIFI_SSID;
const char* password = WIFI_PASSWORD;
String chatId = TELEGRAM_CHAT_ID;
String BOTtoken = TELEGRAM_BOT_TOKEN;

WiFiClientSecure clientTCP;
UniversalTelegramBot bot(BOTtoken, clientTCP);
const unsigned long BOT_MTBS = 1000;
unsigned long bot_lasttime = 0;

#define BUTTON_PIN 13
#define RELAY_PIN 14
#define FLASH_LED 4

// AI Thinker ESP32-CAM camera pins
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

bool sendPhoto = false;
int lockState = 0; // 0=locked, 1=unlocked
bool cameraReady = false;

// Non-blocking debounce state
int lastRawButtonState = HIGH;
int stableButtonState = HIGH;
unsigned long lastButtonChangeTime = 0;
const unsigned long BUTTON_DEBOUNCE_MS = 50;

void initializeCamera();
void connectWiFi();
void handleNewMessages(int numNewMessages);
void checkDoorbellButton();
String sendPhotoTelegram();
String lockDoor();
String unlockDoor();

String lockDoor() {
  if (lockState == 1) {
    digitalWrite(RELAY_PIN, LOW);
    lockState = 0;
    Serial.println("Door locked");
    return "Door Locked Successfully.";
  }
  return "Door is Already Locked.";
}

String unlockDoor() {
  if (lockState == 0) {
    digitalWrite(RELAY_PIN, HIGH);
    lockState = 1;
    Serial.println("Door unlocked");
    return "Door Unlocked Successfully.";
  }
  return "Door is Already Unlocked.";
}

// Send one alert on each stable HIGH-to-LOW button transition.
// Holding the button does not create repeated notifications.
void checkDoorbellButton() {
  int rawState = digitalRead(BUTTON_PIN);

  if (rawState != lastRawButtonState) {
    lastRawButtonState = rawState;
    lastButtonChangeTime = millis();
  }

  if ((millis() - lastButtonChangeTime >= BUTTON_DEBOUNCE_MS) &&
      rawState != stableButtonState) {
    stableButtonState = rawState;

    if (stableButtonState == LOW) {
      Serial.println("Doorbell button pressed");
      if (WiFi.status() == WL_CONNECTED) {
        bool sent = bot.sendMessage(chatId, "Someone is at the door!", "");
        Serial.println(sent ? "Doorbell notification sent."
                            : "Doorbell notification failed.");
      } else {
        Serial.println("WiFi unavailable; notification not sent.");
      }
    }
  }
}

String sendPhotoTelegram() {
  const char* myDomain = "api.telegram.org";

  if (!cameraReady) return "Camera is not initialized.";

  Serial.println("Capturing image...");
  camera_fb_t *fb = esp_camera_fb_get();
  if (fb == NULL) {
    Serial.println("Camera capture failed");
    return "Camera capture failed.";
  }

  Serial.println("Camera capture successful");
  uint8_t *jpg_buf = NULL;
  size_t jpg_len = 0;
  bool converted = frame2jpg(fb, 80, &jpg_buf, &jpg_len);
  esp_camera_fb_return(fb);

  if (!converted || jpg_buf == NULL || jpg_len == 0) {
    Serial.println("JPEG conversion failed");
    if (jpg_buf != NULL) free(jpg_buf);
    return "JPEG conversion failed.";
  }

  Serial.print("Image size: ");
  Serial.println(jpg_len);

  if (!clientTCP.connect(myDomain, 443)) {
    Serial.println("Telegram connection failed");
    free(jpg_buf);
    return "Telegram connection failed.";
  }

  String boundary = "IotCircuitHub";
  String head =
    "--" + boundary + "\r\n"
    "Content-Disposition: form-data; name=\"chat_id\"\r\n\r\n" +
    chatId + "\r\n" +
    "--" + boundary + "\r\n"
    "Content-Disposition: form-data; name=\"photo\"; filename=\"esp32-cam.jpg\"\r\n"
    "Content-Type: image/jpeg\r\n\r\n";
  String tail = "\r\n--" + boundary + "--\r\n";
  size_t totalLen = head.length() + jpg_len + tail.length();

  clientTCP.println("POST /bot" + BOTtoken + "/sendPhoto HTTP/1.1");
  clientTCP.println("Host: api.telegram.org");
  clientTCP.println("Content-Length: " + String(totalLen));
  clientTCP.println("Content-Type: multipart/form-data; boundary=" + boundary);
  clientTCP.println("Connection: close");
  clientTCP.println();
  clientTCP.print(head);

  size_t offset = 0;
  while (offset < jpg_len) {
    size_t remaining = jpg_len - offset;
    size_t chunk = (remaining > 1024) ? 1024 : remaining;
    size_t written = clientTCP.write(jpg_buf + offset, chunk);
    if (written == 0) {
      Serial.println("Image transmission failed");
      clientTCP.stop();
      free(jpg_buf);
      return "Image transmission failed.";
    }
    offset += written;
  }

  clientTCP.print(tail);
  free(jpg_buf);
  Serial.println("Photo sent to Telegram server");

  String response = "";
  unsigned long startTime = millis();
  while (millis() - startTime < 15000) {
    while (clientTCP.available()) {
      char c = clientTCP.read();
      response += c;
      startTime = millis();
    }
    if (!clientTCP.connected() && !clientTCP.available()) break;
    delay(10);
  }
  clientTCP.stop();

  Serial.println("Telegram server response:");
  Serial.println(response);

  if (response.indexOf("\"ok\":true") >= 0) {
    Serial.println("PHOTO DELIVERED SUCCESSFULLY");
    return "Photo sent successfully!";
  }
  Serial.println("Telegram photo delivery failed");
  return "Telegram rejected the photo. Check server response.";
}

void handleNewMessages(int numNewMessages) {
  Serial.print("New Telegram messages: ");
  Serial.println(numNewMessages);

  for (int i = 0; i < numNewMessages; i++) {
    String receivedChatId = String(bot.messages[i].chat_id);
    if (receivedChatId != chatId) {
      bot.sendMessage(receivedChatId, "Unauthorized user.", "");
      continue;
    }

    String command = bot.messages[i].text;
    Serial.print("Received command: ");
    Serial.println(command);

    if (command == "/photo") {
      sendPhoto = true;
      Serial.println("Photo request received");
    } else if (command == "/unlock") {
      bot.sendMessage(chatId, unlockDoor(), "");
    } else if (command == "/lock") {
      bot.sendMessage(chatId, lockDoor(), "");
    } else if (command == "/start") {
      String welcome =
        "Welcome to ESP32-CAM Telegram Smart Door Lock!\n\n"
        "/photo - Capture a photo\n"
        "/unlock - Unlock the door\n"
        "/lock - Lock the door\n\n"
        "Doorbell button sends an alert when pressed.\n"
        "Your smart door lock is ready.";
      bot.sendMessage(chatId, welcome, "");
    } else {
      bot.sendMessage(chatId, "Unknown command. Send /start for help.", "");
    }
  }
}

void initializeCamera() {
  Serial.println("\nInitializing ESP32-CAM...");
  camera_config_t config = {};
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sscb_sda = SIOD_GPIO_NUM;
  config.pin_sscb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;

  // Preserve the working RGB565 capture and JPEG conversion method.
  config.pixel_format = PIXFORMAT_RGB565;
  config.frame_size = FRAMESIZE_QQVGA;
  config.jpeg_quality = 12;
  config.fb_count = 1;

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("CAMERA INITIALIZATION FAILED: 0x%x\n", err);
    cameraReady = false;
    return;
  }

  sensor_t *s = esp_camera_sensor_get();
  if (s == NULL) {
    Serial.println("Camera sensor not detected");
    cameraReady = false;
    return;
  }

  Serial.print("Camera sensor PID: 0x");
  Serial.println(s->id.PID, HEX);
  cameraReady = true;
  Serial.println("CAMERA INITIALIZED SUCCESSFULLY");

  camera_fb_t *testFB = esp_camera_fb_get();
  if (testFB == NULL) {
    Serial.println("Camera test capture failed");
    cameraReady = false;
    return;
  }
  Serial.print("Camera test successful. Frame size: ");
  Serial.println(testFB->len);
  esp_camera_fb_return(testFB);
}

void connectWiFi() {
  Serial.println();
  Serial.print("Connecting to WiFi: ");
  Serial.println(ssid);
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  unsigned long startAttempt = millis();
  while (WiFi.status() != WL_CONNECTED &&
         millis() - startAttempt < 30000) {
    Serial.print(".");
    delay(500);
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("WIFI CONNECTED SUCCESSFULLY");
    Serial.print("ESP32-CAM IP Address: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("WIFI CONNECTION FAILED");
    Serial.println("Check SSID and password.");
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n================================");
  Serial.println("ESP32-CAM SMART DOOR LOCK");
  Serial.println("================================");

  // Relay defaults to locked/off at startup.
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);
  lockState = 0;

  pinMode(FLASH_LED, OUTPUT);
  digitalWrite(FLASH_LED, LOW);

  // Button between GPIO13 and GND.
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  lastRawButtonState = digitalRead(BUTTON_PIN);
  stableButtonState = lastRawButtonState;
  lastButtonChangeTime = millis();

  // Configure Telegram HTTPS before WiFi use, including later reconnects.
  clientTCP.setInsecure();
  clientTCP.setTimeout(15000);

  connectWiFi();
  if (WiFi.status() == WL_CONNECTED) {
    bot_lasttime = millis();
  }

  initializeCamera();

  Serial.println("\n================================");
  Serial.println("SYSTEM INITIALIZATION COMPLETE");
  Serial.print("WiFi: ");
  Serial.println(WiFi.status() == WL_CONNECTED ? "CONNECTED" : "DISCONNECTED");
  Serial.print("Camera: ");
  Serial.println(cameraReady ? "READY" : "NOT READY");
  Serial.println("Relay default: LOCKED");
  Serial.println("Button: GPIO13 (Telegram alert)");
  Serial.println("================================");
  Serial.println("Send /start to your Telegram bot.");
}

void loop() {
  // Non-blocking button debounce; one alert for each press.
  checkDoorbellButton();

  // Retry WiFi periodically if disconnected.
  if (WiFi.status() != WL_CONNECTED) {
    static unsigned long lastReconnectAttempt = 0;
    if (millis() - lastReconnectAttempt >= 5000) {
      lastReconnectAttempt = millis();
      Serial.println("WiFi disconnected. Attempting reconnect...");
      WiFi.reconnect();
    }
    return;
  }

  // /photo is the only action that captures a photo.
  if (sendPhoto) {
    sendPhoto = false;
    Serial.println("Preparing photo...");
    digitalWrite(FLASH_LED, HIGH);
    delay(200);
    String result = sendPhotoTelegram();
    digitalWrite(FLASH_LED, LOW);
    Serial.println(result);
  }

  if (millis() - bot_lasttime >= BOT_MTBS) {
    Serial.println("Checking Telegram...");
    int numNewMessages = bot.getUpdates(bot.last_message_received + 1);
    Serial.print("Telegram updates received: ");
    Serial.println(numNewMessages);

    while (numNewMessages > 0) {
      handleNewMessages(numNewMessages);
      numNewMessages = bot.getUpdates(bot.last_message_received + 1);
    }
    bot_lasttime = millis();
  }
}
