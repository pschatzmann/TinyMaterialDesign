/**
 * @file kitchen-sink.ino
 * @brief One of every TinyMaterialDesign widget, laid out at 240x320 - the
 * same panel size as the ESP32 Cheap Yellow Display (ESP32-2432S028R) via
 * LCDBoardGuitionESP32_LVGL_2_4Display - so this sketch is unchanged source
 * that runs on that real hardware, and, via LCDBoardDesktopSDL, in an
 * identically-sized SDL2 window on desktop for mouse-driven testing/
 * debugging without touch hardware (see TinyGPU's basic-example.ino for the
 * same #ifdef ESP32 pattern this follows). Swap the board type below for a
 * different LCDBoard if your real panel differs - see
 * TinyGPU/Boards/LCDBoardsESP32.h for the full list/pinouts.
 *
 * There's more content here than fits 240x320 at once, so it's registered
 * as Screen's scrollable content (the default for addWidget() - see
 * Core/Screen.h): drag up/down over any non-interactive spot to scroll it.
 * statusBar, appBar and keyboard are registered via addFixedWidget()
 * instead, so they stay pinned to the top/bottom of the screen regardless
 * of scroll position. The scrollable content starts below both bars
 * (kStatusBarHeight + kAppBarHeight = y 52).
 *
 * Tapping the status bar (or "WiFi" in the drawer) opens a WifiLoginPage:
 * on an ESP32 the real WiFi is used (Esp32Wifi - the credentials are
 * stored in the flash), on the desktop a simulated one (SimulatedWifi - the
 * password of the secured networks is "demo"). The status bar's WiFi icon
 * shows the state of that connection. "Open file" in the drawer presents a
 * FileDialog over a small in-memory folder tree (see listDemoDirectory()).
 */
#include <TinyMaterialDesign.h>
#include <TinyGPU/Boards/LCDBoards.h>
#include <cstdio>
#include <map>

#if defined(ESP32)
#include <SPI.h>   // display (TinyGPU)
#include <Wire.h>  // touch (TinyGPU)
#include "TinyMaterialDesign/Wifi/WifiEsp32.h"
Esp32Wifi wifi;
#else
SimulatedWifi wifi;
#endif

// Matches LCDBoardGuitionESP32_LVGL_2_4Display's fixed 240x320 ILI9341
// panel - kept identical on desktop (LCDBoardDesktopSDL below) so this one
// layout previews accurately on both.
constexpr size_t kWidth = 240;
constexpr size_t kHeight = 320;

#ifdef ESP32
LCDBoardGuitionESP32_LVGL_2_4Display board;
#else
LCDBoardDesktopSDL board(kWidth, kHeight);
#endif
Surface<RGB565> surface(kWidth, kHeight, FontRGB565);
DeviceOutput<RGB565> display(board.display());

GestureDetector gestures;
MaterialTheme<RGB565> theme = defaultTheme<RGB565>();
Screen<RGB565> screen(theme);

// --- Status bar: date/time on the left; Bluetooth, WiFi and battery on
// the right, plus a notification bell (see StatusBar.h). The clock stays
// empty until the system time is set (e.g. via configTime() on an ESP32);
// battery/WiFi/Bluetooth show demo values - see updateStatusBar(). --------
constexpr int32_t kStatusBarHeight = StatusBar<RGB565>::kDefaultHeight;  // 24
StatusBar<RGB565> statusBar(Bounds(0, 0, kWidth, kStatusBarHeight));
StatusIconItem<RGB565> notificationBell(drawBell<RGB565>, "2");

// --- App bar, directly below the status bar ----------------------------
// Directly below the status bar and in the same color, so the two read as
// one header: the title row is top-aligned (see setup()) to sit right under
// the status line instead of centered in the bar.
constexpr int32_t kAppBarHeight = 28;
AppBar<RGB565> appBar(Bounds(0, kStatusBarHeight, kWidth, kAppBarHeight), "Kitchen Sink");
IconButton<RGB565> addButton;
IconButton<RGB565> menuButton;

