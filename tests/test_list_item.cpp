// Covers: ListItem's badge (a pill in the primary color at the end of the row; in a two-line row on
// the supporting line, under the trailing text) and its avatar colors.
#include <TinyMaterialDesign.h>

#include "tmd_test.h"

using namespace tinygpu;
using namespace tinymd;

namespace {
// number of pixels of color c in the rectangle
int countColor(Surface<RGB565>& s, size_t x0, size_t y0, size_t w, size_t h, RGB565 c) {
  int n = 0;
  for (size_t y = y0; y < y0 + h; ++y) {
    for (size_t x = x0; x < x0 + w; ++x) n += s.getPixel(x, y) != c ? 0 : 1;
  }
  return n;
}
}  // namespace

int main() {
  constexpr size_t kWidth = 240;
  constexpr size_t kHeight = 120;
  Surface<RGB565> surface(kWidth, kHeight, FontRGB565);
  surface.begin();
  MaterialTheme<RGB565> theme = defaultTheme<RGB565>();
  const RGB565 primary = theme.colors.primary;
  const RGB565 secondary = theme.colors.secondary;

  // ---- a two-line row: the badge is at the right, in the lower half
  {
    Screen<RGB565> screen(theme);
    ListItem<RGB565> row(Bounds(0, 0, 240, 60), "bob");
    row.setSupportingText("Lunch at 12?");
    row.setTrailingText("5 min");
    row.setBadge("2");
    screen.addWidget(row);
    screen.draw(surface);
    TMD_CHECK(countColor(surface, 180, 30, 60, 30, primary) > 30);  // the badge: right, lower half
    TMD_CHECK(countColor(surface, 180, 0, 60, 26, primary) == 0);   // the time is above it, not a pill
    TMD_CHECK(countColor(surface, 0, 0, 180, 60, primary) == 0);    // nothing in the primary color elsewhere

    row.setBadge("");  // no badge: no pill
    surface.fillRect(0, 0, kWidth, kHeight, theme.colors.background);
    screen.invalidate();
    screen.draw(surface);
    TMD_CHECK(countColor(surface, 0, 0, 240, 60, primary) == 0);
  }

  // ---- a one-line row: the badge is centred vertically at the end
  {
    Screen<RGB565> screen(theme);
    ListItem<RGB565> row(Bounds(0, 0, 240, 48), "Inbox");
    row.setBadge("12");
    screen.addWidget(row);
    surface.fillRect(0, 0, kWidth, kHeight, theme.colors.background);
    screen.draw(surface);
    TMD_CHECK(countColor(surface, 180, 12, 60, 24, primary) > 30);
    TMD_CHECK(row.badge() == "12");
  }

  // ---- the avatar takes the colors it is given
  {
    Screen<RGB565> screen(theme);
    ListItem<RGB565> row(Bounds(0, 0, 240, 60), "carol");
    row.setLeadingText("C");
    row.setLeadingColors(secondary, theme.colors.onSecondary);
    screen.addWidget(row);
    surface.fillRect(0, 0, kWidth, kHeight, theme.colors.background);
    screen.draw(surface);
    TMD_CHECK(countColor(surface, 0, 0, 70, 60, secondary) > 300);  // the 40 dp circle
    row.clearLeadingColors();
    surface.fillRect(0, 0, kWidth, kHeight, theme.colors.background);
    screen.invalidate();
    screen.draw(surface);
    TMD_CHECK(countColor(surface, 0, 0, 70, 60, secondary) == 0);
  }

  return tmd_test_ok ? 0 : 1;
}
