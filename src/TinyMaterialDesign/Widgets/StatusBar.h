#pragma once
#include <stdio.h>
#include <time.h>

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

#include "TinyGPU/Color/RGB565.h"
#include "TinyGPU/Color/RGB666.h"
#include "TinyGPU/Color/RGB888.h"
#include "TinyMaterialDesign/Core/Widget.h"
#include "TinyMaterialDesign/Draw/Icons.h"
#include "TinyMaterialDesign/Widgets/IconButton.h"

namespace tinymd {

/**
 * @brief One entry of a StatusBar: an icon, a piece of text, or both.
 *
 * Subclass this for anything the stock items below don't cover: implement
 * measureWidth() and draw(), and call markChanged() whenever the item's
 * look changes so the StatusBar (and with it the Screen) knows to redraw.
 * Items are not owned by the StatusBar - same non-owning style as every
 * other widget reference in this library.
 */
template <typename RGB_T = TINYMD_DEFAULT_RGB_T>
class StatusBarItem {
 public:
  virtual ~StatusBarItem() = default;

  bool visible() const { return visible_; }
  void setVisible(bool visible) {
    if (visible_ != visible) {
      visible_ = visible;
      markChanged();
    }
  }

  /// Pixel width this item needs inside a bar whose content is `height`
  /// pixels tall.
  virtual int32_t measureWidth(const MaterialTheme<RGB_T>& theme, int32_t height) const = 0;

  /// Draws the item into `r` (already sized by measureWidth()). `fg`/`bg`
  /// are the bar's foreground/background colors.
  virtual void draw(tinygpu::ISurface<RGB_T>& target, const Bounds& r,
                    const MaterialTheme<RGB_T>& theme, RGB_T fg, RGB_T bg) = 0;

  /// Per-frame hook (e.g. the clock polls the time here). Returns true if
  /// anything changed since the previous call. Overrides should call the
  /// base version and OR its result in.
  virtual bool update(uint32_t nowMs) {
    (void)nowMs;
    const bool changed = changed_;
    changed_ = false;
    return changed;
  }

 protected:
  void markChanged() { changed_ = true; }

  /// Font used for text items: an explicit override or the theme's body font.
  static tinygpu::IFont<RGB_T>& fontFor(const MaterialTheme<RGB_T>& theme,
                                        tinygpu::IFont<RGB_T>* override) {
    return override != nullptr ? *override : *theme.typography.body;
  }

  static void drawTextCentered(tinygpu::ISurface<RGB_T>& target, tinygpu::IFont<RGB_T>& font,
                               int32_t x, const Bounds& r, const char* text, RGB_T fg, RGB_T bg) {
    const int32_t y = r.centerY() - static_cast<int32_t>(font.getHeight(1)) / 2;
    font.drawText(target, static_cast<int16_t>(x), static_cast<int16_t>(y), text, fg, bg, false);
  }

 private:
  bool visible_ = true;
  bool changed_ = true;
};

/**
 * @brief A status bar item made of an optional icon and optional text
 * (e.g. an alarm glyph, "3 new", "21C"). The icon is any IconPainter
 * (Draw/Icons.h functions or your own).
 */
template <typename RGB_T = TINYMD_DEFAULT_RGB_T>
class StatusIconItem : public StatusBarItem<RGB_T> {
 public:
  StatusIconItem() = default;
  explicit StatusIconItem(IconPainter<RGB_T> icon, const char* text = nullptr) : icon_(icon) {
    if (text != nullptr) text_ = text;
  }
  explicit StatusIconItem(const char* text) : StatusIconItem(nullptr, text) {}

  void setIcon(IconPainter<RGB_T> icon) {
    icon_ = icon;
    this->markChanged();
  }
  void setText(const char* text) {
    const char* t = text != nullptr ? text : "";
    if (text_ != t) {
      text_ = t;
      this->markChanged();
    }
  }
  const std::string& text() const { return text_; }

  /// Draws this item in `color` instead of the bar's foreground (e.g. a
  /// red warning). clearColor() goes back to the bar's color.
  void setColor(RGB_T color) {
    hasColor_ = true;
    color_ = color;
    this->markChanged();
  }
  void clearColor() {
    hasColor_ = false;
    this->markChanged();
  }

