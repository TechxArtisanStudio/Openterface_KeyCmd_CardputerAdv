#include "llm.h"

#include "http.h"
#include "macros.h"
#include "wifi.h"

#include <Preferences.h>

LlmClient LLM;

static const char *LLM_NS = "kmcomp";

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
  p.end();
  if (url.length() == 0) url = "mock";
  if (model.length() == 0) model = "mock-model";
  if (sttModel.length() == 0) sttModel = "whisper-1";
}

void LlmClient::save() {
  Preferences p;
  p.begin(LLM_NS, false);
  p.putString("llmUrl", url);
  p.putString("llmModel", model);
  p.putString("llmKey", key);
  p.putString("sttUrl", sttUrl);
  p.putString("sttModel", sttModel);
  p.putString("sttKey", sttKey);
  p.end();
}

void LlmClient::resetDefaults() {
  url = "mock";
  model = "mock-model";
  key = "";
  sttUrl = "";
  sttModel = "whisper-1";
  sttKey = "";
  save();
}

void LlmClient::begin() {
  load();
  Serial.printf("[llm] config url=%s model=%s keylen=%u mode=%s stturl=%s sttmodel=%s sttkeylen=%u\n",
                url.c_str(), model.c_str(), (unsigned)key.length(), modeText().c_str(), sttUrl.c_str(),
                sttModel.c_str(), (unsigned)sttKey.length());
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
      text.trim();
      if (text.length() == 0) {
        err = "type step missing text";
        steps.clear();
        return false;
      }
      if (text.length() > 80) text = text.substring(0, 80);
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

static String mockAssistantContent(const String &task) {
  String low = task;
  low.toLowerCase();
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
    String mock = mockAssistantContent(task);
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
                     "You are an automation planner for the KeyCmd Cardputer app (controls an Openterface KeyMod KVM). Reply with ONLY a JSON object, no prose and no "
                     "markdown, in the form {\"title\":\"<short plan title, max 40 ASCII chars>\",\"steps\":[<step>,...]}. "
                     "Allowed steps: {\"action\":\"type\",\"text\":\"<text to type over USB HID>\"}, "
                     "{\"action\":\"run\",\"name\":\"<macro name>\"} (macros: ");
    const auto &fs = Macros.files();
    for (size_t i = 0; i < fs.size(); i++) {
      if (i) sys += ", ";
      sys += fs[i].name;
    }
    sys += String(
        "), {\"action\":\"ssh\",\"cmd\":\"<shell command>\"} (only when an SSH shell is connected), "
        "{\"action\":\"ping\"} (NET_PING 192.168.20.2). Use at most 8 steps. Use plain ASCII English text.");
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
