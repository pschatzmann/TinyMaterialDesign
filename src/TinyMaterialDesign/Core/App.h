#pragma once
#include "TinyGPU/Boards/LCDBoards.h"
#include "TinyGPU/Drivers/DeviceOutput.h"
#include "TinyGPU/IO/BMPExporter.h"
#include "TinyGPU/Input/GestureDetector.h"
#include "TinyGPU/Surface/Surface.h"
#include "TinyMaterialDesignConfig.h"
#include "TinyMaterialDesign/Core/Screen.h"
#include "TinyMaterialDesign/Core/DesktopKeyboardInput.h"
#include "TinyMaterialDesign/Core/InputExtension.h"
#include "TinyMaterialDesign/Theme/MaterialTheme.h"

#include <stdio.h>

#include <vector>
#if !(defined(ARDUINO) || __has_include(<Print.h>))
// Plain desktop build: TinyGPU's byte-output interface stands in for Arduino's Print.
#include "TinyGPU/IO/AVIWriter.h"
#endif

namespace tinymd {

#if !(defined(ARDUINO) || __has_include(<Print.h>))
using Print = tinygpu::Print;
#endif


/**
 * @brief Bundles the surface + display + gesture routing + Screen
 * boilerplate that every single-widget example under examples/controls and
 * examples/layouts otherwise hand-rolls identically, down to a constructor
 * plus two calls: begin() and update().
 *
 * Without `App`, every one of those sketches repeats the same ~15 lines:
 *
 *   Surface<RGB565> surface(kWidth, kHeight, FontRGB565);
 *   DeviceOutput<RGB565> display(board.display());
 *   GestureDetector gestures;
 *   Screen<RGB565> screen(theme);
 *   // ...then in setup(): display.begin(); surface.begin();
 *   // gestures.onGesture = ...; gestures.isDraggable = ...;
 *   // ...then in loop(): gestures.update(*board.touch()); screen.update(...);
 *   // if (screen.isDirty()) { screen.draw(surface); display.writeData(surface); }
 *
 * `App` is exactly that, reduced to:
 * 
 *   LCDBoardGuitionESP32_LVGL_2_4Display board;
 *   App<RGB565> app(board);
 *   Button<RGB565> myButton(Bounds(...), "Tap me");
 *
 *   void setup() {
 *     Serial.begin(115200);
 *     app.begin();
 *     myButton.onClick = []() { ... };
 *     app.screen().addWidget(myButton);
 *   }
 *
 *   void loop() {
 *     app.update();
 *   }
 *
 * The board itself is left to the sketch, not `App` - board *types* differ
 * per target (a desktop board takes width/height in its constructor, most
 * real hardware boards take none, and a board with nonstandard wiring
 * takes pin numbers) enough that there's no one constructor `App` could
 * call on your behalf - `TinyMaterialDesignConfig.h`'s `DefaultBoard` is a
 * ready-made object of whichever concrete type fits the current platform,
 * for exactly this reason (see its own doc comment); pass a different
 * `LCDBoard` instead for anything else. Whatever you pass must already be
 * fully constructed and must outlive this `App` - the same
 * non-owning-reference convention every other TinyMaterialDesign class
 * uses. Width/height are read from `board.width()`/`board.height()`, so
 * they don't need to be passed again.
 *
 * Pinned to `LCDBoard`'s own RGB565-only `display()` (see
 * `TinyGPU/Boards/LCDBoardsCommon.h`'s class comment) - `RGB_T` is
 * templated for consistency with every other class in this library, but in
 * practice only `RGB565` compiles today, the same constraint every
 * hand-rolled example already has.
 *
 * begin() falls back to Screen::drawDirect()'s small-per-widget-buffer
 * rendering automatically if the full-screen framebuffer `surface()` needs
 * can't be allocated (see that method's own doc comment for why this can
 * happen even with plenty of free heap) - a board without enough RAM for a
 * full framebuffer draws exactly the same widgets through the same
 * `screen()` API, just via a smaller reused buffer. See usesDirectRender().
 *
 * Only one `App` may be alive at a time (per `RGB_T` instantiation): the
 * gesture callbacks it wires up in begin() are plain C function pointers
 * (`GestureDetector::onGesture`/`isDraggable`, not `std::function`), so
 * they can't capture `this` - `App` routes them through a static
 * self-pointer instead. Every example this replaces already only ever
 * created one `Screen`/`GestureDetector` pair as globals, so this isn't a
 * new restriction in practice.
 */
template <typename RGB_T = TINYMD_DEFAULT_RGB_T>
class App {
 public:
  /// `board` must already be fully constructed (with whatever constructor
  /// arguments its concrete type needs) and must outlive this `App` - see
  /// the class comment.
  explicit App(tinygpu::LCDBoard& board, const MaterialTheme<RGB_T>& theme = defaultTheme<RGB_T>())
      : board_(board),
        surface_(board.width(), board.height(), tinygpu::FontRGB565),
        scratch_(1, 1, tinygpu::FontRGB565),
        display_(board.display()),
        screen_(theme) {
    instance_ = this;
  }

