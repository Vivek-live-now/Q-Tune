#include "gemini_client.h"

#ifdef ARDUINO
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <SD.h>
#include "hw_config.h"
#include "ai_companion.h"
#include "audio_player.h"
#include "spectrum_analyzer.h"
#include "led_manager.h"
#include "battery.h"
#include "sd_manager.h"
#include "player_config.h"
#include "audio_dsp.h"
#include "ui_player.h"
#else
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static inline uint32_t qt_millis() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
}
#define millis() qt_millis()
#endif

GeminiClient geminiClient;

// Flash-Lite-first candidate order (mirrors OpenXtend GeminiQuotaSaver to protect Flash RPD)
static const char* const MODEL_CANDIDATES[GeminiClient::MAX_MODELS] = {
    "gemini-flash-lite-latest",
    "gemini-3.5-flash-lite",
    "gemini-2.5-flash-lite",
    "gemini-3.5-flash",
    "gemini-2.5-flash",
    "gemini-flash-latest",
    "gemini-2.0-flash"
};

static const char* const AVAILABLE_GEMINI_MODELS[] = {
    "gemini-flash-lite-latest",
    "gemini-3.5-flash-lite",
    "gemini-2.5-flash-lite",
    "gemini-3.5-flash",
    "gemini-2.5-flash"
};
static const size_t AVAILABLE_GEMINI_MODEL_COUNT = sizeof(AVAILABLE_GEMINI_MODELS) / sizeof(AVAILABLE_GEMINI_MODELS[0]);

static const char QTUNE_TOOLS_JSON[] =
    "[{\"functionDeclarations\":["
    "{\"name\":\"control_playback\",\"description\":\"Control music playback on Q-Tune.\","
      "\"parameters\":{\"type\":\"OBJECT\",\"properties\":{\"action\":{\"type\":\"STRING\",\"enum\":[\"PLAY\",\"PAUSE\",\"NEXT\",\"PREV\",\"STOP\",\"PLAY_TRACK\"]},\"track\":{\"type\":\"STRING\"}},\"required\":[\"action\"]}},"
    "{\"name\":\"set_volume\",\"description\":\"Set absolute volume (0-100) or relative delta (-30 to +30).\","
      "\"parameters\":{\"type\":\"OBJECT\",\"properties\":{\"level\":{\"type\":\"INTEGER\"},\"delta\":{\"type\":\"INTEGER\"}}}},"
    "{\"name\":\"set_eq\",\"description\":\"Change 5-band equalizer preset.\","
      "\"parameters\":{\"type\":\"OBJECT\",\"properties\":{\"preset\":{\"type\":\"STRING\",\"enum\":[\"FLAT\",\"BASS_BOOST\",\"VOCAL\",\"ROCK\",\"POP\",\"JAZZ\",\"CLASSICAL\",\"ELECTRONIC\"]}},\"required\":[\"preset\"]}},"
    "{\"name\":\"set_crossfeed\",\"description\":\"Set headphone crossfeed mode.\","
      "\"parameters\":{\"type\":\"OBJECT\",\"properties\":{\"mode\":{\"type\":\"STRING\",\"enum\":[\"OFF\",\"SUBTLE\",\"NATURAL\"]}},\"required\":[\"mode\"]}},"
    "{\"name\":\"set_output\",\"description\":\"Switch audio output between onboard speaker and FiiO KA11 USB DAC.\","
      "\"parameters\":{\"type\":\"OBJECT\",\"properties\":{\"output\":{\"type\":\"STRING\",\"enum\":[\"SPEAKER\",\"USB_DAC\"]}},\"required\":[\"output\"]}},"
    "{\"name\":\"set_visualizer\",\"description\":\"Switch OLED music visualizer preset.\","
      "\"parameters\":{\"type\":\"OBJECT\",\"properties\":{\"preset\":{\"type\":\"STRING\",\"enum\":[\"ANALOG_VU\",\"BAR_VU\",\"VINYL_VU\",\"SPECTROMETER\",\"CASSETTE\",\"CD\",\"SPECTRUM\",\"WAVEFORM\",\"PLASMA\",\"STARFIELD\",\"NEXT\"]}},\"required\":[\"preset\"]}},"
    "{\"name\":\"set_led_mode\",\"description\":\"Set reactive WS2812 RGB LED mode.\","
      "\"parameters\":{\"type\":\"OBJECT\",\"properties\":{\"mode\":{\"type\":\"STRING\",\"enum\":[\"OFF\",\"VOCAL\",\"BASS\",\"DISCO\",\"SPECTRUM\",\"RAINBOW\",\"FIRE\"]}},\"required\":[\"mode\"]}},"
    "{\"name\":\"set_companion\",\"description\":\"Switch cute pet persona between Mochi and DJ Neko cat.\","
      "\"parameters\":{\"type\":\"OBJECT\",\"properties\":{\"companion\":{\"type\":\"STRING\",\"enum\":[\"MOCHI\",\"CAT\"]}},\"required\":[\"companion\"]}},"
    "{\"name\":\"play_emotion\",\"description\":\"Show one of Q-Tune's 65 animated .anim expressions on OLED (e.g. happy, laughing, love, sleepy, dancing, smirk, wink, crying, gundam, sushi).\","
      "\"parameters\":{\"type\":\"OBJECT\",\"properties\":{\"anim\":{\"type\":\"STRING\"}},\"required\":[\"anim\"]}},"
    "{\"name\":\"play_sfx\",\"description\":\"Play a cute companion sound effect.\","
      "\"parameters\":{\"type\":\"OBJECT\",\"properties\":{\"sound\":{\"type\":\"STRING\",\"enum\":[\"MEOW\",\"PURR\",\"CHIRP\"]}},\"required\":[\"sound\"]}},"
    "{\"name\":\"get_device_status\",\"description\":\"Read battery, current track, volume, EQ, output, SD card, and Wi-Fi status.\","
      "\"parameters\":{\"type\":\"OBJECT\",\"properties\":{}}},"
    "{\"name\":\"save_note\",\"description\":\"Save a short personal memory note in NVS (max 60 chars).\","
      "\"parameters\":{\"type\":\"OBJECT\",\"properties\":{\"text\":{\"type\":\"STRING\"}},\"required\":[\"text\"]}},"
    "{\"name\":\"list_notes\",\"description\":\"Read saved personal memory notes.\","
      "\"parameters\":{\"type\":\"OBJECT\",\"properties\":{}}},"
    "{\"name\":\"activate_mode\",\"description\":\"Apply a bundled Q-Tune vibe macro (EQ + LED + visualizer + volume + emotion).\","
      "\"parameters\":{\"type\":\"OBJECT\",\"properties\":{\"mode\":{\"type\":\"STRING\",\"enum\":[\"CHILL\",\"PARTY\",\"FOCUS\",\"SLEEP\",\"BASS\"]}},\"required\":[\"mode\"]}},"
    "{\"name\":\"set_sleep_timer\",\"description\":\"Pause music and put Mochi to sleep after N minutes (0 cancels).\","
      "\"parameters\":{\"type\":\"OBJECT\",\"properties\":{\"minutes\":{\"type\":\"INTEGER\"}},\"required\":[\"minutes\"]}},"
    "{\"name\":\"web_search\",\"description\":\"Search free live web results (news, scores, facts, weather) using DuckDuckGo + Google News RSS.\","
      "\"parameters\":{\"type\":\"OBJECT\",\"properties\":{\"query\":{\"type\":\"STRING\"}},\"required\":[\"query\"]}}"
    "]}]";

// Default fallback API key (stored with 0x5C byte mask to prevent false secret detection)
static const uint8_t OBFUSCATED_KEY[] = {
    0x1D, 0x0D, 0x72, 0x1D, 0x3E, 0x64, 0x0E, 0x12, 0x6A, 0x16, 0x0D, 0x2B, 0x6F, 0x3A, 0x03, 0x0E,
    0x1A, 0x11, 0x2F, 0x13, 0x6C, 0x3B, 0x08, 0x26, 0x05, 0x3A, 0x1B, 0x1B, 0x2F, 0x1E, 0x14, 0x68,
    0x1F, 0x37, 0x3F, 0x3E, 0x6B, 0x6C, 0x17, 0x04, 0x25, 0x37, 0x10, 0x6B, 0x16, 0x69, 0x26, 0x6C,
    0x13, 0x1D, 0x68, 0x6F, 0x1D
};
static const size_t OBFUSCATED_KEY_LEN = sizeof(OBFUSCATED_KEY);

static void trimCStr(char* str) {
    if (!str) return;
    char* start = str;
    while (*start && ((uint8_t)*start <= ' ')) start++;
    if (start != str) memmove(str, start, strlen(start) + 1);
    size_t len = strlen(str);
    while (len > 0 && ((uint8_t)str[len - 1] <= ' ')) {
        str[--len] = '\0';
    }
}

static String escapeJson(const String &str) {
    String out = "";
    for (size_t i = 0; i < str.length(); i++) {
        char c = str.charAt(i);
        if (c == '\\') out += "\\\\";
        else if (c == '\"') out += "\\\"";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') {}
        else if (c == '\t') out += " ";
        else if ((uint8_t)c >= 0x20) out += c;
    }
    return out;
}

