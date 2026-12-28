// SSH client over the KeyMod BLE-Eth tunnel (libssh2, mbedTLS crypto backend,
// custom send/recv transport callbacks). Non-blocking state machine driven
// from loop().
#pragma once

#include <Arduino.h>
#include <functional>

class SshClient {
 public:
  enum State : uint8_t { Idle, Connecting, Handshake, Auth, Opening, Connected, Closed, Unsupported, Error };

  void selfTest();
  void begin(const uint8_t ip[4], uint16_t port, const String &user, const String &pass);
  void loop();
  void write(const uint8_t *data, size_t len);
  void close(bool notify = true);
  void resetStatus();

  State state() const { return _state; }
  bool active() const {
    return _state == Connecting || _state == Handshake || _state == Auth || _state == Opening ||
           _state == Connected;
  }
  const char *stateText() const;
  const char *lastError() const { return _err; }
  const char *hostKey() const { return _hostKey; }
  uint32_t rxTotal() const { return _rxTotal; }
  uint32_t txTotal() const { return _txTotal; }
  bool tunnelUnsupported() const { return _unsupported; }

  std::function<void(const uint8_t *, size_t)> onData;
  std::function<void()> onState;

 private:
  void *sess() const { return _sess; }
  void *chan() const { return _chan; }
  void startSsh();
  void stepHandshake();
  void stepAuth();
  void stepOpen();
  void pumpConnected();
  void fail(const char *msg, State st = Error);
  void cleanup();
  void setState(State s);

  State _state = Idle;
  char _err[96] = "";
  char _hostKey[48] = "";
  void *_sess = nullptr;
  void *_chan = nullptr;
  uint8_t _openStep = 0;
  uint8_t _ip[4] = {192, 168, 20, 2};
  uint16_t _port = 22;
  String _user, _pass;
  uint32_t _t0 = 0;
  uint32_t _rxTotal = 0, _txTotal = 0;
  bool _unsupported = false;

  // tx ring (bytes waiting to be written to the SSH channel)
  static constexpr size_t TXQ = 512;
  uint8_t _txq[TXQ];
  size_t _txHead = 0, _txTail = 0;
};

extern SshClient SSH;