  /// Starts the board, display, and surface, and wires gesture routing to
  /// the Screen - call once from setup() (after Serial.begin(115200) -
  /// see the class comment), before or after registering widgets via
  /// screen() (order between the two doesn't matter).
  ///
  /// If the full-screen framebuffer `surface()` needs can't be allocated
  /// (see Screen::drawDirect()'s doc comment - typically a classic ESP32
  /// without PSRAM, where a contiguous block that size may not exist even
  /// with plenty of free heap overall), `update()` transparently falls
  /// back to drawDirect() instead: same widgets, same screen() API, just a
  /// small reused per-widget buffer rather than one full-screen one.
  void begin() {
    board_.begin();
    display_.begin();
#if __has_include(<SDL.h>)
    // Desktop: the SDL window now exists, so start taking the computer keyboard.
    keyboardInput_.begin();
#endif
    directRender_ = !surface_.begin();
    if (directRender_) {
#if defined(ARDUINO)
      Serial.println(
          "App: full-screen framebuffer allocation failed - falling back to "
          "Screen::drawDirect()");
#else
      fprintf(stderr, "App: full-screen framebuffer allocation failed - falling back to "
                      "Screen::drawDirect()\n");
#endif
      scratch_.begin();
    }
    gestures_.onGesture = &App::onGestureTrampoline;
    gestures_.isDraggable = &App::isDraggableTrampoline;
  }

  /// Call once per loop(): polls touch input, advances widget animations,
  /// and redraws only if something actually changed - see
  /// Screen::isDirty().
  void update() {
    const uint32_t now = nowMillis();
    // extra input devices (mouse, keyboard - see addInput()): apply what
    // they received, and let them stand in for the touch source
    tinygpu::TouchDriver* touch = board_.touch();
    for (Input& input : inputs_) {
      if (input.ext->update(now, screen_, static_cast<int32_t>(width()), static_cast<int32_t>(height()))) {
        screen_.invalidate();
      }
      touch = input.ext->touch(touch);
    }
    if (touch != nullptr) gestures_.update(*touch);
#if __has_include(<SDL.h>)
    // Physical keys (desktop) go to the active Keyboard's focused field.
    if (keyboardInput_.update()) screen_.invalidate();
#endif
    screen_.update(now);
    // the board changed its size (e.g. a viewport that became full screen):
    // the framebuffer follows it
    if (!directRender_ && (surface_.width() != width() || surface_.height() != height())) {
      surface_.resize(width(), height());
      if (!surface_.begin()) {
        directRender_ = true;
        scratch_.begin();
      }
      screen_.invalidate();
    }
    if (screen_.isDirty()) {
      if (directRender_) {
        screen_.drawDirect(board_.display(), scratch_, static_cast<int32_t>(width()),
                           static_cast<int32_t>(height()));
      } else {
        drawFrame();
      }
    } else if (!directRender_) {
      // only an overlay (the mouse pointer) moved: small sprite writes
      for (Input& input : inputs_) moveOverlay(input);
    }
  }