// --- Navigation drawer, opened via the app bar's leading menu icon
// (presented modally, like Dialog - see setup()) --------------------------
Drawer<RGB565> navDrawer(Bounds(0, 0, 220, kHeight));
ListItem<RGB565> radiosItem(navDrawer.itemRect(0), "Radios", drawChevronRight<RGB565>);
ListItem<RGB565> countriesItem(navDrawer.itemRect(1), "Countries", drawChevronRight<RGB565>);
ListItem<RGB565> genresItem(navDrawer.itemRect(2), "Genres", drawChevronRight<RGB565>);
ListItem<RGB565> aboutItem(navDrawer.itemRect(3), "About", drawChevronRight<RGB565>);
ListItem<RGB565> wifiItem(navDrawer.itemRect(4), "WiFi", drawChevronRight<RGB565>);
ListItem<RGB565> openFileItem(navDrawer.itemRect(5), "Open file", drawChevronRight<RGB565>);

// --- Selection controls --------------------------------------------------
Checkbox<RGB565> notificationsCheckbox(Bounds(16, 60, 24, 24), true);
Label<RGB565> notificationsLabel(Bounds(48, 60, 176, 24), "Enable notifications");

// --- Text entry (both fields share one Keyboard - see setup()) -------------
TextField<RGB565> nameField(Bounds(16, 92, 208, 48), "Name", "Your name");
TextArea<RGB565> notesArea(Bounds(16, 148, 208, 90), "Notes", "Multi-line notes...");

Switch<RGB565> darkSwitch(Bounds(16, 260, 48, 28));
Label<RGB565> darkLabel(Bounds(72, 260, 150, 28), "Dark theme");

// --- Color scheme selector: exclusive-select filter chips over the named
// schemes from MaterialTheme.h (defaultTheme()/blueTheme()/greenTheme()/
// redTheme()/orangeTheme()), combined with darkSwitch above to pick that
// family's light or dark variant - see applyScheme() below. Wrapped over
// two rows (3 + 2) since all 5 don't fit one row at this width. -----------
enum class SchemeFamily { kDefault, kBlue, kGreen, kRed, kOrange };
SchemeFamily currentScheme = SchemeFamily::kDefault;
constexpr int kSchemeCount = 5;
Chip<RGB565> schemeChips[kSchemeCount] = {
    Chip<RGB565>(Bounds(16, 296, 64, 28), "Std", /*selectable=*/true, /*selected=*/true),
    Chip<RGB565>(Bounds(88, 296, 64, 28), "Blue", /*selectable=*/true),
    Chip<RGB565>(Bounds(160, 296, 64, 28), "Green", /*selectable=*/true),
    Chip<RGB565>(Bounds(16, 332, 64, 28), "Red", /*selectable=*/true),
    Chip<RGB565>(Bounds(88, 332, 64, 28), "Org", /*selectable=*/true),
};

/// Rebuilds the global `theme` from currentScheme + darkSwitch, and keeps
/// the app bar's and status bar's setColorOverride() in sync with the new
/// scheme's primary color so the header visibly reflects the choice.
void applyScheme() {
  const bool dark = darkSwitch.value();
  switch (currentScheme) {
    case SchemeFamily::kBlue:
      theme = dark ? blueDarkTheme<RGB565>() : blueTheme<RGB565>();
      break;
    case SchemeFamily::kGreen:
      theme = dark ? greenDarkTheme<RGB565>() : greenTheme<RGB565>();
      break;
    case SchemeFamily::kRed:
      theme = dark ? redDarkTheme<RGB565>() : redTheme<RGB565>();
      break;
    case SchemeFamily::kOrange:
      theme = dark ? orangeDarkTheme<RGB565>() : orangeTheme<RGB565>();
      break;
    case SchemeFamily::kDefault:
    default:
      theme = dark ? defaultDarkTheme<RGB565>() : defaultTheme<RGB565>();
      break;
  }
  appBar.setColorOverride(theme.colors.primary, theme.colors.onPrimary);
  statusBar.setColorOverride(theme.colors.primary, theme.colors.onPrimary);
  // Screen keeps its own copy of the theme (pushed into every widget at
  // registration time - see Screen::setTheme()), so reassigning the global
  // `theme` above doesn't reach it on its own; push it through explicitly.
  screen.setTheme(theme);
}

