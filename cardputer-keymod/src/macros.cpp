#include "macros.h"

#include <SD.h>
#include <SPI.h>

MacroEngine Macros;

// Cardputer-Adv microSD slot (SPI): SCK=40, MISO=39, MOSI=14, CS=12
static const int SD_SCK = 40;
static const int SD_MISO = 39;
static const int SD_MOSI = 14;
static const int SD_CS = 12;

// Built-in demo macros (flash-resident, always listed; an SD macro of the
// same name in /macros/<name>.txt overrides the built-in). They only press
// shortcuts that lock the screen, open common apps, take a screenshot or
// adjust media volume -- nothing destructive, no shell commands.
struct BuiltinMacro {
  const char *name;
  const char *desc;
  const char *body;
};

static const BuiltinMacro BUILTIN[] = {
    {"hello", "type a Hello greeting and press Enter",
     "# built-in demo: type text and press Enter on the target\n"
     "type Hello from KeyCmd!\n"
     "key enter\n"},
    {"terminal", "open a terminal on Linux desktops and run uname -a",
     "# open a terminal on most Linux desktops, then run a command\n"
     "key ctrl+alt+t\n"
     "delay 800\n"
     "type uname -a\n"
     "key enter\n"},
    // universal media keys
    {"mute", "mute audio (all OS)", "media mute\n"},
    {"volup", "volume up (all OS)", "media volup\n"},
    {"voldown", "volume down (all OS)", "media voldown\n"},
    // macOS
    {"mac-en", "switch macOS input source (Ctrl+Space) before typed launchers",
     "key ctrl+space\n"},
    {"mac-lock", "lock the screen on macOS (Ctrl+Cmd+Q)", "key ctrl+cmd+q\n"},
    {"mac-terminal", "open Terminal on macOS via Spotlight (needs English input source)",
     "key cmd+space\ndelay 800\ntype Terminal\ndelay 300\nkey enter\n"},
    {"mac-browser", "open Safari on macOS via Spotlight (needs English input source)",
     "key cmd+space\ndelay 800\ntype Safari\ndelay 300\nkey enter\n"},
    {"mac-shot", "take a full screenshot on macOS (Cmd+Shift+3, saves to Desktop)", "key cmd+shift+3\n"},
    // Windows
    {"win-lock", "lock Windows (Win+L)", "key win+l\n"},
    {"win-terminal", "open cmd on Windows via Run (needs English input source)",
     "key win+r\ndelay 800\ntype cmd\ndelay 300\nkey enter\n"},
    {"win-browser", "open Edge on Windows via Run (needs English input source)",
     "key win+r\ndelay 800\ntype msedge\ndelay 300\nkey enter\n"},
    {"win-shot", "open the Snipping Tool on Windows (Win+Shift+S)", "key win+shift+s\n"},
    {"win-files", "open File Explorer on Windows (Win+E)", "key win+e\n"},
    // Linux desktops (GNOME / KDE / XFCE defaults)
    {"linux-lock", "lock the screen on Linux (Super+L)", "key win+l\n"},
    {"linux-terminal", "open a terminal on Linux (Ctrl+Alt+T)", "key ctrl+alt+t\n"},
    {"linux-shot", "take a screenshot on Linux (PrtSc)", "key prtsc\n"},
};
static const size_t BUILTIN_COUNT = sizeof(BUILTIN) / sizeof(BUILTIN[0]);

// ---------------------------------------------------------------------------
// key helpers
// ---------------------------------------------------------------------------

static uint8_t modBit(const String &tok) {
  String t = tok;
  t.toLowerCase();
  if (t == "ctrl" || t == "control") return 0x01;
  if (t == "shift") return 0x02;
  if (t == "alt" || t == "opt" || t == "option") return 0x04;
  if (t == "gui" || t == "win" || t == "cmd" || t == "super" || t == "meta") return 0x08;
  return 0;
}

