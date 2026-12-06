#pragma once
#include <stdint.h>

#include <string>
#include <vector>

#include "TinyMaterialDesign/Core/Widget.h"
#include "TinyMaterialDesign/Widgets/Label.h"
#include "TinyMaterialDesign/Widgets/TextBlock.h"

namespace tinymd {

/// The side of the widget a Bubble sits on.
enum class BubbleSide : uint8_t {
  kStart,  ///< left, surfaceVariant (e.g. a message that came in)
  kEnd     ///< right, primary (e.g. a message this side sent)
};

/**
 * @brief Text in a rounded bubble on one side of the widget, with an optional
 * caption under it - e.g. the messages of a conversation ("Delivered" under
 * a sent one), hints, or a step of a dialog.
 *
 * The bubble is as wide as its text needs, up to maxWidthPercent() of the
 * widget, and the text wraps at word boundaries. The corner at the bottom of
 * its side is square, so the bubble points to that side. heightFor() tells the
 * height it needs at a width, so a layout (see BubbleView) can stack them:
 *
 *   Bubble<RGB565> b("See you at 12", BubbleSide::kEnd);
 *   b.setCaption("Delivered");
 *   page.addChild(b);  // gives it the theme
 *   b.bounds = Bounds(0, y, 240, b.heightFor(240));
 */
template <typename RGB_T = TINYMD_DEFAULT_RGB_T>
class Bubble : public Widget<RGB_T> {
 public:
  Bubble() = default;
  Bubble(const char* text, BubbleSide side) : text_(text != nullptr ? text : ""), side_(side) {}

  void setText(const char* text) { text_ = text != nullptr ? text : ""; }
  const std::string& text() const { return text_; }
  /// The side: kStart (left, surfaceVariant) or kEnd (right, primary)
  void setSide(BubbleSide side) { side_ = side; }
  BubbleSide side() const { return side_; }
  /// Small text under the bubble, on its side ("" for none)
  void setCaption(const char* caption) { caption_ = caption != nullptr ? caption : ""; }
  const std::string& caption() const { return caption_; }
  /// The widest a bubble gets, in percent of the widget width (default 75)
  void setMaxWidthPercent(int32_t percent) { maxPercent_ = percent < 20 ? 20 : (percent > 100 ? 100 : percent); }
  int32_t maxWidthPercent() const { return maxPercent_; }

  /// Height of the bubble and its caption at the given widget width (needs the theme).
  int32_t heightFor(int32_t width) const {
    tinygpu::IFont<RGB_T>& font = textFont();
    const int32_t lines = TextBlock<RGB_T>::lineCount(text_, textWidthFor(width), font);
    int32_t h = (lines > 0 ? lines : 1) * lineHeight(font) + 2 * kPadY;
    if (!caption_.empty()) h += kCaptionGap + static_cast<int32_t>(captionFont().getHeight(1));
    return h;
  }

  void draw(tinygpu::ISurface<RGB_T>& target) override {
    const MaterialTheme<RGB_T>& t = this->theme();
    tinygpu::IFont<RGB_T>& font = textFont();
    const int32_t maxText = textWidthFor(this->bounds.w);
    // the bubble is as wide as its longest line
    int32_t widest = 0;
    int32_t lines = 0;
    TextBlock<RGB_T>::forEachLine(text_, maxText, font, [&](const std::string& line) {
      const int32_t w = static_cast<int32_t>(font.measureTextWidth(line.c_str()));
      if (w > widest) widest = w;
      lines++;
    });
    if (lines == 0) lines = 1;
    if (widest > maxText) widest = maxText;  // a word longer than the bubble is cut
    const int32_t bw = widest + 2 * kPadX;
    const int32_t bh = lines * lineHeight(font) + 2 * kPadY;
    const int32_t bx = end() ? this->bounds.x + this->bounds.w - bw : this->bounds.x;
    const int32_t by = this->bounds.y;
    const RGB_T fill = end() ? t.colors.primary : t.colors.surfaceVariant;
    const RGB_T ink = end() ? t.colors.onPrimary : t.colors.onSurfaceVariant;
    const size_t radius = static_cast<size_t>(kRadius < bh / 2 ? kRadius : bh / 2);
    target.fillRoundRect(toPx(bx), toPx(by), toPx(bw), toPx(bh), radius, fill);
    // the corner next to the sender is square: the bubble points to its side
    const int32_t tail = static_cast<int32_t>(radius);
    target.fillRect(toPx(end() ? bx + bw - tail : bx), toPx(by + bh - tail), toPx(tail), toPx(tail), fill);

    target.pushClipRect(toPx(bx), toPx(by), toPx(bw), toPx(bh));
    int32_t y = by + kPadY;
    TextBlock<RGB_T>::forEachLine(text_, maxText, font, [&](const std::string& line) {
      font.drawText(target, static_cast<int16_t>(bx + kPadX), static_cast<int16_t>(y), line.c_str(), ink, fill,
                    false);
      y += lineHeight(font);
    });
    target.popClipRect();

    if (!caption_.empty()) {
      tinygpu::IFont<RGB_T>& small = captionFont();
      const int32_t cw = static_cast<int32_t>(small.measureTextWidth(caption_.c_str()));
      const int32_t cx = end() ? this->bounds.x + this->bounds.w - cw - 2 : this->bounds.x + 2;
      small.drawText(target, static_cast<int16_t>(cx), static_cast<int16_t>(by + bh + kCaptionGap), caption_.c_str(),
                     t.colors.onSurfaceVariant, t.colors.background, false);
    }
  }

 private:
  static constexpr int32_t kPadX = 8;
  static constexpr int32_t kPadY = 5;
  static constexpr int32_t kRadius = 10;
  static constexpr int32_t kCaptionGap = 2;
  static constexpr int32_t kLineGap = 2;

