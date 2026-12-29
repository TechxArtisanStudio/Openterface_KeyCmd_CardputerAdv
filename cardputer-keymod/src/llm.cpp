#include "llm.h"

#include "http.h"
#include "macros.h"
#include "wifi.h"

#include <Preferences.h>

LlmClient LLM;

static const char *LLM_NS = "kmcomp";

static String normTargetOs(String s) {
  s.toLowerCase();
  s.trim();
  if (s == "mac" || s == "macos" || s == "osx" || s == "macbook") return "mac";
  if (s == "win" || s == "windows") return "win";
  if (s == "linux") return "linux";
  return "auto";
}

// simple whole-word match in a lower-cased ASCII string
static bool hasWord(const String &low, const char *w) {
  int wl = (int)strlen(w);
  int pos = 0;
  while ((pos = low.indexOf(w, pos)) >= 0) {
    bool lb = (pos == 0) || !isalnum((unsigned char)low[pos - 1]);
    bool rb = (pos + wl >= (int)low.length()) || !isalnum((unsigned char)low[pos + wl]);
    if (lb && rb) return true;
    pos += wl;
  }
  return false;
}

// ---------------------------------------------------------------------------
// config persistence
// ---------------------------------------------------------------------------

void LlmClient::load() {
  Preferences p;
  p.begin(LLM_NS, true);
  url = p.isKey("llmUrl") ? p.getString("llmUrl", "mock") : "mock";
  model = p.isKey("llmModel") ? p.getString("llmModel", "mock-model") : "mock-model";
  key = p.isKey("llmKey") ? p.getString("llmKey", "") : "";
  sttUrl = p.isKey("sttUrl") ? p.getString("sttUrl", "") : "";
  sttModel = p.isKey("sttModel") ? p.getString("sttModel", "whisper-1") : "whisper-1";
  sttKey = p.isKey("sttKey") ? p.getString("sttKey", "") : "";
  targetOs = p.isKey("targetOs") ? p.getString("targetOs", "auto") : "auto";
  p.end();
  if (url.length() == 0) url = "mock";
  if (model.length() == 0) model = "mock-model";
  if (sttModel.length() == 0) sttModel = "whisper-1";
  targetOs = normTargetOs(targetOs);
}

void LlmClient::save() {
  targetOs = normTargetOs(targetOs);
  Preferences p;
  p.begin(LLM_NS, false);
  p.putString("llmUrl", url);
  p.putString("llmModel", model);
  p.putString("llmKey", key);
  p.putString("sttUrl", sttUrl);
  p.putString("sttModel", sttModel);
  p.putString("sttKey", sttKey);
  p.putString("targetOs", targetOs);
  p.end();
}

void LlmClient::resetDefaults() {
  url = "mock";
  model = "mock-model";
  key = "";
  sttUrl = "";
  sttModel = "whisper-1";
  sttKey = "";
  targetOs = "auto";
  save();
}

void LlmClient::begin() {
  load();
  Serial.printf("[llm] config url=%s model=%s keylen=%u mode=%s stturl=%s sttmodel=%s sttkeylen=%u targetos=%s\n",
                url.c_str(), model.c_str(), (unsigned)key.length(), modeText().c_str(), sttUrl.c_str(),
                sttModel.c_str(), (unsigned)sttKey.length(), targetOs.c_str());
}

String LlmClient::targetOsLabel() const {
  if (targetOs == "mac") return "macOS";
  if (targetOs == "win") return "Windows";
  if (targetOs == "linux") return "Linux";
  return "Auto";
}

void LlmClient::cycleTargetOs() {
  if (targetOs == "auto") targetOs = "mac";
  else if (targetOs == "mac") targetOs = "win";
  else if (targetOs == "win") targetOs = "linux";
  else targetOs = "auto";
  save();
}

void LlmClient::setTargetOs(const String &os) {
  targetOs = normTargetOs(os);
  save();
}