  /// Overrides the font for the text (default: theme body font).
  void setFont(tinygpu::IFont<RGB_T>* font) {
    font_ = font;
    this->markChanged();
  }

  int32_t measureWidth(const MaterialTheme<RGB_T>& theme, int32_t height) const override {
    int32_t w = icon_ != nullptr ? height : 0;
    if (!text_.empty()) {
      if (w > 0) w += kIconTextGap;
      w += static_cast<int32_t>(
          this->fontFor(theme, font_).measureTextWidth(text_.c_str()));
    }
    return w;
  }

  void draw(tinygpu::ISurface<RGB_T>& target, const Bounds& r, const MaterialTheme<RGB_T>& theme,
            RGB_T fg, RGB_T bg) override {
    const RGB_T color = hasColor_ ? color_ : fg;
    int32_t x = r.x;
    if (icon_ != nullptr) {
      icon_(target, Bounds(x, r.y, r.h, r.h), color, 1);
      x += r.h + kIconTextGap;
    }
    if (!text_.empty()) {
      this->drawTextCentered(target, this->fontFor(theme, font_), x, r, text_.c_str(), color, bg);
    }
  }

 protected:
  static constexpr int32_t kIconTextGap = 3;
  IconPainter<RGB_T> icon_ = nullptr;
  std::string text_;
  tinygpu::IFont<RGB_T>* font_ = nullptr;
  bool hasColor_ = false;
  RGB_T color_;
};

/**
 * @brief Date/time text, formatted with strftime().
 *
 * Polls its time source about once a second and only reports a change
 * when the formatted text actually differs - so a "%H:%M" clock costs
 * one redraw a minute. While the time source reports a time before 2001
 * (e.g. an ESP32 whose SNTP sync hasn't happened yet) the time is not
 * valid and nothing is shown - the clock takes no space in the bar until
 * a valid time arrives. setPlaceholder() shows a text (e.g. "--:--")
 * instead.
 */
template <typename RGB_T = TINYMD_DEFAULT_RGB_T>
class StatusClock : public StatusIconItem<RGB_T> {
 public:
  StatusClock() = default;

  /// strftime() format, e.g. "%H:%M" (default "%H:%M %a %d %b") or
  /// "%I:%M %p". The result is cut at 47 characters.
  void setFormat(const char* format) {
    format_ = format != nullptr ? format : "";
    refresh();
  }
  const std::string& format() const { return format_; }

  /// Where the time comes from (default: time(nullptr)). Use it for an
  /// RTC module, a GPS fix, or a simulated time on the desktop.
  void setTimeSource(std::function<time_t()> source) {
    source_ = source;
    refresh();
  }

  /// Shown while the time is not valid (default: nothing).
  void setPlaceholder(const char* text) {
    placeholder_ = text != nullptr ? text : "";
    refresh();
  }

  /// Re-reads the time right away instead of waiting for the next poll.
  void refresh() {
    const time_t now = source_ ? source_() : time(nullptr);
    if (now < kMinValidTime) {
      this->setText(placeholder_.c_str());
      return;
    }
    struct tm parts;
#if defined(_WIN32)
    localtime_s(&parts, &now);
#else
    localtime_r(&now, &parts);
#endif
    char buffer[48];
    const size_t n = strftime(buffer, sizeof(buffer), format_.c_str(), &parts);
    buffer[n] = '\0';
    this->setText(buffer);
  }

  bool update(uint32_t nowMs) override {
    if (!polled_ || nowMs - lastPollMs_ >= kPollIntervalMs) {
      polled_ = true;
      lastPollMs_ = nowMs;
      refresh();
    }
    return StatusIconItem<RGB_T>::update(nowMs);
  }

