#include "keymod.h"

#include <Preferences.h>
#include <host/ble_gap.h>

KeyModClient KM;

static const uint16_t UUID_SVC = 0xFFF0;
static const uint16_t UUID_RX = 0xFFF2;  // host -> KeyMod (write)
static const uint16_t UUID_TX = 0xFFF1;  // KeyMod -> host (notify)

// ---------------------------------------------------------------------------
// lifecycle
// ---------------------------------------------------------------------------

bool KeyModClient::begin() {
  loadLast();

  BTStatus st = BLE.begin("KeyCmd");
  if (!st) {
    snprintf(_err, sizeof(_err), "BLE init failed (%d)", (int)st);
    return false;
  }

  auto sec = BLE.getSecurity();
  // KeyMod is Display-Only + legacy pairing with a preset 6-digit passkey:
  // we are the keyboard side and supply the passkey.
  sec.setIOCapability(BLEIOCapability::KeyboardOnly);
  sec.setAuthenticationMode(true /*bond*/, true /*mitm*/, false /*SC*/);
  sec.setStaticPassKey(_pin);
  sec.onAuthenticationComplete([this](const BLEConnInfo &, bool ok) {
    _authOk = ok;
    _authDone = true;
    Serial.printf("[km] auth complete ok=%d\n", ok ? 1 : 0);
  });

  _scan = BLE.getScan();
  _scan.setActiveScan(true);
  _scan.setFilterDuplicates(false);
  _scan.onResult([this](const BLEAdvertisedDevice &dev) {
    String nm = dev.getName();
    bool svc = false;
    if (dev.isAdvertisingService(BLEUUID(UUID_SVC))) svc = true;
    if (!svc) {
      for (size_t i = 0; i < dev.getServiceUUIDCount(); i++) {
        if (dev.getServiceUUID(i) == BLEUUID(UUID_SVC)) {
          svc = true;
          break;
        }
      }
    }
    bool km = svc || nm.indexOf("KeyMod") >= 0 || nm.indexOf("keymod") >= 0;
    if (!km) return;

    BTAddress a = dev.getAddress();
    int8_t rssi = dev.getRSSI();
    char nb[24];
    size_t nl = nm.length();
    if (nl > 23) nl = 23;
    memcpy(nb, nm.c_str(), nl);
    nb[nl] = 0;

    portENTER_CRITICAL(&_mux);
    int idx = -1;
    for (uint8_t i = 0; i < _foundN; i++) {
      if (_found[i].addr == a) {
        idx = i;
        break;
      }
    }
    bool added = false;
    bool namedNew = false;
    if (idx < 0 && _foundN < 16) {
      idx = _foundN++;
      _found[idx].addr = a;
      _found[idx].name[0] = 0;
      added = true;
    }
    if (idx >= 0) {
      if (nb[0] && strncmp(_found[idx].name, nb, sizeof(_found[idx].name) - 1) != 0) {
        memset(_found[idx].name, 0, sizeof(_found[idx].name));
        memcpy(_found[idx].name, nb, nl);
        namedNew = true;
      }
      _found[idx].rssi = rssi;
      _found[idx].hasService = svc;
      _found[idx].isKeyMod = km;
    }
    portEXIT_CRITICAL(&_mux);
    _devVersion++;
    if (added || namedNew) {
      Serial.printf("[scan] %s %s rssi=%d svc=%d%s\n", a.toString().c_str(), nb, (int)rssi, svc ? 1 : 0,
                    added ? " (new)" : "");
    }
  });

  return true;
}

void KeyModClient::startScan(uint32_t durationMs) {
  if (_state == Connecting || _state == Bonding || _state == Discovering || _state == Ready) return;
  _state = Scanning;
  _err[0] = 0;
  _scanDuration = durationMs;
  _scanStart = millis();
  _scanning = true;
  BTStatus sc = _scan.start(durationMs, false);
  Serial.printf("[scan] start %lums -> %d\n", (unsigned long)durationMs, (int)sc);
  if (!sc) {
    _scanning = false;
  }
}

void KeyModClient::stopScan() {
  if (_state == Scanning) _scan.stop();
  _scan.clearResults();  // BLEScan only clears on next start(); drop cached advertisers now
  _scanning = false;
  if (_state == Scanning) _state = Idle;
}