RadioGroup<RGB565> radioGroup;
RadioButton<RGB565> radioA(Bounds(16, 372, 24, 24), true);
RadioButton<RGB565> radioB(Bounds(90, 372, 24, 24));
RadioButton<RGB565> radioC(Bounds(164, 372, 24, 24));
Label<RGB565> radioALabel(Bounds(44, 372, 30, 24), "A");
Label<RGB565> radioBLabel(Bounds(118, 372, 30, 24), "B");
Label<RGB565> radioCLabel(Bounds(192, 372, 30, 24), "C");

// --- Slider ---------------------------------------------------------------
Slider<RGB565> volumeSlider(Bounds(16, 416, 160, 24), 0.0f, 100.0f, 40.0f);
Label<RGB565> volumeValueLabel(Bounds(184, 412, 40, 24), "40");

// --- Buttons: one per row pair (Filled+Tonal, Outlined+Text, Elevated
// alone) rather than 3+2, since 3 across no longer fits at this width. ----
Button<RGB565> filledButton(Bounds(16, 448, 92, 40), "Filled", ButtonVariant::kFilled);
Button<RGB565> tonalButton(Bounds(116, 448, 92, 40), "Tonal", ButtonVariant::kTonal);
Button<RGB565> outlinedButton(Bounds(16, 496, 92, 40), "Outlined", ButtonVariant::kOutlined);
Button<RGB565> textButton(Bounds(116, 496, 92, 40), "Text", ButtonVariant::kText);
Button<RGB565> elevatedButton(Bounds(16, 544, 92, 40), "Elevated", ButtonVariant::kElevated);

// --- Progress indicators ---------------------------------------------------
CircularProgressIndicator<RGB565> circularProgress(Bounds(184, 584, 40, 40), 0.0f,
                                                  /*indeterminate=*/true);
LinearProgressIndicator<RGB565> linearProgress(Bounds(16, 600, 160, 8), 0.0f, /*indeterminate=*/true);

// --- Chips -------------------------------------------------------------
Chip<RGB565> chipA(Bounds(16, 632, 90, 32), "Filter A", /*selectable=*/true, /*selected=*/true);
Chip<RGB565> chipB(Bounds(114, 632, 90, 32), "Filter B", /*selectable=*/true);

// --- Divider + card ---------------------------------------------------
Divider<RGB565> divider(Bounds(16, 672, kWidth - 32, 2));
Card<RGB565> infoCard(
    Bounds(16, 682, kWidth - 32, 140), "TinyMaterialDesign",
    "Header-only Material Design widgets, drawn with TinyGPU. Tap the + "
    "button in the app bar to open a dialog, the status bar for WiFi.");

// --- Floating action button (filled IconButton variant): a play/stop
// control that swaps icon and color on tap, the way esp32_radio's
// Start/Stop control does ---------------------------------------------
bool playing = false;
Label<RGB565> mediaLabel(Bounds(16, 830, 200, 24), "Now Playing", TypographyRole::kTitle);
IconButton<RGB565> playFab;

// --- Media card grid: image-backed, tappable tiles laid out with
// GridLayout (Core/GridLayout.h) - images are nullptr here (no HTTP/image
// decode in this demo), so each card shows a plain placeholder fill plus
// its caption. At this width GridLayout wraps to 2 columns automatically -
// no layout math needed here beyond the container width. ------------------
Label<RGB565> gridLabel(Bounds(16, 894, 200, 24), "Genres", TypographyRole::kTitle);
GridLayout genreGrid(Bounds(16, 926, kWidth - 32, 0), 90, 110);
MediaCard<RGB565> genreCards[4] = {
    MediaCard<RGB565>(genreGrid.cellRect(0), "Jazz"),
    MediaCard<RGB565>(genreGrid.cellRect(1), "Rock"),
    MediaCard<RGB565>(genreGrid.cellRect(2), "Pop"),
    MediaCard<RGB565>(genreGrid.cellRect(3), "Blues"),
};

// --- On-screen keyboard (hidden until a text field is tapped) -----------
Keyboard<RGB565> keyboard(Bounds(0, kHeight - 170, kWidth, 170));

// --- WiFi login page: replaces the content below the status bar while it
// is shown (see showWifiPage()) - it has its own title, so the app bar is
// hidden meanwhile. Shares the one Keyboard with the text fields above. ----
WifiLoginPage<RGB565> wifiPage(keyboard, screen);
std::vector<Widget<RGB565>*> hiddenForWifi;  // content hidden by showWifiPage()

