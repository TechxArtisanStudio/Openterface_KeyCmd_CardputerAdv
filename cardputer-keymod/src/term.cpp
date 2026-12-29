#include "term.h"

namespace {

constexpr uint16_t rgb565(int r, int g, int b) {
  return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

// 16-colour ANSI palette (RGB565 reference values, used only to classify
// 256-colour / truecolour input). Output colours are indices into the shared
// 4bpp back-buffer palette (kFbPalette in main.cpp); index 0 and 7 of the
// terminal are mapped to the theme colours passed into render().
const uint16_t PAL[16] = {
    rgb565(8, 8, 8),        // 0 black   (theme bg)
    rgb565(205, 49, 49),    // 1 red
    rgb565(13, 188, 121),   // 2 green
    rgb565(229, 229, 16),   // 3 yellow
    rgb565(47, 126, 222),   // 4 blue
    rgb565(188, 63, 188),   // 5 magenta
    rgb565(17, 168, 205),   // 6 cyan
    rgb565(230, 230, 230),  // 7 white   (theme fg)
    rgb565(118, 118, 118),  // 8 bright black
    rgb565(241, 76, 76),    // 9 bright red
    rgb565(35, 209, 139),   // 10 bright green
    rgb565(245, 245, 67),   // 11 bright yellow
    rgb565(86, 156, 240),   // 12 bright blue
    rgb565(214, 112, 214),  // 13 bright magenta
    rgb565(41, 184, 219),   // 14 bright cyan
    rgb565(255, 255, 255),  // 15 bright white
};

// ANSI colour index -> back-buffer palette index (kFbPalette in main.cpp).
// Slots 0-10 are the UI colours, 11-15 are terminal-only extras (blue,
// magenta, bright blue, bright magenta, cyan); the remaining ANSI colours
// share the nearest UI colour.
const uint8_t ANSI_TO_PAL[16] = {
    0,   // 0  black          -> theme bg (main.cpp passes C_BG)
    8,   // 1  red            -> C_RED
    6,   // 2  green          -> C_GRN
    7,   // 3  yellow         -> C_AMBER
    11,  // 4  blue
    12,  // 5  magenta
    15,  // 6  cyan
    3,   // 7  white          -> theme fg (main.cpp passes C_TXT)
    4,   // 8  bright black   -> C_DIM
    8,   // 9  bright red     -> C_RED
    6,   // 10 bright green   -> C_GRN
    7,   // 11 bright yellow  -> C_AMBER
    13,  // 12 bright blue
    14,  // 13 bright magenta
    5,   // 14 bright cyan    -> C_CYAN
    3,   // 15 bright white   -> C_TXT
};

// nearest palette entry for a 24-bit colour (256-colour / truecolour input)
uint8_t nearestAnsi(int r, int g, int b) {
  int best = 0, bestD = 0x7FFFFFFF;
  for (int i = 0; i < 16; i++) {
    int pr = (((PAL[i] >> 11) & 0x1F) * 255) / 31;
    int pg = (((PAL[i] >> 5) & 0x3F) * 255) / 63;
    int pb = ((PAL[i] & 0x1F) * 255) / 31;
    int dr = r - pr, dg = g - pg, db = b - pb;
    int d = dr * dr + dg * dg + db * db;
    if (d < bestD) {
      bestD = d;
      best = i;
    }
  }
  return (uint8_t)best;
}

uint8_t xterm256(int n) {
  if (n < 0) n = 0;
  if (n < 16) return (uint8_t)n;
  if (n < 232) {
    n -= 16;
    int r = n / 36, g = (n / 6) % 6, b = n % 6;
    auto lv = [](int c) { return c == 0 ? 0 : 55 + 40 * c; };
    return nearestAnsi(lv(r), lv(g), lv(b));
  }
  int lv = 8 + (n - 232) * 10;
  return nearestAnsi(lv, lv, lv);
}

inline void blankRow(char *row, uint8_t *arow) {
  memset(row, ' ', Terminal::COLS);
  memset(arow, Terminal::ATTR_DEFAULT, Terminal::COLS);
}

// Returns a back-buffer palette index (themeFg / themeBg are palette indices).
inline uint16_t ansiColor(uint8_t idx, uint16_t themeFg, uint16_t themeBg) {
  if (idx == 0) return themeBg;
  if (idx == 7) return themeFg;
  return ANSI_TO_PAL[idx & 0x0F];
}

}  // namespace

void Terminal::clearBuf(char buf[ROWS][COLS], uint8_t abuf[ROWS][COLS]) {
  for (int r = 0; r < ROWS; r++) blankRow(buf[r], abuf[r]);
}

void Terminal::reset() {
  clearBuf(_scr, _sattr);
  clearBuf(_alt, _aattr);
  _inAlt = false;
  _cx = _cy = 0;
  _sx = _sy = 0;
  _top = 0;
  _bot = ROWS - 1;
  _wrapPending = false;
  _st = G;
  _argc = 0;
  _args[0] = 0;
  _utfRemain = 0;
  _sgrFg = 7;
  _sgrBg = 0;
  _sgrBold = false;
  _sgrInv = false;
  _histHead = 0;
  _histCount = 0;
  _viewOff = 0;
}

uint8_t Terminal::curAttr() const {
  uint8_t f = _sgrFg | (_sgrBold ? 8 : 0);
  uint8_t b = _sgrBg;
  if (_sgrInv) {
    uint8_t t = f;
    f = b;
    b = t;
  }
  return (uint8_t)((f & 0x0F) | ((b & 0x0F) << 4));
}

void Terminal::blankLine(int row) {
  if (row < 0 || row >= ROWS) return;
  char(*b)[COLS] = curChars();
  uint8_t(*a)[COLS] = curAttrs();
  blankRow(b[row], a[row]);
}

void Terminal::pushHistory() {
  memcpy(_hist[_histHead], _scr[0], COLS);
  memcpy(_hattr[_histHead], _sattr[0], COLS);
  _histHead = (_histHead + 1) % SB_LINES;
  if (_histCount < SB_LINES) _histCount++;
}

void Terminal::scrollUpRegion() {
  char(*b)[COLS] = curChars();
  uint8_t(*a)[COLS] = curAttrs();
  // only full-screen scrolls of the primary screen feed the scrollback
  if (!_inAlt && _top == 0 && _bot == ROWS - 1) pushHistory();
  for (int r = _top; r < _bot; r++) {
    memcpy(b[r], b[r + 1], COLS);
    memcpy(a[r], a[r + 1], COLS);
  }
  blankRow(b[_bot], a[_bot]);
}

void Terminal::scrollDownRegion() {
  char(*b)[COLS] = curChars();
  uint8_t(*a)[COLS] = curAttrs();
  for (int r = _bot; r > _top; r--) {
    memcpy(b[r], b[r - 1], COLS);
    memcpy(a[r], a[r - 1], COLS);
  }
  blankRow(b[_top], a[_top]);
}

void Terminal::lineFeed() {
  if (_cy == _bot) {
    scrollUpRegion();
  } else if (_cy < ROWS - 1) {
    _cy++;
  }
}

void Terminal::reverseIndex() {
  if (_cy == _top) {
    scrollDownRegion();
  } else if (_cy > 0) {
    _cy--;
  }
}

void Terminal::putChar(char c) {
  if (_wrapPending) {
    _wrapPending = false;
    _cx = 0;
    lineFeed();
  }
  if (_cy < 0) _cy = 0;
  if (_cy >= ROWS) _cy = ROWS - 1;
  if (_cx < 0) _cx = 0;
  if (_cx >= COLS) _cx = COLS - 1;
  char(*b)[COLS] = curChars();
  uint8_t(*a)[COLS] = curAttrs();
  b[_cy][_cx] = c;
  a[_cy][_cx] = curAttr();
  if (_cx < COLS - 1) {
    _cx++;
  } else {
    _wrapPending = true;
  }
  _viewOff = 0;  // new output snaps the view back to the live screen
}

void Terminal::eraseDisplay(int mode) {
  char(*b)[COLS] = curChars();
  uint8_t(*a)[COLS] = curAttrs();
  if (mode == 0) {
    for (int c = _cx; c < COLS; c++) {
      b[_cy][c] = ' ';
      a[_cy][c] = ATTR_DEFAULT;
    }
    for (int r = _cy + 1; r < ROWS; r++) blankRow(b[r], a[r]);
  } else if (mode == 1) {
    for (int r = 0; r < _cy; r++) blankRow(b[r], a[r]);
    for (int c = 0; c <= _cx && c < COLS; c++) {
      b[_cy][c] = ' ';
      a[_cy][c] = ATTR_DEFAULT;
    }
  } else {
    clearBuf(b, a);
  }
}

void Terminal::eraseLine(int mode) {
  char(*b)[COLS] = curChars();
  uint8_t(*a)[COLS] = curAttrs();
  if (mode == 0) {
    for (int c = _cx; c < COLS; c++) {
      b[_cy][c] = ' ';
      a[_cy][c] = ATTR_DEFAULT;
    }
  } else if (mode == 1) {
    for (int c = 0; c <= _cx && c < COLS; c++) {
      b[_cy][c] = ' ';
      a[_cy][c] = ATTR_DEFAULT;
    }
  } else {
    blankRow(b[_cy], a[_cy]);
  }
}

void Terminal::applySgr() {
  for (int i = 0; i < _argc; i++) {
    int v = _args[i];
    if (v == 0) {
      _sgrFg = 7;
      _sgrBg = 0;
      _sgrBold = false;
      _sgrInv = false;
    } else if (v == 1) {
      _sgrBold = true;
    } else if (v == 2 || v == 22) {
      _sgrBold = false;
    } else if (v == 7) {
      _sgrInv = true;
    } else if (v == 27) {
      _sgrInv = false;
    } else if (v >= 30 && v <= 37) {
      _sgrFg = (uint8_t)(v - 30);
    } else if (v == 39) {
      _sgrFg = 7;
    } else if (v >= 40 && v <= 47) {
      _sgrBg = (uint8_t)(v - 40);
    } else if (v == 49) {
      _sgrBg = 0;
    } else if (v >= 90 && v <= 97) {
      _sgrFg = (uint8_t)(v - 90 + 8);
    } else if (v >= 100 && v <= 107) {
      _sgrBg = (uint8_t)(v - 100 + 8);
    } else if (v == 38 || v == 48) {
      uint8_t *slot = (v == 38) ? &_sgrFg : &_sgrBg;
      if (i + 1 < _argc && _args[i + 1] == 5 && i + 2 < _argc) {
        *slot = xterm256(_args[i + 2]);
        i += 2;
      } else if (i + 1 < _argc && _args[i + 1] == 2 && i + 4 < _argc) {
        *slot = nearestAnsi(_args[i + 2], _args[i + 3], _args[i + 4]);
        i += 4;
      } else {
        break;
      }
    }
  }
}

void Terminal::csiDispatch(char final) {
  int a0 = _argc >= 1 && _args[0] > 0 ? _args[0] : 1;
  int a1 = _argc >= 2 && _args[1] > 0 ? _args[1] : 1;
  char(*b)[COLS] = curChars();
  uint8_t(*a)[COLS] = curAttrs();
  switch (final) {
    case 'H':
    case 'f':
      _cy = (a0 - 1);
      _cx = (a1 - 1);
      if (_cy >= ROWS) _cy = ROWS - 1;
      if (_cx >= COLS) _cx = COLS - 1;
      _wrapPending = false;
      break;
    case 'A':
      _cy -= a0;
      if (_cy < 0) _cy = 0;
      _wrapPending = false;
      break;
    case 'B':
      _cy += a0;
      if (_cy >= ROWS) _cy = ROWS - 1;
      _wrapPending = false;
      break;
    case 'C':
      _cx += a0;
      if (_cx >= COLS) _cx = COLS - 1;
      _wrapPending = false;
      break;
    case 'D':
      _cx -= a0;
      if (_cx < 0) _cx = 0;
      _wrapPending = false;
      break;
    case 'G':
      _cx = a0 - 1;
      if (_cx >= COLS) _cx = COLS - 1;
      _wrapPending = false;
      break;
    case 'd':
      _cy = a0 - 1;
      if (_cy >= ROWS) _cy = ROWS - 1;
      _wrapPending = false;
      break;
    case 'J':
      eraseDisplay(_argc >= 1 ? _args[0] : 0);
      break;
    case 'K':
      eraseLine(_argc >= 1 ? _args[0] : 0);
      break;
    case 'L': {  // insert lines
      for (int n = 0; n < a0; n++) {
        for (int r = _bot; r > _cy; r--) {
          memcpy(b[r], b[r - 1], COLS);
          memcpy(a[r], a[r - 1], COLS);
        }
        blankRow(b[_cy], a[_cy]);
      }
      _wrapPending = false;
      break;
    }
    case 'M': {  // delete lines
      for (int n = 0; n < a0; n++) {
        for (int r = _cy; r < _bot; r++) {
          memcpy(b[r], b[r + 1], COLS);
          memcpy(a[r], a[r + 1], COLS);
        }
        blankRow(b[_bot], a[_bot]);
      }
      _wrapPending = false;
      break;
    }
    case 'P': {  // delete chars
      int n = a0 > COLS ? COLS : a0;
      for (int c = _cx; c + n < COLS; c++) {
        b[_cy][c] = b[_cy][c + n];
        a[_cy][c] = a[_cy][c + n];
      }
      for (int c = COLS - n; c < COLS; c++) {
        if (c >= 0) {
          b[_cy][c] = ' ';
          a[_cy][c] = ATTR_DEFAULT;
        }
      }
      break;
    }
    case '@': {  // insert chars
      int n = a0 > COLS ? COLS : a0;
      for (int c = COLS - 1; c >= _cx + n; c--) {
        b[_cy][c] = b[_cy][c - n];
        a[_cy][c] = a[_cy][c - n];
      }
      for (int c = _cx; c < COLS && c < _cx + n; c++) {
        b[_cy][c] = ' ';
        a[_cy][c] = ATTR_DEFAULT;
      }
      break;
    }
    case 'S':
      for (int n = 0; n < a0; n++) scrollUpRegion();
      break;
    case 'T':
      for (int n = 0; n < a0; n++) scrollDownRegion();
      break;
    case 'r': {
      int top = (_argc >= 1 && _args[0] > 0) ? _args[0] - 1 : 0;
      int bot = (_argc >= 2 && _args[1] > 0) ? _args[1] - 1 : ROWS - 1;
      if (top < 0) top = 0;
      if (bot >= ROWS) bot = ROWS - 1;
      if (top < bot) {
        _top = top;
        _bot = bot;
      }
      _cx = 0;
      _cy = 0;
      _wrapPending = false;
      break;
    }
    case 's':
      _sx = _cx;
      _sy = _cy;
      _sgrFgS = _sgrFg;
      _sgrBgS = _sgrBg;
      _sgrBoldS = _sgrBold;
      _sgrInvS = _sgrInv;
      break;
    case 'u':
      _cx = _sx;
      _cy = _sy;
      _sgrFg = _sgrFgS;
      _sgrBg = _sgrBgS;
      _sgrBold = _sgrBoldS;
      _sgrInv = _sgrInvS;
      break;
    case 'm':
      applySgr();
      break;
    case 'h':
    case 'l': {
      // private modes: alt screen 47/1047/1049, cursor visibility ignored
      if (_wasPriv && _argc >= 1 && (_args[0] == 47 || _args[0] == 1047 || _args[0] == 1049)) {
        if (final == 'h' && !_inAlt) {
          if (_args[0] == 1049) {
            _sx = _cx;
            _sy = _cy;
          }
          _inAlt = true;
          clearBuf(_alt, _aattr);
          _cx = _cy = 0;
          _top = 0;
          _bot = ROWS - 1;
          _viewOff = 0;
        } else if (final == 'l' && _inAlt) {
          _inAlt = false;
          if (_args[0] == 1049) {
            _cx = _sx;
            _cy = _sy;
          }
          _top = 0;
          _bot = ROWS - 1;
          _viewOff = 0;
        }
      }
      break;
    }
    default:
      break;
  }
}

void Terminal::escDispatch(char c) {
  switch (c) {
    case 'D':
      lineFeed();
      _wrapPending = false;
      break;
    case 'M':
      reverseIndex();
      _wrapPending = false;
      break;
    case 'E':
      _cx = 0;
      lineFeed();
      _wrapPending = false;
      break;
    case '7':
      _sx = _cx;
      _sy = _cy;
      _sgrFgS = _sgrFg;
      _sgrBgS = _sgrBg;
      _sgrBoldS = _sgrBold;
      _sgrInvS = _sgrInv;
      break;
    case '8':
      _cx = _sx;
      _cy = _sy;
      _sgrFg = _sgrFgS;
      _sgrBg = _sgrBgS;
      _sgrBold = _sgrBoldS;
      _sgrInv = _sgrInvS;
      _wrapPending = false;
      break;
    case 'c':
      reset();
      break;
    default:
      break;
  }
}

void Terminal::handleAlpha(uint8_t b) {
  switch (b) {
    case 0x1B:
      _st = ESC;
      break;
    case '\r':
      _cx = 0;
      _wrapPending = false;
      break;
    case '\n':
      _wrapPending = false;
      lineFeed();
      break;
    case '\b':
      if (_wrapPending) {
        _wrapPending = false;
      } else if (_cx > 0) {
        _cx--;
      }
      break;
    case '\t': {
      int nx = (_cx / 8 + 1) * 8;
      if (nx >= COLS) {
        _cx = COLS - 1;
        _wrapPending = true;
      } else {
        _cx = nx;
      }
      break;
    }
    case 0x07:
      break;
    case 0x0E:
    case 0x0F:
      break;
    default:
      if (b >= 0x20 && b < 0x7F) {
        putChar((char)b);
      }
      break;
  }
}

void Terminal::feed(const uint8_t *data, size_t len) {
  for (size_t i = 0; i < len; i++) {
    uint8_t b = data[i];
    // UTF-8 decoding (box drawing and other multibyte glyphs fall back to ASCII)
    if (_utfRemain) {
      if ((b & 0xC0) == 0x80) {
        _utfCp = (_utfCp << 6) | (b & 0x3F);
        if (--_utfRemain == 0) {
          char out = '?';
          if (_utfCp >= 0x2500 && _utfCp <= 0x257F) {
            out = (_utfCp == 0x2500 || _utfCp == 0x2501) ? '-' : (_utfCp == 0x2502 || _utfCp == 0x2503) ? '|' : '+';
          } else if (_utfCp >= 0x2580 && _utfCp <= 0x259F) {
            out = '#';
          } else if (_utfCp >= 0x2190 && _utfCp <= 0x2193) {
            static const char arrows[] = "<^>v";
            out = arrows[_utfCp - 0x2190];
          }
          putChar(out);
        }
      } else {
        _utfRemain = 0;
        i--;  // reprocess byte
      }
      continue;
    }
    if (b >= 0xC2 && b <= 0xDF) {
      _utfCp = b & 0x1F;
      _utfRemain = 1;
      continue;
    } else if (b >= 0xE0 && b <= 0xEF) {
      _utfCp = b & 0x0F;
      _utfRemain = 2;
      continue;
    } else if (b >= 0xF0 && b <= 0xF4) {
      _utfCp = b & 0x07;
      _utfRemain = 3;
      continue;
    }

    switch (_st) {
      case G:
        handleAlpha(b);
        break;
      case ESC:
        if (b == '[') {
          _st = CSI;
          _argc = 0;
          _args[0] = 0;
          _wasPriv = false;
        } else if (b == ']') {
          _st = OSC;
        } else if (b == '(' || b == ')' || b == '*' || b == '+') {
          _st = SKIP1;
        } else {
          escDispatch((char)b);
          _st = G;
        }
        break;
      case SKIP1:
        _st = G;
        break;
      case OSC:
        if (b == 0x07)
          _st = G;
        else if (b == 0x1B)
          _st = OSC_ESC;
        break;
      case OSC_ESC:
        _st = (b == '\\') ? G : OSC;
        break;
      case CSI: {
        if (b >= '0' && b <= '9') {
          if (_argc == 0) {
            _argc = 1;
            _args[0] = 0;
          }
          int idx = _argc - 1;
          if (idx < MAXARGS) _args[idx] = _args[idx] * 10 + (b - '0');
        } else if (b == ';') {
          if (_argc == 0) {
            _argc = 1;
            _args[0] = 0;
          }
          if (_argc < MAXARGS) {
            _args[_argc] = 0;
            _argc++;
          }
        } else if (b == '?') {
          _wasPriv = true;
        } else if (b >= 0x40 && b <= 0x7E) {
          if (_argc == 0) _argc = 1;
          csiDispatch((char)b);
          _st = G;
        } else if (b == 0x1B) {
          _st = ESC;
        }
        break;
      }
    }
  }
}

void Terminal::render(LovyanGFX &g, int x, int y, uint16_t fg, uint16_t bg, bool cursorOn) {
  int H = _histCount;
  int base = H - _viewOff;
  g.setTextSize(1);
  char seg[COLS + 1];
  for (int r = 0; r < ROWS; r++) {
    const char *row;
    const uint8_t *arow;
    int li = base + r;
    if (li < H) {
      int hi = (_histHead - H + li) % SB_LINES;
      if (hi < 0) hi += SB_LINES;
      row = _hist[hi];
      arow = _hattr[hi];
    } else {
      int sr = li - H;
      if (sr < 0) sr = 0;
      if (sr >= ROWS) sr = ROWS - 1;
      row = _inAlt ? _alt[sr] : _scr[sr];
      arow = _inAlt ? _aattr[sr] : _sattr[sr];
    }
    int last = COLS - 1;
    while (last >= 0 && row[last] == ' ' && (arow[last] >> 4) == 0) last--;
    if (last < 0) continue;
    int c = 0;
    while (c <= last) {
      uint8_t at = arow[c];
      int e = c + 1;
      while (e <= last && arow[e] == at) e++;
      memcpy(seg, row + c, e - c);
      seg[e - c] = 0;
      g.setTextColor(ansiColor(at & 0x0F, fg, bg), ansiColor(at >> 4, fg, bg));
      g.setCursor(x + c * 6, y + r * 8);
      g.print(seg);
      c = e;
    }
  }
  if (cursorOn && _viewOff == 0) {
    uint8_t at = _inAlt ? _aattr[_cy][_cx] : _sattr[_cy][_cx];
    g.fillRect(x + _cx * 6, y + _cy * 8 + 7, 6, 1, ansiColor(at & 0x0F, fg, bg));
  }
}

void Terminal::scrollUp(int n) {
  if (_inAlt || n <= 0) return;
  _viewOff += n;
  if (_viewOff > _histCount) _viewOff = _histCount;
}

void Terminal::scrollDown(int n) {
  if (n <= 0) return;
  _viewOff -= n;
  if (_viewOff < 0) _viewOff = 0;
}

void Terminal::scrollToBottom() { _viewOff = 0; }

char Terminal::viewChar(int row, int col) const {
  if (row < 0 || row >= ROWS || col < 0 || col >= COLS) return ' ';
  int H = _histCount;
  int li = H - _viewOff + row;
  if (li < 0) return ' ';
  if (li < H) {
    int hi = (_histHead - H + li) % SB_LINES;
    if (hi < 0) hi += SB_LINES;
    return _hist[hi][col];
  }
  int sr = li - H;
  if (sr >= ROWS) return ' ';
  return _inAlt ? _alt[sr][col] : _scr[sr][col];
}

uint8_t Terminal::viewAttr(int row, int col) const {
  if (row < 0 || row >= ROWS || col < 0 || col >= COLS) return ATTR_DEFAULT;
  int H = _histCount;
  int li = H - _viewOff + row;
  if (li < 0) return ATTR_DEFAULT;
  if (li < H) {
    int hi = (_histHead - H + li) % SB_LINES;
    if (hi < 0) hi += SB_LINES;
    return _hattr[hi][col];
  }
  int sr = li - H;
  if (sr >= ROWS) return ATTR_DEFAULT;
  return _inAlt ? _aattr[sr][col] : _sattr[sr][col];
}