void KeyModClient::clearDevices() {
  portENTER_CRITICAL(&_mux);
  _foundN = 0;
  portEXIT_CRITICAL(&_mux);
  _devVersion++;
}

std::vector<KmDevice> KeyModClient::devices() {
  std::vector<KmDevice> out;
  portENTER_CRITICAL(&_mux);
  for (uint8_t i = 0; i < _foundN; i++) out.push_back(_found[i]);
  portEXIT_CRITICAL(&_mux);
  // strongest signal first, so index 0 is the nearest KeyMod
  for (size_t i = 1; i < out.size(); i++) {
    KmDevice d = out[i];
    size_t j = i;
    while (j > 0 && out[j - 1].rssi < d.rssi) {
      out[j] = out[j - 1];
      j--;
    }
    out[j] = d;
  }
  return out;
}

const char *KeyModClient::stateText() const {
  switch (_state) {
    case Idle: return "idle";
    case Scanning: return _scanning ? "scanning" : "scan done";
    case Connecting: return "connecting";
    case Bonding: return "pairing";
    case Discovering: return "discovering";
    case Ready: return "ready";
  }
  return "?";
}

void KeyModClient::fail(const char *why) {
  snprintf(_err, sizeof(_err), "%s", why);
  _state = Idle;
  _tx = BLERemoteCharacteristic();
  _rx = BLERemoteCharacteristic();
}

void KeyModClient::disconnect() {
  bool wasReady = (_state == Ready);
  if (_client.isConnected()) _client.disconnect();
  _state = Idle;
  _tx = BLERemoteCharacteristic();
  _rx = BLERemoteCharacteristic();
  _scanning = false;
  if (wasReady && onLost) onLost();
}

void KeyModClient::forgetAllBonds() {
  auto sec = BLE.getSecurity();
  sec.deleteAllBonds();
}

void KeyModClient::connectTo(const BTAddress &addr) {
  if (_state == Connecting || _state == Bonding || _state == Discovering) return;
  if (_state == Ready) disconnect();
  if (_state == Scanning) {
    _scan.stop();
    _scan.clearResults();  // free scan-result heap (keeps boot heap deterministic)
    _scanning = false;
  }
  _target = addr;
  _pinAltTried = false;
  _phase = 0;
  _err[0] = 0;
  _linkDown = false;
  _state = Connecting;
}

