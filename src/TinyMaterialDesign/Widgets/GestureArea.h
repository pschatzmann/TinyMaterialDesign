#pragma once

#include <functional>

#include "TinyMaterialDesign/Core/Widget.h"

namespace tinymd {

/**
 * @brief An area that reports taps, horizontal swipes and long presses, e.g.
 * a picture viewer (swipe to the next picture), a page of a book or a month
 * of a calendar. It draws nothing itself: use it as a transparent layer, or
 * derive from it and override draw() (and tap() etc. for the position).
 *
 * A swipe to the left is "next", a swipe to the right "previous".
 *
 * @code
 *   GestureArea<RGB565> area;
 *   area.bounds = Bounds(0, 56, 240, 264);
 *   area.onSwipe = [](bool toNext) { toNext ? nextPage() : previousPage(); };
 *   area.onTap = []() { toggleBars(); };
 *   screen.addWidget(area);
 * @endcode
 */
template <typename RGB_T = TINYMD_DEFAULT_RGB_T>
class GestureArea : public Widget<RGB_T> {
 public:
  /// A tap in the area.
  std::function<void()> onTap;
  /// A swipe to the left (toNext = true) or to the right (false).
  std::function<void(bool toNext)> onSwipe;
  /// A long press in the area.
  std::function<void()> onLongPress;
  /// True: the area takes every gesture, also the ones it does not report
  /// (e.g. a drag must not scroll what is below a picture).
  bool consumeAll = false;

  void draw(tinygpu::ISurface<RGB_T>&) override {}

  bool onGesture(const tinygpu::GestureEvent& event) override {
    using tinygpu::GestureType;
    if (event.phase == tinygpu::GesturePhase::kEnded) {
      switch (event.type) {
        case GestureType::kTap:
        case GestureType::kDoubleTap:  // the second of two quick taps: a tap as well
          if (tap(event.point)) return true;
          break;
        case GestureType::kSwipeLeft:
        case GestureType::kSwipeRight:
          if (swipe(event.type == GestureType::kSwipeLeft)) return true;
          break;
        case GestureType::kLongPress:
          if (longPress(event.point)) return true;
          break;
        default:
          break;
      }
    }
    return consumeAll;
  }

 protected:
  /// A tap at the screen position p. Return true if it was handled.
  virtual bool tap(const tinygpu::Point& p) {
    (void)p;
    if (!onTap) return false;
    onTap();
    return true;
  }
  /// A horizontal swipe. Return true if it was handled.
  virtual bool swipe(bool toNext) {
    if (!onSwipe) return false;
    onSwipe(toNext);
    return true;
  }
  /// A long press at the screen position p. Return true if it was handled.
  virtual bool longPress(const tinygpu::Point& p) {
    (void)p;
    if (!onLongPress) return false;
    onLongPress();
    return true;
  }
};

}  // namespace tinymd
