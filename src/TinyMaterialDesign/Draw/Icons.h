#pragma once
#include <math.h>
#include <stdint.h>

#include "TinyGPU/Surface/ISurface.h"
#include "TinyMaterialDesign/Core/Bounds.h"

namespace tinymd {

/// Draws a line `thickness` times, offset by whole pixels, as a cheap
/// approximation of a stroked line - good enough at the small sizes these
/// vector icons are drawn at (checkbox/radio/icon-button glyphs).
template <typename RGB_T>
void drawLineThick(tinygpu::ISurface<RGB_T>& target, int32_t x0, int32_t y0,
                   int32_t x1, int32_t y1, RGB_T color, uint8_t thickness = 2) {
  if (thickness == 0) thickness = 1;
  const int32_t half = thickness / 2;
  // Horizontal/vertical lines are only thickened across their direction:
  // shifting them along it too would leave a one-pixel step at the ends
  // (e.g. the bars of the menu glyph). Diagonals are shifted both ways.
  const bool horizontal = y0 == y1;
  const bool vertical = x0 == x1;
  for (int32_t o = -half; o < static_cast<int32_t>(thickness) - half; ++o) {
    if (!horizontal) target.drawLine(toPx(x0 + o), toPx(y0), toPx(x1 + o), toPx(y1), color);
    if (!vertical) target.drawLine(toPx(x0), toPx(y0 + o), toPx(x1), toPx(y1 + o), color);
  }
}

/// Checkmark glyph (Checkbox, checked state), inset within `r`.
template <typename RGB_T>
void drawCheckmark(tinygpu::ISurface<RGB_T>& target, const Bounds& r, RGB_T color,
                   uint8_t thickness = 2) {
  const int32_t x0 = r.x + static_cast<int32_t>(r.w * 0.20f);
  const int32_t y0 = r.y + static_cast<int32_t>(r.h * 0.55f);
  const int32_t x1 = r.x + static_cast<int32_t>(r.w * 0.42f);
  const int32_t y1 = r.y + static_cast<int32_t>(r.h * 0.78f);
  const int32_t x2 = r.x + static_cast<int32_t>(r.w * 0.82f);
  const int32_t y2 = r.y + static_cast<int32_t>(r.h * 0.24f);
  drawLineThick(target, x0, y0, x1, y1, color, thickness);
  drawLineThick(target, x1, y1, x2, y2, color, thickness);
}

/// Filled dot (RadioButton, selected state), centered within `r`.
template <typename RGB_T>
void drawDot(tinygpu::ISurface<RGB_T>& target, const Bounds& r, RGB_T color) {
  const int32_t radius = r.w < r.h ? r.w / 4 : r.h / 4;
  target.fillCircle(toPx(r.centerX()), toPx(r.centerY()), toPx(radius), color);
}

/// "X" close glyph, inset within `r`.
template <typename RGB_T>
void drawClose(tinygpu::ISurface<RGB_T>& target, const Bounds& r, RGB_T color,
              uint8_t thickness = 2) {
  const Bounds in = r.inset(static_cast<int32_t>(r.w * 0.25f));
  drawLineThick(target, in.x, in.y, in.right(), in.bottom(), color, thickness);
  drawLineThick(target, in.x, in.bottom(), in.right(), in.y, color, thickness);
}

/// "+" plus glyph, inset within `r`.
template <typename RGB_T>
void drawPlus(tinygpu::ISurface<RGB_T>& target, const Bounds& r, RGB_T color,
             uint8_t thickness = 2) {
  const Bounds in = r.inset(static_cast<int32_t>(r.w * 0.22f));
  drawLineThick(target, in.centerX(), in.y, in.centerX(), in.bottom(), color, thickness);
  drawLineThick(target, in.x, in.centerY(), in.right(), in.centerY(), color, thickness);
}

/// "-" minus glyph, inset within `r`.
template <typename RGB_T>
void drawMinus(tinygpu::ISurface<RGB_T>& target, const Bounds& r, RGB_T color,
              uint8_t thickness = 2) {
  const Bounds in = r.inset(static_cast<int32_t>(r.w * 0.22f));
  drawLineThick(target, in.x, in.centerY(), in.right(), in.centerY(), color, thickness);
}

/// Downward chevron ("v"), inset within `r` - used for expandable affordances.
template <typename RGB_T>
void drawChevronDown(tinygpu::ISurface<RGB_T>& target, const Bounds& r, RGB_T color,
                     uint8_t thickness = 2) {
  const int32_t x0 = r.x + static_cast<int32_t>(r.w * 0.22f);
  const int32_t y0 = r.y + static_cast<int32_t>(r.h * 0.35f);
  const int32_t xm = r.centerX();
  const int32_t ym = r.y + static_cast<int32_t>(r.h * 0.65f);
  const int32_t x1 = r.x + static_cast<int32_t>(r.w * 0.78f);
  drawLineThick(target, x0, y0, xm, ym, color, thickness);
  drawLineThick(target, xm, ym, x1, y0, color, thickness);
}

/// Rightward chevron (">"), inset within `r` - navigation affordance.
template <typename RGB_T>
void drawChevronRight(tinygpu::ISurface<RGB_T>& target, const Bounds& r, RGB_T color,
                      uint8_t thickness = 2) {
  const int32_t x0 = r.x + static_cast<int32_t>(r.w * 0.35f);
  const int32_t y0 = r.y + static_cast<int32_t>(r.h * 0.22f);
  const int32_t xm = r.centerX();
  const int32_t ym = r.centerY();
  const int32_t y1 = r.y + static_cast<int32_t>(r.h * 0.78f);
  drawLineThick(target, x0, y0, xm, ym, color, thickness);
  drawLineThick(target, xm, ym, x0, y1, color, thickness);
}

/// Hamburger menu glyph (three horizontal bars), inset within `r` - the
/// conventional affordance for opening a Drawer.
template <typename RGB_T>
void drawMenu(tinygpu::ISurface<RGB_T>& target, const Bounds& r, RGB_T color,
             uint8_t thickness = 2) {
  const Bounds in = r.inset(static_cast<int32_t>(r.w * 0.15f));
  drawLineThick(target, in.x, in.y, in.right(), in.y, color, thickness);
  drawLineThick(target, in.x, in.centerY(), in.right(), in.centerY(), color, thickness);
  drawLineThick(target, in.x, in.bottom(), in.right(), in.bottom(), color, thickness);
}

/// Magnifying-glass search glyph, inset within `r` - used by SearchBar.
template <typename RGB_T>
void drawSearch(tinygpu::ISurface<RGB_T>& target, const Bounds& r, RGB_T color,
                uint8_t thickness = 2) {
  const int32_t lensDiameter = static_cast<int32_t>(r.w * 0.55f);
  const int32_t lensCx = r.x + static_cast<int32_t>(r.w * 0.40f);
  const int32_t lensCy = r.y + static_cast<int32_t>(r.h * 0.40f);
  target.drawCircle(toPx(lensCx), toPx(lensCy), toPx(lensDiameter / 2), color);
  const int32_t handleX0 = lensCx + static_cast<int32_t>(lensDiameter * 0.42f);
  const int32_t handleY0 = lensCy + static_cast<int32_t>(lensDiameter * 0.42f);
  drawLineThick(target, handleX0, handleY0, r.right(), r.bottom(), color, thickness);
}

/// WiFi glyph: a dot with three arcs above it.
template <typename RGB_T>
void drawWifi(tinygpu::ISurface<RGB_T>& target, const Bounds& r, RGB_T color, uint8_t thickness = 2) {
  const int32_t cx = r.centerX();
  const int32_t cy = r.bottom() - r.h / 5;
  target.fillCircle(toPx(cx), toPx(cy), 2, color);
  for (int i = 1; i <= 3; ++i) {
    target.drawArc(toPx(cx), toPx(cy), toPx(r.w * i / 8 + 1), 225.0f, 315.0f, color, thickness);
  }
}

/// Signal strength: 4 bars of growing height, the first `bars` (0-4) in
/// `on`, the others in `off`.
template <typename RGB_T>
void drawSignalBars(tinygpu::ISurface<RGB_T>& target, const Bounds& r, int bars, RGB_T on, RGB_T off) {
  const int32_t w = r.w / 5;
  for (int i = 0; i < 4; ++i) {
    const int32_t h = r.h * (i + 1) / 4;
    target.fillRect(toPx(r.x + i * (w + w / 3)), toPx(r.bottom() - h), toPx(w), toPx(h), i < bars ? on : off);
  }
}

/// Fills the triangle (x0,y0)-(x1,y1)-(x2,y2) with horizontal spans. Rows
/// at or below `splitY` use `colorBelow` instead of `color` - handy for a
/// glyph that crosses a two-colored background (see drawBattery()).
template <typename RGB_T>
void fillTriangleSplit(tinygpu::ISurface<RGB_T>& target, int32_t x0, int32_t y0, int32_t x1,
                       int32_t y1, int32_t x2, int32_t y2, RGB_T color, RGB_T colorBelow,
                       int32_t splitY) {
  const int32_t xs[3] = {x0, x1, x2};
  const int32_t ys[3] = {y0, y1, y2};
  int32_t minY = y0, maxY = y0;
  for (int i = 1; i < 3; ++i) {
    if (ys[i] < minY) minY = ys[i];
    if (ys[i] > maxY) maxY = ys[i];
  }
  for (int32_t y = minY; y <= maxY; ++y) {
    // sample at the pixel center so thin rows aren't lost
    const float fy = y + 0.5f;
    float lo = 1e9f, hi = -1e9f;
    for (int i = 0; i < 3; ++i) {
      const int j = (i + 1) % 3;
      const float ya = static_cast<float>(ys[i]), yb = static_cast<float>(ys[j]);
      if ((fy < ya && fy < yb) || (fy > ya && fy > yb) || ya == yb) continue;
      const float x = xs[i] + (fy - ya) * (xs[j] - xs[i]) / (yb - ya);
      if (x < lo) lo = x;
      if (x > hi) hi = x;
    }
    if (hi < lo) continue;
    const int32_t a = static_cast<int32_t>(lo + 0.5f);
    const int32_t b = static_cast<int32_t>(hi + 0.5f);
    target.fillRect(toPx(a), toPx(y), toPx(b - a + 1), 1, y >= splitY ? colorBelow : color);
  }
}

/// Fills the triangle (x0,y0)-(x1,y1)-(x2,y2) in `color`.
template <typename RGB_T>
void fillTriangle(tinygpu::ISurface<RGB_T>& target, int32_t x0, int32_t y0, int32_t x1,
                  int32_t y1, int32_t x2, int32_t y2, RGB_T color) {
  fillTriangleSplit(target, x0, y0, x1, y1, x2, y2, color, color, INT32_MAX);
}

/// Wifi fan as `maxLevel` solid rings around the arc centre (cx, cy). The
/// radius is cut into 2 * maxLevel bands of equal width: rings and gaps
/// alternate, so every ring is as wide as the gap after it. The first `level`
/// rings are drawn in `on`, the rest in `off`, so the colour of the rings
/// shows the strength.
template <typename RGB_T>
void drawWifiRings(tinygpu::ISurface<RGB_T>& target, int32_t cx, int32_t cy, int32_t radius,
                   int level, int maxLevel, RGB_T on, RGB_T off) {
  const float R = static_cast<float>(radius);
  for (int32_t dy = 1; dy <= radius; ++dy) {
    // Same wedge as the solid version: |dx| <= dy and dx^2 + dy^2 <= R^2.
    const int32_t arcHalf = static_cast<int32_t>(sqrtf(static_cast<float>(radius * radius - dy * dy)));
    const int32_t half = dy < arcHalf ? dy : arcHalf;
    const int32_t y = cy - dy;
    for (int32_t dx = -half; dx <= half; ++dx) {
      const float d = sqrtf(static_cast<float>(dx * dx + dy * dy));
      if (d >= R) continue;
      // band b covers distances [b*R/(2*maxLevel), (b+1)*R/(2*maxLevel)):
      // even bands are rings, odd bands are the gaps between them
      const int32_t band = static_cast<int32_t>(d * 2 * maxLevel / R);
      if ((band & 1) != 0) continue;
      const int32_t k = band / 2 + 1;  // ring 1 is the innermost
      const int32_t x = cx + dx;
      target.fillRect(toPx(x), toPx(y), 1, 1, k <= level ? on : off);
    }
  }
}

/// Filled WiFi "fan" (the Android status-bar style): a 90 degree wedge
/// pointing down to the bottom center of `r`, with the inner `level` of
/// `maxLevel` rings in `on` and the rest in `off`. `level` 0 draws only
/// the `off` wedge. With `striped` (the default) the rings are drawn as
/// described in drawWifiRings(): solid for the strength, outlined for the
/// rest.
template <typename RGB_T>
void drawWifiStrength(tinygpu::ISurface<RGB_T>& target, const Bounds& r, int level, RGB_T on,
                      RGB_T off, int maxLevel = 4, bool striped = true) {
  if (maxLevel < 1) maxLevel = 1;
  if (level < 0) level = 0;
  if (level > maxLevel) level = maxLevel;
  // A 90 degree wedge of radius R is R*sqrt(2) wide and R tall (plus the
  // rounded top), so the radius is limited by both width and height.
  const int32_t byWidth = static_cast<int32_t>(r.w * 0.70f);
  const int32_t radius = byWidth < r.h ? byWidth : r.h;
  if (radius <= 0) return;
  const int32_t cx = r.centerX();
  const int32_t tipY = r.y + radius;
  if (striped) {
    drawWifiRings(target, cx, tipY, radius, level, maxLevel, on, off);
    return;
  }
  const int32_t onRadius = radius * level / maxLevel;
  // Row by row: inside the wedge means |dx| <= dy (45 degree sides) and
  // dx^2 + dy^2 <= R^2 (the rounded top).
  for (int32_t dy = 1; dy <= radius; ++dy) {
    const int32_t y = tipY - dy;
    const int32_t arcHalf = static_cast<int32_t>(sqrtf(static_cast<float>(radius * radius - dy * dy)));
    const int32_t half = dy < arcHalf ? dy : arcHalf;
    if (half <= 0 && dy > 1) continue;
    int32_t onHalf = -1;
    if (dy <= onRadius) {
      const int32_t onArc =
          static_cast<int32_t>(sqrtf(static_cast<float>(onRadius * onRadius - dy * dy)));
      onHalf = dy < onArc ? dy : onArc;
    }
    if (onHalf >= half) {
      target.fillRect(toPx(cx - half), toPx(y), toPx(2 * half + 1), 1, on);
    } else if (onHalf < 0) {
      target.fillRect(toPx(cx - half), toPx(y), toPx(2 * half + 1), 1, off);
    } else {
      target.fillRect(toPx(cx - half), toPx(y), toPx(half - onHalf), 1, off);
      target.fillRect(toPx(cx - onHalf), toPx(y), toPx(2 * onHalf + 1), 1, on);
      target.fillRect(toPx(cx + onHalf + 1), toPx(y), toPx(half - onHalf), 1, off);
    }
  }
}

/// Bluetooth rune, centered in `r`. With `connected`, two small dots are
/// drawn left and right of it (the Android "device connected" variant).
template <typename RGB_T>
void drawBluetooth(tinygpu::ISurface<RGB_T>& target, const Bounds& r, RGB_T color,
                   uint8_t thickness = 1, bool connected = false) {
  const int32_t h = r.h;
  const int32_t w = h * 6 / 10;  // the rune is taller than wide
  const int32_t x = r.centerX() - w / 2;
  const int32_t cx = r.centerX();
  const int32_t top = r.y;
  const int32_t bottom = r.bottom() - 1;
  const int32_t right = x + w;
  const int32_t yUpper = r.y + h * 3 / 10;
  const int32_t yLower = r.y + h * 7 / 10;
  drawLineThick(target, cx, top, cx, bottom, color, thickness);
  drawLineThick(target, cx, top, right, yUpper, color, thickness);
  drawLineThick(target, right, yUpper, x, yLower, color, thickness);
  drawLineThick(target, cx, bottom, right, yLower, color, thickness);
  drawLineThick(target, right, yLower, x, yUpper, color, thickness);
  if (connected) {
    const int32_t dot = h / 10 > 0 ? h / 10 : 1;
    target.fillCircle(toPx(x - dot * 2), toPx(r.centerY()), toPx(dot), color);
    target.fillCircle(toPx(right + dot * 2), toPx(r.centerY()), toPx(dot), color);
  }
}

/// Filled lightning bolt inside `r` (a battery's charging marker). Rows at
/// or below `splitY` are drawn in `colorBelow`.
template <typename RGB_T>
void drawBolt(tinygpu::ISurface<RGB_T>& target, const Bounds& r, RGB_T color, RGB_T colorBelow,
              int32_t splitY) {
  auto px = [&](float f) { return r.x + static_cast<int32_t>(r.w * f + 0.5f); };
  auto py = [&](float f) { return r.y + static_cast<int32_t>(r.h * f + 0.5f); };
  // upper half: tip at the top right, flat edge across the middle
  fillTriangleSplit(target, px(0.75f), py(0.0f), px(0.0f), py(0.58f), px(0.62f), py(0.58f), color,
                    colorBelow, splitY);
  // lower half: tip at the bottom left
  fillTriangleSplit(target, px(0.25f), py(1.0f), px(1.0f), py(0.42f), px(0.38f), py(0.42f), color,
                    colorBelow, splitY);
}

/// Upright battery (Android status-bar style) centered in `r`: an outlined
/// body with a terminal nub on top, filled from the bottom up to
/// `percent` (0-100) in `fill` (the rest in `empty`). `charging` overlays
/// a bolt, drawn in `fill` over the empty part and in `empty` over the
/// filled part so it stays visible at any level.
template <typename RGB_T>
void drawBattery(tinygpu::ISurface<RGB_T>& target, const Bounds& r, int percent, RGB_T outline,
                 RGB_T fill, RGB_T empty, bool charging = false) {
  if (percent < 0) percent = 0;
  if (percent > 100) percent = 100;
  const int32_t h = r.h;
  int32_t w = h * 55 / 100;
  if (w > r.w) w = r.w;
  if (w < 5) w = 5;
  const int32_t x = r.centerX() - w / 2;
  const int32_t nubH = h / 10 > 1 ? h / 10 : 1;
  const int32_t nubW = w / 2;
  const int32_t bodyY = r.y + nubH;
  const int32_t bodyH = h - nubH;
  target.fillRect(toPx(x + (w - nubW) / 2), toPx(r.y), toPx(nubW), toPx(nubH), outline);
  target.fillRoundRect(toPx(x), toPx(bodyY), toPx(w), toPx(bodyH), 2, outline);
  // inner cavity
  const int32_t ix = x + 1, iy = bodyY + 1, iw = w - 2, ih = bodyH - 2;
  target.fillRect(toPx(ix), toPx(iy), toPx(iw), toPx(ih), empty);
  const int32_t level = ih * percent / 100;
  if (level > 0) target.fillRect(toPx(ix), toPx(iy + ih - level), toPx(iw), toPx(level), fill);
  if (charging) {
    drawBolt(target, Bounds(ix, iy + 1, iw - 1, ih - 3), fill, empty, iy + ih - level);
  }
}

/// Filled notification bell centered in `r`: a dome with a flared rim and
/// a clapper below it. `thickness` is unused (the glyph is filled); it is
/// there so the function matches IconPainter.
template <typename RGB_T>
void drawBell(tinygpu::ISurface<RGB_T>& target, const Bounds& r, RGB_T color, uint8_t thickness = 1) {
  (void)thickness;
  const int32_t s = r.w < r.h ? r.w : r.h;
  const int32_t cx = r.centerX();
  const int32_t top = r.centerY() - s / 2;
  auto y = [&](int pct) { return top + s * pct / 100; };
  const int32_t half = s * 28 / 100;     // half width of the bell body
  const int32_t rimHalf = s * 42 / 100;  // half width of the rim
  // knob on top
  const int32_t knob = s / 10 > 1 ? s / 10 : 1;
  target.fillRect(toPx(cx - knob / 2), toPx(y(2)), toPx(knob), toPx(y(14) - y(2)), color);
  // dome and straight part of the body
  target.fillCircle(toPx(cx), toPx(y(40)), toPx(half), color);
  target.fillRect(toPx(cx - half), toPx(y(40)), toPx(2 * half + 1), toPx(y(74) - y(40)), color);
  // flare from the body out to the rim
  fillTriangle(target, cx - half, y(52), cx - half, y(74), cx - rimHalf, y(74), color);
  fillTriangle(target, cx + half, y(52), cx + half, y(74), cx + rimHalf, y(74), color);
  // rim
  target.fillRect(toPx(cx - rimHalf), toPx(y(74)), toPx(2 * rimHalf + 1), toPx(y(82) - y(74)),
                  color);
  // clapper
  const int32_t clapper = s / 10 > 1 ? s / 10 : 1;
  target.fillCircle(toPx(cx), toPx(y(88)), toPx(clapper), color);
}

/// Padlock (e.g. a secured network).
template <typename RGB_T>
void drawLock(tinygpu::ISurface<RGB_T>& target, const Bounds& r, RGB_T color, uint8_t thickness = 1) {
  const int32_t bodyH = r.h / 2;
  target.fillRect(toPx(r.x), toPx(r.bottom() - bodyH), toPx(r.w), toPx(bodyH), color);
  target.drawArc(toPx(r.centerX()), toPx(r.bottom() - bodyH), toPx(r.w / 2 - 1), 180.0f, 360.0f, color,
                 thickness + 1);
}

}  // namespace tinymd
