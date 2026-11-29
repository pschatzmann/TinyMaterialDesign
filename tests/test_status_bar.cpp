// Covers: StatusBar's stock items (clock, battery, WiFi, Bluetooth), dirty
// tracking via update(), custom items via addLeft()/addRight(), and tap
// dispatch. Set TMD_STATUS_BAR_PPM=<path> to also dump the rendered bar.
#include <TinyMaterialDesign.h>

#include <cstdlib>
#include <cstring>

#include "tmd_test.h"

using namespace tinygpu;
using namespace tinymd;

constexpr size_t kWidth = 320;
constexpr size_t kHeight = 80;

static void writePpm(Surface<RGB565>& s, const char* path) {
  FILE* f = fopen(path, "wb");
  if (f == nullptr) return;
  fprintf(f, "P6\n%zu %zu\n255\n", s.width(), s.height());
  for (size_t y = 0; y < s.height(); ++y) {
    for (size_t x = 0; x < s.width(); ++x) {
      RGB565 c = s.getPixel(x, y);
      unsigned char px[3] = {c.getRed(), c.getGreen(), c.getBlue()};
      fwrite(px, 1, 3, f);
    }
  }
  fclose(f);
}

int main() {
  Surface<RGB565> surface(kWidth, kHeight, FontRGB565);
  surface.begin();
  MaterialTheme<RGB565> theme = defaultTheme<RGB565>();

  // Fixed time so the output is deterministic: 2026-11-29 12:34:56 UTC.
  time_t fakeNow = 1795955696;

  StatusBar<RGB565> bar(static_cast<int32_t>(kWidth));
  bar.setTheme(theme);
  bar.clock().setTimeSource([&]() { return fakeNow; });
  bar.clock().setFormat("%H:%M");
  bar.battery().setLevel(72);
  bar.battery().setShowPercent(true);
  bar.wifi().setConnected(true);
  bar.wifi().setRssi(-70);
  bar.bluetooth().setConnected(true);

  TMD_CHECK(bar.update(0));    // first frame is always dirty
  TMD_CHECK(!bar.update(10));  // nothing changed
  TMD_CHECK(bar.wifi().strength() == 2);
  TMD_CHECK(StatusWifi<RGB565>::rssiToBars(-50) == 4);
  TMD_CHECK(StatusWifi<RGB565>::rssiToBars(-95) == 0);

  bar.battery().setLevel(72);  // same value -> no change
  TMD_CHECK(!bar.update(20));
  bar.battery().setLevel(150);  // clamped
  TMD_CHECK(bar.battery().level() == 100);
  TMD_CHECK(bar.update(30));
  bar.battery().setLevel(72);
  bar.update(40);

  // Clock: polled at most once per second, dirty only when the text changes.
  fakeNow += 1;  // 12:34:57 -> same "%H:%M"
  TMD_CHECK(!bar.update(1100));
  fakeNow += 60;
  TMD_CHECK(!bar.update(1500));  // within the poll interval
  TMD_CHECK(bar.update(2200));

  // Placeholder before the clock is set.
  StatusClock<RGB565> unsynced;
  unsynced.setTimeSource([]() { return static_cast<time_t>(0); });
  TMD_CHECK(unsynced.text().empty());
  TMD_CHECK(unsynced.measureWidth(theme, 16) == 0);
  unsynced.setPlaceholder("--:--");
  TMD_CHECK(unsynced.text() == "--:--");

  // Custom items.
  StatusIconItem<RGB565> notes(drawBell<RGB565>, "3");
  StatusIconItem<RGB565> temp("21C");
  bar.addLeft(notes);
  bar.addRight(temp);
  TMD_CHECK(bar.update(2300));
  TMD_CHECK(!bar.update(2310));
  temp.setText("22C");
  TMD_CHECK(bar.update(2320));
  temp.setVisible(false);
  TMD_CHECK(bar.update(2330));
  temp.setVisible(true);
  bar.update(2340);
  TMD_CHECK(bar.remove(temp));
  TMD_CHECK(!bar.remove(temp));
  bar.addRight(temp);

  // Tap.
  int taps = 0;
  bar.onClick = [&]() { taps++; };
  GestureEvent tap;
  tap.type = GestureType::kTap;
  tap.point.x = 10;
  tap.point.y = 10;
  TMD_CHECK(bar.onGesture(tap));
  TMD_CHECK(taps == 1);

  // Draw: default theme, a dark override and a disconnected/low variant.
  bar.battery().setCharging(true);
  bar.draw(surface);
  StatusBar<RGB565> dark(Bounds(0, 28, static_cast<int32_t>(kWidth), 24));
  dark.setTheme(theme);
  dark.setColorOverride(RGB565(0, 0, 0), RGB565(255, 255, 255));
  dark.clock().setTimeSource([&]() { return fakeNow; });
  dark.battery().setLevel(40);
  dark.battery().setCharging(true);
  dark.wifi().setConnected(true);
  dark.wifi().setStrength(4);
  dark.draw(surface);

  StatusBar<RGB565> offline(Bounds(0, 56, static_cast<int32_t>(kWidth), 24));
  offline.setTheme(theme);
  offline.clock().setTimeSource([]() { return static_cast<time_t>(0); });
  offline.battery().setLevel(10);
  offline.bluetooth().setVisible(false);
  offline.draw(surface);

  // Something got drawn in the battery area (right edge) of the first bar.
  bool drewRight = false;
  const RGB565 bg = theme.colors.surface;
  for (size_t x = kWidth - 20; x < kWidth - 8 && !drewRight; ++x)
    for (size_t y = 4; y < 20; ++y)
      { RGB565 p = surface.getPixel(x, y); if (p.getRed() != bg.getRed() || p.getGreen() != bg.getGreen() || p.getBlue() != bg.getBlue()) drewRight = true; }
  TMD_CHECK(drewRight);

  if (const char* path = getenv("TMD_STATUS_BAR_PPM")) writePpm(surface, path);
  return tmd_test_ok ? 0 : 1;
}
