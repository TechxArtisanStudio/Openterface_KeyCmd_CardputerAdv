// KeyCmd — companion app for the Openterface KeyMod on M5Stack Cardputer-Adv (ESP32-S3)
//
// Cardputer-Adv acts as a dedicated control terminal for the Openterface KeyMod:
//   - BLE central: scan / connect / bond (passkey 666666) to the KeyMod GATT
//     service FFF0 (FFF2 write commands, FFF1 notify responses)
//   - HID passthrough: Cardputer keyboard/mouse-layer -> KeyMod -> target host
//   - Macro runner: load scripts from microSD (/macros/*.txt) and replay them
//   - Status dashboard: link, RSSI, battery, target USB state, firmware, bonds
//   - SSH terminal over the KeyMod BLE-Eth tunnel (libssh2, password auth)
//   - Agent panel: lightweight task -> plan -> approval flow
#include <Arduino.h>
#include <M5Cardputer.h>
#include <Preferences.h>
#include <vector>

#include "keymod.h"
#include "macros.h"
#include "term.h"
#include "ssh.h"
#include "llm.h"
#include "voice.h"
#include "wifi.h"


// ---------------------------------------------------------------------------
// Back buffer: static 240x135 4bpp palette sprite + per-tile digests
// ---------------------------------------------------------------------------
// Every frame is rendered into a static 4bpp back buffer (16 colours, 16,200
// bytes of DRAM, see kFbPalette) and presentFrame() then pushes only the 8x8
// tiles that changed, so the panel never flickers from full-screen repaints
// and idle screens cause zero panel traffic.
//
// Why 4bpp and not 8bpp (RGB332, 32,400 bytes)? NimBLE + WiFi + one mbedTLS
// session already need almost all of the ~300 kB internal RAM. mbedtls_ssl_setup
// allocates two 16.4 kB TLS in/out buffers; with an 8bpp buffer the heap splits
// into blocks that are all smaller than 16.4 kB, so every HTTPS request fails
// with MBEDTLS_ERR_SSL_ALLOC_FAILED (-0x80 / -141). Halving the back buffer
// (plus a shorter terminal scrollback) leaves a free block big enough for the
// second TLS buffer again. Do NOT go back to direct draw to save RAM: that
// repaints the whole screen every frame and makes the display flicker.
//
// kFbPalette is the hardware palette (real RGB565 values); the C_* colour
// constants below are palette indices, not RGB565, and the terminal maps its
// 16 ANSI colours onto the same palette (see term.cpp).
static LovyanGFX *gGfx = &M5Cardputer.Display;  // switched to gShotCanvas in setup()
#define D (*gGfx)

static const int FB_W = 240, FB_H = 135, FB_TILE = 8;
static const int FB_COLS = (FB_W + FB_TILE - 1) / FB_TILE;
static const int FB_ROWS = (FB_H + FB_TILE - 1) / FB_TILE;
static const int FB_TILES = FB_COLS * FB_ROWS;
static const int FB_STRIDE = FB_W / 2;  // bytes per row in the 4bpp buffer

static M5Canvas gShotCanvas;
static const uint16_t kFbPalette[16] = {
    0x0861,  // 0  C_BG      background
    0x2124,  // 1  C_BAR     bars
    0x0329,  // 2  C_SELBG   selected row
    0xFFFF,  // 3  C_TXT     primary text
    0x8C71,  // 4  C_DIM     secondary text / bright black
    0x07FF,  // 5  C_CYAN    accent / bright cyan
    0x07E0,  // 6  C_GRN     ok / terminal green
    0xFD60,  // 7  C_AMBER   warning / terminal yellow
    0xF800,  // 8  C_RED     error / terminal red
    0x4208,  // 9  C_TABOFF  inactive tab label
    0x0295,  // 10 C_TABON   active tab background
    0x2BFB,  // 11 terminal blue          rgb565(47,126,222)
    0xB9F7,  // 12 terminal magenta       rgb565(188,63,188)
    0x54FE,  // 13 terminal bright blue   rgb565(86,156,240)
    0xD39A,  // 14 terminal bright magenta rgb565(214,112,214)
    0x1559,  // 15 terminal cyan          rgb565(17,168,205)
};

// 4bpp back buffer: 240 px -> 120 bytes per row, 16,200 bytes total, static
// DRAM (no heap). Row-major, high nibble = even x.
static uint8_t gFrameBuf[FB_W * FB_H / 2];
// One 32-bit digest per 8x8 tile of the last frame pushed to the panel: all
// presentFrame needs to decide whether a tile changed (2,040 bytes).
static uint32_t gTileDigest[FB_TILES];
static bool gDigestValid = false;
// Palette expanded to the 8-bit RGB332 format of the `~shot` framebuffer dump.
static uint8_t gPalRgb332[16];
// Present stats for the heartbeat line (last frame).
static uint32_t gPushPixels = 0;  // pixels transferred by the last frame (0 = skipped)
static uint16_t gPushRects = 0;   // regions transferred by the last frame
static uint32_t gPushFrames = 0;  // frames that actually touched the panel
static uint32_t gPushTotPx = 0;   // cumulative pixels transferred (heartbeat diag)
static uint32_t gPushTotFrames = 0;  // cumulative pushed frames

// --- UI colours: indices into kFbPalette (NOT RGB565 values) ---
static const uint16_t C_BG = 0;
static const uint16_t C_BAR = 1;
static const uint16_t C_SELBG = 2;
static const uint16_t C_TXT = 3;
static const uint16_t C_DIM = 4;
static const uint16_t C_CYAN = 5;
static const uint16_t C_GRN = 6;
static const uint16_t C_AMBER = 7;
static const uint16_t C_RED = 8;
static const uint16_t C_TABOFF = 9;
static const uint16_t C_TABON = 10;

// HID modifier bits
static const uint8_t MOD_CTRL = 0x01, MOD_SHIFT = 0x02, MOD_ALT = 0x04, MOD_GUI = 0x08;

enum class Tab : uint8_t { Hid = 0, Macro, Info, Ssh, Agent };

// --- remote status (from KeyMod protocol responses) ---
struct KmStatus {
  bool hasInfo = false;
  uint8_t board = 0, usb = 0, leds = 0, fw = 0;
  uint32_t infoAt = 0;
  bool hasBonds = false;
  uint8_t bondCnt = 0, bondMax = 0;
  uint32_t bondsAt = 0;
  bool hasEcm = false;
  uint8_t ecm[21] = {0};
  uint32_t ecmAt = 0;
  uint32_t frames = 0;
};
static KmStatus st;

// --- UI state ---
static bool localMenu = false;  // false = HID passthrough (once connected)
static Tab tab = Tab::Info;
static int scanSel = 0;
static int macroSel = 0;
static int macroTop = 0;
static String macroSelfTest = "";
static bool macroSelfTestOk = false;
static bool autoTried = false;
static uint32_t dirtyAt = 0;
static uint32_t lastDraw = 0;
static uint32_t gDrawMs = 0;
// Recording screen: after the first full paint only the live parts (time,
// level meter, byte counter) are refreshed. A full-screen direct draw takes
// ~38 ms, which would stall the mic capture task (2 x 20 ms buffers).
static bool recUiPainted = false;

// --- SSH tab state ---
static Terminal term;
static bool sshView = false;      // true = terminal view, false = setup form
static bool sshOffline = false;   // local echo test (no tunnel / no SSH)
static int sshSel = 0;            // 0 host 1 port 2 user 3 pass 4 connect 5 local
static bool sshEdit = false;
static String sshHost = "192.168.20.2";
static String sshPort = "22";
static String sshUser = "root";
static String sshPass = "";
static String sshSetupMsg = "";
static String sshEditBackup = "";
static bool sshHostTouched = false;
static String offlineLine = "";
static bool sshScrollMode = true;  // true: Opt+arrows/wasd scroll scrollback; false: Opt goes to remote
static bool fnOptPrev = false;
static String sshToast = "";
static uint32_t sshToastAt = 0;

// --- Agent tab state (P2: local rule-based planner, explicit approval) ---
struct AgentStep {
  uint8_t kind = 0;   // 0 HID type, 1 macro, 2 ssh command, 3 net_ping
  uint8_t state = 0;  // 0 pending, 1 running, 2 done, 3 failed
  String arg;
  String label;
};
enum class AgentPhase : uint8_t {
  Input = 0,
  Planning,
  Plan,
  Running,
  Done,
  Error,
  Config,
  Recording,
  Transcribing,
  WifiConfig
};
static AgentPhase agentPhase = AgentPhase::Input;
static bool agentEdit = false;
static int agentSel = 0;
static String agentTask = "";  // starts empty; defaults only via serial bench commands
static String agentMsg = "";
static std::vector<AgentStep> agentSteps;
static int agentIdx = 0;
static uint32_t agentNextAt = 0;
static String agentSource = "local";
static String agentTitle = "";  // short human title from the LLM plan
static String agentSummary = "";
static int agentCfgSel = 0;
static bool agentCfgEdit = false;
static String agentBackup = "";
static int wifiCfgSel = 0;
static bool wifiCfgEdit = false;
static String wifiBackup = "";
static String wifiCfgBackupSsid = "";
static String wifiCfgBackupPass = "";
static bool agentRawView = false;  // full-screen viewer for the raw LLM reply
static int agentRawScroll = 0;

// --- input snapshot ---
struct KeySnap {
  uint8_t mods = 0;
  std::vector<uint8_t> hid;
  std::vector<char> word;
  bool fn = false, opt = false, shift = false, ctrl = false, alt = false;
  bool up = false, down = false, left = false, right = false;
  bool enter = false, esc = false, del = false, backspace = false, tab = false;
};
static KeySnap prev, cur;
static bool fnTabPrev = false, fnTabCur = false;

// --- HID passthrough state ---
static uint8_t lastKb[8] = {0};
static bool mouseLayer = false;
static bool mouseToggle = false;   // latched by the G0 side button (BtnA on Cardputer-Adv)
static bool g0Prev = false;
static bool g0TapBench = false;    // bench: "~g0" simulates one G0 press
static bool g0Pending = false;     // first G0 click waiting for a possible second
static uint32_t g0PendingAt = 0;
static const uint32_t g0DoubleMs = 320;  // double-click window (centre pointer)
static uint8_t mouseBtns = 0;
static uint32_t mouseMoveAt = 0;
static uint32_t mouseLayerAt = 0;
static String lastTx = "idle";

// --- gyro mouse: relative pointer motion from the BMI270 gyroscope ---
// Active only while the mouse layer is held (Opt or Fn+Ctrl). The Cardputer is
// used in landscape: yaw about the screen's vertical axis (gy) drives X, pitch
// about the width axis (gx) drives Y; roll (gz, twisting around the screen
// normal) is ignored. Tunable via the "~gyro" serial bench command.
static float gyroSens = 14.0f;           // pixels per degree of rotation
static bool gyroInvX = false;            // true = reverse the default horizontal direction
static bool gyroInvY = false;            // true = reverse the default vertical direction
static const float gyroDeadzone = 2.5f;  // deg/s ignored (hand tremor / bias)
static const float gyroSmoothTau = 0.025f;  // velocity low-pass time constant (s)
static bool gyroInject = false;          // bench: synthetic rates via "~gyro gx gy gz"
static float gyroInjGx = 0, gyroInjGy = 0, gyroInjGz = 0;
static float gyroAccX = 0, gyroAccY = 0;       // sub-pixel residue
static float gyroFiltVx = 0, gyroFiltVy = 0;   // smoothed pointer velocity (px/s)
static uint32_t gyroLastAt = 0;
static int32_t gyroMovedX = 0, gyroMovedY = 0;  // bench stats: signed px sent
static uint32_t gyroReports = 0;

// --- media pulse ---
static uint8_t mediaRelRid = 0;
static uint32_t mediaRelAt = 0;

// --- timers ---
static uint32_t lastPollAt = 0;
static bool pollOff = false;  // bench: serial '0' stops the 1 Hz CH9329 0x01 poll
static bool infoEverOk = false;  // CH9329 0x01 answered at least once on this link
// Info-tab query feedback: 0 idle, 1 waiting, 2 firmware answered 0xD0 unsupported, 3 timeout
static uint8_t infoQState[3] = {0, 0, 0};  // [0]=BLE bonds, [1]=INFO 0x01, [2]=ECM IP
static uint32_t infoQAt[3] = {0, 0, 0};
static uint32_t infoQProbe[3] = {0, 0, 0};

static void infoQueryStart(int i, uint32_t now) {
  infoQState[i] = 1;
  infoQAt[i] = now;
  infoQProbe[i] = KM.probeVersion;
}

// resolve pending queries: a 0xD0 error reply bumps KM.probeVersion
static void infoQueryPoll(uint32_t now) {
  for (int i = 0; i < 3; i++) {
    if (infoQState[i] != 1) continue;
    if (KM.probeVersion != infoQProbe[i]) infoQState[i] = 2;
    else if (now - infoQAt[i] > 2500) infoQState[i] = 3;
  }
}

// text + colour for a query-driven Info row that has no answer yet
static String infoQueryText(int i, const char *prefix) {
  if (infoQState[i] == 1) return String(prefix) + "querying...";
  if (infoQState[i] == 2) return String(prefix) + "not supported by KeyMod fw";
  if (infoQState[i] == 3) return String(prefix) + "no reply";
  return String(prefix) + (i == 0 ? "press s to query" : "press e to query");
}
static uint16_t infoQueryColor(int i) {
  if (infoQState[i] == 1) return C_CYAN;
  if (infoQState[i] == 2 || infoQState[i] == 3) return C_AMBER;
  return C_DIM;
}

// ---------------------------------------------------------------------------
// helpers
// ---------------------------------------------------------------------------

static inline void put(int x, int y, const char *s, uint16_t fg, uint16_t bg = C_BG, uint8_t size = 1) {
  D.setTextSize(size);
  D.setTextColor(fg, bg);
  D.setCursor(x, y);
  D.print(s);
}

static bool vhas(const std::vector<uint8_t> &v, uint8_t x) {
  for (uint8_t y : v)
    if (y == x) return true;
  return false;
}
static bool vhas(const std::vector<char> &v, char x) {
  for (char y : v)
    if (y == x) return true;
  return false;
}
static bool hidNow(uint8_t usage) { return vhas(cur.hid, usage); }
static bool newHidKey(uint8_t usage) { return vhas(cur.hid, usage) && !vhas(prev.hid, usage); }
static bool newChar(char c) { return vhas(cur.word, c) && !vhas(prev.word, c); }
static bool newFlag(bool c, bool p) { return c && !p; }

// characters newly pressed since the previous snapshot
static std::vector<char> newChars() {
  std::vector<char> out;
  for (char c : cur.word) {
    if (vhas(prev.word, c)) continue;
    bool dup = false;
    for (char o : out) if (o == c) { dup = true; break; }
    if (!dup) out.push_back(c);
  }
  return out;
}

static int batteryPct() {
  int b = (int)M5.Power.getBatteryLevel();
  if (b < 0) b = 0;
  if (b > 100) b = 100;
  return b;
}

static void ipToStr(const uint8_t *p, char *out, size_t n) {
  snprintf(out, n, "%u.%u.%u.%u", p[0], p[1], p[2], p[3]);
}

// ---------------------------------------------------------------------------
// drawing: chrome
// ---------------------------------------------------------------------------

static const char *sshShortLabel(uint16_t &color) {
  color = C_AMBER;
  if (sshOffline) {
    color = C_CYAN;
    return "SSH:local";
  }
  switch (SSH.state()) {
    case SshClient::Connecting: return "SSH:tunnel...";
    case SshClient::Handshake: color = C_TXT; return "SSH:handshake";
    case SshClient::Auth: color = C_TXT; return "SSH:auth";
    case SshClient::Opening: color = C_TXT; return "SSH:opening";
    case SshClient::Connected: color = C_GRN; return "SSH:CONNECTED";
    case SshClient::Closed: return "SSH:closed";
    case SshClient::Unsupported: color = C_RED; return "SSH:no BLE-Eth";
    case SshClient::Error: color = C_RED; return "SSH:error";
    default: color = C_DIM; return "SSH:idle";
  }
}

static void drawTopBar() {
  D.fillRect(0, 0, 240, 15, C_BAR);
  put(3, 4, "KM", C_CYAN, C_BAR);
  char buf[40];
  if (KM.isReady()) {
    snprintf(buf, sizeof(buf), "%ddB", (int)KM.rssi());
    put(28, 4, buf, C_TXT, C_BAR);
    if (localMenu && tab == Tab::Ssh && sshView) {
      uint16_t sc;
      const char *sl = sshShortLabel(sc);
      put(72, 4, sl, sc, C_BAR);
      if (!sshScrollMode) put(170, 4, "O>R", C_AMBER, C_BAR);
    } else if (st.hasInfo) {
      snprintf(buf, sizeof(buf), "USB:%s", st.usb ? "ON" : "OFF");
      put(72, 4, buf, st.usb ? C_GRN : C_AMBER, C_BAR);
      snprintf(buf, sizeof(buf), "FW%d", st.fw);
      put(112, 4, buf, C_DIM, C_BAR);
    } else if (KM.ethInfoLen >= 5) {
      bool tun = (KM.ethInfo[4] & 0x01) != 0;
      put(72, 4, tun ? "Eth:tunnel" : "Eth:no-tun", tun ? C_GRN : C_AMBER, C_BAR);
    } else {
      put(72, 4, "USB:..", C_DIM, C_BAR);
    }
    D.fillCircle(160, 7, 3, C_GRN);
  } else {
    snprintf(buf, sizeof(buf), "%s", KM.stateText());
    uint16_t c = (KM.state() == KeyModClient::Idle && KM.lastError()[0]) ? C_RED : C_AMBER;
    put(28, 4, buf, c, C_BAR);
  }
  int bl = batteryPct();
  snprintf(buf, sizeof(buf), "%d%%", bl);
  put(196, 4, buf, bl > 20 ? C_GRN : C_RED, C_BAR);
}

static void drawScanScreen() {
  auto devs = KM.devices();
  char buf[80];

  put(6, 20, KM.lastError()[0] ? "Scan  (last error)" : "Select KeyMod", KM.lastError()[0] ? C_RED : C_CYAN);
  if (KM.isScanning()) {
    snprintf(buf, sizeof(buf), "scanning %lus..", (unsigned long)(KM.scanAgeMs() / 1000));
    put(178, 20, buf, C_DIM);
  } else if (KM.state() == KeyModClient::Idle) {
    put(196, 20, "press R", C_DIM);
  }
  if (KM.lastError()[0]) put(6, 31, KM.lastError(), C_RED);

  if (scanSel >= (int)devs.size()) scanSel = devs.size() ? (int)devs.size() - 1 : 0;
  if (scanSel < 0) scanSel = 0;

  int y = 42;
  if (devs.empty()) {
    put(10, y + 8, "No KeyMod advertising yet", C_DIM);
    put(10, y + 22, "Check KeyMod power / distance", C_DIM);
  }
  for (int i = 0; i < (int)devs.size() && i < 5; i++) {
    const KmDevice &d = devs[i];
    bool sel = (i == scanSel);
    uint16_t rbg = sel ? C_SELBG : C_BG;
    if (sel) D.fillRect(0, y - 1, 240, 13, C_SELBG);
    String nm = String(d.name);
    if (nm.length() == 0) nm = String(d.hasService ? "KeyMod" : "BLEdev") + " " + d.addr.toString().substring(12);
    if (nm.length() > 17) nm = nm.substring(0, 17);
    snprintf(buf, sizeof(buf), "%c %-17s", sel ? '>' : ' ', nm.c_str());
    put(4, y, buf, sel ? C_TXT : C_CYAN, rbg);
    if (KM.hasLast() && d.addr == KM.lastAddr()) put(162, y, "saved", C_DIM, rbg);
    snprintf(buf, sizeof(buf), "%ddB", (int)d.rssi);
    put(196, y, buf, d.rssi > -70 ? C_GRN : C_AMBER, rbg);
    y += 13;
  }

  D.fillRect(0, 117, 240, 18, C_BAR);
  put(4, 121, "w/s: select  Enter: connect  R: rescan", C_DIM, C_BAR);
}

static void drawConnectScreen() {
  char buf[64];
  const char *title = "Connecting...";
  const char *sub = "BLE link to KeyMod";
  if (KM.state() == KeyModClient::Bonding) {
    title = "Pairing / bonding";
    sub = "passkey 666666 (legacy pairing)";
  } else if (KM.state() == KeyModClient::Discovering) {
    title = "Setting up GATT";
    sub = "FFF0  FFF1 notify  FFF2 write";
  }
  put(8, 30, title, C_CYAN, C_BG, 2);
  put(8, 62, sub, C_TXT);
  snprintf(buf, sizeof(buf), "KeyMod: display-only, we type passkey %06lu", (unsigned long)KM.pinNow());
  put(8, 78, buf, C_DIM);
  if (KM.state() == KeyModClient::Bonding) {
    put(8, 96, "Waiting for pairing to complete...", C_AMBER);
  }
  if (KM.lastError()[0]) put(8, 96, KM.lastError(), C_RED);
  (void)buf;
}

// ---------------------------------------------------------------------------
// drawing: connected views
// ---------------------------------------------------------------------------

