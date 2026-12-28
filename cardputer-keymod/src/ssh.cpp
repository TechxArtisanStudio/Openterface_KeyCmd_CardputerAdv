#include "ssh.h"

#include <errno.h>
#include <libssh2.h>
#include <string.h>

#include "keymod.h"

SshClient SSH;
static bool lsh2Inited = false;

// ---------------------------------------------------------------------------
// libssh2 transport callbacks -> KeyMod BLE-Eth tunnel
// ---------------------------------------------------------------------------

static ssize_t sshRecvCb(libssh2_socket_t, void *buffer, size_t length, int, void **) {
  if (!KM.tunnelOpen() && KM.tunnelClosed()) return 0;  // EOF
  size_t n = KM.tunnelRead((uint8_t *)buffer, length);
  if (n > 0) return (ssize_t)n;
  if (KM.tunnelClosed()) return 0;
  if (!KM.tunnelOpen()) return -EIO;
  return -EAGAIN;  // would block: libssh2 retries on the next loop()
}

static ssize_t sshSendCb(libssh2_socket_t, const void *buffer, size_t length, int, void **) {
  if (!KM.tunnelOpen()) {
    Serial.printf("[ssh] tx: tunnel closed, drop %u\n", (unsigned)length);
    return -EIO;
  }
  if (!KM.tunnelSend((const uint8_t *)buffer, length)) {
    Serial.printf("[ssh] tx: tunnelSend failed len=%u\n", (unsigned)length);
    return -EIO;
  }
  return (ssize_t)length;
}

static void captureErr(char *dst, size_t dstLen, LIBSSH2_SESSION *s, const char *fallback) {
  char *msg = nullptr;
  int len = 0;
  if (s) {
    libssh2_session_last_error(s, &msg, &len, 0);
    if (msg && len > 0) {
      snprintf(dst, dstLen, "%.*s", len > (int)dstLen - 1 ? (int)dstLen - 1 : len, msg);
      return;
    }
  }
  snprintf(dst, dstLen, "%s", fallback);
}

// ---------------------------------------------------------------------------
// SshClient
// ---------------------------------------------------------------------------

void SshClient::resetStatus() {
  _err[0] = 0;
  if (_state == Error || _state == Unsupported || _state == Closed) _state = Idle;
}

const char *SshClient::stateText() const {
  switch (_state) {
    case Idle: return "Idle";
    case Connecting: return "Tunnel connect";
    case Handshake: return "SSH handshake";
    case Auth: return "Authenticating";
    case Opening: return "Opening shell";
    case Connected: return "Connected";
    case Closed: return "Closed";
    case Unsupported: return "No BLE-Eth";
    case Error: return "Error";
  }
  return "?";
}

void SshClient::setState(State s) {
  _state = s;
  _t0 = millis();
  Serial.printf("[ssh] state=%s\n", stateText());
  if (onState) onState();
}

void SshClient::cleanup() {
  LIBSSH2_SESSION *s = (LIBSSH2_SESSION *)_sess;
  LIBSSH2_CHANNEL *c = (LIBSSH2_CHANNEL *)_chan;
  if (c) {
    // non-blocking mode: close/free may answer EAGAIN until the packet went
    // out; retry briefly so the channel memory is really released.
    for (int i = 0; i < 50 && libssh2_channel_close(c) == LIBSSH2_ERROR_EAGAIN; i++) delay(2);
    for (int i = 0; i < 50 && libssh2_channel_free(c) == LIBSSH2_ERROR_EAGAIN; i++) delay(2);
    _chan = nullptr;
  }
  if (s) {
    for (int i = 0; i < 50 && libssh2_session_disconnect(s, "bye") == LIBSSH2_ERROR_EAGAIN; i++) delay(2);
    for (int i = 0; i < 50 && libssh2_session_free(s) == LIBSSH2_ERROR_EAGAIN; i++) delay(2);
    _sess = nullptr;
  }
  _openStep = 0;
  _txHead = _txTail = 0;
}

void SshClient::fail(const char *msg, State st) {
  snprintf(_err, sizeof(_err), "%s", msg ? msg : "unknown error");
  cleanup();
  if (KM.tunnelOpen()) {
    KM.tunnelDisconnect(KM.tunnelConnId());
  }
  State keep = st;
  setState(keep);
  Serial.printf("[ssh] FAIL(%s): %s\n", stateText(), _err);
}

void SshClient::begin(const uint8_t ip[4], uint16_t port, const String &user, const String &pass) {
  if (active() || _sess) close(false);
  _err[0] = 0;
  _hostKey[0] = 0;
  _unsupported = false;
  _rxTotal = _txTotal = 0;
  memcpy(_ip, ip, 4);
  _port = port;
  _user = user;
  _pass = pass;
  _txHead = _txTail = 0;
  _openStep = 0;

  if (!KM.isReady()) {
    fail("KeyMod not connected");
    return;
  }
  setState(Connecting);
  bool ok = KM.tunnelConnect(_ip, _port);
  Serial.printf("[ssh] tunnel connect %u.%u.%u.%u:%u -> %d\n", _ip[0], _ip[1], _ip[2], _ip[3], _port,
                ok ? 1 : 0);
  if (!ok) {
    fail("BLE write failed");
  }
}

