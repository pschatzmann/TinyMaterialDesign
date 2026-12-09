#pragma once
/**
 * @file TinyHIDInput.h
 * @brief Mouse and keyboard for a TinyMaterialDesign UI via the TinyHID
 * library (https://github.com/pschatzmann/TinyHID): BLE, Bluetooth, USB or
 * CH9350 keyboards and mice. Not part of TinyMaterialDesign.h - include it
 * (after TinyHID.h) in sketches that use it.
 */
#include <stdint.h>
#include <string.h>

#include <algorithm>
#include <functional>

#include "TinyHID.h"
#include "TinyMaterialDesign/Core/InputExtension.h"
#include "TinyMaterialDesign/Core/KeyboardInputSink.h"
#include "TinyMaterialDesign/Core/Screen.h"
#include "TinyMaterialDesign/Draw/Icons.h"

namespace tinymd {

/**
 * @brief Connects TinyHID keyboards and mice to a TinyMaterialDesign App.
 *
 * It is two things at once: a TinyHID output (add it to the HIDBridge with
 * addOutput()) that receives the keyboard and mouse events, and an
 * InputExtension (add it to the App with addInput()) that applies them to
 * the UI:
 *
 *   - **Mouse:** moves a pointer (drawn on top of the screen). The left
 *     button acts like a finger on the touch screen at the pointer, so a
 *     click is a tap, and moving with the button held drags (sliders,
 *     scrolling, swipes). The wheel scrolls the content under the pointer.
 *     The touch screen keeps working: it is used while no mouse button is
 *     held.
 *   - **Keyboard:** types into the text field being edited (the one whose
 *     on-screen Keyboard is shown - tap or click a TextField/TextArea
 *     first): printable keys insert characters (US layout by default, see
 *     setTranslator()), Backspace deletes, Enter or Escape finishes editing
 *     (the Done key), Shift+Enter inserts a newline. Characters and
 *     Backspace repeat while held. onKey sees every key first, e.g. for
 *     shortcuts.
 *
 * @code
 *   #include <TinyMaterialDesign.h>
 *   #include "TinyHID.h"
 *   #include "TinyHID/ports/esp32/NimBLEHIDInput.h"
 *   #include "TinyMaterialDesign/Input/TinyHIDInput.h"
 *
 *   App<RGB565> app(DefaultBoard);
 *   NimBLEHIDInput bleIn;        // BLE keyboard and mouse
 *   HIDBridge bridge;
 *   TinyHIDInput<RGB565> hid;
 *
 *   void setup() {
 *     app.begin();
 *     app.addInput(hid);
 *     bridge.addInput(bleIn);
 *     bridge.addOutput(hid);
 *     bridge.begin();
 *   }
 *
 *   void loop() {
 *     bridge.loop();  // receives the events (same task as app.update())
 *     app.update();   // applies them
 *   }
 * @endcode
 *
 * Call bridge.loop() and app.update() from the same task: the events are
 * stored by write() (from bridge.loop()) and applied to the widgets by
 * update() (from app.update()).
 *
 * The pointer is only drawn with App's full-screen framebuffer (not with
 * App::usesDirectRender()); clicks work in both cases. It appears with the
 * first mouse movement and is hidden again after setPointerTimeout() of no
 * mouse activity. It is a sprite (see InputExtension): moving it only
 * writes two 12x18 pixel areas to the display, it never redraws the
 * widgets.
 */
template <typename RGB_T = TINYMD_DEFAULT_RGB_T>
class TinyHIDInput : public thid::HIDOutput, public InputExtension<RGB_T> {
 public:
  /// Translates a key usage (HID page 0x07) with the shift state to a
  /// character, 0 for none - the same signature as
  /// thid::KeyboardTextSink::Translator.
  using Translator = char (*)(uint8_t usage, bool shift);

  /// Called for every newly pressed key before it is typed: `usage` is the
  /// HID key usage (page 0x07, e.g. 0x4F = right arrow), `modifiers` the
  /// thid::KeyModifier bits. Return true to consume the key.
  std::function<bool(uint8_t usage, uint8_t modifiers)> onKey;