static void drawHidScreen() {
  char buf[64];
  if (mouseLayer) {
    put(6, 22, "MOUSE LAYER", C_AMBER, C_BG, 2);
    snprintf(buf, sizeof(buf), "buttons L:%d R:%d M:%d gyro:%s", (mouseBtns & 1) ? 1 : 0, (mouseBtns & 2) ? 1 : 0,
             (mouseBtns & 4) ? 1 : 0, (M5.Imu.isEnabled() || gyroInject) ? "on" : "off");
    put(6, 46, buf, C_TXT);
    put(6, 62, mouseToggle ? "G0: exit | 2xG0: centre" : "Fn+Ctrl+arrows : move",
        mouseToggle ? C_AMBER : C_DIM);
    put(6, 74, mouseToggle ? "tilt device : gyro move" : "tilt + hold : gyro move", C_DIM);
    put(6, 86, mouseToggle ? "Ctrl:L Opt:R | z/x/c | w/s" : "z/x/c: click   w/s: wheel", C_DIM);
  } else {
    put(6, 22, "HID PASSTHROUGH", C_CYAN, C_BG, 2);
    snprintf(buf, sizeof(buf), "TX %s", lastTx.c_str());
    put(6, 46, buf, C_TXT);
    if (lastTx == "idle") put(6, 60, "Type on Cardputer -> target host", C_GRN);
    put(6, 78, "G0: mouse mode | 2xG0: centre", C_DIM);
    put(6, 90, "hold Fn+Ctrl: arrows+tilt mouse", C_DIM);
    put(6, 102, "G0 mode: Ctrl=L Opt=R click", C_DIM);
  }
  D.fillRect(0, 117, 240, 18, C_BAR);
  put(4, 121, "Keys relayed to KeyMod | Fn+Tab: menu", C_DIM, C_BAR);
}

static void drawTabBar() {
  static const char *labels[5] = {"1 HID", "2 MACRO", "3 INFO", "4 SSH", "5 AGENT"};
  static const int xs[5] = {4, 40, 86, 128, 162};
  static const int ws[5] = {34, 44, 40, 32, 42};
  D.fillRect(0, 15, 240, 18, C_TXT);
  for (int i = 0; i < 5; i++) {
    bool act = ((int)tab == i);
    uint16_t fg = act ? C_TXT : C_TABOFF;
    uint16_t bg = act ? C_TABON : C_TXT;
    if (act) D.fillRect(xs[i], 15, ws[i], 18, bg);
    put(xs[i] + 3, 20, labels[i], fg, bg);
  }
}

static void drawMacroTab() {
  char buf[80];
  const auto &files = Macros.files();
  int n = (int)files.size();
  if (macroSel >= n) macroSel = n ? n - 1 : 0;
  if (macroSel < 0) macroSel = 0;
  if (macroSel < macroTop) macroTop = macroSel;
  if (macroSel >= macroTop + 4) macroTop = macroSel - 3;

  put(6, 38, Macros.sdReady() ? "SD:/macros" : "Built-in (no SD)", C_CYAN);
  if (Macros.running()) {
    snprintf(buf, sizeof(buf), "RUN %s %u%%", Macros.runningName().c_str(), Macros.progressPct());
    put(120, 38, buf, C_AMBER);
  } else if (Macros.lastError().length()) {
    put(120, 38, Macros.lastError().c_str(), C_AMBER);
  } else if (macroSelfTest.length()) {
    put(120, 38, macroSelfTestOk ? "self-test OK" : "self-test FAIL", macroSelfTestOk ? C_GRN : C_RED);
  }

  int y = 53;
  if (n == 0) put(10, y, "(no macro scripts)", C_DIM);
  for (int i = macroTop; i < n && i < macroTop + 4; i++) {
    bool sel = (i == macroSel);
    uint16_t rbg = sel ? C_SELBG : C_BG;
    if (sel) D.fillRect(0, y - 1, 240, 13, C_SELBG);
    String nm = files[i].name;
    if (nm.length() > 24) nm = nm.substring(0, 24);
    snprintf(buf, sizeof(buf), "%c %-24s", sel ? '>' : ' ', nm.c_str());
    put(4, y, buf, sel ? C_TXT : C_CYAN, rbg);
    put(files[i].onSd ? 200 : 188, y, files[i].onSd ? "SD" : "ROM", C_DIM, rbg);
    y += 13;
  }
  int barY = 110;
  D.drawRect(6, barY, 228, 6, C_DIM);
  int w = Macros.running() ? (int)(224 * Macros.progressPct() / 100) : 0;
  if (w > 0) D.fillRect(8, barY + 2, w, 2, C_GRN);

  D.fillRect(0, 120, 240, 15, C_BAR);
  put(4, 123, "Ent:run w/s:sel l:reload x:abort t:test", C_DIM, C_BAR);
}

static void putClipped(int x, int y, const String &s, uint16_t fg, uint16_t bg = C_BG, int maxChars = 38);

static void drawInfoTab() {
  char buf[96], ip1[20], ip2[20];
  int y = 38;
  if (st.hasInfo) {
    const char *board = "?";
    if (st.board == 0x01) board = "KVM-GO";
    else if (st.board == 0x02) board = "Mini-KVM";
    else if (st.board == 0x03) board = "KeyMod";
    else board = "unknown";
    snprintf(buf, sizeof(buf), "%s fw%u USB:%s LED:%u/%u/%u", board, st.fw, st.usb ? "ON" : "OFF",
             (st.leds >> 1) & 1, (st.leds >> 0) & 1, (st.leds >> 2) & 1);
    putClipped(6, y, buf, st.board == 0x03 ? C_CYAN : C_TXT, C_BG, 38);
  } else {
    const char *t = "KeyMod ready (0x01 info N/A fw)";
    if (infoQState[1] == 2) t = "KeyMod ready (0x01 info unsupported)";
    else if (infoQState[1] == 3) t = "KeyMod ready (0x01 info no reply)";
    putClipped(6, y, t, infoQState[1] >= 2 ? C_AMBER : C_CYAN, C_BG, 38);
  }
  y += 12;

  // BLE-Eth capability reported by INFO 0x1F: ver, maxconn, maxfrag, features
  if (KM.ethInfoLen >= 5) {
    uint16_t mf = (uint16_t)((KM.ethInfo[2] << 8) | KM.ethInfo[3]);
    uint8_t f = KM.ethInfo[4];
    snprintf(buf, sizeof(buf), "BLE-Eth v%u c%u f%u [%s%s%s%s]", KM.ethInfo[0], KM.ethInfo[1], mf,
             (f & 1) ? "Tun " : "-- ", (f & 2) ? "SSH " : "-- ", (f & 4) ? "Ack " : "-- ", (f & 8) ? "Win" : "---");
    putClipped(6, y, buf, (f & 1) ? C_GRN : C_AMBER, C_BG, 38);
  } else {
    put(6, y, "BLE-Eth: no 0x1F reply yet", C_DIM);
  }
  y += 12;

  if (KM.defaultAt) {
    snprintf(buf, sizeof(buf), "Saved target %u.%u.%u.%u:%u %s", KM.defaultTarget[0], KM.defaultTarget[1],
             KM.defaultTarget[2], KM.defaultTarget[3], KM.defaultPort, KM.defaultEnabled ? "ON" : "OFF");
    putClipped(6, y, buf, C_DIM, C_BG, 38);
  } else {
    put(6, y, "Saved target: querying...", C_DIM);
  }
  y += 12;

  if (st.hasBonds) {
    snprintf(buf, sizeof(buf), "BLE bond  : %u / %u slot(s) used", st.bondCnt, st.bondMax);
    putClipped(6, y, buf, C_TXT, C_BG, 38);
  } else {
    putClipped(6, y, infoQueryText(0, "BLE bond  : "), infoQueryColor(0), C_BG, 38);
  }
  y += 12;
  if (st.hasEcm) {
    ipToStr(st.ecm, ip1, sizeof(ip1));
    ipToStr(st.ecm + 12, ip2, sizeof(ip2));
    snprintf(buf, sizeof(buf), "ECM %s -> %s", ip1, ip2);
    putClipped(6, y, buf, C_DIM, C_BG, 38);
  } else {
    putClipped(6, y, infoQueryText(2, "ECM IP    : "), infoQueryColor(2), C_BG, 38);
  }

  D.fillRect(0, 108, 240, 27, C_BAR);
  put(4, 110, "s:bonds e:ECM -/=:vol 0:mute p:play", C_DIM, C_BAR);
  put(4, 121, "[:prev ]:next k/j:bright 1-5:tabs", C_DIM, C_BAR);
}

static void putClipped(int x, int y, const String &s, uint16_t fg, uint16_t bg, int maxChars) {
  String t = s;
  if (t.length() > maxChars) t = t.substring(0, maxChars);
  put(x, y, t.c_str(), fg, bg);
}

static void putWrapped(int x, int y, const String &s, uint16_t fg, uint16_t bg, int maxChars, int maxLines,
                       int lineH = 10) {
  int n = (int)s.length();
  int pos = 0;
  for (int l = 0; l < maxLines && pos < n; l++) {
    String part = s.substring(pos, pos + maxChars);
    part.replace("\r", " ");
    part.replace("\n", " ");
    put(x, y + l * lineH, part.c_str(), fg, bg);
    pos += maxChars;
  }
}

static String sshMask(int n) {
  String m;
  for (int i = 0; i < n; i++) m += '*';
  return m;
}

static void drawTermScrollbar() {
  int off = term.scrollOffset();
  if (off <= 0) return;
  int hist = term.historyCount();
  int total = hist + Terminal::ROWS;
  int trackY = 15;
  int trackH = Terminal::ROWS * 8;
  int thumbH = trackH * Terminal::ROWS / total;
  if (thumbH < 6) thumbH = 6;
  int topLine = hist - off;
  int thumbY = trackY + (hist > 0 ? (trackH - thumbH) * topLine / hist : 0);
  D.fillRect(238, trackY, 2, trackH, C_BAR);
  D.fillRect(238, thumbY, 2, thumbH, C_AMBER);
}

static void drawSshToast() {
  if (!sshToast.length()) return;
  if (millis() - sshToastAt > 1800) {
    sshToast = "";
    return;
  }
  int w = sshToast.length() * 6 + 8;
  int x = 236 - w - 4;
  if (x < 4) x = 4;
  D.fillRect(x, 121, w, 13, C_BAR);
  D.drawRect(x, 121, w, 13, C_AMBER);
  put(x + 4, 124, sshToast.c_str(), C_AMBER, C_BAR);
}

static void drawSshTerminalView() {
  uint32_t now = millis();
  bool cursorOn = ((now / 500) & 1) != 0;
  SshClient::State s = SSH.state();
  char buf[96];

  if (sshOffline) {
    term.render(D, 0, 15, C_TXT, C_BG, cursorOn);
    drawTermScrollbar();
    drawSshToast();
    return;
  }

  term.render(D, 0, 15, C_TXT, C_BG, s == SshClient::Connected && cursorOn);
  drawTermScrollbar();

  if (s == SshClient::Connecting || s == SshClient::Handshake || s == SshClient::Auth ||
      s == SshClient::Opening) {
    D.fillRect(14, 46, 212, 50, C_BAR);
    D.drawRect(14, 46, 212, 50, C_CYAN);
    put(22, 54, SSH.stateText(), C_CYAN, C_BAR);
    snprintf(buf, sizeof(buf), "%.28s:%u", sshHost.c_str(), (unsigned)sshPort.toInt());
    put(22, 67, buf, C_TXT, C_BAR);
    static const char dots[] = "....";
    int nd = 1 + (int)((now / 400) % 4);
    snprintf(buf, sizeof(buf), "%.*s", nd, dots);
    put(204, 54, buf, C_AMBER, C_BAR);
    put(22, 81, "Ctrl+]:hide  Fn+`:cancel", C_DIM, C_BAR);
  } else if (s == SshClient::Unsupported) {
    D.fillRect(4, 32, 232, 86, C_BAR);
    D.drawRect(4, 32, 232, 86, C_AMBER);
    put(12, 39, "SSH unavailable", C_AMBER, C_BAR);
    put(12, 53, "KeyMod fw lacks BLE-Eth tunnel", C_TXT, C_BAR);
    put(12, 65, "reply 0xD0: cmd unsupported", C_TXT, C_BAR);
    put(12, 79, "Update KeyMod firmware for SSH.", C_CYAN, C_BAR);
    put(12, 98, "Fn+`: back", C_DIM, C_BAR);
    put(96, 98, "o: local echo test", C_DIM, C_BAR);
  } else if (s == SshClient::Error) {
    D.fillRect(4, 32, 232, 86, C_BAR);
    D.drawRect(4, 32, 232, 86, C_RED);
    put(12, 39, "SSH connection failed", C_RED, C_BAR);
    putWrapped(12, 53, String(SSH.lastError()), C_TXT, C_BAR, 35, 3, 10);
    put(12, 98, "Fn+`: back", C_DIM, C_BAR);
    put(96, 98, "o: local echo test", C_DIM, C_BAR);
  } else if (s == SshClient::Closed) {
    D.fillRect(0, 120, 240, 15, C_BAR);
    put(4, 124, "Closed  Fn+`:back", C_AMBER, C_BAR);
    put(142, 124, "o:local test", C_DIM, C_BAR);
  }
  drawSshToast();
}

static void drawSshTab() {
  char buf[112];
  if (sshView) {
    drawSshTerminalView();
    return;
  }

  put(6, 35, "SSH over BLE-Eth", C_CYAN);
  if (sshSetupMsg.length())
    putClipped(126, 35, sshSetupMsg, C_RED, C_BG, 19);
  else if (SSH.state() == SshClient::Connected) {
    uint16_t sc;
    const char *sl = sshShortLabel(sc);
    putClipped(150, 35, sl, C_GRN, C_BG, 15);
  } else if (SSH.lastError()[0] && SSH.state() != SshClient::Idle)
    putClipped(126, 35, String(SSH.lastError()), C_AMBER, C_BG, 19);
  else
    put(126, 35, "ready", C_DIM);

  const int ys[4] = {47, 59, 71, 83};
  const char *labels[4] = {"Host", "Port", "User", "Pass"};
  String vals[4] = {sshHost, sshPort, sshUser, sshMask(sshPass.length())};
  for (int i = 0; i < 4; i++) {
    bool sel = (sshSel == i);
    uint16_t bg = sel ? C_SELBG : C_BG;
    if (sel) D.fillRect(0, ys[i] - 1, 240, 11, C_SELBG);
    snprintf(buf, sizeof(buf), "%c %-4s:", sel ? '>' : ' ', labels[i]);
    put(4, ys[i], buf, sel ? C_TXT : C_DIM, bg);
    String v = vals[i];
    if (sshEdit && sel) v += '_';
    putClipped(46, ys[i], v, sel ? C_TXT : C_CYAN, bg, 31);
  }

  bool csel = (sshSel == 4);
  if (csel) D.fillRect(0, 96, 240, 11, C_SELBG);
  snprintf(buf, sizeof(buf), "%c Connect  %.18s:%s", csel ? '>' : ' ', sshHost.c_str(), sshPort.c_str());
  put(4, 97, buf, csel ? C_TXT : C_GRN, csel ? C_SELBG : C_BG);

  bool osel = (sshSel == 5);
  if (osel) D.fillRect(0, 107, 240, 11, C_SELBG);
  snprintf(buf, sizeof(buf), "%c Local echo test (no SSH)", osel ? '>' : ' ');
  put(4, 108, buf, osel ? C_TXT : C_AMBER, osel ? C_SELBG : C_BG);

  D.fillRect(0, 120, 240, 15, C_BAR);
  if (sshEdit)
    put(4, 123, "Enter:done Fn+`:cancel BS:del", C_DIM, C_BAR);
  else
    put(4, 123, "w/s:sel Enter:edit c:connect o:local", C_DIM, C_BAR);
}

static const char *agentPhaseText() {
  switch (agentPhase) {
    case AgentPhase::Input: return "Input";
    case AgentPhase::Recording: return "Recording";
    case AgentPhase::Transcribing: return "Transcribing";
    case AgentPhase::Planning: return "Planning...";
    case AgentPhase::Plan: return "Plan - approve?";
    case AgentPhase::Running: return "Running...";
    case AgentPhase::Done: return "Done";
    case AgentPhase::Error: return "Failed";
    case AgentPhase::Config: return "LLM config";
    case AgentPhase::WifiConfig: return "WiFi config";
  }
  return "?";
}

static void drawAgentSource(int y, int minX = 0) {
  String src = agentSource;
  if (src.length() == 0) return;
  int maxc = (238 - minX) / 6;
  if (maxc < 1) return;
  if ((int)src.length() > maxc) src = src.substring(0, maxc);
  put(238 - src.length() * 6, y, src.c_str(), C_DIM);
}

static void drawCfgField(bool sel, bool editing, int y, const char *label, const String &val, bool secret,
                         const char *emptyText = "(empty)") {
  uint16_t bg = sel ? C_SELBG : C_BG;
  if (sel) D.fillRect(0, y - 1, 240, 10, C_SELBG);
  char lb[24];
  snprintf(lb, sizeof(lb), "%c %s:", sel ? '>' : ' ', label);
  put(4, y, lb, sel ? C_TXT : C_DIM, bg);
  String v = val;
  if (secret) {
    // never show secrets in clear, even while editing
    v = "";
    for (unsigned i = 0; i < val.length(); i++) v += '*';
  }
  if (v.length() == 0) v = emptyText;
  if (sel && editing) v += "_";
  putClipped(78, y, v, sel ? C_TXT : C_CYAN, bg, 27);
}

static void drawAgentCfgField(int row, int y, const char *label, const String &val, bool secret,
                              const char *emptyText = "(empty)") {
  drawCfgField(agentCfgSel == row, agentCfgEdit, y, label, val, secret, emptyText);
}

static const int AGENT_RAW_COLS = 38;
static const int AGENT_RAW_LINES = 8;

// Wraps arbitrary text (including embedded newlines/tabs/control bytes) into
// fixed-width display lines. Shared by the raw reply viewer and the live
// streaming view.
static void agentWrapRaw(const String &raw, int cols, std::vector<String> &lines) {
  lines.clear();
  String cur = "";
  int n = (int)raw.length();
  for (int i = 0; i < n; i++) {
    char c = raw[i];
    if (c == '\r') continue;
    if (c == '\n') {
      lines.push_back(cur);
      cur = "";
      continue;
    }
    if (c == '\t' || (uint8_t)c < 0x20) c = ' ';
    cur += c;
    if ((int)cur.length() >= cols) {
      lines.push_back(cur);
      cur = "";
    }
  }
  if (cur.length() || n == 0) lines.push_back(cur);
}

// Tolerant reader for a JSON string value starting at s[i] == '"'. Returns the
// decoded text; a truncated tail (while streaming) is returned as-is.
static String jsonReadStrTol(const String &s, int &i) {
  String out;
  if (i < (int)s.length() && s[i] == '"') i++;
  while (i < (int)s.length()) {
    char c = s[i++];
    if (c == '"') break;
    if (c == '\\') {
      if (i >= (int)s.length()) break;
      char e = s[i++];
      switch (e) {
        case 'n': out += '\n'; break;
        case 't': out += ' '; break;
        case 'r': break;
        case 'u': {
          if (i + 4 > (int)s.length()) return out;
          unsigned code = 0;
          bool ok = true;
          for (int k = 0; k < 4; k++) {
            char h = s[i + k];
            code <<= 4;
            if (h >= '0' && h <= '9') code |= (unsigned)(h - '0');
            else if (h >= 'a' && h <= 'f') code |= (unsigned)(h - 'a' + 10);
            else if (h >= 'A' && h <= 'F') code |= (unsigned)(h - 'A' + 10);
            else {
              ok = false;
              break;
            }
          }
          if (!ok) return out;  // partial \uXXXX: the next repaint retries
          i += 4;
          if (code < 0x80) {
            out += (char)code;
          } else if (code < 0x800) {
            out += (char)(0xC0 | (code >> 6));
            out += (char)(0x80 | (code & 0x3F));
          } else {
            out += (char)(0xE0 | (code >> 12));
            out += (char)(0x80 | ((code >> 6) & 0x3F));
            out += (char)(0x80 | (code & 0x3F));
          }
          break;
        }
        default: out += e; break;
      }
    } else {
      out += c;
    }
  }
  return out;
}

// Finds "key": "value" in a JSON fragment. Partial values are returned as-is.
static bool jsonKeyStrTol(const String &obj, const char *key, String &out) {
  String pat = String("\"") + key + "\"";
  int p = obj.indexOf(pat);
  while (p >= 0) {
    int i = p + pat.length();
    while (i < (int)obj.length() && (obj[i] == ' ' || obj[i] == '\n' || obj[i] == '\r' || obj[i] == '\t')) i++;
    if (i < (int)obj.length() && obj[i] == ':') {
      i++;
      while (i < (int)obj.length() && (obj[i] == ' ' || obj[i] == '\n' || obj[i] == '\r' || obj[i] == '\t')) i++;
      if (i < (int)obj.length() && obj[i] == '"') {
        out = jsonReadStrTol(obj, i);
        return true;
      }
    }
    p = obj.indexOf(pat, p + 1);
  }
  return false;
}

// Renders one plan step object as a readable line, wrapped to cols with a
// hanging indent:
//   1. type  "text to type"
//   2. macro hello
//   3. ssh   uname -a
//   4. ping  192.168.20.2
// Returns false while the object is still too incomplete to show anything.
static bool planStepLines(const String &obj, int idx, int cols, std::vector<String> &out) {
  String action, text, name, cmd, keys;
  jsonKeyStrTol(obj, "action", action);
  action.trim();
  action.toLowerCase();
  jsonKeyStrTol(obj, "text", text);
  if (!jsonKeyStrTol(obj, "name", name)) jsonKeyStrTol(obj, "macro", name);
  if (!jsonKeyStrTol(obj, "cmd", cmd)) jsonKeyStrTol(obj, "command", cmd);
  if (!jsonKeyStrTol(obj, "keys", keys)) jsonKeyStrTol(obj, "combo", keys);
  if (action.length() == 0) {
    // streaming: the action key may arrive after its argument
    if (text.length()) action = "type";
    else if (name.length()) action = "run";
    else if (cmd.length()) action = "ssh";
    else if (keys.length()) action = "key";
    else return false;
  }
  String verb, arg;
  if (action == "type" || action == "hid" || action == "type_text") {
    if (text.length() == 0) return false;
    verb = "type ";
    arg = String("\"") + text + "\"";
  } else if (action == "run" || action == "macro") {
    if (name.length() == 0) return false;
    verb = "macro";
    arg = name;
  } else if (action == "ssh" || action == "shell") {
    if (cmd.length() == 0) return false;
    verb = "ssh  ";
    arg = cmd;
  } else if (action == "key" || action == "keys" || action == "shortcut" || action == "hotkey") {
    if (keys.length() == 0) return false;
    verb = "key  ";
    arg = keys;
  } else if (action == "ping") {
    verb = "ping ";
    arg = "192.168.20.2";
  } else if (action.length() < 6) {
    return false;  // partial action word still streaming in
  } else {
    verb = "?    ";
    arg = action;
  }
  arg.replace("\n", " ");
  arg.replace("\r", " ");
  arg.replace("\t", " ");
  char head[24];
  snprintf(head, sizeof(head), "%2d. %s ", idx, verb.c_str());
  String prefix = head;
  String pad = "";
  for (size_t k = 0; k < prefix.length(); k++) pad += ' ';
  String cur = prefix;
  for (int i = 0; i < (int)arg.length(); i++) {
    if ((int)cur.length() >= cols) {
      out.push_back(cur);
      cur = pad;
    }
    cur += arg[i];
  }
  if (cur.length() > pad.length()) out.push_back(cur);
  return true;
}

