#ifndef GEMINI_CLIENT_H
#define GEMINI_CLIENT_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "ai_companion.h"

#ifdef ARDUINO
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <Preferences.h>
#include "hw_config.h"
#include "audio_player.h"
#include "spectrum_analyzer.h"
#include "led_manager.h"
#include "battery.h"
#include "sd_manager.h"
#include "player_config.h"
#else
#include <string>
#include <cstring>
#include <cctype>

class String : public std::string {
public:
    String() : std::string() {}
    String(const char* s) : std::string(s ? s : "") {}
    String(const std::string& s) : std::string(s) {}
    String(int v) : std::string(std::to_string(v)) {}
    String(unsigned int v) : std::string(std::to_string(v)) {}
    String(long v) : std::string(std::to_string(v)) {}
    String(unsigned long v) : std::string(std::to_string(v)) {}
    String(float v) : std::string(std::to_string(v)) {}
    int indexOf(char c, size_t fromIdx = 0) const {
        size_t pos = find(c, fromIdx);
        return (pos == std::string::npos) ? -1 : (int)pos;
    }
    int indexOf(const char* s, size_t fromIdx = 0) const {
        size_t pos = find(s, fromIdx);
        return (pos == std::string::npos) ? -1 : (int)pos;
    }
    int indexOf(const String& s, size_t fromIdx = 0) const {
        size_t pos = find(s, fromIdx);
        return (pos == std::string::npos) ? -1 : (int)pos;
    }
    String substring(size_t start, size_t end = std::string::npos) const {
        if (start >= length()) return String("");
        if (end == std::string::npos || end > length()) return String(substr(start));
        return String(substr(start, end - start));
    }
    void trim() {
        size_t first = find_first_not_of(" \t\r\n");
        if (first == std::string::npos) { clear(); return; }
        size_t last = find_last_not_of(" \t\r\n");
        *this = substr(first, (last - first + 1));
    }
    void toLowerCase() {
        for (char& c : *this) c = tolower(c);
    }
    void toUpperCase() {
        for (char& c : *this) c = toupper(c);
    }
    bool startsWith(const char* prefix) const {
        return rfind(prefix, 0) == 0;
    }
    bool endsWith(const char* suffix) const {
        if (!suffix) return false;
        size_t slen = strlen(suffix);
        if (slen > length()) return false;
        return compare(length() - slen, slen, suffix) == 0;
    }
    bool equalsIgnoreCase(const char* s) const {
        if (!s) return false;
        if (length() != strlen(s)) return false;
        for (size_t i = 0; i < length(); i++) {
            if (tolower((*this)[i]) != tolower(s[i])) return false;
        }
        return true;
    }
    bool equalsIgnoreCase(const String& s) const {
        return equalsIgnoreCase(s.c_str());
    }
    int toInt() const {
        try { return std::stoi(*this); } catch (...) { return 0; }
    }
    void replace(const char* from, const char* to) {
        if (!from || !to) return;
        size_t pos = 0;
        size_t fromLen = strlen(from);
        size_t toLen = strlen(to);
        while ((pos = find(from, pos)) != std::string::npos) {
            std::string::replace(pos, fromLen, to);
            pos += toLen;
        }
    }
    char charAt(size_t idx) const {
        return (idx < length()) ? (*this)[idx] : 0;
    }
};
#endif

struct GeminiToolCall {
    String name;
    String argsJson;
};

struct GeminiParsedTurn {
    String text;
    static const size_t MAX_CALLS = 4;
    GeminiToolCall calls[MAX_CALLS];
    size_t callCount = 0;
    bool hasFunctionCalls() const { return callCount > 0; }
};

struct GeminiMemoryTurn {
    bool isModel;
    char text[180];
    uint32_t timestampMs;
};

class GeminiClient {
public:
    static const size_t MAX_MODELS = 7;
    static const size_t MAX_MEMORY_MSGS = 8; // 4 user/model turns
    static const size_t MAX_NOTES = 8;
    static const uint32_t MEMORY_TTL_MS = 180000; // 3 minutes

    GeminiClient();
    bool begin();

    // API Key Management (SD Card / NVS)
    bool hasApiKey() const;
    const char* getApiKey() const { return api_key; }
    void setApiKey(const char* key);
    bool loadSDConfig();

    // Model selection & quota-saving rotation (mirrors OpenXtend GeminiQuotaSaver)
    const char* getModelName() const { return model_name; }
    const char* getModelShortName() const;
    void setModelName(const char* model);
    void cycleModel();
    static uint32_t computeCooldownMs(int httpCode, const String &errorBody);

    // Context & State Serialization
    String buildSystemStateJson() const;
    String buildPrompt(const char* userQuery) const;
    static const char* getToolsJson();