void KeyModClient::loop() {
  uint32_t now = millis();

  if (_state == Scanning) {
    if (_scanning && now - _scanStart >= _scanDuration) {
      _scan.stop();
      _scan.clearResults();  // free scan-result heap (keeps boot heap deterministic)
      _scanning = false;
    }
    return;
  }

  if (_state == Connecting) {
    if (_retryAt && (int32_t)(now - _retryAt) < 0) return;
    _retryAt = 0;
    _client = BLE.createClient();
    _linkDown = false;
    _client.onDisconnect([this](BLEClient &, const BLEConnInfo &, uint8_t) { _linkDown = true; });
    Serial.printf("[km] connecting to %s\n", _target.toString().c_str());
    BTStatus st = _client.connect(_target, 8000);
    Serial.printf("[km] connect -> %d\n", (int)st);
    if (!st) {
      fail("connect failed");
      return;
    }
    _client.setMTU(247);
    _authDone = false;
    _authOk = false;
    _phaseAt = now;
    _state = Bonding;
    _secStarted = false;
    _connHandle = BLE.getConnHandle(_target);
    return;
  }

  if (_state == Bonding) {
    if (!_secStarted) {
      // Give the KeyMod time to send its Slave Security Request first: a
      // central-initiated LL_ENC_REQ that collides with it leaves the bench
      // peripheral unresponsive until the 15 s timeout.
      if (now - _phaseAt < KMD_SEC_DELAY) return;
      _secStarted = true;
      BTStatus s2 = _client.secureConnection();
      Serial.printf("[km] secureConnection -> %d\n", (int)s2);
      if (!s2) {
        _client.disconnect();
        fail("security start failed");
      }
      return;
    }
    if (!_authDone) {
      // Bonded reconnect: the controller encrypts the link with the stored
      // LTK, but NimBLE updates sec_state without raising ENC_CHANGE when no
      // SM procedure tracks that path (authenticated/bonded stay 0), so treat
      // an encrypted link as a successful restore.
      struct ble_gap_conn_desc d = {};
      if (ble_gap_conn_find(_connHandle, &d) == 0 && d.sec_state.encrypted) {
        _authOk = true;
        _authDone = true;
      }
    }
    if (_authDone) {
      Serial.printf("[km] bonding done ok=%d\n", _authOk ? 1 : 0);
      if (!_authOk) {
        _client.disconnect();
        if (!_pinAltTried) {
          // KeyMod firmware uses either 000000 (legacy) or 666666 as the fixed
          // display-only passkey: retry once with the other value, then persist.
          _pinAltTried = true;
          _pin = (_pin == PIN) ? PIN_NEW : PIN;
          BLE.getSecurity().setStaticPassKey(_pin);
          Preferences pr;
          if (pr.begin("kmcomp", false)) {
            pr.putUInt("pin", _pin);
            pr.end();
          }
          Serial.printf("[km] auth failed, retry with pin %06lu\n", (unsigned long)_pin);
          _authDone = false;
          _authOk = false;
          _phase = 0;
          _retryAt = millis() + 600;
          _state = Connecting;
          return;
        }
        fail("pairing failed (wrong passkey)");
        return;
      }
      _state = Discovering;
      return;
    }
    if (now - _phaseAt > 15000) {
      Serial.println("[km] security timeout");
      _client.disconnect();
      fail("pairing timeout");
    }
    return;
  }

  if (_state == Discovering) {
    auto svc = _client.getService(BLEUUID(UUID_SVC));
    if (!svc) {
      _client.disconnect();
      fail("service FFF0 not found");
      return;
    }
    _tx = svc.getCharacteristic(BLEUUID(UUID_RX));
    if (!_tx) {
      _client.disconnect();
      fail("char FFF2 not found");
      return;
    }
    _rx = svc.getCharacteristic(BLEUUID(UUID_TX));
    if (!_rx) {
      _client.disconnect();
      fail("char FFF1 not found");
      return;
    }
    _writeNoRsp = _tx.canWriteNoResponse();
    BTStatus s3 = _rx.subscribe(BLESubscription::Notify,
                                [this](BLERemoteCharacteristic &, const uint8_t *d, size_t n, BLESubscription) {
                                  onNotify(d, n);
                                });
    if (!s3) {
      _client.disconnect();
      fail("subscribe FFF1 failed");
      return;
    }
    _rxLen = 0;
    _rssi = _client.getRSSI();
    _mtu = _client.getMTU();
    _lastRssiAt = now;
    _state = Ready;
    Serial.printf("[km] discovered tx=%d rx=%d\n", (int)(bool)_tx, (int)(bool)_rx);
    if (!_hasLast || !(_lastAddr == _target)) {
      saveLast(_target, "");
    } else {
      _lastAddr = _target;
    }
    if (onReady) onReady();
    return;
  }

  if (_state == Ready) {
    if (_linkDown || !_client.isConnected()) {
      _linkDown = false;
      _state = Idle;
      Serial.println("[km] link down");
      _tx = BLERemoteCharacteristic();
      _rx = BLERemoteCharacteristic();
      if (onLost) onLost();
      return;
    }
    if (now - _lastRssiAt > 2000) {
      _lastRssiAt = now;
      int8_t r = _client.getRSSI();
      if (r != -128) _rssi = r;
    }
  }
}

// ---------------------------------------------------------------------------
// persistence
// ---------------------------------------------------------------------------

void KeyModClient::saveLast(const BTAddress &addr, const char *name) {
  _lastAddr = addr;
  _hasLast = true;
  Preferences p;
  if (!p.begin("kmcomp", false)) return;
  uint8_t b[6];
  memcpy(b, addr.data(), 6);
  p.putBytes("addr", b, 6);
  p.putUChar("atype", (uint8_t)addr.type());
  p.putString("aname", name ? name : "");
  p.end();
}