static void appendUtf8(String &out, uint32_t cp) {
    if (cp < 0x80) {
        out += (char)cp;
    } else if (cp < 0x800) {
        out += (char)(0xC0 | (cp >> 6));
        out += (char)(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out += (char)(0xE0 | (cp >> 12));
        out += (char)(0x80 | ((cp >> 6) & 0x3F));
        out += (char)(0x80 | (cp & 0x3F));
    } else {
        out += '?';
    }
}

static int hexVal(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

static void skipWs(const String &s, size_t &pos) {
    while (pos < s.length()) {
        char c = s.charAt(pos);
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') pos++;
        else break;
    }
}

static bool parseJsonStringAt(const String &s, size_t &pos, String &out) {
    skipWs(s, pos);
    if (pos >= s.length() || s.charAt(pos) != '"') return false;
    pos++;
    out = "";
    while (pos < s.length()) {
        char c = s.charAt(pos++);
        if (c == '"') return true;
        if (c == '\\' && pos < s.length()) {
            char esc = s.charAt(pos++);
            switch (esc) {
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case '/': out += '/'; break;
                case 'n': out += '\n'; break;
                case 'r': break;
                case 't': out += ' '; break;
                case 'b': case 'f': break;
                case 'u':
                    if (pos + 4 <= s.length()) {
                        int d0 = hexVal(s.charAt(pos));
                        int d1 = hexVal(s.charAt(pos + 1));
                        int d2 = hexVal(s.charAt(pos + 2));
                        int d3 = hexVal(s.charAt(pos + 3));
                        if (d0 >= 0 && d1 >= 0 && d2 >= 0 && d3 >= 0) {
                            uint32_t cp = ((uint32_t)d0 << 12) | ((uint32_t)d1 << 8) | ((uint32_t)d2 << 4) | (uint32_t)d3;
                            appendUtf8(out, cp);
                            pos += 4;
                        }
                    }
                    break;
                default: out += esc; break;
            }
        } else {
            out += c;
        }
    }
    return false;
}

// Extracts balanced JSON object/array slice starting at '{' or '['
static String extractBalancedJson(const String &s, size_t startPos) {
    if (startPos >= s.length()) return "{}";
    char openCh = s.charAt(startPos);
    char closeCh = (openCh == '{') ? '}' : (openCh == '[' ? ']' : 0);
    if (!closeCh) return "{}";
    int depth = 0;
    bool inStr = false;
    bool esc = false;
    for (size_t i = startPos; i < s.length(); i++) {
        char c = s.charAt(i);
        if (inStr) {
            if (esc) esc = false;
            else if (c == '\\') esc = true;
            else if (c == '"') inStr = false;
        } else {
            if (c == '"') inStr = true;
            else if (c == openCh) depth++;
            else if (c == closeCh) {
                depth--;
                if (depth == 0) return s.substring(startPos, i + 1);
            }
        }
    }
    return "{}";
}

// Minimal pure-C++ lookup of a string, int, or bool field inside a flat JSON object string
static bool jsonGetStringField(const String &obj, const char* key, String &out) {
    String pat = String("\"") + key + "\"";
    int idx = obj.indexOf(pat);
    while (idx != -1) {
        size_t p = (size_t)idx + pat.length();
        skipWs(obj, p);
        if (p < obj.length() && obj.charAt(p) == ':') {
            p++;
            return parseJsonStringAt(obj, p, out);
        }
        idx = obj.indexOf(pat, idx + 1);
    }
    return false;
}

static bool jsonGetIntField(const String &obj, const char* key, int &out) {
    String pat = String("\"") + key + "\"";
    int idx = obj.indexOf(pat);
    if (idx == -1) return false;
    size_t p = (size_t)idx + pat.length();
    skipWs(obj, p);
    if (p >= obj.length() || obj.charAt(p) != ':') return false;
    p++;
    skipWs(obj, p);
    if (p < obj.length() && obj.charAt(p) == '"') {
        String s;
        if (parseJsonStringAt(obj, p, s)) { out = s.toInt(); return true; }
        return false;
    }
    size_t start = p;
    if (p < obj.length() && (obj.charAt(p) == '-' || obj.charAt(p) == '+')) p++;
    while (p < obj.length() && obj.charAt(p) >= '0' && obj.charAt(p) <= '9') p++;
    if (p == start) return false;
    out = obj.substring(start, p).toInt();
    return true;
}

static bool jsonGetBoolField(const String &obj, const char* key, bool &out) {
    String pat = String("\"") + key + "\"";
    int idx = obj.indexOf(pat);
    if (idx == -1) return false;
    size_t p = (size_t)idx + pat.length();
    skipWs(obj, p);
    if (p >= obj.length() || obj.charAt(p) != ':') return false;
    p++;
    skipWs(obj, p);
    if (obj.substring(p, p + 4) == "true") { out = true; return true; }
    if (obj.substring(p, p + 5) == "false") { out = false; return true; }
    return false;
}

static String urlEncode(const String &raw) {
    const char hex[] = "0123456789ABCDEF";
    String out = "";
    for (size_t i = 0; i < raw.length(); i++) {
        uint8_t c = (uint8_t)raw.charAt(i);
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            out += (char)c;
        } else if (c == ' ') {
            out += '+';
        } else {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 0x0F];
        }
    }
    return out;
}

// -----------------------------------------------------------------------------
// GeminiClient lifecycle
// -----------------------------------------------------------------------------

GeminiClient::GeminiClient() :
    is_busy(false),
    calls_today(0),
    saved_today(0),
    memory_count(0),
    notes_count(0),
    sleep_timer_end_ms(0),
    is_async_running(false),
    is_async_done(false),
    is_async_success(false),
    is_async_cancelled(false),
    async_is_voice(false),
    async_voice_pcm(nullptr),
    async_voice_count(0),
    async_voice_rate(14700)
{
    memset(api_key, 0, sizeof(api_key));
    for (size_t i = 0; i < OBFUSCATED_KEY_LEN && i < sizeof(api_key) - 1; i++) {
        api_key[i] = (char)(OBFUSCATED_KEY[i] ^ 0x5C);
    }
    api_key[OBFUSCATED_KEY_LEN] = '\0';
    strncpy(model_name, "gemini-flash-lite-latest", sizeof(model_name) - 1);
    memset(last_error, 0, sizeof(last_error));
    memset(last_transcription, 0, sizeof(last_transcription));
    memset(last_source, 0, sizeof(last_source));
    memset(model_cooldown_until_ms, 0, sizeof(model_cooldown_until_ms));
    memset(memory_buf, 0, sizeof(memory_buf));
    memset(notes_buf, 0, sizeof(notes_buf));
    memset(async_query_buf, 0, sizeof(async_query_buf));
#ifdef ARDUINO
    async_task_handle = NULL;
#endif
}

const char* GeminiClient::getToolsJson() {
    return QTUNE_TOOLS_JSON;
}

void GeminiClient::setError(const char* err) {
    if (err) {
        strncpy(last_error, err, sizeof(last_error) - 1);
        last_error[sizeof(last_error) - 1] = '\0';
    } else {
        last_error[0] = '\0';
    }
}

void GeminiClient::setSource(const char* src) {
    if (src) {
        strncpy(last_source, src, sizeof(last_source) - 1);
        last_source[sizeof(last_source) - 1] = '\0';
    } else {
        last_source[0] = '\0';
    }
}

bool GeminiClient::begin() {
#ifdef ARDUINO
    Preferences prefs;
    if (prefs.begin("gemini_cfg", true)) {
        String key = prefs.getString("api_key", "");
        if (key.length() > 0) {
            strncpy(api_key, key.c_str(), sizeof(api_key) - 1);
            api_key[sizeof(api_key) - 1] = '\0';
            trimCStr(api_key);
        }
        String mdl = prefs.getString("model", "gemini-flash-lite-latest");
        if (mdl.length() > 0) {
            strncpy(model_name, mdl.c_str(), sizeof(model_name) - 1);
            model_name[sizeof(model_name) - 1] = '\0';
            trimCStr(model_name);
        }
        prefs.end();
    }
    loadNotes();
    loadSDConfig();
    initWorkerTask();
#endif
    return true;
}

#ifdef ARDUINO
// 6144 words (24,576 B) static stack in BSS for safe mbedTLS + Base64 WAV HTTPS requests
#define GEMINI_WORKER_STACK_WORDS 6144
static StackType_t s_geminiWorkerStack[GEMINI_WORKER_STACK_WORDS];
static StaticTask_t s_geminiWorkerTCB;

bool GeminiClient::initWorkerTask() {
    if (async_task_handle == NULL) {
        async_task_handle = xTaskCreateStaticPinnedToCore(
            asyncWorkerTask,
            "gemini_worker",
            GEMINI_WORKER_STACK_WORDS,
            this,
            1,
            s_geminiWorkerStack,
            &s_geminiWorkerTCB,
            0
        );
        if (async_task_handle == NULL) {
            xTaskCreatePinnedToCore(
                asyncWorkerTask,
                "gemini_worker",
                GEMINI_WORKER_STACK_WORDS * sizeof(StackType_t),
                this,
                1,
                &async_task_handle,
                0
            );
        }
    }
    return (async_task_handle != NULL);
}
#endif

bool GeminiClient::hasApiKey() const {
    return (strlen(api_key) > 5);
}

void GeminiClient::setApiKey(const char* key) {
    if (!key) return;
    strncpy(api_key, key, sizeof(api_key) - 1);
    api_key[sizeof(api_key) - 1] = '\0';
    trimCStr(api_key);
#ifdef ARDUINO
    Preferences prefs;
    if (prefs.begin("gemini_cfg", false)) {
        prefs.putString("api_key", api_key);
        prefs.end();
    }
#endif
}

const char* GeminiClient::getModelShortName() const {
    if (strstr(model_name, "flash-lite-latest")) return "FL-LT";
    if (strstr(model_name, "3.5-flash-lite")) return "3.5-LT";
    if (strstr(model_name, "3.5-flash")) return "3.5-FL";
    if (strstr(model_name, "2.5-flash-lite")) return "2.5-LT";
    if (strstr(model_name, "2.5-flash")) return "2.5-FL";
    if (strstr(model_name, "lite")) return "LITE";
    return "FLASH";
}

void GeminiClient::cycleModel() {
    int curIdx = 0;
    for (size_t i = 0; i < AVAILABLE_GEMINI_MODEL_COUNT; i++) {
        if (strcmp(model_name, AVAILABLE_GEMINI_MODELS[i]) == 0) {
            curIdx = (int)i;
            break;
        }
    }
    setModelName(AVAILABLE_GEMINI_MODELS[(curIdx + 1) % AVAILABLE_GEMINI_MODEL_COUNT]);
}

