// ============================================================
//  algorithm.cpp
//  Core image processing implementation.
//
//  REFINING GUIDE:
//  - To improve ROI alignment   → edit extractROI()
//  - To improve noise handling  → edit smoothROI()
//  - To upgrade comparison      → edit compareROI()
//    e.g. replace pixel diff with SSIM:
//      float ssim = compute_ssim(ref, test, ROI_SIZE);
//      return (ssim < 0.85f) ? 9999 : 0;
// ============================================================

#include "algorithm.h"
#include "camera_module.h"
#include "state.h"
#include "upload_module.h"
#include "config.h"
#include <Arduino.h>
#include "img_converters.h"
#include <string.h>
#include <stdlib.h>

// ============================================================
//  extractROI — centred square crop from grayscale frame
// ============================================================
void extractROI(camera_fb_t *fb, uint8_t *dest)
{
  int w = fb->width;
  int h = fb->height;

  int cx = w / 2;
  int cy = h / 2;

  int start_x = cx - ROI_SIZE / 2;
  int start_y = cy - ROI_SIZE / 2;

  int index = 0;

  for (int y = 0; y < ROI_SIZE; y++) {
    for (int x = 0; x < ROI_SIZE; x++) {
      int px = start_x + x;
      int py = start_y + y;

      if (px < 0 || px >= w || py < 0 || py >= h)
        dest[index++] = 0;
      else
        dest[index++] = fb->buf[py * w + px];
    }
  }
}

// ============================================================
//  smoothROI — 3x3 box blur (mean filter)
// ============================================================
void smoothROI(uint8_t *roi)
{
  static uint8_t temp[ROI_SIZE * ROI_SIZE];

  for (int y = 1; y < ROI_SIZE - 1; y++) {
    for (int x = 1; x < ROI_SIZE - 1; x++) {
      int sum = 0;
      for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
          sum += roi[(y + dy) * ROI_SIZE + (x + dx)];
      temp[y * ROI_SIZE + x] = (uint8_t)(sum / 9);
    }
  }

  // Copy border pixels unchanged (no neighbours available)
  for (int x = 0; x < ROI_SIZE; x++) {
    temp[x]                              = roi[x];
    temp[(ROI_SIZE-1)*ROI_SIZE + x]      = roi[(ROI_SIZE-1)*ROI_SIZE + x];
  }
  for (int y = 0; y < ROI_SIZE; y++) {
    temp[y * ROI_SIZE]                   = roi[y * ROI_SIZE];
    temp[y * ROI_SIZE + (ROI_SIZE - 1)]  = roi[y * ROI_SIZE + (ROI_SIZE - 1)];
  }

  memcpy(roi, temp, ROI_SIZE * ROI_SIZE);
}

// ============================================================
//  compareROI — pixel difference count (v1 baseline)
//
//  UPGRADE PATH:
//    Replace this body with SSIM or Canny-edge comparison
//    when moving to v2. The return value convention:
//      0        = identical
//      > CHANGE_COUNT_THRESHOLD = defect detected
// ============================================================
int compareROI(uint8_t *ref, uint8_t *test)
{
  int diff = 0;

  for (int i = 0; i < ROI_SIZE * ROI_SIZE; i++) {
    if (abs((int)ref[i] - (int)test[i]) > PIXEL_DIFF_THRESHOLD)
      diff++;
  }

  return diff;
}

