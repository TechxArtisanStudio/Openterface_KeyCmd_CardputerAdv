// KeyMod BLE client (GATT central) for Cardputer-Adv
//
// Wire protocol: CH9329-compatible frames over the FFF0 service
//   57 AB 00 <cmd> <len> <payload...> <sum8>
//   RX (host -> KeyMod): FFF2 write        TX (KeyMod -> host): FFF1 notify
//   Link must be encrypted: passkey 000000 (legacy) or 666666, legacy pairing + bonding.
#pragma once

#include <Arduino.h>
#include <BLE.h>
#include <functional>
#include <vector>

struct KmDevice {
  BTAddress addr;
  char name[24];
  int8_t rssi;
  bool hasService;
  bool isKeyMod;
};

struct KmFrame {
  uint8_t cmd;
  uint8_t len;
  uint8_t data[64];
};

class KeyModClient {
 public:
  enum State : uint8_t { Idle, Scanning, Connecting, Bonding, Discovering, Ready };
  static constexpr uint32_t PIN = 0;         // legacy firmware default "000000"
  static constexpr uint32_t PIN_NEW = 666666;  // newer firmware default

  bool begin();
  void loop();

  // --- scanning ---
  void startScan(uint32_t durationMs = 8000);
  void stopScan();
  void clearDevices();
  std::vector<KmDevice> devices();
  uint32_t devicesVersion() const { return _devVersion; }
  bool isScanning() const { return _scanning; }
  uint32_t scanAgeMs() const { return _scanning ? (millis() - _scanStart) : 0; }

  // --- connection ---
  void connectTo(const BTAddress &addr);
  void disconnect();
  void forgetAllBonds();

  State state() const { return _state; }
  const char *stateText() const;
  const char *lastError() const { return _err; }
  bool isReady() const { return _state == Ready; }
  bool hasLast() const { return _hasLast; }
  BTAddress lastAddr() const { return _lastAddr; }
  int8_t rssi() const { return _rssi; }
  uint16_t mtu() const { return _mtu; }
  bool writeNoRsp() const { return _writeNoRsp; }
  uint32_t pinNow() const { return _pin; }
  uint32_t errorCount() const { return _frameErr; }

  // --- protocol (frames to FFF2) ---
  bool sendFrame(uint8_t cmd, const uint8_t *payload, uint8_t n);
  bool sendKeyReport(uint8_t mods, const uint8_t keys[6]);
  bool sendMouse(uint8_t buttons, int8_t dx, int8_t dy, int8_t wheel);
  // CH9329 0x04 absolute mouse report; x/y in 0..4095 (KeyMod <<3 -> HID
  // 0..32767; 2048 = screen centre). Used for "centre pointer" via G0 x2.
  bool sendMouseAbs(uint8_t buttons, uint16_t x, uint16_t y, int8_t wheel);
  bool sendMedia(uint8_t reportId, uint8_t b1, uint8_t b2, uint8_t b3);
  bool queryInfo() { return sendFrame(0x01, nullptr, 0); }
  bool queryBonds() {
    uint8_t p[1] = {0x03};
    return sendFrame(0x22, p, 1);
  }
  bool queryEcmIp() {
    uint8_t p[1] = {0x00};  // GET_ECM_IP (0x23) sub_cmd 0x00 = all addresses
    return sendFrame(0x23, p, 1);
  }
  bool queryEcmLink() {
    uint8_t p[1] = {0x03};  // bridge link status -> 0xA3 [host_active, target_active]
    return sendFrame(0x23, p, 1);
  }
  bool netPing(const uint8_t ip[4], uint8_t count) {
    uint8_t p[5] = {ip[0], ip[1], ip[2], ip[3], count};
    return sendFrame(0x24, p, 5);
  }

  // --- diagnostic probes: BLE-Eth INFO/PING, CH9329 0x30 work mode ---
  bool bleEthInfo() { return sendFrame(0x1F, nullptr, 0); }
  bool bleEthPing() {
    const uint8_t p[4] = {'p', 'i', 'n', 'g'};
    return sendFrame(0x1E, p, 4);
  }
  bool queryWorkMode() {
    uint8_t p[1] = {0x00};
    return sendFrame(0x30, p, 1);
  }
  bool setWorkMode(uint8_t mode, uint16_t flags = 0) {
    uint8_t p[4] = {0x01, mode, (uint8_t)(flags & 0xFF), (uint8_t)(flags >> 8)};
    return sendFrame(0x30, p, 4);
  }
  bool clearWorkMode() {
    uint8_t p[1] = {0x02};
    return sendFrame(0x30, p, 1);
  }
  bool rebootKeyMod() {
    uint8_t p[1] = {0x03};
    return sendFrame(0x30, p, 1);
  }
  bool queryDefaultTarget() { return sendFrame(0x21, nullptr, 0); }