 private:
  static constexpr uint32_t kPollIntervalMs = 1000;
  static constexpr time_t kMinValidTime = 978307200;  // 2001-01-01
  std::string format_ = "%H:%M %a %d %b";
  std::string placeholder_;
  std::function<time_t()> source_;
  uint32_t lastPollMs_ = 0;
  bool polled_ = false;
};

/**
 * @brief Battery indicator: an upright battery glyph filled to the
 * current level, with an optional bolt while charging and an optional
 * "85%" label. At or below the low threshold (default 15%) and not
 * charging, the fill switches to the theme's error color.
 */
template <typename RGB_T = TINYMD_DEFAULT_RGB_T>
class StatusBattery : public StatusBarItem<RGB_T> {
 public:
  /// Charge level 0-100.
  void setLevel(int percent) {
    percent = std::max(0, std::min(100, percent));
    if (level_ != percent) {
      level_ = percent;
      this->markChanged();
    }
  }
  int level() const { return level_; }

  void setCharging(bool charging) {
    if (charging_ != charging) {
      charging_ = charging;
      this->markChanged();
    }
  }
  bool isCharging() const { return charging_; }

  /// Shows the level as text left of the glyph (default off).
  void setShowPercent(bool show) {
    if (showPercent_ != show) {
      showPercent_ = show;
      this->markChanged();
    }
  }

  void setLowThreshold(int percent) {
    lowThreshold_ = percent;
    this->markChanged();
  }

  int32_t measureWidth(const MaterialTheme<RGB_T>& theme, int32_t height) const override {
    int32_t w = glyphWidth(height);
    if (showPercent_) {
      char text[8];
      formatPercent(text, sizeof(text));
      w += kGap + static_cast<int32_t>(theme.typography.body->measureTextWidth(text));
    }
    return w;
  }

  void draw(tinygpu::ISurface<RGB_T>& target, const Bounds& r, const MaterialTheme<RGB_T>& theme,
            RGB_T fg, RGB_T bg) override {
    int32_t x = r.x;
    if (showPercent_) {
      char text[8];
      formatPercent(text, sizeof(text));
      tinygpu::IFont<RGB_T>& font = *theme.typography.body;
      this->drawTextCentered(target, font, x, r, text, fg, bg);
      x += static_cast<int32_t>(font.measureTextWidth(text)) + kGap;
    }
    const bool low = !charging_ && level_ <= lowThreshold_;
    const RGB_T fill = low ? theme.colors.error : fg;
    const RGB_T empty = bg;
    drawBattery(target, Bounds(x, r.y, glyphWidth(r.h), r.h), level_, fg, fill, empty, charging_);
  }

 private:
  static constexpr int32_t kGap = 3;
  int level_ = 100;
  int lowThreshold_ = 15;
  bool charging_ = false;
  bool showPercent_ = false;

  static int32_t glyphWidth(int32_t height) { return std::max<int32_t>(5, height * 55 / 100); }
  void formatPercent(char* buffer, size_t size) const { snprintf(buffer, size, "%d%%", level_); }
};

/**
 * @brief WiFi indicator: the filled Android-style fan showing 0-4 bars of
 * strength. When disconnected the fan is drawn dimmed with a small cross.
 */
template <typename RGB_T = TINYMD_DEFAULT_RGB_T>
class StatusWifi : public StatusBarItem<RGB_T> {
 public:
  void setConnected(bool connected) {
    if (connected_ != connected) {
      connected_ = connected;
      this->markChanged();
    }
  }
  bool isConnected() const { return connected_; }

  /// Signal strength in bars, 0-4.
  void setStrength(int bars) {
    bars = std::max(0, std::min(4, bars));
    if (strength_ != bars) {
      strength_ = bars;
      this->markChanged();
    }
  }
  int strength() const { return strength_; }

  /// Convenience: maps an RSSI in dBm (e.g. WiFi.RSSI()) to bars.
  void setRssi(int dbm) { setStrength(rssiToBars(dbm)); }

  static int rssiToBars(int dbm) {
    if (dbm >= -55) return 4;
    if (dbm >= -67) return 3;
    if (dbm >= -75) return 2;
    if (dbm >= -85) return 1;
    return 0;
  }

  int32_t measureWidth(const MaterialTheme<RGB_T>& theme, int32_t height) const override {
    (void)theme;
    return height * 14 / 10;
  }