// --- File selection dialog over a demo folder tree; on a real device
// listDirectory would read e.g. the SD card instead (see FileDialog.h) -----
FileDialog<RGB565> fileDialog;

// --- Snackbar: reports the file chosen in the FileDialog ---------------
Snackbar<RGB565> snackbar(Bounds(8, kHeight - 56, kWidth - 16, 48));

// --- Dialog (hidden until requested) ---------------------------------
Dialog<RGB565> infoDialog(Bounds(40, (kHeight - 160) / 2, kWidth - 80, 160), "Hello",
                          "This is a TinyMaterialDesign dialog.");
Button<RGB565> dialogCancel(Bounds(0, 0, 80, 36), "Cancel", ButtonVariant::kText);
Button<RGB565> dialogOk(Bounds(0, 0, 80, 36), "OK", ButtonVariant::kFilled);

/// Feeds the status bar's battery. A real device would report its actual
/// state here - this demo has no battery gauge, so it slowly drains a
/// simulated battery (recharging below 20%). WiFi: see updateWifiIcon().
void updateStatusBar() {
  static uint32_t lastMs = 0;
  static bool started = false;
  static int level = 80;
  static bool charging = false;
  if (started) {
    if (millis() - lastMs < 5000) return;
    if (level <= 20) charging = true;
    if (level >= 100) charging = false;
    level += charging ? 5 : -1;
  }
  started = true;  // the first call (from setup()) shows the start level
  lastMs = millis();
  statusBar.battery().setLevel(level);
  statusBar.battery().setCharging(charging);
}

/// Shows the WiFi login page in place of the regular content.
void showWifiPage() {
  if (wifiPage.visible) return;
  screen.dismissDialog();  // e.g. the drawer it was opened from
  hiddenForWifi.clear();
  for (int i = 0; i < screen.childCount(); ++i) {
    Widget<RGB565>* w = screen.child(i);
    if (w != &wifiPage && w->visible) {
      w->visible = false;
      hiddenForWifi.push_back(w);
    }
  }
  appBar.visible = false;
  wifiPage.visible = true;
  screen.setScrollOffset(0);
  wifiPage.onShow();
  screen.invalidate();
}

/// Back from the WiFi login page (connected or cancelled).
void hideWifiPage() {
  wifiPage.onHide();
  wifiPage.visible = false;
  for (Widget<RGB565>* w : hiddenForWifi) w->visible = true;
  hiddenForWifi.clear();
  appBar.visible = true;
  screen.setScrollOffset(0);
  screen.invalidate();
}

/// The demo folder tree for the FileDialog.
std::vector<FileEntry> listDemoDirectory(const std::string& dir) {
  static const std::map<std::string, std::vector<FileEntry>> tree = {
      {"/", {{"music", true}, {"books", true}, {"readme.txt", false}, {"settings.json", false}}},
      {"/music", {{"jazz", true}, {"rock.mp3", false}, {"pop.mp3", false}, {"blues.wav", false}}},
      {"/music/jazz", {{"so-what.mp3", false}, {"take-five.mp3", false}}},
      {"/books", {{"manual.pdf", false}, {"novel.epub", false}}},
  };
  auto it = tree.find(dir);
  return it != tree.end() ? it->second : std::vector<FileEntry>{};
}

void openFileDialog() {
  fileDialog.setTheme(theme);
  fileDialog.open(Bounds(8, kStatusBarHeight + 8, kWidth - 16, kHeight - kStatusBarHeight - 16), "Open file",
                  "/");
  screen.presentDialog(fileDialog.panel());  // replaces the drawer
}

/// The status bar's WiFi icon follows the WifiControl.
void updateWifiIcon() {
  const bool connected = wifi.state() == WifiControl::State::kConnected;
  statusBar.wifi().setConnected(connected);
  if (!connected) return;
#if defined(ESP32)
  statusBar.wifi().setRssi(WiFi.RSSI());
#else
  // the simulation has no RSSI of its own: use the one of the last scan
  for (const WifiNetwork& n : wifiPage.networks()) {
    if (n.ssid == wifi.ssid()) {
      statusBar.wifi().setRssi(n.rssi);
      break;
    }
  }
#endif
}

