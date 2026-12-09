// Covers: TinyHIDInput (Input/TinyHIDInput.h) - TinyHID keyboard events
// typing into the focused text field (characters, shift, Backspace with
// repeat, Enter = Done, shortcuts via onKey), and mouse events moving the
// pointer, clicking a button (also a click shorter than one frame),
// scrolling with the wheel, the pointer overlay and its timeout - and, with
// a recording display, that App moves the pointer as a sprite: two small
// area writes instead of a full frame, a framebuffer without the pointer.
//
// Needs the TinyHID library on the include path (tests/CMakeLists.txt adds
// it when found); otherwise the test is skipped.

// TinyHID uses Arduino.h when ARDUINO is defined, its own Linux shim
// otherwise - which would clash with the Arduino emulator these tests link.
#ifndef ARDUINO
#define ARDUINO 100
#endif

#if __has_include("TinyHID.h")
#include <TinyMaterialDesign.h>

#include "TinyHID.h"
#include "TinyMaterialDesign/Input/TinyHIDInput.h"
#include "tmd_test.h"

using namespace tinygpu;
using namespace tinymd;

constexpr int32_t kW = 240;
constexpr int32_t kH = 320;

static Screen<RGB565>* gScreen = nullptr;

// A display that keeps what it was sent (to check what the panel shows)
// and counts full frames and partial (x, y) writes.
class RecordingDisplay : public DisplayDriver<RGB565> {
 public:
  RGB565 pixels[kW * kH];
  int fullWrites = 0;
  int areaWrites = 0;
  size_t lastAreaW = 0, lastAreaH = 0;

  bool begin() override { return true; }
  bool writeData(ISurface<RGB565>& s) override {
    fullWrites++;
    copy(s, 0, 0);
    return true;
  }
  bool writeData(ISurface<RGB565>& s, size_t x, size_t y) override {
    areaWrites++;
    lastAreaW = s.width();
    lastAreaH = s.height();
    copy(s, x, y);
    return true;
  }
  size_t width() const override { return kW; }
  size_t height() const override { return kH; }
  bool same(int x, int y, RGB565 c) const {
    const RGB565 p = pixels[y * kW + x];
    return p.getRed() == c.getRed() && p.getGreen() == c.getGreen() && p.getBlue() == c.getBlue();
  }

 protected:
  bool setAddressWindow(size_t, size_t, size_t, size_t) override { return true; }

 private:
  void copy(ISurface<RGB565>& s, size_t x0, size_t y0) {
    for (size_t y = 0; y < s.height(); ++y)
      for (size_t x = 0; x < s.width(); ++x)
        if (x0 + x < kW && y0 + y < kH) pixels[(y0 + y) * kW + x0 + x] = s.getPixel(x, y);
  }
};

class FakeBoard : public LCDBoard {
 public:
  RecordingDisplay screen;
  bool begin() override { return true; }
  size_t width() const override { return kW; }
  size_t height() const override { return kH; }
  DisplayDriver<RGB565>& display() override { return screen; }
  TouchDriver* touch() override { return nullptr; }
  const I2SPins& i2s() const override { return pins_; }
  const LEDPins& led() const override { return led_; }

 private:
  I2SPins pins_;
  LEDPins led_;
};

static bool isBlack(RGB565 c) { return c.getRed() == 0 && c.getGreen() == 0 && c.getBlue() == 0; }
static bool isWhite(RGB565 c) { return c.getRed() > 240 && c.getGreen() > 240 && c.getBlue() > 240; }

// one key held on keyboard device 0 (0 = none), with modifiers
static thid::HIDEvent keys(uint8_t usage, uint8_t mods = 0) {
  uint8_t k[6] = {usage, 0, 0, 0, 0, 0};
  return thid::HIDEvent::makeKeyboard(mods, k);
}