void KeyModClient::loadLast() {
  Preferences p;
  if (!p.begin("kmcomp", true)) return;
  uint8_t b[6];
  _pin = p.getUInt("pin", PIN);
  if (p.getBytesLength("addr") == 6) {
    p.getBytes("addr", b, 6);
    uint8_t t = p.getUChar("atype", 0);
    _lastAddr = BTAddress(b, (BTAddress::Type)(t & 0x03));
    _hasLast = true;
  }
  p.end();
}

// ---------------------------------------------------------------------------
// rx path
// ---------------------------------------------------------------------------

void KeyModClient::onNotify(const uint8_t *data, size_t len) {
  if (!data || len == 0) return;
  if (rawLog) {
    char hx[96 * 3 + 1];
    int hp = 0;
    for (size_t i = 0; i < len && i < 96; i++) hp += snprintf(hx + hp, sizeof(hx) - hp, "%02X ", data[i]);
    hx[hp] = 0;
    Serial.printf("[raw] len=%u %s\n", (unsigned)len, hx);
  }
  if (_rxLen + len > sizeof(_rxBuf)) {
    _rxLen = 0;
    if (len > sizeof(_rxBuf)) len = sizeof(_rxBuf);
  }
  memcpy(_rxBuf + _rxLen, data, len);
  _rxLen += len;

  while (_rxLen >= 2) {
    if (_rxBuf[0] != 0x57 || _rxBuf[1] != 0xAB) {
      memmove(_rxBuf, _rxBuf + 1, _rxLen - 1);
      _rxLen--;
      continue;
    }
    if (_rxLen < 5) break;
    uint8_t plen = _rxBuf[4];
    size_t total = 6u + plen;
    if (_rxLen < total) break;
    uint8_t sum = 0;
    for (size_t i = 0; i < 5u + plen; i++) sum += _rxBuf[i];
    if (sum == _rxBuf[5 + plen]) {
      if (_rxBuf[3] == 0xD0) {
        // error frame (CH9329/legacy "unknown or unsupported command"):
        // [status,...] in the payload; remember it and show it verbatim.
        uint8_t el = plen > sizeof(lastErrPayload) ? (uint8_t)sizeof(lastErrPayload) : plen;
        if (el) memcpy(lastErrPayload, _rxBuf + 5, el);
        lastErrLen = el;
        lastErrCmd = _rxBuf[3];
        lastErrAt = millis();
        if (_tunPending) {
          // the firmware answered our tunnel command with "unsupported"
          _tunPending = false;
          _tunUnsupported = true;
          _tunVersion++;
          Serial.println("[tun] unsupported by KeyMod firmware");
        }
        char hx[16 * 3 + 1];
        int hp = 0;
        for (uint8_t i = 0; i < el; i++) hp += snprintf(hx + hp, sizeof(hx) - hp, "%02X ", lastErrPayload[i]);
        hx[hp] = 0;
        Serial.printf("[eth] err D0 len=%u [%s]\n", plen, hx);
        probeVersion++;
      } else if (!handleTunnelFrame(_rxBuf[3], _rxBuf + 5, plen)) {
        pushFrame(_rxBuf[3], _rxBuf + 5, plen);
      }
    }
    memmove(_rxBuf, _rxBuf + total, _rxLen - total);
    _rxLen -= total;
  }
}

void KeyModClient::pushFrame(uint8_t cmd, const uint8_t *payload, uint8_t len) {
  if (len > sizeof(_q[0].data)) len = sizeof(_q[0].data);
  portENTER_CRITICAL(&_mux);
  uint8_t next = (uint8_t)((_qHead + 1) % 12);
  if (next != _qTail) {
    _q[_qHead].cmd = cmd;
    _q[_qHead].len = len;
    if (len && payload) memcpy(_q[_qHead].data, payload, len);
    _qHead = next;
  }
  portEXIT_CRITICAL(&_mux);
}

bool KeyModClient::popFrame(KmFrame &out) {
  bool ok = false;
  portENTER_CRITICAL(&_mux);
  if (_qTail != _qHead) {
    out = _q[_qTail];
    _qTail = (uint8_t)((_qTail + 1) % 12);
    ok = true;
  }
  portEXIT_CRITICAL(&_mux);
  return ok;
}

// ---------------------------------------------------------------------------
// tx path
// ---------------------------------------------------------------------------