// Fixed setting wins; in "auto" mode infer from words in the task, default macOS.
String LlmClient::resolveOs(const String &task) const {
  if (targetOs == "mac" || targetOs == "win" || targetOs == "linux") return targetOs;
  String low = task;
  low.toLowerCase();
  if (low.indexOf("linux") >= 0 || low.indexOf("ubuntu") >= 0 || low.indexOf("gnome") >= 0 || low.indexOf("kde") >= 0) {
    return "linux";
  }
  if (low.indexOf("windows") >= 0 || low.indexOf("win10") >= 0 || low.indexOf("win11") >= 0 || hasWord(low, "win")) {
    return "win";
  }
  if (low.indexOf("mac") >= 0 || low.indexOf("osx") >= 0) return "mac";
  return "mac";
}

bool LlmClient::demoMacroFor(const String &task, String &macroName) const {
  macroName = "";
  String low = task;
  low.toLowerCase();
  String os = resolveOs(low);
  String name = "";
  if (hasWord(low, "hello")) {
    name = "hello";
  } else if (low.indexOf("mute") >= 0) {
    name = "mute";
  } else if (low.indexOf("volume up") >= 0 || low.indexOf("vol up") >= 0 || low.indexOf("louder") >= 0 ||
             hasWord(low, "volup")) {
    name = "volup";
  } else if (low.indexOf("volume down") >= 0 || low.indexOf("vol down") >= 0 || low.indexOf("quieter") >= 0 ||
             hasWord(low, "voldown")) {
    name = "voldown";
  } else if (low.indexOf("lock") >= 0) {
    name = os + "-lock";
  } else if (low.indexOf("screenshot") >= 0 || low.indexOf("screen shot") >= 0 || low.indexOf("screen grab") >= 0 ||
             hasWord(low, "shot") || hasWord(low, "snip")) {
    name = os + "-shot";
  } else if (low.indexOf("browser") >= 0 || hasWord(low, "safari") || hasWord(low, "edge") || hasWord(low, "chrome") ||
             hasWord(low, "firefox") || hasWord(low, "internet") || hasWord(low, "web")) {
    if (os != "linux") name = os + "-browser";  // no browser preset for Linux
  } else if (hasWord(low, "terminal") || hasWord(low, "shell") || hasWord(low, "cmd") ||
             hasWord(low, "console") || low.indexOf("command prompt") >= 0) {
    name = os + "-terminal";
  } else if (os == "win" && (hasWord(low, "explorer") || low.indexOf("file manager") >= 0 || hasWord(low, "files") ||
                             hasWord(low, "folder"))) {
    name = "win-files";
  }
  if (name.length() == 0) return false;
  const auto &fs = Macros.files();
  for (size_t k = 0; k < fs.size(); k++) {
    if (fs[k].name == name) {
      macroName = name;
      return true;
    }
  }
  return false;
}

bool LlmClient::isMock() const {
  return !(url.startsWith("http://") || url.startsWith("https://"));
}

String LlmClient::hostOf(const String &u) const {
  int p = u.indexOf("://");
  String s = (p >= 0) ? u.substring(p + 3) : u;
  int slash = s.indexOf('/');
  if (slash >= 0) s = s.substring(0, slash);
  return s;
}

String LlmClient::modeText() const {
  if (isMock()) return String("mock (local simulator)");
  return String(WIFI.gotIp() ? "wifi " : "bridge ") + model + " @" + hostOf(url);
}

// ---------------------------------------------------------------------------
// tiny JSON helpers (no ArduinoJson dependency)
// ---------------------------------------------------------------------------

static String jsonEscape(const String &in) {
  String out;
  out.reserve(in.length() + 16);
  for (size_t i = 0; i < in.length(); i++) {
    char c = in[i];
    switch (c) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default:
        if ((uint8_t)c < 0x20) {
          char buf[8];
          snprintf(buf, sizeof(buf), "\\u%04x", (unsigned)(uint8_t)c);
          out += buf;
        } else {
          out += c;
        }
    }
  }
  return out;
}

