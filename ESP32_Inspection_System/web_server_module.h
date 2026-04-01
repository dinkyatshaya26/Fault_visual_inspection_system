// ============================================================
//  web_server_module.h
//  WiFi connection + HTTP route registration + UI serving.
//  All HTML/CSS/JS lives in ui_page.h — not here.
// ============================================================

#pragma once

// Connect to WiFi and start the web server
void wifi_and_server_init();

// Call this in loop() — processes incoming HTTP requests
void server_handle_clients();