  TinyHIDInput() : touch_(*this) {}

  TinyHIDInput(const TinyHIDInput&) = delete;
  TinyHIDInput& operator=(const TinyHIDInput&) = delete;

  /// Pointer speed: screen pixels per mouse count (default 1.0).
  void setPointerSpeed(float speed) { speed_ = speed; }
  /// Draw the pointer (default true). Clicks work either way.
  void setPointerVisible(bool visible) { drawPointer_ = visible; }
  /// Hides the pointer after `ms` without mouse activity (default 10 s; 0 =
  /// never).
  void setPointerTimeout(uint32_t ms) { pointerTimeoutMs_ = ms; }
  /// Pixels scrolled per wheel step (default 24).
  void setWheelStep(int16_t pixels) { wheelStep_ = pixels; }
  /// Keyboard layout: replaces the US layout (thid::hidUsageToAscii()).
  void setTranslator(Translator translator) { translator_ = translator; }
  /// Key repeat while a character or Backspace is held: the first repeat
  /// after `delayMs`, then every `intervalMs` (default 500 / 40 ms; 0 =
  /// no repeat).
  void setRepeat(uint16_t delayMs, uint16_t intervalMs) {
    repeatDelayMs_ = delayMs;
    repeatIntervalMs_ = intervalMs;
  }

  /// The pointer position in screen pixels.
  tinygpu::Point pointer() const {
    tinygpu::Point p;
    p.x = static_cast<int16_t>(pointerX_);
    p.y = static_cast<int16_t>(pointerY_);
    return p;
  }
  /// Moves the pointer (screen pixels).
  void setPointer(int32_t x, int32_t y) {
    pointerX_ = static_cast<float>(x);
    pointerY_ = static_cast<float>(y);
    clampPointer();
  }
  /// True while the pointer is drawn.
  bool isPointerShown() const { return drawPointer_ && pointerShown_; }
  /// True while the left mouse button is held.
  bool isButtonDown() const { return buttonDown_; }

  // --- thid::HIDOutput: receives the events (in bridge.loop()) ------------

  bool begin() override { return true; }
  const char* name() const override { return "tinymd"; }
  uint16_t supportedMask() const override {
    return thid::eventMask(thid::EventType::Keyboard) | thid::eventMask(thid::EventType::Mouse) |
           thid::eventMask(thid::EventType::DeviceRemoved) | thid::eventMask(thid::EventType::ReleaseAll);
  }

  bool write(const thid::HIDEvent& e) override {
    switch (e.type) {
      case thid::EventType::Mouse:
        onMouse(e);
        return true;
      case thid::EventType::Keyboard:
        onKeyboard(e);
        return true;
      case thid::EventType::DeviceRemoved:
      case thid::EventType::ReleaseAll:
        // nothing stays pressed: keys, repeat and the mouse button
        for (Slot& s : slots_) {
          const bool match = e.type == thid::EventType::ReleaseAll ? (s.key >> 8) == e.source
                                                                   : s.key == e.deviceKey();
          if (s.used && match) memset(s.prev, 0, sizeof(s.prev));
        }
        repeatUsage_ = 0;
        buttonDown_ = false;
        return true;
      default:
        return true;
    }
  }

  // --- InputExtension: applies them (in App::update()) --------------------

