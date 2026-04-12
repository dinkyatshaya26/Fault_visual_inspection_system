// ============================================================
//  web_server_module.cpp
//  WiFi init + all HTTP routes.
//  UI HTML is in ui_page.h — not here.
//  Algorithm calls are in algorithm.h — not here.
// ============================================================

#include "web_server_module.h"
#include "config.h"
#include "state.h"
#include "algorithm.h"
#include "ui_page.h"

#include <WiFi.h>
#include <WebServer.h>
#include <Arduino.h>

WebServer server(SERVER_PORT);

// ---- Route: GET / ----
static void handle_root()
{
  server.send_P(200, "text/html", UI_PAGE);
}

// ---- Route: GET /capture ----
static void handle_capture()
{
  captureReference();
  server.sendHeader("Location", "/");
  server.send(303);
}

// ---- Route: GET /test ----
static void handle_test()
{
  runTest();
  server.sendHeader("Location", "/");
  server.send(303);
}

// ---- Route: GET /ref.jpg ----
static void handle_ref_image()
{
  if (state.ref_jpg && state.ref_len > 0)
    server.send_P(200, "image/jpeg", (const char*)state.ref_jpg, state.ref_len);
  else
    server.send(404, "text/plain", "No reference image");
}

// ---- Route: GET /test.jpg ----
static void handle_test_image()
{
  if (state.test_jpg && state.test_len > 0)
    server.send_P(200, "image/jpeg", (const char*)state.test_jpg, state.test_len);
  else
    server.send(404, "text/plain", "No test image");
}

// ---- Route: GET /diff.jpg ----
static void handle_diff_image()
{
  if (state.diff_jpg && state.diff_len > 0)
    server.send_P(200, "image/jpeg", (const char*)state.diff_jpg, state.diff_len);
  else
    server.send(404, "text/plain", "No diff image");
}

static String jsonEsc(const String &s)
{
  String out;
  out.reserve(s.length() + 8);
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '\\' || c == '"') out += '\\';
    out += c;
  }
  return out;
}

// ---- Route: GET /status (JSON, polled by UI every ~1.8s) ----
static void handle_status()
{
  String json = "{";
  json += "\"result\":\""    + jsonEsc(state.latest_result)                  + "\",";
  json += "\"log\":\""       + jsonEsc(state.log_message)                    + "\",";
  json += "\"upload\":\""    + jsonEsc(state.upload_status)                  + "\",";
  json += "\"event_url\":\"" + jsonEsc(state.last_event_url)                 + "\",";
  json += "\"diff\":"        + String(state.last_diff)                       + ",";
  json += "\"ref_ready\":"   + String(state.reference_ready ? "true" : "false") + ",";
  json += "\"busy\":"        + String(state.busy ? "true" : "false")         + ",";
  json += "\"threshold\":"   + String(CHANGE_COUNT_THRESHOLD)                + ",";
  json += "\"max_diff\":"    + String(ROI_SIZE * ROI_SIZE);
  json += "}";

  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.send(200, "application/json", json);
}

// ============================================================
void wifi_and_server_init()
{
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("[WIFI] Connecting");

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 30) {
    delay(500);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("\n[WIFI] Failed to connect — check credentials in config.h");
    while (1);
  }

  Serial.println();
  Serial.print("[WIFI] Connected. IP: ");
  Serial.println(WiFi.localIP());
  Serial.printf("[WIFI] Open http://%s in your browser\n", WiFi.localIP().toString().c_str());

  server.on("/",         handle_root);
  server.on("/capture",  handle_capture);
  server.on("/test",     handle_test);
  server.on("/ref.jpg",  handle_ref_image);
  server.on("/test.jpg", handle_test_image);
  server.on("/diff.jpg", handle_diff_image);
  server.on("/status",   handle_status);

  server.begin();
  Serial.println("[WEB] Server started on port " + String(SERVER_PORT));
}

void server_handle_clients()
{
  server.handleClient();
}