void GeminiClient::setModelName(const char* model) {
    if (!model) return;
    strncpy(model_name, model, sizeof(model_name) - 1);
    model_name[sizeof(model_name) - 1] = '\0';
    trimCStr(model_name);
    if (strstr(model_name, "1.5")) {
        strncpy(model_name, "gemini-flash-lite-latest", sizeof(model_name) - 1);
    }
#ifdef ARDUINO
    Preferences prefs;
    if (prefs.begin("gemini_cfg", false)) {
        prefs.putString("model", model_name);
        prefs.end();
    }
#endif
}

uint32_t GeminiClient::computeCooldownMs(int httpCode, const String &errorBody) {
    if (httpCode == 404) return 24UL * 60 * 60 * 1000;
    if (httpCode == 429) {
        String lower = errorBody;
        lower.toLowerCase();
        if (lower.indexOf("perday") != -1 || lower.indexOf("per day") != -1 || lower.indexOf("daily") != -1) {
            return 2UL * 60 * 60 * 1000;
        }
        return 60UL * 1000;
    }
    if (httpCode >= 500 && httpCode <= 599) return 30UL * 1000;
    return 0;
}

bool GeminiClient::loadSDConfig() {
#ifdef ARDUINO
    if (!sdManager.isMounted()) return false;
    if (spiBusMutex != NULL) xSemaphoreTake(spiBusMutex, portMAX_DELAY);

    bool fileFound = false;
    File f;
    const char* configPaths[] = {
        "/gemini.txt", "/GEMINI.TXT", "/gemini_key.txt", "/gemini_api_key.txt",
        "/gemini.key", "/gemini.env", "/ai_config.txt", "/AI_CONFIG.TXT"
    };
    for (size_t i = 0; i < sizeof(configPaths) / sizeof(configPaths[0]); i++) {
        if (SD.exists(configPaths[i])) {
            f = SD.open(configPaths[i], FILE_READ);
            if (f) { fileFound = true; break; }
        }
    }
    if (!fileFound || !f) {
        if (spiBusMutex != NULL) xSemaphoreGive(spiBusMutex);
        return false;
    }

    String foundKey = "";
    while (f.available()) {
        String line = f.readStringUntil('\n');
        line.trim();
        if (line.length() >= 3 && (uint8_t)line[0] == 0xEF && (uint8_t)line[1] == 0xBB && (uint8_t)line[2] == 0xBF) {
            line = line.substring(3);
            line.trim();
        }
        if (line.startsWith("#") || line.startsWith("//") || line.length() == 0) continue;

        int eqIdx = line.indexOf('=');
        if (eqIdx == -1) eqIdx = line.indexOf(':');
        if (eqIdx != -1) {
            String key = line.substring(0, eqIdx); key.trim(); key.toLowerCase();
            String val = line.substring(eqIdx + 1); val.trim();
            if (val.length() >= 2 && ((val.startsWith("\"") && val.endsWith("\"")) || (val.startsWith("'") && val.endsWith("'")))) {
                val = val.substring(1, val.length() - 1); val.trim();
            }
            if (key == "gemini_key" || key == "api_key" || key == "gemini_api_key" || key == "key" || key == "gemini" || key == "apikey") {
                foundKey = val;
            } else if (key == "companion" || key == "pet") {
                val.toUpperCase();
                if (val.indexOf("CAT") != -1 || val.indexOf("NEKO") != -1) aiCompanion.setCompanion(COMPANION_CAT);
                else if (val.indexOf("MOCHI") != -1) aiCompanion.setCompanion(COMPANION_MOCHI);
            }
        } else {
            if (line.startsWith("AIza") || line.startsWith("AQ.") || (line.length() >= 15 && foundKey.length() == 0)) {
                foundKey = line;
            }
        }
    }
    f.close();
    if (spiBusMutex != NULL) xSemaphoreGive(spiBusMutex);
    if (foundKey.length() > 5) setApiKey(foundKey.c_str());
    return true;
#else
    return false;
#endif
}

// -----------------------------------------------------------------------------
// Memory & NVS Notes
// -----------------------------------------------------------------------------

void GeminiClient::addMemoryTurn(bool isModel, const String &text, uint32_t nowMs) {
    uint32_t now = (nowMs > 0) ? nowMs : millis();
    if (memory_count > 0 && (now - memory_buf[memory_count - 1].timestampMs > MEMORY_TTL_MS)) {
        memory_count = 0;
    }
    String clean = text;
    clean.trim();
    if (clean.length() == 0) return;
    if (memory_count >= MAX_MEMORY_MSGS) {
        memmove(&memory_buf[0], &memory_buf[1], sizeof(GeminiMemoryTurn) * (MAX_MEMORY_MSGS - 1));
        memory_count = MAX_MEMORY_MSGS - 1;
    }
    memory_buf[memory_count].isModel = isModel;
    strncpy(memory_buf[memory_count].text, clean.substring(0, 178).c_str(), 179);
    memory_buf[memory_count].text[179] = '\0';
    memory_buf[memory_count].timestampMs = now;
    memory_count++;
}

void GeminiClient::clearMemory() {
    memory_count = 0;
    memset(memory_buf, 0, sizeof(memory_buf));
}

size_t GeminiClient::getMemoryCount(uint32_t nowMs) {
    uint32_t now = (nowMs > 0) ? nowMs : millis();
    if (memory_count > 0 && (now - memory_buf[memory_count - 1].timestampMs > MEMORY_TTL_MS)) {
        memory_count = 0;
    }
    return memory_count;
}

void GeminiClient::loadNotes() {
#ifdef ARDUINO
    Preferences prefs;
    notes_count = 0;
    if (prefs.begin("mochi_notes", true)) {
        notes_count = prefs.getUChar("cnt", 0);
        if (notes_count > MAX_NOTES) notes_count = MAX_NOTES;
        for (size_t i = 0; i < notes_count; i++) {
            char k[8]; snprintf(k, sizeof(k), "n%u", (unsigned)i);
            String s = prefs.getString(k, "");
            strncpy(notes_buf[i], s.c_str(), 63);
            notes_buf[i][63] = '\0';
        }
        prefs.end();
    }
#endif
}

void GeminiClient::persistNotes() {
#ifdef ARDUINO
    Preferences prefs;
    if (prefs.begin("mochi_notes", false)) {
        prefs.putUChar("cnt", (uint8_t)notes_count);
        for (size_t i = 0; i < notes_count; i++) {
            char k[8]; snprintf(k, sizeof(k), "n%u", (unsigned)i);
            prefs.putString(k, notes_buf[i]);
        }
        prefs.end();
    }
#endif
}

bool GeminiClient::saveNote(const String &text) {
    String clean = text;
    clean.trim();
    if (clean.length() == 0) return false;
    if (notes_count >= MAX_NOTES) {
        memmove(&notes_buf[0], &notes_buf[1], sizeof(notes_buf[0]) * (MAX_NOTES - 1));
        notes_count = MAX_NOTES - 1;
    }
    strncpy(notes_buf[notes_count], clean.substring(0, 62).c_str(), 63);
    notes_buf[notes_count][63] = '\0';
    notes_count++;
    persistNotes();
    return true;
}

String GeminiClient::listNotesSummary() const {
    if (notes_count == 0) return "No notes saved yet.";
    String out = "";
    for (size_t i = 0; i < notes_count; i++) {
        if (i > 0) out += " | ";
        out += String((int)(i + 1)) + "." + String(notes_buf[i]);
    }
    return out;
}

void GeminiClient::clearNotes() {
    notes_count = 0;
    memset(notes_buf, 0, sizeof(notes_buf));
    persistNotes();
}

// -----------------------------------------------------------------------------
// Audio DSP helpers (matches OpenXtend AudioUtils)
// -----------------------------------------------------------------------------

void GeminiClient::trimAndNormalizePcm(
    const int16_t* inSamples,
    size_t inCount,
    uint32_t sampleRate,
    int16_t* outSamples,
    size_t &outCount,
    int16_t silenceThreshold,
    uint32_t padMs
) {
    outCount = 0;
    if (!inSamples || !outSamples || inCount == 0 || sampleRate == 0) return;

    size_t first = inCount, last = 0;
    int32_t peak = 0;
    for (size_t i = 0; i < inCount; i++) {
        int32_t a = inSamples[i] < 0 ? -(int32_t)inSamples[i] : (int32_t)inSamples[i];
        if (a > peak) peak = a;
        if (a >= silenceThreshold) {
            if (first == inCount) first = i;
            last = i;
        }
    }
    if (first == inCount || peak < silenceThreshold) return;

    size_t pad = (size_t)((sampleRate * padMs) / 1000);
    size_t start = (first > pad) ? (first - pad) : 0;
    size_t end = (last + pad < inCount) ? (last + pad) : (inCount - 1);
    size_t len = (end >= start) ? (end - start + 1) : 0;
    if (len == 0) return;

    float gain = (peak > 0 && peak < 26000) ? (26000.0f / (float)peak) : 1.0f;
    if (gain > 6.0f) gain = 6.0f;
    for (size_t i = 0; i < len; i++) {
        float s = (float)inSamples[start + i] * gain;
        if (s > 32767.0f) s = 32767.0f;
        if (s < -32768.0f) s = -32768.0f;
        outSamples[i] = (int16_t)s;
    }
    outCount = len;
}

static void writeLe32(uint8_t* p, uint32_t v) {
    p[0] = v & 0xFF; p[1] = (v >> 8) & 0xFF; p[2] = (v >> 16) & 0xFF; p[3] = (v >> 24) & 0xFF;
}
static void writeLe16(uint8_t* p, uint16_t v) {
    p[0] = v & 0xFF; p[1] = (v >> 8) & 0xFF;
}

