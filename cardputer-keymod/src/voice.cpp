#include "voice.h"

#include "http.h"
#include "wifi.h"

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
  char buf[512];  // stack, not BSS: only used while building an STT request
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
  _bufReady[0] = _bufReady[1] = false;
  _bufQueued[0] = _bufQueued[1] = false;
  M5Cardputer.Mic.setBufferReleaseCallback(this, &VoiceClient::_onBufRelease);
  _micReady = true;
  Serial.printf("[voice] mic ready rate=%lu block=%u ms=%lu\n", (unsigned long)RATE, (unsigned)BLOCK,
                (unsigned long)(BLOCK * 1000 / RATE));
  return true;
}

// Capture-task context (not an ISR): just flag which caller buffer is full.
void VoiceClient::_onBufRelease(void *args, void *data, size_t len) {
  (void)len;
  VoiceClient *self = (VoiceClient *)args;
  if (data == self->_pcm[0])
    self->_bufReady[0] = true;
  else if (data == self->_pcm[1])
    self->_bufReady[1] = true;
}

// Queues one of the two capture buffers (async record(): returns at once,
// _onBufRelease fires when the block has been filled).
bool VoiceClient::_queueBuf(int i) {
  if (_bufQueued[i]) return true;
  _bufReady[i] = false;
  if (!M5Cardputer.Mic.record(_pcm[i], BLOCK, RATE, false)) return false;
  _bufQueued[i] = true;
  return true;
}

bool VoiceClient::_stageFlush() {
  if (!_stageLen) return true;
  bool ok = _http && _http->writeChunk(_tx.stage, _stageLen);
  _stageLen = 0;
  return ok;
}

// Arms both capture buffers and drops the first two blocks: enabling the
// ES8311 produces a loud pop in the first ~40 ms that would otherwise sit at
// the start of every clip.
bool VoiceClient::_armAndWarm() {
  _bufReady[0] = _bufReady[1] = false;
  _bufQueued[0] = _bufQueued[1] = false;
  _stageLen = 0;
  if (!_queueBuf(0) || !_queueBuf(1)) return false;
  for (int k = 0; k < 2; k++) {
    uint32_t t0 = millis();
    while (!_bufReady[0] && !_bufReady[1] && millis() - t0 < 200) delay(1);
    int i = _bufReady[0] ? 0 : (_bufReady[1] ? 1 : -1);
    if (i < 0) break;
    _bufReady[i] = false;
    _bufQueued[i] = false;
    if (!_queueBuf(i)) return false;
  }
  return true;
}

// Derives /audio/transcriptions from a chat-completions URL, mirroring
// tools/llm_bridge.py's derive_stt_url(). Explicit STT URLs are unchanged.
static String deriveSttUrl(const String &u) {
  String s = u;
  while (s.endsWith("/")) s.remove(s.length() - 1);
  const char *chat = "/chat/completions";
  const char *comp = "/completions";
  size_t cl = strlen(chat), ml = strlen(comp);
  if (s.endsWith(chat)) return s.substring(0, s.length() - cl) + "/audio/transcriptions";
  if (s.endsWith(comp)) return s.substring(0, s.length() - ml) + "/audio/transcriptions";
  return s;
}

// 44-byte WAV header with exact sizes. The WiFi upload always sends a fixed
// length (MAX_MS of audio, zero-padded after the user stops) because some
// gateways (e.g. SiliconFlow) reject chunked request bodies with HTTP 500.
static void buildWavHeader(uint8_t *h, uint32_t rate, uint32_t dataBytes) {
  uint32_t riff = 36 + dataBytes, fmtSize = 16, byteRate = rate * 2;
  uint16_t audioFmt = 1, ch = 1, blockAlign = 2, bits = 16;
  memcpy(h, "RIFF", 4);
  memcpy(h + 4, &riff, 4);
  memcpy(h + 8, "WAVEfmt ", 8);
  memcpy(h + 16, &fmtSize, 4);
  memcpy(h + 20, &audioFmt, 2);
  memcpy(h + 22, &ch, 2);
  memcpy(h + 24, &rate, 4);
  memcpy(h + 28, &byteRate, 4);
  memcpy(h + 32, &blockAlign, 2);
  memcpy(h + 34, &bits, 2);
  memcpy(h + 36, "data", 4);
  memcpy(h + 40, &dataBytes, 4);
}