// ============================================================
//  createDiffHighlightImage - render test ROI + red defect box
// ============================================================
static void createDiffHighlightImage(uint8_t *ref, uint8_t *test)
{
  const int roi_pixels = ROI_SIZE * ROI_SIZE;
  bool has_defect = false;
  int min_x = ROI_SIZE;
  int min_y = ROI_SIZE;
  int max_x = -1;
  int max_y = -1;

  for (int y = 0; y < ROI_SIZE; y++) {
    for (int x = 0; x < ROI_SIZE; x++) {
      const int idx = y * ROI_SIZE + x;
      if (abs((int)ref[idx] - (int)test[idx]) > PIXEL_DIFF_THRESHOLD) {
        has_defect = true;
        if (x < min_x) min_x = x;
        if (y < min_y) min_y = y;
        if (x > max_x) max_x = x;
        if (y > max_y) max_y = y;
      }
    }
  }

  uint8_t *rgb = (uint8_t*)malloc(roi_pixels * 3);
  if (!rgb) {
    Serial.println("[ALG] Failed to allocate diff highlight buffer");
    return;
  }

  for (int i = 0; i < roi_pixels; i++) {
    const uint8_t gray = test[i];
    rgb[i * 3 + 0] = gray;
    rgb[i * 3 + 1] = gray;
    rgb[i * 3 + 2] = gray;
  }

  if (has_defect) {
    min_x = max(0, min_x - 2);
    min_y = max(0, min_y - 2);
    max_x = min(ROI_SIZE - 1, max_x + 2);
    max_y = min(ROI_SIZE - 1, max_y + 2);

    for (int y = min_y; y <= max_y; y++) {
      for (int x = min_x; x <= max_x; x++) {
        const bool border =
          (x - min_x < 2) || (max_x - x < 2) ||
          (y - min_y < 2) || (max_y - y < 2);

        if (!border) continue;

        const int idx = (y * ROI_SIZE + x) * 3;
        rgb[idx + 0] = 255;
        rgb[idx + 1] = 0;
        rgb[idx + 2] = 0;
      }
    }
  }

  if (state.diff_jpg) {
    free(state.diff_jpg);
    state.diff_jpg = nullptr;
    state.diff_len = 0;
  }

  if (!fmt2jpg(rgb, roi_pixels * 3, ROI_SIZE, ROI_SIZE, PIXFORMAT_RGB888, 80,
               &state.diff_jpg, &state.diff_len)) {
    Serial.println("[ALG] Failed to encode diff highlight image");
  }

  free(rgb);
}

// ============================================================
//  captureReference — average REF_FRAMES into reference_roi
// ============================================================
void captureReference()
{
  state.busy = true;
  Serial.println("[ALG] Capture reference started");

  state.log_message   = "Capturing reference...";
  state.latest_result = "Processing...";
  state.upload_status = "Cloud upload idle";
  state.last_event_url = "";

  for (int k = 0; k < REF_FRAMES; k++) {
    camera_fb_t *fb = camera_capture();
    if (!fb) continue;

    extractROI(fb, state.temp_roi);
    smoothROI(state.temp_roi);

    // Save last frame as JPEG for UI display
    if (k == REF_FRAMES - 1) {
      if (state.ref_jpg) free(state.ref_jpg);
      frame2jpg(fb, 80, &state.ref_jpg, &state.ref_len);
    }

    esp_camera_fb_return(fb);

    // Running average
    if (k == 0) {
      memcpy(state.reference_roi, state.temp_roi, ROI_SIZE * ROI_SIZE);
    } else {
      for (int i = 0; i < ROI_SIZE * ROI_SIZE; i++) {
        state.reference_roi[i] =
          (uint8_t)((state.reference_roi[i] * k + state.temp_roi[i]) / (k + 1));
      }
    }

    delay(100);
  }

  state.reference_ready = true;
  state.latest_result   = "Reference captured";
  state.log_message     = "Reference stored — run test now";

  Serial.println("[ALG] Reference capture complete");
  state.busy = false;
}

// ============================================================
//  runTest — compare one frame against reference
// ============================================================
void runTest()
{
  state.busy = true;
  Serial.println("[ALG] Test started");

  if (!state.reference_ready) {
    state.latest_result = "Capture reference first!";
    state.log_message   = "No reference stored";
    state.busy = false;
    return;
  }

  state.log_message   = "Running test...";
  state.latest_result = "Processing...";

  camera_fb_t *fb = camera_capture();
  if (!fb) {
    state.latest_result = "Capture failed";
    state.log_message   = "Camera error";
    state.busy = false;
    return;
  }

  extractROI(fb, state.temp_roi);
  smoothROI(state.temp_roi);

  // Save test JPEG for UI
  if (state.test_jpg) free(state.test_jpg);
  frame2jpg(fb, 80, &state.test_jpg, &state.test_len);

  esp_camera_fb_return(fb);

  int diff = compareROI(state.reference_roi, state.temp_roi);
  state.last_diff = diff;
  createDiffHighlightImage(state.reference_roi, state.temp_roi);

  Serial.printf("[ALG] Diff count: %d (threshold: %d)\n", diff, CHANGE_COUNT_THRESHOLD);

  if (diff > CHANGE_COUNT_THRESHOLD) {
    state.latest_result = "DEFECT DETECTED";
    state.log_message   = "Hole missing / surface mismatch";
    uploadDefectEvent();
  } else {
    state.latest_result = "OK";
    state.log_message   = "No defect found";
    state.upload_status = "Cloud upload idle";
    state.last_event_url = "";
  }

  state.busy = false;
}