  bool update(uint32_t nowMs, Screen<RGB_T>& screen, int32_t width, int32_t height) override {
    if (width_ != width || height_ != height) {
      const bool first = width_ == 0;
      width_ = width;
      height_ = height;
      if (first) {  // start in the middle of the screen
        pointerX_ = static_cast<float>(width / 2);
        pointerY_ = static_cast<float>(height / 2);
      }
      clampPointer();
    }
    bool changed = false;

    // pointer visibility (moving and showing it is App's job: see
    // overlayBounds() - no redraw of the widgets)
    if (mouseActivity_) {
      mouseActivity_ = false;
      lastMouseMs_ = nowMs;
      pointerShown_ = true;
    }
    if (pointerShown_ && pointerTimeoutMs_ > 0 && !buttonDown_ && nowMs - lastMouseMs_ >= pointerTimeoutMs_) {
      pointerShown_ = false;
    }

    // the wheel scrolls the content under the pointer (not while dragging)
    if (wheel_ != 0) {
      if (!buttonDown_) scroll(screen, static_cast<int16_t>(wheel_ * wheelStep_));
      wheel_ = 0;
      changed = true;
    }

    // key repeat
    if (repeatUsage_ != 0 && repeatIntervalMs_ > 0) {
      if (repeatArmed_) {
        repeatArmed_ = false;
        repeatNextMs_ = nowMs + repeatDelayMs_;
      } else if (static_cast<int32_t>(nowMs - repeatNextMs_) >= 0) {
        repeatNextMs_ = nowMs + repeatIntervalMs_;
        applyKey(repeatUsage_, repeatShift_, false);
      }
    }

    changed |= typed_;
    typed_ = false;
    return changed;
  }

  void setScreenOrigin(int32_t x, int32_t y) override {
    originX_ = x;
    originY_ = y;
  }

  tinygpu::TouchDriver* touch(tinygpu::TouchDriver* previous) override {
    touch_.previous = previous;
    return &touch_;
  }

  /// The pointer's sprite area: kPointerWidth x kPointerHeight with its tip
  /// at the pointer, shifted to stay on the screen at the right and bottom
  /// edges (the arrow is then drawn partly outside it, clipped).
  bool overlayBounds(Bounds& out) override {
    if (!isPointerShown() || width_ < kPointerWidth || height_ < kPointerHeight) return false;
    const int32_t x = static_cast<int32_t>(pointerX_);
    const int32_t y = static_cast<int32_t>(pointerY_);
    out = Bounds(std::min(x, width_ - kPointerWidth), std::min(y, height_ - kPointerHeight), kPointerWidth,
                 kPointerHeight);
    return true;
  }

  void drawOverlay(tinygpu::ISurface<RGB_T>& target, int32_t originX, int32_t originY) override {
    drawArrowPointer(target, static_cast<int32_t>(pointerX_) - originX, static_cast<int32_t>(pointerY_) - originY);
  }

  /// Size of the pointer sprite in pixels.
  static constexpr int32_t kPointerWidth = 12;
  static constexpr int32_t kPointerHeight = 18;

 private:
  /// The touch source App reads the gestures from: the mouse while its
  /// button is held (or a click has not been seen yet), the previous source
  /// (the board's touch screen) otherwise.
  class PointerTouch : public tinygpu::TouchDriver {
   public:
    explicit PointerTouch(TinyHIDInput& owner) : owner_(owner) {}
    tinygpu::TouchDriver* previous = nullptr;

    bool begin() override { return true; }
    bool isTouched() override {
      usingMouse_ = owner_.takeTouch();
      if (usingMouse_) return true;
      return previous != nullptr && previous->isTouched();
    }
    bool getPoint(tinygpu::Point& out) override {
      if (usingMouse_) {
        out = owner_.pointer();
        out.pressure = 255;
        return true;
      }
      return previous != nullptr && previous->getPoint(out);
    }
    bool getSecondPoint(tinygpu::Point& out) override {
      return !usingMouse_ && previous != nullptr && previous->getSecondPoint(out);
    }

   private:
    TinyHIDInput& owner_;
    bool usingMouse_ = false;
  };

  /// Previous key state of one keyboard (to find the newly pressed keys).
  struct Slot {
    bool used = false;
    uint16_t key = 0;
    uint8_t prev[6] = {0};
  };

  static constexpr int kSlots = 4;
  static constexpr uint8_t kUsageEnter = 0x28;
  static constexpr uint8_t kUsageEscape = 0x29;
  static constexpr uint8_t kUsageBackspace = 0x2A;
  static constexpr uint8_t kUsageKeypadEnter = 0x58;

  PointerTouch touch_;
  Slot slots_[kSlots];
  uint8_t nextSlot_ = 0;
  Translator translator_ = nullptr;

