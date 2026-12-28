#include "voice.h"

#include <M5Cardputer.h>

VoiceClient VOICE;

static const char *B64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static void b64EncodeTo(const uint8_t *data, size_t n, char *out) {
  size_t i = 0, o = 0;
  while (i + 2 < n) {
    uint32_t v = ((uint32_t)data[i] << 16) | ((uint32_t)data[i + 1] << 8) | data[i + 2];
    out[o++] = B64[(v >> 18) & 63];
    out[o++] = B64[(v >> 12) & 63];
    out[o++] = B64[(v >> 6) & 63];
    out[o++] = B64[v & 63];
    i += 3;
  }
  if (i < n) {
    uint32_t v = (uint32_t)data[i] << 16;
    bool two = (i + 1 < n);
    if (two) v |= (uint32_t)data[i + 1] << 8;
    out[o++] = B64[(v >> 18) & 63];
    out[o++] = B64[(v >> 12) & 63];
    out[o++] = two ? B64[(v >> 6) & 63] : '=';
    out[o++] = '=';
  }
  out[o] = 0;
}

static String b64EncodeStr(const String &s) {
  static char buf[512];
  size_t n = s.length();
  if (n > 360) n = 360;
  b64EncodeTo((const uint8_t *)s.c_str(), n, buf);
  return String(buf);
}

static String b64Decode(const String &in) {
  String out;
  out.reserve((in.length() * 3) / 4 + 4);
  uint32_t buf = 0;
  int bits = 0;
  for (size_t i = 0; i < in.length(); i++) {
    char c = in[i];
    int v = -1;
    if (c >= 'A' && c <= 'Z') v = c - 'A';
    else if (c >= 'a' && c <= 'z') v = c - 'a' + 26;
    else if (c >= '0' && c <= '9') v = c - '0' + 52;
    else if (c == '+') v = 62;
    else if (c == '/') v = 63;
    else continue;
    buf = (buf << 6) | (uint32_t)v;
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      out += (char)((buf >> bits) & 0xFF);
    }
  }
  return out;
}

static void voiceStopMic(bool &micReady) {
  if (!micReady) return;
  // Release the I2S DMA buffers + capture task after each session so the
  // heap stays unfragmented for libssh2/SSH (max contiguous block matters).
  M5Cardputer.Mic.end();
  micReady = false;
}

bool VoiceClient::begin() {
  if (_micReady) return true;
  // Mic and speaker share the I2S port; M5Unified requires the speaker off.
  M5Cardputer.Speaker.end();
  if (!M5Cardputer.Mic.begin()) {
    lastError = "mic init failed";
    Serial.println("[voice] mic init failed");
    return false;
  }
  _micReady = true;
  Serial.printf("[voice] mic ready rate=%lu block=%u ms=%lu\n", (unsigned long)RATE, (unsigned)BLOCK,
                (unsigned long)(BLOCK * 1000 / RATE));
  return true;
}

bool VoiceClient::start(const String &url, const String &key, const String &model, bool mock) {
  if (!begin()) return false;
  _active = true;
  _mock = mock;
  _samples = 0;
  _bytes = 0;
  _level = 0;
  lastError = "";
  if (!_mock) {
    _id++;
    String bUrl = b64EncodeStr(url);
    String bKey = b64EncodeStr(key);
    String bModel = b64EncodeStr(model);
    Serial.printf("\n<<STTBEGIN %lu %s %s %lu %s\n", (unsigned long)_id, bUrl.c_str(), bKey.c_str(),
                  (unsigned long)RATE, bModel.c_str());
  }
  Serial.printf("[voice] start id=%lu rate=%lu max=%lums mock=%d model=%s keylen=%u\n", (unsigned long)_id,
                (unsigned long)RATE, (unsigned long)MAX_MS, _mock ? 1 : 0, model.c_str(), (unsigned)key.length());
  return true;
}