bool KeyModClient::sendFrame(uint8_t cmd, const uint8_t *payload, uint8_t n) {
  return sendFrameOpt(cmd, payload, n, !_writeNoRsp);
}

// withRsp=true uses write-with-response (reliable, flow-controlled); tunnel
// data uses it so bursts of fragments are not dropped by the BLE stack.
bool KeyModClient::sendFrameOpt(uint8_t cmd, const uint8_t *payload, uint8_t n, bool withRsp) {
  if (_state != Ready) return false;
  if (6u + n > 255u) return false;
  uint8_t f[260];
  f[0] = 0x57;
  f[1] = 0xAB;
  f[2] = 0x00;
  f[3] = cmd;
  f[4] = n;
  if (n && payload) memcpy(f + 5, payload, n);
  uint8_t sum = 0;
  for (uint8_t i = 0; i < 5 + n; i++) sum += f[i];
  f[5 + n] = sum;
  BTStatus st = _tx.writeValue(f, 6 + n, withRsp);
  if (!st) {
    _frameErr++;
    return false;
  }
  return true;
}

bool KeyModClient::sendKeyReport(uint8_t mods, const uint8_t keys[6]) {
  uint8_t p[8] = {mods, 0, 0, 0, 0, 0, 0, 0};
  if (keys) memcpy(p + 2, keys, 6);
  return sendFrame(0x02, p, 8);
}

bool KeyModClient::sendMouse(uint8_t buttons, int8_t dx, int8_t dy, int8_t wheel) {
  uint8_t p[5] = {0x00, buttons, (uint8_t)dx, (uint8_t)dy, (uint8_t)wheel};
  return sendFrame(0x05, p, 5);
}

bool KeyModClient::sendMouseAbs(uint8_t buttons, uint16_t x, uint16_t y, int8_t wheel) {
  // Same payload layout as CH9329 CMD_SEND_MS_ABS_DATA: [report id 0x02,
  // buttons, xL, xH, yL, yH, wheel, 0x00]. KeyMod's Mouse_HandleAbsoluteData()
  // reads buttons=data[1], x=data[2..3], y=data[4..5], wheel=data[6].
  uint8_t p[8] = {0x02, (uint8_t)(buttons & 0x07), (uint8_t)(x & 0xFF), (uint8_t)(x >> 8),
                  (uint8_t)(y & 0xFF), (uint8_t)(y >> 8), (uint8_t)wheel, 0x00};
  return sendFrame(0x04, p, 8);
}

bool KeyModClient::sendMedia(uint8_t reportId, uint8_t b1, uint8_t b2, uint8_t b3) {
  uint8_t p[4] = {reportId, b1, b2, b3};
  uint8_t n = (reportId == 0x02) ? 4 : 2;
  return sendFrame(0x03, p, n);
}

// ---------------------------------------------------------------------------
// BLE-Eth tunnel: 0x10 CONNECT / 0x11 DATA / 0x12 DISCONNECT
// DATA payload: [flags, seq, conn_id, payload...] with FIRST 0x40, MORE 0x80,
// low nibble = total fragment count (single fragment = 0x41).
// ---------------------------------------------------------------------------

void KeyModClient::tunnelReset() {
  _tunOpen = false;
  _tunClosed = false;
  _tunPending = false;
  _tunUnsupported = false;
  _tunStatus = 0xFF;
  _tunConnId = 0xFF;
  _tunReasmLen = 0;
  portENTER_CRITICAL(&_mux);
  _tunRingHead = _tunRingTail = 0;
  portEXIT_CRITICAL(&_mux);
  _tunVersion++;
}

bool KeyModClient::tunnelConnect(const uint8_t ip[4], uint16_t port) {
  tunnelReset();
  uint8_t p[6] = {ip[0], ip[1], ip[2], ip[3], (uint8_t)(port >> 8), (uint8_t)(port & 0xFF)};
  bool ok = sendFrameOpt(0x10, p, 6, true);
  _tunPending = ok;
  if (!ok) _tunUnsupported = false;
  return ok;
}

bool KeyModClient::tunnelDisconnect(uint8_t connId) { return sendFrameOpt(0x12, &connId, 1, true); }

