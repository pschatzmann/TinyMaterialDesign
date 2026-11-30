/**
 * @file status-bar.ino
 * @brief Minimal, self-contained demo of TinyMaterialDesign's `StatusBar`.
 *
 * An Android-style status bar: date/time on the left, Bluetooth, WiFi
 * strength and battery on the right - plus a few custom items added with
 * addLeft()/addRight(). The device state is simulated here; on real
 * hardware feed in the real values instead, e.g.
 *
 *   statusBar.wifi().setConnected(WiFi.status() == WL_CONNECTED);
 *   statusBar.wifi().setRssi(WiFi.RSSI());
 *   statusBar.battery().setLevel(readBatteryPercent());
 *
 * The clock uses time(nullptr): on an ESP32 call configTime() (SNTP) first
 * - until the time is valid the date/time is not shown at all. Use
 * statusBar.clock().setTimeSource() for an RTC module instead.
 *
 * Builds and runs unchanged on a real ESP32 board (see kitchen-sink.ino for
 * the board-selection pattern) and, via LCDBoardDesktopSDL, in a desktop
 * SDL2 window for mouse-driven testing without touch hardware.
 */
#include <TinyMaterialDesign.h>

App<RGB565> app(DefaultBoard);

// --- StatusBar (the control under test) --------------------------------------
StatusBar<RGB565> statusBar(app.width());

// Custom items: any Draw/Icons.h glyph (or your own painter) and/or text.
StatusIconItem<RGB565> notifications(drawBell<RGB565>, "3");  // "3 notifications", left
StatusIconItem<RGB565> vpn(drawLock<RGB565>);                 // right, before the system icons
StatusIconItem<RGB565> temperature("21C");                    // right

Label<RGB565> hint(Bounds(16, StatusBar<RGB565>::kDefaultHeight + 8, app.width() - 32, 24),
                   "Tap the status bar");

bool darkBar = false;
uint32_t lastSimulationMs = 0;
int simulationStep = 0;

void setup() {
  Serial.begin(115200);
  app.begin();

  statusBar.addLeft(notifications);
  statusBar.addRight(vpn);
  statusBar.addRight(temperature);

  statusBar.battery().setShowPercent(true);
  statusBar.bluetooth().setConnected(true);
  statusBar.wifi().setConnected(true);

  // A tap could e.g. open a quick-settings BottomSheet; here it toggles a
  // black "immersive" bar.
  statusBar.onClick = []() {
    darkBar = !darkBar;
    if (darkBar) {
      statusBar.setColorOverride(RGB565(0, 0, 0), RGB565(255, 255, 255));
    } else {
      statusBar.clearColorOverride();
    }
  };

  app.screen().addFixedWidget(statusBar);
  app.screen().addWidget(hint);
}

// Fake device state: battery drains and recharges, WiFi signal varies.
void simulate() {
  if (millis() - lastSimulationMs < 1000) return;
  lastSimulationMs = millis();
  simulationStep++;

  const int phase = simulationStep % 40;  // 20 s draining, 20 s charging
  const bool charging = phase >= 20;
  statusBar.battery().setCharging(charging);
  statusBar.battery().setLevel(charging ? (phase - 20) * 5 : 100 - phase * 5);

  statusBar.wifi().setStrength(simulationStep % 5);
  vpn.setVisible(simulationStep % 10 < 5);

  char text[8];
  snprintf(text, sizeof(text), "%dC", 18 + simulationStep % 6);
  temperature.setText(text);
}

void loop() {
  simulate();
  // Only redraws when something changed - the StatusBar reports changes
  // from its items through Widget::update() (see Screen::isDirty()).
  app.update();
}
