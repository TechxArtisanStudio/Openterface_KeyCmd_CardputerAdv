// Voice input for the Agent tab: captures the Cardputer-Adv microphone
// (ES8311 via M5Unified Mic_Class) as 16 kHz mono signed 16-bit PCM and
// streams it over USB-CDC to the host bridge (tools/llm_bridge.py), which
// posts a WAV to an OpenAI-compatible /audio/transcriptions endpoint and
// returns the transcript.
//
// Serial protocol (same framing style as the <<LLM*>> bridge protocol):
//   host <- <<STTBEGIN <id> <b64(url)> <b64(api_key)> <rate> <b64(model)>
//   host <- <<STTAUD <id> <b64(pcm_s16le_chunk)>      (repeated)
//   host <- <<STTEND <id>
//   host -> <<STTRESP <id> OK <b64(transcript)>
//        | <<STTRESP <id> ERR <b64(error_text)>
//   host <- <<STTCANCEL <id>
#pragma once

#include <Arduino.h>

class VoiceClient {
 public:
  static constexpr uint32_t RATE = 16000;       // Hz, whisper-friendly
  static constexpr uint16_t BLOCK = 320;        // samples per block (20 ms)
  static constexpr uint32_t MAX_MS = 12000;     // automatic stop
  static constexpr uint32_t MAX_SAMPLES = RATE / 1000 * MAX_MS;

  // Starts the microphone once (speaker is stopped: they share the I2S bus).
  bool begin();
  bool micReady() const { return _micReady; }

  // Starts a capture session. url is the resolved STT endpoint (or the chat
  // URL to derive it from), model is the transcription model (empty = bridge
  // default), both sent to the host bridge. mock=true skips the serial bridge
  // and returns a canned transcript from finish(), matching the local LLM mock.
  bool start(const String &url, const String &key, const String &model, bool mock);
  // Captures one block and streams it. Returns 1 = keep recording,
  // 0 = max duration reached, -1 = microphone/serial error.
  int captureBlock();
  // Finalises the session and waits for the transcript.
  bool finish(String &text, String &err);
  void cancel();

  bool active() const { return _active; }
  bool mock() const { return _mock; }
  uint32_t samples() const { return _samples; }
  uint32_t bytes() const { return _bytes; }
  uint32_t durMs() const { return (uint32_t)((uint64_t)_samples * 1000 / RATE); }
  uint8_t level() const { return _level; }  // 0..15 peak meter for the UI

  String lastError;

 private:
  bool _micReady = false;
  bool _active = false;
  bool _mock = false;
  uint32_t _id = 0;
  uint32_t _samples = 0;
  uint32_t _bytes = 0;
  uint8_t _level = 0;
};

extern VoiceClient VOICE;
