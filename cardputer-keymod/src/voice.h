// Voice input for the Agent tab: captures the Cardputer-Adv microphone
// (ES8311 via M5Unified Mic_Class) as 16 kHz mono signed 16-bit PCM.
//
// Transport: when the WiFi station has an IP, audio is streamed straight to
// the OpenAI-compatible /audio/transcriptions endpoint as a multipart POST
// with a fixed Content-Length (WAV sized for MAX_MS; a short clip is padded
// with silence in finish()). Chunked uploads are avoided because some
// gateways (SiliconFlow) answer them with an empty HTTP 500. Otherwise it
// falls back to the USB-CDC host bridge (tools/llm_bridge.py):
//   host <- <<STTBEGIN <id> <b64(url)> <b64(api_key)> <rate> <b64(model)>
//   host <- <<STTAUD <id> <b64(pcm_s16le_chunk)>      (repeated)
//   host <- <<STTEND <id>
//   host -> <<STTRESP <id> OK <b64(transcript)>
//        | <<STTRESP <id> ERR <b64(error_text)>
//   host <- <<STTCANCEL <id>
#pragma once

#include <Arduino.h>

class HttpConn;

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
  bool viaWifi() const { return _viaWifi; }
  uint32_t samples() const { return _samples; }
  uint32_t bytes() const { return _bytes; }
  uint32_t durMs() const { return (uint32_t)((uint64_t)_samples * 1000 / RATE); }
  uint8_t level() const { return _level; }  // 0..15 peak meter for the UI

  String lastError;

 private:
  void _closeHttp();
  bool _queueBuf(int i);
  bool _armAndWarm();
  bool _stageFlush();
  static void _onBufRelease(void *args, void *data, size_t len);

  bool _micReady = false;
  bool _active = false;
  bool _mock = false;
  bool _viaWifi = false;
  HttpConn *_http = nullptr;
  String _boundary;
  uint32_t _id = 0;
  uint32_t _samples = 0;
  uint32_t _bytes = 0;
  uint8_t _level = 0;
  uint32_t _micMs = 0;
  uint32_t _httpMs = 0;
  uint32_t _blocks = 0;
  // M5Unified's record() is asynchronous: it queues a request into one of two
  // caller buffers and the capture task fills it later (release callback).
  // Both buffers stay queued so capture is continuous while a block is sent.
  int16_t _pcm[2][BLOCK] = {};
  volatile bool _bufReady[2] = {false, false};
  volatile bool _bufQueued[2] = {false, false};
  // Upload scratch shared by the two transports (a session is always either
  // WiFi or bridge, never both):
  //   WiFi:   stage  - coalesce 4 x 20 ms blocks into one 2.5 kB TLS write
  //   bridge: bridge.pcm / bridge.b64 - private copy of the completed block
  //           and its base64 text for the <<STTAUD line
  static constexpr uint16_t STAGE_BLOCKS = 4;
  union TxScratch {
    uint8_t stage[STAGE_BLOCKS * BLOCK * 2];
    struct {
      int16_t pcm[BLOCK];
      char b64[BLOCK * 2 * 4 / 3 + 8];
    } bridge;
  };
  TxScratch _tx = {};
  uint16_t _stageLen = 0;
};

extern VoiceClient VOICE;
