// Covers: Bubble (side and color of the start / end side, wrapping
// height, caption) and BubbleView (newest at the bottom, scrolling within the
// content, nothing drawn outside its bounds).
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
  constexpr size_t kHeight = 200;
  Surface<RGB565> surface(kWidth, kHeight, FontRGB565);
  surface.begin();
  MaterialTheme<RGB565> theme = defaultTheme<RGB565>();
  const RGB565 primary = theme.colors.primary;
  const RGB565 received = theme.colors.surfaceVariant;

  // ---- one bubble: the side and the color follow the direction
  {
    Screen<RGB565> screen(theme);
    Bubble<RGB565> sent("Hi", BubbleSide::kEnd);
    Bubble<RGB565> got("Hello", BubbleSide::kStart);
    screen.addWidget(sent);
    screen.addWidget(got);
    sent.bounds = Bounds(0, 10, 240, sent.heightFor(240));
    got.bounds = Bounds(0, 60, 240, got.heightFor(240));
    screen.draw(surface);
    TMD_CHECK(countColor(surface, 120, 10, 120, sent.bounds.h, primary) > 50);  // right half
    TMD_CHECK(countColor(surface, 0, 10, 120, sent.bounds.h, primary) == 0);
    TMD_CHECK(countColor(surface, 0, 60, 120, got.bounds.h, received) > 50);    // left half
    TMD_CHECK(countColor(surface, 120, 60, 120, got.bounds.h, received) == 0);

    // a long text wraps: more lines, more height, never wider than 75 %
    Bubble<RGB565> longer("one two three four five six seven eight nine ten eleven twelve thirteen", BubbleSide::kEnd);
    screen.addWidget(longer);
    TMD_CHECK(longer.heightFor(240) >= sent.heightFor(240) + 2 * (sent.heightFor(240) - 10));  // 3+ lines
    TMD_CHECK(longer.heightFor(120) > longer.heightFor(240));
    // a caption adds its line
    Bubble<RGB565> captioned("Hi", BubbleSide::kEnd);
    screen.addWidget(captioned);
    const int32_t plain = captioned.heightFor(240);
    captioned.setCaption("Delivered");
    TMD_CHECK(captioned.heightFor(240) > plain);
  }

  // ---- a conversation: newest at the bottom, scrolled within the content, clipped
  {
    Screen<RGB565> screen(theme);
    const RGB565 kBg = theme.colors.background;
    screen.setBackgroundColor(kBg);
    BubbleView<RGB565> chat(Bounds(0, 50, 240, 100));
    screen.addWidget(chat);
    TMD_CHECK(chat.contentHeight() > 0);
    chat.add("first", BubbleSide::kStart);
    chat.add("the newest", BubbleSide::kEnd);
    surface.fillRect(0, 0, kWidth, kHeight, kBg);
    screen.draw(surface);
    // the newest (sent) message sits at the bottom right of the view
    TMD_CHECK(countColor(surface, 120, 110, 120, 40, primary) > 50);
    // nothing outside the view
    TMD_CHECK(countColor(surface, 0, 0, kWidth, 50, primary) == 0);
    TMD_CHECK(countColor(surface, 0, 150, kWidth, 50, primary) == 0);

    // short content: no scrolling
    chat.scrollBy(50);
    TMD_CHECK(chat.scrollOffset() == 0);

    // many messages: they scroll, up to the oldest one and back to the bottom
    for (int i = 0; i < 20; ++i) chat.add(i % 2 ? "an answer" : "a question", i % 2 ? BubbleSide::kEnd : BubbleSide::kStart);
    TMD_CHECK(chat.contentHeight() > 100);
    chat.scrollBy(10000);
    TMD_CHECK(chat.scrollOffset() == chat.contentHeight() - 100);
    surface.fillRect(0, 0, kWidth, kHeight, kBg);
    screen.draw(surface);
    TMD_CHECK(countColor(surface, 0, 0, kWidth, 50, primary) + countColor(surface, 0, 0, kWidth, 50, received) == 0);
    TMD_CHECK(countColor(surface, 0, 150, kWidth, 50, primary) + countColor(surface, 0, 150, kWidth, 50, received) == 0);
    chat.scrollBy(-10000);
    TMD_CHECK(chat.scrollOffset() == 0);

    // a drag moves it like the finger; a new message goes back to the bottom
    GestureEvent drag;
    drag.type = GestureType::kDrag;
    drag.phase = GesturePhase::kChanged;
    drag.stepDeltaY = 30;
    TMD_CHECK(chat.onGesture(drag));
    TMD_CHECK(chat.scrollOffset() == 30);
    chat.add("new", BubbleSide::kStart);
    TMD_CHECK(chat.scrollOffset() == 0);
    chat.clear();
    TMD_CHECK(chat.size() == 0);
  }

  if (tmd_test_ok) printf("test_bubble: PASSED\n");
  return tmd_test_ok ? 0 : 1;
}
