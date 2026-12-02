#pragma once
#include <stdio.h>
#include <stdlib.h>

#include <functional>
#include <string>

#include "TinyGPU/Color/RGB565.h"
#include "TinyGPU/Color/RGB666.h"
#include "TinyGPU/Color/RGB888.h"
#include "TinyMaterialDesign/Core/Widget.h"
#include "TinyMaterialDesign/Theme/MaterialTheme.h"

namespace tinymd {

/**
 * @brief Entry field for a time of day (24 hours), used with TimeKeypad.
 *
 * It takes digits and a colon: "7:30", "07:30", "7" (7:00). The colon may
 * be left out: a digit that cannot continue the hour starts the minutes
 * ("730" -> "7:30", "0730" -> "07:30"). Only characters that can still give
 * a valid time are accepted (see accepts()), so the keypad can disable the
 * others; isComplete() tells whether the entry is a time (Done).
 *
 *   TimeField<RGB565> time(Bounds(12, 60, 140, 58), "Time", "e.g. 7:30");
 *   TimeKeypad<RGB565> keypad(Bounds(0, 180, 240, 140));
 *   keypad.setTarget(time);
 *   time.onFocus = [&]() { keypad.visible = true; };
 *   time.onSubmit = [&]() { int h, m; if (time.time(h, m)) ... };
 *   screen.addWidget(time);
 *   screen.addFixedWidget(keypad);
 */
template <typename RGB_T = TINYMD_DEFAULT_RGB_T>
class TimeField : public Widget<RGB_T> {
 public:
  TimeField() = default;
  TimeField(Bounds bounds, const char* label, const char* placeholder = "")
      : label_(label != nullptr ? label : ""), placeholder_(placeholder != nullptr ? placeholder : "") {
    this->bounds = bounds;
  }

  /// Called when the field is tapped (e.g. to show the keypad).
  std::function<void()> onFocus;
  /// Called by the Done key of the keypad.
  std::function<void()> onSubmit;
  /// Called after every change of the digits.
  std::function<void(const std::string&)> onChange;

  /// True if the character (a digit or ':') can follow the entry.
  bool accepts(char c) const { return !next(c).empty(); }

  /// Adds a digit or ':' (ignored if it cannot give a valid time).
  void insertDigit(char c) {
    const std::string n = next(c);
    if (n.empty()) return;
    digits_ = n;
    changed();
  }

  /// True if the entry is a valid time ("7", "07:30"), false while it is
  /// empty or incomplete ("7:", "7:3").
  bool isComplete() const {
    int h = 0, m = 0;
    return time(h, m);
  }
  void backspace() {
    if (digits_.empty()) return;
    digits_.pop_back();
    changed();
  }
  void clear() {
    digits_.clear();
    changed();
  }
  bool empty() const { return digits_.empty(); }

  /// Sets the time (shown as HH:MM).
  /// Changes the label above the field ("" or nullptr: none).
  void setLabel(const char* label) { label_ = label != nullptr ? label : ""; }

  void setTime(int hour, int minute) {
    char buf[8];
    snprintf(buf, sizeof(buf), "%02d:%02d", ((hour % 24) + 24) % 24, ((minute % 60) + 60) % 60);
    digits_ = buf;
    changed();
  }

  /// The entered time: hours only ("7") or hours and two minute digits
  /// ("7:30"). False if nothing, or no complete time was entered.
  bool time(int& hour, int& minute) const {
    const size_t colon = digits_.find(':');
    const std::string hours = digits_.substr(0, colon);
    const std::string minutes = colon == std::string::npos ? "" : digits_.substr(colon + 1);
    if (hours.empty() || (colon != std::string::npos && minutes.size() != 2)) return false;
    const int h = atoi(hours.c_str());
    const int m = minutes.empty() ? 0 : atoi(minutes.c_str());
    if (h > 23 || m > 59) return false;
    hour = h;
    minute = m;
    return true;
  }

  /// The entry as shown ("7:30"), "" if empty.
  std::string text() const { return digits_; }

  /// The time as "HH:MM", "" if empty or not valid.
  std::string normalized() const {
    int h = 0, m = 0;
    if (!time(h, m)) return "";
    char buf[8];
    snprintf(buf, sizeof(buf), "%02d:%02d", h, m);
    return buf;
  }