static bool asciiToHid(char c, uint8_t &mods, uint8_t &usage) {
  mods = 0;
  if (c >= 'a' && c <= 'z') {
    usage = 0x04 + (c - 'a');
    return true;
  }
  if (c >= 'A' && c <= 'Z') {
    usage = 0x04 + (c - 'A');
    mods = 0x02;
    return true;
  }
  if (c >= '1' && c <= '9') {
    usage = 0x1E + (c - '1');
    return true;
  }
  switch (c) {
    case '0': usage = 0x27; return true;
    case ' ': usage = 0x2C; return true;
    case '-': usage = 0x2D; return true;
    case '=': usage = 0x2E; return true;
    case '[': usage = 0x2F; return true;
    case ']': usage = 0x30; return true;
    case '\\': usage = 0x31; return true;
    case ';': usage = 0x33; return true;
    case '\'': usage = 0x34; return true;
    case '`': usage = 0x35; return true;
    case ',': usage = 0x36; return true;
    case '.': usage = 0x37; return true;
    case '/': usage = 0x38; return true;
    case '!': usage = 0x1E; mods = 0x02; return true;
    case '@': usage = 0x1F; mods = 0x02; return true;
    case '#': usage = 0x20; mods = 0x02; return true;
    case '$': usage = 0x21; mods = 0x02; return true;
    case '%': usage = 0x22; mods = 0x02; return true;
    case '^': usage = 0x23; mods = 0x02; return true;
    case '&': usage = 0x24; mods = 0x02; return true;
    case '*': usage = 0x25; mods = 0x02; return true;
    case '(': usage = 0x26; mods = 0x02; return true;
    case ')': usage = 0x27; mods = 0x02; return true;
    case '_': usage = 0x2D; mods = 0x02; return true;
    case '+': usage = 0x2E; mods = 0x02; return true;
    case '{': usage = 0x2F; mods = 0x02; return true;
    case '}': usage = 0x30; mods = 0x02; return true;
    case '|': usage = 0x31; mods = 0x02; return true;
    case ':': usage = 0x33; mods = 0x02; return true;
    case '"': usage = 0x34; mods = 0x02; return true;
    case '~': usage = 0x35; mods = 0x02; return true;
    case '<': usage = 0x36; mods = 0x02; return true;
    case '>': usage = 0x37; mods = 0x02; return true;
    case '?': usage = 0x38; mods = 0x02; return true;
  }
  return false;
}

static bool keyNameToHid(const String &name, uint8_t &usage) {
  String n = name;
  n.toLowerCase();
  if (n.length() == 1) {
    uint8_t m;
    return asciiToHid(n[0], m, usage);
  }
  if (n == "enter" || n == "return") { usage = 0x28; return true; }
  if (n == "esc" || n == "escape") { usage = 0x29; return true; }
  if (n == "backspace" || n == "bksp") { usage = 0x2A; return true; }
  if (n == "tab") { usage = 0x2B; return true; }
  if (n == "space") { usage = 0x2C; return true; }
  if (n == "capslock" || n == "caps") { usage = 0x39; return true; }
  if (n == "f1") { usage = 0x3A; return true; }
  if (n == "f2") { usage = 0x3B; return true; }
  if (n == "f3") { usage = 0x3C; return true; }
  if (n == "f4") { usage = 0x3D; return true; }
  if (n == "f5") { usage = 0x3E; return true; }
  if (n == "f6") { usage = 0x3F; return true; }
  if (n == "f7") { usage = 0x40; return true; }
  if (n == "f8") { usage = 0x41; return true; }
  if (n == "f9") { usage = 0x42; return true; }
  if (n == "f10") { usage = 0x43; return true; }
  if (n == "f11") { usage = 0x44; return true; }
  if (n == "f12") { usage = 0x45; return true; }
  if (n == "prtsc" || n == "printscreen") { usage = 0x46; return true; }
  if (n == "scrolllock") { usage = 0x47; return true; }
  if (n == "pause") { usage = 0x48; return true; }
  if (n == "insert" || n == "ins") { usage = 0x49; return true; }
  if (n == "home") { usage = 0x4A; return true; }
  if (n == "pageup" || n == "pgup") { usage = 0x4B; return true; }
  if (n == "del" || n == "delete") { usage = 0x4C; return true; }
  if (n == "end") { usage = 0x4D; return true; }
  if (n == "pagedown" || n == "pgdn") { usage = 0x4E; return true; }
  if (n == "right") { usage = 0x4F; return true; }
  if (n == "left") { usage = 0x50; return true; }
  if (n == "down") { usage = 0x51; return true; }
  if (n == "up") { usage = 0x52; return true; }
  if (n == "menu" || n == "app") { usage = 0x65; return true; }
  return false;
}

