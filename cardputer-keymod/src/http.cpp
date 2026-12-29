#include "http.h"

#include <NetworkClient.h>
#include <NetworkClientSecure.h>

static bool parseHttpUrl(const String &url, String &scheme, String &host, uint16_t &port, String &path) {
  int p = url.indexOf("://");
  if (p <= 0) return false;
  scheme = url.substring(0, p);
  scheme.toLowerCase();
  if (scheme != "http" && scheme != "https") return false;
  String rest = url.substring(p + 3);
  int slash = rest.indexOf('/');
  String hostport = slash >= 0 ? rest.substring(0, slash) : rest;
  path = slash >= 0 ? rest.substring(slash) : String("/");
  if (hostport.length() == 0) return false;
  int colon = hostport.lastIndexOf(':');
  if (colon > 0 && colon == (int)hostport.indexOf(':')) {
    host = hostport.substring(0, colon);
    int pv = hostport.substring(colon + 1).toInt();
    if (pv < 1 || pv > 65535) return false;
    port = (uint16_t)pv;
  } else if (colon > 0) {
    // IPv6 literal or malformed; not supported on this device
    return false;
  } else {
    host = hostport;
    port = (scheme == "https") ? 443 : 80;
  }
  return host.length() > 0;
}

void HttpConn::close() {
  if (_tls) {
    NetworkClientSecure *c = (NetworkClientSecure *)_tls;
    c->stop();
    delete c;
    _tls = nullptr;
  }
  if (_plain) {
    NetworkClient *c = (NetworkClient *)_plain;
    c->stop();
    delete c;
    _plain = nullptr;
  }
}

int HttpConn::_available() {
  if (_tls) return ((NetworkClientSecure *)_tls)->available();
  if (_plain) return ((NetworkClient *)_plain)->available();
  return 0;
}

int HttpConn::_readByte() {
  for (;;) {
    if (_available() > 0) {
      uint8_t b = 0;
      int r = _tls ? (int)((NetworkClientSecure *)_tls)->read(&b, 1) : (int)((NetworkClient *)_plain)->read(&b, 1);
      if (r == 1) return b;
      return -2;
    }
    if (!_connected()) return -2;
    if ((int32_t)(millis() - _deadline) >= 0) return -1;
    delay(1);
  }
}

size_t HttpConn::_readBuf(uint8_t *dst, size_t n) {
  if (_available() <= 0) return 0;
  int r = _tls ? (int)((NetworkClientSecure *)_tls)->read(dst, n) : (int)((NetworkClient *)_plain)->read(dst, n);
  return r > 0 ? (size_t)r : 0;
}

size_t HttpConn::_writeBuf(const uint8_t *src, size_t n) {
  size_t r = 0;
  if (_tls)
    r = ((NetworkClientSecure *)_tls)->write(src, n);
  else if (_plain)
    r = ((NetworkClient *)_plain)->write(src, n);
  return r;
}

bool HttpConn::_connected() {
  if (_tls) return ((NetworkClientSecure *)_tls)->connected() != 0;
  if (_plain) return ((NetworkClient *)_plain)->connected() != 0;
  return false;
}

bool HttpConn::writeData(const uint8_t *data, size_t len) {
  if (!isOpen()) return false;
  size_t off = 0;
  while (off < len) {
    size_t w = _writeBuf(data + off, len - off);
    if (w == 0) return false;
    off += w;
  }
  return true;
}

bool HttpConn::writeChunk(const uint8_t *data, size_t len) {
  if (!_chunked) return writeData(data, len);
  if (len == 0) return true;
  char hdr[16];
  int n = snprintf(hdr, sizeof(hdr), "%x\r\n", (unsigned)len);
  if (!writeData((const uint8_t *)hdr, n)) return false;
  if (!writeData(data, len)) return false;
  return writeData((const uint8_t *)"\r\n", 2);
}

bool HttpConn::endChunked() {
  if (!_chunked) return true;
  return writeData((const uint8_t *)"0\r\n\r\n", 5);
}

