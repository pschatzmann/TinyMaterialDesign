/**
 * @file hid-input.ino
 * @brief Mouse and keyboard for a TinyMaterialDesign UI with the TinyHID
 * library (https://github.com/pschatzmann/TinyHID): here a BLE keyboard and
 * a BLE mouse connected to an ESP32.
 *
 * - Mouse: moves the pointer; the left button clicks (like a tap) and drags
 *   (the slider, scrolling); the wheel scrolls the list under the pointer.
 * - Keyboard: click a text field, then type; Enter finishes editing,
 *   Shift+Enter inserts a newline in the notes. Ctrl+L clears the name
 *   (a shortcut via onKey).
 * - The touch screen keeps working.
 *
 * Put the keyboard into pairing mode until it is connected, then the mouse
 * (up to 3 devices); they reconnect by themselves after a restart. The
 * status line shows the connected devices.
 *
 * Needs the TinyHID and NimBLE-Arduino (2.x) libraries; ESP32 only (BLE).
 * For a USB keyboard/mouse on an ESP32-S2/S3 (USB host) use TinyHID's
 * Esp32USBHIDInput instead of NimBLEHIDInput - nothing else changes.
 */
#include <SPI.h>   // display (TinyGPU)
#include <Wire.h>  // touch (TinyGPU)
#include <TinyMaterialDesign.h>

#include "TinyHID.h"
#include "TinyHID/ports/esp32/NimBLEHIDInput.h"
#include "TinyMaterialDesign/Input/TinyHIDInput.h"

App<RGB565> app(DefaultBoard);

// --- TinyHID: BLE keyboard and mouse -> TinyMaterialDesign ----------------
NimBLEHIDInput bleIn;     // BLE keyboard, mouse, remote ...
HIDBridge bridge;         // routes every input to every output
TinyHIDInput<RGB565> hid; // output: types into text fields, moves the pointer

// a second output: shows which devices are connected
int deviceCount = 0;
void onDeviceEvent(const HIDEvent& e, void*);
CallbackOutput deviceEvents(onDeviceEvent, nullptr,
                            eventMask(EventType::DeviceAdded) | eventMask(EventType::DeviceRemoved));

// --- the UI ----------------------------------------------------------------
Label<RGB565> status(Bounds(16, 8, 208, 20), "Pair a BLE keyboard and mouse", TypographyRole::kLabel);
TextField<RGB565> nameField(Bounds(16, 32, 208, 48), "Name", "Click, then type");
TextArea<RGB565> notesArea(Bounds(16, 88, 208, 72), "Notes", "Shift+Enter: new line");
Slider<RGB565> slider(Bounds(16, 168, 160, 24), 0.0f, 100.0f, 50.0f);
Label<RGB565> sliderValue(Bounds(184, 168, 40, 24), "50");
Button<RGB565> button(Bounds(16, 200, 100, 36), "Click me", ButtonVariant::kFilled);
Label<RGB565> clicks(Bounds(124, 200, 100, 36), "0 clicks");
Container<RGB565> list(Bounds(16, 244, 208, 76));  // scroll with the wheel
ListItem<RGB565> rows[12];
char rowTitles[12][12];
Keyboard<RGB565> keyboard;

void onDeviceEvent(const HIDEvent& e, void*) {
  static char text[48];
  if (e.type == EventType::DeviceAdded) {
    deviceCount++;
    snprintf(text, sizeof(text), "Connected: %s", e.info.name);
  } else {
    deviceCount--;
    snprintf(text, sizeof(text), deviceCount > 0 ? "A device disconnected" : "Pair a BLE keyboard and mouse");
  }
  status.setText(text);
  app.screen().invalidate();
}

void setup() {
  Serial.begin(115200);
  app.begin();
  app.addInput(hid);  // the mouse pointer and key typing in the UI

  const int32_t w = static_cast<int32_t>(app.width());
  const int32_t h = static_cast<int32_t>(app.height());
  keyboard.bounds = Bounds(0, h - 170, w, 170);
  keyboard.visible = false;  // the on-screen keyboard; physical keys type too
  keyboard.manage(nameField);
  keyboard.manage(notesArea);

  slider.onChange = [](float v) {
    char text[8];
    snprintf(text, sizeof(text), "%d", static_cast<int>(v));
    sliderValue.setText(text);
  };
  static int clickCount = 0;
  button.onClick = []() {
    char text[16];
    snprintf(text, sizeof(text), "%d clicks", ++clickCount);
    clicks.setText(text);
  };
  for (int i = 0; i < 12; ++i) {
    snprintf(rowTitles[i], sizeof(rowTitles[i]), "Row %d", i + 1);
    rows[i] = ListItem<RGB565>(Bounds(16, 244 + i * 40, 208, 40), rowTitles[i]);
    list.addChild(rows[i]);
  }

  // keyboard shortcut: Ctrl+L clears the name (HID usage 0x0F = L)
  hid.onKey = [](uint8_t usage, uint8_t modifiers) {
    if (usage == 0x0F && (modifiers & (ModLeftCtrl | ModRightCtrl))) {
      nameField.setText("");
      app.screen().invalidate();
      return true;
    }
    return false;
  };

  app.screen().addWidget(status);
  app.screen().addWidget(nameField);
  app.screen().addWidget(notesArea);
  app.screen().addWidget(slider);
  app.screen().addWidget(sliderValue);
  app.screen().addWidget(button);
  app.screen().addWidget(clicks);
  app.screen().addWidget(list);
  app.screen().addFixedWidget(keyboard);  // last: on top

  bridge.addInput(bleIn);
  bridge.addOutput(hid);
  bridge.addOutput(deviceEvents);
  bridge.begin();
}

void loop() {
  bridge.loop();  // receives the keyboard and mouse events
  app.update();   // applies them and redraws
}