void setup() {
  Serial.begin(115200);
  board.begin();
  display.begin();
  surface.begin();

  darkSwitch.onChange = [](bool) { applyScheme(); };
  for (int i = 0; i < kSchemeCount; ++i) {
    schemeChips[i].onClick = [i]() {
      for (int j = 0; j < kSchemeCount; ++j) schemeChips[j].setSelected(j == i);
      currentScheme = static_cast<SchemeFamily>(i);
      applyScheme();
    };
  }
  applyScheme();

  statusBar.battery().setShowPercent(true);
  statusBar.bluetooth().setConnected(true);
  statusBar.onClick = []() { showWifiPage(); };  // like Android's quick settings
  statusBar.addLeft(notificationBell);
  // The bell follows the "Enable notifications" checkbox.
  notificationsCheckbox.onChange = [](bool on) { notificationBell.setVisible(on); };
  updateStatusBar();

  appBar.setTopAligned(true, /*rowHeight=*/24);  // before leading/trailingRect()
  addButton = IconButton<RGB565>(appBar.trailingRect(), drawPlus<RGB565>);
  appBar.trailing = &addButton;
  addButton.onClick = []() { screen.presentDialog(infoDialog); };

  menuButton = IconButton<RGB565>(appBar.leadingRect(), drawMenu<RGB565>);
  appBar.leading = &menuButton;
  menuButton.onClick = []() { screen.presentDialog(navDrawer); };

  radiosItem.setSelected(true);
  radiosItem.onClick = []() {
    Serial.println("Nav: Radios");
    screen.dismissDialog();
  };
  countriesItem.onClick = []() {
    Serial.println("Nav: Countries");
    screen.dismissDialog();
  };
  genresItem.onClick = []() {
    Serial.println("Nav: Genres");
    screen.dismissDialog();
  };
  aboutItem.onClick = []() {
    Serial.println("Nav: About");
    screen.dismissDialog();
  };
  wifiItem.onClick = []() { showWifiPage(); };
  openFileItem.onClick = []() { openFileDialog(); };
  navDrawer.onScrimTap = []() { screen.dismissDialog(); };
  navDrawer.addItem(radiosItem);
  navDrawer.addItem(countriesItem);
  navDrawer.addItem(genresItem);
  navDrawer.addItem(aboutItem);
  navDrawer.addItem(wifiItem);
  navDrawer.addItem(openFileItem);

  fileDialog.listDirectory = listDemoDirectory;
  fileDialog.onSelect = [](const std::string& path) {
    screen.dismissDialog();
    std::string message = "Opened " + path;
    snackbar.show(message.c_str());
    Serial.println(message.c_str());
  };
  fileDialog.onCancel = []() { screen.dismissDialog(); };

#if defined(ESP32)
  wifi.begin();  // connects with the stored credentials
#endif
  wifiPage.setWifi(&wifi);
  wifiPage.bounds = Bounds(0, kStatusBarHeight, kWidth, kHeight - kStatusBarHeight);
  wifiPage.onDone = []() { hideWifiPage(); };
  wifiPage.visible = false;

  playFab = IconButton<RGB565>(Bounds(kWidth - 72, 830, 56, 56), drawPlus<RGB565>,
                               IconButtonVariant::kFilled);
  playFab.setColorOverride(colorFromHex<RGB565>(0x2E7D32), colorFromHex<RGB565>(0xFFFFFF));
  playFab.onClick = []() {
    playing = !playing;
    playFab.setIcon(playing ? drawClose<RGB565> : drawPlus<RGB565>);
    playFab.setColorOverride(
        playing ? colorFromHex<RGB565>(0xC62828) : colorFromHex<RGB565>(0x2E7D32),
        colorFromHex<RGB565>(0xFFFFFF));
    Serial.println(playing ? "Playing" : "Stopped");
  };

  genreCards[0].onClick = []() { Serial.println("Genre tapped: Jazz"); };
  genreCards[1].onClick = []() { Serial.println("Genre tapped: Rock"); };
  genreCards[2].onClick = []() { Serial.println("Genre tapped: Pop"); };
  genreCards[3].onClick = []() { Serial.println("Genre tapped: Blues"); };

  // One Keyboard drives both fields - manage() blurs whichever one it was
  // previously targeting when you tap the other.
  keyboard.manage(nameField);
  keyboard.manage(notesArea);
  nameField.onSubmit = []() {
    Serial.print("Name submitted: ");
    Serial.println(nameField.text().c_str());
  };

  volumeSlider.onChange = [](float value) {
    char buffer[8];
    snprintf(buffer, sizeof(buffer), "%d", static_cast<int>(value));
    volumeValueLabel.setText(buffer);
  };

  filledButton.onClick = []() { Serial.println("Filled button tapped"); };
  tonalButton.onClick = []() { Serial.println("Tonal button tapped"); };
  outlinedButton.onClick = []() { Serial.println("Outlined button tapped"); };
  textButton.onClick = []() { Serial.println("Text button tapped"); };
  elevatedButton.onClick = []() { Serial.println("Elevated button tapped"); };

  dialogCancel.bounds = infoDialog.actionRect(0, 2);
  dialogOk.bounds = infoDialog.actionRect(1, 2);
  dialogCancel.onClick = []() { screen.dismissDialog(); };
  dialogOk.onClick = []() {
    Serial.println("Dialog OK tapped");
    screen.dismissDialog();
  };
  infoDialog.addAction(dialogCancel);
  infoDialog.addAction(dialogOk);

  screen.addFixedWidget(statusBar);
  screen.addFixedWidget(appBar);
  screen.addWidget(notificationsCheckbox);
  screen.addWidget(notificationsLabel);
  screen.addWidget(nameField);
  screen.addWidget(notesArea);
  screen.addWidget(darkSwitch);
  screen.addWidget(darkLabel);

  for (auto& chip : schemeChips) screen.addWidget(chip);

  radioGroup.addButton(radioA);
  radioGroup.addButton(radioB);
  radioGroup.addButton(radioC);
  screen.addWidget(radioA);
  screen.addWidget(radioB);
  screen.addWidget(radioC);
  screen.addWidget(radioALabel);
  screen.addWidget(radioBLabel);
  screen.addWidget(radioCLabel);

  screen.addWidget(volumeSlider);
  screen.addWidget(volumeValueLabel);

  screen.addWidget(filledButton);
  screen.addWidget(tonalButton);
  screen.addWidget(outlinedButton);
  screen.addWidget(textButton);
  screen.addWidget(elevatedButton);

  screen.addWidget(linearProgress);
  screen.addWidget(circularProgress);

  screen.addWidget(chipA);
  screen.addWidget(chipB);

  screen.addWidget(divider);
  screen.addWidget(infoCard);

  screen.addWidget(mediaLabel);
  screen.addWidget(playFab);

  screen.addWidget(gridLabel);
  for (auto& card : genreCards) screen.addWidget(card);

  screen.addWidget(wifiPage);  // hidden until showWifiPage()
  wifiPage.build();

  // navDrawer is NOT added here - it's presented modally via
  // screen.presentDialog(), same mechanism as infoDialog.

  // Fixed (see addFixedWidget()), so it stays docked to the screen's
  // bottom edge - and drawn on top of - the scrollable content above,
  // regardless of scroll position, instead of scrolling away with it.
  screen.addFixedWidget(snackbar);
  screen.addFixedWidget(keyboard);

  gestures.onGesture = [](GestureEvent& event) { screen.handleGesture(event); };
  gestures.isDraggable = [](int16_t x, int16_t y) { return screen.isDraggableAt(x, y); };
}

void loop() {
  const uint32_t now = millis();
  updateStatusBar();
  updateWifiIcon();
  if (wifiPage.visible && wifiPage.tick(now)) screen.invalidate();
  if (fileDialog.poll()) screen.invalidate();  // folder changed
  gestures.update(*board.touch());
  screen.update(now);
  // Screen tracks whether anything actually changed (touch input, ripple/
  // cursor-blink/progress animation) - see Screen::isDirty() - so an idle
  // frame skips both the full-screen redraw and the full-framebuffer
  // display write.
  if (screen.isDirty()) {
    screen.draw(surface);
    display.writeData(surface);
  }
}