bool HttpConn::begin(const String &method, const String &url, const String &headers, int contentLength, bool chunked,
                     String &err, uint32_t connectTimeoutMs) {
  close();
  err = "";
  _chunked = chunked;
  String scheme, host, path;
  uint16_t port = 0;
  if (!parseHttpUrl(url, scheme, host, port, path)) {
    err = "bad URL";
    return false;
  }
  _host = host;
  _port = port;
  _path = path;
  bool tls = (scheme == "https");
  uint32_t t0 = millis();
  if (tls) {
    NetworkClientSecure *c = new NetworkClientSecure();
    if (!c) {
      err = "TLS alloc failed";
      return false;
    }
    c->setInsecure();
    c->setHandshakeTimeout(connectTimeoutMs / 1000);
    // 1 s was too tight for bulk TLS writes while BLE + WiFi share the radio:
    // a single >1 s send stall aborted a 350 kB voice upload (STT upload
    // failed). 5 s still bounds dead sockets well inside the read deadline.
    c->setTimeout(5000);
    c->setNoDelay(true);
    int r = c->connect(host.c_str(), port);
    if (!r) {
      err = "TLS connect failed";
      c->stop();
      delete c;
      return false;
    }
    _tls = c;
  } else {
    NetworkClient *c = new NetworkClient();
    if (!c) {
      err = "TCP alloc failed";
      return false;
    }
    c->setTimeout(1000);
    c->setNoDelay(true);
    int r = c->connect(host.c_str(), port);
    if (!r) {
      err = "TCP connect failed";
      c->stop();
      delete c;
      return false;
    }
    _plain = c;
  }
  Serial.printf("[http] %s %s:%u (%s) connect ms=%lu heap=%u max=%u\n", method.c_str(), host.c_str(), port,
                tls ? "tls" : "tcp", (unsigned long)(millis() - t0), (unsigned)ESP.getFreeHeap(),
                (unsigned)ESP.getMaxAllocHeap());
  String req;
  req.reserve(256 + headers.length());
  req = method + " " + path + " HTTP/1.1\r\n";
  req += "Host: " + host;
  if ((tls && port != 443) || (!tls && port != 80)) {
    req += ":";
    req += String(port);
  }
  req += "\r\nUser-Agent: KeyCmd/1.2\r\n";
  if (headers.indexOf("Accept:") < 0) req += "Accept: */*\r\n";
  req += "Connection: close\r\n";
  if (chunked)
    req += "Transfer-Encoding: chunked\r\n";
  else if (contentLength >= 0) {
    req += "Content-Length: ";
    req += String(contentLength);
    req += "\r\n";
  }
  req += headers;
  if (!req.endsWith("\r\n")) req += "\r\n";
  req += "\r\n";
  if (!writeData((const uint8_t *)req.c_str(), req.length())) {
    err = "send request failed";
    close();
    return false;
  }
  return true;
}

bool HttpConn::_readLine(String &line, size_t maxLen, bool &timedOut, bool &closed) {
  line = "";
  timedOut = false;
  closed = false;
  for (;;) {
    int c = _readByte();
    if (c >= 0) {
      if (c == '\n') return true;
      if (c == '\r') continue;
      if (line.length() < maxLen) line += (char)c;
      continue;
    }
    if (c == -1) timedOut = true;
    else closed = true;
    return false;
  }
}

bool HttpConn::_readExactBody(String &body, size_t n, size_t maxBody, bool &truncated) {
  size_t left = n;
  uint8_t buf[256];
  while (left > 0) {
    if (_available() > 0) {
      size_t want = left < sizeof(buf) ? left : sizeof(buf);
      size_t got = _readBuf(buf, want);
      if (got == 0) {
        if (!_connected()) return false;
        delay(1);
        continue;
      }
      if (body.length() + got > maxBody) {
        size_t keep = maxBody > body.length() ? maxBody - body.length() : 0;
        if (keep) body.concat((const char *)buf, keep);
        truncated = true;
        return true;
      }
      body.concat((const char *)buf, got);
      left -= got;
      continue;
    }
    if (!_connected()) return false;
    if ((int32_t)(millis() - _deadline) >= 0) return false;
    delay(1);
  }
  return true;
}

