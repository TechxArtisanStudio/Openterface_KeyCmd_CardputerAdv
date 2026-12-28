#include "wifi.h"

#include <Preferences.h>
#include <WiFiClientSecure.h>
#include <esp_event.h>
#include <esp_netif.h>
#include <esp_wifi.h>
#include <fcntl.h>
#include <lwip/inet.h>
#include <lwip/sockets.h>

WifiClient WIFI;

static const char *WIFI_NS = "kmcomp";
static const char *WIFI_KEY_SSID = "wifiSsid";
static const char *WIFI_KEY_PASS = "wifiPass";

// ---------------------------------------------------------------------------
// diagnostics
// ---------------------------------------------------------------------------

void wifiMemLog(const char *tag) {
  multi_heap_info_t hi;
  heap_caps_get_info(&hi, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  Serial.printf("[mem] %-16s heap=%u total=%u freeInt=%u largest=%u minfree=%u alloc=%u dma_free=%u dma_largest=%u\n",
                tag, (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getHeapSize(), (unsigned)hi.total_free_bytes,
                (unsigned)hi.largest_free_block, (unsigned)hi.minimum_free_bytes,
                (unsigned)hi.total_allocated_bytes,
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA),
                (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA));
}

// ---------------------------------------------------------------------------
// event plumbing
// ---------------------------------------------------------------------------

static void wifiEventCb(void *arg, esp_event_base_t base, int32_t id, void *data) {
  if (base == WIFI_EVENT)
    WIFI.onEvent(true, id, data);
  else if (base == IP_EVENT)
    WIFI.onEvent(false, id, data);
}

void WifiClient::onEvent(bool isWifi, int32_t id, void *data) { _onEvent(isWifi, id, data); }

void WifiClient::_onEvent(bool isWifi, int32_t id, void *data) {
  if (isWifi) {
    if (id == WIFI_EVENT_STA_START) {
      _connecting = true;
      Serial.println("[wifi] STA_START -> connect");
      esp_wifi_connect();
    } else if (id == WIFI_EVENT_STA_CONNECTED) {
      _connecting = false;
      _consecFail = 0;
      Serial.printf("[wifi] associated heap=%u\n", (unsigned)ESP.getFreeHeap());
    } else if (id == WIFI_EVENT_STA_DISCONNECTED) {
      wifi_event_sta_disconnected_t *e = (wifi_event_sta_disconnected_t *)data;
      _lastReason = e ? (int)e->reason : -1;
      _gotIp = false;
      _connecting = false;
      _disc++;
      _consecFail++;
      // exponential-ish backoff capped at 8 s
      uint32_t backoff = 1000;
      if (_consecFail > 2) backoff = 1000 << (_consecFail > 5 ? 3 : (_consecFail - 2));
      if (backoff > 8000) backoff = 8000;
      _retryAt = millis() + backoff;
      Serial.printf("[wifi] disconnected reason=%d count=%lu heap=%u\n", _lastReason, (unsigned long)_disc,
                    (unsigned)ESP.getFreeHeap());
    }
  } else if (id == IP_EVENT_STA_GOT_IP) {
    ip_event_got_ip_t *e = (ip_event_got_ip_t *)data;
    _gotIp = true;
    _ip = IPAddress(e->ip_info.ip.addr);
    _onAt = millis();
    _consecFail = 0;
    Serial.printf("[wifi] got_ip " IPSTR " rssi=%d heap=%u max=%u min=%lu\n", IP2STR(&e->ip_info.ip), rssi(),
                  (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap(),
                  (unsigned long)esp_get_minimum_free_heap_size());
    wifiMemLog("wifi-got-ip");
  }
}

// ---------------------------------------------------------------------------
// config persistence
// ---------------------------------------------------------------------------

void WifiClient::load() {
  Preferences p;
  p.begin(WIFI_NS, true);
  ssid = p.isKey(WIFI_KEY_SSID) ? p.getString(WIFI_KEY_SSID, "") : "";
  pass = p.isKey(WIFI_KEY_PASS) ? p.getString(WIFI_KEY_PASS, "") : "";
  p.end();
}

void WifiClient::save() {
  Preferences p;
  p.begin(WIFI_NS, false);
  p.putString(WIFI_KEY_SSID, ssid);
  p.putString(WIFI_KEY_PASS, pass);
  p.end();
}

void WifiClient::begin() {
  load();
  Serial.printf("[wifi] config ssid=%s passlen=%u configured=%d\n", ssid.length() ? ssid.c_str() : "(none)",
                (unsigned)pass.length(), configured() ? 1 : 0);
  if (configured()) connect(ssid, pass);
}

// ---------------------------------------------------------------------------
// connection management
// ---------------------------------------------------------------------------

int WifiClient::rssi() const {
  if (!_on || !_gotIp) return -127;
  wifi_ap_record_t ap;
  if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) return ap.rssi;
  return -127;
}

uint32_t WifiClient::upSec() const { return (_on && _gotIp) ? (uint32_t)((millis() - _onAt) / 1000) : 0; }

String WifiClient::statusText() const {
  if (!_on) {
    if (configured()) return String("off (") + ssid + ")";
    return "off (not configured)";
  }
  if (_gotIp) return String("on ") + _ip.toString() + " rssi=" + String(rssi()) + "dBm";
  return String("connecting ") + ssid + "...";
}

bool WifiClient::connect(const String &newSsid, const String &newPass) {
  ssid = newSsid;
  pass = newPass;
  if (ssid.length() == 0) {
    lastError = "empty SSID";
    return false;
  }
  if (_on) disconnect();
  wifiMemLog("wifi-before");
  esp_err_t e = esp_netif_init();
  if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) Serial.printf("[wifi] netif_init err=%d\n", (int)e);
  e = esp_event_loop_create_default();
  if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) Serial.printf("[wifi] evloop err=%d\n", (int)e);
  esp_netif_t *netif = esp_netif_create_default_wifi_sta();
  if (!netif) {
    lastError = "netif create failed";
    Serial.println("[wifi] netif create failed");
    return false;
  }
  _netif = netif;
  wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
  // Lean buffers: BLE + WiFi + one TLS session must fit in ~300 KB heap.
  cfg.static_rx_buf_num = 2;
  cfg.dynamic_rx_buf_num = 8;
  cfg.tx_buf_type = 1;  // dynamic TX buffers
  cfg.static_tx_buf_num = 0;
  cfg.dynamic_tx_buf_num = 8;
  cfg.cache_tx_buf_num = 2;
  cfg.ampdu_rx_enable = 0;
  cfg.ampdu_tx_enable = 0;
  cfg.amsdu_tx_enable = 0;
  cfg.rx_ba_win = 0;
  cfg.mgmt_sbuf_num = 6;
  cfg.nvs_enable = 0;  // credentials are persisted by this module, not the driver
  cfg.csi_enable = 0;
  e = esp_wifi_init(&cfg);
  Serial.printf("[wifi] init err=%d heap=%u max=%u\n", (int)e, (unsigned)ESP.getFreeHeap(),
                (unsigned)ESP.getMaxAllocHeap());
  if (e != ESP_OK) {
    lastError = String("wifi init err ") + (int)e;
    esp_netif_destroy_default_wifi(netif);
    _netif = nullptr;
    return false;
  }
  esp_wifi_set_storage(WIFI_STORAGE_RAM);
  esp_event_handler_instance_t wh = nullptr, ih = nullptr;
  esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifiEventCb, nullptr, &wh);
  esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifiEventCb, nullptr, &ih);
  _wifiH = wh;
  _ipH = ih;
  esp_wifi_set_mode(WIFI_MODE_STA);
  wifi_config_t wc;
  memset(&wc, 0, sizeof(wc));
  strncpy((char *)wc.sta.ssid, ssid.c_str(), sizeof(wc.sta.ssid) - 1);
  strncpy((char *)wc.sta.password, pass.c_str(), sizeof(wc.sta.password) - 1);
  wc.sta.threshold.authmode = WIFI_AUTH_OPEN;
  wc.sta.pmf_cfg.capable = true;
  wc.sta.pmf_cfg.required = false;
  e = esp_wifi_set_config(WIFI_IF_STA, &wc);
  Serial.printf("[wifi] set_config err=%d ssid_len=%u pass_len=%u\n", (int)e, (unsigned)ssid.length(),
                (unsigned)pass.length());
  // Must be marked on before esp_wifi_start so the STA_START event is handled.
  _on = true;
  _gotIp = false;
  _connecting = false;
  _consecFail = 0;
  _lastReason = 0;
  _onAt = 0;
  _retryAt = 0;
  _ip = IPAddress();
  e = esp_wifi_start();
  // No modem sleep: with MIN_MODEM each small TLS write could wait for the
  // next beacon (tens of ms), which starves the 20 ms mic capture pipeline.
  esp_wifi_set_ps(WIFI_PS_NONE);
  Serial.printf("[wifi] start err=%d heap=%u max=%u dma_free=%u\n", (int)e, (unsigned)ESP.getFreeHeap(),
                (unsigned)ESP.getMaxAllocHeap(),
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA));
  if (e != ESP_OK) {
    lastError = String("wifi start err ") + (int)e;
    _on = false;
    disconnect();
    return false;
  }
  wifiMemLog("wifi-started");
  return true;
}

