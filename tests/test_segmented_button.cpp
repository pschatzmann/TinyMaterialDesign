// Covers: SegmentedButton selection - single select (setSelected(i, false)
// of another segment keeps the selection, the loop setSelected(i, i == n)
// selects n), taps, multi select, and the selected segment filled with the
// primary color (or the colors of setSelectedColors()).
#include <TinyMaterialDesign.h>

#include "tmd_test.h"

using namespace tinygpu;
using namespace tinymd;

int main() {
  SegmentedButton<RGB565> seg(Bounds(10, 10, 300, 36));
  seg.addSegment("Once");
  seg.addSegment("Daily");
  seg.addSegment("Weekdays");
  seg.addSegment("Weekend");
  TMD_CHECK(seg.isSelected(0));  // the first segment by default

  // the usual loop over all segments keeps the chosen one
  for (int i = 0; i < 4; ++i) seg.setSelected(i, i == 2);
  TMD_CHECK(seg.isSelected(2) && !seg.isSelected(0) && !seg.isSelected(1) && !seg.isSelected(3));
  for (int i = 0; i < 4; ++i) seg.setSelected(i, i == 0);
  TMD_CHECK(seg.isSelected(0) && !seg.isSelected(2));
  // deselecting another segment keeps the selection; deselecting the selected one clears it
  seg.setSelected(3, false);
  TMD_CHECK(seg.isSelected(0));
  seg.setSelected(0, false);
  TMD_CHECK(!seg.isSelected(0));

  // a tap selects (single select)
  uint32_t mask = 0;
  seg.onChange = [&](uint32_t m) { mask = m; };
  GestureEvent tap;
  tap.type = GestureType::kTap;
  tap.point.x = 10 + 300 * 3 / 4 + 10;
  tap.point.y = 20;
  seg.onGesture(tap);
  TMD_CHECK(seg.isSelected(3) && mask == (1u << 3));

  // multi select toggles independently
  SegmentedButton<RGB565> multi(Bounds(0, 0, 200, 36));
  multi.setMultiSelect(true);
  multi.addSegment("A");
  multi.addSegment("B");
  multi.setSelected(1, true);
  TMD_CHECK(multi.isSelected(0) && multi.isSelected(1));
  multi.setSelected(0, false);
  TMD_CHECK(!multi.isSelected(0) && multi.isSelected(1));

  // the selected segment is filled (inside the pill outline)
  Surface<RGB565> surface(320, 60, FontRGB565);
  surface.begin();
  MaterialTheme<RGB565> theme = defaultTheme<RGB565>();
  surface.clear(theme.colors.surface);
  seg.setTheme(theme);
  seg.draw(surface);
  const RGB565 fill = theme.colors.primary;
  const int x = 10 + 300 * 3 / 4 + 4;  // inside the last segment, left of its label
  TMD_CHECK(!(surface.getPixel(x, 14) != fill));
  TMD_CHECK(surface.getPixel(20, 14) != fill);  // the first segment is not selected
  // own colors
  const RGB565 green = colorFromHex<RGB565>(0x43A047);
  seg.setSelectedColors(green, colorFromHex<RGB565>(0xFFFFFF));
  surface.clear(theme.colors.surface);
  seg.draw(surface);
  TMD_CHECK(!(surface.getPixel(x, 14) != green));
  return tmd_test_ok ? 0 : 1;
}