void SshClient::close(bool notify) {
  cleanup();
  if (notify && KM.tunnelOpen()) KM.tunnelDisconnect(KM.tunnelConnId());
  _state = Idle;
  if (onState) onState();
}

void SshClient::write(const uint8_t *data, size_t len) {
  for (size_t i = 0; i < len; i++) {
    size_t next = (_txHead + 1) % TXQ;
    if (next == _txTail) break;  // drop on overflow
    _txq[_txHead] = data[i];
    _txHead = next;
  }
}

void SshClient::selfTest() {
  int rc = 0;
  if (!lsh2Inited) {
    rc = libssh2_init(0);
    lsh2Inited = true;
  }
  LIBSSH2_SESSION *s = libssh2_session_init();
  if (!s) {
    Serial.printf("[ssh] selftest FAILED (init=%d, session alloc)\n", rc);
    return;
  }
  struct {
    int m;
    const char *name;
  } kinds[] = {{LIBSSH2_METHOD_KEX, "kex"},       {LIBSSH2_METHOD_HOSTKEY, "hostkey"},
               {LIBSSH2_METHOD_CRYPT_CS, "crypt"}, {LIBSSH2_METHOD_MAC_CS, "mac"}};
  for (auto &k : kinds) {
    const char **algs = nullptr;
    int n = libssh2_session_supported_algs(s, k.m, &algs);
    Serial.printf("[ssh] %s(%d):", k.name, n);
    for (int i = 0; i < n && i < 8; i++) Serial.printf(" %s", algs[i]);
    Serial.println();
    if (algs) libssh2_free(s, algs);
  }
  libssh2_session_free(s);
  Serial.printf("[ssh] selftest ok init=%d\n", rc);
}

void SshClient::startSsh() {
  if (!lsh2Inited) {
    int rc = libssh2_init(0);
    lsh2Inited = true;
    Serial.printf("[ssh] libssh2_init=%d\n", rc);
  }
  uint32_t heapFree = ESP.getFreeHeap();
  uint32_t heapMax = ESP.getMaxAllocHeap();
  LIBSSH2_SESSION *s = libssh2_session_init();
  if (!s) {
    Serial.printf("[ssh] session_init failed: free=%u maxblock=%u (need ~36k contiguous)\n",
                  (unsigned)heapFree, (unsigned)heapMax);
    fail("libssh2 session alloc failed");
    return;
  }
  Serial.printf("[ssh] session_init ok: free=%u maxblock=%u\n", (unsigned)heapFree, (unsigned)heapMax);
  _sess = s;
  libssh2_session_set_blocking(s, 0);
  libssh2_session_callback_set2(s, LIBSSH2_CALLBACK_SEND, (libssh2_cb_generic *)sshSendCb);
  libssh2_session_callback_set2(s, LIBSSH2_CALLBACK_RECV, (libssh2_cb_generic *)sshRecvCb);
  Serial.printf("[ssh] tunnel open id=%u st=0x%02X, starting handshake\n", KM.tunnelConnId(), KM.tunnelStatus());
  setState(Handshake);
}

void SshClient::stepHandshake() {
  LIBSSH2_SESSION *s = (LIBSSH2_SESSION *)sess();
  int rc = libssh2_session_handshake(s, 0);
  if (rc == LIBSSH2_ERROR_EAGAIN) {
    if (millis() - _t0 > 20000) fail("handshake timeout");
    return;
  }
  if (rc) {
    char buf[80];
    captureErr(buf, sizeof(buf), s, "handshake failed");
    Serial.printf("[ssh] handshake rc=%d errno=%d\n", rc, (int)libssh2_session_last_errno(s));
    char msg[96];
    snprintf(msg, sizeof(msg), "handshake: %s", buf);
    fail(msg);
    return;
  }
  const char *hk = libssh2_hostkey_hash(s, LIBSSH2_HOSTKEY_HASH_SHA256);
  if (hk) {
    int p = 0;
    for (int i = 0; i < 8 && p < (int)sizeof(_hostKey) - 3; i++)
      p += snprintf(_hostKey + p, sizeof(_hostKey) - p, "%02x", (uint8_t)hk[i]);
    _hostKey[p] = 0;
  }
  Serial.printf("[ssh] handshake ok hostkey_sha256=%s\n", _hostKey);
  setState(Auth);
}

void SshClient::stepAuth() {
  LIBSSH2_SESSION *s = (LIBSSH2_SESSION *)sess();
  int rc = libssh2_userauth_password(s, _user.c_str(), _pass.c_str());
  if (rc == LIBSSH2_ERROR_EAGAIN) {
    if (millis() - _t0 > 15000) fail("auth timeout");
    return;
  }
  if (rc) {
    char buf[72];
    captureErr(buf, sizeof(buf), s, "authentication failed");
    // libssh2 puts a verbose "Authentication failed..." list here; keep it short
    char msg[96];
    snprintf(msg, sizeof(msg), "auth: %.60s", buf);
    fail(msg);
    return;
  }
  Serial.printf("[ssh] authenticated user=%s\n", _user.c_str());
  setState(Opening);
}

