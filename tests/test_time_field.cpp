// Covers: TimeField (digits and ':', the automatic ':', only characters that
// can still give a valid time, time() / isComplete()) and TimeKeypad
// (disabled keys, the ':' key, Done only for a complete time, taps and quick
// taps that arrive as double taps).
#include <TinyMaterialDesign.h>

#include "tmd_test.h"

using namespace tinygpu;
using namespace tinymd;

static std::string typed(const char* keys) {
  TimeField<RGB565> field(Bounds(0, 0, 100, 50), "Time");
  for (const char* p = keys; *p; ++p) field.insertDigit(*p);
  return field.text();
}

int main() {
  // with and without the colon
  TMD_CHECK(typed("7:30") == "7:30");
  TMD_CHECK(typed("07:30") == "07:30");
  TMD_CHECK(typed("730") == "7:30");     // 73 is no hour: the 3 starts the minutes
  TMD_CHECK(typed("0730") == "07:30");
  TMD_CHECK(typed("2359") == "23:59");
  // characters that cannot give a valid time are ignored
  TMD_CHECK(typed("24") == "2:4");       // 24 is no hour
  TMD_CHECK(typed("2461") == "2:46");    // two minute digits at most
  TMD_CHECK(typed("99") == "9");         // neither 99 nor 9:9_
  TMD_CHECK(typed("1260") == "12:0");    // 12:6_ is not a time
  TMD_CHECK(typed("7::") == "7:");       // one colon
  TMD_CHECK(typed(":") == "");           // the hour first
  TMD_CHECK(typed("7:6") == "7:");       // minutes start with 0-5

  TimeField<RGB565> field(Bounds(0, 0, 100, 50), "Time");
  int h = -1, m = -1;
  TMD_CHECK(!field.time(h, m) && !field.isComplete() && field.normalized().empty());
  field.insertDigit('7');
  TMD_CHECK(field.time(h, m) && h == 7 && m == 0 && field.normalized() == "07:00");
  field.insertDigit(':');
  TMD_CHECK(!field.isComplete());  // "7:" waits for the minutes
  field.insertDigit('3');
  TMD_CHECK(!field.isComplete());  // "7:3"
  field.insertDigit('5');
  TMD_CHECK(field.time(h, m) && h == 7 && m == 35 && field.normalized() == "07:35");
  field.backspace();
  TMD_CHECK(field.text() == "7:3");
  field.setTime(9, 5);
  TMD_CHECK(field.text() == "09:05" && field.isComplete());
  field.clear();
  TMD_CHECK(field.empty());

  // the keypad
  TimeKeypad<RGB565> keypad(Bounds(0, 100, 240, 180));
  keypad.setTarget(field);
  TMD_CHECK(!keypad.visible);
  TMD_CHECK(!keypad.keyEnabled(TimeKeypad<RGB565>::kBackspace));  // nothing to delete
  TMD_CHECK(!keypad.keyEnabled(TimeKeypad<RGB565>::kColon));      // the hour first
  TMD_CHECK(keypad.keyEnabled(TimeKeypad<RGB565>::kDone));        // empty is fine (optional times)
  for (int k = 0; k < 9; ++k) TMD_CHECK(keypad.keyEnabled(k));    // 1..9
  keypad.press(1);                          // "2"
  keypad.press(TimeKeypad<RGB565>::kZero);  // "0"
  TMD_CHECK(field.text() == "20");
  for (int k = 0; k < 5; ++k) TMD_CHECK(keypad.keyEnabled(k));   // 1..5: the minutes 20:1_ ..
  for (int k = 5; k < 9; ++k) TMD_CHECK(!keypad.keyEnabled(k));  // 6..9: no time
  TMD_CHECK(keypad.keyEnabled(TimeKeypad<RGB565>::kColon) && keypad.keyEnabled(TimeKeypad<RGB565>::kDone));
  keypad.press(TimeKeypad<RGB565>::kColon);
  keypad.press(2);  // "3"
  TMD_CHECK(field.text() == "20:3" && !keypad.keyEnabled(TimeKeypad<RGB565>::kDone));
  keypad.press(TimeKeypad<RGB565>::kZero);
  TMD_CHECK(field.text() == "20:30" && keypad.keyEnabled(TimeKeypad<RGB565>::kDone));
  for (int k = 0; k < 9; ++k) TMD_CHECK(!keypad.keyEnabled(k));  // complete
  TMD_CHECK(!keypad.keyEnabled(TimeKeypad<RGB565>::kZero));

  // taps (also quick ones, reported as double taps) and Done
  bool submitted = false;
  field.onSubmit = [&]() { submitted = true; };
  field.clear();
  MaterialTheme<RGB565> theme = defaultTheme<RGB565>();
  keypad.setTheme(theme);
  auto tapKey = [&](int key, GestureType type) {
    GestureEvent tap;
    tap.type = type;
    const Bounds b = keypad.keyBounds(key);
    tap.point.x = static_cast<int16_t>(b.centerX());
    tap.point.y = static_cast<int16_t>(b.centerY());
    keypad.onGesture(tap);
  };
  tapKey(0, GestureType::kTap);                          // 1
  tapKey(TimeKeypad<RGB565>::kZero, GestureType::kDoubleTap);  // 0
  TMD_CHECK(field.text() == "10");
  tapKey(TimeKeypad<RGB565>::kDone, GestureType::kTap);
  TMD_CHECK(submitted);
  // Done is a row of its own below the grid
  TMD_CHECK(keypad.keyBounds(TimeKeypad<RGB565>::kDone).y > keypad.keyBounds(TimeKeypad<RGB565>::kZero).y);

  // drawing
  Surface<RGB565> surface(240, 300, FontRGB565);
  surface.begin();
  field.setTheme(theme);
  field.focus();
  keypad.visible = true;
  field.draw(surface);
  keypad.draw(surface);

  return tmd_test_ok ? 0 : 1;
}
