#pragma once
// Desktop (SDL) builds only - on Arduino/ESP-IDF this header compiles to nothing.
#if !defined(ARDUINO) && __has_include(<SDL.h>)
#include <SDL.h>

#include <cstddef>
#include <cstdint>

#include "TinyMaterialDesign/Core/KeyboardInputSink.h"

namespace tinymd {

/**
 * @brief Lets the computer keyboard type into the focused text field on the
 * desktop SDL backend. App owns one of these, so sketches get it without
 * any code of their own.
 *
 * Tap a TextField or TextArea with the mouse as usual - its Keyboard appears
 * and becomes the active one - then type:
 *
 *   - printable ASCII characters are inserted as typed (Shift and keyboard
 *     layout are handled by SDL),
 *   - Backspace deletes the character before the cursor (auto-repeats),
 *   - Return or Escape finishes editing (the Done key),
 *   - Shift+Return inserts a newline (the on-screen Enter key).
 *
 * Non-ASCII text is ignored. Keys only reach a field while its keyboard is
 * shown, so typing does nothing when no field is being edited.
 *
 * How it works: begin() registers an SDL event watch. SDL calls the watch
 * for every event as it is queued, so it sees the keys even though
 * TouchDriverSDL drains the same queue for the mouse. The watch only stores
 * the presses in a small ring buffer; update() applies them from the main
 * loop, so widgets never change in the middle of SDL's event handling.
 * Presses are applied in arrival order; if more than kCapacity arrive before
 * one update(), the newest are dropped.
 */
class DesktopKeyboardInput {
 public:
  DesktopKeyboardInput() = default;
  ~DesktopKeyboardInput() { end(); }

  DesktopKeyboardInput(const DesktopKeyboardInput&) = delete;
  DesktopKeyboardInput& operator=(const DesktopKeyboardInput&) = delete;

  /// Starts listening to the keyboard. Needs the SDL window to exist, so
  /// App calls it from begin(). Calling it again does nothing.
  void begin() {
    if (watching_) return;
    SDL_StartTextInput();
    SDL_AddEventWatch(&DesktopKeyboardInput::onEvent, this);
    watching_ = true;
  }

  /// Stops listening. Also called by the destructor.
  void end() {
    if (!watching_) return;
    SDL_DelEventWatch(&DesktopKeyboardInput::onEvent, this);
    watching_ = false;
  }

  /// Applies the key presses received since the last call to the active
  /// keyboard. @return true if any of them changed something, so the caller
  /// can redraw.
  bool update() {
    bool changed = false;
    while (head_ != tail_) {
      const Press press = queue_[head_];
      head_ = (head_ + 1) % kCapacity;
      KeyboardInputSink* sink = activeKeyboardInputSink();
      if (sink == nullptr) continue;
      switch (press.kind) {
        case Press::Kind::kChar:
          changed |= sink->typeChar(press.ch);
          break;
        case Press::Kind::kBackspace:
          changed |= sink->typeBackspace();
          break;
        case Press::Kind::kNewline:
          changed |= sink->typeNewline();
          break;
        case Press::Kind::kDone:
          changed |= sink->typeDone();
          break;
      }
    }
    return changed;
  }

 private:
  struct Press {
    enum class Kind : uint8_t { kChar, kBackspace, kNewline, kDone };
    Kind kind;
    char ch;
  };

  static constexpr size_t kCapacity = 64;

  // SDL calls this for every event as it is queued. Returning 1 keeps the
  // event in the queue, so the mouse handling still sees it.
  static int SDLCALL onEvent(void* userdata, SDL_Event* event) {
    static_cast<DesktopKeyboardInput*>(userdata)->enqueue(*event);
    return 1;
  }

  void enqueue(const SDL_Event& event) {
    switch (event.type) {
      case SDL_TEXTINPUT:
        for (const char* p = event.text.text; *p != '\0'; ++p) {
          const unsigned char c = static_cast<unsigned char>(*p);
          if (c >= 0x20 && c < 0x7F) push({Press::Kind::kChar, *p});
        }
        break;

      case SDL_KEYDOWN:
        switch (event.key.keysym.sym) {
          case SDLK_BACKSPACE:  // repeats while held, so it is not filtered
            push({Press::Kind::kBackspace, 0});
            break;
          case SDLK_RETURN:
          case SDLK_KP_ENTER:
            if (event.key.repeat != 0) break;
            if (event.key.keysym.mod & KMOD_SHIFT) {
              push({Press::Kind::kNewline, 0});
            } else {
              push({Press::Kind::kDone, 0});
            }
            break;
          case SDLK_ESCAPE:
            if (event.key.repeat == 0) push({Press::Kind::kDone, 0});
            break;
          default:
            break;
        }
        break;

      default:
        break;
    }
  }

  void push(Press press) {
    const size_t next = (tail_ + 1) % kCapacity;
    if (next == head_) return;  // full: drop the newest press
    queue_[tail_] = press;
    tail_ = next;
  }

  Press queue_[kCapacity] = {};
  size_t head_ = 0;
  size_t tail_ = 0;
  bool watching_ = false;
};

}  // namespace tinymd

#endif  // !defined(ARDUINO) && __has_include(<SDL.h>)