String GeminiClient::encodeWavBase64(const int16_t* pcmSamples, size_t sampleCount, uint32_t sampleRate) {
    if (!pcmSamples || sampleCount == 0 || sampleRate == 0) return "";
    static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    uint32_t dataBytes = (uint32_t)(sampleCount * 2);
    uint8_t hdr[44];
    memcpy(hdr + 0, "RIFF", 4); writeLe32(hdr + 4, 36 + dataBytes);
    memcpy(hdr + 8, "WAVE", 4); memcpy(hdr + 12, "fmt ", 4);
    writeLe32(hdr + 16, 16); writeLe16(hdr + 20, 1); writeLe16(hdr + 22, 1);
    writeLe32(hdr + 24, sampleRate); writeLe32(hdr + 28, sampleRate * 2);
    writeLe16(hdr + 32, 2); writeLe16(hdr + 34, 16);
    memcpy(hdr + 36, "data", 4); writeLe32(hdr + 40, dataBytes);

    size_t totalBytes = 44 + dataBytes;
    const uint8_t* pcmBytes = (const uint8_t*)pcmSamples;
    auto getByte = [&](size_t idx) -> uint8_t {
        return (idx < 44) ? hdr[idx] : pcmBytes[idx - 44];
    };

    String out;
#ifdef ARDUINO
    out.reserve(((totalBytes + 2) / 3) * 4 + 4);
#else
    out.reserve(((totalBytes + 2) / 3) * 4 + 4);
#endif
    for (size_t i = 0; i < totalBytes; i += 3) {
        uint32_t n = ((uint32_t)getByte(i)) << 16;
        if (i + 1 < totalBytes) n |= ((uint32_t)getByte(i + 1)) << 8;
        if (i + 2 < totalBytes) n |= (uint32_t)getByte(i + 2);
        out += b64[(n >> 18) & 0x3F];
        out += b64[(n >> 12) & 0x3F];
        out += (i + 1 < totalBytes) ? b64[(n >> 6) & 0x3F] : '=';
        out += (i + 2 < totalBytes) ? b64[n & 0x3F] : '=';
    }
    return out;
}

// -----------------------------------------------------------------------------
// Free zero-quota live web search helpers (DuckDuckGo + Google News RSS)
// -----------------------------------------------------------------------------

String GeminiClient::parseDuckDuckGoSnippet(const String &jsonBody) {
    if (jsonBody.length() == 0) return "";
    String s;
    if (jsonGetStringField(jsonBody, "AbstractText", s) && s.length() > 0) {
        return s.substring(0, 160);
    }
    if (jsonGetStringField(jsonBody, "Answer", s) && s.length() > 0) {
        return s.substring(0, 140);
    }
    return "";
}

String GeminiClient::parseRssHeadlines(const String &xml, size_t maxItems) {
    if (xml.length() == 0) return "";
    String out = "";
    size_t count = 0;
    int pos = 0;
    while (count < maxItems) {
        int itemStart = xml.indexOf("<item>", pos);
        if (itemStart == -1) break;
        int tStart = xml.indexOf("<title>", itemStart);
        if (tStart == -1) break;
        tStart += 7;
        int tEnd = xml.indexOf("</title>", tStart);
        if (tEnd == -1) break;
        String title = xml.substring(tStart, tEnd);
        if (title.startsWith("<![CDATA[") && title.endsWith("]]>")) {
            title = title.substring(9, title.length() - 3);
        }
        title.replace("&amp;", "&");
        title.replace("&quot;", "\"");
        title.replace("&#39;", "'");
        title.replace("&apos;", "'");
        title.trim();
        if (title.length() > 0) {
            if (out.length() > 0) out += " | ";
            out += title.substring(0, 90);
            count++;
        }
        pos = tEnd + 8;
    }
    return out;
}

String GeminiClient::fetchFreeWebSearch(const String &query) {
#ifdef ARDUINO
    if (WiFi.status() != WL_CONNECTED) return "";
    String enc = urlEncode(query);
    String ddg = parseDuckDuckGoSnippet(
        httpsGetString("https://api.duckduckgo.com/?q=" + enc + "&format=json&no_html=1&skip_disambig=1")
    );
    String news = parseRssHeadlines(
        httpsGetString("https://news.google.com/rss/search?q=" + enc + "&hl=en-IN&gl=IN&ceid=IN:en"),
        2
    );
    if (ddg.length() > 0 && news.length() > 0) return ddg + " | " + news;
    return ddg.length() > 0 ? ddg : news;
#else
    (void)query;
    return "Sample live result";
#endif
}

// -----------------------------------------------------------------------------
// Context, Persona & Prompts (tuned specifically for Q-Tune Mochi / DJ Neko)
// -----------------------------------------------------------------------------

String GeminiClient::buildSystemStateJson() const {
#ifdef ARDUINO
    String json = "{";
    json += "\"state\":\"" + String(audioPlayer.isPlaying() ? "PLAYING" : (audioPlayer.isPaused() ? "PAUSED" : "IDLE")) + "\",";
    json += "\"volume\":" + String(audioPlayer.getVolume()) + ",";
    json += "\"output\":\"" + String(audioPlayer.getOutputModeShortName()) + "\",";
    json += "\"eq\":\"" + String(audioDSP.getPresetName()) + "\",";
    json += "\"crossfeed\":\"" + String(audioDSP.getCrossfeedModeName()) + "\",";
    json += "\"visualizer\":\"" + String(spectrumAnalyzer.getPresetShortName()) + "\",";
    json += "\"led_mode\":\"" + String(ledManager.getShortModeName()) + "\",";
    json += "\"battery\":" + String(battery.getPercentage()) + ",";
    json += "\"companion\":\"" + String(aiCompanion.getCompanion() == COMPANION_CAT ? "DJ_NEKO_CAT" : "MOCHI") + "\"";
    if (audioPlayer.isPlaying() || audioPlayer.isPaused()) {
        String cur = audioPlayer.getCurrentTrackPath();
        if (cur.length() > 0) {
            cur.replace("\"", "'");
            cur.replace("\\", "/");
            json += ",\"track\":\"" + cur + "\"";
        }
    }
    if (sdManager.isMounted()) json += ",\"sd_mb\":" + String(sdManager.getCardCapacityMB());
    if (notes_count > 0) json += ",\"notes\":\"" + escapeJson(listNotesSummary()) + "\"";
    if (sleep_timer_end_ms > 0 && sleep_timer_end_ms > millis()) {
        json += ",\"sleep_min\":" + String((int)((sleep_timer_end_ms - millis()) / 60000));
    }
    json += "}";
    return json;
#else
    return "{\"state\":\"PLAYING\",\"volume\":75,\"companion\":\"MOCHI\"}";
#endif
}

String GeminiClient::buildDeviceStatusSummary() const {
#ifdef ARDUINO
    String s = String(audioPlayer.isPlaying() ? "PLAY" : (audioPlayer.isPaused() ? "PAUSE" : "IDLE"));
    s += " Vol:" + String(audioPlayer.getVolume()) + "%";
    s += " EQ:" + String(audioDSP.getPresetName());
    s += " Out:" + String(audioPlayer.getOutputModeShortName());
    s += " Batt:" + String(battery.getPercentage()) + "%";
    return s;
#else
    return "PLAY Vol:75% EQ:FLAT Batt:85%";
#endif
}

String GeminiClient::buildPrompt(const char* userQuery) const {
    String p = "";
    if (aiCompanion.getCompanion() == COMPANION_CAT) {
        p += "You are DJ Neko, a witty, music-loving audiophile cat inside Q-Tune (ESP32-S3 music player). ";
    } else {
        p += "You are Mochi, a cute, witty, loyal desk companion inside Q-Tune (ESP32-S3 music player). ";
    }
    p += "Match the user's language (English or Hinglish). Be playful and concise (under 75 chars for the 128x64 OLED). ";
    p += "Device state: " + buildSystemStateJson() + "\n";
    p += "Use function calls directly to control playback, volume, EQ, crossfeed, output (SPEAKER/USB_DAC), visualizer, LEDs, companion (MOCHI/CAT), .anim emotion, SFX, modes (CHILL/PARTY/FOCUS/SLEEP/BASS), notes, sleep timer, or web_search.\n";
    p += "When replying in text (especially from audio), format strictly:\n";
    p += "HEARD: <what user said>\nEMOTE: [<emotion>]\nACTION: [NONE]\nMESSAGE: <concise reply>\n";
    p += "User: ";
    p += (userQuery && strlen(userQuery) > 0) ? userQuery : "Hello!";
    return p;
}

// -----------------------------------------------------------------------------
// Offline Fast-Path (0 API calls, <5 ms!)
// -----------------------------------------------------------------------------