  /// Colors of the time and of the placeholder (default: the theme).
  void setColors(RGB_T text, RGB_T placeholder) {
    textColor_ = text;
    placeholderColor_ = placeholder;
    hasColors_ = true;
  }

  bool focused() const { return focused_; }
  void focus() { focused_ = true; }
  void blur() { focused_ = false; }

  void draw(tinygpu::ISurface<RGB_T>& target) override {
    const MaterialTheme<RGB_T>& t = this->theme();
    tinygpu::IFont<RGB_T>& small = *t.typography.label;
    tinygpu::IFont<RGB_T>& font = *t.typography.body;
    const int32_t labelH = label_.empty() ? 0 : 14;
    const RGB_T accent = focused_ ? t.colors.primary : t.colors.onSurfaceVariant;
    if (labelH > 0) {
      small.drawText(target, static_cast<int16_t>(this->bounds.x), static_cast<int16_t>(this->bounds.y),
                     label_.c_str(), accent, t.colors.surface, false);
    }
    const Bounds box(this->bounds.x, this->bounds.y + labelH, this->bounds.w, this->bounds.h - labelH);
    const size_t radius = toPx(t.shape.small);
    target.fillRoundRect(toPx(box.x), toPx(box.y), toPx(box.w), toPx(box.h), radius, t.colors.surface);
    target.drawRoundRect(toPx(box.x), toPx(box.y), toPx(box.w), toPx(box.h), radius,
                         focused_ ? t.colors.primary : t.colors.outline);
    const bool hint = digits_.empty();
    const std::string shown = hint ? placeholder_ : text();
    const RGB_T color = hint ? (hasColors_ ? placeholderColor_ : t.colors.onSurfaceVariant)
                             : (hasColors_ ? textColor_ : t.colors.onSurface);
    const int32_t lineH = static_cast<int32_t>(font.getHeight(1));
    const int32_t ty = box.centerY() - lineH / 2;
    font.drawText(target, static_cast<int16_t>(box.x + 8), static_cast<int16_t>(ty), shown.c_str(), color,
                  t.colors.surface, false);
    if (focused_) {
      const int32_t cx = box.x + 9 + (hint ? 0 : static_cast<int32_t>(font.measureTextWidth(shown.c_str())));
      target.drawLine(toPx(cx), toPx(ty), toPx(cx), toPx(ty + lineH), t.colors.primary);
    }
  }

  bool onGesture(const tinygpu::GestureEvent& event) override {
    if (!isTapGesture(event.type)) return false;
    focused_ = true;
    if (onFocus) onFocus();
    return true;
  }

 private:
  std::string label_, placeholder_, digits_;
  bool focused_ = false;
  bool hasColors_ = false;
  RGB_T textColor_, placeholderColor_;

  void changed() {
    if (onChange) onChange(digits_);
  }

  /// The entry after adding c, or "" if c does not fit: hours (1-2 digits,
  /// at most 23), an optional ':' and minutes (2 digits, at most 59). A digit
  /// that cannot continue the hours starts the minutes (the ':' is added).
  std::string next(char c) const {
    const size_t colon = digits_.find(':');
    const std::string hours = digits_.substr(0, colon);
    if (c == ':') {
      return (colon == std::string::npos && !hours.empty()) ? digits_ + ":" : "";
    }
    if (c < '0' || c > '9') return "";
    if (colon != std::string::npos) {
      const std::string minutes = digits_.substr(colon + 1);
      if (minutes.size() >= 2 || (minutes.empty() && c > '5')) return "";
      return digits_ + c;
    }
    if (hours.size() < 2 && atoi((hours + c).c_str()) <= 23) return digits_ + c;  // more of the hours
    if (!hours.empty() && c <= '5') return digits_ + ":" + c;                    // the minutes
    return "";
  }
};

/**
 * @brief Keypad for a TimeField: 1-9, ':', 0 and backspace in a 3 x 4 grid,
 * and Done over the full width below (optional: setDoneVisible()). Keys that would not give a valid time
 * are disabled (drawn faded and ignored); Done only when the entry is a time
 * or empty. It takes all touches inside its bounds. Hidden at first.
 */
template <typename RGB_T = TINYMD_DEFAULT_RGB_T>
class TimeKeypad : public Widget<RGB_T> {
 public:
  /// Index of a key: 0 = "1" .. 8 = "9", kColon, kZero, kBackspace, kDone.
  static constexpr int kColon = 9;
  static constexpr int kZero = 10;
  static constexpr int kBackspace = 11;
  static constexpr int kDone = 12;
  static constexpr int kKeyCount = 13;

