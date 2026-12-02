#pragma once
#include <functional>
#include <string>

#include "TinyGPU/Color/RGB565.h"
#include "TinyGPU/Color/RGB666.h"
#include "TinyGPU/Color/RGB888.h"
#include "TinyMaterialDesign/Core/TextInputTarget.h"
#include "TinyMaterialDesign/Core/Widget.h"

namespace tinymd {

/**
 * @brief Single-line text input box.
 *
 * TextField only holds and displays text and focus state - it has no idea
 * how to turn touches into characters. Pair it with a Keyboard (Keyboard.h):
 *
 *   Keyboard<RGB565> keyboard(Bounds(0, 420, 340, 190));
 *   TextField<RGB565> nameField(Bounds(16, 88, 220, 48), "Name");
 *   keyboard.manage(nameField);   // wires nameField's focus to this keyboard
 *   screen.addWidget(nameField);
 *   screen.addWidget(keyboard);   // add last so it draws on top when shown
 *
 * insertChar()/backspace()/handleEnter() (TextInputTarget, see Core/
 * TextInputTarget.h) are what let a Keyboard - or any other input source -
 * drive a focused field without TextField needing to know about it. Enter
 * submits (see TextArea.h for the multi-line counterpart, where Enter
 * inserts a newline instead).
 *
 * Bounds is split internally into a small label strip (top) and the input
 * box itself (the rest) - both are part of this widget's own bounds, so a
 * tap anywhere in either area focuses the field.
 *
 * Known limitation: text longer than the box is drawn past its right edge
 * rather than scrolling/clipping - TinyGPU's fonts have no sub-rect clip,
 * only surface-edge clipping. Fine for short inputs (names, search terms,
 * ...); not meant for long free-form text.
 */
template <typename RGB_T = TINYMD_DEFAULT_RGB_T>
class TextField : public Widget<RGB_T>, public TextInputTarget {
 public:
  TextField() = default;
  TextField(Bounds bounds, const char* label = nullptr, const char* placeholder = nullptr) {
    this->bounds = bounds;
    if (label != nullptr) {
      label_ = label;
      hasLabel_ = true;
    }
    if (placeholder != nullptr) placeholder_ = placeholder;
  }

  /// Changes the label above the field (nullptr: none).
  void setLabel(const char* label) {
    hasLabel_ = label != nullptr;
    label_ = label != nullptr ? label : "";
  }

  /// Fired when the field becomes focused (by tap, or by any other code
  /// calling focus()) - a Keyboard's manage() wires this to attach itself.
  std::function<void()> onFocus;
  /// Fired after every character insertion/deletion.
  std::function<void(const std::string&)> onChange;
  /// Fired when a Keyboard's Enter/Done key (or submit()) is pressed.
  std::function<void()> onSubmit;
  /// Fired when the field loses the focus (blur(), submit(), or the
  /// Keyboard switched to another field): editing has ended.
  std::function<void()> onBlur;

  /// kNumber: only digits (and . - + :) are accepted and a Keyboard shows
  /// its numeric keypad.
  void setInputType(InputType type) { inputType_ = type; }
  InputType inputType() const override { return inputType_; }

  /// Shows the field in the error color with `text` as supporting text below
  /// the box (it needs 14 px of the bounds); nullptr or "" clears the error.
  void setError(const char* text) { error_ = text != nullptr ? text : ""; }
  bool hasError() const { return !error_.empty(); }
  const std::string& errorText() const { return error_; }

  /// Checks the text after each change: if `valid` returns false the field
  /// shows `errorText` (see setError()).
  void setValidator(std::function<bool(const std::string&)> valid, const char* errorText) {
    validator_ = std::move(valid);
    validatorError_ = errorText != nullptr ? errorText : "";
    validate();
  }
  /// True if there is no validator or it accepts the text.
  bool isValid() const { return !validator_ || validator_(text_); }

  /// Shows a '*' for each character (e.g. for a password); text() still
  /// returns the real text.
  void setPasswordMode(bool password) { password_ = password; }

  /// Colours of the entered text and of the placeholder (default: the theme's
  /// onSurface and onSurfaceVariant). Use grey for the placeholder and black
  /// for the text when the theme's colours are too close.
  void setColors(RGB_T text, RGB_T placeholder) {
    textColor_ = text;
    placeholderColor_ = placeholder;
    hasColors_ = true;
  }
  bool passwordMode() const { return password_; }

  /// The field is directly on a page: the label above the box (and the error
  /// text below it) are drawn on the theme's background color instead of the
  /// surface color.
  void setOnBackground(bool onBackground) { onBackground_ = onBackground; }

  const std::string& text() const { return text_; }
  void setText(const char* text) {
    text_ = text != nullptr ? text : "";
    validate();
    if (onChange) onChange(text_);
  }
  /// 0 (the default) means unlimited.
  void setMaxLength(size_t maxLength) { maxLength_ = maxLength; }

  bool focused() const { return focused_; }
  void focus() {
    focused_ = true;
    if (onFocus) onFocus();
  }
  void blur() override {
    const bool was = focused_;
    focused_ = false;
    if (was && onBlur) onBlur();
  }

