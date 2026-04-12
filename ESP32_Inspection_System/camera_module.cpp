// ============================================================
//  camera_module.cpp
//  Camera hardware init for AI-Thinker ESP32-CAM board.
//  Pin map is board-specific — do not change unless swapping boards.
// ============================================================
#include <Arduino.h>
#include "camera_module.h"
#include "config.h"

bool camera_init()
{
  camera_config_t config;

  // ---- AI-Thinker pin map ----
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;

  config.pin_d0    = 5;
  config.pin_d1    = 18;
  config.pin_d2    = 19;
  config.pin_d3    = 21;
  config.pin_d4    = 36;
  config.pin_d5    = 39;
  config.pin_d6    = 34;
  config.pin_d7    = 35;

  config.pin_xclk  = 0;
  config.pin_pclk  = 22;
  config.pin_vsync = 25;
  config.pin_href  = 23;

  config.pin_sscb_sda = 26;
  config.pin_sscb_scl = 27;

  config.pin_pwdn  = 32;
  config.pin_reset = -1;     // no hardware reset pin on this board

  // ---- Timing & format ----
  config.xclk_freq_hz = CAMERA_XCLK_FREQ;
  config.pixel_format = PIXFORMAT_GRAYSCALE;  // grayscale for algorithm
  config.frame_size   = CAMERA_FRAME_SIZE;
  config.jpeg_quality = CAMERA_JPEG_QUALITY;
  config.fb_count     = 1;

  esp_err_t err = esp_camera_init(&config);

  if (err != ESP_OK) {
    Serial.printf("[CAM] Init error 0x%x\n", err);
    return false;
  }

  Serial.println("[CAM] Camera initialised OK");
  return true;
}

camera_fb_t* camera_capture()
{
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("[CAM] Frame capture failed");
  }
  return fb;
}