static uint8_t mediaMask(const String &name, uint8_t &reportId) {
  String n = name;
  n.toLowerCase();
  reportId = 0x02;
  if (n == "volup" || n == "volumeup" || n == "vol+") return 0x01;
  if (n == "voldown" || n == "volumedown" || n == "vol-") return 0x02;
  if (n == "mute") return 0x04;
  if (n == "playpause" || n == "play") return 0x08;
  if (n == "next") return 0x10;
  if (n == "prev") return 0x20;
  if (n == "stop") return 0x40;
  if (n == "eject") return 0x80;
  reportId = 0x03;
  if (n == "brightdown" || n == "bright-") return 0x01;
  if (n == "brightup" || n == "bright+") return 0x02;
  if (n == "mission") return 0x04;
  if (n == "launchpad") return 0x08;
  reportId = 0;
  return 0;
}

static uint8_t btnMask(const String &name) {
  String n = name;
  n.toLowerCase();
  if (n == "left" || n == "l") return 0x01;
  if (n == "right" || n == "r") return 0x02;
  if (n == "middle" || n == "mid" || n == "m") return 0x04;
  return 0;
}

// ---------------------------------------------------------------------------
// store
// ---------------------------------------------------------------------------

// Mount the microSD card, retrying on failure. A freshly inserted or freshly
// powered card can answer CMD0/CMD8 yet keep ACMD41 idle past the SD driver's
// 3 s timeout (observed as "APP_OP_COND failed: 1" on the first boot after
// inserting a card, while a hot remount right afterwards succeeded). Calling
// SD.end() drops CS and lets the card see a fresh init sequence.
static bool sdMountRetry(int attempts) {
  for (int i = 1; i <= attempts; i++) {
    SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
    if (SD.begin(SD_CS, SPI, 4000000, "/sd", 5, false)) return true;
    Serial.printf("[macro] sd mount attempt %d/%d failed\n", i, attempts);
    SD.end();
    delay(150);
  }
  return false;
}

void MacroEngine::begin() {
  // 2 attempts at boot: keeps the no-card boot penalty to one extra timeout.
  _sdReady = sdMountRetry(2);
  Serial.printf("[macro] sd mount %s\n", _sdReady ? "ok" : "failed");
  refresh();
}

void MacroEngine::remount() {
  SD.end();
  _sdReady = sdMountRetry(3);
  refresh();
  Serial.printf("[macro] sd remount sd=%d files=%u\n", _sdReady ? 1 : 0, (unsigned)_files.size());
  for (size_t i = 0; i < _files.size(); i++)
    Serial.printf("[macro]   %s %s\n", _files[i].onSd ? "SD" : "builtin", _files[i].name.c_str());
}

void MacroEngine::refresh() {
  _files.clear();
  if (_sdReady) {
    File dir = SD.open("/macros");
    if (dir && dir.isDirectory()) {
      for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
        if (f.isDirectory()) {
          f.close();
          continue;
        }
        String nm = f.name();
        int slash = nm.lastIndexOf('/');
        if (slash >= 0) nm = nm.substring(slash + 1);
        // display/planner name without the .txt suffix, so /macros/mac-lock.txt
        // overrides the built-in "mac-lock"
        if (nm.length() && !nm.startsWith(".") && !nm.startsWith("_")) {
          String name = nm;
          if (name.endsWith(".txt") || name.endsWith(".TXT")) name = name.substring(0, name.length() - 4);
          MacroFile m;
          m.name = name;
          m.path = String("/macros/") + nm;
          m.onSd = true;
          _files.push_back(m);
        }
        f.close();
      }
      dir.close();
    }
  }
  // Built-in demo macros are always listed. An SD macro with the same name
  // wins; the built-in is then skipped (the SD file can live in subfolders or
  // keep any extension, its displayed name is what matters).
  for (size_t i = 0; i < BUILTIN_COUNT; i++) {
    bool overridden = false;
    for (size_t k = 0; k < _files.size(); k++) {
      if (_files[k].name == BUILTIN[i].name) {
        overridden = true;
        break;
      }
    }
    if (overridden) continue;
    MacroFile m;
    m.name = String(BUILTIN[i].name);
    m.path = "";
    m.onSd = false;
    _files.push_back(m);
  }
}