int main() {
  MaterialTheme<RGB565> theme = defaultTheme<RGB565>();
  Screen<RGB565> screen(theme);
  gScreen = &screen;
  GestureDetector gestures;
  gestures.onGesture = [](GestureEvent& e) { gScreen->handleGesture(e); };
  gestures.isDraggable = [](int16_t x, int16_t y) { return gScreen->isDraggableAt(x, y); };

  TextField<RGB565> field(Bounds(10, 10, 200, 48), "Name", "");
  Keyboard<RGB565> keyboard(Bounds(0, kH - 170, kW, 170));
  keyboard.manage(field);
  int clicks = 0;
  Button<RGB565> button(Bounds(20, 80, 100, 40), "OK");
  button.onClick = [&]() { clicks++; };
  Container<RGB565> list(Bounds(0, 130, kW, 100));  // taller content: scrolls
  Label<RGB565> rows[10];
  for (int i = 0; i < 10; ++i) {
    rows[i] = Label<RGB565>(Bounds(0, 130 + i * 30, kW, 30), "row");
    list.addChild(rows[i]);
  }
  screen.addWidget(field);
  screen.addWidget(button);
  screen.addWidget(list);
  screen.addFixedWidget(keyboard);

  // Screen learns its size from the first draw (as in App::update())
  Surface<RGB565> surface(kW, kH, FontRGB565);
  surface.begin();
  screen.draw(surface);

  TinyHIDInput<RGB565> hid;
  uint32_t now = 1000;
  // one App::update(): the extension, then the gestures from its touch source
  auto frame = [&](uint32_t advanceMs = 20) {
    now += advanceMs;
    bool changed = hid.update(now, screen, kW, kH);
    gestures.update(*hid.touch(nullptr));
    return changed;
  };
  frame();
  TMD_CHECK(hid.pointer().x == kW / 2 && hid.pointer().y == kH / 2);  // starts centered
  TMD_CHECK(!hid.isPointerShown());                                   // until the mouse is used

  // --- keyboard -----------------------------------------------------------
  hid.write(keys(0x0B));  // 'h' without a focused field: nothing happens
  hid.write(keys(0));
  TMD_CHECK(field.text().empty());

  field.focus();  // its keyboard becomes the active one
  TMD_CHECK(activeKeyboardInputSink() == &keyboard);
  hid.write(keys(0x0B));                     // h
  hid.write(keys(0));
  hid.write(keys(0x0C, thid::ModLeftShift));  // I
  hid.write(keys(0));
  hid.write(keys(0x1E, thid::ModRightShift));  // !
  hid.write(keys(0));
  TMD_CHECK(field.text() == "hI!");
  TMD_CHECK(frame());  // typing is reported as a change

  // held keys are not typed again by later reports; Ctrl+key is no character
  hid.write(keys(0x04));  // a
  hid.write(keys(0x04));  // still held
  hid.write(keys(0));
  hid.write(keys(0x05, thid::ModLeftCtrl));  // Ctrl+B
  hid.write(keys(0));
  TMD_CHECK(field.text() == "hI!a");

  // onKey sees keys first and can consume them
  uint8_t seen = 0;
  hid.onKey = [&](uint8_t usage, uint8_t) {
    seen = usage;
    return usage == 0x4F;  // right arrow consumed
  };
  hid.write(keys(0x4F));
  hid.write(keys(0));
  TMD_CHECK(seen == 0x4F);
  hid.onKey = nullptr;

  // Backspace repeats while held: first after 500 ms, then every 40 ms
  hid.write(keys(0x2A));
  TMD_CHECK(field.text() == "hI!");
  frame(0);    // arms the repeat
  frame(400);  // not yet
  TMD_CHECK(field.text() == "hI!");
  frame(150);  // > 500 ms
  TMD_CHECK(field.text() == "hI");
  frame(45);
  TMD_CHECK(field.text() == "h");
  hid.write(keys(0));  // released: no more repeat
  frame(500);
  TMD_CHECK(field.text() == "h");

  // Enter = Done: the keyboard hides
  TMD_CHECK(keyboard.visible);
  hid.write(keys(0x28));
  hid.write(keys(0));
  TMD_CHECK(!keyboard.visible);
  TMD_CHECK(frame());  // ... reported as a change

  // --- mouse --------------------------------------------------------------
  // move from the center (120,160) onto the button (20..120, 80..120)
  hid.write(thid::HIDEvent::makeMouse(0, -50, -60));
  TMD_CHECK(!frame());  // the pointer appears: a sprite, no redraw of the widgets
  TMD_CHECK(hid.isPointerShown());
  Bounds area;
  TMD_CHECK(hid.overlayBounds(area));
  TMD_CHECK(area.x == 70 && area.y == 100 && area.w == 12 && area.h == 18);
  TMD_CHECK(hid.pointer().x == 70 && hid.pointer().y == 100);

  // a click whose press and release both arrive before the next frame
  hid.write(thid::HIDEvent::makeMouse(thid::ButtonLeft, 0, 0));
  hid.write(thid::HIDEvent::makeMouse(0, 0, 0));
  frame();
  frame();
  TMD_CHECK(clicks == 1);

  // a normal click over several frames
  hid.write(thid::HIDEvent::makeMouse(thid::ButtonLeft, 0, 0));
  frame();
  hid.write(thid::HIDEvent::makeMouse(0, 0, 0));
  frame();
  frame(400);  // past the double-tap window
  TMD_CHECK(clicks == 2);

  // the pointer stays on the screen
  hid.write(thid::HIDEvent::makeMouse(0, -1000, 5000));
  frame();
  TMD_CHECK(hid.pointer().x == 0 && hid.pointer().y == kH - 1);
  // its sprite area stays on the screen (shifted up at the bottom edge)
  TMD_CHECK(hid.overlayBounds(area));
  TMD_CHECK(area.x == 0 && area.y == kH - 18 && area.bottom() == kH);

  // the wheel scrolls the container under the pointer (down = negative)
  hid.setPointer(100, 160);
  TMD_CHECK(list.scrollOffset() == 0);
  hid.write(thid::HIDEvent::makeMouse(0, 0, 0, /*wheel=*/-2));
  frame();
  TMD_CHECK(list.scrollOffset() == 48);  // 2 steps of 24 px
  hid.write(thid::HIDEvent::makeMouse(0, 0, 0, /*wheel=*/1));
  frame();
  TMD_CHECK(list.scrollOffset() == 24);

  // the pointer is drawn on top: white with a black outline at its tip
  screen.draw(surface);
  hid.drawOverlay(surface, 0, 0);
  TMD_CHECK(isBlack(surface.getPixel(100, 160)));
  TMD_CHECK(isWhite(surface.getPixel(103, 168)));
  // ... and into a sprite at its area (origin = the area's position)
  Surface<RGB565> sprite(12, 18, FontRGB565);
  sprite.begin();
  sprite.clear(RGB565(0, 0, 255));
  hid.drawOverlay(sprite, 100, 160);
  TMD_CHECK(isBlack(sprite.getPixel(0, 0)));
  TMD_CHECK(isWhite(sprite.getPixel(3, 8)));

  // hidden after 10 s without mouse activity (no redraw of the widgets)
  TMD_CHECK(!frame(5000));
  TMD_CHECK(hid.isPointerShown());
  TMD_CHECK(!frame(5100));
  TMD_CHECK(!hid.isPointerShown());
  TMD_CHECK(!hid.overlayBounds(area));

  // a removed device releases the mouse button
  hid.write(thid::HIDEvent::makeMouse(thid::ButtonLeft, 0, 0));
  TMD_CHECK(hid.isButtonDown());
  hid.write(thid::HIDEvent::makeDeviceRemoved());
  TMD_CHECK(!hid.isButtonDown());

  // --- App: the pointer as a sprite ----------------------------------------
  {
    FakeBoard board;
    App<RGB565> app(board);
    TinyHIDInput<RGB565> mouse;
    Button<RGB565> ok(Bounds(20, 80, 100, 40), "OK");
    app.addInput(mouse);
    app.screen().addWidget(ok);
    app.begin();
    app.update();  // first frame
    RecordingDisplay& panel = board.screen;
    TMD_CHECK(panel.fullWrites == 1);
    const RGB565 background = app.surface().getPixel(200, 300);

    // the pointer appears and moves: small area writes, no full frame
    mouse.write(thid::HIDEvent::makeMouse(0, 10, 10));  // to (130, 170)
    app.update();
    TMD_CHECK(panel.fullWrites == 1);
    TMD_CHECK(panel.areaWrites == 1);  // the pointer at its new area
    TMD_CHECK(panel.lastAreaW == 12 && panel.lastAreaH == 18);
    TMD_CHECK(isBlack(panel.pixels[170 * kW + 130]));  // its tip on the panel
    TMD_CHECK(panel.same(130, 170, app.surface().getPixel(130, 170)) == false);  // not in the framebuffer
    mouse.write(thid::HIDEvent::makeMouse(0, 40, 40));  // to (170, 210)
    app.update();
    TMD_CHECK(panel.fullWrites == 1);
    TMD_CHECK(panel.areaWrites == 3);  // old area restored + new area
    TMD_CHECK(panel.same(130, 170, background));  // the old position is background again
    TMD_CHECK(isBlack(panel.pixels[210 * kW + 170]));
    app.update();  // nothing moved: nothing written
    TMD_CHECK(panel.fullWrites == 1 && panel.areaWrites == 3);

    // a full frame (the widgets changed) still shows the pointer, and the
    // framebuffer keeps only the widgets
    app.screen().invalidate();
    app.update();
    TMD_CHECK(panel.fullWrites == 2);
    TMD_CHECK(isBlack(panel.pixels[210 * kW + 170]));
    TMD_CHECK(!isBlack(app.surface().getPixel(170, 210)));
    // then a move again only restores/writes the two small areas
    mouse.write(thid::HIDEvent::makeMouse(0, -100, -100));  // to (70, 110)
    app.update();
    TMD_CHECK(panel.fullWrites == 2 && panel.areaWrites == 5);
    TMD_CHECK(panel.same(170, 210, background));
    TMD_CHECK(isBlack(panel.pixels[110 * kW + 70]));
  }

  return tmd_test_ok ? 0 : 1;
}

#else
#include <cstdio>
int main() {
  printf("TinyHID not found: test skipped\n");
  return 0;
}
#endif