void SshClient::stepOpen() {
  LIBSSH2_SESSION *s = (LIBSSH2_SESSION *)sess();
  if (_openStep == 0) {
    // 16 kB libssh2 packet buffers -> advertise an 8 kB channel max packet so
  // OpenSSH splits channel data to fit the smaller receive buffer.
  LIBSSH2_CHANNEL *c = libssh2_channel_open_ex(s, "session", sizeof("session") - 1,
                                               LIBSSH2_CHANNEL_WINDOW_DEFAULT, 8192, NULL, 0);
    if (!c) {
      char *msg = nullptr;
      int len = 0;
      int rc = libssh2_session_last_error(s, &msg, &len, 0);
      if (rc == LIBSSH2_ERROR_EAGAIN) {
        if (millis() - _t0 > 10000) fail("channel open timeout");
        return;
      }
      fail("channel open failed");
      return;
    }
    _chan = c;
    _openStep = 1;
  }
  LIBSSH2_CHANNEL *c = (LIBSSH2_CHANNEL *)_chan;
  if (_openStep == 1) {
    int rc = libssh2_channel_request_pty_ex(c, "xterm", 5, nullptr, 0, 40, 15, 0, 0);
    if (rc == LIBSSH2_ERROR_EAGAIN) {
      if (millis() - _t0 > 10000) fail("pty timeout");
      return;
    }
    if (rc) {
      fail("pty request failed");
      return;
    }
    _openStep = 2;
  }
  if (_openStep == 2) {
    int rc = libssh2_channel_shell(c);
    if (rc == LIBSSH2_ERROR_EAGAIN) {
      if (millis() - _t0 > 10000) fail("shell timeout");
      return;
    }
    if (rc) {
      fail("shell request failed");
      return;
    }
    _openStep = 3;
    Serial.println("[ssh] shell open");
    setState(Connected);
    if (onState) onState();
  }
}

void SshClient::pumpConnected() {
  LIBSSH2_SESSION *s = (LIBSSH2_SESSION *)sess();
  LIBSSH2_CHANNEL *c = (LIBSSH2_CHANNEL *)chan();

  if (KM.tunnelClosed()) {
    snprintf(_err, sizeof(_err), "tunnel closed by KeyMod");
    cleanup();
    setState(Closed);
    return;
  }

  // transmit queued input
  while (_txHead != _txTail) {
    size_t chunk = (_txHead > _txTail) ? (_txHead - _txTail) : (TXQ - _txTail);
    ssize_t n = libssh2_channel_write(c, (const char *)(_txq + _txTail), chunk);
    if (n > 0) {
      _txTail = (_txTail + (size_t)n) % TXQ;
      _txTotal += (uint32_t)n;
      continue;
    }
    if (n == LIBSSH2_ERROR_EAGAIN) break;
    fail("channel write failed");
    return;
  }

  // receive output (bounded per loop to keep UI responsive)
  char buf[160];
  for (int i = 0; i < 4; i++) {
    ssize_t n = libssh2_channel_read(c, buf, sizeof(buf));
    if (n > 0) {
      _rxTotal += (uint32_t)n;
      if (onData) onData((const uint8_t *)buf, (size_t)n);
      continue;
    }
    if (n == LIBSSH2_ERROR_EAGAIN) break;
    if (n == 0) {
      if (libssh2_channel_eof(c)) {
        int es = libssh2_channel_get_exit_status(c);
        snprintf(_err, sizeof(_err), "remote closed (exit %d)", es);
        cleanup();
        if (KM.tunnelOpen()) KM.tunnelDisconnect(KM.tunnelConnId());
        setState(Closed);
        return;
      }
      break;
    }
    // other errors
    char ebuf[64];
    captureErr(ebuf, sizeof(ebuf), s, "channel read error");
    char msg[96];
    snprintf(msg, sizeof(msg), "read: %.60s", ebuf);
    fail(msg);
    return;
  }
}

void SshClient::loop() {
  switch (_state) {
    case Idle:
    case Closed:
    case Error:
    case Unsupported:
      return;
    case Connecting: {
      if (KM.tunnelUnsupported()) {
        _unsupported = true;
        fail("KeyMod firmware has no BLE-Eth tunnel (reply 0xD0)", Unsupported);
        return;
      }
      if (KM.tunnelOpen()) {
        startSsh();
        return;
      }
      if (KM.tunnelClosed()) {
        fail("tunnel refused / closed");
        return;
      }
      if (!KM.tunnelPending() && KM.tunnelStatus() != 0xFF && !KM.tunnelOpen()) {
        char m[48];
        snprintf(m, sizeof(m), "tunnel refused (status 0x%02X)", KM.tunnelStatus());
        fail(m);
        return;
      }
      if (millis() - _t0 > 8000) fail("tunnel connect timeout");
      return;
    }
    case Handshake:
      stepHandshake();
      return;
    case Auth:
      stepAuth();
      return;
    case Opening:
      stepOpen();
      return;
    case Connected:
      pumpConnected();
      return;
  }
}