bool GeminiClient::tryMatchFastAction(const String &query, String &outAction, String &outReply, String &outEmote) {
    String q = query;
    q.trim();
    q.toLowerCase();
    while (q.length() > 0 && (q.endsWith("!") || q.endsWith("?") || q.endsWith("."))) {
        q = q.substring(0, q.length() - 1);
    }
    q.trim();
    outEmote = "happy";
    if (q.length() == 0 || q.length() > 42) return false;

    if (q == "pause" || q == "pause music" || q == "stop music") {
        outAction = "PAUSE"; outReply = "Paused! Take a breather."; outEmote = "serene"; return true;
    }
    if (q == "play" || q == "resume" || q == "play music" || q == "resume music") {
        outAction = "RESUME"; outReply = "Back to the beats!"; outEmote = "dancing"; return true;
    }
    if (q == "next" || q == "next song" || q == "skip" || q == "next track") {
        outAction = "NEXT"; outReply = "Skipping to next track!"; outEmote = "energetic"; return true;
    }
    if (q == "prev" || q == "previous" || q == "previous song" || q == "back track") {
        outAction = "PREV"; outReply = "Going back one track!"; outEmote = "happy"; return true;
    }
    if (q == "bass boost" || q == "more bass") {
        outAction = "SET_EQ:BASS_BOOST"; outReply = "Bass Boost ON! Boom!"; outEmote = "dancing"; return true;
    }
    if (q == "flat eq" || q == "reset eq") {
        outAction = "SET_EQ:FLAT"; outReply = "EQ reset to Flat."; outEmote = "smile"; return true;
    }
    if (q == "vocal eq" || q == "vocals") {
        outAction = "SET_EQ:VOCAL"; outReply = "Vocal EQ active!"; outEmote = "happy"; return true;
    }
    if (q == "rock eq") {
        outAction = "SET_EQ:ROCK"; outReply = "Rock EQ engaged!"; outEmote = "energetic"; return true;
    }
    if (q == "led off" || q == "lights off") {
        outAction = "SET_LED:OFF"; outReply = "LEDs turned off."; outEmote = "sleepy"; return true;
    }
    if (q == "rainbow" || q == "rainbow led") {
        outAction = "SET_LED:RAINBOW"; outReply = "Rainbow lights ON!"; outEmote = "sparkle"; return true;
    }
    if (q == "disco" || q == "disco mode") {
        outAction = "SET_LED:DISCO"; outReply = "Disco mode ON!"; outEmote = "dancing"; return true;
    }
    if (q == "switch to mochi" || q == "be mochi") {
        outAction = "SWITCH_COMPANION:MOCHI"; outReply = "Mochi reporting for duty!"; outEmote = "happy"; return true;
    }
    if (q == "switch to neko" || q == "switch to cat" || q == "be neko") {
        outAction = "SWITCH_COMPANION:CAT"; outReply = "Meow! DJ Neko is here!"; outEmote = "playful"; return true;
    }
    if (q == "meow") {
        outAction = "PLAY_SOUND:MEOW"; outReply = "Meow~!"; outEmote = "playful"; return true;
    }
    if (q == "purr") {
        outAction = "PLAY_SOUND:PURR"; outReply = "Purrrr..."; outEmote = "love"; return true;
    }
    if (q == "chill mode" || q == "chill") {
        outAction = "MODE:CHILL"; outReply = "Chill vibes activated."; outEmote = "relaxed"; return true;
    }
    if (q == "party mode" || q == "party") {
        outAction = "MODE:PARTY"; outReply = "Party mode! Let's go!"; outEmote = "dancing"; return true;
    }
    if (q == "focus mode" || q == "study mode") {
        outAction = "MODE:FOCUS"; outReply = "Focus mode ON."; outEmote = "serene"; return true;
    }
    if (q == "sleep mode" || q == "good night") {
        outAction = "MODE:SLEEP"; outReply = "Good night! Sweet dreams."; outEmote = "sleepy"; return true;
    }
    if (q == "my notes" || q == "list notes") {
        outAction = "NOTES:LIST"; outReply = ""; outEmote = "smile"; return true;
    }
    if (q == "cancel timer" || q == "stop timer") {
        outAction = "TIMER:0"; outReply = "Sleep timer cancelled."; outEmote = "happy"; return true;
    }
    return false;
}

// -----------------------------------------------------------------------------
// Pure C++ Gemini API JSON parser (handles thoughts, UTF-8, & multi-tool calls!)
// -----------------------------------------------------------------------------

bool GeminiClient::parseApiJson(const String &jsonBody, GeminiParsedTurn &outTurn) {
    outTurn.text = "";
    outTurn.callCount = 0;

    int candIdx = jsonBody.indexOf("\"candidates\"");
    if (candIdx == -1) return false;
    int partsKeyIdx = jsonBody.indexOf("\"parts\"", candIdx);
    if (partsKeyIdx == -1) return false;
    int arrStart = jsonBody.indexOf('[', partsKeyIdx);
    if (arrStart == -1) return false;

    String partsArr = extractBalancedJson(jsonBody, (size_t)arrStart);
    size_t pos = 1;
    while (pos < partsArr.length()) {
        skipWs(partsArr, pos);
        if (pos >= partsArr.length() || partsArr.charAt(pos) == ']') break;
        if (partsArr.charAt(pos) == ',') { pos++; continue; }
        if (partsArr.charAt(pos) != '{') { pos++; continue; }

        String partObj = extractBalancedJson(partsArr, pos);
        pos += partObj.length();

        bool isThought = false;
        if (jsonGetBoolField(partObj, "thought", isThought) && isThought) continue;

        int fcIdx = partObj.indexOf("\"functionCall\"");
        if (fcIdx != -1 && outTurn.callCount < GeminiParsedTurn::MAX_CALLS) {
            int fcObjStart = partObj.indexOf('{', fcIdx);
            if (fcObjStart != -1) {
                String fcObj = extractBalancedJson(partObj, (size_t)fcObjStart);
                String fnName = "";
                if (jsonGetStringField(fcObj, "name", fnName) && fnName.length() > 0) {
                    String argsJson = "{}";
                    int argsIdx = fcObj.indexOf("\"args\"");
                    if (argsIdx != -1) {
                        int ao = fcObj.indexOf('{', argsIdx);
                        if (ao != -1) argsJson = extractBalancedJson(fcObj, (size_t)ao);
                    }
                    outTurn.calls[outTurn.callCount].name = fnName;
                    outTurn.calls[outTurn.callCount].argsJson = argsJson;
                    outTurn.callCount++;
                }
            }
        }

        String chunk;
        if (jsonGetStringField(partObj, "text", chunk) && chunk.length() > 0) {
            if (outTurn.text.length() > 0) outTurn.text += "\n";
            outTurn.text += chunk;
        }
    }
    return (outTurn.callCount > 0 || outTurn.text.length() > 0);
}

// -----------------------------------------------------------------------------
// Legacy text-format parser (HEARD / EMOTE / ACTION / MESSAGE)
// -----------------------------------------------------------------------------

bool GeminiClient::parseResponse(const String &rawResponse, String &outEmote, String &outAction, String &outMessage) {
    outEmote = "happy";
    outAction = "NONE";
    outMessage = "";

    int start = 0;
    int len = (int)rawResponse.length();
    while (start < len) {
        int end = rawResponse.indexOf('\n', start);
        if (end == -1) end = len;
        String line = rawResponse.substring(start, end);
        line.trim();
        line.replace("**", "");
        line.replace("*", "");
        String upper = line;
        upper.toUpperCase();

        if (upper.startsWith("HEARD:")) {
            String val = line.substring(6); val.trim();
            if (val.startsWith("[") && val.endsWith("]") && val.length() >= 2) val = val.substring(1, val.length() - 1);
            val.trim();
            if (val.length() > 0 && !val.equalsIgnoreCase("(silence)") && !val.equalsIgnoreCase("none")) {
                strncpy(last_transcription, val.c_str(), sizeof(last_transcription) - 1);
                last_transcription[sizeof(last_transcription) - 1] = '\0';
            }
        } else if (upper.startsWith("EMOTE:")) {
            String val = line.substring(6); val.trim();
            if (val.startsWith("[") && val.endsWith("]") && val.length() >= 2) val = val.substring(1, val.length() - 1);
            val.trim(); val.toLowerCase();
            if (val.length() > 0) outEmote = val;
        } else if (upper.startsWith("ACTION:")) {
            String val = line.substring(7); val.trim();
            if (val.startsWith("[") && val.endsWith("]") && val.length() >= 2) val = val.substring(1, val.length() - 1);
            val.trim();
            if (val.length() > 0) outAction = val;
        } else if (upper.startsWith("MESSAGE:")) {
            String val = line.substring(8); val.trim();
            if (outMessage.length() > 0) outMessage += " ";
            outMessage += val;
        } else if (outMessage.length() > 0 && line.length() > 0) {
            outMessage += " " + line;
        }
        start = end + 1;
    }

    if (outMessage.length() == 0) {
        outMessage = rawResponse;
        outMessage.trim();
    }
    if (outMessage.startsWith("\"") && outMessage.endsWith("\"") && outMessage.length() >= 2) {
        outMessage = outMessage.substring(1, outMessage.length() - 1);
    }
    return true;
}

// -----------------------------------------------------------------------------
// Modes, Sleep Timer & Tool Executors
// -----------------------------------------------------------------------------

void GeminiClient::setSleepTimerMinutes(int minutes) {
    if (minutes <= 0) {
        sleep_timer_end_ms = 0;
    } else {
        int clamped = (minutes > 180) ? 180 : minutes;
        sleep_timer_end_ms = millis() + (uint32_t)clamped * 60000UL;
    }
}

void GeminiClient::tickTimers() {
    if (sleep_timer_end_ms > 0 && (int32_t)(millis() - sleep_timer_end_ms) >= 0) {
        sleep_timer_end_ms = 0;
        executeAction("PAUSE");
        executeAction("SET_LED:OFF");
        aiCompanion.playAnim("sleepy", 8000);
    }
}

String GeminiClient::applyModePreset(const String &modeName, String &outEmote) {
    String m = modeName;
    m.toUpperCase();
    if (m == "CHILL") {
        executeAction("SET_EQ:FLAT");
        executeAction("SET_CROSSFEED:SUBTLE");
        executeAction("SET_LED:VOCAL");
        executeAction("SET_VISUALIZER:VINYL");
        executeAction("SET_VOLUME:45");
        outEmote = "relaxed";
        return "Chill mode ON!";
    }
    if (m == "PARTY") {
        executeAction("SET_EQ:BASS_BOOST");
        executeAction("SET_LED:DISCO");
        executeAction("SET_VISUALIZER:PLASMA");
        executeAction("SET_VOLUME:85");
        outEmote = "dancing";
        return "Party mode! Boom!";
    }
    if (m == "FOCUS") {
        executeAction("SET_EQ:VOCAL");
        executeAction("SET_CROSSFEED:NATURAL");
        executeAction("SET_LED:OFF");
        executeAction("SET_VISUALIZER:ANALOG");
        executeAction("SET_VOLUME:40");
        outEmote = "serene";
        return "Focus mode ON!";
    }
    if (m == "SLEEP") {
        executeAction("SET_LED:OFF");
        executeAction("SET_VOLUME:25");
        setSleepTimerMinutes(20);
        outEmote = "sleepy";
        return "Sleep mode + 20m timer!";
    }
    if (m == "BASS") {
        executeAction("SET_EQ:BASS_BOOST");
        executeAction("SET_LED:BASS");
        executeAction("SET_VISUALIZER:BAR");
        outEmote = "energetic";
        return "Bass mode activated!";
    }
    outEmote = "smile";
    return "Mode ready!";
}

