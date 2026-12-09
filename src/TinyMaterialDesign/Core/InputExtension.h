#pragma once
#include <stdint.h>

#include "TinyGPU/Input/TouchDriver.h"
#include "TinyGPU/Surface/ISurface.h"
#include "TinyMaterialDesign/Core/Screen.h"

namespace tinymd {

/**
 * @brief An extra input device that App polls besides the board's touch
 * screen - e.g. a mouse and keyboard (see Input/TinyHIDInput.h). Register
 * it with App::addInput().
 *
 * Every App::update() calls, for each registered extension:
 *
 *   1. update() - the extension applies what it received (key presses, the
 *      mouse wheel, ...) and reports whether the screen must be redrawn;
 *   2. touch() - the extension may stand in for the touch source the
 *      gestures are read from (e.g. the mouse pointer while a button is
 *      held, the board's touch screen otherwise);
 *   3. overlayBounds() / drawOverlay() - a small image on top of the
 *      widgets (e.g. the mouse pointer), handled like a hardware cursor
 *      sprite: the framebuffer only ever holds the widgets, and when just
 *      the overlay moves App writes two small rectangles to the display
 *      (the background at the old position, the overlay at the new one)
 *      instead of redrawing and sending the whole screen. Only with the
 *      full-screen framebuffer (not with App::usesDirectRender()).
 *
 * All three run from App::update(), on the loop task.
 */
template <typename RGB_T = TINYMD_DEFAULT_RGB_T>
class InputExtension {
 public:
  virtual ~InputExtension() = default;

  /// Applies pending input. `width`/`height` are the screen size. Returns
  /// true if the screen must be redrawn (App then invalidates it).
  virtual bool update(uint32_t nowMs, Screen<RGB_T>& screen, int32_t width, int32_t height) {
    (void)nowMs;
    (void)screen;
    (void)width;
    (void)height;
    return false;
  }

  /// The screen given to update() starts at (x, y) of the pointer's
  /// coordinates, e.g. an app below a status bar while the pointer moves
  /// over the whole display (TinyOS). Default (App): 0, 0.
  virtual void setScreenOrigin(int32_t x, int32_t y) {
    (void)x;
    (void)y;
  }

  /// The touch source the gestures are read from. `previous` is the
  /// board's touch driver (or what an earlier extension returned; may be
  /// nullptr). Default: unchanged.
  virtual tinygpu::TouchDriver* touch(tinygpu::TouchDriver* previous) { return previous; }

  /// The screen area the overlay covers now (e.g. the mouse pointer),
  /// completely inside the screen; false when there is none. App polls it
  /// every update(): a changed area moves the overlay on the display.
  virtual bool overlayBounds(Bounds& out) {
    (void)out;
    return false;
  }

  /// Draws the overlay into `target`, whose pixel (0, 0) is the screen
  /// position (originX, originY): a small sprite exactly the size of
  /// overlayBounds(), or the full-screen framebuffer (origin 0, 0). Draw
  /// only over the overlay's own pixels - the background is already there.
  virtual void drawOverlay(tinygpu::ISurface<RGB_T>& target, int32_t originX, int32_t originY) {
    (void)target;
    (void)originX;
    (void)originY;
  }
};

}  // namespace tinymd