  /// Adds an input device besides the board's touch screen, e.g. a mouse
  /// and keyboard via TinyHID (see Input/TinyHIDInput.h). `input` must
  /// outlive this App; update() polls it - see InputExtension.
  void addInput(InputExtension<RGB_T>& input) {
    Input entry;
    entry.ext = &input;
    inputs_.push_back(entry);
  }

  /// Milliseconds since start: Arduino's millis() (a real core or the
  /// desktop Arduino-Emulator), or TinyGPU's own clock without any Arduino
  /// core - the same choice TinyGPU/Emulation.h makes.
  static uint32_t nowMillis() {
#if defined(ARDUINO) || __has_include(<Arduino.h>)
    return millis();
#else
    return tinygpu::millis();
#endif
  }

  /// Writes the current screen content as an uncompressed 24-bit BMP image
  /// to `out` - anything that is a `Print`: a `File` on an SD card or
  /// LittleFS, a network client, Serial, or on the desktop a file stream.
  /// Pending changes are drawn (and written to the display) first, so the
  /// image always matches what is on screen. Returns false while
  /// usesDirectRender() is true - there is no full-screen framebuffer to
  /// export then.
  bool saveScreenshot(Print& out) {
    if (directRender_) return false;
    if (screen_.isDirty()) drawFrame();
    // the framebuffer holds the widgets only: no mouse pointer in the image
    tinygpu::BMPExporter<RGB_T> exporter(surface_);
    return exporter.save(out);
  }

  /// True once begin() has fallen back to the low-RAM Screen::drawDirect()
  /// path because surface()'s full-screen framebuffer couldn't be
  /// allocated - see begin()'s doc comment. Mainly useful for logging/
  /// diagnostics; sketches don't need to branch on it themselves.
  bool usesDirectRender() const { return directRender_; }

  /// Register widgets here - addWidget()/addFixedWidget()/presentDialog(),
  /// same as any other sketch's `screen`.
  Screen<RGB_T>& screen() { return screen_; }

  /// The gesture detector of the touch input, e.g. to tune its thresholds
  /// (swipeMaxDurationMs, tapMaxMovePx, ...).
  tinygpu::GestureDetector& gestures() { return gestures_; }

  /// The theme in effect - see Screen::theme(). Handy for reading a color
  /// role directly (e.g. for a widget's own setColorOverride()) without
  /// keeping a separate MaterialTheme alongside `App`.
  const MaterialTheme<RGB_T>& theme() const { return screen_.theme(); }

  /// Rarely needed directly (App's own update() already draws to it) -
  /// exposed for the odd sketch that wants to draw something outside the
  /// widget tree. Empty/unused while usesDirectRender() is true - update()
  /// draws to the display through `scratch` instead in that case.
  tinygpu::Surface<RGB_T>& surface() { return surface_; }

  /// The display's width/height in pixels - straight from the board (see
  /// its own constructor), so a sketch never needs to declare its own
  /// `kWidth`/`kHeight` just to lay out widgets; use `app.width()`/
  /// `app.height()` directly wherever a widget's `Bounds` needs them.
  size_t width() const { return board_.width(); }
  size_t height() const { return board_.height(); }

 private:
  /// A registered InputExtension and the state of its overlay on the display.
  struct Input {
    InputExtension<RGB_T>* ext = nullptr;
    Bounds shownAt;            // where the overlay is on the display
    bool shown = false;
    std::vector<RGB_T> under;  // framebuffer pixels under it during a full write
  };

  /// The overlay's area now, if it has one that lies inside the screen.
  bool overlayArea(Input& input, Bounds& area) {
    if (!input.ext->overlayBounds(area)) return false;
    return area.w > 0 && area.h > 0 && area.x >= 0 && area.y >= 0 &&
           area.right() <= static_cast<int32_t>(surface_.width()) &&
           area.bottom() <= static_cast<int32_t>(surface_.height());
  }