  int32_t width_ = 0;
  int32_t height_ = 0;
  int32_t originX_ = 0;  // setScreenOrigin(): where the screen of update() starts
  int32_t originY_ = 0;
  float pointerX_ = 0;
  float pointerY_ = 0;
  float speed_ = 1.0f;
  int16_t wheelStep_ = 24;
  int32_t wheel_ = 0;
  bool buttonDown_ = false;
  bool pendingPress_ = false;  // a click the gestures have not seen yet
  bool mouseActivity_ = false;
  bool pointerShown_ = false;
  bool drawPointer_ = true;
  uint32_t lastMouseMs_ = 0;
  uint32_t pointerTimeoutMs_ = 10000;

  bool typed_ = false;
  uint8_t repeatUsage_ = 0;
  uint16_t repeatSlot_ = 0;  // the keyboard (deviceKey) the repeating key is on
  bool repeatShift_ = false;
  bool repeatArmed_ = false;
  uint32_t repeatNextMs_ = 0;
  uint16_t repeatDelayMs_ = 500;
  uint16_t repeatIntervalMs_ = 40;

  // --- mouse --------------------------------------------------------------

  void onMouse(const thid::HIDEvent& e) {
    const thid::MouseData& m = e.mouse;
    if (m.absolute) {
      // 0..32767 over the whole screen
      if (width_ > 0) {
        pointerX_ = static_cast<float>(m.x) * (width_ - 1) / 32767.0f;
        pointerY_ = static_cast<float>(m.y) * (height_ - 1) / 32767.0f;
      }
    } else if (m.x != 0 || m.y != 0) {
      pointerX_ += m.x * speed_;
      pointerY_ += m.y * speed_;
    }
    clampPointer();
    wheel_ += m.wheel;
    const bool down = (m.buttons & thid::ButtonLeft) != 0;
    if (down && !buttonDown_) pendingPress_ = true;  // kept until the gestures see it
    buttonDown_ = down;
    mouseActivity_ = true;
  }

  /// Polled once per gesture update: true while the button is held, and
  /// once more for a click that was pressed and released before the
  /// gestures could see it (so that it still becomes a tap).
  bool takeTouch() {
    const bool touched = buttonDown_ || pendingPress_;
    pendingPress_ = false;
    return touched;
  }

  void clampPointer() {
    if (width_ <= 0 || height_ <= 0) return;
    if (pointerX_ < 0) pointerX_ = 0;
    if (pointerY_ < 0) pointerY_ = 0;
    if (pointerX_ > width_ - 1) pointerX_ = static_cast<float>(width_ - 1);
    if (pointerY_ > height_ - 1) pointerY_ = static_cast<float>(height_ - 1);
  }

  /// One wheel movement as a short scroll gesture at the pointer: the same
  /// path a finger drag takes, so it scrolls whichever container is there.
  void scroll(Screen<RGB_T>& screen, int16_t dy) {
    tinygpu::GestureEvent e;
    e.type = tinygpu::GestureType::kScroll;
    e.point = pointer();
    e.point.x = static_cast<int16_t>(e.point.x - originX_);
    e.point.y = static_cast<int16_t>(e.point.y - originY_);
    e.startPoint = e.point;
    e.phase = tinygpu::GesturePhase::kBegan;
    screen.handleGesture(e);
    e.phase = tinygpu::GesturePhase::kChanged;
    e.deltaY = dy;
    e.stepDeltaY = dy;
    screen.handleGesture(e);
    e.phase = tinygpu::GesturePhase::kEnded;
    e.stepDeltaY = 0;
    screen.handleGesture(e);
  }

  // --- keyboard -----------------------------------------------------------