  /// Appends one character - called by whatever is driving text entry
  /// (typically a Keyboard key tap).
  void insertChar(char c) override {
    if (maxLength_ != 0 && text_.size() >= maxLength_) return;
    if (inputType_ == InputType::kNumber && !((c >= '0' && c <= '9') || c == '.' || c == '-' || c == '+' || c == ':')) {
      return;
    }
    text_.push_back(c);
    validate();
    if (onChange) onChange(text_);
  }
  void backspace() override {
    if (text_.empty()) return;
    text_.pop_back();
    validate();
    if (onChange) onChange(text_);
  }
  /// Loses focus and fires onSubmit - called directly, or via a Keyboard's
  /// Enter/Done key through handleEnter().
  void submit() {
    const bool was = focused_;
    focused_ = false;
    if (onSubmit) onSubmit();
    if (was && onBlur) onBlur();
  }

  /// TextInputTarget: single-line semantics - Enter submits and tells the
  /// Keyboard to hide itself.
  bool handleEnter() override {
    submit();
    return true;
  }

  void draw(tinygpu::ISurface<RGB_T>& target) override {
    const int32_t labelHeight = hasLabel_ ? 14 : 0;
    const int32_t errorHeight = error_.empty() ? 0 : 14;
    const Bounds box(this->bounds.x, this->bounds.y + labelHeight, this->bounds.w,
                     this->bounds.h - labelHeight - errorHeight);
    const RGB_T outside = onBackground_ ? this->theme().colors.background : this->theme().colors.surface;
    const bool error = !error_.empty();

    if (hasLabel_) {
      RGB_T labelColor = error      ? this->theme().colors.error
                         : focused_ ? this->theme().colors.primary
                                    : this->theme().colors.onSurfaceVariant;
      if (!this->enabled) labelColor = blend(labelColor, this->theme().colors.surface, 0.5f);
      this->theme().typography.label->drawText(target, static_cast<int16_t>(this->bounds.x),
                                       static_cast<int16_t>(this->bounds.y), label_.c_str(),
                                       labelColor, outside, false);
    }
    if (error) {
      this->theme().typography.label->drawText(target, static_cast<int16_t>(this->bounds.x + 4),
                                       static_cast<int16_t>(box.bottom() + 3), error_.c_str(),
                                       this->theme().colors.error, outside, false);
    }

    RGB_T borderColor = error      ? this->theme().colors.error
                        : focused_ ? this->theme().colors.primary
                                   : this->theme().colors.outline;
    if (!this->enabled) borderColor = blend(borderColor, this->theme().colors.surface, 0.5f);
    const size_t radius = toPx(this->theme().shape.small);
    target.fillRoundRect(toPx(box.x), toPx(box.y), toPx(box.w), toPx(box.h), radius,
                         this->theme().colors.surface);
    target.drawRoundRect(toPx(box.x), toPx(box.y), toPx(box.w), toPx(box.h), radius, borderColor);

    const int32_t pad = 8;
    const int32_t textX = box.x + pad;
    const int32_t textY = box.centerY() - static_cast<int32_t>(this->theme().typography.body->getHeight(1)) / 2;

    if (text_.empty() && !focused_) {
      if (!placeholder_.empty()) {
        this->theme().typography.body->drawText(target, static_cast<int16_t>(textX),
                                        static_cast<int16_t>(textY), placeholder_.c_str(),
                                        hasColors_ ? placeholderColor_ : this->theme().colors.onSurfaceVariant,
                                        this->theme().colors.surface, false);
      }
      return;
    }

    const std::string shown = password_ ? std::string(text_.size(), '*') : text_;
    this->theme().typography.body->drawText(target, static_cast<int16_t>(textX),
                                    static_cast<int16_t>(textY), shown.c_str(),
                                    hasColors_ ? textColor_ : this->theme().colors.onSurface,
                                    this->theme().colors.surface, false);

    if (focused_ && cursorVisible_) {
      const size_t textWidth = this->theme().typography.body->measureTextWidth(shown.c_str());
      const int32_t cursorX = textX + static_cast<int32_t>(textWidth) + 1;
      target.drawLine(toPx(cursorX), toPx(box.y + 6), toPx(cursorX), toPx(box.bottom() - 6),
                      this->theme().colors.primary);
    }
  }

  bool onGesture(const tinygpu::GestureEvent& event) override {
    if (!isTapGesture(event.type)) return false;
    focus();
    return true;
  }

  bool update(uint32_t nowMs) override {
    const bool wasVisible = cursorVisible_;
    if (!focused_) {
      cursorVisible_ = false;
      return wasVisible != cursorVisible_;
    }
    if (nowMs - lastBlinkMs_ >= kBlinkIntervalMs) {
      cursorVisible_ = !cursorVisible_;
      lastBlinkMs_ = nowMs;
    }
    return wasVisible != cursorVisible_;
  }

 private:
  static constexpr uint32_t kBlinkIntervalMs = 500;

  std::string text_;
  std::string label_;
  std::string placeholder_;
  std::string error_;
  std::string validatorError_;
  std::function<bool(const std::string&)> validator_;
  InputType inputType_ = InputType::kText;
  bool onBackground_ = false;
  bool password_ = false;
  bool hasLabel_ = false;
  bool hasColors_ = false;
  RGB_T textColor_{};
  RGB_T placeholderColor_{};

  void validate() {
    if (validator_) error_ = validator_(text_) ? "" : validatorError_;
  }
  size_t maxLength_ = 0;
  bool focused_ = false;
  bool cursorVisible_ = true;
  uint32_t lastBlinkMs_ = 0;
};

using TextFieldRGB565 = TextField<tinygpu::RGB565>;
using TextFieldRGB666 = TextField<tinygpu::RGB666>;
using TextFieldRGB888 = TextField<tinygpu::RGB888>;

}  // namespace tinymd
