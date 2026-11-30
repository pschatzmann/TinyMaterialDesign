#pragma once
#include <algorithm>
#include <string>

#include "TinyGPU/Color/RGB565.h"
#include "TinyGPU/Color/RGB666.h"
#include "TinyGPU/Color/RGB888.h"
#include "TinyMaterialDesign/Core/Widget.h"

namespace tinymd {

/**
 * @brief Top app bar: a title plus optional leading/trailing icon widgets
 * (typically IconButton).
 *
 * `leading`/`trailing` are children AppBar forwards draw()/update()/
 * onGesture() to internally - do not also add them to Screen directly, or
 * they'd be hit-tested twice. Position them with leadingRect()/
 * trailingRect() before attaching.
 */
template <typename RGB_T = TINYMD_DEFAULT_RGB_T>
class AppBar : public Widget<RGB_T> {
 public:
  AppBar() = default;
  AppBar(Bounds bounds, const char* title) : title_(title) { this->bounds = bounds; }

  Widget<RGB_T>* leading = nullptr;
  Widget<RGB_T>* trailing = nullptr;

  void setTitle(const char* title) { title_ = title; }

  /// Overrides the theme's surface/onSurface colors for this bar only - e.g.
  /// a blue title bar while the rest of the screen stays on the default
  /// theme. Call clearColorOverride() to go back to theme.colors.surface.
  void setColorOverride(RGB_T background, RGB_T foreground) {
    hasColorOverride_ = true;
    backgroundOverride_ = background;
    foregroundOverride_ = foreground;
  }
  void clearColorOverride() { hasColorOverride_ = false; }

  /// Places the title and the icon slots in a row of `rowHeight` pixels at
  /// the top of the bar (`padding` pixels below its top edge) instead of
  /// vertically centered; the rest of the bar's height stays empty below.
  /// Meant for a bar directly below a StatusBar of the same color: centered,
  /// the title would sit far below the status line. Call before
  /// leadingRect()/trailingRect(), which follow this row. setTopAligned(false)
  /// goes back to centered.
  void setTopAligned(bool topAligned, int32_t rowHeight = 20, int32_t padding = 0) {
    topAligned_ = topAligned;
    rowHeight_ = rowHeight;
    rowPadding_ = padding;
  }
  bool isTopAligned() const { return topAligned_; }

  /// The row holding the title and the icons: the whole bar inset by 4px
  /// (centered), or the top row set by setTopAligned().
  Bounds contentRow() const {
    const Bounds& b = this->bounds;
    if (!topAligned_) return Bounds(b.x, b.y + 4, b.w, b.h - 8);
    const int32_t h = std::max<int32_t>(0, std::min(rowHeight_, b.h - rowPadding_));
    return Bounds(b.x, b.y + rowPadding_, b.w, h);
  }

  /// Suggested square icon slot at the bar's left edge.
  Bounds leadingRect() const {
    const Bounds row = contentRow();
    return Bounds(row.x + 4, row.y, row.h, row.h);
  }
  /// Suggested square icon slot at the bar's right edge.
  Bounds trailingRect() const {
    const Bounds row = contentRow();
    return Bounds(row.right() - row.h - 4, row.y, row.h, row.h);
  }

  void draw(tinygpu::ISurface<RGB_T>& target) override {
    const RGB_T background = hasColorOverride_ ? backgroundOverride_ : this->theme().colors.surface;
    const RGB_T foreground = hasColorOverride_ ? foregroundOverride_ : this->theme().colors.onSurface;

    target.fillRect(toPx(this->bounds.x), toPx(this->bounds.y), toPx(this->bounds.w),
                    toPx(this->bounds.h), background);

    tinygpu::IFont<RGB_T>& font = *this->theme().typography.title;
    const size_t textHeight = font.getHeight(1);
    const int32_t textY = contentRow().centerY() - static_cast<int32_t>(textHeight) / 2;
    const int32_t textX = leading != nullptr ? leadingRect().right() + 8 : this->bounds.x + 16;
    font.drawText(target, static_cast<int16_t>(textX), static_cast<int16_t>(textY),
                 title_.c_str(), foreground, background, false);

    // See Widget::setThemeTint() - lets e.g. a standard-variant IconButton
    // (whose own default color is tuned for theme.colors.surface, not
    // whatever this bar's background actually is) read clearly against
    // this bar by default, without needing its own explicit
    // setColorOverride() call in the sketch. A no-op for any child that
    // doesn't override setThemeTint(), and loses to that child's own
    // explicit override when it has one (e.g. a status-dependent icon).
    //
    // leading/trailing are plain public pointer fields the sketch assigns
    // directly (no registration hook to catch that assignment - see the
    // class comment), so the theme is pushed into them lazily here, right
    // before each draw(), rather than once at assignment time.
    if (leading != nullptr && leading->visible) {
      leading->setTheme(this->theme());
      leading->setThemeTint(background, foreground);
      leading->draw(target);
    }
    if (trailing != nullptr && trailing->visible) {
      trailing->setTheme(this->theme());
      trailing->setThemeTint(background, foreground);
      trailing->draw(target);
    }
  }

  /// Extra pixels around the leading/trailing icon that still count as a
  /// tap on it (default 16) - see touchArea().
  void setTouchMargin(int32_t margin) { touchMargin_ = margin; }

  /// Where a tap reaches `icon` (leading or trailing): the whole height of
  /// the bar, from the bar's edge to `touchMargin` pixels past the icon -
  /// much easier to hit on a small touch screen than the icon itself.
  Bounds touchArea(const Widget<RGB_T>& icon) const {
    const Bounds& b = this->bounds;
    if (&icon == leading) {
      return Bounds(b.x, b.y, icon.bounds.right() + touchMargin_ - b.x, b.h);
    }
    const int32_t left = icon.bounds.x - touchMargin_;
    return Bounds(left, b.y, b.right() - left, b.h);
  }

  bool onGesture(const tinygpu::GestureEvent& event) override {
    if (leading != nullptr && leading->enabled &&
        touchArea(*leading).contains(event.point.x, event.point.y)) {
      return leading->onGesture(event);
    }
    if (trailing != nullptr && trailing->enabled &&
        touchArea(*trailing).contains(event.point.x, event.point.y)) {
      return trailing->onGesture(event);
    }
    return false;
  }

  bool update(uint32_t nowMs) override {
    bool changed = false;
    if (leading != nullptr) changed |= leading->update(nowMs);
    if (trailing != nullptr) changed |= trailing->update(nowMs);
    return changed;
  }

 private:
  std::string title_;
  bool topAligned_ = false;
  int32_t rowHeight_ = 20;
  int32_t rowPadding_ = 0;
  int32_t touchMargin_ = 16;
  bool hasColorOverride_ = false;
  RGB_T backgroundOverride_;
  RGB_T foregroundOverride_;
};

using AppBarRGB565 = AppBar<tinygpu::RGB565>;
using AppBarRGB666 = AppBar<tinygpu::RGB666>;
using AppBarRGB888 = AppBar<tinygpu::RGB888>;

}  // namespace tinymd
