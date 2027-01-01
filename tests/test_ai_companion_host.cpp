#include "../include/anim_engine.h"
#include "../include/ai_companion.h"
#include "../include/gemini_client.h"

#include <cassert>
#include <iostream>
#include <cstring>

int main() {
    std::cout << "=== Q-Tune Native Unit Tests (AnimEngine, AICompanion & GeminiClient) ===\n";

    // -------------------------------------------------------------------------
    // 1. AnimEngine Tests
    // -------------------------------------------------------------------------
    std::cout << "[TEST] 1. AnimEngine binary specification & file playback...\n";
    assert(animEngine.begin() == true);
    assert(animEngine.isOpen() == false);

    // Open dancing.anim from consolidated sdcard folder
    const char* testAnim = "Q-Tune/sdcard/anim/dancing.anim";
    bool opened = animEngine.open(testAnim);
    if (!opened) {
        // Fallback if run from Q-Tune root
        opened = animEngine.open("sdcard/anim/dancing.anim");
    }
    assert(opened == true);
    assert(animEngine.isOpen() == true);
    assert(animEngine.isPlaying() == true);
    assert(animEngine.getTotalFrames() > 0);
    assert(animEngine.getHeader().width == 128);
    assert(animEngine.getHeader().height == 64);
    assert(animEngine.getHeader().magic == ANIM_MAGIC);

    // Test stepping & seeking
    uint16_t initialFrame = animEngine.getCurrentFrame();
    assert(initialFrame == 0);
    animEngine.stepForward();
    assert(animEngine.getCurrentFrame() == 1);
    animEngine.stepBackward();
    assert(animEngine.getCurrentFrame() == 0);
    assert(animEngine.seekFrame(2) == true);
    assert(animEngine.getCurrentFrame() == 2);

    // Test frame buffer data integrity
    const uint8_t* fb = animEngine.getFrameBuffer();
    assert(fb != nullptr);

    animEngine.close();
    assert(animEngine.isOpen() == false);
    std::cout << "  [PASS] AnimEngine QANM header, frame seek, and PSRAM memory buffer verified.\n";

    // -------------------------------------------------------------------------
    // 2. AICompanion State Machine & Switcher Tests
    // -------------------------------------------------------------------------
    std::cout << "[TEST] 2. AICompanion DJ Neko & Mochi Switching...\n";
    aiCompanion.begin();
    aiCompanion.setCompanion(COMPANION_CAT);
    assert(aiCompanion.getCompanion() == COMPANION_CAT);
    assert(strcmp(aiCompanion.getCompanionName(), "DJ NEKO (CAT)") == 0);

    // Switch to Mochi
    aiCompanion.toggleCompanion();
    assert(aiCompanion.getCompanion() == COMPANION_MOCHI);
    assert(strcmp(aiCompanion.getCompanionName(), "MOCHI (CLASSIC)") == 0);

    // Switch back to DJ Neko
    aiCompanion.toggleCompanion();
    assert(aiCompanion.getCompanion() == COMPANION_CAT);

    // Moods & Visual modes
    aiCompanion.setMood(MOOD_JAMMING);
    assert(aiCompanion.getMood() == MOOD_JAMMING);
    assert(strcmp(aiCompanion.getMoodName(), "JAMMING") == 0);

    aiCompanion.setMood(MOOD_BASS_BOOSTED);
    assert(strcmp(aiCompanion.getMoodName(), "BASS BOOST") == 0);
    aiCompanion.setMood(MOOD_LOVE);
    assert(strcmp(aiCompanion.getMoodName(), "LOVE") == 0);
    aiCompanion.setMood(MOOD_WINK);
    assert(strcmp(aiCompanion.getMoodName(), "WINK") == 0);
    aiCompanion.setMood(MOOD_DIZZY);
    assert(strcmp(aiCompanion.getMoodName(), "DIZZY") == 0);
    aiCompanion.setMood(MOOD_SMIRK);
    assert(strcmp(aiCompanion.getMoodName(), "SMIRK") == 0);
    aiCompanion.setMood(MOOD_SAD);
    assert(strcmp(aiCompanion.getMoodName(), "SAD") == 0);
    aiCompanion.setMood(MOOD_ENERGETIC);
    assert(strcmp(aiCompanion.getMoodName(), "ENERGETIC") == 0);

    // 65 anims catalog verification
    assert(AICompanion::ANIM_CATALOG_COUNT == 65);
    assert(strcmp(AICompanion::ANIM_CATALOG[0], "adore") == 0);
    assert(strcmp(AICompanion::ANIM_CATALOG[64], "yawn") == 0);

    aiCompanion.cycleNextFace();
    assert(strlen(aiCompanion.getCurrentFaceDisplayName()) > 0);

    aiCompanion.setVisualMode(VISUAL_HYBRID);
    assert(aiCompanion.getVisualMode() == VISUAL_HYBRID);
    aiCompanion.cycleVisualMode();
    assert(aiCompanion.getVisualMode() == VISUAL_REACTIVE);

    // Playback Speed Controls
    assert(aiCompanion.getSpeedMultiplier() == 1.0f);
    assert(strcmp(aiCompanion.getSpeedString(), "1.0x") == 0);
    aiCompanion.cycleSpeed();
    assert(aiCompanion.getSpeedMultiplier() == 1.25f);
    assert(strcmp(aiCompanion.getSpeedString(), "1.25x") == 0);
    aiCompanion.setSpeedIndex(0);
    assert(aiCompanion.getSpeedMultiplier() == 0.5f);
    assert(strcmp(aiCompanion.getSpeedString(), "0.5x") == 0);
    aiCompanion.setSpeedIndex(2); // restore 1.0x
    assert(aiCompanion.getSpeedMultiplier() == 1.0f);

    // Live audio reactivity physics
    aiCompanion.update(0.033f);
    aiCompanion.update(0.033f);
    assert(aiCompanion.getBeatPulse() >= 0.0f);

    // Voice Engine Autonomy Controls (SFX, On-Device Retro TTS, Cloud Streaming, Mute)
    aiCompanion.setVoiceMode(VOICE_MODE_SFX);
    assert(aiCompanion.getVoiceMode() == VOICE_MODE_SFX);
    assert(strcmp(aiCompanion.getVoiceModeShortName(), "SFX") == 0);
    assert(strcmp(aiCompanion.getVoiceModeName(), "SFX (CHIPTUNE)") == 0);

    aiCompanion.cycleVoiceMode();
    assert(aiCompanion.getVoiceMode() == VOICE_MODE_ON_DEVICE_TTS);
    assert(strcmp(aiCompanion.getVoiceModeShortName(), "DEVICE") == 0);
    assert(strcmp(aiCompanion.getVoiceModeName(), "ON-DEVICE RETRO") == 0);

    aiCompanion.cycleVoiceMode();
    assert(aiCompanion.getVoiceMode() == VOICE_MODE_STREAMING_TTS);
    assert(strcmp(aiCompanion.getVoiceModeShortName(), "STREAM") == 0);
    assert(strcmp(aiCompanion.getVoiceModeName(), "CLOUD STREAMING") == 0);

    aiCompanion.cycleVoiceMode();
    assert(aiCompanion.getVoiceMode() == VOICE_MODE_MUTE);
    assert(strcmp(aiCompanion.getVoiceModeShortName(), "MUTE") == 0);
    assert(strcmp(aiCompanion.getVoiceModeName(), "MUTE (TEXT ONLY)") == 0);

    aiCompanion.cycleVoiceMode();
    assert(aiCompanion.getVoiceMode() == VOICE_MODE_SFX);
    aiCompanion.speak("Test speech engine");

    // Trigger Word ("Hey Neko" / "Hey Mochi" Acoustic Cadence Matcher)
    assert(aiCompanion.isTriggerWordEnabled() == false);
    assert(strcmp(aiCompanion.getTriggerWordStatus(), "OFF") == 0);
    aiCompanion.setTriggerWordEnabled(true);
    assert(aiCompanion.isTriggerWordEnabled() == true);
    assert(strcmp(aiCompanion.getTriggerWordStatus(), "ON") == 0);
    aiCompanion.toggleTriggerWord();
    assert(aiCompanion.isTriggerWordEnabled() == false);
    aiCompanion.toggleTriggerWord();
    assert(aiCompanion.isTriggerWordEnabled() == true);

    // 1. Silence test
    aiCompanion.resetTriggerDetector();
    aiCompanion.setTriggerSimTime(1000);
    assert(aiCompanion.processTriggerAudio(0.0f, 0.0f, 0.0f) == false);

    // 2. Transients / single spike rejection
    aiCompanion.resetTriggerDetector();
    aiCompanion.setTriggerSimTime(2000);
    aiCompanion.processTriggerAudio(30.0f, 0.5f, 220.0f); // 35ms spike
    assert(aiCompanion.processTriggerAudio(0.0f, 0.0f, 0.0f) == false); // dropped

    // 3. Continuous tone rejection (no syllable dip)
    aiCompanion.resetTriggerDetector();
    aiCompanion.setTriggerSimTime(3000);
    for (int f = 0; f < 20; f++) {
        assert(aiCompanion.processTriggerAudio(30.0f, 0.5f, 220.0f) == false);
    }

    // 4. Valid "Hey Neko" cadence detection
    aiCompanion.resetTriggerDetector();
    aiCompanion.setTriggerSimTime(4000);
    // Syllable 1 ("Hey" - ~175ms)
    for (int f = 0; f < 5; f++) {
        assert(aiCompanion.processTriggerAudio(25.0f, 0.40f, 220.0f) == false);
    }
    // Gap (~105ms)
    for (int f = 0; f < 3; f++) {
        assert(aiCompanion.processTriggerAudio(2.0f, 0.05f, 0.0f) == false);
    }
    // Syllable 2 ("Neko" - ~210ms)
    bool matched = false;
    for (int f = 0; f < 6; f++) {
        if (aiCompanion.processTriggerAudio(28.0f, 0.45f, 240.0f)) {
            matched = true;
            break;
        }
    }
    assert(matched == true);

    std::cout << "  [PASS] AICompanion dual personality (DJ Neko ⇄ Mochi), speed controls, voice modes, trigger word cadence, reactivity, and visual modes verified.\n";

    // -------------------------------------------------------------------------
    // 3. GeminiClient Parsing & Action Execution Tests
    // -------------------------------------------------------------------------
    std::cout << "[TEST] 3. GeminiClient Context, Prompts & Action Parsing...\n";
    geminiClient.begin();
    geminiClient.setApiKey("AIzaSyTestDummyKeyForVerification987");
    assert(geminiClient.hasApiKey() == true);
    assert(strcmp(geminiClient.getModelName(), "gemini-flash-lite-latest") == 0);
    assert(strcmp(geminiClient.getModelShortName(), "FL-LT") == 0);
    geminiClient.cycleModel();
    assert(strcmp(geminiClient.getModelName(), "gemini-3.5-flash-lite") == 0);
    assert(strcmp(geminiClient.getModelShortName(), "3.5-LT") == 0);
    geminiClient.cycleModel();
    assert(strcmp(geminiClient.getModelName(), "gemini-2.5-flash-lite") == 0);
    assert(strcmp(geminiClient.getModelShortName(), "2.5-LT") == 0);
    geminiClient.cycleModel();
    assert(strcmp(geminiClient.getModelName(), "gemini-3.5-flash") == 0);
    assert(strcmp(geminiClient.getModelShortName(), "3.5-FL") == 0);
    geminiClient.cycleModel();
    assert(strcmp(geminiClient.getModelName(), "gemini-2.5-flash") == 0);
    assert(strcmp(geminiClient.getModelShortName(), "2.5-FL") == 0);
    geminiClient.cycleModel();
    assert(strcmp(geminiClient.getModelName(), "gemini-flash-lite-latest") == 0);
    assert(strcmp(geminiClient.getModelShortName(), "FL-LT") == 0);

    // Prompt building
    String prompt = geminiClient.buildPrompt("Play some jazz!");
    assert(prompt.indexOf("DJ Neko") != -1);
    assert(prompt.indexOf("Play some jazz!") != -1);
    assert(prompt.indexOf("function calls") != -1);
    assert(prompt.indexOf("web_search") != -1);

    // Response parsing
    String emote, action, message;
    String sampleResponse = "EMOTE: [dancing]\nACTION: [SET_EQ:BASS_BOOST]\nMESSAGE: Bass boosted! Let's groove, meow!";
    bool parsed = geminiClient.parseResponse(sampleResponse, emote, action, message);
    assert(parsed == true);
    assert(emote == "dancing");
    assert(action == "SET_EQ:BASS_BOOST");
    assert(message.indexOf("Bass boosted!") != -1);

    String sampleWithHeard = "HEARD: How is the weather today?\nEMOTE: curious\nACTION: NONE\nMESSAGE: Sunny and warm!";
    assert(geminiClient.parseResponse(sampleWithHeard, emote, action, message) == true);
    assert(strcmp(geminiClient.getLastTranscription(), "How is the weather today?") == 0);
    assert(message.indexOf("Sunny and warm!") != -1);

    // Action Execution
    assert(geminiClient.executeAction("SWITCH_COMPANION:MOCHI") == true);
    assert(aiCompanion.getCompanion() == COMPANION_MOCHI);
    assert(geminiClient.executeAction("SWITCH_COMPANION:CAT") == true);
    assert(aiCompanion.getCompanion() == COMPANION_CAT);
    assert(geminiClient.executeAction("SET_MOOD:JAMMING") == true);
    assert(aiCompanion.getMood() == MOOD_JAMMING);
    assert(geminiClient.executeAction("SET_MOOD:HAPPY") == true);
    assert(aiCompanion.getMood() == MOOD_HAPPY);
    assert(geminiClient.executeAction("SET_MOOD:LOVE") == true);
    assert(aiCompanion.getMood() == MOOD_LOVE);
    assert(geminiClient.executeAction("SET_MOOD:BASS_BOOSTED") == true);
    assert(aiCompanion.getMood() == MOOD_BASS_BOOSTED);
    assert(geminiClient.executeAction("PLAY_ANIM:gundam") == true);

    // Voice query execution
    String vMsg, vEmote, vAct;
    assert(geminiClient.askVoice(nullptr, 0, vMsg, vEmote, vAct) == true);
    assert(vAct == "SET_VOLUME:80");

    // Non-blocking asynchronous query execution
    assert(geminiClient.askAsync("What's the weather today?") == true);
    assert(geminiClient.isAsyncDone() == true);
    bool asyncSuccess = false;
    String aMsg, aEmote, aAct, aHeard;
    assert(geminiClient.pollAsyncResult(asyncSuccess, aMsg, aEmote, aAct, aHeard) == true);
    assert(asyncSuccess == true);
    assert(geminiClient.isAsyncDone() == false);

    // --- New OpenXtend-grade Mochi brain tests ---
    std::cout << "[TEST] 4. Mochi JSON parser, multi-tool calls, fast-path, memory, notes, DSP & web fallback...\n";
    // 4a. JSON parser skips thought:true and extracts multi-tool functionCalls + UTF-8 text
    String apiSample = R"({"candidates":[{"content":{"parts":[
        {"thought":true,"text":"internal reasoning"},
        {"functionCall":{"name":"set_eq","args":{"preset":"BASS_BOOST"}}},
        {"functionCall":{"name":"set_volume","args":{"level":80}}},
        {"text":"Boom! \u266a Ready!"}
    ]}}]})";
    GeminiParsedTurn parsedTurn;
    assert(GeminiClient::parseApiJson(apiSample, parsedTurn) == true);
    assert(parsedTurn.callCount == 2);
    assert(parsedTurn.calls[0].name == "set_eq");
    assert(parsedTurn.calls[1].name == "set_volume");
    assert(parsedTurn.text.indexOf("internal reasoning") == -1);
    assert(parsedTurn.text.indexOf("Ready!") != -1);

    // 4b. Offline fast-path (0 API calls)
    String fpAct, fpReply, fpEmote;
    assert(GeminiClient::tryMatchFastAction("bass boost!", fpAct, fpReply, fpEmote) == true);
    assert(fpAct == "SET_EQ:BASS_BOOST");
    assert(GeminiClient::tryMatchFastAction("chill mode", fpAct, fpReply, fpEmote) == true);
    assert(fpAct == "MODE:CHILL");
    assert(GeminiClient::tryMatchFastAction("Tell me a joke about space", fpAct, fpReply, fpEmote) == false);

    // 4c. Cooldowns & tools JSON
    assert(GeminiClient::computeCooldownMs(404, "not found") == 24UL * 60 * 60 * 1000);
    assert(GeminiClient::computeCooldownMs(429, "Quota PerDay exceeded") == 2UL * 60 * 60 * 1000);
    assert(GeminiClient::computeCooldownMs(429, "rate limit") == 60UL * 1000);
    assert(strstr(GeminiClient::getToolsJson(), "web_search") != nullptr);
    assert(strstr(GeminiClient::getToolsJson(), "activate_mode") != nullptr);
    assert(strstr(GeminiClient::getToolsJson(), "set_crossfeed") != nullptr);

    // 4d. Multi-turn memory TTL & rolling window
    geminiClient.clearMemory();
    geminiClient.addMemoryTurn(false, "u1", 1000);
    geminiClient.addMemoryTurn(true, "m1", 1100);
    assert(geminiClient.getMemoryCount(2000) == 2);
    assert(geminiClient.getMemoryCount(200000) == 0); // expired past 3m TTL

    // 4e. Notes persistence helper
    geminiClient.clearNotes();
    assert(geminiClient.saveNote("Try Lo-fi Jazz") == true);
    assert(geminiClient.listNotesSummary().indexOf("Lo-fi Jazz") != -1);

    // 4f. Free web search parsers
    assert(GeminiClient::parseDuckDuckGoSnippet("{\"AbstractText\":\"ESP32-S3 is a dual-core MCU.\"}") == "ESP32-S3 is a dual-core MCU.");
    String rss = "<rss><channel><item><title><![CDATA[India &amp; Australia Live]]></title></item><item><title>Second</title></item></channel></rss>";
    assert(GeminiClient::parseRssHeadlines(rss, 2) == "India & Australia Live | Second");

    // 4g. Silence trim + peak normalize + WAV Base64 header ("RIFF" -> "UklGR")
    int16_t rawPcm[1000];
    memset(rawPcm, 0, sizeof(rawPcm));
    for (int i = 400; i < 600; i++) rawPcm[i] = 2000;
    int16_t trimmed[1000];
    size_t trimLen = 0;
    GeminiClient::trimAndNormalizePcm(rawPcm, 1000, 1000, trimmed, trimLen, 120, 50);
    assert(trimLen > 200 && trimLen < 400);
    String wavB64 = GeminiClient::encodeWavBase64(trimmed, trimLen, 1000);
    assert(wavB64.startsWith("UklGR"));

    // 4h. Tool executor check
    String tEmote;
    GeminiToolCall call;
    call.name = "activate_mode";
    call.argsJson = "{\"mode\":\"CHILL\"}";
    String tReply = geminiClient.executeToolCall(call, tEmote);
    assert(tReply.indexOf("Chill") != -1);
    assert(tEmote == "relaxed");

    std::cout << "  [PASS] GeminiClient prompt serialization, response parsing, and action execution verified.\n";
    std::cout << "\nAll AI Companion & AnimEngine Native Tests PASSED!\n";
    return 0;
}