bool MacroEngine::startFile(int index) {
  if (_running) return false;
  if (index < 0 || index >= (int)_files.size()) return false;
  const MacroFile &m = _files[index];
  String body;
  if (m.onSd) {
    File f = SD.open(m.path, FILE_READ);
    if (!f) {
      _lastErr = "open failed";
      return false;
    }
    body = f.readString();
    f.close();
  } else {
    for (size_t i = 0; i < BUILTIN_COUNT; i++) {
      if (m.name == BUILTIN[i].name) body = BUILTIN[i].body;
    }
  }
  return startText(m.name, body);
}

bool MacroEngine::startText(const String &name, const String &body) {
  if (_running) return false;
  _lastErr = "";
  if (!compile(body)) {
    _running = false;
    return false;
  }
  if (_atoms.empty()) {
    _lastErr = "empty macro";
    return false;
  }
  _runName = name;
  _pc = 0;
  _relPending = false;
  _relMods = 0;
  _nextAt = millis();
  _running = true;
  return true;
}

bool MacroEngine::selfTest(String &detail) {
  if (_running) {
    detail = "busy";
    return false;
  }
  String prevErr = _lastErr;
  // 1) every grammar command compiles to atoms
  const char *good =
      "type Hi!\n"
      "key ctrl+alt+t\n"
      "delay 120\n"
      "down shift\n"
      "up shift\n"
      "mouse move 12 -4\n"
      "mouse click left\n"
      "mouse down right\n"
      "mouse up right\n"
      "wheel 2\n"
      "media volup\n"
      "media mute\n";
  bool ok1 = compile(good);
  size_t atoms = _atoms.size();
  bool noErr = _lastErr.length() == 0;
  // 2) unknown commands / keys are reported, valid lines still compile
  bool ok2 = compile("bogus x\nkey nosuchkey\ntype ok\n");
  bool flagged = _lastErr.indexOf("bad line") >= 0;
  // 3) a script with no valid line fails cleanly
  bool ok3 = compile("bogus only\n");
  bool emptyFails = (!ok3 && _atoms.empty());
  // 4) abort leaves the engine idle
  _running = true;
  abort();
  bool abortOk = !_running;
  _atoms.clear();
  _lastErr = prevErr;
  bool ok = ok1 && noErr && atoms >= 17 && ok2 && flagged && emptyFails && abortOk;
  char d[72];
  snprintf(d, sizeof(d), "%s atoms=%u badline=%d abort=%d", ok ? "ok" : "FAIL", (unsigned)atoms,
           flagged ? 1 : 0, abortOk ? 1 : 0);
  detail = d;
  return ok;
}

// "name (description), ..." for every currently listed macro (SD macros have
// no description), used by the Agent planner prompt.
String MacroEngine::catalogText() const {
  String out;
  for (size_t i = 0; i < _files.size(); i++) {
    if (out.length()) out += ", ";
    out += _files[i].name;
    if (!_files[i].onSd) {
      for (size_t k = 0; k < BUILTIN_COUNT; k++) {
        if (_files[i].name == BUILTIN[k].name) {
          out += " (";
          out += BUILTIN[k].desc;
          out += ")";
          break;
        }
      }
    }
  }
  return out;
}

