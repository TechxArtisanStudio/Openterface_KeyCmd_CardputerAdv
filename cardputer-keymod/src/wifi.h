// WiFi STA connection for KeyCmd (ESP32-S3FN8, no PSRAM).
//
// BLE (KeyMod control) and WiFi (direct LLM / STT requests) coexist on this
// board only with a lean WiFi driver configuration, so this module drives the
// ESP-IDF WiFi API directly instead of the Arduino WiFi wrapper: the buffer
// counts in wifi_init_config_t are reduced (static_rx=2, dynamic_rx=8,
// dynamic_tx=8, cache_tx=2, AMPDU/AMSDU off, mgmt_sbuf=6). Credentials live in
// NVS (namespace kmcomp, keys wifiSsid / wifiPass); the IDF WiFi driver itself
// uses RAM storage only so the password exists once in NVS.
#pragma once

#include <Arduino.h>

class WifiClient {
 public:
  String ssid;
  String pass;

  // Loads credentials from NVS and auto-connects when an SSID is stored.
  void begin();
  void load();
  void save();
  bool configured() const { return ssid.length() > 0; }

  // Starts (or restarts) a station connection. Returns false on init failure.
  bool connect(const String &ssid, const String &pass);
  // Saves the given credentials to NVS and connects.
  bool connectAndSave(const String &ssid, const String &pass);
  // Stops the WiFi driver and releases its buffers.
  void disconnect();
  // Clears stored credentials (NVS + RAM) and disconnects.
  void clearConfig();

  bool on() const { return _on; }
  bool gotIp() const { return _gotIp; }
  IPAddress ip() const { return _ip; }
  int rssi() const;
  String ipText() const { return _gotIp ? _ip.toString() : String(""); }
  String statusText() const;
  uint32_t discCount() const { return _disc; }
  uint32_t upSec() const;
  int lastDiscReason() const { return _lastReason; }

  // Periodic health/reconnect check, call from loop().
  void loop();

  // Internal: called by the ESP-IDF event handler.
  void onEvent(bool isWifi, int32_t id, void *data);

  String lastError;

 private:
  void _onEvent(bool isWifi, int32_t id, void *data);

  bool _on = false;
  bool _gotIp = false;
  bool _connecting = false;
  bool _autoRetry = true;
  uint32_t _disc = 0;
  uint32_t _consecFail = 0;
  uint32_t _onAt = 0;
  uint32_t _retryAt = 0;
  int _lastReason = 0;
  IPAddress _ip;
  void *_netif = nullptr;
  void *_wifiH = nullptr;
  void *_ipH = nullptr;
};

extern WifiClient WIFI;

// Diagnostics (serial console + tests).
void wifiMemLog(const char *tag);
void wifiStatLog();
bool wifiTcpTest(const String &ipStr, int port);
bool wifiTlsProbe(const String &host, int port);
