#include "esp_camera.h"
#include <WiFi.h>
#include <HTTPClient.h>

// Select your camera model
#define CAMERA_MODEL_AI_THINKER
#include "camera_pins.h"

// Wi-Fi credentials
const char *ssid     = "bluryenyika";
const char *password = "worshman112";

// FastAPI endpoint
const char *serverUrl = "http://192.168.240.12:8000/images";

void setup() {
  Serial.begin(115200);
  Serial.setDebugOutput(true);
  Serial.println();

  // --- Camera init ---
  camera_config_t config;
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
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.frame_size = FRAMESIZE_UXGA;
  config.pixel_format = PIXFORMAT_JPEG;
  config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  config.fb_location = CAMERA_FB_IN_PSRAM;
  config.jpeg_quality = 12;
  config.fb_count = 1;

  if (psramFound()) {
    config.jpeg_quality = 10;
    config.fb_count     = 2;
    config.grab_mode    = CAMERA_GRAB_LATEST;
  } else {
    config.frame_size  = FRAMESIZE_SVGA;
    config.fb_location = CAMERA_FB_IN_DRAM;
  }

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed with error 0x%x\n", err);
    while(true) { delay(1000); }
  }

  // Optional sensor tweaks
  sensor_t *s = esp_camera_sensor_get();
  s->set_framesize(s, FRAMESIZE_QVGA);

  // --- Wi-Fi connect ---
  WiFi.begin(ssid, password);
  WiFi.setSleep(false);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected!");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
}

bool captureAndSendPhoto(String location) {
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("Frame capture failed");
    return false;
  }

  String boundary = "----ESP32Boundary";
  String startRequest = "--" + boundary + "\r\n"
                        "Content-Disposition: form-data; name=\"file\"; filename=\"esp32.jpg\"\r\n"
                        "Content-Type: image/jpeg\r\n\r\n";
  String locationPart = "\r\n--" + boundary + "\r\n"
                        "Content-Disposition: form-data; name=\"location\"\r\n\r\n" +
                        location + "\r\n";
  String endRequest = "--" + boundary + "--\r\n";

  // Build the POST body in memory
  int bodyLen = startRequest.length() + fb->len + locationPart.length() + endRequest.length();
  uint8_t *body = (uint8_t *)malloc(bodyLen);
  if (!body) {
    Serial.println("Memory allocation failed");
    esp_camera_fb_return(fb);
    return false;
  }

  // Copy all parts into the buffer
  int index = 0;
  memcpy(body + index, startRequest.c_str(), startRequest.length());
  index += startRequest.length();
  memcpy(body + index, fb->buf, fb->len);
  index += fb->len;
  memcpy(body + index, locationPart.c_str(), locationPart.length());
  index += locationPart.length();
  memcpy(body + index, endRequest.c_str(), endRequest.length());

  WiFiClient client;
  HTTPClient http;

  http.begin(client, serverUrl);
  http.addHeader("Content-Type", "multipart/form-data; boundary=" + boundary);

  int httpResponseCode = http.POST(body, bodyLen);

  free(body);
  esp_camera_fb_return(fb);

  if (httpResponseCode > 0) {
    Serial.printf("HTTP Response code: %d\n", httpResponseCode);
    Serial.println(http.getString());
    http.end();
    return httpResponseCode == 200;
  } else {
    Serial.printf("Error sending POST: %s\n", http.errorToString(httpResponseCode).c_str());
    http.end();
    return false;
  }
}

void loop() {
  // Check WiFi connection
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi lost—reconnecting...");
    WiFi.begin(ssid, password);
    while (WiFi.status() != WL_CONNECTED) { 
      delay(500); 
      Serial.print("."); 
    }
    Serial.println("\nReconnected.");
  }

  // Example location string
  String location = "Harare, Zimbabwe";

  // Capture and send photo
  if (captureAndSendPhoto(location)) {
    Serial.println("✅ Photo & location sent successfully!");
  } else {
    Serial.println("❌ Failed to send photo");
  }
  
  delay(10000); // Wait 10 seconds
}

// captureAndSendPhoto("gps_module");