    // Chat & Real Audio Execution
    bool ask(const char* query, String &outMessage, String &outEmote, String &outAction);
    bool askVoice(const int16_t* pcmSamples, size_t sampleCount, String &outMessage, String &outEmote, String &outAction, uint32_t sampleRate = 14700);

    // Non-blocking Asynchronous Query Interface (Text & Real PCM16 Voice!)
    bool askAsync(const char* query);
    bool askVoiceAsync(const int16_t* pcmSamples, size_t sampleCount, uint32_t sampleRate = 14700);
    bool isAsyncRunning() const { return is_async_running; }
    bool isAsyncDone() const { return is_async_done; }
    void cancelAsync();
    bool pollAsyncResult(bool &outSuccess, String &outMessage, String &outEmote, String &outAction, String &outHeard);

    // Command Parsing, Fast-Path & Execution (16 Q-Tune-tuned tools + legacy ACTION: format)
    bool parseResponse(const String &rawResponse, String &outEmote, String &outAction, String &outMessage);
    static bool parseApiJson(const String &jsonBody, GeminiParsedTurn &outTurn);
    bool executeAction(const String &action);
    String executeToolCall(const GeminiToolCall &call, String &outEmote);
    static bool tryMatchFastAction(const String &query, String &outAction, String &outReply, String &outEmote);

    // Multi-turn Memory & Long-Term NVS Notes
    void addMemoryTurn(bool isModel, const String &text, uint32_t nowMs = 0);
    void clearMemory();
    size_t getMemoryCount(uint32_t nowMs = 0);
    bool saveNote(const String &text);
    String listNotesSummary() const;
    void clearNotes();

    // Free zero-quota live web search helpers (DuckDuckGo + Google News RSS)
    static String parseDuckDuckGoSnippet(const String &jsonBody);
    static String parseRssHeadlines(const String &xml, size_t maxItems = 3);
    String fetchFreeWebSearch(const String &query);

    // Audio DSP helpers (matches OpenXtend AudioUtils)
    static void trimAndNormalizePcm(
        const int16_t* inSamples,
        size_t inCount,
        uint32_t sampleRate,
        int16_t* outSamples,
        size_t &outCount,
        int16_t silenceThreshold = 120,
        uint32_t padMs = 200
    );
    static String encodeWavBase64(const int16_t* pcmSamples, size_t sampleCount, uint32_t sampleRate);

    // Sleep timer tick (call from main loop)
    void setSleepTimerMinutes(int minutes);
    bool isSleepTimerActive() const { return sleep_timer_end_ms > 0; }
    void tickTimers();

    // Status
    const char* getLastError() const { return last_error; }
    const char* getLastTranscription() const { return last_transcription; }
    const char* getLastSource() const { return last_source; }
    bool isBusy() const { return is_busy || is_async_running; }

private:
    char api_key[128];
    char model_name[32];
    char last_error[64];
    char last_transcription[96];
    char last_source[36];
    bool is_busy;

    // Per-model cooldowns & quota counters
    uint32_t model_cooldown_until_ms[MAX_MODELS];
    uint32_t calls_today;
    uint32_t saved_today;

    // Multi-turn rolling memory
    GeminiMemoryTurn memory_buf[MAX_MEMORY_MSGS];
    size_t memory_count;

    // Long-term short notes (persisted in NVS on ESP32)
    char notes_buf[MAX_NOTES][64];
    size_t notes_count;
    void loadNotes();
    void persistNotes();

    // Sleep timer
    uint32_t sleep_timer_end_ms;

    // Async state machine & worker fields (Zero-Churn Persistent Worker)
    volatile bool is_async_running;
    volatile bool is_async_done;
    volatile bool is_async_success;
    volatile bool is_async_cancelled;
    volatile bool async_is_voice;
    const int16_t* async_voice_pcm;
    size_t async_voice_count;
    uint32_t async_voice_rate;
    char async_query_buf[512];
    String async_out_msg;
    String async_out_emote;
    String async_out_act;
    String async_out_heard;
#ifdef ARDUINO
    TaskHandle_t async_task_handle;
    static void asyncWorkerTask(void* param);
    bool initWorkerTask();
    String httpsGetString(const String &url);
    int httpsPostJson(const String &endpoint, const String &jsonPayload, String &outBody);
    void handleHttpsError(int httpCode, const String &body);
#endif
    void runAsyncWorker();
    String buildContentsJson(const String &userText, const String &wavBase64, const char* mimeType) const;
    bool runModelTurnWithFallback(const String &userText, const String &wavBase64, bool includeTools, GeminiParsedTurn &outTurn);
    void setError(const char* err);
    void setSource(const char* src);
    String buildDeviceStatusSummary() const;
    String applyModePreset(const String &modeName, String &outEmote);
};

extern GeminiClient geminiClient;

#endif // GEMINI_CLIENT_H
