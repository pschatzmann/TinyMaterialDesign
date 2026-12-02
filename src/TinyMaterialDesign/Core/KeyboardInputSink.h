#pragma once

namespace tinymd {

/**
 * @brief Receives physical key presses (desktop builds). Implemented by
 * Keyboard. Not templated on RGB_T, so App can hold a single pointer to
 * whichever keyboard is active.
 *
 * Each method returns true if it changed something (a character was
 * inserted, a field was edited, the keyboard was hidden), so the caller
 * knows to redraw.
 */
class KeyboardInputSink {
 public:
  virtual ~KeyboardInputSink() = default;
  virtual bool typeChar(char c) = 0;
  virtual bool typeBackspace() = 0;
  virtual bool typeNewline() = 0;
  virtual bool typeDone() = 0;
};

/// The keyboard that physical keys go to: the one most recently shown for a
/// text field (set by Keyboard::manage()). nullptr when none is.
inline KeyboardInputSink*& activeKeyboardInputSink() {
  static KeyboardInputSink* sink = nullptr;
  return sink;
}

}  // namespace tinymd