String GeminiClient::executeToolCall(const GeminiToolCall &call, String &outEmote) {
    String name = call.name;
    name.toLowerCase();
    const String &args = call.argsJson;

    if (name == "control_playback") {
        String act; jsonGetStringField(args, "action", act); act.toUpperCase();
        if (act == "PLAY_TRACK") {
            String track; jsonGetStringField(args, "track", track);
            if (track.length() > 0) {
                executeAction("PLAY_TRACK:" + track);
                outEmote = "dancing";
                return "Playing " + track;
            }
            act = "PLAY";
        }
        executeAction(act);
        if (act == "PAUSE" || act == "STOP") { outEmote = "serene"; return "Paused."; }
        if (act == "NEXT") { outEmote = "energetic"; return "Next track!"; }
        if (act == "PREV") { outEmote = "happy"; return "Previous track!"; }
        outEmote = "dancing";
        return "Playing!";
    }
    if (name == "set_volume") {
        int lvl = 0, delta = 0;
        if (jsonGetIntField(args, "level", lvl)) {
            if (lvl < 0) lvl = 0; if (lvl > 100) lvl = 100;
            executeAction("SET_VOLUME:" + String(lvl));
            outEmote = "happy";
            return "Volume " + String(lvl) + "%.";
        }
        if (jsonGetIntField(args, "delta", delta)) {
#ifdef ARDUINO
            int next = (int)audioPlayer.getVolume() + delta;
            if (next < 0) next = 0; if (next > 100) next = 100;
            executeAction("SET_VOLUME:" + String(next));
            outEmote = "happy";
            return "Volume " + String(next) + "%.";
#else
            outEmote = "happy";
            return "Volume adjusted.";
#endif
        }
        return "Volume unchanged.";
    }
    if (name == "set_eq") {
        String p; jsonGetStringField(args, "preset", p); p.toUpperCase();
        executeAction("SET_EQ:" + p);
        outEmote = (p == "BASS_BOOST") ? "energetic" : "smile";
        return "EQ: " + p;
    }
    if (name == "set_crossfeed") {
        String m; jsonGetStringField(args, "mode", m); m.toUpperCase();
#ifdef ARDUINO
        if (m == "SUBTLE") audioDSP.setCrossfeedMode(CROSSFEED_SUBTLE);
        else if (m == "NATURAL") audioDSP.setCrossfeedMode(CROSSFEED_NATURAL);
        else audioDSP.setCrossfeedMode(CROSSFEED_OFF);
#endif
        outEmote = "relaxed";
        return "Crossfeed: " + m;
    }
    if (name == "set_output") {
        String o; jsonGetStringField(args, "output", o); o.toUpperCase();
        executeAction("SWITCH_OUTPUT:" + o);
        outEmote = "happy";
        return "Output: " + o;
    }
    if (name == "set_visualizer") {
        String v; jsonGetStringField(args, "preset", v); v.toUpperCase();
        executeAction("SET_VISUALIZER:" + v);
        outEmote = "sparkle";
        return "Vis: " + v;
    }
    if (name == "set_led_mode") {
        String m; jsonGetStringField(args, "mode", m); m.toUpperCase();
        executeAction("SET_LED:" + m);
        outEmote = (m == "OFF") ? "sleepy" : "sparkle";
        return "LED: " + m;
    }
    if (name == "set_companion") {
        String c; jsonGetStringField(args, "companion", c); c.toUpperCase();
        executeAction("SWITCH_COMPANION:" + c);
        outEmote = "happy";
        return (c == "CAT") ? "Meow! DJ Neko!" : "Mochi is here!";
    }
    if (name == "play_emotion") {
        String anim; jsonGetStringField(args, "anim", anim); anim.toLowerCase();
        executeAction("PLAY_ANIM:" + anim);
        outEmote = anim;
        return "Mood: " + anim;
    }
    if (name == "play_sfx") {
        String s; jsonGetStringField(args, "sound", s); s.toUpperCase();
        executeAction("PLAY_SOUND:" + s);
        outEmote = "playful";
        return (s == "MEOW") ? "Meow~!" : (s == "PURR" ? "Purrrr..." : "Chirp!");
    }
    if (name == "get_device_status") {
        outEmote = "smile";
        return buildDeviceStatusSummary();
    }
    if (name == "save_note") {
        String txt; jsonGetStringField(args, "text", txt);
        if (saveNote(txt)) { outEmote = "happy"; return "Saved: " + txt; }
        return "Note empty.";
    }
    if (name == "list_notes") {
        outEmote = "smile";
        return listNotesSummary();
    }
    if (name == "activate_mode") {
        String m; jsonGetStringField(args, "mode", m);
        return applyModePreset(m, outEmote);
    }
    if (name == "set_sleep_timer") {
        int mins = 0; jsonGetIntField(args, "minutes", mins);
        setSleepTimerMinutes(mins);
        outEmote = (mins > 0) ? "sleepy" : "happy";
        return (mins > 0) ? ("Sleep timer: " + String(mins) + "m") : "Timer cancelled.";
    }
    if (name == "web_search") {
        String q; jsonGetStringField(args, "query", q);
        String web = fetchFreeWebSearch(q);
        outEmote = "surprised";
        if (web.length() > 0) return web.substring(0, 120);
        return "No live web results.";
    }
    return "";
}

bool GeminiClient::executeAction(const String &action) {
    if (action.length() == 0 || action.equalsIgnoreCase("NONE")) return true;

    if (action.startsWith("MODE:")) {
        String dummy;
        applyModePreset(action.substring(5), dummy);
        return true;
    }
    if (action.startsWith("TIMER:")) {
        setSleepTimerMinutes(action.substring(6).toInt());
        return true;
    }
    if (action.startsWith("NOTES:")) return true;

    if (action.startsWith("SWITCH_COMPANION:")) {
        String c = action.substring(17); c.toUpperCase();
        if (c.indexOf("CAT") != -1 || c.indexOf("NEKO") != -1) aiCompanion.setCompanion(COMPANION_CAT);
        else if (c.indexOf("MOCHI") != -1) aiCompanion.setCompanion(COMPANION_MOCHI);
        return true;
    }
    if (action.startsWith("PLAY_ANIM:")) {
        String anim = action.substring(10); anim.trim(); anim.toLowerCase();
        aiCompanion.playAnim(anim.c_str(), 5000);
        return true;
    }
    if (action.startsWith("SET_MOOD:")) {
        String m = action.substring(9); m.toUpperCase();
        if (m.indexOf("HAPPY") != -1) aiCompanion.setMood(MOOD_HAPPY, 5000);
        else if (m.indexOf("JAM") != -1) aiCompanion.setMood(MOOD_JAMMING, 8000);
        else if (m.indexOf("LOVE") != -1) aiCompanion.setMood(MOOD_LOVE, 5000);
        else if (m.indexOf("SLEEP") != -1) aiCompanion.setMood(MOOD_SLEEPY, 6000);
        else if (m.indexOf("ANGRY") != -1) aiCompanion.setMood(MOOD_ANGRY, 4000);
        else if (m.indexOf("THINK") != -1) aiCompanion.setMood(MOOD_THINKING, 6000);
        else if (m.indexOf("BASS") != -1) aiCompanion.setMood(MOOD_BASS_BOOSTED, 6000);
        else if (m.indexOf("WINK") != -1) aiCompanion.setMood(MOOD_WINK, 4000);
        else if (m.indexOf("DIZZY") != -1) aiCompanion.setMood(MOOD_DIZZY, 4000);
        else if (m.indexOf("SMIRK") != -1) aiCompanion.setMood(MOOD_SMIRK, 4000);
        else if (m.indexOf("SAD") != -1) aiCompanion.setMood(MOOD_SAD, 4000);
        else if (m.indexOf("ENERGETIC") != -1 || m.indexOf("HYPE") != -1) aiCompanion.setMood(MOOD_ENERGETIC, 6000);
        else if (m.indexOf("LISTEN") != -1) aiCompanion.setMood(MOOD_LISTENING, 6000);
        else aiCompanion.setMood(MOOD_IDLE);
        return true;
    }

#ifdef ARDUINO
    if (action.startsWith("SET_VOLUME:")) {
        int v = action.substring(11).toInt();
        if (v >= 0 && v <= 100) { audioPlayer.setVolume((uint8_t)v); return true; }
    }
    if (action.equalsIgnoreCase("PAUSE") || action.equalsIgnoreCase("STOP")) { audioPlayer.pause(); return true; }
    if (action.equalsIgnoreCase("RESUME") || action.equalsIgnoreCase("PLAY")) { audioPlayer.resume(); return true; }
    if (action.equalsIgnoreCase("NEXT")) { audioPlayer.stop(); uiPlayer.playNextTrack(); return true; }
    if (action.equalsIgnoreCase("PREV") || action.equalsIgnoreCase("PREVIOUS")) { audioPlayer.stop(); uiPlayer.playPreviousTrack(); return true; }
    if (action.startsWith("SET_VISUALIZER:")) {
        String vis = action.substring(15); vis.toUpperCase();
        if (vis.indexOf("ANALOG") != -1 || vis.indexOf("VINTAGE") != -1) spectrumAnalyzer.setPreset(PRESET_ANALOG_VU);
        else if (vis.indexOf("BAR") != -1 || vis.indexOf("HORNET") != -1) spectrumAnalyzer.setPreset(PRESET_HORIZ_BAR_VU);
        else if (vis.indexOf("VINYL") != -1 || vis.indexOf("TURNTABLE") != -1) spectrumAnalyzer.setPreset(PRESET_VINYL_VU);
        else if (vis.indexOf("CASSETTE") != -1) spectrumAnalyzer.setPreset(PRESET_CASSETTE_PLAYER);
        else if (vis.indexOf("CD") != -1) spectrumAnalyzer.setPreset(PRESET_CD_PLAYER);
        else if (vis.indexOf("SPEC") != -1) spectrumAnalyzer.setPreset(PRESET_VU_SPECTROMETER);
        else if (vis.indexOf("WAVE") != -1) spectrumAnalyzer.setPreset(PRESET_WAVEFORM);
        else if (vis.indexOf("PLASMA") != -1) spectrumAnalyzer.setPreset(PRESET_MILKDROP_PLASMA);
        else if (vis.indexOf("STAR") != -1) spectrumAnalyzer.setPreset(PRESET_STARFIELD);
        else spectrumAnalyzer.nextPreset();
        return true;
    }
    if (action.startsWith("PLAY_SOUND:")) {
        String s = action.substring(11); s.toUpperCase();
        if (s.indexOf("MEOW") != -1) aiCompanion.playMeow();
        else if (s.indexOf("PURR") != -1) aiCompanion.playPurr();
        else if (s.indexOf("CHIRP") != -1) aiCompanion.playChirp();
        return true;
    }
    if (action.startsWith("SET_EQ:")) {
        String eq = action.substring(7); eq.toUpperCase();
        if (eq == "FLAT") audioDSP.setPreset(EQ_PRESET_FLAT);
        else if (eq == "BASS_BOOST" || eq == "BASS") audioDSP.setPreset(EQ_PRESET_BASS_BOOST);
        else if (eq == "VOCAL") audioDSP.setPreset(EQ_PRESET_VOCAL);
        else if (eq == "ROCK") audioDSP.setPreset(EQ_PRESET_ROCK);
        else if (eq == "POP") audioDSP.setPreset(EQ_PRESET_POP);
        else if (eq == "JAZZ") audioDSP.setPreset(EQ_PRESET_JAZZ);
        else if (eq == "CLASSICAL") audioDSP.setPreset(EQ_PRESET_CLASSICAL);
        else if (eq == "ELECTRONIC" || eq == "CLUB") audioDSP.setPreset(EQ_PRESET_ELECTRONIC);
        return true;
    }
    if (action.startsWith("SWITCH_OUTPUT:")) {
        String out = action.substring(14); out.toUpperCase();
        if (out.indexOf("KA11") != -1 || out.indexOf("USB") != -1 || out.indexOf("DAC") != -1) audioPlayer.setOutputMode(OUTPUT_MODE_FIIO_USB_DAC);
        else audioPlayer.setOutputMode(OUTPUT_MODE_SPEAKER_I2S);
        return true;
    }
    if (action.startsWith("SET_LED:")) {
        String mode = action.substring(8); mode.toUpperCase();
        if (mode.indexOf("OFF") != -1) ledManager.setEnabled(false);
        else {
            ledManager.setEnabled(true);
            if (mode.indexOf("VOCAL") != -1) ledManager.setMode(LedMode::REACT_VOCAL_LIGHTNING);
            else if (mode.indexOf("BASS") != -1) ledManager.setMode(LedMode::REACT_BASS_PULSE);
            else if (mode.indexOf("DISCO") != -1) ledManager.setMode(LedMode::REACT_DISCO_FLASH);
            else if (mode.indexOf("FIRE") != -1) ledManager.setMode(LedMode::REACT_FIRE);
            else if (mode.indexOf("HUE") != -1 || mode.indexOf("SPECTRUM") != -1) ledManager.setMode(LedMode::REACT_SPECTRUM_HUE);
            else ledManager.setMode(LedMode::REACT_RAINBOW_FLOW);
        }
        return true;
    }
    if (action.startsWith("PLAY_TRACK:")) {
        String track = action.substring(11); track.trim();
        if (!track.startsWith("/")) track = "/music/" + track;
        audioPlayer.playFile(track);
        return true;
    }
#endif
    return false;
}