  /// Draws the widgets and sends the whole frame. The overlays are drawn
  /// into the framebuffer for this one write only (saving the pixels under
  /// them first), so the framebuffer keeps holding the widgets alone - what
  /// moveOverlay() restores the background from.
  void drawFrame() {
    screen_.draw(surface_);
    for (Input& input : inputs_) {
      Bounds area;
      input.shown = overlayArea(input, area);
      if (!input.shown) continue;
      input.shownAt = area;
      input.under.resize(static_cast<size_t>(area.w) * static_cast<size_t>(area.h));
      for (int32_t y = 0; y < area.h; ++y)
        for (int32_t x = 0; x < area.w; ++x)
          input.under[static_cast<size_t>(y * area.w + x)] = surface_.getPixel(area.x + x, area.y + y);
      input.ext->drawOverlay(surface_, 0, 0);
    }
    display_.writeData(surface_);
    for (auto it = inputs_.rbegin(); it != inputs_.rend(); ++it) {  // reverse: overlapping overlays
      if (!it->shown) continue;
      const Bounds& area = it->shownAt;
      for (int32_t y = 0; y < area.h; ++y)
        for (int32_t x = 0; x < area.w; ++x)
          surface_.setPixel(area.x + x, area.y + y, it->under[static_cast<size_t>(y * area.w + x)]);
    }
  }

  /// Moves an overlay without a full redraw: writes the background at its
  /// old area and the overlay at its new one - two small rectangles.
  void moveOverlay(Input& input) {
    Bounds area;
    const bool show = overlayArea(input, area);
    const Bounds& was = input.shownAt;
    const bool same = area.x == was.x && area.y == was.y && area.w == was.w && area.h == was.h;
    if (show == input.shown && (!show || same)) return;
    if (input.shown) writeArea(was, nullptr);
    if (show) writeArea(area, input.ext);
    input.shown = show;
    input.shownAt = area;
  }

  /// Sends one area of the framebuffer to the display, with `overlay` drawn
  /// on top (if not nullptr), through a small sprite.
  void writeArea(const Bounds& area, InputExtension<RGB_T>* overlay) {
    if (overlaySprite_.width() != static_cast<size_t>(area.w) ||
        overlaySprite_.height() != static_cast<size_t>(area.h)) {
      overlaySprite_.resize(area.w, area.h);
      if (!overlaySprite_.begin()) return;
    }
    for (int32_t y = 0; y < area.h; ++y)
      for (int32_t x = 0; x < area.w; ++x) overlaySprite_.setPixel(x, y, surface_.getPixel(area.x + x, area.y + y));
    if (overlay != nullptr) overlay->drawOverlay(overlaySprite_, area.x, area.y);
    board_.display().writeData(overlaySprite_, area.x, area.y);
  }

  static void onGestureTrampoline(tinygpu::GestureEvent& event) { instance_->screen_.handleGesture(event); }
  static bool isDraggableTrampoline(int16_t x, int16_t y) {
    return instance_->screen_.isDraggableAt(x, y);
  }

  static App<RGB_T>* instance_;

  tinygpu::LCDBoard& board_;
  tinygpu::Surface<RGB_T> surface_;
  tinygpu::Surface<RGB_T> scratch_;
  tinygpu::DeviceOutput<RGB_T> display_;
  tinygpu::GestureDetector gestures_;
  Screen<RGB_T> screen_;
  std::vector<Input> inputs_;
  tinygpu::Surface<RGB_T> overlaySprite_{1, 1, tinygpu::FontRGB565};  // see writeArea()
#if __has_include(<SDL.h>)
  DesktopKeyboardInput keyboardInput_;
#endif
  bool directRender_ = false;
};

template <typename RGB_T>
App<RGB_T>* App<RGB_T>::instance_ = nullptr;

}  // namespace tinymd