void VoiceClient::_closeHttp() {
  if (_http) {
    _http->close();
    delete _http;
    _http = nullptr;
  }
}

bool VoiceClient::start(const String &url, const String &key, const String &model, bool mock) {
  if (_http) _closeHttp();
  _active = true;
  _mock = mock;
  _viaWifi = false;
  _samples = 0;
  _bytes = 0;
  _level = 0;
  _micMs = 0;
  _httpMs = 0;
  _blocks = 0;
  lastError = "";
  _stageLen = 0;
  if (mock) {
    if (!begin()) {
      _active = false;
      return false;
    }
    if (!_armAndWarm()) {
      lastError = "mic queue failed";
      Serial.println("[voice] mic queue failed");
      voiceStopMic(_micReady);
      _active = false;
      return false;
    }
    Serial.printf("[voice] start id=%lu rate=%lu max=%lums mock=1 model=%s keylen=%u\n", (unsigned long)_id,
                  (unsigned long)RATE, (unsigned long)MAX_MS, model.c_str(), (unsigned)key.length());
    return true;
  }
  _id++;
  bool wantWifi = WIFI.gotIp() && (url.startsWith("http://") || url.startsWith("https://"));
  if (wantWifi) {
    String sttUrl = deriveSttUrl(url);
    _boundary = String("----KeyCmd") + String(millis());
    String headers = String("Content-Type: multipart/form-data; boundary=") + _boundary +
                     "\r\nAccept: application/json\r\n";
    if (key.length()) headers += String("Authorization: Bearer ") + key + "\r\n";
    const uint32_t audioBytes = MAX_SAMPLES * 2;
    String tail = "\r\n--" + _boundary + "--\r\n";
    String pre = "--" + _boundary +
                 "\r\nContent-Disposition: form-data; name=\"model\"\r\n\r\n" + model +
                 "\r\n--" + _boundary +
                 "\r\nContent-Disposition: form-data; name=\"response_format\"\r\n\r\njson" +
                 "\r\n--" + _boundary +
                 "\r\nContent-Disposition: form-data; name=\"file\"; filename=\"speech.wav\"\r\n"
                 "Content-Type: audio/wav\r\n\r\n";
    uint8_t wav[44];
    buildWavHeader(wav, RATE, audioBytes);
    pre.concat((const char *)wav, 44);
    int contentLength = (int)(pre.length() + audioBytes + tail.length());
    HttpConn *c = new HttpConn();
    if (!c) {
      lastError = "http alloc failed";
      _active = false;
      return false;
    }
    String err;
    // Fixed Content-Length (no chunked encoding): gateways reject chunked
    // multipart uploads. Audio is zero-padded to MAX_MS in finish().
    // TLS handshake + multipart preamble BEFORE powering up the microphone:
    // Speaker.end() + Mic.begin() and its capture task cost ~6.8 kB of heap.
    // At this point the heap must still hold two contiguous ~16.4 kB blocks
    // for mbedTLS; starting the mic first made mbedtls_ssl_setup fail with
    // MBEDTLS_ERR_SSL_ALLOC_FAILED ("TLS connect failed").
    if (!c->begin("POST", sttUrl, headers, contentLength, false, err, 15000)) {
      lastError = err.length() ? err : String("wifi connect failed");
      Serial.printf("[voice] wifi stt begin failed: %s\n", lastError.c_str());
      delete c;
      _active = false;
      return false;
    }
    if (!c->writeData((const uint8_t *)pre.c_str(), pre.length())) {
      lastError = "stt upload failed";
      Serial.println("[voice] wifi stt preamble failed");
      c->close();
      delete c;
      _active = false;
      return false;
    }
    if (!begin()) {
      lastError = "mic init failed";
      c->close();
      delete c;
      _active = false;
      return false;
    }
    _http = c;
    _viaWifi = true;
    if (!_armAndWarm()) {
      lastError = "mic queue failed";
      Serial.println("[voice] mic queue failed");
      _closeHttp();
      _viaWifi = false;
      voiceStopMic(_micReady);
      _active = false;
      return false;
    }
    Serial.printf("[voice] start id=%lu rate=%lu max=%lums mock=0 transport=wifi url=%s model=%s keylen=%u clen=%d\n",
                  (unsigned long)_id, (unsigned long)RATE, (unsigned long)MAX_MS, sttUrl.c_str(), model.c_str(),
                  (unsigned)key.length(), contentLength);
    return true;
  }
  if (!begin()) {
    _active = false;
    return false;
  }
  String bUrl = b64EncodeStr(url);
  String bKey = b64EncodeStr(key);
  String bModel = b64EncodeStr(model);
  Serial.printf("\n<<STTBEGIN %lu %s %s %lu %s\n", (unsigned long)_id, bUrl.c_str(), bKey.c_str(),
                (unsigned long)RATE, bModel.c_str());
  if (!_armAndWarm()) {
    lastError = "mic queue failed";
    Serial.println("[voice] mic queue failed");
    Serial.printf("\n<<STTCANCEL %lu\n", (unsigned long)_id);
    voiceStopMic(_micReady);
    _active = false;
    return false;
  }
  Serial.printf("[voice] start id=%lu rate=%lu max=%lums mock=0 transport=bridge model=%s keylen=%u\n",
                (unsigned long)_id, (unsigned long)RATE, (unsigned long)MAX_MS, model.c_str(), (unsigned)key.length());
  return true;
}