  void draw(tinygpu::ISurface<RGB_T>& target, const Bounds& r, const MaterialTheme<RGB_T>& theme,
            RGB_T fg, RGB_T bg) override {
    (void)theme;
    const RGB_T dim = blend(fg, bg, 0.65f);
    if (connected_) {
      drawWifiStrength(target, r, strength_, fg, dim);
      return;
    }
    drawWifiStrength(target, r, 0, fg, dim);
    const int32_t s = r.h * 4 / 10;
    drawClose(target, Bounds(r.right() - s, r.bottom() - s, s, s).inset(-s / 4), fg, 1);
  }

 private:
  bool connected_ = false;
  int strength_ = 0;
};

/**
 * @brief Bluetooth indicator. Hide it (setVisible(false)) while Bluetooth
 * is off; setConnected(true) adds the "device connected" dots.
 */
template <typename RGB_T = TINYMD_DEFAULT_RGB_T>
class StatusBluetooth : public StatusBarItem<RGB_T> {
 public:
  void setConnected(bool connected) {
    if (connected_ != connected) {
      connected_ = connected;
      this->markChanged();
    }
  }
  bool isConnected() const { return connected_; }

  int32_t measureWidth(const MaterialTheme<RGB_T>& theme, int32_t height) const override {
    (void)theme;
    return connected_ ? height * 12 / 10 : height * 6 / 10 + 1;
  }

  void draw(tinygpu::ISurface<RGB_T>& target, const Bounds& r, const MaterialTheme<RGB_T>& theme,
            RGB_T fg, RGB_T bg) override {
    (void)theme;
    (void)bg;
    drawBluetooth(target, r, fg, 1, connected_);
  }

 private:
  bool connected_ = false;
};

/**
 * @brief Android-style system status bar for the very top of the screen.
 *
 * Out of the box it shows the date/time on the left and, on the right,
 * Bluetooth, WiFi strength and battery (battery at the far right edge).
 * The stock items are reachable via clock(), bluetooth(), wifi() and
 * battery() - feed them your device's state (e.g. `wifi().setRssi(
 * WiFi.RSSI())`) - and can be hidden with setVisible(false).
 *
 * Further information is added with addLeft()/addRight(): either a ready
 * StatusIconItem (glyph and/or text) or your own StatusBarItem subclass.
 * addLeft() appends after the existing left items; addRight() places the
 * item left of the existing right items, so the system icons stay at the
 * edge (where Android shows them). When the bar is too narrow, right-side
 * items win and left items that no longer fit are skipped.
 *
 * Add it with Screen::addFixedWidget() so it doesn't scroll. A tap
 * anywhere on it calls onClick (e.g. to open a quick-settings Drawer or
 * BottomSheet).
 */
template <typename RGB_T = TINYMD_DEFAULT_RGB_T>
class StatusBar : public Widget<RGB_T> {
 public:
  /// Suggested bar height in pixels.
  static constexpr int32_t kDefaultHeight = 24;

  StatusBar() { addDefaults(); }
  explicit StatusBar(Bounds bounds) {
    this->bounds = bounds;
    addDefaults();
  }
  /// Full-width bar of kDefaultHeight at the top of the screen.
  explicit StatusBar(int32_t width) : StatusBar(Bounds(0, 0, width, kDefaultHeight)) {}

  // Items hold pointers to the stock members - copying would alias them.
  StatusBar(const StatusBar&) = delete;
  StatusBar& operator=(const StatusBar&) = delete;

  std::function<void()> onClick;

  StatusClock<RGB_T>& clock() { return clock_; }
  StatusBattery<RGB_T>& battery() { return battery_; }
  StatusWifi<RGB_T>& wifi() { return wifi_; }
  StatusBluetooth<RGB_T>& bluetooth() { return bluetooth_; }

  /// Adds `item` to the left group, after the items already there.
  void addLeft(StatusBarItem<RGB_T>& item) {
    remove(item);
    left_.push_back(&item);
    changed_ = true;
  }

  /// Adds `item` to the right group, left of the items already there.
  void addRight(StatusBarItem<RGB_T>& item) {
    remove(item);
    right_.insert(right_.begin(), &item);
    changed_ = true;
  }

  /// Removes `item` from whichever group holds it. Returns false if absent.
  bool remove(StatusBarItem<RGB_T>& item) {
    for (auto* list : {&left_, &right_}) {
      auto it = std::find(list->begin(), list->end(), &item);
      if (it != list->end()) {
        list->erase(it);
        changed_ = true;
        return true;
      }
    }
    return false;
  }

