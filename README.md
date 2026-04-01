# ESP32 Visual Inspection System
### Edge-Based Visual Verification for Metal Component Defect Detection

---

## File Structure

```
ESP32_Inspection_System/
│
├── ESP32_Inspection_System.ino   ← Entry point. Do not add logic here.
│
├── config.h                      ← ALL tunable parameters. Edit this first.
│
├── state.h / state.cpp           ← Shared global state (one struct, used by all modules)
│
├── camera_module.h / .cpp        ← Camera hardware init + raw frame capture only
│
├── algorithm.h / .cpp            ← CORE IMAGE PROCESSING (ROI, smooth, compare)
│                                    Edit this file to upgrade the algorithm.
│
├── web_server_module.h / .cpp    ← WiFi + HTTP routes + /status JSON endpoint
│
└── ui_page.h                     ← Complete HTML/CSS/JS dashboard UI
```

---

## How to Flash

1. Open `ESP32_Inspection_System/` folder in Arduino IDE
2. Board: **AI Thinker ESP32-CAM** (Tools → Board → ESP32 Arduino → AI Thinker ESP32-CAM)
3. Set **Upload Speed: 115200**
4. Set **Partition Scheme: Huge APP (3MB No OTA)**
5. Connect FTDI programmer, short **IO0 to GND** before uploading
6. Upload → disconnect IO0 from GND → press RST
7. Open Serial Monitor at 115200 baud — IP address will print
8. Open browser to that IP address

---

## WiFi Credentials

Edit `config.h`:
```cpp
#define WIFI_SSID     "your_network_name"
#define WIFI_PASSWORD "your_password"
```

---

## How to Use

1. Place **good reference part** under camera → Click **Capture Reference**
2. Place **test part** under camera → Click **Run Test**
3. Dashboard shows:
   - Both images side by side (auto-refresh every 2 seconds)
   - PASS / DEFECT DETECTED verdict
   - Diff pixel count + visual bar
   - Live event log

---

## How to Tune (if getting false results)

All in `config.h`:

| Parameter | Effect | Increase if... | Decrease if... |
|---|---|---|---|
| `PIXEL_DIFF_THRESHOLD` | Per-pixel sensitivity | Too many false positives | Missing real defects |
| `CHANGE_COUNT_THRESHOLD` | Overall sensitivity | Noise triggering fails | Holes not being caught |
| `ROI_SIZE` | Area inspected | Need wider coverage | Too slow / noisy |
| `REF_FRAMES` | Reference stability | Lighting is unstable | Takes too long |

---

## How to Upgrade the Algorithm (v2)

Open `algorithm.cpp` and replace the `compareROI()` function body:

```cpp
// Current v1 — pixel diff
int compareROI(uint8_t *ref, uint8_t *test) {
  int diff = 0;
  for (int i = 0; i < ROI_SIZE * ROI_SIZE; i++)
    if (abs((int)ref[i] - (int)test[i]) > PIXEL_DIFF_THRESHOLD)
      diff++;
  return diff;
}

// Future v2 — SSIM (run on Raspberry Pi, not ESP32)
// Move processing to RPi and call /capture endpoint instead
```

The algorithm is completely isolated — no other file needs to change.

---

## Web Endpoints

| Endpoint | Method | Description |
|---|---|---|
| `/` | GET | Full dashboard UI |
| `/capture` | GET | Trigger reference capture |
| `/test` | GET | Trigger defect test |
| `/ref.jpg` | GET | Last reference JPEG |
| `/test.jpg` | GET | Last test JPEG |
| `/status` | GET | JSON: result, log, diff count, ref_ready |

---

## Project Context

- **Target**: Tier-3/4 automotive MSME metal component inspection
- **Test objects**: Plain metal plate (reference) vs plate with holes (defective)
- **Algorithm v1**: Pixel differencing with 3x3 box blur smoothing
- **Algorithm v2 (next step)**: SSIM + Canny edges on Raspberry Pi
- **Validation dataset**: NEU Surface Defect Database