bool KeyModClient::tunnelSend(const uint8_t *data, size_t len) {
  if (!_tunOpen || _tunConnId == 0xFF) return false;
  const size_t FRAG = 180;    // safe payload per BLE notification
  const size_t MSG_MAX = 1440;  // 8 fragments, under firmware reassembly buffer
  size_t off = 0;
  while (off < len) {
    size_t msgLen = len - off;
    if (msgLen > MSG_MAX) msgLen = MSG_MAX;
    size_t frags = (msgLen + FRAG - 1) / FRAG;
    if (frags == 0) frags = 1;
    if (frags > 15) frags = 15;
    for (size_t i = 0; i < frags; i++) {
      size_t chunk = msgLen - i * FRAG;
      if (chunk > FRAG) chunk = FRAG;
      uint8_t p[FRAG + 3];
      uint8_t flags = (uint8_t)(frags & 0x0F);
      if (i == 0) flags |= 0x40;             // FIRST
      if (i < frags - 1) flags |= 0x80;      // MORE
      p[0] = flags;
      p[1] = (uint8_t)i;
      p[2] = _tunConnId;
      memcpy(p + 3, data + off + i * FRAG, chunk);
      bool ok = sendFrameOpt(0x11, p, (uint8_t)(3 + chunk), true);
      if (!ok) return false;
      if (frags > 1) delay(4);
    }
    off += msgLen;
  }
  return true;
}

size_t KeyModClient::tunnelRead(uint8_t *buf, size_t max) {
  size_t n = 0;
  portENTER_CRITICAL(&_mux);
  while (n < max && _tunRingHead != _tunRingTail) {
    buf[n++] = _tunRing[_tunRingTail];
    _tunRingTail = (uint16_t)((_tunRingTail + 1) % sizeof(_tunRing));
  }
  portEXIT_CRITICAL(&_mux);
  return n;
}