// Renders a plan reply ({"title":"...","steps":[...]}, a legacy plain array
// or a single step object) as display lines. Works on partially streamed
// JSON as well. Returns false when nothing renderable has arrived yet.
static bool planJsonRenderLines(const String &raw, int cols, std::vector<String> &out) {
  out.clear();
  const String &s = raw;
  String title;
  jsonKeyStrTol(s, "title", title);
  title.trim();
  title.replace("\n", " ");
  title.replace("\r", " ");
  if (title.length() > 60) title = title.substring(0, 60);

  int scanFrom = -1;
  int sk = s.indexOf("\"steps\"");
  int ob = s.indexOf('{');
  int lb = s.indexOf('[');
  if (sk >= 0) {
    int b = s.indexOf('[', sk);
    if (b >= 0) scanFrom = b + 1;
  }
  if (scanFrom < 0) {
    if (ob >= 0 && (lb < 0 || lb > ob)) scanFrom = ob;  // single step object
    else if (lb >= 0) scanFrom = lb + 1;                // legacy ["step", ...]
  }
  std::vector<String> stepLines;
  if (scanFrom >= 0) {
    int i = scanFrom;
    while (i < (int)s.length()) {
      char c = s[i];
      if (c == '{') {
        int st = i;
        int j = i + 1;
        bool inStr = false;
        int depth = 1;
        while (j < (int)s.length()) {
          char d = s[j];
          if (inStr) {
            if (d == '\\') j++;
            else if (d == '"') inStr = false;
          } else {
            if (d == '"') inStr = true;
            else if (d == '{') depth++;
            else if (d == '}') {
              depth--;
              if (depth == 0) break;
            }
          }
          j++;
        }
        String obj;
        if (j < (int)s.length()) {
          obj = s.substring(st, j + 1);
          i = j + 1;
        } else {
          obj = s.substring(st);  // truncated object while streaming
          i = (int)s.length();
        }
        planStepLines(obj, (int)stepLines.size() + 1, cols, stepLines);
      } else if (c == ']') {
        break;
      } else {
        i++;
      }
    }
  }
  if (title.length() || stepLines.size()) {
    String head = "[plan]";
    if (title.length()) head += String(" ") + title;
    std::vector<String> headWrapped;
    agentWrapRaw(head, cols, headWrapped);
    for (size_t i = 0; i < headWrapped.size(); i++) out.push_back(headWrapped[i]);
    for (size_t i = 0; i < stepLines.size(); i++) out.push_back(stepLines[i]);
    return true;
  }
  return false;
}

// Flattens the assistant replies (plan / summary / error) into wrapped
// display lines for the in-screen LLM reply viewer. The plan JSON is rendered
// as title + step lines, never as raw JSON.
static void agentRawDocLines(std::vector<String> &lines) {
  lines.clear();
  auto add = [&](const String &raw) {
    std::vector<String> part;
    agentWrapRaw(raw, AGENT_RAW_COLS, part);
    for (size_t i = 0; i < part.size(); i++) lines.push_back(part[i]);
  };
  bool have = false;
  if (LLM.lastPlanRaw.length()) {
    std::vector<String> part;
    if (planJsonRenderLines(LLM.lastPlanRaw, AGENT_RAW_COLS, part)) {
      for (size_t i = 0; i < part.size(); i++) lines.push_back(part[i]);
    } else if (LLM.lastPlanLabels.size()) {
      String head = "[plan]";
      if (LLM.lastPlanTitle.length()) head += String(" ") + LLM.lastPlanTitle;
      lines.push_back(head);
      for (size_t i = 0; i < LLM.lastPlanLabels.size(); i++) {
        String ln = String("  ") + String((unsigned)(i + 1)) + ". " + LLM.lastPlanLabels[i];
        add(ln);
      }
    } else {
      // a non-JSON reply (e.g. prose instead of a plan): show it as text
      lines.push_back("[plan]");
      add(LLM.lastPlanRaw);
    }
    have = true;
  }
  if (LLM.lastSummaryRaw.length()) {
    if (have) lines.push_back("");
    lines.push_back("[summary]");
    add(LLM.lastSummaryRaw);
    have = true;
  }
  if (LLM.lastError.length()) {
    if (have) lines.push_back("");
    lines.push_back("[llm error]");
    add(LLM.lastError);
    have = true;
  }
  if (!have) {
    lines.push_back("(no LLM reply yet)");
    lines.push_back("");
    add(String("source: ") + agentSource);
  }
}

static void drawAgentRawView() {
  char buf[48];
  put(6, 36, "Agent: LLM reply", C_CYAN);
  drawAgentSource(36, 6 + 17 * 6 + 6);
  std::vector<String> lines;
  agentRawDocLines(lines);
  int total = (int)lines.size();
  int maxScroll = total > AGENT_RAW_LINES ? total - AGENT_RAW_LINES : 0;
  if (agentRawScroll < 0) agentRawScroll = 0;
  if (agentRawScroll > maxScroll) agentRawScroll = maxScroll;
  int y = 47;
  for (int i = 0; i < AGENT_RAW_LINES; i++) {
    int idx = agentRawScroll + i;
    if (idx >= total) break;
    uint16_t c = C_TXT;
    if (lines[idx].startsWith("[plan]") || lines[idx].startsWith("[summary]")) c = C_DIM;
    else if (lines[idx].startsWith("[llm error]")) c = C_RED;
    putClipped(6, y, lines[idx], c, C_BG, AGENT_RAW_COLS);
    y += 9;
  }
  D.fillRect(0, 120, 240, 15, C_BAR);
  put(4, 123, "w/s:scroll Fn+`:back", C_DIM, C_BAR);
  if (total > 0) {
    int last = agentRawScroll + AGENT_RAW_LINES;
    if (last > total) last = total;
    snprintf(buf, sizeof(buf), "%d-%d/%d", agentRawScroll + 1, last, total);
    put(236 - (int)strlen(buf) * 6, 123, buf, C_DIM, C_BAR);
  }
}

// Live view while the LLM streams the plan: the incoming JSON is rendered as
// title + step lines as it arrives (tail-followed), with a blinking cursor,
// byte/token counters and a spinner in the footer.
static void drawAgentPlanning() {
  char buf[64];
  bool blink = ((millis() / 400) & 1) != 0;
  put(6, 36, "Agent: planning...", C_AMBER);
  drawAgentSource(36, 6 + 19 * 6 + 6);
  std::vector<String> lines;
  bool rendered = false;
  if (LLM.liveRaw.length()) {
    rendered = planJsonRenderLines(LLM.liveRaw, AGENT_RAW_COLS, lines);
    // tolerate a model that precedes the JSON with prose / a code fence
    if (!rendered && LLM.liveRaw.indexOf('{') < 0 && LLM.liveRaw.indexOf('[') < 0) {
      agentWrapRaw(LLM.liveRaw, AGENT_RAW_COLS, lines);
      rendered = lines.size() > 0 && lines[0].length() > 0;
    }
  }
  int total = (int)lines.size();
  int first = total > AGENT_RAW_LINES ? total - AGENT_RAW_LINES : 0;
  int y = 47;
  if (LLM.liveRaw.length() == 0) {
    put(6, y, "Waiting for first token...", C_DIM);
  } else if (!rendered || total == 0) {
    put(6, y, "Rendering plan...", C_DIM);
  } else {
    for (int i = first; i < total && i - first < AGENT_RAW_LINES; i++) {
      String ln = lines[i];
      if (blink && i == total - 1) ln += "_";
      putClipped(6, y, ln, i == 0 ? C_DIM : C_TXT, C_BG, AGENT_RAW_COLS);
      y += 9;
    }
  }
  D.fillRect(0, 120, 240, 15, C_BAR);
  snprintf(buf, sizeof(buf), "stream %uB %lu tok", (unsigned)LLM.liveRaw.length(), (unsigned long)LLM.liveChunks);
  put(4, 123, buf, C_DIM, C_BAR);
  const char spin[] = "|/-\\";
  char sp[2] = {spin[(millis() / 150) & 3], 0};
  put(234, 123, sp, C_AMBER, C_BAR);
}

static void drawAgentTab() {
  char buf[140];
  if (agentPhase == AgentPhase::Input) {
    put(6, 35, "Agent (LLM planner)", C_CYAN);
    String mt = LLM.isMock() ? String("mock") : LLM.model;
    if (mt.length() > 14) mt = mt.substring(0, 14);
    put(238 - mt.length() * 6, 35, mt.c_str(), LLM.isMock() ? C_AMBER : C_GRN);

    // six rows at 10 px pitch: 0 Task, 1 Target OS, 2 Plan, 3 Voice, 4 LLM cfg, 5 WiFi cfg
    int y = 44;
    bool sel0 = (agentSel == 0);
    uint16_t bg0 = sel0 ? C_SELBG : C_BG;
    if (sel0) D.fillRect(0, y, 240, 10, C_SELBG);
    put(4, y + 2, sel0 ? "> Task:" : "  Task:", sel0 ? C_TXT : C_DIM, bg0);
    String tv = agentTask;
    if (agentEdit) tv += "_";
    if (tv.length() == 0 && !agentEdit) tv = "(empty)";
    putClipped(46, y + 2, tv, sel0 ? C_TXT : C_CYAN, bg0, 31);

    y += 10;
    bool sel1 = (agentSel == 1);
    uint16_t bg1 = sel1 ? C_SELBG : C_BG;
    if (sel1) D.fillRect(0, y, 240, 10, C_SELBG);
    put(4, y + 2, sel1 ? "> Target OS:" : "  Target OS:", sel1 ? C_TXT : C_AMBER, bg1);
    String osl = LLM.targetOsLabel();
    put(238 - (int)osl.length() * 6, y + 2, osl.c_str(), sel1 ? C_TXT : C_CYAN, bg1);

    y += 10;
    bool sel2 = (agentSel == 2);
    uint16_t bg2 = sel2 ? C_SELBG : C_BG;
    if (sel2) D.fillRect(0, y, 240, 10, C_SELBG);
    put(4, y + 2, sel2 ? "> Plan with LLM" : "  Plan with LLM", sel2 ? C_TXT : C_GRN, bg2);

    y += 10;
    bool sel3 = (agentSel == 3);
    uint16_t bg3 = sel3 ? C_SELBG : C_BG;
    if (sel3) D.fillRect(0, y, 240, 10, C_SELBG);
    put(4, y + 2, sel3 ? "> Voice input (mic)" : "  Voice input (mic)", sel3 ? C_TXT : C_AMBER, bg3);

    y += 10;
    bool sel4 = (agentSel == 4);
    uint16_t bg4 = sel4 ? C_SELBG : C_BG;
    if (sel4) D.fillRect(0, y, 240, 10, C_SELBG);
    snprintf(buf, sizeof(buf), "%c LLM config (%s)", sel4 ? '>' : ' ', LLM.isMock() ? "mock" : "endpoint");
    put(4, y + 2, buf, sel4 ? C_TXT : C_CYAN, bg4);

    y += 10;
    bool sel5 = (agentSel == 5);
    uint16_t bg5 = sel5 ? C_SELBG : C_BG;
    if (sel5) D.fillRect(0, y, 240, 10, C_SELBG);
    String ws = WIFI.gotIp() ? WIFI.ipText()
                             : (WIFI.on() ? String("connecting")
                                          : (WIFI.configured() ? String("off") : String("not set")));
    snprintf(buf, sizeof(buf), "%c WiFi config (%s)", sel5 ? '>' : ' ', ws.c_str());
    putClipped(4, y + 2, buf, sel5 ? C_TXT : C_AMBER, bg5, 39);

    if (agentMsg.length())
      putClipped(6, 108, agentMsg, C_RED, C_BG, 38);
    else {
      String md = String("mode: ") + LLM.modeText();
      putClipped(6, 108, md, C_DIM, C_BG, 38);
    }

    D.fillRect(0, 120, 240, 15, C_BAR);
    if (agentEdit)
      put(4, 123, "Enter:done Fn+`:cancel BS:del", C_DIM, C_BAR);
    else
      put(4, 123, "w/s Enter:ok p:plan m:mic 1-5:tabs", C_DIM, C_BAR);
    return;
  }

  if (agentPhase == AgentPhase::Recording) {
    uint32_t ms = VOICE.durMs();
    put(6, 35, "Listening... (mic)", C_RED);
    snprintf(buf, sizeof(buf), "%lu.%lus / %lus", (unsigned long)(ms / 1000), (unsigned long)((ms % 1000) / 100),
             (unsigned long)(VoiceClient::MAX_MS / 1000));
    put(238 - (int)strlen(buf) * 6, 35, buf, C_AMBER);
    put(6, 54, "Speak your task now", C_TXT);
    // level meter: 24 segments, 0..15 maps to half/full lit
    int lv = (int)VOICE.level();
    for (int i = 0; i < 24; i++) {
      bool on = (i * 16 / 24) < lv + 1 && lv > 0;
      uint16_t c = on ? (i > 18 ? C_RED : (i > 12 ? C_AMBER : C_GRN)) : C_BAR;
      D.fillRect(12 + i * 9, 72, 7, 12, c);
    }
    String rh = VOICE.viaWifi() ? String("Streaming to STT over WiFi, then auto-planned. Enter: stop  Fn+`: cancel")
                                : String("Streamed to host STT bridge, then auto-planned. Enter: stop  Fn+`: cancel");
    putWrapped(6, 92, rh, C_DIM, C_BG, 38, 2, 10);
    D.fillRect(0, 120, 240, 15, C_BAR);
    snprintf(buf, sizeof(buf), "rec %lu.%lukB  %s  Enter:stop", (unsigned long)(VOICE.bytes() / 1000),
             (unsigned long)((VOICE.bytes() % 1000) / 100), VOICE.viaWifi() ? "wifi" : "usb");
    put(4, 123, buf, C_DIM, C_BAR);
    recUiPainted = true;
    return;
  }

  if (agentPhase == AgentPhase::Transcribing) {
    const char spin[] = "|/-\\";
    char sp[2] = {spin[(millis() / 150) & 3], 0};
    snprintf(buf, sizeof(buf), "Transcribing... %s", sp);
    put(6, 35, buf, C_CYAN, C_BG);
    snprintf(buf, sizeof(buf), "sent %lu.%lukB audio (%lu.%lus)", (unsigned long)(VOICE.bytes() / 1000),
             (unsigned long)((VOICE.bytes() % 1000) / 100), (unsigned long)(VOICE.durMs() / 1000),
             (unsigned long)((VOICE.durMs() % 1000) / 100));
    put(6, 58, buf, C_DIM);
    put(6, 76, VOICE.viaWifi() ? "Waiting for WiFi STT reply..." : "Waiting for host STT reply...", C_TXT);
    putWrapped(6, 94, String("Result fills the Task field and is planned automatically."), C_DIM, C_BG, 38, 2, 10);
    D.fillRect(0, 120, 240, 15, C_BAR);
    put(4, 123, VOICE.viaWifi() ? "wifi: /audio/transcriptions" : "host bridge: /audio/transcriptions", C_DIM, C_BAR);
    return;
  }

  if (agentPhase == AgentPhase::Config) {
    put(6, 35, "LLM / STT config (NVS)", C_CYAN);
    put(176, 35, LLM.isMock() ? "mock" : "endpoint", LLM.isMock() ? C_AMBER : C_GRN);
    drawAgentCfgField(0, 46, "API URL", LLM.url, false);
    drawAgentCfgField(1, 55, "Model", LLM.model, false);
    drawAgentCfgField(2, 64, "API Key", LLM.key, true);
    drawAgentCfgField(3, 73, "STT URL", LLM.sttUrl, false, "(auto)");
    drawAgentCfgField(4, 82, "STT Model", LLM.sttModel, false);
    drawAgentCfgField(5, 91, "STT Key", LLM.sttKey, true, "(use API Key)");
    bool ssave = (agentCfgSel == 6);
    if (ssave) D.fillRect(0, 100, 240, 10, C_SELBG);
    put(4, 101, ssave ? "> [ Save & back ]" : "  [ Save & back ]", ssave ? C_TXT : C_GRN, ssave ? C_SELBG : C_BG);
    if (agentMsg.length()) putClipped(6, 112, agentMsg, C_RED, C_BG, 38);
    D.fillRect(0, 120, 240, 15, C_BAR);
    if (agentCfgEdit)
      put(4, 123, "Enter:done Fn+`:cancel BS:del", C_DIM, C_BAR);
    else
      put(4, 123, "w/s:sel Enter:edit/save Fn+`:back", C_DIM, C_BAR);
    return;
  }

  if (agentPhase == AgentPhase::WifiConfig) {
    put(6, 35, "WiFi config (NVS)", C_CYAN);
    String st = WIFI.gotIp() ? WIFI.ipText() : (WIFI.on() ? String("connecting") : String("off"));
    put(238 - (int)st.length() * 6, 35, st.c_str(), WIFI.gotIp() ? C_GRN : (WIFI.on() ? C_AMBER : C_DIM));
    drawCfgField(wifiCfgSel == 0, wifiCfgEdit && wifiCfgSel == 0, 46, "SSID", WIFI.ssid, false);
    drawCfgField(wifiCfgSel == 1, wifiCfgEdit && wifiCfgSel == 1, 55, "Password", WIFI.pass, true, "(open)");
    putClipped(6, 66, String("status: ") + WIFI.statusText(), WIFI.gotIp() ? C_GRN : C_DIM, C_BG, 38);
    putWrapped(6, 78, String("Save applies immediately. Empty SSID disables WiFi (USB bridge fallback)."), C_DIM,
               C_BG, 38, 2, 10);
    bool wsave = (wifiCfgSel == 2);
    if (wsave) D.fillRect(0, 100, 240, 10, C_SELBG);
    put(4, 101, wsave ? "> [ Save & connect ]" : "  [ Save & connect ]", wsave ? C_TXT : C_GRN,
        wsave ? C_SELBG : C_BG);
    if (agentMsg.length()) putClipped(6, 112, agentMsg, C_RED, C_BG, 38);
    D.fillRect(0, 120, 240, 15, C_BAR);
    if (wifiCfgEdit)
      put(4, 123, "Enter:done Fn+`:cancel BS:del", C_DIM, C_BAR);
    else
      put(4, 123, "w/s:sel Enter:edit/save Fn+`:back", C_DIM, C_BAR);
    return;
  }

  if (agentPhase == AgentPhase::Planning) {
    drawAgentPlanning();
    return;
  }

  if (agentRawView) {
    drawAgentRawView();
    return;
  }

  // plan / running / done / error
  uint16_t tc = C_CYAN;
  if (agentPhase == AgentPhase::Running) tc = C_AMBER;
  else if (agentPhase == AgentPhase::Done) tc = C_GRN;
  else if (agentPhase == AgentPhase::Error) tc = C_RED;
  snprintf(buf, sizeof(buf), "Agent: %s", agentPhaseText());
  put(6, 36, buf, tc);
  drawAgentSource(36, 6 + (int)strlen(buf) * 6 + 6);

  bool finished = (agentPhase == AgentPhase::Done || agentPhase == AgentPhase::Error);
  int maxRows = finished ? 4 : 5;
  int stepH = finished ? 10 : 11;
  int n = (int)agentSteps.size();
  int top = 0;
  if (finished) {
    if (n > maxRows) top = n - maxRows;
  } else if (agentPhase == AgentPhase::Running) {
    if (agentIdx >= maxRows) top = agentIdx - maxRows + 1;
  }
  int y = 46;
  for (int i = top; i < n && i < top + maxRows; i++) {
    const AgentStep &st = agentSteps[i];
    char icon = '.';
    uint16_t sc = C_DIM;
    if (st.state == 1) { icon = '>'; sc = C_AMBER; }
    else if (st.state == 2) { icon = '+'; sc = C_GRN; }
    else if (st.state == 3) { icon = 'x'; sc = C_RED; }
    bool cur = (i == agentIdx && (agentPhase == AgentPhase::Running || agentPhase == AgentPhase::Plan));
    String lbl = st.label;
    if (lbl.length() > 34) lbl = lbl.substring(0, 31) + "...";
    snprintf(buf, sizeof(buf), "%c %u. %s", icon, (unsigned)(i + 1), lbl.c_str());
    if (cur) {
      D.fillRect(0, y - 1, 240, 10, C_SELBG);
      put(4, y, buf, C_TXT, C_SELBG);
    } else {
      put(4, y, buf, sc, C_BG);
    }
    y += stepH;
  }

  if (finished) {
    putWrapped(6, 86, agentSummary, agentPhase == AgentPhase::Error ? C_AMBER : C_GRN, C_BG, 38, 2, 10);
    if (agentMsg.length())
      putClipped(6, 107, agentMsg, agentPhase == AgentPhase::Error ? C_RED : C_DIM, C_BG, 38);
  } else {
    if (agentMsg.length())
      putClipped(6, 106, agentMsg, C_RED, C_BG, 38);
    else if (agentPhase == AgentPhase::Plan) {
      String h = agentTitle.length() ? agentTitle : (String("source: ") + agentSource);
      putClipped(6, 106, h, C_DIM, C_BG, 38);
    }
  }

  D.fillRect(0, 120, 240, 15, C_BAR);
  if (agentPhase == AgentPhase::Plan)
    put(4, 123, "Enter/y:ok  v:LLM reply  n:cancel", C_DIM, C_BAR);
  else if (agentPhase == AgentPhase::Running)
    put(4, 123, "Executing...  v:LLM reply", C_DIM, C_BAR);
  else
    put(4, 123, "Enter:new task v:reply c:cfg", C_DIM, C_BAR);
}