  /// Uses these colors instead of the theme's surface/onSurface (e.g. a
  /// black bar with white icons). clearColorOverride() reverts.
  void setColorOverride(RGB_T background, RGB_T foreground) {
    hasColorOverride_ = true;
    backgroundOverride_ = background;
    foregroundOverride_ = foreground;
    changed_ = true;
  }
  void clearColorOverride() {
    hasColorOverride_ = false;
    changed_ = true;
  }

  /// Horizontal padding at both edges (default 8) and gap between items
  /// (default 6), in pixels.
  void setPadding(int32_t padding) {
    padding_ = padding;
    changed_ = true;
  }
  void setSpacing(int32_t spacing) {
    spacing_ = spacing;
    changed_ = true;
  }

  void draw(tinygpu::ISurface<RGB_T>& target) override {
    const MaterialTheme<RGB_T>& theme = this->theme();
    const RGB_T bg = hasColorOverride_ ? backgroundOverride_ : theme.colors.surface;
    const RGB_T fg = hasColorOverride_ ? foregroundOverride_ : theme.colors.onSurface;
    const Bounds& b = this->bounds;
    target.fillRect(toPx(b.x), toPx(b.y), toPx(b.w), toPx(b.h), bg);

    // Item content height: the bar minus a vertical margin, at least 6px.
    const int32_t vMargin = b.h / 5;
    const int32_t itemH = std::max<int32_t>(6, b.h - 2 * vMargin);
    const int32_t itemY = b.y + (b.h - itemH) / 2;

    // Right group, laid out from the right edge inward.
    int32_t right = b.right() - padding_;
    for (auto it = right_.rbegin(); it != right_.rend(); ++it) {
      StatusBarItem<RGB_T>* item = *it;
      if (!item->visible()) continue;
      const int32_t w = item->measureWidth(theme, itemH);
      if (w <= 0) continue;  // empty (e.g. clock without a valid time)
      if (right - w < b.x + padding_) break;
      right -= w;
      item->draw(target, Bounds(right, itemY, w, itemH), theme, fg, bg);
      right -= spacing_;
    }

    // Left group, as far as it fits before the right group.
    int32_t x = b.x + padding_;
    for (StatusBarItem<RGB_T>* item : left_) {
      if (!item->visible()) continue;
      const int32_t w = item->measureWidth(theme, itemH);
      if (w <= 0) continue;
      if (x + w > right) break;
      item->draw(target, Bounds(x, itemY, w, itemH), theme, fg, bg);
      x += w + spacing_;
    }
  }

  bool update(uint32_t nowMs) override {
    bool changed = changed_;
    changed_ = false;
    for (StatusBarItem<RGB_T>* item : left_) changed |= item->update(nowMs);
    for (StatusBarItem<RGB_T>* item : right_) changed |= item->update(nowMs);
    return changed;
  }

  bool onGesture(const tinygpu::GestureEvent& event) override {
    if (!isTapGesture(event.type) || !onClick) return false;
    onClick();
    return true;
  }

 private:
  StatusClock<RGB_T> clock_;
  StatusBattery<RGB_T> battery_;
  StatusWifi<RGB_T> wifi_;
  StatusBluetooth<RGB_T> bluetooth_;
  std::vector<StatusBarItem<RGB_T>*> left_;
  std::vector<StatusBarItem<RGB_T>*> right_;  // in left-to-right order
  int32_t padding_ = 8;
  int32_t spacing_ = 6;
  bool changed_ = true;
  bool hasColorOverride_ = false;
  RGB_T backgroundOverride_;
  RGB_T foregroundOverride_;

  void addDefaults() {
    left_.push_back(&clock_);
    right_ = {&bluetooth_, &wifi_, &battery_};
  }
};

using StatusBarRGB565 = StatusBar<tinygpu::RGB565>;
using StatusBarRGB666 = StatusBar<tinygpu::RGB666>;
using StatusBarRGB888 = StatusBar<tinygpu::RGB888>;

}  // namespace tinymd