bool KeyModClient::handleTunnelFrame(uint8_t cmd, const uint8_t *p, uint8_t len) {
  switch (cmd) {
    case 0x90:  // CONNECT response: [conn_id, status]
      if (len >= 2) {
        bool ok = (p[1] == 0x00 && p[0] != 0xFF);
        if (!ok) {
          // A late failure report from an older, abandoned connect attempt
          // (e.g. a SYN timeout on an unreachable target) must not clobber
          // an already established tunnel: only record it when it refers to
          // the connection we are waiting for / using.
          if (_tunOpen && _tunConnId != 0xFF && p[0] != _tunConnId) {
            Serial.printf("[tun] stale connect fail id=%u status=0x%02X (kept id=%u)\n", p[0], p[1], _tunConnId);
            return true;
          }
          _tunPending = false;
          _tunStatus = p[1];
          if (p[0] == _tunConnId) {
            _tunOpen = false;
            _tunClosed = true;
          }
          Serial.printf("[tun] connect failed id=%u status=0x%02X\n", p[0], p[1]);
          _tunVersion++;
          return true;
        }
        _tunPending = false;
        _tunConnId = p[0];
        _tunStatus = p[1];
        _tunOpen = true;
        _tunClosed = false;
        Serial.printf("[tun] connect resp id=%u status=0x%02X\n", p[0], p[1]);
        _tunVersion++;
      }
      return true;
    case 0x91: {  // ACK (len 1/4/5) or DATA_PUSH (fragment header)
      bool isAck = (len == 1) || (len <= 5 && (p[0] == 0x00 || (p[0] & 0xF0) == 0xE0));
      if (isAck) {
        _tunAckCount++;
        if (rawLog && len >= 4) {
          Serial.printf("[tun] ack st=0x%02X id=%u seq=%u exp=%u\n", p[0], p[1], p[2], p[3]);
        }
        return true;
      }
      if (len < 4) return true;
      uint8_t flags = p[0];
      uint8_t seq = p[1];
      uint8_t cid = p[2];
      const uint8_t *frag = p + 3;
      size_t flen = (size_t)len - 3;
      portENTER_CRITICAL(&_mux);
      if ((flags & 0x40) || seq == 0) _tunReasmLen = 0;
      if (_tunReasmLen + flen > sizeof(_tunReasm)) {
        _tunReasmLen = 0;
      } else {
        memcpy(_tunReasm + _tunReasmLen, frag, flen);
        _tunReasmLen += flen;
      }
      if (!(flags & 0x80)) {
        // last fragment: publish the reassembled message to the ring buffer
        for (uint16_t i = 0; i < _tunReasmLen; i++) {
          uint16_t next = (uint16_t)((_tunRingHead + 1) % sizeof(_tunRing));
          if (next == _tunRingTail) break;  // drop on overflow
          _tunRing[_tunRingHead] = _tunReasm[i];
          _tunRingHead = next;
        }
        _tunRxTotal += _tunReasmLen;
        _tunReasmLen = 0;
        (void)cid;
      }
      portEXIT_CRITICAL(&_mux);
      _tunVersion++;
      return true;
    }
    case 0x92:  // DISCONNECT response
      if (len >= 2) {
        _tunPending = false;
        Serial.printf("[tun] disconnect resp id=%u status=0x%02X\n", p[0], p[1]);
        _tunOpen = false;
        _tunVersion++;
      }
      return true;
    case 0xD2:  // CONN_CLOSED push [conn_id]
      if (len >= 1) {
        Serial.printf("[tun] remote closed id=%u\n", p[0]);
        _tunOpen = false;
        _tunClosed = true;
        _tunVersion++;
      }
      return true;
    case 0x9F: {  // BLE-Eth INFO response [ver, maxconn, maxfrag_hi, maxfrag_lo, features, ...]
      uint8_t n = len > sizeof(ethInfo) ? (uint8_t)sizeof(ethInfo) : len;
      memcpy(ethInfo, p, n);
      ethInfoLen = n;
      ethInfoAt = millis();
      probeVersion++;
      if (n >= 5) {
        uint16_t mf = (uint16_t)((p[2] << 8) | p[3]);
        Serial.printf("[eth] info ver=%u maxconn=%u maxfrag=%u features=0x%02X\n", p[0], p[1], mf, p[4]);
      } else {
        Serial.printf("[eth] info short len=%u\n", len);
      }
      return true;
    }
    case 0x9E: {  // PING echoed back
      uint8_t n = len > sizeof(pong) ? (uint8_t)sizeof(pong) : len;
      memcpy(pong, p, n);
      pongLen = n;
      pongAt = millis();
      probeVersion++;
      Serial.printf("[eth] pong len=%u\n", len);
      return true;
    }
    case 0xB0: {  // CH9329 0x30 work-mode response
      uint8_t n = len > sizeof(workMode) ? (uint8_t)sizeof(workMode) : len;
      memcpy(workMode, p, n);
      workModeLen = n;
      workModeAt = millis();
      probeVersion++;
      if (n >= 5) {
        uint32_t cap = 0;
        if (n >= 11) {
          cap = (uint32_t)p[7] | ((uint32_t)p[8] << 8) | ((uint32_t)p[9] << 16) | ((uint32_t)p[10] << 24);
        }
        uint16_t fl = (n >= 7) ? (uint16_t)(p[5] | (p[6] << 8)) : 0;
        Serial.printf("[wm] status=%u compiled=%u active=%u stored=%u mflags=0x%02X flags=0x%04X cap=0x%08lX\n", p[0],
                      p[1], p[2], p[3], p[4], fl, (unsigned long)cap);
      } else {
        Serial.printf("[wm] short len=%u\n", len);
      }
      return true;
    }
    case 0xA0:  // SET_DEFAULT response [status]
      Serial.printf("[eth] set default status=0x%02X\n", len ? p[0] : 0xFF);
      return true;
    case 0xA1: {  // GET_DEFAULT response [ip4, port2, enabled]
      if (len >= 6) {
        memcpy(defaultTarget, p, 4);
        defaultPort = (uint16_t)((p[4] << 8) | p[5]);
        defaultEnabled = (len >= 7) ? p[6] : 0;
        defaultAt = millis();
        probeVersion++;
        Serial.printf("[eth] default %u.%u.%u.%u:%u enabled=%u\n", defaultTarget[0], defaultTarget[1],
                      defaultTarget[2], defaultTarget[3], defaultPort, defaultEnabled);
      }
      return true;
    }
    default:
      return false;
  }
}