bool WifiClient::connectAndSave(const String &newSsid, const String &newPass) {
  ssid = newSsid;
  pass = newPass;
  save();
  if (ssid.length() == 0) {
    disconnect();
    return true;
  }
  return connect(ssid, pass);
}

void WifiClient::disconnect() {
  if (!_on && !_netif) {
    return;
  }
  _on = false;
  _gotIp = false;
  _connecting = false;
  _autoRetry = false;
  esp_wifi_stop();
  esp_wifi_deinit();
  if (_wifiH) {
    esp_event_handler_instance_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, (esp_event_handler_instance_t)_wifiH);
    _wifiH = nullptr;
  }
  if (_ipH) {
    esp_event_handler_instance_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, (esp_event_handler_instance_t)_ipH);
    _ipH = nullptr;
  }
  if (_netif) {
    esp_netif_destroy_default_wifi((esp_netif_t *)_netif);
    _netif = nullptr;
  }
  _autoRetry = true;
  wifiMemLog("wifi-off");
}

void WifiClient::clearConfig() {
  ssid = "";
  pass = "";
  save();
  disconnect();
}

void WifiClient::loop() {
  if (!_on || _gotIp || _connecting || !_autoRetry) return;
  if (_consecFail >= 100) return;  // give up after sustained failure
  if ((int32_t)(millis() - _retryAt) < 0) return;
  _connecting = true;
  esp_wifi_connect();
}