static void drawMenu() {
  if (tab == Tab::Ssh && sshView) {
    drawSshTab();
    return;
  }
  drawTabBar();
  switch (tab) {
    case Tab::Macro: drawMacroTab(); break;
    case Tab::Info: drawInfoTab(); break;
    case Tab::Ssh: drawSshTab(); break;
    case Tab::Agent: drawAgentTab(); break;
    default: break;
  }
}

// Draw the current screen into whatever gGfx points at (no panel I/O here).
static void drawContent() {
  recUiPainted = false;
  D.startWrite();
  D.fillScreen(C_BG);
  drawTopBar();
  if (KM.isReady()) {
    if (localMenu)
      drawMenu();
    else
      drawHidScreen();
  } else if (KM.state() == KeyModClient::Connecting || KM.state() == KeyModClient::Bonding ||
             KM.state() == KeyModClient::Discovering) {
    drawConnectScreen();
  } else {
    drawScanScreen();
  }
  D.endWrite();
}

// Render the current screen into the back buffer (no panel I/O here).
static void renderFrame() { drawContent(); }

// Push only the parts of the frame that changed since the last present.
// Tiles are 8x8 px (30x17 grid); dirty tiles on a tile row are merged into one
// horizontal region. A small update (cursor blink, one typed character, the
// status bar) touches a few tiles; if nothing changed the panel is left alone;
// a large change (tab switch) falls back to a single full-frame push.
// FNV-1a digest of one tile in the packed 4bpp frame (bytesPerRow bytes of
// the tile per screen row, FB_STRIDE bytes per screen row).
static uint32_t tileDigest(const uint8_t *p, int bytesPerRow, int h) {
  uint32_t hash = 2166136261u;
  for (int y = 0; y < h; y++) {
    const uint8_t *row = p + y * FB_STRIDE;
    for (int x = 0; x < bytesPerRow; x++) {
      hash ^= row[x];
      hash *= 16777619u;
    }
  }
  return hash;
}

static void presentFrame() {
  const uint8_t *cur = (const uint8_t *)gShotCanvas.getBuffer();
  if (!cur) return;
  const int W = FB_W, H = FB_H, TS = FB_TILE, COLS = FB_COLS, ROWS = FB_ROWS;
  // Tile digests are compared against gTileDigest and updated in place (no
  // duplicate 2 kB array); dirty flags are a 64-byte bitmap.
  static uint8_t dirty[(FB_TILES + 7) / 8];
  memset(dirty, 0, sizeof(dirty));
  int dirtyTiles = 0;
  for (int ty = 0; ty < ROWS; ty++) {
    int y0 = ty * TS, y1 = (y0 + TS < H) ? y0 + TS : H;
    for (int tx = 0; tx < COLS; tx++) {
      int x0 = tx * TS, x1 = (x0 + TS < W) ? x0 + TS : W;
      uint32_t dg = tileDigest(cur + y0 * FB_STRIDE + (x0 >> 1), (x1 - x0) >> 1, y1 - y0);
      int idx = ty * COLS + tx;
      if (!gDigestValid || dg != gTileDigest[idx]) {
        gTileDigest[idx] = dg;
        dirty[idx >> 3] |= (uint8_t)(1u << (idx & 7));
        dirtyTiles++;
      }
    }
  }
  gPushPixels = 0;
  gPushRects = 0;
  if (dirtyTiles == 0) return;  // nothing changed: do not touch the panel
  auto &disp = M5Cardputer.Display;
  disp.startWrite();
  if (!gDigestValid || dirtyTiles * 100 >= ROWS * COLS * 55) {
    // first frame or a large change (tab switch): one full-frame push
    gShotCanvas.pushSprite(&disp, 0, 0);
    gPushPixels = W * H;
    gPushRects = 1;
  } else {
    for (int ty = 0; ty < ROWS; ty++) {
      int runStart = -1;
      for (int tx = 0; tx <= COLS; tx++) {
        int di = ty * COLS + tx;
        bool d = (tx < COLS) && ((dirty[di >> 3] >> (di & 7)) & 1);
        if (d && runStart < 0) runStart = tx;
        if (!d && runStart >= 0) {
          int rx = runStart * TS;
          int rx1 = (tx * TS < W) ? tx * TS : W;
          int y0 = ty * TS, y1 = (y0 + TS < H) ? y0 + TS : H;
          int rw = rx1 - rx, rh = y1 - y0;
          disp.setClipRect(rx, y0, rw, rh);
          gShotCanvas.pushSprite(&disp, 0, 0);  // clipped to the dirty region
          disp.clearClipRect();
          gPushPixels += (uint32_t)rw * rh;
          gPushRects++;
          runStart = -1;
        }
      }
    }
  }
  disp.endWrite();
  gDigestValid = true;
  gPushFrames++;
  gPushTotPx += gPushPixels;
  gPushTotFrames++;
}

// Fast partial repaint of the Recording screen (time, level meter, byte count)
// so the loop keeps feeding the mic capture task every ~20 ms.
static void drawRecordingDynamic() {
  char buf[48];
  uint32_t ms = VOICE.durMs();
  D.fillRect(128, 33, 240 - 128, 13, C_BG);
  snprintf(buf, sizeof(buf), "%lu.%lus / %lus", (unsigned long)(ms / 1000), (unsigned long)((ms % 1000) / 100),
           (unsigned long)(VoiceClient::MAX_MS / 1000));
  put(238 - (int)strlen(buf) * 6, 35, buf, C_AMBER);
  int lv = (int)VOICE.level();
  for (int i = 0; i < 24; i++) {
    bool on = (i * 16 / 24) < lv + 1 && lv > 0;
    uint16_t c = on ? (i > 18 ? C_RED : (i > 12 ? C_AMBER : C_GRN)) : C_BAR;
    D.fillRect(12 + i * 9, 72, 7, 12, c);
  }
  D.fillRect(0, 120, 240, 15, C_BAR);
  snprintf(buf, sizeof(buf), "rec %lu.%lukB  %s  Enter:stop", (unsigned long)(VOICE.bytes() / 1000),
           (unsigned long)((VOICE.bytes() % 1000) / 100), VOICE.viaWifi() ? "wifi" : "usb");
  put(4, 123, buf, C_DIM, C_BAR);
}

static void draw() {
  if (agentPhase == AgentPhase::Recording && recUiPainted) {
    // Only the live parts (time, level meter, byte counter) are redrawn into
    // the back buffer; presentFrame then pushes just those tiles. A full
    // render takes tens of ms and would stall the mic capture task.
    D.startWrite();
    drawRecordingDynamic();
    D.endWrite();
    presentFrame();
    return;
  }
  renderFrame();
  presentFrame();
}

// Called by LlmClient::bridgePost on every streamed token chunk; repaints the
// planning screen at most ~20 Hz so fast streams don't starve the serial read.
static uint32_t llmStreamDrawAt = 0;
static uint32_t llmStreamDraws = 0;
static void onLlmStream(const String &partial) {
  uint32_t now = millis();
  if (llmStreamDrawAt && now - llmStreamDrawAt < 50) return;
  llmStreamDrawAt = now;
  llmStreamDraws++;
  draw();
  Serial.printf("[agent] stream draw #%lu %u bytes\n", (unsigned long)llmStreamDraws, (unsigned)partial.length());
}

// ---------------------------------------------------------------------------
// HID passthrough + protocol helpers
// ---------------------------------------------------------------------------

static void sendZeroKb() {
  uint8_t z[6] = {0, 0, 0, 0, 0, 0};
  KM.sendKeyReport(0, z);
  memset(lastKb, 0, sizeof(lastKb));
}

static void enterLocalMenu() {
  if (!KM.isReady()) return;
  if (!localMenu) {
    sendZeroKb();
    mouseLayer = false;
    mouseToggle = false;
    g0Pending = false;
    mouseBtns = 0;
    localMenu = true;
    dirtyAt = millis();
  }
}

static void enterHidPassthrough() {
  localMenu = false;
  mouseLayer = false;
  mouseToggle = false;
  g0Pending = false;
  mouseBtns = 0;
  memset(lastKb, 0, sizeof(lastKb));
  if (KM.isReady()) sendZeroKb();
  dirtyAt = millis();
}

static void pulseMedia(uint8_t rid, uint8_t b1) {
  if (!KM.isReady()) return;
  KM.sendMedia(rid, b1, 0, 0);
  mediaRelRid = rid;
  mediaRelAt = millis() + 45;
}

// --- gyro mouse helpers (BMI270 via M5Unified's IMU_Class) ---
static void gyroLoadPrefs() {
  Preferences p;
  if (!p.begin("kmcomp", true)) return;
  if (p.isKey("gSens")) {
    float s = p.getFloat("gSens", 14.0f);
    if (s >= 1.0f && s <= 100.0f) gyroSens = s;
  }
  gyroInvX = p.getBool("gInvX", false);
  gyroInvY = p.getBool("gInvY", false);
  p.end();
}

static void gyroSavePrefs() {
  Preferences p;
  if (!p.begin("kmcomp", false)) return;
  p.putFloat("gSens", gyroSens);
  p.putBool("gInvX", gyroInvX);
  p.putBool("gInvY", gyroInvY);
  p.end();
}