bool HttpConn::readResponse(HttpResult &out, uint32_t timeoutMs, size_t maxBody) {
  out = HttpResult();
  if (!isOpen()) {
    out.err = "not connected";
    return false;
  }
  _deadline = millis() + timeoutMs;
  String line;
  bool timedOut = false, closed = false;
  if (!_readLine(line, 512, timedOut, closed)) {
    out.err = timedOut ? "response timeout" : "connection closed";
    close();
    return false;
  }
  if (!line.startsWith("HTTP/")) {
    out.err = "bad HTTP status line";
    close();
    return false;
  }
  int sp = line.indexOf(' ');
  int status = sp > 0 ? line.substring(sp + 1).toInt() : 0;
  out.status = status;
  bool chunked = false;
  long contentLength = -1;
  // headers
  int headerBytes = 0;
  for (;;) {
    if (!_readLine(line, 512, timedOut, closed)) {
      out.err = timedOut ? "header timeout" : "connection closed in headers";
      close();
      return false;
    }
    headerBytes += line.length() + 2;
    if (line.length() == 0) break;
    if (headerBytes > 4096) {
      out.err = "headers too large";
      close();
      return false;
    }
    int colon = line.indexOf(':');
    if (colon <= 0) continue;
    String name = line.substring(0, colon);
    name.toLowerCase();
    String val = line.substring(colon + 1);
    val.trim();
    if (name == "content-length") {
      contentLength = val.toInt();
      if (contentLength < 0) contentLength = -1;
    } else if (name == "transfer-encoding") {
      String lv = val;
      lv.toLowerCase();
      if (lv.indexOf("chunked") >= 0) chunked = true;
    } else if (name == "content-type") {
      out.contentType = val;
    }
  }
  String body;
  if (chunked) {
    for (;;) {
      if (!_readLine(line, 128, timedOut, closed)) {
        out.err = timedOut ? "chunk size timeout" : "connection closed in chunked body";
        out.body = body;
        close();
        return false;
      }
      line.trim();
      if (line.length() == 0) continue;
      int semi = line.indexOf(';');
      if (semi >= 0) line = line.substring(0, semi);
      char *endp = nullptr;
      unsigned long sz = strtoul(line.c_str(), &endp, 16);
      if (endp == line.c_str()) {
        out.err = "bad chunk size";
        close();
        return false;
      }
      if (sz == 0) break;
      if (body.length() + sz > maxBody) {
        out.truncated = true;
        break;
      }
      if (!_readExactBody(body, (size_t)sz, maxBody, out.truncated)) {
        out.err = "body read failed";
        out.body = body;
        close();
        return false;
      }
      if (out.truncated) break;
      // trailing CRLF after the chunk data
      if (!_readLine(line, 8, timedOut, closed)) {
        out.err = timedOut ? "chunk crlf timeout" : "connection closed after chunk";
        out.body = body;
        close();
        return false;
      }
    }
  } else if (contentLength >= 0) {
    size_t want = (size_t)contentLength;
    if (want > maxBody) {
      out.truncated = true;
      want = maxBody;
    }
    if (want > 0 && !_readExactBody(body, want, maxBody, out.truncated)) {
      out.err = "body read failed";
      out.body = body;
      close();
      return false;
    }
  } else {
    uint8_t buf[256];
    for (;;) {
      if (_available() > 0) {
        if (body.length() >= maxBody) {
          out.truncated = true;
          break;
        }
        size_t want = maxBody - body.length();
        if (want > sizeof(buf)) want = sizeof(buf);
        size_t got = _readBuf(buf, want);
        if (got > 0) {
          body.concat((const char *)buf, got);
          continue;
        }
      }
      if (!_connected()) break;
      if ((int32_t)(millis() - _deadline) >= 0) {
        if (body.length() == 0) {
          out.err = "body timeout";
          close();
          return false;
        }
        break;
      }
      delay(1);
    }
  }
  out.body = body;
  close();
  return true;
}