  bool end() const { return side_ == BubbleSide::kEnd; }
  tinygpu::IFont<RGB_T>& textFont() const { return *fontForTypographyRole(TypographyRole::kBody, this->theme()); }
  tinygpu::IFont<RGB_T>& captionFont() const { return *fontForTypographyRole(TypographyRole::kLabel, this->theme()); }
  static int32_t lineHeight(tinygpu::IFont<RGB_T>& font) { return static_cast<int32_t>(font.getHeight(1)) + kLineGap; }
  int32_t textWidthFor(int32_t width) const {
    const int32_t w = width * maxPercent_ / 100 - 2 * kPadX;
    return w > 8 ? w : 8;
  }

  std::string text_;
  std::string caption_;
  BubbleSide side_ = BubbleSide::kStart;
  int32_t maxPercent_ = 75;
};

/**
 * @brief Bubbles stacked from the bottom (the newest at the bottom edge), e.g.
 * a conversation; scrolled with the finger (drag or swipe) and cut at the
 * edges of the view.
 *
 *   BubbleView<RGB565> chat(Bounds(0, 40, 240, 180));
 *   chat.add("Lunch at 12?", BubbleSide::kStart);
 *   chat.add("Yes", BubbleSide::kEnd);
 *   chat.setCaption(1, "Delivered");
 *   page.addChild(chat);
 *
 * A new bubble scrolls the view to the bottom (unless setFollowNew(false)).
 */
template <typename RGB_T = TINYMD_DEFAULT_RGB_T>
class BubbleView : public Widget<RGB_T> {
 public:
  BubbleView() = default;
  explicit BubbleView(Bounds bounds) { this->bounds = bounds; }

  /// Adds a bubble at the bottom; returns its index.
  size_t add(const char* text, BubbleSide side) {
    bubbles_.emplace_back(text, side);
    if (follow_) scroll_ = 0;
    return bubbles_.size() - 1;
  }
  /// The caption under a bubble (e.g. the delivery state of a message)
  void setCaption(size_t index, const char* caption) {
    if (index < bubbles_.size()) bubbles_[index].setCaption(caption);
  }
  /// Removes all bubbles
  void clear() {
    bubbles_.clear();
    scroll_ = 0;
  }
  size_t size() const { return bubbles_.size(); }
  Bubble<RGB_T>& at(size_t index) { return bubbles_[index]; }

  /// Pixels the view is scrolled up from the newest bubble (0: the bottom)
  int32_t scrollOffset() const { return scroll_; }
  void scrollToBottom() { scroll_ = 0; }
  /// Scrolls by dy pixels (positive: towards the older bubbles), within the content
  void scrollBy(int32_t dy) {
    scroll_ += dy;
    const int32_t most = contentHeight() - this->bounds.h;
    if (scroll_ > most) scroll_ = most;
    if (scroll_ < 0) scroll_ = 0;
  }
  /// true (default): a new bubble scrolls the view to the bottom
  void setFollowNew(bool follow) { follow_ = follow; }

  /// Height of all bubbles with their gaps (needs the theme).
  int32_t contentHeight() const {
    int32_t h = kGap;
    for (auto& b : bubbles_) h += themed(b).heightFor(this->bounds.w - 2 * kMargin) + kGap;
    return h;
  }

  void draw(tinygpu::ISurface<RGB_T>& target) override {
    const MaterialTheme<RGB_T>& t = this->theme();
    target.fillRect(toPx(this->bounds.x), toPx(this->bounds.y), toPx(this->bounds.w), toPx(this->bounds.h),
                    t.colors.background);
    target.pushClipRect(toPx(this->bounds.x), toPx(this->bounds.y), toPx(this->bounds.w), toPx(this->bounds.h));
    const int32_t w = this->bounds.w - 2 * kMargin;
    int32_t bottom = this->bounds.y + this->bounds.h - kGap + scroll_;
    for (size_t i = bubbles_.size(); i-- > 0;) {
      Bubble<RGB_T>& b = themed(bubbles_[i]);
      const int32_t h = b.heightFor(w);
      const int32_t top = bottom - h;
      if (top >= this->bounds.y + this->bounds.h) {  // below the view (scrolled up): not drawn
        bottom = top - kGap;
        continue;
      }
      if (bottom <= this->bounds.y) break;  // above the view: the older ones are too
      b.bounds = Bounds(this->bounds.x + kMargin, top, w, h);
      b.draw(target);
      bottom = top - kGap;
    }
    target.popClipRect();
  }

  bool onGesture(const tinygpu::GestureEvent& event) override {
    using tinygpu::GestureType;
    switch (event.type) {
      case GestureType::kScroll:
      case GestureType::kDrag:
      case GestureType::kPan:
        scrollBy(event.stepDeltaY);  // the finger moves down: older bubbles come into view
        return true;
      case GestureType::kSwipeDown:
        scrollBy(this->bounds.h / 2);
        return true;
      case GestureType::kSwipeUp:
        scrollBy(-this->bounds.h / 2);
        return true;
      default:
        return false;
    }
  }

  /// Drags inside the view scroll it (see Widget::isDraggable())
  bool isDraggable() const override { return true; }

 private:
  static constexpr int32_t kGap = 6;
  static constexpr int32_t kMargin = 6;

  // the bubbles draw with the view's theme
  Bubble<RGB_T>& themed(const Bubble<RGB_T>& b) const {
    Bubble<RGB_T>& m = const_cast<Bubble<RGB_T>&>(b);
    m.setTheme(this->theme());
    return m;
  }

  std::vector<Bubble<RGB_T>> bubbles_;
  int32_t scroll_ = 0;
  bool follow_ = true;
};

}  // namespace tinymd
