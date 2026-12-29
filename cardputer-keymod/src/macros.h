// SD-card macro scripts for KeyCmd
//
// Script files live in /macros/*.txt on the microSD card (FAT). They are
// compiled line-by-line into a list of HID atoms and replayed through KeyMod.
//
// Script grammar (one command per line, '#' starts a comment):
//   type <text>                 type ASCII text
//   key <combo>                 e.g. key enter | key ctrl+alt+t | key shift+f5
//   down <mod> / up <mod>       hold / release a modifier (ctrl shift alt gui)
//   delay <ms>                  wait
//   mouse move <dx> <dy>        relative mouse move
//   mouse click left|right|middle
//   mouse down|up left|right|middle
//   wheel <n>                   scroll wheel (+up / -down)
//   media <name>                volup voldown mute playpause next prev stop
//                               brightup brightdown mission launchpad
#pragma once

#include <Arduino.h>
#include <vector>
#include "keymod.h"

struct MacroFile {
  String name;
  String path;
  bool onSd;
};

class MacroEngine {
 public:
  void begin();
  void refresh();
  void remount();  // retry SD.begin() + refresh (hot insert / card swap)
  bool sdReady() const { return _sdReady; }
  const std::vector<MacroFile> &files() const { return _files; }

  bool running() const { return _running; }
  const String &runningName() const { return _runName; }
  uint8_t progressPct() const {
    return _atoms.empty() ? 0 : (uint8_t)((_pc * 100) / _atoms.size());
  }
  const String &lastError() const { return _lastErr; }

  bool startFile(int index);
  bool startText(const String &name, const String &body);
  // Compile-only self-check of the script grammar (no KeyMod traffic, works
  // without a microSD card). Fills detail with a short result summary.
  bool selfTest(String &detail);
  // Compile-only check of every built-in demo macro body; detail is
  // "builtins=N bad=N atoms=N".
  bool checkBuiltins(String &detail);
  // "name (description), ..." for the currently listed macros (planner prompt).
  String catalogText() const;
  void abort();
  void pump(KeyModClient &km);

 private:
  struct Atom {
    uint8_t kind;
    uint8_t a, b, c, d;
    int8_t dx, dy, wheel;
    uint16_t wait;
  };
  enum : uint8_t { A_KEY, A_MODS, A_DELAY, A_MOUSE, A_MEDIA };

  bool compile(const String &body);
  void emitKey(uint8_t mods, uint8_t usage, uint8_t relMods, uint16_t gap);
  void emitDelay(uint16_t ms);
  void emitMedia(uint8_t reportId, uint8_t b1);

  bool _sdReady = false;
  std::vector<MacroFile> _files;
  std::vector<Atom> _atoms;
  size_t _pc = 0;
  bool _running = false;
  bool _relPending = false;
  uint8_t _relMods = 0;
  uint32_t _relAt = 0;
  uint32_t _nextAt = 0;
  String _runName;
  String _lastErr;
};

extern MacroEngine Macros;
