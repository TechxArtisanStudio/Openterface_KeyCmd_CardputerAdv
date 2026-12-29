// Tiny VT100/ANSI terminal emulator for the Cardputer screen (40x15 cells of
// 6x8 px at text size 1).
// - cursor control: CR/LF/BS/TAB, CSI cursor movement/erase, scroll regions,
//   alternate screen and UTF-8 fallback for box-drawing glyphs
// - SGR colours: 16 ANSI colours (30-37/40-47/90-97/100-107, bold -> bright),
//   reset (0), inverse (7/27); 256-colour and truecolour are approximated to
//   the nearest of the 16 palette entries
// - scrollback: primary-screen lines that scroll off the top are kept in a
//   ring buffer (SB_LINES) and can be browsed with scrollUp/scrollDown
#pragma once

#include <Arduino.h>
#include <M5GFX.h>

class Terminal {
 public:
  static constexpr int COLS = 40;
  static constexpr int ROWS = 15;
  static constexpr int SB_LINES = 64;           // scrollback history lines (RAM: 80 B/line)
  static constexpr uint8_t ATTR_DEFAULT = 0x07;  // fg 7 (theme fg) | bg 0 (theme bg)

  void reset();
  void feed(const uint8_t *data, size_t len);
  // Render at pixel (x, y) where y must be 15 (below the top bar).
  void render(LovyanGFX &g, int x, int y, uint16_t fg, uint16_t bg, bool cursorOn);
  int cursorX() const { return _cx; }
  int cursorY() const { return _cy; }

  // scrollback view offset in lines above the live screen (0 = live)
  void scrollUp(int n);
  void scrollDown(int n);
  void scrollToBottom();
  int scrollOffset() const { return _viewOff; }
  int historyCount() const { return _histCount; }

  // view accessors (respect scrollback), used by self-tests
  char viewChar(int row, int col) const;
  uint8_t viewAttr(int row, int col) const;

 private:
  char _scr[ROWS][COLS];
  uint8_t _sattr[ROWS][COLS];
  char _alt[ROWS][COLS];
  uint8_t _aattr[ROWS][COLS];
  char _hist[SB_LINES][COLS];
  uint8_t _hattr[SB_LINES][COLS];
  int _histHead = 0;  // next write slot
  int _histCount = 0;
  int _viewOff = 0;
  bool _inAlt = false;
  int _cx = 0, _cy = 0;
  int _sx = 0, _sy = 0;
  int _top = 0, _bot = ROWS - 1;
  bool _wrapPending = false;

  // SGR state (current attributes)
  uint8_t _sgrFg = 7, _sgrBg = 0;
  bool _sgrBold = false, _sgrInv = false;
  // DECSC-saved attributes
  uint8_t _sgrFgS = 7, _sgrBgS = 0;
  bool _sgrBoldS = false, _sgrInvS = false;

  enum PState : uint8_t { G, ESC, CSI, OSC, OSC_ESC, SKIP1 } _st = G;
  static constexpr int MAXARGS = 12;
  int _args[MAXARGS];
  int _argc = 0;
  bool _wasPriv = false;
  uint8_t _utfRemain = 0;
  uint32_t _utfCp = 0;

  char (*curChars())[COLS] { return _inAlt ? _alt : _scr; }
  uint8_t (*curAttrs())[COLS] { return _inAlt ? _aattr : _sattr; }
  void clearBuf(char buf[ROWS][COLS], uint8_t abuf[ROWS][COLS]);
  void blankLine(int row);
  uint8_t curAttr() const;
  void lineFeed();
  void reverseIndex();
  void scrollUpRegion();
  void scrollDownRegion();
  void pushHistory();
  void putChar(char c);
  void csiDispatch(char final);
  void escDispatch(char c);
  void applySgr();
  void handleAlpha(uint8_t b);
  void eraseDisplay(int mode);
  void eraseLine(int mode);
};