// Compile every built-in demo macro body without running it (no KeyMod
// traffic, no HID output). Returns false if any body has a bad line.
bool MacroEngine::checkBuiltins(String &detail) {
  if (_running) {
    detail = "busy";
    return false;
  }
  String prevErr = _lastErr;
  int bad = 0;
  size_t total = 0;
  for (size_t i = 0; i < BUILTIN_COUNT; i++) {
    bool ok = compile(BUILTIN[i].body);
    size_t atoms = _atoms.size();
    bool clean = ok && _lastErr.length() == 0;
    Serial.printf("[macro] check %s %s atoms=%u%s%s\n", clean ? "ok" : "FAIL", BUILTIN[i].name, (unsigned)atoms,
                  _lastErr.length() ? " err=" : "", _lastErr.c_str());
    if (!clean) bad++;
    total += atoms;
  }
  _atoms.clear();
  _lastErr = prevErr;
  char d[72];
  snprintf(d, sizeof(d), "builtins=%u bad=%d atoms=%u", (unsigned)BUILTIN_COUNT, bad, (unsigned)total);
  detail = d;
  return bad == 0;
}

void MacroEngine::abort() {
  _running = false;
  _atoms.clear();
}

void MacroEngine::emitKey(uint8_t mods, uint8_t usage, uint8_t relMods, uint16_t gap) {
  Atom a = {};
  a.kind = A_KEY;
  a.a = mods;
  a.b = usage;
  a.d = relMods;
  a.wait = gap;
  _atoms.push_back(a);
}

void MacroEngine::emitDelay(uint16_t ms) {
  Atom a = {};
  a.kind = A_DELAY;
  a.wait = ms;
  _atoms.push_back(a);
}

void MacroEngine::emitMedia(uint8_t reportId, uint8_t b1) {
  Atom a = {};
  a.kind = A_MEDIA;
  a.a = reportId;
  a.b = b1;
  a.wait = 45;
  _atoms.push_back(a);
}