int VoiceClient::captureBlock() {
  if (!_active) return -1;
  static int16_t pcm[BLOCK];
  if (!M5Cardputer.Mic.record(pcm, BLOCK, RATE, false)) {
    lastError = "mic record failed";
    Serial.println("[voice] mic record failed");
    return -1;
  }
  uint32_t peak = 0;
  for (uint16_t i = 0; i < BLOCK; i++) {
    int32_t v = pcm[i];
    if (v < 0) v = -v;
    if ((uint32_t)v > peak) peak = (uint32_t)v;
  }
  uint32_t lv = peak >> 8;  // 0..15 maps 0..3840 peak (speech-friendly)
  if (lv > 15) lv = 15;
  uint32_t decayed = (_level * 3) / 4;  // smooth the meter across quiet blocks
  _level = (uint8_t)(lv > decayed ? lv : decayed);
  _samples += BLOCK;
  _bytes += BLOCK * 2;
  if (!_mock) {
    static char b64[BLOCK * 2 * 4 / 3 + 8];
    b64EncodeTo((const uint8_t *)pcm, BLOCK * 2, b64);
    Serial.printf("<<STTAUD %lu %s\n", (unsigned long)_id, b64);
  }
  return (_samples >= MAX_SAMPLES) ? 0 : 1;
}

bool VoiceClient::finish(String &text, String &err) {
  text = "";
  err = "";
  if (!_active) {
    err = "no voice session";
    return false;
  }
  if (_mock) {
    _active = false;
    voiceStopMic(_micReady);
    text = "Voice mock: ping the network";
    Serial.printf("[voice] mock transcript (samples=%lu bytes=%lu): %s\n", (unsigned long)_samples,
                  (unsigned long)_bytes, text.c_str());
    return true;
  }
  Serial.printf("\n<<STTEND %lu\n", (unsigned long)_id);
  Serial.printf("[voice] stop samples=%lu bytes=%lu dur=%lums\n", (unsigned long)_samples, (unsigned long)_bytes,
                (unsigned long)durMs());
  String line;
  uint32_t t0 = millis();
  while (millis() - t0 < 30000) {
    while (Serial.available()) {
      int c = Serial.read();
      if (c < 0) break;
      if (c == '\r') continue;
      if (c == '\n') {
        if (line.startsWith("<<STTRESP ")) {
          String rest = line.substring(10);
          int a = rest.indexOf(' ');
          int b = (a >= 0) ? rest.indexOf(' ', a + 1) : -1;
          if (a > 0 && b > a) {
            uint32_t rid = (uint32_t)rest.substring(0, a).toInt();
            if (rid == _id) {
              _active = false;
              String status = rest.substring(a + 1, b);
              String payload = b64Decode(rest.substring(b + 1));
              if (status == "OK") {
                text = payload;
                text.trim();
                voiceStopMic(_micReady);
                Serial.printf("[voice] transcript (%u bytes): %s\n", (unsigned)text.length(), text.c_str());
                return true;
              }
              err = payload.length() ? payload : String("STT error");
              lastError = err;
              voiceStopMic(_micReady);
              Serial.printf("[voice] STT failed: %s\n", err.c_str());
              return false;
            }
          }
        }
        line = "";
      } else if (line.length() < 16384) {
        line += (char)c;
      }
    }
    delay(2);
  }
  _active = false;
  voiceStopMic(_micReady);
  err = "STT timeout (run tools/llm_bridge.py)";
  lastError = err;
  Serial.println("[voice] STT timeout");
  return false;
}

void VoiceClient::cancel() {
  if (_active && !_mock) Serial.printf("\n<<STTCANCEL %lu\n", (unsigned long)_id);
  Serial.printf("[voice] cancel samples=%lu bytes=%lu\n", (unsigned long)_samples, (unsigned long)_bytes);
  voiceStopMic(_micReady);
  _active = false;
  _level = 0;
}
