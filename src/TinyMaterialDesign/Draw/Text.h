#pragma once
/**
 * @file Text.h
 * @brief Measuring text: width, line height and shortening with "...".
 */
#include <stdint.h>

#include <string>

#include "TinyGPU.h"

namespace tinymd {

/// Width of text in pixels.
template <typename RGB_T>
inline int32_t textWidth(tinygpu::IFont<RGB_T>& font, const char* text) {
  return static_cast<int32_t>(font.measureTextWidth(text));
}

/// Height of a line of the font in pixels.
template <typename RGB_T>
inline int32_t textHeight(tinygpu::IFont<RGB_T>& font) {
  return static_cast<int32_t>(font.getHeight(1));
}

/// Shortens text with "..." so that it fits into maxWidth pixels (UTF-8
/// sequences are not cut). "" if not even "..." fits.
template <typename RGB_T>
inline std::string ellipsize(tinygpu::IFont<RGB_T>& font, const std::string& text, int32_t maxWidth) {
  if (maxWidth <= 0) return "";
  if (textWidth(font, text.c_str()) <= maxWidth) return text;
  std::string s = text;
  while (!s.empty()) {
    do {
      s.pop_back();
    } while (!s.empty() && (static_cast<uint8_t>(s.back()) & 0xC0) == 0x80);
    if (!s.empty() && (static_cast<uint8_t>(s.back()) & 0xC0) == 0xC0) s.pop_back();
    const std::string candidate = s + "...";
    if (textWidth(font, candidate.c_str()) <= maxWidth) return candidate;
  }
  return "";
}

}  // namespace tinymd