static int clampI(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Pointer velocity (px/s) from the current gyro rates (deg/s). Returns false
// when no IMU is available so the caller simply sends nothing.
static bool gyroVelocity(float &vx, float &vy) {
  float gx, gy, gz;
  if (gyroInject) {
    gx = gyroInjGx;
    gy = gyroInjGy;
    gz = gyroInjGz;
  } else if (!M5.Imu.isEnabled() || !M5.Imu.getGyro(&gx, &gy, &gz)) {
    return false;
  }
  (void)gz;  // twisting around the screen normal is ignored
  // yaw about the screen's vertical axis (landscape board frame): positive gy
  // (top edge to the left, CCW seen from above) -> pointer right ("tilt right
  // moves right"). The user asked to reverse the original tilt direction, so
  // the default signs are flipped; ~gyro inv x/y still toggles per axis.
  float rx = (gyroInvX ? -1.0f : 1.0f) * gy;
  // pitch about the width axis: positive gx tilts the top edge towards the
  // user -> pointer down (horizontal was reversed per user request, vertical
  // kept the original direction)
  float ry = (gyroInvY ? -1.0f : 1.0f) * gx;
  if (fabsf(rx) < gyroDeadzone) rx = 0; else rx -= (rx > 0 ? gyroDeadzone : -gyroDeadzone);
  if (fabsf(ry) < gyroDeadzone) ry = 0; else ry -= (ry > 0 ? gyroDeadzone : -gyroDeadzone);
  vx = rx * gyroSens;
  vy = ry * gyroSens;
  return true;
}

static void handleHidPassthrough() {
  uint32_t now = millis();

  // --- mouse layer ---
  // Move: hold Fn+Ctrl (arrows are already on the Fn layer, so Opt+Fn+arrow was
  // an awkward 3-key chord). Clicks/wheel stay on Opt: z/x/c click, w/s wheel.
  // The old Opt+Fn+arrow chord still works as a fallback.
  // G0 side button (BtnA on Cardputer-Adv, GPIO0 active low) latches mouse mode
  // on/off, so tilting can drive the pointer without holding a keyboard chord.
  bool g0 = M5Cardputer.BtnA.isPressed() || g0TapBench;
  if (g0TapBench) g0TapBench = false;
  if (g0 && !g0Prev) {
    if (g0Pending && now - g0PendingAt <= g0DoubleMs) {
      // double click: send an absolute mouse report that puts the pointer at
      // the centre of the target screen (CH9329 0x04, coords 0..4095 -> 2048)
      g0Pending = false;
      bool ok = KM.sendMouseAbs(0, 2048, 2048, 0);
      Serial.printf("[hid] g0 double: abs centre %s\n", ok ? "ok" : "fail");
      lastTx = "mouse";
      dirtyAt = now;
    } else {
      g0Pending = true;
      g0PendingAt = now;
    }
  }
  g0Prev = g0;
  if (g0Pending && now - g0PendingAt > g0DoubleMs) {
    // single click (no second press inside the window): toggle latched mouse mode
    g0Pending = false;
    mouseToggle = !mouseToggle;
    Serial.printf("[hid] mouse mode %s (g0)\n", mouseToggle ? "on" : "off");
    dirtyAt = now;
  }
  bool mouseChord = cur.opt || (cur.fn && cur.ctrl);
  bool mouseActive = mouseToggle || mouseChord;
  if (mouseActive) {
    if (!mouseLayer) {
      mouseLayer = true;
      mouseLayerAt = now;
      sendZeroKb();
      mouseBtns = 0;
      mouseMoveAt = 0;
      gyroAccX = gyroAccY = 0;
      gyroFiltVx = gyroFiltVy = 0;
      gyroLastAt = now;
      dirtyAt = now;
      Serial.printf("[hid] mouse layer on (%s) imu=%d\n",
                    mouseToggle ? "g0" : (cur.opt ? "opt" : "fn+ctrl"), M5.Imu.isEnabled() ? 1 : 0);
    }
    uint8_t btns = 0;
    if (hidNow(0x1D)) btns |= 1;  // z = left
    if (hidNow(0x1B)) btns |= 2;  // x = right
    if (hidNow(0x06)) btns |= 4;  // c = middle
    if (mouseToggle) {
      // latched mouse mode (G0): Ctrl = left click, Opt = right click.
      // Exclude Fn+Ctrl here so the held movement chord does not also click.
      if (cur.ctrl && !cur.fn) btns |= 1;
      if (cur.opt) btns |= 2;
    }
    int dx = 0, dy = 0, wh = 0;
    if (cur.up) dy = -1;
    if (cur.down) dy = 1;
    if (cur.left) dx = -1;
    if (cur.right) dx = 1;
    if (hidNow(0x1A)) wh = 1;   // w
    if (hidNow(0x16)) wh = -1;  // s
    // gyro -> relative pointer motion; ignored for the first 120 ms so the
    // hand motion of pressing the chord itself does not shift the pointer
    int gdx = 0, gdy = 0;
    float dt = (now - gyroLastAt) / 1000.0f;
    gyroLastAt = now;
    if (dt > 0.05f) dt = 0.05f;  // cap after a loop stall
    float vx = 0, vy = 0;
    if (gyroVelocity(vx, vy)) {
      // light exponential smoothing so hand jitter does not make the pointer
      // stutter between reports
      float a = 1.0f - expf(-dt / gyroSmoothTau);
      if (a > 1.0f) a = 1.0f;
      gyroFiltVx += (vx - gyroFiltVx) * a;
      gyroFiltVy += (vy - gyroFiltVy) * a;
      if (now - mouseLayerAt >= 120) {
        gyroAccX += gyroFiltVx * dt;
        gyroAccY += gyroFiltVy * dt;
      }
      // emit at the same cadence as the key-driven moves; keep sub-pixel residue
      if (now - mouseMoveAt >= 20) {
        gdx = clampI((int)gyroAccX, -110, 110);
        gdy = clampI((int)gyroAccY, -110, 110);
        gyroAccX -= gdx;
        gyroAccY -= gdy;
      }
    }
    int sdx = clampI(dx * 10 + gdx, -127, 127);
    int sdy = clampI(dy * 10 + gdy, -127, 127);
    bool moved = (dx || dy || gdx || gdy);
    if (btns != mouseBtns || (wh != 0 && now - mouseMoveAt >= 45) || (moved && now - mouseMoveAt >= 20)) {
      bool ok = KM.sendMouse(btns, (int8_t)sdx, (int8_t)sdy, (int8_t)wh);
      mouseBtns = btns;
      mouseMoveAt = now;
      if (ok) {
        gyroMovedX += sdx;
        gyroMovedY += sdy;
        if (gdx || gdy) gyroReports++;
      }
      lastTx = "mouse";
      dirtyAt = now;
    }
    return;
  }
  if (mouseLayer) {
    mouseLayer = false;
    if (mouseBtns) KM.sendMouse(0, 0, 0, 0);
    mouseBtns = 0;
    gyroAccX = gyroAccY = 0;
    gyroFiltVx = gyroFiltVy = 0;
    memset(lastKb, 0, sizeof(lastKb));
    dirtyAt = now;
    Serial.println("[hid] mouse layer off");
  }

  // --- keyboard ---
  uint8_t keys[6] = {0, 0, 0, 0, 0, 0};
  int n = 0;
  for (uint8_t h : cur.hid) {
    if (n < 6) keys[n++] = h;
  }
  uint8_t rep[8] = {cur.mods, 0, keys[0], keys[1], keys[2], keys[3], keys[4], keys[5]};
  if (memcmp(rep, lastKb, 8) != 0) {
    if (KM.sendKeyReport(cur.mods, keys)) {
      memcpy(lastKb, rep, 8);
      char buf[48];
      snprintf(buf, sizeof(buf), "%02X %02X%02X %02X%02X%02X", cur.mods, keys[0], keys[1], keys[2], keys[3],
               keys[4]);
      lastTx = buf;
      dirtyAt = now;
    }
  }
}

// ---------------------------------------------------------------------------
// input handling
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// Agent tab: local rule-based task planner -> explicit approval -> execute
// ---------------------------------------------------------------------------

static bool parseIp(const String &s, uint8_t out[4]);

static bool parseIp(const String &s, uint8_t out[4]);

static int agentFindMacro(const String &name) {
  const auto &fs = Macros.files();
  for (int i = 0; i < (int)fs.size(); i++) {
    if (fs[i].name == name) return i;
  }
  return -1;
}

static bool agentPlanLocal(String t) {
  agentSteps.clear();
  agentMsg = "";
  t.replace(" then ", ";");
  bool ok = true;
  int start = 0;
  while (start <= (int)t.length()) {
    int semi = t.indexOf(';', start);
    String seg = (semi < 0) ? t.substring(start) : t.substring(start, semi);
    seg.trim();
    if (seg.length()) {
      String low = seg;
      low.toLowerCase();
      AgentStep st;
      st.state = 0;
      if (low.startsWith("type ")) {
        st.kind = 0;
        st.arg = seg.substring(5);
        st.arg.trim();
        if (st.arg.length() == 0) {
          ok = false;
          agentMsg = "Empty type text";
          break;
        }
        st.label = String("HID type: ") + st.arg;
      } else if (low.startsWith("run ") || low.startsWith("macro ")) {
        int sp = seg.indexOf(' ');
        st.kind = 1;
        st.arg = seg.substring(sp + 1);
        st.arg.trim();
        if (agentFindMacro(st.arg) < 0) {
          ok = false;
          agentMsg = String("No macro: ") + st.arg;
          break;
        }
        st.label = String("Macro: ") + st.arg;
      } else if (low.startsWith("ssh ")) {
        st.kind = 2;
        st.arg = seg.substring(4);
        st.arg.trim();
        if (st.arg.length() == 0) {
          ok = false;
          agentMsg = "Empty ssh command";
          break;
        }
        st.label = String("SSH: ") + st.arg;
      } else if (low.startsWith("key ")) {
        String k = low.substring(4);
        k.replace(" ", "");
        bool kvalid = k.length() > 0 && k.length() <= 32 && k[0] != '+' && k[k.length() - 1] != '+' &&
                      k.indexOf("++") < 0;
        for (size_t i2 = 0; kvalid && i2 < k.length(); i2++) {
          char c2 = k[i2];
          if (!((c2 >= 'a' && c2 <= 'z') || (c2 >= '0' && c2 <= '9') || c2 == '+')) kvalid = false;
        }
        if (!kvalid) {
          ok = false;
          agentMsg = "Bad key combo";
          break;
        }
        st.kind = 4;
        st.arg = k;
        st.label = String("HID key: ") + k;
      } else if (low == "ping") {
        st.kind = 3;
        st.arg = "192.168.20.2";
        st.label = "NET_PING 192.168.20.2";
      } else {
        String dm;
        if (LLM.demoMacroFor(seg, dm) && agentFindMacro(dm) >= 0) {
          st.kind = 1;
          st.arg = dm;
          st.label = String("Macro: ") + dm;
        } else {
          st.kind = 0;
          st.arg = seg;
          st.label = String("HID type: ") + st.arg;
        }
      }
      if (agentSteps.size() >= 8) {
        ok = false;
        agentMsg = "Too many steps (max 8)";
        break;
      }
      agentSteps.push_back(st);
    }
    if (semi < 0) break;
    start = semi + 1;
  }
  if (ok && agentSteps.empty()) {
    ok = false;
    agentMsg = "No steps";
  }
  return ok;
}

static void agentPlanTask() {
  agentSteps.clear();
  agentRawView = false;
  agentRawScroll = 0;
  agentMsg = "";
  agentSummary = "";
  agentTitle = "";
  String t = agentTask;
  t.trim();
  if (t.length() == 0) {
    agentMsg = "Task empty";
    agentPhase = AgentPhase::Input;
    dirtyAt = millis();
    return;
  }
  std::vector<LlmStep> ls;
  String src, err;
  bool streamed = !LLM.isMock();
  if (streamed) {
    agentPhase = AgentPhase::Planning;
    agentSource = String("LLM ") + (LLM.model.length() ? LLM.model : String("default"));
    agentMsg = "";
    llmStreamDrawAt = 0;
    llmStreamDraws = 0;
    LLM.liveRaw = "";
    LLM.liveChunks = 0;
    LLM.liveFirstMs = 0;
    LLM.streamCb = onLlmStream;
    draw();
    lastDraw = millis();
  }
  bool ok = LLM.plan(t, src, err, ls);
  LLM.streamCb = nullptr;
  if (streamed) {
    Serial.printf("[agent] stream done: %lu draw(s), %lu token chunk(s), %u raw bytes\n", (unsigned long)llmStreamDraws,
                  (unsigned long)LLM.liveChunks, (unsigned)LLM.liveRaw.length());
    lastDraw = millis();
  }
  if (ok) {
    agentSource = src;
    agentTitle = LLM.lastPlanTitle;
    for (size_t i = 0; i < ls.size(); i++) {
      AgentStep st;
      st.kind = (uint8_t)ls[i].kind;
      st.arg = ls[i].arg;
      st.label = ls[i].label;
      st.state = 0;
      agentSteps.push_back(st);
    }
    agentMsg = "";
    agentPhase = AgentPhase::Plan;
    agentIdx = 0;
    dirtyAt = millis();
    Serial.printf("[agent] plan %u step(s) via %s title='%s' task='%s'\n", (unsigned)agentSteps.size(), agentSource.c_str(),
                  agentTitle.c_str(), t.c_str());
    for (size_t i = 0; i < agentSteps.size(); i++)
      Serial.printf("[agent]   %u %s\n", (unsigned)(i + 1), agentSteps[i].label.c_str());
    return;
  }
  Serial.printf("[agent] LLM plan failed: %s -> local fallback\n", err.c_str());
  agentSource = "local fallback";
  agentMsg = "";
  if (!agentPlanLocal(t)) {
    agentSteps.clear();
    agentSource = "failed";
    agentPhase = AgentPhase::Input;
    dirtyAt = millis();
    Serial.printf("[agent] plan rejected: %s\n", agentMsg.c_str());
    return;
  }
  agentPhase = AgentPhase::Plan;
  agentIdx = 0;
  dirtyAt = millis();
  Serial.printf("[agent] plan %u step(s) via local fallback (llm: %s) task='%s'\n", (unsigned)agentSteps.size(), err.c_str(),
                t.c_str());
  for (size_t i = 0; i < agentSteps.size(); i++)
    Serial.printf("[agent]   %u %s\n", (unsigned)(i + 1), agentSteps[i].label.c_str());
}

static bool agentStartStep() {
  if (agentIdx < 0 || agentIdx >= (int)agentSteps.size()) return false;
  AgentStep &st = agentSteps[agentIdx];
  st.state = 1;
  agentNextAt = 0;
  Serial.printf("[agent] run step %d kind=%u arg='%s'\n", agentIdx + 1, st.kind, st.arg.c_str());
  switch (st.kind) {
    case 0: {  // HID type through the macro engine
      String body = String("type ") + st.arg + "\n";
      if (!Macros.startText("agent-type", body)) {
        st.state = 3;
        agentMsg = Macros.lastError().length() ? Macros.lastError() : "type failed";
        return false;
      }
      return true;
    }
    case 1: {  // run a macro
      int mi = agentFindMacro(st.arg);
      if (mi < 0) {
        st.state = 3;
        agentMsg = "Macro not found";
        return false;
      }
      if (!Macros.startFile(mi)) {
        st.state = 3;
        agentMsg = Macros.lastError().length() ? Macros.lastError() : "macro failed";
        return false;
      }
      return true;
    }
    case 2: {  // SSH command
      if (SSH.state() != SshClient::Connected) {
        st.state = 3;
        agentMsg = "SSH not connected";
        return false;
      }
      String cmd = st.arg + "\r";
      SSH.write((const uint8_t *)cmd.c_str(), cmd.length());
      st.state = 2;
      return true;
    }
    case 3: {  // net ping
      uint8_t ip[4];
      if (!parseIp(st.arg, ip)) {
        st.state = 3;
        agentMsg = "Bad ping IP";
        return false;
      }
      KM.netPing(ip, 2);
      st.state = 2;
      return true;
    }
    case 4: {  // HID key combo through the macro engine
      String body = String("key ") + st.arg + "\n";
      if (!Macros.startText("agent-key", body)) {
        st.state = 3;
        agentMsg = Macros.lastError().length() ? Macros.lastError() : "key failed";
        return false;
      }
      return true;
    }
    default:
      st.state = 3;
      agentMsg = "Unknown step";
      return false;
  }
}

static void agentRunPlan() {
  if (agentSteps.empty()) return;
  agentRawView = false;
  agentRawScroll = 0;
  agentPhase = AgentPhase::Running;
  agentIdx = 0;
  agentNextAt = 0;
  agentMsg = "";
  dirtyAt = millis();
  Serial.println("[agent] approved -> executing");
  agentStartStep();
}

static void agentFinish(bool failed) {
  agentRawView = false;
  int n = (int)agentSteps.size();
  int okN = 0, failN = 0;
  String detail;
  for (int i = 0; i < n; i++) {
    const AgentStep &st = agentSteps[i];
    if (st.state == 2) okN++;
    else if (st.state == 3) failN++;
    detail += String(i + 1) + ". " + st.label + ": " + (st.state == 2 ? "OK" : (st.state == 3) ? "FAILED" : "not run") + "\n";
  }
  agentPhase = failed ? AgentPhase::Error : AgentPhase::Done;
  String sum = String("Summary: ") + okN + "/" + n + " OK";
  if (failN) {
    sum += String(", ") + failN + " failed";
    if (agentMsg.length()) sum += String(" (") + agentMsg + ")";
  }
  agentSummary = sum;
  String llmSum, llmErr;
  bool sok = LLM.summarize(agentTask, sum + "\n" + detail, llmSum, llmErr);
  if (!failed && sok) agentMsg = llmSum;
  Serial.printf("[agent] %s: %s\n", failed ? "FAILED" : "done", sum.c_str());
  if (sok) Serial.printf("[agent] llm summary: %s\n", llmSum.c_str());
  else Serial.printf("[agent] llm summary failed: %s\n", llmErr.c_str());
  dirtyAt = millis();
}

static void agentStartVoice() {
  agentMsg = "";
  // STT config: explicit sttUrl wins, else derive from the chat URL; an empty
  // sttKey falls back to the chat API key. Transport is chosen in VOICE.start:
  // WiFi when connected, else the USB-CDC host bridge.
  String sttUrl = LLM.sttUrl.length() ? LLM.sttUrl : LLM.url;
  String sttKey = LLM.sttKey.length() ? LLM.sttKey : LLM.key;
  String sttModel = LLM.sttModel.length() ? LLM.sttModel : String("whisper-1");
  if (!VOICE.start(sttUrl, sttKey, sttModel, LLM.isMock())) {
    agentMsg = VOICE.lastError.length() ? VOICE.lastError : String("mic unavailable");
    agentPhase = AgentPhase::Input;
    dirtyAt = millis();
    return;
  }
  agentPhase = AgentPhase::Recording;
  dirtyAt = millis();
  const char *tr = LLM.isMock() ? "mock" : (VOICE.viaWifi() ? "wifi" : "bridge");
  Serial.printf("[agent] voice start mode=%s stturl=%s sttmodel=%s\n", tr, sttUrl.c_str(), sttModel.c_str());
}

static void agentStopVoice() {
  agentPhase = AgentPhase::Transcribing;
  dirtyAt = millis();
  draw();
  lastDraw = millis();
  String text, err;
  bool ok = VOICE.finish(text, err);
  if (ok && text.length()) {
    text.replace("\n", " ");
    text.replace("\r", " ");
    if (text.length() > 90) text = text.substring(0, 90);
    agentTask = text;
    agentMsg = "";
    Serial.printf("[agent] voice task='%s'\n", agentTask.c_str());
    agentPlanTask();
    return;
  }
  agentPhase = AgentPhase::Input;
  agentMsg = ok ? String("Empty transcript") : (err.length() ? err : String("STT failed"));
  dirtyAt = millis();
  Serial.printf("[agent] voice failed: %s\n", agentMsg.c_str());
}

static void agentVoiceTick() {
  if (agentPhase != AgentPhase::Recording) return;
  if (tab != Tab::Agent || !localMenu) {  // left the menu while recording
    VOICE.cancel();
    agentPhase = AgentPhase::Input;
    agentMsg = "";
    dirtyAt = millis();
    return;
  }
  int r = VOICE.captureBlock();
  if (r < 0) {
    VOICE.cancel();
    agentPhase = AgentPhase::Input;
    agentMsg = VOICE.lastError.length() ? VOICE.lastError : String("mic error");
    dirtyAt = millis();
    Serial.printf("[agent] voice capture failed: %s\n", agentMsg.c_str());
    return;
  }
  dirtyAt = millis();
  if (r == 0) agentStopVoice();  // max duration reached
}

// Macros / keys that open an application (Spotlight, Windows Run, desktop
// launcher): the new window needs ~1 s to appear and take keyboard focus, so
// the next agent step must wait before typing into it -- otherwise the first
// characters land in Spotlight / the previously focused window (and a typed
// shell command ends up truncated, e.g. an unterminated quote where Enter
// looks ignored).
static bool agentStepLaunchesApp(uint8_t kind, const String &arg) {
  if (kind == 1) {
    return arg == "mac-terminal" || arg == "mac-browser" || arg == "win-terminal" ||
           arg == "win-browser" || arg == "terminal" || arg == "linux-terminal";
  }
  if (kind == 4) {
    return arg == "cmd+space" || arg == "win+r" || arg == "ctrl+alt+t";
  }
  return false;
}

static void agentTick() {
  if (agentPhase == AgentPhase::Recording) {
    agentVoiceTick();
    return;
  }
  if (agentPhase != AgentPhase::Running) return;
  if (agentIdx >= (int)agentSteps.size()) {
    agentFinish(false);
    return;
  }
  AgentStep &st = agentSteps[agentIdx];
  if ((st.kind == 0 || st.kind == 1 || st.kind == 4) && st.state == 1 && !Macros.running()) {
    st.state = 2;
    agentNextAt = 0;
  }
  if (st.state == 3) {
    Serial.printf("[agent] FAILED at step %d: %s\n", agentIdx + 1, agentMsg.c_str());
    agentFinish(true);
    return;
  }
  if (st.state == 2) {
    if (agentNextAt == 0) {
      uint32_t gap = 80;
      if (st.kind >= 2)
        gap = 250;
      else if (agentStepLaunchesApp(st.kind, st.arg))
        gap = 1800;
      agentNextAt = millis() + gap;
      Serial.printf("[agent] step %d done, next in %lu ms\n", agentIdx + 1, (unsigned long)gap);
    }
    if ((int32_t)(millis() - agentNextAt) >= 0) {
      agentNextAt = 0;
      agentIdx++;
      if (agentIdx >= (int)agentSteps.size()) {
        agentFinish(false);
      } else {
        if (!agentStartStep()) {
          Serial.printf("[agent] FAILED at step %d: %s\n", agentIdx + 1, agentMsg.c_str());
          agentFinish(true);
        }
      }
    }
  }
}

static void handleAgentKeys() {
  uint32_t now = millis();
  if (agentPhase == AgentPhase::Recording) {
    if (newFlag(cur.esc, prev.esc)) {
      VOICE.cancel();
      agentPhase = AgentPhase::Input;
      agentMsg = "";
      dirtyAt = now;
      return;
    }
    if (newFlag(cur.enter, prev.enter) || newChar('m')) {
      agentStopVoice();
      dirtyAt = now;
      return;
    }
    return;
  }
  if (agentPhase == AgentPhase::Transcribing) return;
  if (agentPhase == AgentPhase::Config) {
    if (agentCfgEdit) {
      String *f = nullptr;
      int lim = 0;
      switch (agentCfgSel) {
        case 0: f = &LLM.url; lim = 120; break;
        case 1: f = &LLM.model; lim = 40; break;
        case 2: f = &LLM.key; lim = 120; break;
        case 3: f = &LLM.sttUrl; lim = 120; break;
        case 4: f = &LLM.sttModel; lim = 60; break;
        case 5: f = &LLM.sttKey; lim = 120; break;
        default: break;
      }
      if (newFlag(cur.enter, prev.enter)) {
        // URL & model must not be blank; a key that used to be set cannot be cleared by accident
        bool required = false;
        const char *what = "Field";
        switch (agentCfgSel) {
          case 0: required = true; what = "API URL"; break;
          case 1: required = true; what = "Model"; break;
          case 2: required = (agentBackup.length() > 0); what = "API Key"; break;
          case 3: required = false; what = "STT URL"; break;
          case 4: required = true; what = "STT Model"; break;
          case 5: required = false; what = "STT Key"; break;
          default: break;
        }
        if (f && required && f->length() == 0) {
          agentMsg = String(what) + " required";
          dirtyAt = now;
          return;  // stay in edit mode so the user can type or Fn+` to cancel
        }
        agentMsg = "";
        agentCfgEdit = false;
        LLM.save();
        dirtyAt = now;
        return;
      }
      if (newFlag(cur.esc, prev.esc)) {  // cancel: restore pre-edit value
        if (f) *f = agentBackup;
        agentCfgEdit = false;
        agentMsg = "";
        dirtyAt = now;
        return;
      }
      if (!f) {
        agentCfgEdit = false;
        dirtyAt = now;
        return;
      }
      if (newFlag(cur.backspace, prev.backspace)) {
        if (f->length()) f->remove(f->length() - 1);
        dirtyAt = now;
        return;
      }
      for (char c : newChars()) {
        if ((uint8_t)c >= 0x20 && (uint8_t)c < 0x7F && (int)f->length() < lim) *f += c;
      }
      dirtyAt = now;
      return;
    }
    if (newHidKey(0x52) || newChar('w')) {
      agentCfgSel = (agentCfgSel + 6) % 7;
      agentMsg = "";
      dirtyAt = now;
      return;
    }
    if (newHidKey(0x51) || newChar('s')) {
      agentCfgSel = (agentCfgSel + 1) % 7;
      agentMsg = "";
      dirtyAt = now;
      return;
    }
    if (newFlag(cur.enter, prev.enter)) {
      if (agentCfgSel == 6) {
        LLM.save();
        Serial.printf("[llm] saved url=%s model=%s keylen=%u stturl=%s sttmodel=%s sttkeylen=%u mode=%s targetos=%s\n",
                      LLM.url.c_str(), LLM.model.c_str(), (unsigned)LLM.key.length(), LLM.sttUrl.c_str(),
                      LLM.sttModel.c_str(), (unsigned)LLM.sttKey.length(), LLM.modeText().c_str(), LLM.targetOs.c_str());
        agentPhase = AgentPhase::Input;
        agentSel = 4;
        agentMsg = "";
      } else {
        agentCfgEdit = true;
        switch (agentCfgSel) {
          case 0: agentBackup = LLM.url; break;
          case 1: agentBackup = LLM.model; break;
          case 2: agentBackup = LLM.key; LLM.key = ""; break;  // keys: always enter fresh
          case 3: agentBackup = LLM.sttUrl; break;
          case 4: agentBackup = LLM.sttModel; break;
          case 5: agentBackup = LLM.sttKey; LLM.sttKey = ""; break;
          default: break;
        }
        agentMsg = "";
      }
      dirtyAt = now;
      return;
    }
    if (newFlag(cur.esc, prev.esc)) {
      LLM.save();
      agentPhase = AgentPhase::Input;
      agentMsg = "";
      dirtyAt = now;
      return;
    }
    return;
  }

  if (agentPhase == AgentPhase::WifiConfig) {
    if (wifiCfgEdit) {
      String *f = nullptr;
      int lim = 0;
      switch (wifiCfgSel) {
        case 0: f = &WIFI.ssid; lim = 32; break;
        case 1: f = &WIFI.pass; lim = 63; break;
        default: break;
      }
      if (newFlag(cur.enter, prev.enter)) {
        if (wifiCfgSel == 1 && wifiBackup.length() > 0 && WIFI.pass.length() == 0) {
          agentMsg = "Password required";
          dirtyAt = now;
          return;
        }
        agentMsg = "";
        wifiCfgEdit = false;
        dirtyAt = now;
        return;
      }
      if (newFlag(cur.esc, prev.esc)) {  // cancel: restore pre-edit value
        if (f) *f = wifiBackup;
        wifiCfgEdit = false;
        agentMsg = "";
        dirtyAt = now;
        return;
      }
      if (!f) {
        wifiCfgEdit = false;
        dirtyAt = now;
        return;
      }
      if (newFlag(cur.backspace, prev.backspace)) {
        if (f->length()) f->remove(f->length() - 1);
        dirtyAt = now;
        return;
      }
      for (char c : newChars()) {
        if ((uint8_t)c >= 0x20 && (uint8_t)c < 0x7F && (int)f->length() < lim) *f += c;
      }
      dirtyAt = now;
      return;
    }
    if (newHidKey(0x52) || newChar('w')) {
      wifiCfgSel = (wifiCfgSel + 2) % 3;
      agentMsg = "";
      dirtyAt = now;
      return;
    }
    if (newHidKey(0x51) || newChar('s')) {
      wifiCfgSel = (wifiCfgSel + 1) % 3;
      agentMsg = "";
      dirtyAt = now;
      return;
    }
    if (newFlag(cur.enter, prev.enter)) {
      if (wifiCfgSel == 2) {
        if (WIFI.ssid.length() == 0) {
          WIFI.clearConfig();
          Serial.println("[wifi] saved: disabled (empty SSID)");
        } else {
          bool ok = WIFI.connectAndSave(WIFI.ssid, WIFI.pass);
          Serial.printf("[wifi] saved ssid=%s passlen=%u connect=%d state=%s\n", WIFI.ssid.c_str(),
                        (unsigned)WIFI.pass.length(), ok ? 1 : 0, WIFI.statusText().c_str());
        }
        agentPhase = AgentPhase::Input;
        agentSel = 5;
        agentMsg = "";
      } else {
        wifiCfgEdit = true;
        switch (wifiCfgSel) {
          case 0: wifiBackup = WIFI.ssid; break;
          case 1: wifiBackup = WIFI.pass; WIFI.pass = ""; break;  // password: always enter fresh
          default: break;
        }
        agentMsg = "";
      }
      dirtyAt = now;
      return;
    }
    if (newFlag(cur.esc, prev.esc)) {  // cancel: restore pre-enter values
      WIFI.ssid = wifiCfgBackupSsid;
      WIFI.pass = wifiCfgBackupPass;
      agentPhase = AgentPhase::Input;
      agentMsg = "";
      dirtyAt = now;
      return;
    }
    return;
  }

  if (agentPhase == AgentPhase::Input) {
    if (agentEdit) {
      if (newFlag(cur.enter, prev.enter)) {
        agentEdit = false;
        agentMsg = "";
        dirtyAt = now;
        return;
      }
      if (newFlag(cur.esc, prev.esc)) {  // cancel: restore previous task
        agentTask = agentBackup;
        agentEdit = false;
        agentMsg = "";
        dirtyAt = now;
        return;
      }
      if (newFlag(cur.backspace, prev.backspace)) {
        if (agentTask.length()) agentTask.remove(agentTask.length() - 1);
        dirtyAt = now;
        return;
      }
      for (char c : newChars()) {
        if ((uint8_t)c >= 0x20 && (uint8_t)c < 0x7F && agentTask.length() < 90) agentTask += c;
      }
      dirtyAt = now;
      return;
    }
    if (newHidKey(0x52) || newChar('w')) {
      agentSel = (agentSel + 5) % 6;
      agentMsg = "";
      dirtyAt = now;
      return;
    }
    if (newHidKey(0x51) || newChar('s')) {
      agentSel = (agentSel + 1) % 6;
      agentMsg = "";
      dirtyAt = now;
      return;
    }
    if (newChar('1')) {
      enterHidPassthrough();
      return;
    }
    if (newChar('2')) {
      tab = Tab::Macro;
      dirtyAt = now;
      return;
    }
    if (newChar('3')) {
      tab = Tab::Info;
      dirtyAt = now;
      return;
    }
    if (newChar('4')) {
      tab = Tab::Ssh;
      dirtyAt = now;
      return;
    }
    if (newChar('p')) {
      agentPlanTask();
      return;
    }
    if (newChar('m')) {
      agentStartVoice();
      return;
    }
    if (newHidKey(0x28)) {
      if (agentSel == 0) {
        agentEdit = true;
        agentBackup = agentTask;
        agentMsg = "";
        dirtyAt = now;
      } else if (agentSel == 1) {
        LLM.cycleTargetOs();
        Serial.printf("[llm] targetOs=%s saved\n", LLM.targetOs.c_str());
        agentMsg = "";
        dirtyAt = now;
      } else if (agentSel == 2) {
        agentPlanTask();
      } else if (agentSel == 3) {
        agentStartVoice();
      } else if (agentSel == 4) {
        agentPhase = AgentPhase::Config;
        agentCfgSel = 0;
        agentCfgEdit = false;
        agentMsg = "";
        dirtyAt = now;
      } else {
        agentPhase = AgentPhase::WifiConfig;
        wifiCfgSel = 0;
        wifiCfgEdit = false;
        wifiCfgBackupSsid = WIFI.ssid;
        wifiCfgBackupPass = WIFI.pass;
        agentMsg = "";
        dirtyAt = now;
      }
      return;
    }
    return;
  }
  if (agentRawView) {
    if (newChar('v') || newFlag(cur.esc, prev.esc) || newFlag(cur.enter, prev.enter)) {
      agentRawView = false;
      dirtyAt = now;
      return;
    }
    std::vector<String> lines;
    agentRawDocLines(lines);
    int maxScroll = (int)lines.size() > AGENT_RAW_LINES ? (int)lines.size() - AGENT_RAW_LINES : 0;
    if (newHidKey(0x52) || newChar('w')) {
      if (agentRawScroll > 0) agentRawScroll--;
      dirtyAt = now;
      return;
    }
    if (newHidKey(0x51) || newChar('s')) {
      if (agentRawScroll < maxScroll) agentRawScroll++;
      dirtyAt = now;
      return;
    }
    return;
  }
  if (newChar('v')) {  // show the raw LLM reply (plan / summary / error)
    agentRawView = true;
    agentRawScroll = 0;
    dirtyAt = now;
    return;
  }
  if (agentPhase == AgentPhase::Plan) {
    if (newFlag(cur.enter, prev.enter) || newChar('y')) {
      agentRunPlan();
      return;
    }
    if (newFlag(cur.esc, prev.esc) || newChar('n')) {
      agentPhase = AgentPhase::Input;
      agentMsg = "";
      dirtyAt = now;
      return;
    }
    return;
  }
  if (agentPhase == AgentPhase::Running) return;
  // Done / Error
  if (newChar('c')) {
    agentPhase = AgentPhase::Config;
    agentCfgSel = 0;
    agentCfgEdit = false;
    dirtyAt = now;
    return;
  }
  if (newFlag(cur.enter, prev.enter) || newFlag(cur.esc, prev.esc)) {
    agentPhase = AgentPhase::Input;
    agentSteps.clear();
    agentMsg = "";
    agentSummary = "";
    dirtyAt = now;
  }
}

// ---------------------------------------------------------------------------
// SSH tab: setup form + terminal input + local echo test
// ---------------------------------------------------------------------------

static bool parseIp(const String &s, uint8_t out[4]) {
  int a = 0, b = 0, c = 0, d = 0;
  char extra = 0;
  if (sscanf(s.c_str(), "%d.%d.%d.%d%c", &a, &b, &c, &d, &extra) != 4) return false;
  if (a < 0 || a > 255 || b < 0 || b > 255 || c < 0 || c > 255 || d < 0 || d > 255) return false;
  out[0] = (uint8_t)a;
  out[1] = (uint8_t)b;
  out[2] = (uint8_t)c;
  out[3] = (uint8_t)d;
  return true;
}

static String &sshField(int idx) {
  if (idx == 0) return sshHost;
  if (idx == 1) return sshPort;
  if (idx == 2) return sshUser;
  return sshPass;
}

static void sshSendStr(const char *t) { SSH.write((const uint8_t *)t, strlen(t)); }

// --- SSH form persistence (NVS namespace kmcomp, same as the pairing PIN) ---
static bool sshValidPort(const String &s) {
  if (s.length() == 0 || s.length() > 5) return false;
  for (char c : s)
    if (c < '0' || c > '9') return false;
  long v = s.toInt();
  return v >= 1 && v <= 65535;
}

static void sshLoadPrefs() {
  Preferences p;
  if (!p.begin("kmcomp", true)) return;
  String h = p.isKey("sshHost") ? p.getString("sshHost", "") : String("");
  String pt = p.isKey("sshPort") ? p.getString("sshPort", "") : String("");
  String u = p.isKey("sshUser") ? p.getString("sshUser", "") : String("");
  String pw = p.isKey("sshPass") ? p.getString("sshPass", "") : String("");
  p.end();
  uint8_t ip[4];
  if (h.length() && parseIp(h, ip)) {
    if (h == "192.168.20.2" || h == "192.168.11.2") {
      // factory default, or legacy saved default -> use the fixed default
      sshHost = "192.168.20.2";
      sshHostTouched = false;
    } else {
      sshHost = h;
      sshHostTouched = true;
    }
  }
  if (sshValidPort(pt)) sshPort = pt;
  if (u.length() && u.length() <= 40) sshUser = u;
  if (pw.length() && pw.length() <= 40) sshPass = pw;
  Serial.printf("[ssh] prefs load host=%s port=%s user=%s passlen=%u touched=%d\n", sshHost.c_str(), sshPort.c_str(),
                sshUser.c_str(), (unsigned)sshPass.length(), sshHostTouched ? 1 : 0);
}

static void sshSavePrefs() {
  Preferences p;
  if (!p.begin("kmcomp", false)) return;
  p.putString("sshHost", sshHost);
  p.putString("sshPort", sshPort);
  p.putString("sshUser", sshUser);
  p.putString("sshPass", sshPass);
  p.end();
  Serial.printf("[ssh] prefs save host=%s port=%s user=%s passlen=%u\n", sshHost.c_str(), sshPort.c_str(),
                sshUser.c_str(), (unsigned)sshPass.length());
}

// Opt + arrows / wasd: scrollback in the terminal views (returns true if used)
static void sshToastShow(const char *msg) {
  sshToast = msg;
  sshToastAt = millis();
  dirtyAt = sshToastAt;
}

static void sshToggleScrollMode() {
  sshScrollMode = !sshScrollMode;
  sshToastShow(sshScrollMode ? "Opt: scroll" : "Opt: remote");
  Serial.printf("[ssh] opt mode=%s\n", sshScrollMode ? "scroll" : "remote");
}

static bool sshScrollKeys() {
  if (!cur.opt) return false;
  if (!sshOffline && !sshScrollMode) return false;  // mode off: Opt goes to the remote
  bool hit = false;
  if (newFlag(cur.up, prev.up) || newHidKey(0x1A)) {  // Opt+Up / Opt+w
    term.scrollUp(1);
    hit = true;
  }
  if (newFlag(cur.down, prev.down) || newHidKey(0x16)) {  // Opt+Down / Opt+s
    term.scrollDown(1);
    hit = true;
  }
  if (newFlag(cur.left, prev.left) || newHidKey(0x04)) {  // Opt+Left / Opt+a = page up
    term.scrollUp(Terminal::ROWS);
    hit = true;
  }
  if (newFlag(cur.right, prev.right) || newHidKey(0x07)) {  // Opt+Right / Opt+d = page down
    term.scrollDown(Terminal::ROWS);
    hit = true;
  }
  if (newFlag(cur.enter, prev.enter)) {  // Opt+Enter = back to live screen
    term.scrollToBottom();
    hit = true;
  }
  return hit;
}

static void sshStartConnect() {
  uint8_t ip[4];
  if (!parseIp(sshHost, ip)) {
    sshSetupMsg = "Bad host IP";
    dirtyAt = millis();
    return;
  }
  int port = sshPort.toInt();
  if (port < 1 || port > 65535) {
    sshSetupMsg = "Bad port";
    dirtyAt = millis();
    return;
  }
  if (sshUser.length() == 0) {
    sshSetupMsg = "User empty";
    dirtyAt = millis();
    return;
  }
  // An existing session (hidden with Ctrl+] or still connecting) is resumed
  // instead of being torn down: pressing Connect again re-opens the terminal.
  SshClient::State cs = SSH.state();
  if (cs == SshClient::Connecting || cs == SshClient::Handshake || cs == SshClient::Auth ||
      cs == SshClient::Opening || cs == SshClient::Connected) {
    sshSetupMsg = "";
    sshOffline = false;
    sshView = true;
    Serial.printf("[ssh] resume active session (%s)\n", SSH.stateText());
    dirtyAt = millis();
    return;
  }
  sshSetupMsg = "";
  sshSavePrefs();
  sshOffline = false;
  sshView = true;
  term.reset();
  SSH.begin(ip, (uint16_t)port, sshUser, sshPass);
  Serial.printf("[ssh] ui start %s:%d user=%s\n", sshHost.c_str(), port, sshUser.c_str());
  dirtyAt = millis();
}

static void sshStartOffline() {
  SSH.close(true);
  sshOffline = true;
  sshView = true;
  offlineLine = "";
  term.reset();
  const char *banner =
      "Local terminal echo test (no SSH)\r\n"
      "Type here: chars echo, BS deletes, Enter runs.\r\n"
      "Try: help  status  clear  echo hi\r\n"
      "Fn+`: returns to SSH setup.\r\n> ";
  term.feed((const uint8_t *)banner, strlen(banner));
  dirtyAt = millis();
}

static void offlineType(char c) {
  if (c == '\r' || c == '\n') {
    term.feed((const uint8_t *)"\r\n", 2);
    String line = offlineLine;
    offlineLine = "";
    String out = "";
    if (line.length() == 0) {
      out = "";
    } else if (line == "help") {
      out = "commands: help status clear echo <text>\r\n";
    } else if (line == "status") {
      char b[120];
      snprintf(b, sizeof(b), "KeyMod:%s RSSI:%d SSH:%s heap:%u\r\n", KM.stateText(), (int)KM.rssi(),
               SSH.stateText(), (unsigned)ESP.getFreeHeap());
      out = b;
    } else if (line == "clear") {
      term.reset();
    } else if (line.startsWith("echo ")) {
      out = line.substring(5) + "\r\n";
    } else {
      out = "echo: " + line + "\r\n";
    }
    if (out.length()) term.feed((const uint8_t *)out.c_str(), out.length());
    term.feed((const uint8_t *)"> ", 2);
  } else if (c == '\b' || c == 0x7F) {
    if (offlineLine.length()) {
      offlineLine.remove(offlineLine.length() - 1);
      term.feed((const uint8_t *)"\b \b", 3);
    }
  } else if (c == '\t') {
    offlineLine += "    ";
    term.feed((const uint8_t *)"    ", 4);
  } else if ((uint8_t)c >= 0x20 && (uint8_t)c < 0x7F) {
    offlineLine += c;
    term.feed((const uint8_t *)&c, 1);
  }
  dirtyAt = millis();
}

static void handleSshKeys() {
  uint32_t now = millis();
  bool fnOpt = cur.fn && cur.opt;
  bool fnOptEdge = fnOpt && !fnOptPrev;
  fnOptPrev = fnOpt;

  // ---- terminal view ----
  if (sshView) {
    if (fnOptEdge) {  // Fn+Opt: toggle Opt=scroll <-> Opt=remote
      sshToggleScrollMode();
      return;
    }
    if (sshOffline) {
      if (newFlag(cur.esc, prev.esc)) {
        sshOffline = false;
        sshView = false;
        dirtyAt = now;
        return;
      }
      if (sshScrollKeys()) {
        dirtyAt = now;
        return;
      }
      for (char c : newChars()) offlineType(cur.ctrl ? (char)(c & 0x1F) : c);
      if (newFlag(cur.enter, prev.enter)) offlineType('\r');
      if (newFlag(cur.backspace, prev.backspace)) offlineType('\b');
      if (newFlag(cur.tab, prev.tab)) offlineType('\t');
      return;
    }

    SshClient::State s = SSH.state();
    if (s == SshClient::Connected) {
      if (sshScrollKeys()) {
        dirtyAt = now;
        return;
      }
      if (cur.ctrl) {
        for (char c : newChars())
          if ((c & 0x1F) == 0x1D) {  // Ctrl+] (value_second '}' when ctrl held)
            sshView = false;         // keep session alive in background
            dirtyAt = now;
            return;
          }
      }
      if (cur.opt) {
        // scroll mode off: send Opt as xterm Alt modifier to the remote
        if (newFlag(cur.up, prev.up)) sshSendStr("\x1b[1;3A");
        if (newFlag(cur.down, prev.down)) sshSendStr("\x1b[1;3B");
        if (newFlag(cur.right, prev.right)) sshSendStr("\x1b[1;3C");
        if (newFlag(cur.left, prev.left)) sshSendStr("\x1b[1;3D");
        if (newFlag(cur.enter, prev.enter)) sshSendStr("\x1b\r");
        if (newFlag(cur.tab, prev.tab)) sshSendStr("\x1b\t");
        if (newFlag(cur.backspace, prev.backspace)) sshSendStr("\x1b\x7f");
        for (char c : newChars()) {
          uint8_t esc = 0x1B;
          SSH.write(&esc, 1);
          SSH.write((const uint8_t *)&c, 1);
        }
        dirtyAt = now;
        return;
      }
      for (char c : newChars()) {
        char out = cur.ctrl ? (char)(c & 0x1F) : c;
        SSH.write((const uint8_t *)&out, 1);
      }
      if (newFlag(cur.enter, prev.enter)) sshSendStr("\r");
      if (newFlag(cur.backspace, prev.backspace)) {
        uint8_t b = 0x7F;
        SSH.write(&b, 1);
      }
      if (newFlag(cur.tab, prev.tab)) sshSendStr("\t");
      if (newFlag(cur.esc, prev.esc)) {
        uint8_t b = 0x1B;
        SSH.write(&b, 1);
      }
      if (newFlag(cur.up, prev.up)) sshSendStr("\x1b[A");
      if (newFlag(cur.down, prev.down)) sshSendStr("\x1b[B");
      if (newFlag(cur.right, prev.right)) sshSendStr("\x1b[C");
      if (newFlag(cur.left, prev.left)) sshSendStr("\x1b[D");
      dirtyAt = now;
      return;
    }

    // connecting / error / unsupported / closed
    if (newFlag(cur.esc, prev.esc)) {
      sshView = false;
      SSH.close(true);
      dirtyAt = now;
      return;
    }
    if (newChar('o')) {
      sshStartOffline();
      return;
    }
    if (cur.ctrl) {
      for (char c : newChars())
        if ((c & 0x1F) == 0x1D) {
          sshView = false;  // hide overlay, keep connecting in background
          dirtyAt = now;
          return;
        }
    }
    return;
  }

  // ---- setup form ----
  if (sshEdit) {
    int idx = sshSel;
    if (newFlag(cur.enter, prev.enter)) {
      bool ok = true;
      if (idx == 0) {
        uint8_t ip[4];
        if (!parseIp(sshHost, ip)) {
          sshSetupMsg = "Bad host IP";
          ok = false;
        }
      } else if (idx == 1) {
        int p = sshPort.toInt();
        if (p < 1 || p > 65535) {
          sshSetupMsg = "Bad port 1-65535";
          ok = false;
        } else {
          sshPort = String(p);
        }
      } else if (idx == 2) {
        if (sshUser.length() == 0) {
          sshSetupMsg = "User empty";
          ok = false;
        }
      }
      if (!ok) {
        dirtyAt = now;  // stay in edit mode so the value can be corrected
        return;
      }
      if (idx == 0) sshHostTouched = true;
      sshSetupMsg = "";
      sshEdit = false;
      sshSavePrefs();
      dirtyAt = now;
      return;
    }
    if (newFlag(cur.esc, prev.esc)) {
      sshField(idx) = sshEditBackup;  // Fn+` cancels: restore previous value
      sshSetupMsg = "";
      sshEdit = false;
      dirtyAt = now;
      return;
    }
    if (newFlag(cur.backspace, prev.backspace)) {
      String &v = sshField(idx);
      if (v.length()) v.remove(v.length() - 1);
      dirtyAt = now;
      return;
    }
    for (char c : newChars()) {
      bool ok = false;
      if (idx == 0)
        ok = (c >= '0' && c <= '9') || c == '.';
      else if (idx == 1)
        ok = (c >= '0' && c <= '9');
      else
        ok = ((uint8_t)c > 32 && (uint8_t)c < 127);
      String &v = sshField(idx);
      if (ok && v.length() < 40) v += c;
    }
    dirtyAt = now;
    return;
  }

  if (newHidKey(0x52) || newChar('w')) {
    sshSel = (sshSel + 5) % 6;
    sshSetupMsg = "";
    dirtyAt = now;
    return;
  }
  if (newHidKey(0x51) || newChar('s')) {
    sshSel = (sshSel + 1) % 6;
    sshSetupMsg = "";
    dirtyAt = now;
    return;
  }
  if (newChar('1')) {
    enterHidPassthrough();
    return;
  }
  if (newChar('2')) {
    tab = Tab::Macro;
    dirtyAt = now;
    return;
  }
  if (newChar('3')) {
    tab = Tab::Info;
    dirtyAt = now;
    return;
  }
  if (newChar('5')) {
    tab = Tab::Agent;
    dirtyAt = now;
    return;
  }
  if (newChar('c')) {
    sshStartConnect();
    return;
  }
  if (newChar('o')) {
    sshStartOffline();
    return;
  }
  if (newHidKey(0x28)) {
    if (sshSel <= 3) {
      sshEdit = true;
      sshEditBackup = sshField(sshSel);
      sshSetupMsg = "";
    } else if (sshSel == 4) {
      sshStartConnect();
    } else {
      sshStartOffline();
    }
    dirtyAt = now;
  }
}

static void handleScanKeys() {
  auto devs = KM.devices();
  int n = (int)devs.size();
  bool sel = false;
  if (newHidKey(0x52) || newChar('w')) {
    if (n) scanSel = (scanSel - 1 + n) % n;
    sel = true;
  }
  if (newHidKey(0x51) || newChar('s')) {
    if (n) scanSel = (scanSel + 1) % n;
    sel = true;
  }
  if (newChar('r')) {
    KM.stopScan();
    KM.clearDevices();
    scanSel = 0;
    autoTried = false;
    KM.startScan(8000);
    dirtyAt = millis();
  }
  if (newHidKey(0x28) && n > 0) {
    KM.connectTo(devs[scanSel].addr);
    dirtyAt = millis();
  }
  if (sel) dirtyAt = millis();
}

static void handleLocalMenuKeys() {
  if (tab == Tab::Ssh) {
    handleSshKeys();
    return;
  }
  if (tab == Tab::Agent) {
    handleAgentKeys();
    return;
  }
  if (newChar('1')) {
    enterHidPassthrough();
    return;
  }
  if (newChar('2')) { tab = Tab::Macro; dirtyAt = millis(); }
  if (newChar('3')) { tab = Tab::Info; dirtyAt = millis(); }
  if (newChar('4')) { tab = Tab::Ssh; dirtyAt = millis(); }
  if (newChar('5')) { tab = Tab::Agent; dirtyAt = millis(); }

  switch (tab) {
    case Tab::Macro: {
      int n = (int)Macros.files().size();
      if ((newHidKey(0x52) || newChar('w')) && n) {
        macroSel = (macroSel - 1 + n) % n;
        dirtyAt = millis();
      }
      if ((newHidKey(0x51) || newChar('s')) && n) {
        macroSel = (macroSel + 1) % n;
        dirtyAt = millis();
      }
      if (newChar('l')) {
        Macros.refresh();
        macroSel = 0;
        macroTop = 0;
        dirtyAt = millis();
      }
      if (newChar('t')) {
        macroSelfTestOk = Macros.selfTest(macroSelfTest);
        Serial.printf("[macro] selftest %s (%s) files=%u sd=%d\n", macroSelfTestOk ? "ok" : "FAIL",
                      macroSelfTest.c_str(), (unsigned)Macros.files().size(), Macros.sdReady() ? 1 : 0);
        dirtyAt = millis();
      }
      if (newChar('x') && Macros.running()) {
        Macros.abort();
        sendZeroKb();
        dirtyAt = millis();
      }
      if (newHidKey(0x28) && n && !Macros.running()) {
        Macros.startFile(macroSel);
        dirtyAt = millis();
      }
      break;
    }
    case Tab::Info: {
      if (newChar('s')) { KM.queryBonds(); infoQueryStart(0, millis()); dirtyAt = millis(); }
      if (newChar('q')) { KM.queryInfo(); infoQueryStart(1, millis()); dirtyAt = millis(); }
      if (newChar('e')) { KM.queryEcmIp(); infoQueryStart(2, millis()); dirtyAt = millis(); }
      if (newChar('-')) pulseMedia(0x02, 0x02);  // vol-
      if (newChar('=')) pulseMedia(0x02, 0x01);  // vol+
      if (newChar('0')) pulseMedia(0x02, 0x04);  // mute
      if (newChar('p')) pulseMedia(0x02, 0x08);  // play/pause
      if (newChar('[')) pulseMedia(0x02, 0x20);  // prev track
      if (newChar(']')) pulseMedia(0x02, 0x10);  // next track
      if (newChar('k')) pulseMedia(0x03, 0x02);  // brightness up
      if (newChar('j')) pulseMedia(0x03, 0x01);  // brightness down
      break;
    }
    default:
      break;
  }
}


// ---------------------------------------------------------------------------
// bench: virtual key injection + framebuffer dump
//   `~<spec>` feeds a synthetic key press through the very same KeysState ->
//   handleKeys() path the TCA8418 keyboard uses (e.g. ~a ~enter ~fn+opt
//   ~opt+up ~ctrl+] ~fn+tab ~shift+a). The key is held ~70 ms then released.
//   `~shot` renders the current UI off-screen and streams the raw RGB565
//   framebuffer (240x135) so the screen can be inspected on the host.
// ---------------------------------------------------------------------------
static Keyboard_Class::KeysState vk;
static bool vkHeld = false;
static uint32_t vkUntil = 0;

static uint8_t vkAsciiHid(char c) {
  if (c >= 'a' && c <= 'z') return (uint8_t)(0x04 + (c - 'a'));
  if (c >= 'A' && c <= 'Z') return (uint8_t)(0x04 + (c - 'A'));
  if (c >= '1' && c <= '9') return (uint8_t)(0x1E + (c - '1'));
  switch (c) {
    case '0': return 0x27;
    case '-': return 0x2D;
    case '=': return 0x2E;
    case '[': return 0x2F;
    case ']': return 0x30;
    case '\\': return 0x31;
    case ';': return 0x33;
    case '\'': return 0x34;
    case '`': return 0x35;
    case ',': return 0x36;
    case '.': return 0x37;
    case '/': return 0x38;
    case ' ': return 0x2C;
  }
  return 0;
}

static char vkShifted(char c) {
  if (c >= 'a' && c <= 'z') return (char)(c - 32);
  switch (c) {
    case '1': return '!'; case '2': return '@'; case '3': return '#';
    case '4': return '$'; case '5': return '%'; case '6': return '^';
    case '7': return '&'; case '8': return '*'; case '9': return '(';
    case '0': return ')'; case '-': return '_'; case '=': return '+';
    case '[': return '{'; case ']': return '}'; case '\\': return '|';
    case ';': return ':'; case '\'': return '"'; case '`': return '~';
    case ',': return '<'; case '.': return '>'; case '/': return '?';
  }
  return c;
}

static void vkPress(const String &specIn) {
  vk = Keyboard_Class::KeysState();
  bool fn = false;
  String spec = specIn;
  // optional hold duration: ~fn+ctrl*1200 holds the combo for 1200 ms
  uint32_t holdMs = 70;
  int star = spec.lastIndexOf('*');
  if (star >= 0) {
    long ms = spec.substring(star + 1).toInt();
    if (ms >= 50 && ms <= 10000) holdMs = (uint32_t)ms;
    spec = spec.substring(0, star);
  }
  String tok = "";
  auto handleTok = [&](String t) {
    t.trim();
    if (t.length() == 0) return;
    bool upper = (t.length() == 1 && t[0] >= 'A' && t[0] <= 'Z');  // ~H = Shift+h
    t.toLowerCase();
    if (t == "fn") { vk.fn = true; fn = true; return; }
    if (t == "opt") { vk.opt = true; return; }
    if (t == "ctrl") { vk.ctrl = true; vk.modifiers |= MOD_CTRL; return; }
    if (t == "shift") { vk.shift = true; vk.modifiers |= MOD_SHIFT; return; }
    if (t == "alt") { vk.alt = true; vk.modifiers |= MOD_ALT; return; }
    if (t == "enter") { vk.enter = true; vk.hid_keys.push_back(0x28); return; }
    if (t == "esc") { vk.esc = true; vk.hid_keys.push_back(0x29); return; }
    if (t == "bs" || t == "backspace") { vk.backspace = true; vk.hid_keys.push_back(0x2A); return; }
    if (t == "tab") { vk.tab = true; vk.hid_keys.push_back(0x2B); return; }
    if (t == "space") { vk.space = true; vk.word.push_back(' '); vk.hid_keys.push_back(0x2C); return; }
    if (t == "del") { vk.del = true; vk.hid_keys.push_back(0x4C); return; }
    if (t == "up") { vk.up = true; vk.hid_keys.push_back(0x52); return; }
    if (t == "down") { vk.down = true; vk.hid_keys.push_back(0x51); return; }
    if (t == "left") { vk.left = true; vk.hid_keys.push_back(0x50); return; }
    if (t == "right") { vk.right = true; vk.hid_keys.push_back(0x4F); return; }
    if (t == "minus") t = "-"; else if (t == "equal") t = "=";
    else if (t == "lbracket") t = "["; else if (t == "rbracket") t = "]";
    else if (t == "backslash") t = "\\"; else if (t == "semicolon") t = ";";
    else if (t == "quote") t = "'"; else if (t == "grave") t = "`";
    else if (t == "comma") t = ","; else if (t == "period") t = ".";
    else if (t == "slash") t = "/";
    if (t.length() == 1) {
      char c = t[0];
      uint8_t h = vkAsciiHid(c);
      if (upper) { vk.shift = true; vk.modifiers |= MOD_SHIFT; }
      if (vk.ctrl || vk.shift) vk.word.push_back(vkShifted(c));
      else vk.word.push_back(c);
      if (h) vk.hid_keys.push_back(h);
      if (c == ' ') vk.space = true;
    }
  };
  for (unsigned i = 0; i < spec.length(); i++) {
    char c = spec[i];
    if (c == '+') {
      handleTok(tok);
      tok = "";
    } else {
      tok += c;
    }
  }
  handleTok(tok);
  (void)fn;
  vkHeld = true;
  vkUntil = millis() + holdMs;
  dirtyAt = millis();
}

static void dumpFrame() {
  // The back buffer already holds (and diffs) the live frame; render once more
  // so the dump is current, then stream it as 8-bit RGB332 (the format the
  // bench tool decodes): each 4bpp pixel goes through the palette.
  draw();
  Serial.printf("<<FBDUMP8 240 135 8\n");
  uint8_t row[FB_W];
  for (int y = 0; y < FB_H; y++) {
    const uint8_t *src = gFrameBuf + y * FB_STRIDE;
    for (int x = 0; x < FB_W; x += 2) {
      uint8_t b = src[x >> 1];
      row[x] = gPalRgb332[(b >> 4) & 0x0F];
      row[x + 1] = gPalRgb332[b & 0x0F];
    }
    Serial.write(row, FB_W);
  }
  Serial.print("\n<<FBEND\n");
  dirtyAt = millis();
}

static void handleKeys() {
  auto &ks = M5Cardputer.Keyboard.keysState();
  bool vkOn = vkHeld && (int32_t)(millis() - vkUntil) < 0;
  if (vkOn) {
    cur.mods = vk.modifiers;
    cur.hid.assign(vk.hid_keys.begin(), vk.hid_keys.end());
    cur.word.assign(vk.word.begin(), vk.word.end());
    cur.fn = vk.fn; cur.opt = vk.opt; cur.shift = vk.shift; cur.ctrl = vk.ctrl; cur.alt = vk.alt;
    cur.up = vk.up; cur.down = vk.down; cur.left = vk.left; cur.right = vk.right;
    cur.enter = vk.enter; cur.esc = vk.esc; cur.del = vk.del; cur.backspace = vk.backspace; cur.tab = vk.tab;
    fnTabCur = vk.fn && vk.tab;
  } else {
    cur.mods = ks.modifiers;
    cur.hid.clear();
    for (uint8_t h : ks.hid_keys) cur.hid.push_back(h);
    cur.word.clear();
    for (char c : ks.word) cur.word.push_back(c);
    cur.fn = ks.fn;
    cur.opt = ks.opt;
    cur.shift = ks.shift;
    cur.ctrl = ks.ctrl;
    cur.alt = ks.alt;
    cur.up = ks.up;
    cur.down = ks.down;
    cur.left = ks.left;
    cur.right = ks.right;
    cur.enter = ks.enter;
    cur.esc = ks.esc;
    cur.del = ks.del;
    cur.backspace = ks.backspace;
    cur.tab = ks.tab;
    fnTabCur = cur.fn && M5Cardputer.Keyboard.isKeyPressed((char)KEY_TAB);
  }

  if (KM.isReady() && fnTabCur && !fnTabPrev) {
    if (localMenu)
      enterHidPassthrough();
    else
      enterLocalMenu();
    prev = cur;
    fnTabPrev = fnTabCur;
    return;
  }
  fnTabPrev = fnTabCur;

  if (!KM.isReady()) {
    if (KM.state() == KeyModClient::Idle || KM.state() == KeyModClient::Scanning) handleScanKeys();
  } else if (localMenu) {
    if (!Macros.running())
      handleLocalMenuKeys();
    else if (newChar('x') || newChar('X')) {  // abort a running macro (Macro tab footer)
      Macros.abort();
      sendZeroKb();
      Serial.println("[macro] aborted by key");
      dirtyAt = millis();
    }
  } else {
    handleHidPassthrough();
  }
  prev = cur;
}

// ---------------------------------------------------------------------------
// protocol responses
// ---------------------------------------------------------------------------

static void handleFrames() {
  KmFrame f;
  while (KM.popFrame(f)) {
    st.frames++;
    switch (f.cmd) {
      case 0x81:  // info
        if (f.len >= 8) {
          st.board = f.data[0];
          st.usb = f.data[1];
          st.leds = f.data[2];
          st.fw = f.data[3];
          st.hasInfo = true;
          st.infoAt = millis();
          infoEverOk = true;
          infoQState[1] = 0;
          dirtyAt = millis();
        }
        break;
      case 0xA2:  // security (0x22): [status, count, max?]
        if (f.len >= 2 && f.data[0] == 0x00) {
          st.bondCnt = f.data[1];
          st.bondMax = (f.len >= 3) ? f.data[2] : 1;
          st.hasBonds = true;
          st.bondsAt = millis();
          infoQState[0] = 0;
          dirtyAt = millis();
        }
        break;
      case 0xA3:  // GET_ECM_IP (0x23) response
        if (f.len >= 21) {
          memcpy(st.ecm, f.data, 21);
          st.hasEcm = true;
          st.ecmAt = millis();
          infoQState[2] = 0;
          dirtyAt = millis();
        }
        break;
      default:
        break;
    }
    {
      char hx[3 * 24 + 1];
      int hp = 0;
      for (uint8_t i = 0; i < f.len && i < 21; i++) hp += snprintf(hx + hp, sizeof(hx) - hp, "%02X ", f.data[i]);
      hx[hp] = 0;
      if (f.cmd != 0x81 && f.cmd != 0xD0) Serial.printf("[rx] cmd=%02X len=%u %s\n", f.cmd, f.len, hx);
    }
  }
}


// ---------------------------------------------------------------------------
// serial test console (bench only; type a character on the USB CDC port)
// ---------------------------------------------------------------------------
static uint32_t rawRelAt = 0;

static void handleSerialConsole() {
  while (Serial.available()) {
    int c = Serial.read();
    if (c <= 0) break;
    if (c == '\r' || c == '\n') continue;
    switch (c) {
      case 'i':
        KM.queryInfo();
        KM.queryBonds();
        KM.queryEcmIp();
        break;
      case 'a': {  // tap 'a'
        if (!KM.isReady()) break;
        uint8_t k[6] = {0x04, 0, 0, 0, 0, 0};
        KM.sendKeyReport(0, k);
        rawRelAt = millis() + 40;
        break;
      }
      case 'f': {  // tap F20 (HID 0x6F), inert on most hosts
        if (!KM.isReady()) break;
        uint8_t k[6] = {0x6F, 0, 0, 0, 0, 0};
        KM.sendKeyReport(0, k);
        rawRelAt = millis() + 40;
        break;
      }
      case 'v': pulseMedia(0x02, 0x01); break;  // vol+
      case 'd': pulseMedia(0x02, 0x02); break;  // vol-
      case 'p': pulseMedia(0x02, 0x08); break;  // play/pause
      case 'm':
        if (KM.isReady()) KM.sendMouse(0, 60, 0, 0);
        break;
      case 'b': {  // run builtin "hello" macro
        const auto &fs = Macros.files();
        for (int i = 0; i < (int)fs.size(); i++) {
          if (fs[i].name == "hello") {
            Macros.startFile(i);
            break;
          }
        }
        break;
      }
      case 'c': {  // connect to the unnamed FFF0 device (debug)
        auto ds = KM.devices();
        for (auto &d : ds) {
          if (d.name[0] == 0) {
            KM.connectTo(d.addr);
            Serial.printf("[cmd] connect unnamed %s\n", d.addr.toString().c_str());
            break;
          }
        }
        break;
      }
      case 'e':
        KM.queryEcmIp();
        KM.queryEcmLink();
        break;
      case 'N': {  // connect to the named FFF0 device (fw v6 board, debug)
        auto ds = KM.devices();
        for (auto &d : ds) {
          if (d.name[0] != 0) {
            KM.connectTo(d.addr);
            Serial.printf("[cmd] connect named %s\n", d.addr.toString().c_str());
            break;
          }
        }
        break;
      }
      case 'S': {  // dump SD / macro list
        Serial.printf("[macro] sd=%d files=%u sel=%d\n", Macros.sdReady() ? 1 : 0, (unsigned)Macros.files().size(), macroSel);
        for (auto &f : Macros.files()) Serial.printf("[macro]   %s %s\n", f.onSd ? "SD" : "builtin", f.name.c_str());
        break;
      }
      case 'D':  // remount SD card (hot insert / swap)
        Macros.remount();
        dirtyAt = millis();
        break;
      case 't': {  // open tunnel to the SSH form's host:port (raw tunnel, no libssh2)
        uint8_t ip[4];
        int port = sshPort.toInt();
        if (!parseIp(sshHost, ip) || port < 1 || port > 65535) {
          Serial.printf("[tun] bad target '%s:%s'\n", sshHost.c_str(), sshPort.c_str());
          break;
        }
        bool ok = KM.tunnelConnect(ip, (uint16_t)port);
        Serial.printf("[tun] connect %s:%d -> %d\n", sshHost.c_str(), port, ok ? 1 : 0);
        break;
      }
      case 'x':  // close tunnel
        if (KM.tunnelConnId() != 0xFF) KM.tunnelDisconnect(KM.tunnelConnId());
        break;
      case 'n': {  // NET_PING 192.168.20.2 x2
        uint8_t ip[4] = {192, 168, 20, 2};
        Serial.printf("[tun] netping -> %d\n", KM.netPing(ip, 2) ? 1 : 0);
        break;
      }
      case 'q': {  // dump tunnel state + drain rx
        uint8_t b[128];
        size_t n = KM.tunnelRead(b, sizeof(b));
        Serial.printf("[tun] open=%d closed=%d id=%u st=0x%02X acks=%lu rx=%lu drained=%u\n",
                      KM.tunnelOpen() ? 1 : 0, KM.tunnelClosed() ? 1 : 0, KM.tunnelConnId(),
                      KM.tunnelStatus(), (unsigned long)KM.tunnelAckCount(),
                      (unsigned long)KM.tunnelRxTotal(), (unsigned)n);
        if (n) {
          Serial.print("[tun] data: ");
          for (size_t i = 0; i < n; i++) Serial.printf("%02X ", b[i]);
          Serial.println();
        }
        break;
      }
      case 'H': {  // bench: set SSH target from serial line: H <host> <port> <user> [pass]
        String line;
        uint32_t t0 = millis();
        while (millis() - t0 < 1500) {
          while (Serial.available()) {
            int ch = Serial.read();
            if (ch == '\r' || ch == '\n') {
              t0 = 0;
              break;
            }
            if (ch > 0) line += (char)ch;
          }
          if (t0 == 0) break;
          delay(2);
        }
        line.trim();
        int a = line.indexOf(' ');
        int b = a < 0 ? -1 : line.indexOf(' ', a + 1);
        if (a < 0 || b < 0) {
          Serial.println("[ssh] usage: H <host> <port> <user> [pass]");
          break;
        }
        int d = line.indexOf(' ', b + 1);
        String h = line.substring(0, a);
        String ps = line.substring(a + 1, b);
        String us = (d < 0) ? line.substring(b + 1) : line.substring(b + 1, d);
        String pw = (d < 0) ? String("") : line.substring(d + 1);
        uint8_t ip[4];
        int port = ps.toInt();
        if (!parseIp(h, ip) || port < 1 || port > 65535 || us.length() == 0) {
          Serial.println("[ssh] bad args (host IPv4, port 1-65535, user non-empty)");
          break;
        }
        sshHost = h;
        sshPort = ps;
        sshUser = us;
        sshPass = pw;
        sshHostTouched = true;
        sshSavePrefs();
        Serial.printf("[ssh] target set %s:%s user=%s passlen=%u\n", sshHost.c_str(), sshPort.c_str(),
                      sshUser.c_str(), (unsigned)sshPass.length());
        dirtyAt = millis();
        break;
      }
      case '=': {  // bench: type one line into the live SSH session: = <text>
        String line;
        uint32_t t0 = millis();
        while (millis() - t0 < 1500) {
          while (Serial.available()) {
            int ch = Serial.read();
            if (ch == '\r' || ch == '\n') {
              t0 = 0;
              break;
            }
            if (ch >= 0x20) line += (char)ch;
          }
          if (t0 == 0) break;
          delay(2);
        }
        line += '\r';
        SSH.write((const uint8_t *)line.c_str(), line.length());
        Serial.printf("[ssh] typed %u bytes\n", (unsigned)line.length());
        dirtyAt = millis();
        break;
      }
      case 'h':
        sshStartConnect();
        break;
      case 'o':
        sshStartOffline();
        break;
      case 'y': {  // offline echo/backspace self-test (serial)
        if (!sshView || !sshOffline) sshStartOffline();
        const char *demo = "echo hx";
        for (const char *p = demo; *p; p++) offlineType(*p);
        offlineType('\b');
        offlineType('i');
        offlineType('\r');
        Serial.printf("[ssh] offline selftest cursor=(%d,%d) line='%s'\n", term.cursorX(), term.cursorY(),
                      offlineLine.c_str());
        break;
      }
      case 'A':  // agent: plan via LLM (mock or configured endpoint)
        agentTask = "llm mock ok";
        agentPhase = AgentPhase::Input;
        agentPlanTask();
        break;
      case 'G':  // agent: plan multi-step demo via LLM
        agentTask = "llm demo";
        agentPhase = AgentPhase::Input;
        agentPlanTask();
        break;
      case 'E':  // agent: plan a task that asks for SSH (mock adds ssh step)
        agentTask = "ssh connectivity check";
        agentPhase = AgentPhase::Input;
        agentPlanTask();
        break;
      case 'B':  // agent: approve current plan
        if (agentPhase == AgentPhase::Plan) agentRunPlan();
        break;
      case 'g':
        Serial.printf("[agent] phase=%s idx=%d src=%s title='%s' msg='%s' summary='%s' steps=%u\n", agentPhaseText(), agentIdx,
                      agentSource.c_str(), agentTitle.c_str(), agentMsg.c_str(), agentSummary.c_str(),
                      (unsigned)agentSteps.size());
        for (size_t i = 0; i < agentSteps.size(); i++)
          Serial.printf("[agent]   %u state=%u %s\n", (unsigned)(i + 1), agentSteps[i].state, agentSteps[i].label.c_str());
        Serial.printf("[agent] raw plan=%u summary=%u err='%s'\n", (unsigned)LLM.lastPlanRaw.length(),
                      (unsigned)LLM.lastSummaryRaw.length(), LLM.lastError.c_str());
        break;
      case 'U':
        Serial.printf("[llm] url=%s model=%s keylen=%u stturl=%s sttmodel=%s sttkeylen=%u mode=%s plans=%lu bridge=%lu wifi=%lu\n",
                      LLM.url.c_str(), LLM.model.c_str(), (unsigned)LLM.key.length(), LLM.sttUrl.c_str(),
                      LLM.sttModel.c_str(), (unsigned)LLM.sttKey.length(), LLM.modeText().c_str(),
                      (unsigned long)LLM.planCalls, (unsigned long)LLM.bridgeCalls, (unsigned long)LLM.wifiCalls);
        break;
      case 'W':  // write test LLM config to NVS (http endpoint via host bridge)
        LLM.url = "http://127.0.0.1:8080/v1/chat/completions";
        LLM.model = "bench-model";
        LLM.key = "sk-bench";
        LLM.save();
        Serial.printf("[llm] test config written mode=%s\n", LLM.modeText().c_str());
        break;
      case 'Y':  // reset LLM config to mock defaults
        LLM.resetDefaults();
        Serial.printf("[llm] defaults restored mode=%s\n", LLM.modeText().c_str());
        break;
      case 'L': {  // bench: write LLM config from serial line: L <url> <model> <key>
        String line;
        uint32_t t0 = millis();
        while (millis() - t0 < 1500) {
          while (Serial.available()) {
            int ch = Serial.read();
            if (ch == '\r' || ch == '\n') {
              t0 = 0;
              break;
            }
            if (ch > 0) line += (char)ch;
          }
          if (t0 == 0) break;
          delay(2);
        }
        line.trim();
        int a = line.indexOf(' ');
        int b = a < 0 ? -1 : line.indexOf(' ', a + 1);
        if (a < 0 || b < 0) {
          Serial.println("[llm] usage: L <url> <model> <key>");
          break;
        }
        LLM.url = line.substring(0, a);
        LLM.model = line.substring(a + 1, b);
        LLM.key = line.substring(b + 1);
        LLM.save();
        Serial.printf("[llm] config set url=%s model=%s keylen=%u mode=%s\n", LLM.url.c_str(), LLM.model.c_str(),
                      (unsigned)LLM.key.length(), LLM.modeText().c_str());
        dirtyAt = millis();
        break;
      }
      case 'Z': {  // bench: write STT config from serial line: Z <url|-> <model> <key|->
        String line;
        uint32_t t0 = millis();
        while (millis() - t0 < 1500) {
          while (Serial.available()) {
            int ch = Serial.read();
            if (ch == '\r' || ch == '\n') {
              t0 = 0;
              break;
            }
            if (ch > 0) line += (char)ch;
          }
          if (t0 == 0) break;
          delay(2);
        }
        line.trim();
        int a = line.indexOf(' ');
        int b = a < 0 ? -1 : line.indexOf(' ', a + 1);
        if (a < 0 || b < 0) {
          Serial.println("[llm] usage: Z <stturl|-> <sttmodel> <sttkey|->");
          break;
        }
        String u = line.substring(0, a);
        String m = line.substring(a + 1, b);
        String k = line.substring(b + 1);
        LLM.sttUrl = (u == "-") ? String("") : u;
        LLM.sttModel = m.length() ? m : String("whisper-1");
        LLM.sttKey = (k == "-") ? String("") : k;
        LLM.save();
        Serial.printf("[llm] stt config set stturl=%s sttmodel=%s sttkeylen=%u\n", LLM.sttUrl.c_str(),
                      LLM.sttModel.c_str(), (unsigned)LLM.sttKey.length());
        dirtyAt = millis();
        break;
      }
      case 'j':
        Serial.printf("[ssh] state=%s err=%s rx=%lu tx=%lu unsupported=%d optmode=%s\n", SSH.stateText(),
                      SSH.lastError(), (unsigned long)SSH.rxTotal(), (unsigned long)SSH.txTotal(),
                      SSH.tunnelUnsupported() ? 1 : 0, sshScrollMode ? "scroll" : "remote");
        break;
      case 'M':  // toggle Opt mode (scroll <-> remote), same as Fn+Opt
        sshToggleScrollMode();
        break;
      case 'P':
        Serial.printf("[ssh] prefs host=%s port=%s user=%s passlen=%u touched=%d\n", sshHost.c_str(),
                      sshPort.c_str(), sshUser.c_str(), (unsigned)sshPass.length(), sshHostTouched ? 1 : 0);
        break;
      case 'V':  // write test values to NVS (persistence round-trip check)
        sshHost = "10.0.0.5";
        sshPort = "2222";
        sshUser = "bench";
        sshPass = "pw123";
        sshHostTouched = true;
        sshSavePrefs();
        dirtyAt = millis();
        break;
      case 'Q':  // restore factory defaults and save
        sshHost = "192.168.20.2";
        sshPort = "22";
        sshUser = "root";
        sshPass = "";
        sshHostTouched = false;
        sshSavePrefs();
        dirtyAt = millis();
        break;
      case 'k': {  // terminal colour test (SGR), shows in the offline view
        if (!sshView || !sshOffline) sshStartOffline();
        const char *demo =
            "\x1b[0mplain\r\n"
            "\x1b[31mr\x1b[32mg\x1b[33my\x1b[34mb\x1b[35mm\x1b[36mc\x1b[37mw\x1b[0m\r\n"
            "\x1b[1;31mR\x1b[1;32mG\x1b[1;33mY\x1b[1;34mB\x1b[1;35mM\x1b[1;36mC\x1b[1;37mW\x1b[0m\r\n"
            "\x1b[7minv\x1b[27m norm \x1b[41mbg41\x1b[0m\r\n"
            "\x1b[38;5;208mO256\x1b[38;2;0;255;0mG26\x1b[0m\r\n";
        term.feed((const uint8_t *)demo, strlen(demo));
        for (int r = 6; r <= 9; r++) {
          char line[Terminal::COLS + 1];
          for (int c = 0; c < Terminal::COLS; c++) line[c] = term.viewChar(r, c);
          line[Terminal::COLS] = 0;
          Serial.printf("[term] row%d '%s'\n", r, line);
          Serial.print("[term] attr ");
          for (int c = 0; c < 10; c++) Serial.printf("%02X ", term.viewAttr(r, c));
          Serial.println();
        }
        dirtyAt = millis();
        break;
      }
      case 'l': {  // scrollback self-test: 40 numbered lines, scroll back, snap
        if (!sshView || !sshOffline) sshStartOffline();
        for (int i = 1; i <= 40; i++) {
          char ln[24];
          int n = snprintf(ln, sizeof(ln), "line %02d\r\n", i);
          term.feed((const uint8_t *)ln, n);
        }
        int hist = term.historyCount();
        int off0 = term.scrollOffset();
        term.scrollUp(5);
        int off1 = term.scrollOffset();
        char s1[12];
        for (int c = 0; c < 8; c++) s1[c] = term.viewChar(0, c);
        s1[8] = 0;
        term.scrollDown(100);
        int off2 = term.scrollOffset();
        char s2[12];
        for (int c = 0; c < 8; c++) s2[c] = term.viewChar(0, c);
        s2[8] = 0;
        term.scrollUp(10);
        int off3 = term.scrollOffset();
        Serial.printf("[term] scroll hist=%d off=%d/%d/%d/%d topScrolled='%s' topLive='%s'\n", hist, off0, off1,
                      off2, off3, s1, s2);
        dirtyAt = millis();
        break;
      }
      case 'I':  // BLE-Eth capability probe: INFO 0x1F, PING 0x1E, work mode 0x30
        Serial.printf("[probe] info=%d ping=%d wm=%d\n", KM.bleEthInfo() ? 1 : 0, KM.bleEthPing() ? 1 : 0,
                      KM.queryWorkMode() ? 1 : 0);
        break;
      case 'z':
        Serial.printf("[probe] ping=%d\n", KM.bleEthPing() ? 1 : 0);
        break;
      case 'w':
        Serial.printf("[probe] wm=%d\n", KM.queryWorkMode() ? 1 : 0);
        break;
      case 'u':  // store USB work mode 4 (HID + CDC ECM bridge) and report state
        Serial.printf("[probe] set wm4=%d\n", KM.setWorkMode(4) ? 1 : 0);
        KM.queryWorkMode();
        break;
      case 'C':  // clear stored work mode, back to compiled default
        Serial.printf("[probe] clear wm=%d\n", KM.clearWorkMode() ? 1 : 0);
        KM.queryWorkMode();
        break;
      case 'X':  // reboot KeyMod to apply stored work mode
        Serial.printf("[probe] reboot=%d\n", KM.rebootKeyMod() ? 1 : 0);
        break;
      case 'O':
        Serial.printf("[probe] get default=%d\n", KM.queryDefaultTarget() ? 1 : 0);
        break;
      case 'K': {  // dump everything learned from probes + connected device
        Serial.printf("[probe] dev=%s st=%s fw=%u board=%u usb=%u\n", KM.lastAddr().toString().c_str(),
                      KM.stateText(), st.fw, st.board, st.usb);
        Serial.print("[probe] info:");
        for (uint8_t i = 0; i < KM.ethInfoLen; i++) Serial.printf(" %02X", KM.ethInfo[i]);
        Serial.print(" pong:");
        for (uint8_t i = 0; i < KM.pongLen && i < 8; i++) Serial.printf(" %02X", KM.pong[i]);
        Serial.print(" wm:");
        for (uint8_t i = 0; i < KM.workModeLen; i++) Serial.printf(" %02X", KM.workMode[i]);
        Serial.print(" err:");
        for (uint8_t i = 0; i < KM.lastErrLen; i++) Serial.printf(" %02X", KM.lastErrPayload[i]);
        Serial.printf(" unsup=%d ver=%lu\n", KM.tunnelUnsupported() ? 1 : 0, (unsigned long)KM.probeVersion);
        break;
      }
      case 'T': {  // CONNECT sent with the plain (no-response) write path
        uint8_t p[6] = {192, 168, 20, 2, 0, 22};
        bool ok = KM.sendFrame(0x10, p, 6);
        Serial.printf("[probe] connect(noRsp) -> %d\n", ok ? 1 : 0);
        break;
      }
      case '4':  // toggle raw notification hex dump (bench)
        KM.rawLog = !KM.rawLog;
        Serial.printf("[probe] rawLog=%d\n", KM.rawLog ? 1 : 0);
        break;
      case 'J': {  // 0x33/0x12 connection-slot snapshot via CH9329 parser
        uint8_t p[1] = {0x12};
        Serial.printf("[probe] diag12 tx=%d\n", KM.sendFrame(0x33, p, 1) ? 1 : 0);
        break;
      }
      case '5': {  // 0x33/0x11 TCP RX-path counters
        uint8_t p[1] = {0x11};
        Serial.printf("[probe] diag11 tx=%d\n", KM.sendFrame(0x33, p, 1) ? 1 : 0);
        break;
      }
      case '~': {  // bench key injection / framebuffer dump: ~<spec> or ~shot
        String spec;
        uint32_t t0 = millis();
        while (millis() - t0 < 400) {
          if (Serial.available()) {
            int ch = Serial.read();
            if (ch < 0) break;
            if (ch == '\n' || ch == '\r') break;
            if (ch >= 0x20) spec += (char)ch;
            t0 = millis();
          } else {
            delay(1);
          }
        }
        spec.trim();
        if (spec == "shot") {
          dumpFrame();
        } else if (spec == "mem") {
          wifiMemLog("now");
          wifiStatLog();
        } else if (spec == "wifi" || spec == "wifi stat") {
          wifiStatLog();
          Serial.printf("[wifi] config ssid=%s passlen=%u configured=%d status=%s\n",
                        WIFI.ssid.length() ? WIFI.ssid.c_str() : "(none)", (unsigned)WIFI.pass.length(),
                        WIFI.configured() ? 1 : 0, WIFI.statusText().c_str());
        } else if (spec == "wifi off") {
          WIFI.disconnect();
          wifiStatLog();
        } else if (spec == "wifi join") {
          bool ok = WIFI.connect(WIFI.ssid, WIFI.pass);
          Serial.printf("[wifi] join ssid=%s -> %d\n", WIFI.ssid.length() ? WIFI.ssid.c_str() : "(none)", ok ? 1 : 0);
        } else if (spec == "wifi clear") {
          WIFI.clearConfig();
          Serial.println("[wifi] config cleared");
        } else if (spec.startsWith("wifi save ")) {
          String a = spec.substring(10);
          int sp = a.indexOf(' ');
          String ssid = sp < 0 ? a : a.substring(0, sp);
          String pass = sp < 0 ? String("") : a.substring(sp + 1);
          bool ok = WIFI.connectAndSave(ssid, pass);
          Serial.printf("[wifi] saved ssid=%s passlen=%u -> %d\n", WIFI.ssid.c_str(), (unsigned)WIFI.pass.length(),
                        ok ? 1 : 0);
        } else if (spec.startsWith("wifi tcp ")) {
          String a = spec.substring(9);
          int sp = a.indexOf(' ');
          if (sp > 0) wifiTcpTest(a.substring(0, sp), a.substring(sp + 1).toInt());
          else Serial.println("[tcp] usage: ~wifi tcp <ip> <port>");
        } else if (spec.startsWith("wifi tls ")) {
          String a = spec.substring(9);
          int sp = a.indexOf(' ');
          if (sp > 0) wifiTlsProbe(a.substring(0, sp), a.substring(sp + 1).toInt());
          else Serial.println("[tls] usage: ~wifi tls <host> <port>");
        } else if (spec.startsWith("wifi ")) {
          String w = spec.substring(5);
          int sp = w.indexOf(' ');
          String ssid = sp < 0 ? w : w.substring(0, sp);
          String pass = sp < 0 ? String("") : w.substring(sp + 1);
          bool ok = WIFI.connect(ssid, pass);  // runtime only, not saved to NVS
          Serial.printf("[wifi] connect(ram) ssid=%s passlen=%u -> %d\n", ssid.c_str(), (unsigned)pass.length(),
                        ok ? 1 : 0);
        } else if (spec.startsWith("stturl ")) {  // bench: override STT URL in RAM only
          LLM.sttUrl = spec.substring(7);
          Serial.printf("[llm] stturl(ram)=%s\n", LLM.sttUrl.c_str());
        } else if (spec == "forget") {
          KM.forgetAllBonds();
          Serial.println("[km] bonds erased (bench)");
        } else if (spec == "g0") {
          g0TapBench = true;
          Serial.println("[hid] g0 tap (bench)");
        } else if (spec == "imu") {
          float gx = 0, gy = 0, gz = 0, ax = 0, ay = 0, az = 0;
          bool imuOn = M5.Imu.isEnabled();
          bool ok = false;
          if (imuOn) {
            ok = M5.Imu.getGyro(&gx, &gy, &gz);
            if (ok) M5.Imu.getAccel(&ax, &ay, &az);
          }
          Serial.printf(
              "[imu] enabled=%d type=%d ok=%d g=(%.1f,%.1f,%.1f) a=(%.2f,%.2f,%.2f) sens=%.1f "
              "invx=%d invy=%d moved=(%ld,%ld) reports=%lu inject=%d\n",
              imuOn ? 1 : 0, (int)M5.Imu.getType(), ok ? 1 : 0, gx, gy, gz, ax, ay, az, gyroSens,
              gyroInvX ? 1 : 0, gyroInvY ? 1 : 0, (long)gyroMovedX, (long)gyroMovedY,
              (unsigned long)gyroReports, gyroInject ? 1 : 0);
        } else if (spec == "gyro off") {
          gyroInject = false;
          Serial.println("[imu] gyro inject off");
        } else if (spec.startsWith("gyro sens ")) {
          float s = spec.substring(10).toFloat();
          if (s >= 1.0f && s <= 100.0f) {
            gyroSens = s;
            gyroSavePrefs();
            Serial.printf("[imu] gyro sens=%.1f\n", gyroSens);
          } else {
            Serial.println("[imu] sens out of range (1-100 px/deg)");
          }
        } else if (spec == "gyro inv x") {
          gyroInvX = !gyroInvX;
          gyroSavePrefs();
          Serial.printf("[imu] gyro invx=%d\n", gyroInvX ? 1 : 0);
        } else if (spec == "gyro inv y") {
          gyroInvY = !gyroInvY;
          gyroSavePrefs();
          Serial.printf("[imu] gyro invy=%d\n", gyroInvY ? 1 : 0);
        } else if (spec.startsWith("gyro ")) {
          float x = 0, y = 0, z = 0;
          if (sscanf(spec.c_str() + 5, "%f %f %f", &x, &y, &z) == 3) {
            gyroInject = true;
            gyroInjGx = x;
            gyroInjGy = y;
            gyroInjGz = z;
            gyroMovedX = gyroMovedY = 0;
            gyroReports = 0;
            Serial.printf("[imu] gyro inject g=(%.1f,%.1f,%.1f)\n", x, y, z);
          } else {
            Serial.println("[imu] usage: ~gyro <gx> <gy> <gz> | off | sens <px/deg> | inv x|y");
          }
        } else if (spec == "macro check") {
          String d;
          bool ok = Macros.checkBuiltins(d);
          Serial.printf("[macro] check %s %s\n", ok ? "ok" : "FAIL", d.c_str());
        } else if (spec.startsWith("macro run ")) {
          String nm = spec.substring(10);
          nm.trim();
          int idx = -1;
          for (int i = 0; i < (int)Macros.files().size(); i++)
            if (Macros.files()[i].name == nm) idx = i;
          bool ok = idx >= 0 && Macros.startFile(idx);
          Serial.printf("[macro] run name=%s found=%d ok=%d err='%s'\n", nm.c_str(), idx >= 0 ? 1 : 0, ok ? 1 : 0,
                        Macros.lastError().c_str());
        } else if (spec.startsWith("plan local ")) {
          agentTask = spec.substring(11);
          agentTask.trim();
          agentPhase = AgentPhase::Input;
          agentSteps.clear();
          bool ok = agentPlanLocal(agentTask);
          Serial.printf("[plan] local ok=%d steps=%u msg='%s' task='%s'\n", ok ? 1 : 0, (unsigned)agentSteps.size(),
                        agentMsg.c_str(), agentTask.c_str());
          for (size_t i = 0; i < agentSteps.size(); i++)
            Serial.printf("[plan]   %u kind=%u %s\n", (unsigned)(i + 1), agentSteps[i].kind, agentSteps[i].label.c_str());
          agentMsg = "";
        } else if (spec.startsWith("plan ")) {
          agentTask = spec.substring(5);
          agentTask.trim();
          agentPhase = AgentPhase::Input;
          agentPlanTask();
        } else if (spec == "targetos") {
          Serial.printf("[llm] targetos=%s (%s)\n", LLM.targetOs.c_str(), LLM.targetOsLabel().c_str());
        } else if (spec.startsWith("targetos ")) {
          LLM.setTargetOs(spec.substring(9));
          Serial.printf("[llm] targetos=%s (%s) saved\n", LLM.targetOs.c_str(), LLM.targetOsLabel().c_str());
        } else if (spec.length()) {
          Serial.printf("[vk] key %s\n", spec.c_str());
          vkPress(spec);
        }
        break;
      }
      case '0':  // toggle periodic CH9329 0x01 status polling (bench)
        pollOff = !pollOff;
        Serial.printf("[probe] pollOff=%d\n", pollOff ? 1 : 0);
        break;
      case 'R':
        KM.disconnect();
        autoTried = false;
        scanSel = 0;
        KM.startScan(8000);
        break;
      default:
        break;
    }
    Serial.printf("[cmd] %c ready=%d\n", (char)c, KM.isReady() ? 1 : 0);
  }
  if (rawRelAt && (int32_t)(millis() - rawRelAt) >= 0) {
    rawRelAt = 0;
    if (KM.isReady()) {
      uint8_t z[6] = {0, 0, 0, 0, 0, 0};
      KM.sendKeyReport(0, z);
    }
  }
}

// ---------------------------------------------------------------------------
// setup / loop
// ---------------------------------------------------------------------------

void setup() {
  Serial.setRxBufferSize(8192);  // bridge replies can exceed the default CDC RX buffer
  Serial.begin(115200);
  wifiMemLog("boot-pre-m5");
  auto cfg = M5.config();
  M5Cardputer.begin(cfg, true);
  // M5GFX Cardputer/Cardputer-Adv panel spec is 135x240 with rotation_offset=1,
  // so rotation 0 already yields the landscape 240x135 frame (rotation 1 turns
  // the UI portrait). Pick whichever rotation gives width > height.
  D.setRotation(0);
  if (D.width() < D.height()) D.setRotation(2);
  D.setTextWrap(false);
  Serial.printf("[fb] display %dx%d rot=%u\n", (int)D.width(), (int)D.height(), (unsigned)D.getRotation());
  M5Cardputer.Display.setBrightness(70);
  M5Cardputer.Display.fillScreen(kFbPalette[0]);  // panel takes real RGB565, not palette indices
  wifiMemLog("after-m5");
  // 4bpp palette sprite on static DRAM: setColorDepth(4) selects palette_4bit,
  // setBuffer() binds gFrameBuf (bpp=0 keeps the depth), createPalette() fills
  // the 16 hardware colours. Then point the drawing helpers at the canvas.
  gShotCanvas.setColorDepth((uint8_t)4);
  gShotCanvas.setBuffer(gFrameBuf, 240, 135);
  bool palOk = gShotCanvas.createPalette(kFbPalette, 16);
  gShotCanvas.setRotation(0);
  gShotCanvas.setTextWrap(false);
  gShotCanvas.setTextSize(1);
  gGfx = &gShotCanvas;
  for (int i = 0; i < 16; i++) {
    uint16_t c = kFbPalette[i];
    gPalRgb332[i] = (uint8_t)((((c >> 13) & 0x07) << 5) | (((c >> 8) & 0x07) << 2) | ((c >> 3) & 0x03));
  }
  Serial.printf("[fb] back buffer 4bit %u bytes static, palette ok=%d, tile digests %u bytes\n",
                (unsigned)sizeof(gFrameBuf), palOk ? 1 : 0, (unsigned)sizeof(gTileDigest));

  KM.onReady = []() {
    wifiMemLog("ble-ready");
    st = KmStatus();
    memset(infoQState, 0, sizeof(infoQState));
    autoTried = true;
    tab = Tab::Info;
    localMenu = false;
    mouseLayer = false;
    mouseToggle = false;
    g0Pending = false;
    memset(lastKb, 0, sizeof(lastKb));
    lastTx = "idle";
    lastPollAt = 0;
    KM.queryInfo();
    KM.queryBonds();
    KM.queryDefaultTarget();
    dirtyAt = millis();
    Serial.printf("[km] ready rssi=%d mtu=%u noRsp=%d\n", (int)KM.rssi(), KM.mtu(), KM.writeNoRsp() ? 1 : 0);
  };
  KM.onLost = []() {
    localMenu = false;
    mouseLayer = false;
    mouseToggle = false;
    g0Pending = false;
    memset(lastKb, 0, sizeof(lastKb));
    st = KmStatus();
    infoEverOk = false;
    memset(infoQState, 0, sizeof(infoQState));
    autoTried = false;
    scanSel = 0;
    dirtyAt = millis();
    Serial.println("[km] link lost");
  };

  if (!KM.begin()) {
    Serial.println("[km] BLE init failed");
  }
  wifiMemLog("after-ble-begin");
  Macros.begin();
  LLM.begin();
  WIFI.begin();
  SSH.onData = [](const uint8_t *d, size_t n) {
    term.feed(d, n);
    dirtyAt = millis();
  };
  SSH.onState = []() { dirtyAt = millis(); };
  term.reset();
  sshLoadPrefs();
  gyroLoadPrefs();
  Serial.printf("[imu] enabled=%d type=%d gyro-sens=%.1f invx=%d invy=%d\n", M5.Imu.isEnabled() ? 1 : 0,
                (int)M5.Imu.getType(), gyroSens, gyroInvX ? 1 : 0, gyroInvY ? 1 : 0);
  SSH.selfTest();
  macroSelfTestOk = Macros.selfTest(macroSelfTest);
  Serial.printf("[macro] selftest %s (%s) files=%u sd=%d\n", macroSelfTestOk ? "ok" : "FAIL",
                macroSelfTest.c_str(), (unsigned)Macros.files().size(), Macros.sdReady() ? 1 : 0);
  KM.startScan(8000);
  Serial.printf("[boot] heap=%u sd=%d\n", (unsigned)ESP.getFreeHeap(), Macros.sdReady() ? 1 : 0);
  wifiMemLog("boot-done");
  dirtyAt = millis();
}

void loop() {
  uint32_t now = millis();
  M5Cardputer.update();
  KM.loop();
  handleFrames();

  // auto-connect: saved address as soon as it appears; otherwise once the scan
  // finishes, prefer the named KeyMod with the strongest signal.
  if (KM.state() == KeyModClient::Scanning && !autoTried) {
    auto devs = KM.devices();
    bool connected = false;
    if (KM.hasLast()) {
      for (auto &d : devs) {
        if (d.addr == KM.lastAddr()) {
          autoTried = true;
          KM.connectTo(d.addr);
          connected = true;
          break;
        }
      }
    }
    if (!connected && !KM.isScanning() && !devs.empty()) {
      // devices() is sorted by RSSI descending: pick the nearest KeyMod
      int pick = 0;
      autoTried = true;
      scanSel = pick;
      Serial.printf("[auto] pick %d %s (%s) rssi=%d\n", pick, devs[pick].addr.toString().c_str(),
                    devs[pick].name, (int)devs[pick].rssi);
      KM.connectTo(devs[pick].addr);
    }
  }

  // media release pulse
  if (mediaRelAt && (int32_t)(now - mediaRelAt) >= 0) {
    mediaRelAt = 0;
    if (mediaRelRid) KM.sendMedia(mediaRelRid, 0, 0, 0);
  }

  // status polling: 1 Hz when CH9329 0x01 answers, slow 5 s probe otherwise
  if (KM.isReady()) {
    uint32_t pollEvery = infoEverOk ? 1000 : 15000;
    if (!pollOff && !KM.tunnelPending() && !KM.tunnelOpen() && (lastPollAt == 0 || now - lastPollAt >= pollEvery)) {
      lastPollAt = now;
      KM.queryInfo();
      if (!infoEverOk) {
        // this firmware answers BLE-Eth INFO 0x1F + GET_DEFAULT 0x21 instead
        KM.bleEthInfo();
        KM.queryDefaultTarget();
      }
    }
    if (st.hasInfo && now - st.infoAt > 4500) {
      st.hasInfo = false;
      dirtyAt = now;
    }
  }

  infoQueryPoll(now);
  handleSerialConsole();
  handleKeys();
  SSH.loop();
  WIFI.loop();
  Macros.pump(KM);
  agentTick();
  if (Macros.running()) dirtyAt = now;

  if ((now - lastDraw >= 120) || (dirtyAt && now - lastDraw >= 45)) {
    dirtyAt = 0;
    uint32_t tDraw = millis();
    draw();
    gDrawMs += millis() - tDraw;
    lastDraw = now;
  }

  static uint32_t lastBeat = 0;
  if (now - lastBeat >= 2000) {
    lastBeat = now;
    Serial.printf("[hb] t=%lu st=%s devs=%u sel=%d heap=%u max=%u frames=%lu txerr=%lu push=%lu/%u f=%lu tot=%lu drawMs=%lu\n", (unsigned long)now,
                  KM.stateText(), (unsigned)KM.devices().size(), scanSel, (unsigned)ESP.getFreeHeap(),
                  (unsigned)ESP.getMaxAllocHeap(), (unsigned long)st.frames, (unsigned long)KM.errorCount(),
                  (unsigned long)gPushPixels, (unsigned)gPushRects, (unsigned long)gPushTotFrames,
                  (unsigned long)gPushTotPx, (unsigned long)gDrawMs);
  }
  delay(2);
}