bool MacroEngine::compile(const String &body) {
  _atoms.clear();
  _atoms.reserve(64);
  uint8_t heldMods = 0;
  uint8_t heldBtn = 0;
  int badLines = 0;

  int pos = 0;
  while (pos <= (int)body.length()) {
    int nl = body.indexOf('\n', pos);
    String line = (nl < 0) ? body.substring(pos) : body.substring(pos, nl);
    pos = (nl < 0) ? (int)body.length() + 1 : nl + 1;
    line.replace("\r", "");
    line.trim();
    if (line.length() == 0 || line.startsWith("#")) continue;

    int sp = line.indexOf(' ');
    String cmd = (sp < 0) ? line : line.substring(0, sp);
    String arg = (sp < 0) ? String("") : line.substring(sp + 1);
    cmd.toLowerCase();
    arg.trim();

    if (cmd == "type") {
      for (size_t i = 0; i < arg.length(); i++) {
        uint8_t m = 0, u = 0;
        if (asciiToHid(arg[i], m, u)) {
          emitKey((uint8_t)(heldMods | m), u, heldMods, 26);
        }
      }
    } else if (cmd == "key") {
      uint8_t mods = 0, usage = 0;
      bool ok = true;
      int tokStart = 0;
      String lastTok;
      for (int i = 0; i <= (int)arg.length(); i++) {
        if (i == (int)arg.length() || arg[i] == '+') {
          String tok = arg.substring(tokStart, i);
          tok.trim();
          tokStart = i + 1;
          if (i == (int)arg.length()) {
            lastTok = tok;
            break;
          }
          uint8_t mb = modBit(tok);
          if (mb)
            mods |= mb;
          else
            ok = false;
        }
      }
      if (ok && lastTok.length() == 1) {
        uint8_t m = 0, u = 0;
        if (asciiToHid(lastTok[0], m, u)) {
          mods |= m;
          usage = u;
        } else {
          ok = false;
        }
      } else if (ok) {
        ok = keyNameToHid(lastTok, usage);
      }
      if (ok)
        emitKey((uint8_t)(heldMods | mods), usage, heldMods, 30);
      else
        badLines++;
    } else if (cmd == "down" || cmd == "up") {
      uint8_t mb = modBit(arg);
      if (!mb) {
        badLines++;
      } else {
        if (cmd == "down")
          heldMods |= mb;
        else
          heldMods &= (uint8_t)~mb;
        Atom a = {};
        a.kind = A_MODS;
        a.a = heldMods;
        a.wait = 15;
        _atoms.push_back(a);
      }
    } else if (cmd == "delay") {
      long ms = arg.toInt();
      if (ms < 0) ms = 0;
      if (ms > 30000) ms = 30000;
      emitDelay((uint16_t)ms);
    } else if (cmd == "wheel") {
      int n = (int)arg.toInt();
      Atom a = {};
      a.kind = A_MOUSE;
      a.a = heldBtn;
      a.wheel = (int8_t)n;
      a.wait = 18;
      _atoms.push_back(a);
    } else if (cmd == "mouse") {
      int sp2 = arg.indexOf(' ');
      String sub = (sp2 < 0) ? arg : arg.substring(0, sp2);
      String rest = (sp2 < 0) ? String("") : arg.substring(sp2 + 1);
      sub.toLowerCase();
      rest.trim();
      if (sub == "move") {
        int sp3 = rest.indexOf(' ');
        int dx = (sp3 < 0) ? rest.toInt() : rest.substring(0, sp3).toInt();
        int dy = (sp3 < 0) ? 0 : rest.substring(sp3 + 1).toInt();
        if (dx < -127) dx = -127;
        if (dx > 127) dx = 127;
        if (dy < -127) dy = -127;
        if (dy > 127) dy = 127;
        Atom a = {};
        a.kind = A_MOUSE;
        a.a = heldBtn;
        a.dx = (int8_t)dx;
        a.dy = (int8_t)dy;
        a.wait = 14;
        _atoms.push_back(a);
      } else if (sub == "click") {
        uint8_t bm = btnMask(rest);
        Atom d = {};
        d.kind = A_MOUSE;
        d.a = (uint8_t)(heldBtn | bm);
        d.wait = 40;
        _atoms.push_back(d);
        Atom u = {};
        u.kind = A_MOUSE;
        u.a = heldBtn;
        u.wait = 20;
        _atoms.push_back(u);
      } else if (sub == "down" || sub == "up") {
        uint8_t bm = btnMask(rest);
        if (sub == "down")
          heldBtn |= bm;
        else
          heldBtn &= (uint8_t)~bm;
        Atom a = {};
        a.kind = A_MOUSE;
        a.a = heldBtn;
        a.wait = 18;
        _atoms.push_back(a);
      } else {
        badLines++;
      }
    } else if (cmd == "media") {
      uint8_t rid = 0;
      uint8_t mask = mediaMask(arg, rid);
      if (mask) {
        emitMedia(rid, mask);
        emitDelay(40);
        emitMedia(rid, 0);
      } else {
        badLines++;
      }
    } else {
      badLines++;
    }
  }

  if (badLines > 0) {
    _lastErr = String(badLines) + " bad line(s)";
  }
  return !_atoms.empty();
}

void MacroEngine::pump(KeyModClient &km) {
  if (!_running) return;
  uint32_t now = millis();
  uint8_t zeros[6] = {0, 0, 0, 0, 0, 0};

  if (_relPending && (int32_t)(now - _relAt) >= 0) {
    _relPending = false;
    km.sendKeyReport(_relMods, zeros);
  }
  if ((int32_t)(now - _nextAt) < 0) return;

  if (_pc >= _atoms.size()) {
    if (_relPending) return;
    km.sendKeyReport(0, zeros);
    _running = false;
    return;
  }

  const Atom a = _atoms[_pc++];
  switch (a.kind) {
    case A_KEY: {
      uint8_t keys[6] = {0, 0, 0, 0, 0, 0};
      keys[0] = a.b;
      km.sendKeyReport(a.a, keys);
      _relPending = true;
      _relMods = a.d;
      _relAt = now + 12;
      _nextAt = now + a.wait;
      break;
    }
    case A_MODS:
      km.sendKeyReport(a.a, zeros);
      _nextAt = now + a.wait;
      break;
    case A_DELAY:
      _nextAt = now + a.wait;
      break;
    case A_MOUSE:
      km.sendMouse(a.a, a.dx, a.dy, a.wheel);
      _nextAt = now + a.wait;
      break;
    case A_MEDIA:
      km.sendMedia(a.a, a.b, 0, 0);
      _nextAt = now + a.wait;
      break;
  }
}