bool httpPost(const String &url, const String &headers, const String &body, HttpResult &out, uint32_t timeoutMs,
              size_t maxBody) {
  HttpConn c;
  String err;
  if (!c.begin("POST", url, headers, (int)body.length(), false, err)) {
    out = HttpResult();
    out.err = err;
    return false;
  }
  if (!c.writeStr(body)) {
    out = HttpResult();
    out.err = "send body failed";
    return false;
  }
  return c.readResponse(out, timeoutMs, maxBody);
}

// ---------------------------------------------------------------------------
// tiny JSON string helper
// ---------------------------------------------------------------------------

static int hexVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

static String readJsonStringAt(const String &s, int &i) {
  String out;
  if (i >= (int)s.length() || s[i] != '"') return out;
  i++;
  while (i < (int)s.length()) {
    char c = s[i++];
    if (c == '"') break;
    if (c != '\\') {
      out += c;
      continue;
    }
    if (i >= (int)s.length()) break;
    char e = s[i++];
    switch (e) {
      case 'n': out += '\n'; break;
      case 'r': out += '\r'; break;
      case 't': out += '\t'; break;
      case 'b': out += '\b'; break;
      case 'f': out += '\f'; break;
      case '"': out += '"'; break;
      case '\\': out += '\\'; break;
      case '/': out += '/'; break;
      case 'u': {
        if (i + 4 > (int)s.length()) return out;
        unsigned code = 0;
        for (int k = 0; k < 4; k++) {
          int h = hexVal(s[i + k]);
          if (h < 0) return out;
          code = (code << 4) | (unsigned)h;
        }
        i += 4;
        // surrogate pair
        if (code >= 0xD800 && code <= 0xDBFF && i + 6 <= (int)s.length() && s[i] == '\\' && s[i + 1] == 'u') {
          unsigned lo = 0;
          bool ok = true;
          for (int k = 0; k < 4; k++) {
            int h = hexVal(s[i + 2 + k]);
            if (h < 0) {
              ok = false;
              break;
            }
            lo = (lo << 4) | (unsigned)h;
          }
          if (ok && lo >= 0xDC00 && lo <= 0xDFFF) {
            code = 0x10000 + ((code - 0xD800) << 10) + (lo - 0xDC00);
            i += 6;
          }
        }
        if (code < 0x80) {
          out += (char)code;
        } else if (code < 0x800) {
          out += (char)(0xC0 | (code >> 6));
          out += (char)(0x80 | (code & 0x3F));
        } else if (code < 0x10000) {
          out += (char)(0xE0 | (code >> 12));
          out += (char)(0x80 | ((code >> 6) & 0x3F));
          out += (char)(0x80 | (code & 0x3F));
        } else {
          out += (char)(0xF0 | (code >> 18));
          out += (char)(0x80 | ((code >> 12) & 0x3F));
          out += (char)(0x80 | ((code >> 6) & 0x3F));
          out += (char)(0x80 | (code & 0x3F));
        }
        break;
      }
      default: out += e; break;
    }
  }
  return out;
}

String httpJsonGetString(const String &json, const char *key, bool *ok) {
  if (ok) *ok = false;
  String pat = String("\"") + key + "\"";
  int p = 0;
  int n = (int)json.length();
  while ((p = json.indexOf(pat, p)) >= 0) {
    int i = p + pat.length();
    while (i < n && (json[i] == ' ' || json[i] == '\t' || json[i] == '\r' || json[i] == '\n')) i++;
    if (i >= n || json[i] != ':') {
      p = i;
      continue;
    }
    i++;
    while (i < n && (json[i] == ' ' || json[i] == '\t' || json[i] == '\r' || json[i] == '\n')) i++;
    if (i >= n) return "";
    if (json[i] == '"') {
      if (ok) *ok = true;
      return readJsonStringAt(json, i);
    }
    // non-string scalar: return raw token
    int start = i;
    while (i < n && json[i] != ',' && json[i] != '}' && json[i] != ']' && json[i] != '\r' && json[i] != '\n') i++;
    if (ok) *ok = true;
    String v = json.substring(start, i);
    v.trim();
    return v;
  }
  return "";
}
