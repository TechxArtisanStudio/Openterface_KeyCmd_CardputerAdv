// Minimal HTTP/1.1 client for KeyCmd over the ESP32-S3 WiFi station link.
//
// Supports plain HTTP and HTTPS (mbedTLS via NetworkClientSecure), fixed
// Content-Length and chunked request bodies, and Content-Length / chunked /
// close-delimited responses. Designed for the two requests KeyCmd needs:
//   - POST /chat/completions (JSON, Content-Length, small response)
//   - POST /audio/transcriptions (multipart WAV, fixed Content-Length, small JSON reply)
#pragma once

#include <Arduino.h>

struct HttpResult {
  int status = 0;  // HTTP status, 0 = transport failure
  String body;
  String contentType;
  String err;
  bool truncated = false;
};

class HttpConn {
 public:
  HttpConn() {}
  ~HttpConn() { close(); }

  // Parses URL, opens TCP/TLS, sends the request line and headers.
  // contentLength: body size for fixed-length requests, or -1 with chunked=true.
  bool begin(const String &method, const String &url, const String &headers, int contentLength, bool chunked,
             String &err, uint32_t connectTimeoutMs = 15000);
  bool writeData(const uint8_t *data, size_t len);
  bool writeStr(const String &s) { return writeData((const uint8_t *)s.c_str(), s.length()); }
  bool writeChunk(const uint8_t *data, size_t len);
  bool endChunked();
  bool readResponse(HttpResult &out, uint32_t timeoutMs = 45000, size_t maxBody = 16384);
  void close();
  bool isOpen() const { return _plain != nullptr || _tls != nullptr; }

 private:
  int _available();
  int _readByte();
  size_t _readBuf(uint8_t *dst, size_t n);
  size_t _writeBuf(const uint8_t *src, size_t n);
  bool _connected();
  bool _readLine(String &line, size_t maxLen, bool &timedOut, bool &closed);
  bool _readExactBody(String &body, size_t n, size_t maxBody, bool &truncated);

  void *_plain = nullptr;
  void *_tls = nullptr;
  bool _chunked = false;
  String _host;
  uint16_t _port = 0;
  String _path;
  uint32_t _deadline = 0;
};

// Convenience: one-shot POST with a fixed body.
bool httpPost(const String &url, const String &headers, const String &body, HttpResult &out,
              uint32_t timeoutMs = 45000, size_t maxBody = 16384);

// Extracts a string value for a top-level/nested JSON key (decode \" \\ \n \uXXXX).
String httpJsonGetString(const String &json, const char *key, bool *ok = nullptr);