  void onKeyboard(const thid::HIDEvent& e) {
    Slot& s = slot(e.deviceKey());
    const uint8_t mods = e.keyboard.modifiers;
    const bool shift = (mods & (thid::ModLeftShift | thid::ModRightShift)) != 0;
    // with Ctrl, Alt or GUI held a key is a shortcut, not a character
    const bool command = (mods & (thid::ModLeftCtrl | thid::ModRightCtrl | thid::ModLeftAlt | thid::ModRightAlt |
                                  thid::ModLeftGui | thid::ModRightGui)) != 0;
    for (uint8_t usage : e.keyboard.keys) {
      if (usage == 0 || memchr(s.prev, usage, sizeof(s.prev)) != nullptr) continue;  // not new
      if (onKey && onKey(usage, mods)) continue;
      if (command) continue;
      if (applyKey(usage, shift, true)) {
        repeatUsage_ = usage;  // characters and Backspace repeat while held
        repeatShift_ = shift;
        repeatArmed_ = true;
        repeatSlot_ = s.key;
      }
    }
    // the repeating key was released on this keyboard
    if (repeatUsage_ != 0 && repeatSlot_ == s.key &&
        memchr(e.keyboard.keys, repeatUsage_, sizeof(e.keyboard.keys)) == nullptr) {
      repeatUsage_ = 0;
    }
    memcpy(s.prev, e.keyboard.keys, sizeof(s.prev));
  }

  /// Types one key into the active keyboard. Returns true if the key may
  /// repeat (a character or Backspace).
  bool applyKey(uint8_t usage, bool shift, bool firstPress) {
    KeyboardInputSink* sink = activeKeyboardInputSink();
    if (usage == kUsageEnter || usage == kUsageKeypadEnter) {
      if (firstPress && sink != nullptr) typed_ |= shift ? sink->typeNewline() : sink->typeDone();
      return false;
    }
    if (usage == kUsageEscape) {
      if (firstPress && sink != nullptr) typed_ |= sink->typeDone();
      return false;
    }
    if (usage == kUsageBackspace) {
      if (sink != nullptr) typed_ |= sink->typeBackspace();
      return true;
    }
    char c = 0;
    if (translator_ != nullptr) {
      c = translator_(usage, shift);
    } else {
      thid::hidUsageToAscii(usage, shift, c);
    }
    if (c < 0x20 || c > 0x7E) return false;  // Tab, control characters, non-ASCII
    if (sink != nullptr) typed_ |= sink->typeChar(c);
    return true;
  }

  Slot& slot(uint16_t key) {
    for (Slot& s : slots_)
      if (s.used && s.key == key) return s;
    for (Slot& s : slots_)
      if (!s.used) {
        s = Slot();
        s.used = true;
        s.key = key;
        return s;
      }
    Slot& s = slots_[nextSlot_++ % kSlots];  // reuse the oldest
    s = Slot();
    s.used = true;
    s.key = key;
    return s;
  }

  // --- pointer ------------------------------------------------------------

  /// Classic arrow pointer with its tip at (x, y): white with a black
  /// outline, so it is visible on light and dark backgrounds.
  static void drawArrowPointer(tinygpu::ISurface<RGB_T>& target, int32_t x, int32_t y) {
    const RGB_T black(0, 0, 0);
    const RGB_T white(255, 255, 255);
    // outline: tip, down the left edge, notch, tail, back to the tip
    const int32_t pts[][2] = {{0, 0}, {0, 15}, {4, 11}, {7, 17}, {9, 16}, {6, 10}, {11, 10}};
    constexpr int kCount = sizeof(pts) / sizeof(pts[0]);
    // fill: the arrow head and the tail
    fillTriangle(target, x + 1, y + 2, x + 1, y + 13, x + 9, y + 10, white);
    fillTriangle(target, x + 4, y + 10, x + 6, y + 10, x + 7, y + 15, white);
    fillTriangle(target, x + 4, y + 10, x + 7, y + 15, x + 8, y + 15, white);
    for (int i = 0; i < kCount; ++i) {
      const int j = (i + 1) % kCount;
      target.drawLine(toPx(x + pts[i][0]), toPx(y + pts[i][1]), toPx(x + pts[j][0]), toPx(y + pts[j][1]),
                      black);
    }
  }
};

using TinyHIDInputRGB565 = TinyHIDInput<tinygpu::RGB565>;
using TinyHIDInputRGB666 = TinyHIDInput<tinygpu::RGB666>;
using TinyHIDInputRGB888 = TinyHIDInput<tinygpu::RGB888>;

}  // namespace tinymd