  TimeKeypad() { this->visible = false; }
  explicit TimeKeypad(Bounds bounds) {
    this->bounds = bounds;
    this->visible = false;
  }

  /// The field the keys go to.
  void setTarget(TimeField<RGB_T>& field) { target_ = &field; }
  void hide() { this->visible = false; }

  /// Shows the Done row (default). Without it the grid fills the keypad (e.g.
  /// when the app confirms elsewhere, like a check mark in its app bar).
  void setDoneVisible(bool visible) { doneVisible_ = visible; }
  bool isDoneVisible() const { return doneVisible_; }

  /// True if the key can be used now.
  bool keyEnabled(int key) const {
    if (target_ == nullptr) return false;
    if (key == kBackspace) return !target_->empty();
    if (key == kDone) return doneVisible_ && (target_->empty() || target_->isComplete());
    return target_->accepts(charOf(key));
  }

  /// The bounds of a key (Done: the row below the grid).
  Bounds keyBounds(int key) const {
    const int32_t gap = 4;
    const int32_t rows = doneVisible_ ? 5 : 4;
    const int32_t w = (this->bounds.w - 4 * gap) / 3, h = (this->bounds.h - (rows + 1) * gap) / rows;
    if (key == kDone && !doneVisible_) return Bounds();
    if (key == kDone) return Bounds(this->bounds.x + gap, this->bounds.y + gap + 4 * (h + gap), this->bounds.w - 2 * gap, h);
    return Bounds(this->bounds.x + gap + (key % 3) * (w + gap), this->bounds.y + gap + (key / 3) * (h + gap), w, h);
  }

  void draw(tinygpu::ISurface<RGB_T>& target) override {
    const MaterialTheme<RGB_T>& t = this->theme();
    target.fillRect(toPx(this->bounds.x), toPx(this->bounds.y), toPx(this->bounds.w), toPx(this->bounds.h),
                    t.colors.surfaceVariant);
    tinygpu::IFont<RGB_T>& font = *t.typography.title;
    const int32_t lineH = static_cast<int32_t>(font.getHeight(1));
    for (int i = 0; i < kKeyCount; ++i) {
      if (i == kDone && !doneVisible_) continue;
      const Bounds k = keyBounds(i);
      const bool on = keyEnabled(i);
      const RGB_T bg = i == kDone ? (on ? t.colors.primary : t.colors.surface) : t.colors.surface;
      RGB_T fg = i == kDone ? t.colors.onPrimary : t.colors.onSurface;
      if (!on) fg = blend(t.colors.onSurface, bg, 0.75f);
      target.fillRoundRect(toPx(k.x), toPx(k.y), toPx(k.w), toPx(k.h), toPx(t.shape.medium), bg);
      const char* label = labelOf(i);
      font.drawText(target, static_cast<int16_t>(k.centerX() - static_cast<int32_t>(font.measureTextWidth(label)) / 2),
                    static_cast<int16_t>(k.centerY() - lineH / 2), label, fg, bg, false);
    }
  }

  bool onGesture(const tinygpu::GestureEvent& event) override {
    // quick taps arrive as double taps: each is a key press
    if (!isTapGesture(event.type)) return true;
    for (int i = 0; i < kKeyCount; ++i) {
      if (!keyBounds(i).contains(event.point.x, event.point.y)) continue;
      press(i);
      return true;
    }
    return true;
  }

  /// Presses a key (as a tap on it); disabled keys do nothing.
  void press(int key) {
    if (target_ == nullptr || !keyEnabled(key)) return;
    if (key == kBackspace) {
      target_->backspace();
    } else if (key == kDone) {
      if (target_->onSubmit) target_->onSubmit();
    } else {
      target_->insertDigit(charOf(key));
    }
  }

 private:
  TimeField<RGB_T>* target_ = nullptr;
  bool doneVisible_ = true;

  static char charOf(int key) { return key == kZero ? '0' : key == kColon ? ':' : static_cast<char>('1' + key); }
  static const char* labelOf(int key) {
    static const char* labels[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", ":", "0", "<-", "Done"};
    return labels[key];
  }
};

}  // namespace tinymd
