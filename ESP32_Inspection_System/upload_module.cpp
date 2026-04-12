// ============================================================
//  upload_module.cpp
//  Simple HTTP workflow:
//   1. Create event
//   2. Upload test image
//   3. Upload defect-highlight image
//   4. Mark event complete
// ============================================================

#include "upload_module.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>

#include "config.h"
#include "state.h"

static String jsonEscape(const String &input)
{
  String escaped;
  escaped.reserve(input.length() + 8);

  for (size_t i = 0; i < input.length(); i++) {
    const char c = input[i];
    if (c == '\\' || c == '"') {
      escaped += '\\';
    }
    escaped += c;
  }

  return escaped;
}

static bool postJson(const String &url, const String &json, String &response)
{
  HTTPClient http;
  http.begin(url);
  http.addHeader("Content-Type", "application/json");

  const int code = http.POST((uint8_t*)json.c_str(), json.length());
  if (code <= 0) {
    Serial.printf("[UPLOAD] JSON POST failed: %s\n", http.errorToString(code).c_str());
    http.end();
    return false;
  }

  response = http.getString();
  Serial.printf("[UPLOAD] JSON POST %s -> %d\n", url.c_str(), code);
  if (code < 200 || code >= 300) {
    Serial.printf("[UPLOAD] JSON response: %s\n", response.c_str());
  }
  http.end();
  return code >= 200 && code < 300;
}

static bool postJpeg(const String &url, const uint8_t *data, size_t length, String &response)
{
  if (!data || length == 0) return false;

  HTTPClient http;
  http.begin(url);
  http.addHeader("Content-Type", "image/jpeg");

  const int code = http.POST((uint8_t*)data, length);
  if (code <= 0) {
    Serial.printf("[UPLOAD] JPEG POST failed: %s\n", http.errorToString(code).c_str());
    http.end();
    return false;
  }

  response = http.getString();
  Serial.printf("[UPLOAD] JPEG POST %s -> %d (%u bytes)\n", url.c_str(), code, (unsigned)length);
  if (code < 200 || code >= 300) {
    Serial.printf("[UPLOAD] JPEG response: %s\n", response.c_str());
  }
  http.end();
  return code >= 200 && code < 300;
}

static String extractJsonValue(const String &json, const char *key)
{
  const String token = String("\"") + key + "\":\"";
  const int start = json.indexOf(token);
  if (start < 0) return "";

  const int value_start = start + token.length();
  const int value_end = json.indexOf('"', value_start);
  if (value_end < 0) return "";

  return json.substring(value_start, value_end);
}

bool uploadDefectEvent()
{
  if (!ENABLE_CLOUD_UPLOAD) {
    state.upload_status = "Cloud upload disabled";
    return false;
  }

  if (WiFi.status() != WL_CONNECTED) {
    state.upload_status = "Cloud upload skipped: WiFi offline";
    return false;
  }

  if (!state.test_jpg || !state.diff_jpg) {
    state.upload_status = "Cloud upload skipped: images unavailable";
    return false;
  }

  const String create_url = String(CLOUD_UPLOAD_URL) + "/api/events/start";
  const String create_body =
    String("{") +
    "\"deviceId\":\"" + jsonEscape(DEVICE_ID) + "\"," +
    "\"diff\":" + String(state.last_diff) + "," +
    "\"result\":\"" + jsonEscape(state.latest_result) + "\"" +
    "}";

  state.upload_status = "Uploading defect event...";

  String create_response;
  if (!postJson(create_url, create_body, create_response)) {
    state.upload_status = "Cloud upload failed: create event";
    return false;
  }

  const String event_id = extractJsonValue(create_response, "eventId");
  const String event_url = extractJsonValue(create_response, "eventUrl");

  if (event_id.isEmpty()) {
    state.upload_status = "Cloud upload failed: bad event id";
    return false;
  }

  const String base_event_url = String(CLOUD_UPLOAD_URL) + "/api/events/" + event_id;

  String image_response;
  if (!postJpeg(base_event_url + "/test.jpg", state.test_jpg, state.test_len, image_response)) {
    state.upload_status = "Cloud upload failed: test image";
    return false;
  }

  if (!postJpeg(base_event_url + "/diff.jpg", state.diff_jpg, state.diff_len, image_response)) {
    state.upload_status = "Cloud upload failed: defect image";
    return false;
  }

  String complete_response;
  if (!postJson(base_event_url + "/complete", "{}", complete_response)) {
    state.upload_status = "Cloud upload failed: finalize";
    return false;
  }

  state.last_event_url = event_url;
  state.upload_status = event_url.isEmpty()
    ? "Cloud upload complete"
    : "Cloud upload complete: " + event_url;

  Serial.printf("[UPLOAD] Event stored: %s\n", event_id.c_str());
  return true;
}