// Reads a JSON string starting at s[i] (skipping leading whitespace).
static bool readJsonString(const String &s, int &i, String &out) {
  out = "";
  while (i < (int)s.length() && (s[i] == ' ' || s[i] == '\n' || s[i] == '\r' || s[i] == '\t')) i++;
  if (i >= (int)s.length() || s[i] != '"') return false;
  i++;
  while (i < (int)s.length()) {
    char c = s[i++];
    if (c == '"') return true;
    if (c == '\\') {
      if (i >= (int)s.length()) return false;
      char e = s[i++];
      switch (e) {
        case 'n': out += '\n'; break;
        case 't': out += '\t'; break;
        case 'r': out += '\r'; break;
        case '"': out += '"'; break;
        case '\\': out += '\\'; break;
        case '/': out += '/'; break;
        case 'u': {
          if (i + 4 > (int)s.length()) return false;
          unsigned code = 0;
          for (int k = 0; k < 4; k++) {
            char h = s[i + k];
            code <<= 4;
            if (h >= '0' && h <= '9') code |= (unsigned)(h - '0');
            else if (h >= 'a' && h <= 'f') code |= (unsigned)(h - 'a' + 10);
            else if (h >= 'A' && h <= 'F') code |= (unsigned)(h - 'A' + 10);
            else return false;
          }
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
  return false;
}

static bool objString(const String &obj, const char *key, String &out) {
  String pat = String("\"") + key + "\"";
  int p = obj.indexOf(pat);
  if (p < 0) return false;
  int colon = obj.indexOf(':', p + pat.length());
  if (colon < 0) return false;
  int i = colon + 1;
  return readJsonString(obj, i, out);
}

// Extracts choices[0].message.content from an OpenAI-compatible reply.
static bool extractChatContent(const String &resp, String &content, String &err) {
  int ci = resp.indexOf("\"choices\"");
  if (ci < 0) {
    String m;
    if (objString(resp, "message", m) && m.length()) {
      err = String("API: ") + m;
    } else if (resp.indexOf("\"error\"") >= 0) {
      err = "API error response";
    } else {
      err = "Response has no choices";
    }
    return false;
  }
  int c = resp.indexOf("\"content\"", ci);
  if (c < 0) {
    err = "Response has no content";
    return false;
  }
  int colon = resp.indexOf(':', c + 9);
  if (colon < 0) {
    err = "Bad content field";
    return false;
  }
  int i = colon + 1;
  if (!readJsonString(resp, i, content)) {
    err = "Bad content string";
    return false;
  }
  return true;
}

// ---------------------------------------------------------------------------
// plan parsing (shared by real and mock replies)
// ---------------------------------------------------------------------------

// Make LLM-provided text safe to type over HID: one ASCII line, with common
// typographic punctuation folded to the ASCII character a US layout can emit
// (the macro engine drops anything it cannot map, which would corrupt shell
// commands that contain curly quotes or dashes).
static String sanitizeTypedText(const String &in) {
  String out;
  out.reserve(in.length() + 8);
  for (size_t i = 0; i < in.length(); i++) {
    unsigned char c = (unsigned char)in[i];
    if (c == '\r' || c == '\n' || c == '\t') {
      out += ' ';
      continue;
    }
    if (c < 0x20 || c == 0x7F) continue;
    if (c < 0x80) {
      out += (char)c;
      continue;
    }
    if (c == 0xE2 && i + 2 < in.length() && (unsigned char)in[i + 1] == 0x80) {
      unsigned char c3 = (unsigned char)in[i + 2];
      if (c3 == 0x98 || c3 == 0x99) { out += '\''; i += 2; continue; }   // U+2018/2019
      if (c3 == 0x9C || c3 == 0x9D) { out += '"'; i += 2; continue; }    // U+201C/201D
      if (c3 == 0x93 || c3 == 0x94) { out += '-'; i += 2; continue; }    // U+2013/2014
      if (c3 == 0xA6) { out += "..."; i += 2; continue; }                // U+2026
    }
    if (c == 0xC2 && i + 1 < in.length()) {
      unsigned char c2 = (unsigned char)in[i + 1];
      if (c2 == 0xA0) { out += ' '; i += 1; continue; }                  // NBSP
    }
    // other non-ASCII bytes are dropped (the HID map is US-ASCII only)
  }
  return out;
}

static bool parsePlanContent(const String &content, std::vector<LlmStep> &steps, String &err, String &titleOut) {
  steps.clear();
  titleOut = "";
  String s = content;
  s.trim();
  // Optional {"title":"...","steps":[...]} wrapper; a plain JSON array
  // (the older prompt format) is still accepted.
  String t;
  if (objString(s, "title", t)) {
    t.trim();
    t.replace("\r", " ");
    t.replace("\n", " ");
    if (t.length() > 48) t = t.substring(0, 48);
    titleOut = t;
  }
  int lb = s.indexOf('[');
  int rb = s.lastIndexOf(']');
  String arr;
  if (lb >= 0 && rb > lb) {
    arr = s.substring(lb + 1, rb);
  } else {
    // tolerate a single step object returned without an array wrapper
    int ob = s.indexOf('{');
    int cb = s.lastIndexOf('}');
    String act;
    if (ob >= 0 && cb > ob && objString(s.substring(ob, cb + 1), "action", act)) {
      arr = s.substring(ob, cb + 1);
    } else {
      err = "Plan is not a JSON array";
      return false;
    }
  }
  int pos = 0;
  while (pos < (int)arr.length()) {
    int ob = arr.indexOf('{', pos);
    if (ob < 0) break;
    int i = ob + 1;
    bool inStr = false;
    int depth = 1;
    while (i < (int)arr.length()) {
      char c = arr[i];
      if (inStr) {
        if (c == '\\') i++;
        else if (c == '"') inStr = false;
      } else {
        if (c == '"') inStr = true;
        else if (c == '{') depth++;
        else if (c == '}') {
          depth--;
          if (depth == 0) break;
        }
      }
      i++;
    }
    if (depth != 0) {
      err = "Unclosed step object";
      steps.clear();
      return false;
    }
    String obj = arr.substring(ob, i + 1);
    pos = i + 1;
    String action;
    objString(obj, "action", action);
    action.toLowerCase();
    action.trim();
    LlmStep st;
    if (action == "type" || action == "hid" || action == "type_text") {
      String text;
      if (!objString(obj, "text", text)) objString(obj, "arg", text);
      text = sanitizeTypedText(text);
      text.trim();
      if (text.length() == 0) {
        err = "type step missing text";
        steps.clear();
        return false;
      }
      // No truncation here: a long command (e.g. an osascript one-liner) is
      // split into consecutive type steps after parsing, because cutting it
      // mid-quote leaves the target shell at its continuation prompt where
      // Enter only adds a newline (looks like Enter was never pressed).
      st.kind = 0;
      st.arg = text;
      st.label = String("HID type: ") + text;
    } else if (action == "run" || action == "macro") {
      String name;
      if (!objString(obj, "name", name)) objString(obj, "macro", name);
      name.trim();
      bool found = false;
      const auto &fs = Macros.files();
      for (size_t k = 0; k < fs.size(); k++) {
        if (fs[k].name == name) {
          found = true;
          break;
        }
      }
      if (!found) {
        err = String("Unknown macro: ") + name;
        steps.clear();
        return false;
      }
      st.kind = 1;
      st.arg = name;
      st.label = String("Macro: ") + name;
    } else if (action == "ssh" || action == "shell") {
      String cmd;
      if (!objString(obj, "cmd", cmd)) objString(obj, "command", cmd);
      cmd.trim();
      if (cmd.length() == 0) {
        err = "ssh step missing cmd";
        steps.clear();
        return false;
      }
      st.kind = 2;
      st.arg = cmd;
      st.label = String("SSH: ") + cmd;
    } else if (action == "key" || action == "keys" || action == "shortcut" || action == "hotkey") {
      String keys;
      if (!objString(obj, "keys", keys)) {
        if (!objString(obj, "combo", keys)) objString(obj, "arg", keys);
      }
      keys.trim();
      keys.toLowerCase();
      String clean;
      for (size_t k = 0; k < keys.length(); k++) {
        char c = keys[k];
        if (c == ' ') continue;
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '+') {
          clean += c;
        } else {
          clean = "";
          break;
        }
      }
      if (clean.length() == 0 || clean.length() > 32 || clean[0] == '+' ||
          clean[clean.length() - 1] == '+' || clean.indexOf("++") >= 0) {
        err = "key step missing/invalid keys";
        steps.clear();
        return false;
      }
      st.kind = 4;
      st.arg = clean;
      st.label = String("HID key: ") + clean;
    } else if (action == "ping") {
      st.kind = 3;
      st.arg = "192.168.20.2";
      st.label = "NET_PING 192.168.20.2";
    } else {
      err = String("Unsupported action: ") + action;
      steps.clear();
      return false;
    }
    steps.push_back(st);
    if (steps.size() > 8) {
      err = "Too many steps (max 8)";
      steps.clear();
      return false;
    }
  }
  if (steps.empty()) {
    err = "Empty plan";
    return false;
  }
  // Split long type texts into consecutive HID type steps (~160 keys each,
  // about 4 s of typing) so no command is ever cut short.
  const size_t kChunk = 160;
  std::vector<LlmStep> expanded;
  expanded.reserve(steps.size() + 2);
  for (size_t i = 0; i < steps.size(); i++) {
    const LlmStep &src = steps[i];
    if (src.kind != 0 || src.arg.length() <= kChunk) {
      expanded.push_back(src);
      continue;
    }
    for (size_t p = 0; p < src.arg.length();) {
      size_t rem = src.arg.length() - p;
      size_t cut = rem <= kChunk ? rem : kChunk;
      if (p + cut < src.arg.length()) {
        // The macro compiler trims each type line, so a cut must not sit next
        // to a space (that space would be dropped and two words would join).
        size_t q = p + cut;
        while (q > p + 1 && (src.arg[q - 1] == ' ' || src.arg[q] == ' ')) q--;
        cut = q - p;
      }
      LlmStep part = src;
      part.arg = src.arg.substring(p, p + cut);
      part.label = String("HID type: ") + part.arg;
      expanded.push_back(part);
      p += cut;
    }
  }
  steps.swap(expanded);
  if (steps.size() > 16) {
    err = "Too many steps (max 16)";
    steps.clear();
    return false;
  }
  return true;
}

// Local simulator: builds the assistant "content" an LLM would return.
// This is not the rule planner; it is a deterministic mock reply used only
// when no endpoint is configured, and goes through the same parser path.
static String sanitizeForStep(String t) {
  t.replace("\"", "'");
  t.replace("\\", "/");
  t.replace("\n", " ");
  t.replace("\r", " ");
  t.replace("[", "(");
  t.replace("]", ")");
  t.trim();
  if (t.length() > 48) t = t.substring(0, 48);
  return t;
}

static String mockAssistantContent(const String &task, const String &demoMacro, const String &demoKey) {
  String low = task;
  low.toLowerCase();
  if (demoMacro.length()) {
    return String("{\"title\":\"Demo macro\",\"steps\":[{\"action\":\"run\",\"name\":\"") + demoMacro + "\"}]}";
  }
  if (demoKey.length()) {
    return String("{\"title\":\"Key combo\",\"steps\":[{\"action\":\"key\",\"keys\":\"") + demoKey + "\"}]}";
  }
  String txt = sanitizeForStep(task);
  if (txt.length() == 0) txt = "mock ok";
  String c = String("{\"title\":\"Mock plan\",\"steps\":[{\"action\":\"type\",\"text\":\"") + txt + "\"},{\"action\":\"run\",\"name\":\"hello\"},{\"action\":\"ping\"}";
  if (low.indexOf("ssh") >= 0) c += ",{\"action\":\"ssh\",\"cmd\":\"uname -a\"}";
  c += "]}";
  return c;
}

// ---------------------------------------------------------------------------
// transport
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// USB-CDC host bridge transport (tools/llm_bridge.py)
// ---------------------------------------------------------------------------
static String b64e(const String &in) {
  static const char *T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  String out;
  int n = (int)in.length();
  for (int i = 0; i < n; i += 3) {
    unsigned v = ((unsigned)(uint8_t)in[i]) << 16;
    if (i + 1 < n) v |= ((unsigned)(uint8_t)in[i + 1]) << 8;
    if (i + 2 < n) v |= (unsigned)(uint8_t)in[i + 2];
    out += T[(v >> 18) & 63];
    out += T[(v >> 12) & 63];
    out += (i + 1 < n) ? T[(v >> 6) & 63] : '=';
    out += (i + 2 < n) ? T[v & 63] : '=';
  }
  return out;
}

static int b64v(char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+') return 62;
  if (c == '/') return 63;
  return -1;
}

static String b64d(const String &in) {
  String out;
  unsigned buf = 0;
  int bits = 0;
  for (size_t i = 0; i < in.length(); i++) {
    int v = b64v(in[i]);
    if (v < 0) continue;
    buf = (buf << 6) | (unsigned)v;
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      out += (char)((buf >> bits) & 0xFF);
    }
  }
  return out;
}

String LlmClient::bridgePost(const String &body, String &err, bool streamUi) {
  static uint32_t seq = 0;
  seq++;
  Serial.printf("\n<<LLMREQ %lu %s %s %s\n", (unsigned long)seq, b64e(url).c_str(), b64e(key).c_str(), body.c_str());
  bridgeCalls++;
  liveRaw = "";
  liveChunks = 0;
  liveFirstMs = 0;
  String line;
  uint32_t t0 = millis();
  while (millis() - t0 < 20000) {
    while (Serial.available()) {
      int c = Serial.read();
      if (c < 0) break;
      if (c == '\r') continue;
      if (c == '\n') {
        if (line.startsWith("<<LLMTOK ")) {
          // incremental token from a streaming bridge: <<LLMTOK <id> <b64(chunk)>
          String rest = line.substring(9);
          int sp = rest.indexOf(' ');
          if (sp > 0) {
            uint32_t rid = (uint32_t)rest.substring(0, sp).toInt();
            if (rid == seq) {
              String chunk = b64d(rest.substring(sp + 1));
              if (chunk.length()) {
                if (liveChunks == 0) {
                  liveFirstMs = millis() - t0;
                  Serial.printf("[llm] first token after %lu ms\n", (unsigned long)liveFirstMs);
                }
                liveChunks++;
                if (liveRaw.length() < 8192) liveRaw += chunk;
                if (streamUi && streamCb) streamCb(liveRaw);
              }
            }
          }
        } else if (line.startsWith("<<LLMRESP ")) {
          String rest = line.substring(10);
          int a = rest.indexOf(' ');
          int b = (a >= 0) ? rest.indexOf(' ', a + 1) : -1;
          if (a > 0 && b > a) {
            uint32_t rid = (uint32_t)rest.substring(0, a).toInt();
            if (rid == seq) {
              if (liveChunks)
                Serial.printf("[llm] stream: %lu chunk(s), %u bytes, first token in %lu ms\n", (unsigned long)liveChunks,
                              (unsigned)liveRaw.length(), (unsigned long)liveFirstMs);
              String status = rest.substring(a + 1, b);
              String payload = b64d(rest.substring(b + 1));
              if (status == "OK") return payload;
              err = payload.length() ? payload : String("bridge error");
              lastError = err;
              return "";
            }
          }
        }
        line = "";
      } else if (line.length() < 12288) {
        line += (char)c;
      }
    }
    delay(2);
  }
  err = "bridge timeout (run tools/llm_bridge.py)";
  lastError = err;
  return "";
}

static String apiErrText(int status, const String &body) {
  String m;
  if (!objString(body, "message", m) || m.length() == 0) {
    m = body;
    m.replace("\r", " ");
    m.replace("\n", " ");
    m.trim();
    if (m.length() > 140) m = m.substring(0, 140);
  }
  if (m.length() == 0) m = "error";
  return String("HTTP ") + status + ": " + m;
}

bool LlmClient::chat(const String &systemPrompt, const String &userPrompt, String &contentOut, String &err, bool streamUi) {
  String body = String("{\"model\":\"") + jsonEscape(model) + "\",\"temperature\":0.2,\"messages\":[{\"role\":\"system\",\"content\":\"" +
                jsonEscape(systemPrompt) + "\"},{\"role\":\"user\",\"content\":\"" + jsonEscape(userPrompt) + "\"}]}";
  String resp;
  if (WIFI.gotIp()) {
    String headers = "Content-Type: application/json\r\nAccept: application/json\r\n";
    if (key.length()) headers += String("Authorization: Bearer ") + key + "\r\n";
    HttpResult r;
    uint32_t t0 = millis();
    bool ok = httpPost(url, headers, body, r, 45000, 12288);
    wifiCalls++;
    Serial.printf("[llm] wifi post %s status=%d body=%u ms=%lu heap=%u max=%u err=%s\n", hostOf(url).c_str(), r.status,
                  (unsigned)r.body.length(), (unsigned long)(millis() - t0), (unsigned)ESP.getFreeHeap(),
                  (unsigned)ESP.getMaxAllocHeap(), r.err.c_str());
    if (!ok) {
      err = r.err.length() ? r.err : String("wifi request failed");
      lastError = err;
      return false;
    }
    if (r.status < 200 || r.status >= 300) {
      err = apiErrText(r.status, r.body);
      lastError = err;
      return false;
    }
    if (r.truncated) {
      err = "response too large";
      lastError = err;
      return false;
    }
    resp = r.body;
  } else {
    resp = bridgePost(body, err, streamUi);
  }
  if (resp.length() == 0) {
    if (err.length() == 0) err = "No response";
    return false;
  }
  return extractChatContent(resp, contentOut, err);
}

// ---------------------------------------------------------------------------
// public API
// ---------------------------------------------------------------------------

bool LlmClient::plan(const String &task, String &source, String &err, std::vector<LlmStep> &steps) {
  steps.clear();
  err = "";
  lastPlanRaw = "";
  lastPlanTitle = "";
  lastPlanLabels.clear();
  lastSummaryRaw = "";  // a new plan makes the previous run's summary stale
  lastError = "";
  liveRaw = "";
  liveChunks = 0;
  liveFirstMs = 0;
  planCalls++;
  String content;
  if (isMock()) {
    source = "LLM mock";
    // wrap mock content in the real chat-completions JSON envelope so the
    // same response parser is exercised end-to-end
    String demoMacro, demoKey;
    String lowTask = task;
    lowTask.toLowerCase();
    lowTask.trim();
    if (lowTask.startsWith("key ")) {
      String rawKey = lowTask.substring(4);
      for (size_t k = 0; k < rawKey.length(); k++) {
        char c = rawKey[k];
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '+') demoKey += c;
      }
    } else {
      demoMacroFor(task, demoMacro);
    }
    String mock = mockAssistantContent(task, demoMacro, demoKey);
    String resp = String("{\"id\":\"chatcmpl-mock\",\"choices\":[{\"index\":0,\"message\":{\"role\":\"assistant\",\"content\":\"") +
                  jsonEscape(mock) + "\"},\"finish_reason\":\"stop\"}]}";
    Serial.printf("[llm] mock reply %u bytes\n", (unsigned)resp.length());
    if (!extractChatContent(resp, content, err)) {
      lastError = err;
      return false;
    }
  } else {
    source = String("LLM ") + (model.length() ? model : String("default"));
    String sys = String(
        "You are an automation planner for the KeyCmd Cardputer app (controls an Openterface KeyMod KVM). "
        "Reply with ONLY a JSON object, no prose and no markdown, in the form "
        "{\"title\":\"<short plan title, max 40 ASCII chars>\",\"steps\":[<step>,...]}. Target OS: ");
    if (targetOs == "auto") {
      sys += "not specified in settings (infer from the task text; assume macOS if unstated)";
    } else {
      sys += targetOsLabel();
      sys += " (use ";
      sys += targetOs == "mac" ? "mac-*" : (targetOs == "win" ? "win-*" : "linux-*");
      sys += " presets; do not use other OS presets unless the user explicitly asks)";
    }
    sys += String(
        ". Allowed steps: {\"action\":\"type\",\"text\":\"<literal ASCII text to type over USB HID>\"}, "
        "{\"action\":\"run\",\"name\":\"<macro name>\"} (preset macros: ");
    sys += Macros.catalogText();
    sys += String(
        "), {\"action\":\"key\",\"keys\":\"<shortcut combo like ctrl+cmd+q or win+l>\"} (press a shortcut; modifiers: ctrl shift alt cmd opt win; "
        "key names: a-z 0-9 enter esc tab space backspace del up down left right home end pgup pgdn f1-f12 prtsc), "
        "{\"action\":\"ssh\",\"cmd\":\"<shell command>\"} (only when an SSH shell is connected), "
        "{\"action\":\"ping\"} (NET_PING 192.168.20.2). "
        "Prefer run with the preset macro that matches the target OS (mac-* = macOS, win-* = Windows, linux-* = Linux); "
        "use key for any other shortcut; use type only for literal text; never use destructive shell commands unless asked. "
        "Keep each type text on one ASCII line with straight quotes and no trailing newline (longer text is split automatically); "
        "when typing a shell command that should run, add a follow-up {\"action\":\"key\",\"keys\":\"enter\"} step. "
        "Use at most 8 steps. Use plain ASCII English text.");
    String usr = String("Task: ") + task;
    if (!chat(sys, usr, content, err, true)) {
      lastError = err;
      return false;
    }
  }
  lastPlanRaw = content;
  {
    String shown = content;
    if (shown.length() > 1200) shown = shown.substring(0, 1200) + "...";
    Serial.printf("[llm] raw plan (%u bytes): %s\n", (unsigned)content.length(), shown.c_str());
  }
  if (!parsePlanContent(content, steps, err, lastPlanTitle)) {
    lastError = err;
    lastPlanTitle = "";
    Serial.printf("[llm] plan parse failed: %s\n", err.c_str());
    return false;
  }
  lastPlanLabels.clear();
  for (size_t i = 0; i < steps.size(); i++) lastPlanLabels.push_back(steps[i].label);
  Serial.printf("[llm] plan ok via %s: %u step(s)\n", source.c_str(), (unsigned)steps.size());
  if (lastPlanTitle.length()) Serial.printf("[llm] plan title: %s\n", lastPlanTitle.c_str());
  return true;
}

bool LlmClient::summarize(const String &task, const String &results, String &summary, String &err) {
  err = "";
  lastSummaryRaw = "";
  lastError = "";
  if (isMock()) {
    // derive the first line of the result so the mock summary reflects it
    String first = results;
    int nl = first.indexOf('\n');
    if (nl >= 0) first = first.substring(0, nl);
    if (first.length() > 60) first = first.substring(0, 60);
    summary = String("Mock LLM summary: ") + first;
    lastSummaryRaw = summary;
    Serial.printf("[llm] raw summary (%u bytes): %s\n", (unsigned)summary.length(), summary.c_str());
    return true;
  }
  String content;
  String sys = "Summarize the automation result for the operator in one short sentence (max 80 chars).";
  String usr = String("Task: ") + task + "\nResults:\n" + results;
  if (!chat(sys, usr, content, err)) {
    lastError = err;
    return false;
  }
  lastSummaryRaw = content;
  {
    String shown = content;
    if (shown.length() > 600) shown = shown.substring(0, 600) + "...";
    Serial.printf("[llm] raw summary (%u bytes): %s\n", (unsigned)content.length(), shown.c_str());
  }
  content.trim();
  content.replace("\n", " ");
  if (content.length() > 100) content = content.substring(0, 100);
  if (content.length() == 0) {
    err = "Empty summary";
    lastError = err;
    return false;
  }
  summary = content;
  return true;
}