int VoiceClient::captureBlock() {
  if (!_active) return -1;
  // Wait for the capture task to fill one of the two queued buffers.
  int idx = -1;
  uint32_t tWait = millis();
  while (idx < 0) {
    if (_bufReady[0]) idx = 0;
    else if (_bufReady[1]) idx = 1;
    else {
      if (millis() - tWait > 1500) {
        lastError = "mic timeout";
        Serial.println("[voice] mic timeout");
        return -1;
      }
      delay(1);
    }
  }
  // Copy the completed block out and re-arm the buffer immediately, so the
  // capture task always has two requests queued while we process/upload.
  // WiFi: the copy goes straight into the station's free staging slot (always
  //   room: _stageLen is a flush-aligned multiple below sizeof(stage)).
  // Bridge/mock: into _tx.bridge.pcm.
  int16_t *pcm;
  if (_viaWifi) {
    pcm = (int16_t *)(_tx.stage + _stageLen);
    _stageLen += BLOCK * 2;
  } else {
    pcm = _tx.bridge.pcm;
  }
  memcpy(pcm, _pcm[idx], BLOCK * 2);
  _bufReady[idx] = false;
  _bufQueued[idx] = false;
  uint32_t tQ = millis();
  if (!_queueBuf(idx)) {
    lastError = "mic requeue failed";
    Serial.println("[voice] mic requeue failed");
    return -1;
  }
  _micMs += millis() - tQ;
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
  _blocks++;
  if (!_mock) {
    if (_viaWifi) {
      uint32_t tHttp = millis();
      bool wrote = _http != nullptr;
      if (wrote && _stageLen >= sizeof(_tx.stage)) wrote = _stageFlush();
      _httpMs += millis() - tHttp;
      if (!wrote) {
        lastError = "stt upload failed";
        Serial.println("[voice] wifi stt chunk write failed");
        _closeHttp();
        return -1;
      }
    } else {
      b64EncodeTo((const uint8_t *)pcm, BLOCK * 2, _tx.bridge.b64);
      Serial.printf("<<STTAUD %lu %s\n", (unsigned long)_id, _tx.bridge.b64);
    }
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
  // Audio capture is finished: stop the mic now so the capture task and its
  // I2S DMA buffers (~6.8 kB heap) are free while the padded body is uploaded
  // over TLS (and so nothing competes with the WiFi/BLE coexistence scheduler).
  voiceStopMic(_micReady);
  if (_viaWifi || _http) {
    Serial.printf("[voice] stop samples=%lu bytes=%lu dur=%lums transport=wifi blocks=%lu micMs=%lu httpMs=%lu\n",
                  (unsigned long)_samples, (unsigned long)_bytes, (unsigned long)durMs(), (unsigned long)_blocks,
                  (unsigned long)_micMs, (unsigned long)_httpMs);
    bool ok = false;
    if (_http) {
      // Zero-pad the shortfall so the body matches the Content-Length sent
      // at request start (trailing silence is harmless for transcription).
      uint32_t padBytes = (_samples < MAX_SAMPLES) ? (MAX_SAMPLES - _samples) * 2 : 0;
      static const uint8_t zeros[4096] = {};  // .rodata (flash), not BSS
      bool up = _stageFlush();
      uint32_t left = padBytes;
      while (up && left > 0) {
        uint32_t n = left < sizeof(zeros) ? left : sizeof(zeros);
        up = _http->writeData(zeros, n);
        left -= n;
      }
      String tail = "\r\n--" + _boundary + "--\r\n";
      if (up) up = _http->writeData((const uint8_t *)tail.c_str(), tail.length());
      if (up && _http->endChunked()) {
        HttpResult r;
        uint32_t t0 = millis();
        bool got = _http->readResponse(r, 30000, 8192);
        Serial.printf("[voice] wifi stt resp ok=%d status=%d body=%u pad=%lu ms=%lu heap=%u max=%u err=%s\n",
                      got ? 1 : 0, r.status, (unsigned)r.body.length(), (unsigned long)padBytes,
                      (unsigned long)(millis() - t0), (unsigned)ESP.getFreeHeap(),
                      (unsigned)ESP.getMaxAllocHeap(), r.err.c_str());
        if (got) {
          if (r.status >= 200 && r.status < 300) {
            bool found = false;
            String t = httpJsonGetString(r.body, "text", &found);
            if (found) {
              t.trim();
              text = t;
              ok = true;
            } else {
              err = "STT response has no text";
            }
          } else {
            bool found = false;
            String m = httpJsonGetString(r.body, "message", &found);
            if (!found || m.length() == 0) {
              m = r.body;
              m.replace("\r", " ");
              m.replace("\n", " ");
              m.trim();
              if (m.length() > 140) m = m.substring(0, 140);
            }
            if (m.length() == 0) m = "error";
            err = String("STT HTTP ") + r.status + ": " + m;
          }
        } else {
          err = r.err.length() ? r.err : String("STT request failed");
        }
      } else {
        err = "STT upload failed";
      }
    } else {
      err = "STT connection lost";
    }
    _closeHttp();
    _viaWifi = false;
    _active = false;
    _level = 0;
    voiceStopMic(_micReady);
    if (ok) {
      Serial.printf("[voice] transcript (%u bytes): %s\n", (unsigned)text.length(), text.c_str());
      return true;
    }
    lastError = err;
    Serial.printf("[voice] STT failed: %s\n", err.c_str());
    return false;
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
  if (_active && !_mock) {
    if (_viaWifi || _http) {
      _closeHttp();
      _viaWifi = false;
    } else {
      Serial.printf("\n<<STTCANCEL %lu\n", (unsigned long)_id);
    }
  }
  Serial.printf("[voice] cancel samples=%lu bytes=%lu\n", (unsigned long)_samples, (unsigned long)_bytes);
  voiceStopMic(_micReady);
  _active = false;
  _level = 0;
}
