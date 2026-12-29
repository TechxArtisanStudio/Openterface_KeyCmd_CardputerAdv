// Minimal LLM planner client for the Agent tab (P2).
//
// Endpoint configuration is stored in NVS (kmcomp keys llmUrl / llmModel /
// llmKey plus voice STT overrides sttUrl / sttModel / sttKey). When the WiFi
// station has an IP the request goes directly from the Cardputer over HTTP/
// HTTPS; otherwise it falls back to the USB-CDC serial link to
// tools/llm_bridge.py on the host, which performs the HTTPS request to an
// OpenAI-compatible /chat/completions endpoint (and, for voice input, an
// /audio/transcriptions endpoint).
//
// When url is "mock" (the default, no credentials) the client builds a local
// simulated chat-completion response and runs it through the exact same
// response/step parser as a bridged reply.
#pragma once

#include <Arduino.h>
#include <vector>

struct LlmStep {
  int kind = 0;  // 0=type, 1=run macro, 2=ssh cmd, 3=ping, 4=key combo
  String arg;
  String label;
};

class LlmClient {
 public:
  String url;
  String model;
  String key;
  // Voice STT overrides (empty sttUrl = derive from url; empty sttKey = use key).
  String sttUrl;
  String sttModel;
  String sttKey;
  // Target computer OS for the Agent presets: "auto" | "mac" | "win" | "linux"
  String targetOs;

  void begin();
  void load();
  void save();
  void resetDefaults();
  String targetOsLabel() const;                 // "Auto" | "macOS" | "Windows" | "Linux"
  void cycleTargetOs();                         // auto -> mac -> win -> linux -> auto, saved
  void setTargetOs(const String &os);           // normalized + saved
  String resolveOs(const String &task) const;   // "mac" | "win" | "linux"
  // Match common tasks to a built-in demo macro name ("" if none).
  bool demoMacroFor(const String &task, String &macroName) const;
  bool isMock() const;
  String modeText() const;
  String hostOf(const String &u) const;

  bool plan(const String &task, String &source, String &err, std::vector<LlmStep> &steps);
  bool summarize(const String &task, const String &results, String &summary, String &err);

  uint32_t planCalls = 0;
  uint32_t bridgeCalls = 0;
  uint32_t wifiCalls = 0;
  String lastError;
  String lastPlanRaw;                // raw assistant content of the last planning reply
  String lastPlanTitle;              // short plan title from {"title","steps"} replies
  std::vector<String> lastPlanLabels;  // human step labels of the last parsed plan
  String lastSummaryRaw;             // raw assistant content of the last summary reply

  // Live token stream (bridge sends <<LLMTOK lines while the endpoint streams).
  String liveRaw;                    // content accumulated so far for the current call
  uint32_t liveChunks = 0;           // number of token chunks received
  uint32_t liveFirstMs = 0;          // ms from request to first token (0 = none yet)
  void (*streamCb)(const String &partial) = nullptr;  // optional UI repaint hook

 private:
  bool chat(const String &systemPrompt, const String &userPrompt, String &contentOut, String &err, bool streamUi = false);
  String bridgePost(const String &body, String &err, bool streamUi);
};

extern LlmClient LLM;
