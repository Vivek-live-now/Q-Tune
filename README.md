# Q-Tunes

[![Platform](https://img.shields.io/badge/Platform-ESP32--S3-blue.svg)](https://www.espressif.com/)
[![Verification](https://img.shields.io/badge/Tests-33%2F33%20PASSED-success.svg)](tests/test_suite.py)
[![AI Companion](https://img.shields.io/badge/AI-Mochi%20%26%20DJ%20Neko%20(Gemini)-brightgreen.svg)]()
[![License](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

Portable ESP32-S3 SuperMini music player, USB DAC streamer, DLNA/UPnP renderer, and voice-enabled AI companion (**Mochi** & **DJ Neko**).

## Features

- **Audio & Outputs:** WAV / FLAC (`dr_wav`, `dr_flac`), MP3 (`minimp3`), M4A/AAC (`libhelix`), routing to either the onboard **MAX98357A** I²S speaker amp or a **FiiO KA11** USB-C DAC (UAC 1.0/2.0, safe eject, hot-unplug fallback).
- **DSP:** 5-band parametric EQ (`60Hz`–`12kHz`), Jan Meier crossfeed, and soft limiter.
- **UI & Visuals:** 4-page Now Playing HUD (dithered cover art, metadata, synced `.lrc`/ID3 lyrics, queue), **10 visualizers**, and reactive WS2812 RGB LED.
- **Wi-Fi Streaming:** DLNA/UPnP MediaRenderer + Web Remote at `http://q-tunes.local` with a 384 KB PSRAM ring buffer.
- **AI Companion (Mochi & DJ Neko):** 65 `.anim` OLED expressions, real INMP441 voice capture, 16 device tools, offline fast-path, NVS notes, sleep timer, and free web search fallback.
- **SD Safety:** Deep-sleep `SD_CS` hold, brownout auto-stop (<3.35V), hot-unplug watchdog, and manual safe eject.

## Hardware & Pinout (ESP32-S3 SuperMini)

Avoids strapping pins (`0, 3, 45, 46`) and keeps `UART0` (`43/44`) free.

| Subsystem | Signal | GPIO | Notes |
| :--- | :--- | :--- | :--- |
| **Shared SPI** | MOSI / SCK / MISO | **5 / 7 / 6** | OLED + microSD bus |
| **OLED** | CS / DC / RST | **4 / 2 / 41** | 128×64 SH1106/SSD1306 |
| **microSD** | CS | **8** | Held `HIGH` in deep sleep |
| **I²S Audio / Mic** | BCLK / LRCLK | **17 / 18** | Shared clock lines |
| **MAX98357A Amp** | DOUT | **10** | `SD_MODE` 100kΩ to VDD (mono), `GAIN` to GND |
| **INMP441 Mic** | DIN | **15** | `VDD` 3.3V only, `L/R` tied to GND |
| **USB Host (DAC)** | D- / D+ | **19 / 20** | Not pulled down at boot (preserves CDC flashing) |
| **Buttons** | UP / OK / DN / CANCEL | **39 / 40 / 42 / 21** | Active LOW; `CANCEL` wakes from deep sleep |
| **Misc** | VBAT ADC / RGB / Spare | **1 / 48 / 16** | 100kΩ/100kΩ divider; built-in WS2812 |

**BOM:** ESP32-S3 SuperMini (8MB PSRAM / 8MB Flash), 128×64 SPI OLED, SPI microSD module, MAX98357A + speaker, INMP441 mic, 4 buttons, LiPo + divider, optional FiiO KA11 DAC.

## Controls

| Screen | Input | Action |
| :--- | :--- | :--- |
| **Main Menu** | UP / DN / OK | Scroll / launch mode |
| **Now Playing** | OK (short / hold) | Play-Pause / cycle page `[1/4]`–`[4/4]` |
| **Now Playing** | UP / DN (short / hold) | Prev-Next track / volume |
| **Visualizer** | UP / DN / OK (hold) | Cycle 10 presets / sensitivity |
| **Equalizer** | UP / DN / OK (short / hold) | Adjust band / next band / cycle preset |
| **AI Companion** | OK / UP / DN / CANCEL | Record (3.8s; OK sends early) / Mochi⇄Neko / visual mode / abort |
| **Any Screen** | CANCEL (hold >650ms) | Escape to Main Menu |

## AI Companion (Mochi & DJ Neko)

- **Real Voice Capture:** Records up to ~4.0 s of 14.7 kHz mono PCM16 into PSRAM (3:1 decimated from the live 44.1 kHz stream), trims silence, peak-normalizes (up to 6×), and uploads Base64 WAV to Gemini. Clips under 350 ms or pure silence are skipped.
- **Model Rotation:** Flash-Lite-first (`gemini-flash-lite-latest` → `gemini-3.5-flash-lite` → `gemini-2.5-flash-lite` → `gemini-3.5-flash` → `gemini-2.5-flash` → `gemini-flash-latest` → `gemini-2.0-flash`) with per-model 404/429/5xx cooldowns, pure-C++ JSON parsing (skips `"thought": true`), and auto-retry without tools on HTTP 400.
- **16 Device Tools** (up to 4 calls/turn):
  - Audio: `control_playback`, `set_volume`, `set_eq`, `set_crossfeed`, `set_output`
  - Visuals & Pet: `set_visualizer`, `set_led_mode`, `set_companion`, `play_emotion`, `play_sfx`
  - Utilities: `get_device_status`, `save_note`, `list_notes`, `activate_mode`, `set_sleep_timer`, `web_search`
- **Memory & Quota Savers:** 4-turn / 3-min conversation memory, up to 8 NVS notes (`mochi_notes`), offline fast-path (`tryMatchFastAction`), zero-quota DuckDuckGo + Google News RSS `web_search`, and a static 24 KB Core 0 worker stack (`gemini_worker`).
- **Voice Output Modes:** `SFX` (meow/chirp/purr), `ON-DEVICE RETRO` (offline formant synth), `CLOUD STREAMING` (MP3 TTS over Wi-Fi with retro fallback), and `MUTE`.

## Quick Start

### 1. Prepare microSD (FAT32, 32KB clusters)
- Copy [`sdcard/anim/`](sdcard/anim/) to `/anim/`.
- Put music (`.wav`, `.flac`, `.mp3`, `.m4a`, `.lrc`) in `/music/`.
- Create `/gemini.txt` (do **not** commit your real key — see [`sdcard/gemini.example.txt`](sdcard/gemini.example.txt)):
  ```ini
  api_key=YOUR_GEMINI_API_KEY_HERE
  model=gemini-flash-lite-latest
  companion=MOCHI
  ```

### 2. Build & Flash
```bash
git clone https://github.com/Vivek-live-now/Q-Tune.git
cd Q-Tune
pio run --target upload
pio device monitor -b 115200
```

### 3. Tests
```bash
# 33-point verification suite
python3 tests/test_suite.py

# Native C++ AI companion tests
g++ -std=c++17 -O2 -Iinclude -DHOST_TEST \
  tests/test_ai_companion_host.cpp src/anim_engine.cpp src/ai_companion.cpp src/gemini_client.cpp \
  -o tests/test_ai_companion_bin && ./tests/test_ai_companion_bin
```

## License

[MIT License](LICENSE). Built with `dr_wav`/`dr_flac`, `minimp3`, `arduino-libhelix`, `U8g2`, `FastLED`, and `tjpgd`.