// ---------------------------------------------------------------------------
// diagnostics / bench probes
// ---------------------------------------------------------------------------

void wifiStatLog() {
  Serial.printf("[wifi] on=%d gotip=%d disc=%lu rssi=%d up=%lus heap=%u max=%u min=%lu dma_free=%u\n",
                WIFI.on() ? 1 : 0, WIFI.gotIp() ? 1 : 0, (unsigned long)WIFI.discCount(), WIFI.rssi(),
                (unsigned long)WIFI.upSec(),
                (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap(),
                (unsigned long)esp_get_minimum_free_heap_size(),
                (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA));
}

bool wifiTcpTest(const String &ipStr, int port) {
  IPAddress ip;
  if (!ip.fromString(ipStr) || port < 1 || port > 65535) {
    Serial.println("[tcp] usage: ~wifi tcp <ip> <port>");
    return false;
  }
  struct sockaddr_in sa;
  memset(&sa, 0, sizeof(sa));
  sa.sin_family = AF_INET;
  sa.sin_port = htons((uint16_t)port);
  sa.sin_addr.s_addr = (uint32_t)ip;
  int fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (fd < 0) {
    Serial.printf("[tcp] socket fail errno=%d heap=%u\n", errno, (unsigned)ESP.getFreeHeap());
    return false;
  }
  int fl = fcntl(fd, F_GETFL, 0);
  fcntl(fd, F_SETFL, fl | O_NONBLOCK);
  uint32_t t0 = millis();
  int r = connect(fd, (struct sockaddr *)&sa, sizeof(sa));
  if (r != 0 && errno != EINPROGRESS) {
    Serial.printf("[tcp] %s:%d connect err=%d\n", ipStr.c_str(), port, errno);
    close(fd);
    return false;
  }
  if (r != 0) {
    fd_set wfds, efds;
    FD_ZERO(&wfds);
    FD_ZERO(&efds);
    FD_SET(fd, &wfds);
    FD_SET(fd, &efds);
    struct timeval tv;
    tv.tv_sec = 3;
    tv.tv_usec = 0;
    r = select(fd + 1, nullptr, &wfds, &efds, &tv);
    if (r <= 0) {
      Serial.printf("[tcp] %s:%d timeout r=%d ms=%lu heap=%u\n", ipStr.c_str(), port, r,
                    (unsigned long)(millis() - t0), (unsigned)ESP.getFreeHeap());
      close(fd);
      return false;
    }
    int soerr = 0;
    socklen_t sl = sizeof(soerr);
    getsockopt(fd, SOL_SOCKET, SO_ERROR, &soerr, &sl);
    if (soerr != 0) {
      Serial.printf("[tcp] %s:%d fail soerr=%d ms=%lu heap=%u\n", ipStr.c_str(), port, soerr,
                    (unsigned long)(millis() - t0), (unsigned)ESP.getFreeHeap());
      close(fd);
      return false;
    }
  }
  Serial.printf("[tcp] %s:%d OK ms=%lu heap=%u max=%u\n", ipStr.c_str(), port, (unsigned long)(millis() - t0),
                (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
  close(fd);
  return true;
}

// Minimal HTTPS probe to measure mbedTLS handshake cost while BLE + WiFi are up.
bool wifiTlsProbe(const String &host, int port) {
  if (!WIFI.on() || !WIFI.gotIp()) {
    Serial.println("[tls] wifi not connected");
    return false;
  }
  wifiMemLog("tls-before");
  WiFiClientSecure *c = new WiFiClientSecure();
  if (!c) {
    Serial.println("[tls] alloc failed");
    return false;
  }
  c->setInsecure();
  c->setHandshakeTimeout(8);
  c->setTimeout(3000);
  uint32_t t0 = millis();
  bool ok = c->connect(host.c_str(), (uint16_t)port);
  Serial.printf("[tls] connect %s:%d ok=%d ms=%lu heap=%u max=%u\n", host.c_str(), port, ok ? 1 : 0,
                (unsigned long)(millis() - t0), (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
  if (ok) {
    wifiMemLog("tls-handshake");
    String req = String("GET / HTTP/1.0\r\nHost: ") + host + "\r\nConnection: close\r\n\r\n";
    c->print(req);
    char buf[121];
    int n = 0;
    uint32_t t1 = millis();
    while (millis() - t1 < 4000 && n < 120) {
      while (c->available() && n < 120) {
        int ch = c->read();
        if (ch < 0) break;
        buf[n++] = (ch >= 0x20 && ch < 0x7F) ? (char)ch : ' ';
      }
      if (!c->connected() && !c->available()) break;
      delay(5);
    }
    buf[n] = 0;
    Serial.printf("[tls] read n=%d heap=%u max=%u first120=[%s]\n", n, (unsigned)ESP.getFreeHeap(),
                  (unsigned)ESP.getMaxAllocHeap(), buf);
  }
  c->stop();
  delete c;
  wifiMemLog("tls-after-stop");
  return ok;
}
