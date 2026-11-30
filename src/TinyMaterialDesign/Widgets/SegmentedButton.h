#pragma once
#include <functional>
#include <vector>

#include "TinyGPU/Color/RGB565.h"
#include "TinyGPU/Color/RGB666.h"
#include "TinyGPU/Color/RGB888.h"
#include "TinyMaterialDesign/Core/LinearLayout.h"
#include "TinyMaterialDesign/Core/Widget.h"

namespace tinymd {

/// @brief Connected row of segments sharing one pill-shaped outline (M3 "segmented
/// button"). Single-select (radio-like, the default) or multi-select
/// (checkbox-like, toggling independently) - see setMultiSelect().
template <typename RGB_T = TINYMD_DEFAULT_RGB_T>
class SegmentedButton : public Widget<RGB_T> {
 public:
  SegmentedButton() = default;
  explicit SegmentedButton(Bounds bounds) { this->bounds = bounds; }

  /// Fired whenever selection changes, with a bitmask of selected segments
  /// (bit i set == segment i selected) - a single-select bar always has
  /// exactly one bit set. Limits a bar to at most 32 segments (the bitmask's
  /// width), well beyond what's usable as an actual row of segments.
  std::function<void(uint32_t)> onChange;

  void addSegment(const char* label) { segments_.push_back(label); }

  /// Colors of the selected segment (default: the primary color of the
  /// theme with its text color).
  void setSelectedColors(RGB_T background, RGB_T foreground) {
    selectedBackground_ = background;
    selectedForeground_ = foreground;
    hasSelectedColors_ = true;
  }
  void setMultiSelect(bool multiSelect) { multiSelect_ = multiSelect; }

  bool isSelected(int index) const { return (selectedMask_ & (1u << index)) != 0; }
  void setSelected(int index, bool selected) {
    if (index < 0 || index >= static_cast<int>(segments_.size())) return;
    if (!multiSelect_) {
      // single select: selecting replaces the selection; deselecting only
      // clears it if this is the selected segment (so a loop like
      // setSelected(i, i == chosen) over all segments keeps the chosen one)
      if (selected) {
        selectedMask_ = 1u << index;
      } else if (isSelected(index)) {
        selectedMask_ = 0u;
      }
      return;
    }
    if (selected) {
      selectedMask_ |= (1u << index);
    } else {
      selectedMask_ &= ~(1u << index);
    }
  }

  void draw(tinygpu::ISurface<RGB_T>& target) override {
    const int count = static_cast<int>(segments_.size());
    if (count == 0) return;
    const LinearLayout slots(this->bounds, LayoutAxis::Horizontal, /*spacing=*/0);
    const size_t radius = toPx(this->theme().shape.full);
    RGB_T outline = this->theme().colors.outline;
    if (!this->enabled) outline = blend(outline, this->theme().colors.surface, 0.5f);

    target.drawRoundRect(toPx(this->bounds.x), toPx(this->bounds.y), toPx(this->bounds.w),
                         toPx(this->bounds.h), radius, outline);

    tinygpu::IFont<RGB_T>& font = *this->theme().typography.label;
    for (int i = 0; i < count; ++i) {
      const Bounds slot = slots.itemRect(i, count);
      const int32_t x = slot.x;
      const int32_t segmentWidth = slot.w;
      const bool selected = isSelected(i);
      // the selected segment is filled with the primary color: clear at any width
      const RGB_T selectedBackground = hasSelectedColors_ ? selectedBackground_ : this->theme().colors.primary;
      const RGB_T selectedForeground = hasSelectedColors_ ? selectedForeground_ : this->theme().colors.onPrimary;
      RGB_T background = selected ? selectedBackground : this->theme().colors.surface;
      RGB_T foreground = selected ? selectedForeground : this->theme().colors.onSurfaceVariant;
      if (!this->enabled) {
        background = blend(background, this->theme().colors.surface, 0.5f);
        foreground = blend(foreground, this->theme().colors.surface, 0.5f);
      }

      if (selected) {
        // The fill has the pill shape of the whole bar, clipped to this
        // segment: the end segments get the rounded ends of the outline.
        // Inset by 1px so it sits inside the shared outline.
        target.pushClipRect(toPx(x), toPx(this->bounds.y), toPx(segmentWidth), toPx(this->bounds.h));
        target.fillRoundRect(toPx(this->bounds.x + 1), toPx(this->bounds.y + 1), toPx(this->bounds.w - 2),
                             toPx(this->bounds.h - 2), radius, background);
        target.popClipRect();
      }
      if (i > 0) {
        target.drawLine(toPx(x), toPx(this->bounds.y), toPx(x), toPx(this->bounds.bottom()), outline);
      }

      const size_t textWidth = font.measureTextWidth(segments_[i]);
      const int32_t textX = x + segmentWidth / 2 - static_cast<int32_t>(textWidth) / 2;
      const int32_t textY = this->bounds.centerY() - static_cast<int32_t>(font.getHeight(1)) / 2;
      font.drawText(target, static_cast<int16_t>(textX), static_cast<int16_t>(textY), segments_[i],
                   foreground, background, false);
    }
  }

  bool onGesture(const tinygpu::GestureEvent& event) override {
    const int count = static_cast<int>(segments_.size());
    if (!isTapGesture(event.type) || count == 0) return false;
    const int32_t segmentWidth = this->bounds.w / count;
    int index = (event.point.x - this->bounds.x) / segmentWidth;
    if (index < 0 || index >= count) return true;

    if (multiSelect_) {
      setSelected(index, !isSelected(index));
    } else {
      selectedMask_ = 1u << index;
    }
    if (onChange) onChange(selectedMask_);
    return true;
  }

 private:
  std::vector<const char*> segments_;
  uint32_t selectedMask_ = 1u;  // segment 0 selected by default
  bool multiSelect_ = false;
  bool hasSelectedColors_ = false;
  RGB_T selectedBackground_, selectedForeground_;
};

using SegmentedButtonRGB565 = SegmentedButton<tinygpu::RGB565>;
using SegmentedButtonRGB666 = SegmentedButton<tinygpu::RGB666>;
using SegmentedButtonRGB888 = SegmentedButton<tinygpu::RGB888>;

}  // namespace tinymd