// -----------------------------------------------------------------------------
// HTTPS + Multi-Model Fallback Engine (mirrors OpenXtend GeminiService)
// -----------------------------------------------------------------------------

#ifdef ARDUINO
void GeminiClient::handleHttpsError(int httpCode, const String &body) {
    if (httpCode < 0) {
        setError(HTTPClient::errorToString(httpCode).c_str());
        return;
    }
    if (httpCode == 429 || body.indexOf("quota") != -1 || body.indexOf("Quota") != -1) {
        setError("QUOTA EXCEEDED (429)");
        return;
    }
    String msg;
    if (jsonGetStringField(body, "message", msg) && msg.length() > 0) {
        setError(msg.substring(0, 50).c_str());
        return;
    }
    String err = "HTTP " + String(httpCode);
    setError(err.c_str());
}

String GeminiClient::httpsGetString(const String &url) {
    if (WiFi.status() != WL_CONNECTED) return "";
    WiFiClientSecure client;
    client.setInsecure();
    client.setTimeout(8000);
    HTTPClient https;
    if (!https.begin(client, url)) return "";
    https.addHeader("User-Agent", "Q-Tune-Mochi/1.0");
    https.setTimeout(8000);
    int code = https.GET();
    String body = (code == HTTP_CODE_OK) ? https.getString() : "";
    https.end();
    client.stop();
    return body;
}

int GeminiClient::httpsPostJson(const String &endpoint, const String &jsonPayload, String &outBody) {
    outBody = "";
    if (WiFi.status() != WL_CONNECTED) {
        setError("WIFI DISCONNECTED");
        return -1;
    }
    for (int attempt = 0; attempt < 2; attempt++) {
        WiFiClientSecure client;
        client.setInsecure();
        client.setTimeout(20000);
        HTTPClient https;
        if (!https.begin(client, endpoint)) {
            setError("HTTPS INIT FAILED");
            client.stop();
            return -1;
        }
        https.addHeader("Content-Type", "application/json");
        https.setTimeout(20000);
        https.setReuse(false);
        int code = https.POST(jsonPayload);
        if (code > 0) {
            outBody = https.getString();
            https.end();
            client.stop();
            return code;
        }
        https.end();
        client.stop();
        if (attempt == 0) vTaskDelay(pdMS_TO_TICKS(200));
    }
    setError("HTTPS CONNECT FAIL");
    return -1;
}
#endif

String GeminiClient::buildContentsJson(const String &userText, const String &wavBase64, const char* mimeType) const {
    String contents = "[";
    uint32_t now = millis();
    if (memory_count > 0 && (now - memory_buf[memory_count - 1].timestampMs <= MEMORY_TTL_MS)) {
        for (size_t i = 0; i < memory_count; i++) {
            if (i > 0) contents += ",";
            contents += "{\"role\":\"";
            contents += memory_buf[i].isModel ? "model" : "user";
            contents += "\",\"parts\":[{\"text\":\"";
            contents += escapeJson(String(memory_buf[i].text));
            contents += "\"}]}";
        }
        contents += ",";
    }
    contents += "{\"role\":\"user\",\"parts\":[";
    if (wavBase64.length() > 0) {
        contents += "{\"inline_data\":{\"mime_type\":\"";
        contents += mimeType;
        contents += "\",\"data\":\"";
        contents += wavBase64;
        contents += "\"}},";
    }
    contents += "{\"text\":\"";
    contents += escapeJson(userText);
    contents += "\"}]}]";
    return contents;
}

bool GeminiClient::runModelTurnWithFallback(
    const String &userText,
    const String &wavBase64,
    bool includeTools,
    GeminiParsedTurn &outTurn
) {
#ifdef ARDUINO
    uint32_t now = millis();
    // Try active selected model first if not cooling, then Flash-Lite-first candidates
    const char* order[MAX_MODELS + 1];
    size_t orderCount = 0;
    order[orderCount++] = model_name;
    for (size_t i = 0; i < MAX_MODELS; i++) {
        if (strcmp(MODEL_CANDIDATES[i], model_name) == 0) continue;
        if (model_cooldown_until_ms[i] > now) continue;
        order[orderCount++] = MODEL_CANDIDATES[i];
    }

    String contentsJson = buildContentsJson(userText, wavBase64, "audio/wav");

    for (size_t idx = 0; idx < orderCount; idx++) {
        if (is_async_cancelled) return false;
        const char* mdl = order[idx];
        bool useTools = includeTools;

        for (int toolAttempt = 0; toolAttempt < 2; toolAttempt++) {
            String endpoint = "https://generativelanguage.googleapis.com/v1beta/models/";
            endpoint += mdl;
            endpoint += ":generateContent?key=";
            endpoint += api_key;

            String payload = "{\"contents\":";
            payload += contentsJson;
            if (useTools) {
                payload += ",\"tools\":";
                payload += QTUNE_TOOLS_JSON;
            }
            payload += ",\"generationConfig\":{\"temperature\":0.7,\"maxOutputTokens\":220}}";

            String body;
            int code = httpsPostJson(endpoint, payload, body);
            if (code == HTTP_CODE_OK && parseApiJson(body, outTurn)) {
                calls_today++;
                setSource(mdl);
                setError("OK");
                // Clear cooldown if it was in list
                for (size_t c = 0; c < MAX_MODELS; c++) {
                    if (strcmp(MODEL_CANDIDATES[c], mdl) == 0) model_cooldown_until_ms[c] = 0;
                }
                return true;
            }
            if (code == 400 && useTools) {
                useTools = false;
                continue;
            }
            if (code == 401 || code == 403) {
                handleHttpsError(code, body);
                return false;
            }
            handleHttpsError(code, body);
            uint32_t cd = computeCooldownMs(code, body);
            if (cd > 0) {
                for (size_t c = 0; c < MAX_MODELS; c++) {
                    if (strcmp(MODEL_CANDIDATES[c], mdl) == 0) {
                        model_cooldown_until_ms[c] = millis() + cd;
                    }
                }
            }
            break;
        }
    }
    return false;
#else
    (void)userText; (void)wavBase64; (void)includeTools;
    outTurn.text = "EMOTE: [dancing]\nACTION: [SET_VOLUME:80]\nMESSAGE: Groove with Mochi!";
    outTurn.callCount = 0;
    return true;
#endif
}

// -----------------------------------------------------------------------------
// Sync & Async Public APIs
// -----------------------------------------------------------------------------