  // last probe replies (written from the BLE notify callback)
  uint8_t ethInfo[8] = {0};
  uint8_t ethInfoLen = 0;
  uint32_t ethInfoAt = 0;
  uint8_t pong[32] = {0};
  uint8_t pongLen = 0;
  uint32_t pongAt = 0;
  uint8_t workMode[12] = {0};
  uint8_t workModeLen = 0;
  uint32_t workModeAt = 0;
  uint8_t lastErrPayload[16] = {0};
  uint8_t lastErrLen = 0;
  uint8_t lastErrCmd = 0;
  uint32_t lastErrAt = 0;
  uint32_t probeVersion = 0;
  bool rawLog = false;  // bench: dump every raw BLE notification from FFF1
  // GET_DEFAULT (0x21) response: KeyMod's configured tunnel target
  uint8_t defaultTarget[4] = {0};
  uint16_t defaultPort = 0;
  uint8_t defaultEnabled = 0;
  uint32_t defaultAt = 0;

  // --- BLE-Eth tunnel (P1 SSH) ---
  bool tunnelConnect(const uint8_t ip[4], uint16_t port);
  bool tunnelSend(const uint8_t *data, size_t len);
  bool tunnelDisconnect(uint8_t connId);
  size_t tunnelRead(uint8_t *buf, size_t max);
  bool tunnelOpen() const { return _tunOpen; }
  bool tunnelClosed() const { return _tunClosed; }
  uint8_t tunnelStatus() const { return _tunStatus; }
  uint8_t tunnelConnId() const { return _tunConnId; }
  uint32_t tunnelVersion() const { return _tunVersion; }
  uint32_t tunnelAckCount() const { return _tunAckCount; }
  uint32_t tunnelRxTotal() const { return _tunRxTotal; }
  bool tunnelPending() const { return _tunPending; }
  bool tunnelUnsupported() const { return _tunUnsupported; }
  void tunnelReset();

  // --- received frames ---
  bool popFrame(KmFrame &out);

  std::function<void()> onReady;
  std::function<void()> onLost;

 private:
  void onNotify(const uint8_t *data, size_t len);
  bool handleTunnelFrame(uint8_t cmd, const uint8_t *p, uint8_t len);
  bool sendFrameOpt(uint8_t cmd, const uint8_t *payload, uint8_t n, bool withRsp);
  void pushFrame(uint8_t cmd, const uint8_t *payload, uint8_t len);
  void saveLast(const BTAddress &addr, const char *name);
  void loadLast();
  void fail(const char *why);

  State _state = Idle;
  char _err[40] = "";

  BLEScan _scan;
  BLEClient _client;
  BLERemoteCharacteristic _tx;  // FFF2 write
  BLERemoteCharacteristic _rx;  // FFF1 notify
  bool _writeNoRsp = false;
  uint16_t _mtu = 23;
  int8_t _rssi = -128;
  uint32_t _frameErr = 0;

  // scan
  bool _scanning = false;
  uint32_t _scanStart = 0;
  uint32_t _scanDuration = 0;
  bool _scanComplete = false;
  KmDevice _found[16];
  uint8_t _foundN = 0;
  volatile uint32_t _devVersion = 0;
  portMUX_TYPE _mux = portMUX_INITIALIZER_UNLOCKED;

  // connect state machine
  BTAddress _target;
  uint8_t _phase = 0;
  uint32_t _phaseAt = 0;
  volatile bool _authDone = false;
  volatile bool _authOk = false;
  uint32_t _pin = PIN;
  bool _pinAltTried = false;
  uint32_t _retryAt = 0;
  volatile bool _linkDown = false;
  bool _secStarted = false;
  uint16_t _connHandle = 0;
  // KeyMod sends a Slave Security Request ~400 ms after connect; starting security
  // before that races the peripheral's own request and stalls the link.
  static constexpr uint32_t KMD_SEC_DELAY = 700;  // ms after connect before initiating security
  uint32_t _lastRssiAt = 0;

  // BLE-Eth tunnel
  volatile bool _tunOpen = false;
  volatile bool _tunClosed = false;
  volatile uint8_t _tunStatus = 0xFF;
  volatile uint8_t _tunConnId = 0xFF;
  volatile uint32_t _tunVersion = 0;
  volatile uint32_t _tunAckCount = 0;
  volatile uint32_t _tunRxTotal = 0;
  volatile bool _tunPending = false;
  volatile bool _tunUnsupported = false;
  uint8_t _tunReasm[1600];
  uint16_t _tunReasmLen = 0;
  uint8_t _tunRing[4096];
  uint16_t _tunRingHead = 0, _tunRingTail = 0;

  // rx
  uint8_t _rxBuf[512];
  size_t _rxLen = 0;
  KmFrame _q[12];
  uint8_t _qHead = 0, _qTail = 0;

  // persisted last device
  bool _hasLast = false;
  BTAddress _lastAddr;
  char _lastName[24] = "";
};

extern KeyModClient KM;