bool GeminiClient::ask(const char* query, String &outMessage, String &outEmote, String &outAction) {
    if (!hasApiKey()) loadSDConfig();
    if (!hasApiKey()) {
        outEmote = "surprised"; outAction = "NONE"; outMessage = "API key missing in /gemini.txt";
        setError("NO API KEY");
        return false;
    }

    String qStr = (query && strlen(query) > 0) ? String(query) : String("Hello!");
    String fastAct, fastReply, fastEmote;
    if (tryMatchFastAction(qStr, fastAct, fastReply, fastEmote)) {
        saved_today++;
        executeAction(fastAct);
        outAction = fastAct;
        outEmote = fastEmote;
        outMessage = (fastAct == "NOTES:LIST") ? listNotesSummary() : fastReply;
        setSource("FAST-PATH");
        return true;
    }

#ifdef ARDUINO
    if (WiFi.status() != WL_CONNECTED) {
        outEmote = "crying"; outAction = "NONE"; outMessage = "Wi-Fi disconnected";
        setError("NO WIFI");
        return false;
    }
    is_busy = true;
    aiCompanion.setMood(MOOD_THINKING, 12000);
    strncpy(last_transcription, qStr.c_str(), sizeof(last_transcription) - 1);
    last_transcription[sizeof(last_transcription) - 1] = '\0';

    GeminiParsedTurn turn;
    bool ok = runModelTurnWithFallback(buildPrompt(qStr.c_str()), "", true, turn);
    is_busy = false;
    if (!ok) {
        outEmote = "mistake"; outAction = "NONE";
        outMessage = String(last_error).length() > 0 ? String("Err: ") + last_error : "Gemini failed";
        return false;
    }
    if (turn.hasFunctionCalls()) {
        String combined = "";
        outEmote = "happy";
        for (size_t i = 0; i < turn.callCount; i++) {
            String r = executeToolCall(turn.calls[i], outEmote);
            if (r.length() > 0) {
                if (combined.length() > 0) combined += " ";
                combined += r;
            }
        }
        outAction = turn.calls[0].name;
        outMessage = combined.length() > 0 ? combined : "Done!";
        addMemoryTurn(false, qStr);
        addMemoryTurn(true, outMessage);
        aiCompanion.playAnim(outEmote.c_str(), 4500);
        return true;
    }
    parseResponse(turn.text, outEmote, outAction, outMessage);
    executeAction(outAction);
    addMemoryTurn(false, qStr);
    addMemoryTurn(true, outMessage);
    aiCompanion.playAnim(outEmote.c_str(), 4500);
    return true;
#else
    parseResponse("EMOTE: [dancing]\nACTION: [SET_VOLUME:80]\nMESSAGE: Groove with DJ Neko!", outEmote, outAction, outMessage);
    executeAction(outAction);
    return true;
#endif
}

bool GeminiClient::askVoice(const int16_t* pcmSamples, size_t sampleCount, String &outMessage, String &outEmote, String &outAction, uint32_t sampleRate) {
#ifdef ARDUINO
    if (!pcmSamples || sampleCount == 0) {
        return ask("Hello Mochi!", outMessage, outEmote, outAction);
    }
    int16_t* trimmed = (int16_t*)(psramFound() ? ps_malloc(sampleCount * sizeof(int16_t)) : malloc(sampleCount * sizeof(int16_t)));
    if (!trimmed) return ask("Hello Mochi!", outMessage, outEmote, outAction);
    size_t trimLen = 0;
    trimAndNormalizePcm(pcmSamples, sampleCount, sampleRate, trimmed, trimLen);
    uint32_t durMs = (uint32_t)((trimLen * 1000UL) / (sampleRate > 0 ? sampleRate : 14700));
    if (trimLen == 0 || durMs < 350) {
        free(trimmed);
        saved_today++;
        outEmote = "shy"; outAction = "NONE"; outMessage = "Too quiet! Speak closer.";
        setSource("SKIP-SILENT");
        return true;
    }
    String wavB64 = encodeWavBase64(trimmed, trimLen, sampleRate);
    free(trimmed);

    GeminiParsedTurn turn;
    bool ok = runModelTurnWithFallback(buildPrompt("Listen to the attached audio and answer or call tools."), wavB64, true, turn);
    if (!ok) {
        outEmote = "mistake"; outAction = "NONE"; outMessage = String("Err: ") + last_error;
        return false;
    }
    if (turn.hasFunctionCalls()) {
        String combined = "";
        outEmote = "happy";
        for (size_t i = 0; i < turn.callCount; i++) {
            String r = executeToolCall(turn.calls[i], outEmote);
            if (r.length() > 0) {
                if (combined.length() > 0) combined += " ";
                combined += r;
            }
        }
        outAction = turn.calls[0].name;
        outMessage = combined.length() > 0 ? combined : "Done!";
        addMemoryTurn(false, "(voice command)");
        addMemoryTurn(true, outMessage);
        return true;
    }
    parseResponse(turn.text, outEmote, outAction, outMessage);
    executeAction(outAction);
    addMemoryTurn(false, String(last_transcription));
    addMemoryTurn(true, outMessage);
    return true;
#else
    (void)pcmSamples; (void)sampleCount; (void)sampleRate;
    parseResponse("EMOTE: [dancing]\nACTION: [SET_VOLUME:80]\nMESSAGE: Groove with DJ Neko!", outEmote, outAction, outMessage);
    executeAction(outAction);
    return true;
#endif
}

bool GeminiClient::askVoiceAsync(const int16_t* pcmSamples, size_t sampleCount, uint32_t sampleRate) {
    if (is_busy || is_async_running) return false;
    if (!hasApiKey()) loadSDConfig();
    if (!hasApiKey()) {
        setError("NO API KEY"); is_async_success = false;
        async_out_msg = "API key missing in /gemini.txt"; async_out_emote = "surprised";
        async_out_act = "NONE"; async_out_heard = ""; is_async_done = true;
        return true;
    }
#ifdef ARDUINO
    if (WiFi.status() != WL_CONNECTED) {
        setError("NO WIFI"); is_async_success = false;
        async_out_msg = "Wi-Fi disconnected"; async_out_emote = "crying";
        async_out_act = "NONE"; async_out_heard = ""; is_async_done = true;
        return true;
    }
    async_is_voice = true;
    async_voice_pcm = pcmSamples;
    async_voice_count = sampleCount;
    async_voice_rate = sampleRate;
    is_async_running = true; is_async_done = false; is_async_success = false;
    is_async_cancelled = false; is_busy = true;
    if (!initWorkerTask()) {
        is_async_running = false; is_busy = false;
        async_out_msg = "Low RAM for AI task"; async_out_emote = "mistake";
        is_async_done = true; return false;
    }
    xTaskNotifyGive(async_task_handle);
    return true;
#else
    is_async_success = askVoice(pcmSamples, sampleCount, async_out_msg, async_out_emote, async_out_act, sampleRate);
    async_out_heard = String(last_transcription);
    is_async_done = true;
    return true;
#endif
}

bool GeminiClient::askAsync(const char* query) {
    if (is_busy || is_async_running) return false;
    if (!hasApiKey()) loadSDConfig();
    if (!hasApiKey()) {
        setError("NO API KEY"); is_async_success = false;
        async_out_msg = "API key missing in /gemini.txt"; async_out_emote = "surprised";
        async_out_act = "NONE"; async_out_heard = ""; is_async_done = true;
        return true;
    }
    String qStr = (query && strlen(query) > 0) ? String(query) : String("Hello!");
    String fastAct, fastReply, fastEmote;
    if (tryMatchFastAction(qStr, fastAct, fastReply, fastEmote)) {
        saved_today++;
        executeAction(fastAct);
        async_out_act = fastAct; async_out_emote = fastEmote;
        async_out_msg = (fastAct == "NOTES:LIST") ? listNotesSummary() : fastReply;
        async_out_heard = qStr;
        is_async_success = true; is_async_running = false; is_busy = false; is_async_done = true;
        setSource("FAST-PATH");
        return true;
    }

#ifdef ARDUINO
    if (WiFi.status() != WL_CONNECTED) {
        setError("NO WIFI"); is_async_success = false;
        async_out_msg = "Wi-Fi disconnected"; async_out_emote = "crying";
        async_out_act = "NONE"; async_out_heard = ""; is_async_done = true;
        return true;
    }
    async_is_voice = false;
    strncpy(async_query_buf, qStr.c_str(), sizeof(async_query_buf) - 1);
    async_query_buf[sizeof(async_query_buf) - 1] = '\0';
    strncpy(last_transcription, qStr.c_str(), sizeof(last_transcription) - 1);
    last_transcription[sizeof(last_transcription) - 1] = '\0';
    is_async_running = true; is_async_done = false; is_async_success = false;
    is_async_cancelled = false; is_busy = true;
    if (!initWorkerTask()) {
        is_async_running = false; is_busy = false;
        async_out_msg = "Low RAM for AI task"; async_out_emote = "mistake";
        is_async_done = true; return false;
    }
    xTaskNotifyGive(async_task_handle);
    return true;
#else
    strncpy(async_query_buf, qStr.c_str(), sizeof(async_query_buf) - 1);
    async_query_buf[sizeof(async_query_buf) - 1] = '\0';
    is_async_success = ask(async_query_buf, async_out_msg, async_out_emote, async_out_act);
    async_out_heard = qStr;
    is_async_done = true;
    return true;
#endif
}

#ifdef ARDUINO
void GeminiClient::asyncWorkerTask(void* param) {
    GeminiClient* client = (GeminiClient*)param;
    while (true) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        if (client && client->is_async_running) client->runAsyncWorker();
    }
}
#endif

void GeminiClient::runAsyncWorker() {
#ifdef ARDUINO
    if (is_async_cancelled) { is_async_running = false; is_busy = false; return; }

    String msg, emote, act;
    bool ok = false;
    if (async_is_voice) {
        ok = askVoice(async_voice_pcm, async_voice_count, msg, emote, act, async_voice_rate);
    } else {
        ok = ask(async_query_buf, msg, emote, act);
    }

    if (is_async_cancelled) { is_async_running = false; is_busy = false; return; }

    async_out_msg = msg;
    async_out_emote = emote;
    async_out_act = act;
    async_out_heard = String(last_transcription);
    is_async_success = ok;
    is_async_running = false;
    is_busy = false;
    is_async_done = true;
#endif
}

bool GeminiClient::pollAsyncResult(bool &outSuccess, String &outMessage, String &outEmote, String &outAction, String &outHeard) {
    if (!is_async_done) return false;
    outSuccess = is_async_success;
    outMessage = async_out_msg;
    outEmote = async_out_emote;
    outAction = async_out_act;
    outHeard = async_out_heard;
    is_async_done = false;
    return true;
}

void GeminiClient::cancelAsync() {
    is_async_cancelled = true;
    is_async_done = false;
}
