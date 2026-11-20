#include <Arduino.h>
#include <stdarg.h>

//for Debugging nach https://github.com/RalphBacon/224-Superior-Serial.print-statements/blob/main/README.md
#define DEBUG 1

#if DEBUG == 1
#define debug(x) Serial.print(x)
#define debugln(x) Serial.println(x)
#define debugf(x) Serial.printf(x)
#else
#define debug(x)
#define debugln(x)
#define debugf(x)
#endif

/*
  Adapted from the Adafruit and Xark's PDQ graphicstest sketch.

  See end of file for original header text and MIT license info.
*/
#include <atomic>
#include <HX711_ADC.h>
#include <AiEsp32RotaryEncoder.h>
/*******************************************************************************
 * Start of Arduino_GFX setting
 ******************************************************************************/
#include <TFT_eSPI.h> // Graphics and font library for ST7735 driver chip
#include <SPI.h>
#include "pin_config.h"
#include <Preferences.h>
#include "Free_Fonts.h"
#include <U8g2_for_TFT_eSPI.h>

#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include "time.h"
#include "coffee_wifi.h"
#include "app_state.h"
#include "coffee_web.h"
#include "coffee_ota.h"
#include "coffee_storage.h"
#include "ble_scale.h"
#include "shot_session.h"
#include "grinder_relay.h"
#include "grinder_profile_measurement.h"
#include "grinder_weight_stability.h"
#include "grinder_profile_detector.h"
#include "grinder_cycle_gate.h"
#include "grinder_output_guard.h"
#include "grinder_web_safety.h"
#include "grinder_encoder_button.h"
#include "grinder_topup_hold_button.h"
#include "grinder_target_sync.h"

#ifndef GRINDER_WEIGHT_MONITOR_LOG
#define GRINDER_WEIGHT_MONITOR_LOG 0
#endif

/*
const unsigned char PROGMEM wlandisconnected16x16 [38]  = {
0X00,0X00,
0X00,0X00,
0X00,0X00,
0X0F,0XFC,
0X3C,0X3C,
0X60,0X3E,
0XC7,0XF3,
0X1C,0XF8,
0X31,0XC8,
0X07,0XC0,
0X07,0X60,
0X0E,0X00,
0X1D,0X80,0X3B,0XC0,0X71,0X80,0X00,0X00,0X00,0X00,0X00,0X00,0X00,0X00
};
*/
// in Binaries
const unsigned char PROGMEM wlandisconnected16x16 [38]  = {
0B00000000,0B00000000,
0B00000000,0B00000000,
0B00000000,0B00000000,
0B00001111,0B11111100,
0B00111100,0B00111100,
0B01100000,0B00111110,
0B11000111,0B11110011,
0B00011100,0B11111000,
0B00110001,0B11001000,
0B00000111,0B11000000,
0B00000111,0B01100000,
0B00001110,0B00000000,
0B00011101,0B10000000,
0B00111011,0B11000000,
0B01110001,0B10000000,
0B00000000,0B00000000,
0B00000000,0B00000000,
0B00000000,0B00000000,
0B00000000,0B00000000
};

/*
const unsigned char PROGMEM wlanconnected16x16 [38] = {
0X00,0X00,
0X00,0X00,
0X00,0X00,
0X0F,0XF0,
0X3C,0X3C,
0X60,0X0E,
0XC7,0XE3,
0X1C,0X78,
0X30,0X08,0X07,0XC0,0X06,0X60,
0X00,0X00,0X01,0X80,0X03,0XC0,0X01,0X80,0X00,0X00,0X00,0X00,0X00,0X00,0X00,0X00
};
*/
// in Binaries
const unsigned char PROGMEM wlanconnected16x16 [38] = {
0B00000000,0B00000000,
0B00000000,0B00000000,
0B00000000,0B00000000,
0B00001111,0B11110000,
0B00111100,0B00111100,
0B01100000,0B00001110,
0B11000111,0B11100011,
0B00011100,0B01111000,
0B00110000,0B00001000,
0B00000111,0B11000000,
0B00000110,0B01100000,
0B00000000,0B00000000,
0B00000001,0B10000000,
0B00000011,0B11000000,
0B00000001,0B10000000,
0B00000000,0B00000000,
0B00000000,0B00000000,
0B00000000,0B00000000,
0B00000000,0B00000000
};

// for Preferences.h
#define RW_MODE false
#define RO_MODE true
#define HTTP_PORT         80

TFT_eSPI tft = TFT_eSPI();  // Invoke library, pins defined in User_Setup.h
U8g2_for_TFT_eSPI u8f;       // U8g2 font instance

unsigned long targetTime = 0;
byte red = 31;
byte green = 0;
byte blue = 0;
byte state = 0;
unsigned int colour = red << 11;
uint32_t runing = 0;


/*
Steht in pin_config.h
#define rotaryCLK 16 // Our first hardware interrupt pin is digital pin 2
#define rotaryDT 17 // Our second hardware interrupt pin is digital pin 3
#define rotarySW 18 // this is the Arduino pin we are connecting the push button to
*/
//#define rotary_VCC_PIN -1 /* 27 put -1 of Rotary encoder Vcc is connected directly to 3,3V; else you can use declared output pin for powering rotary encoder */
#define rotary_STEPS 4

volatile int encoderPos = 2; // Startposition auf Seite 0: Shot-Waage.
volatile int oldEncPos = 2; // stores the previous encoder position for change detection
volatile byte reading = 0; //somewhere to store the direct values we read from our interrupt pins before checking to see if we have moved a whole detent
// Button reading, including debounce without delay function declarations
byte oldButtonStateRotarySW = HIGH;  // assume switch open because of pull-up resistor

byte oldButtonStatebuttonMiddle = HIGH;  // assume switch open because of pull-up resistor
byte oldButtonStatebuttonRight = HIGH;
const unsigned long debounceTime = 10;  // milliseconds
unsigned long buttonPressTime;  // when the switch last changed state
boolean buttonPressedRotarySW = 0; // a flag variable
boolean buttonPressedbuttonMiddle = 0;
boolean buttonPressedbuttonRight = 0;
boolean buttonReleasedbuttonRight = 0;

int32_t rotaryIncrement = 0;
int32_t actualReadEncoder = 0;
int32_t oldReadEncoder = 0;

//instead of changing here, rather change numbers above
AiEsp32RotaryEncoder rotaryEncoder = AiEsp32RotaryEncoder(rotaryCLK, rotaryDT, rotarySW, rotary_VCC_PIN, rotary_STEPS);

HX711_ADC LoadCell(HX711_dout, HX711_sck);
// B3a: passive fresh-sample stability diagnostics; no grinder control.
static GrinderWeightStability grinderWeightStability;
static GrinderProfileMeasurement grinderProfileMeasurement;
static bool grinderPreviewProfilesDirty = false;
// B3d: recognized complete combinations request the existing HX711 tare.
// There is deliberately NO connection to the SSR or grinder controller.
static GrinderProfileDetector::Config grinderPreviewConfig()
{
  GrinderProfileDetector::Config config;
  config.previewOnly = false;
  return config;
}
static GrinderProfileDetector grinderProfilePreview(grinderPreviewConfig());
// B4a.3b: purely logical controller. No relay/GPIO connection or motor run.
static GrinderCycleGate grinderCycleGate(grinderProfilePreview);
// B4c.1: diagnostic output veto. It has NO connection to grinder_relay.cpp,
// and even a positive permitted() result can never energize GPIO16.
static GrinderOutputGuard grinderOutputGuard;
// WebSocket callbacks run on the AsyncWebServer task. Only loop() may
// mutate GrinderCycleGate. Publish a single consistent, atomic snapshot
// for WebUI command admission and queue a one-way abort request.
static std::atomic<uint32_t> grinderWebSafetySnapshot{0};
static std::atomic<bool> grinderWebAbortRequested{false};
static void publishGrinderWebSafetySnapshot() {
  const uint32_t snapshot = static_cast<uint32_t>(grinderCycleGate.state()) |
      (grinderCycleGate.cycleConsumed() ? 0x100UL : 0UL);
  grinderWebSafetySnapshot.store(snapshot, std::memory_order_release);
}
// B4a.3b: classify clicks non-blockingly; long press starts only a logical run.
static GrinderEncoderButton grinderEncoderButton;
static GrinderTopupHoldButton grinderTopupHoldButton;
// Debounced presentation only; the motor request still uses the raw safety gate.
static bool grinderTopupFooterVisible = false;
// Temporary B4a.3b test switch, NOT a motor/SSR enable.
static constexpr bool kEnableGrinderSimulationLongPress = true;
static bool grinderTargetSyncPending = false;
static bool grinderPreviewAutoEnabled = false;
static int grinderPreviewManualSelection = -1;
static GrinderProfileDetector::State grinderPreviewLastState = GrinderProfileDetector::State::Fault;
static int grinderPreviewLastProfile = -2;
// Distinguish the detector's own one-shot auto-tare from a user/wizard tare.
static bool grinderDetectorTareInProgress = false;
static bool grinderExplicitManualTare = false;
#if GRINDER_WEIGHT_MONITOR_LOG
static uint32_t lastGrinderWeightLogMs = 0;
#endif

AsyncWebServer server(HTTP_PORT);
//AsyncWebSocket ws("/ws");


AppState appState;
static unsigned long lastWebStateBroadcastMs = 0;
static unsigned long lastWebShotTelemetryBroadcastMs = 0;
static unsigned long lastWebWeightBroadcastMs = 0;
static float lastWebBroadcastWeightG = 0.0f;
static bool hasWebBroadcastWeight = false;
static const unsigned long WEB_STATE_FULL_BROADCAST_INTERVAL_MS = 1000;
static const unsigned long WEB_STATE_WEIGHT_BROADCAST_MIN_INTERVAL_MS = 200;
static const unsigned long WEB_STATE_SHOT_BROADCAST_INTERVAL_MS = 200;
static const float WEB_STATE_WEIGHT_BROADCAST_DELTA_G = 0.1f;





// ############################
// Menu declarations
// ############################
bool pageEntered = true;
byte selectedST;
static constexpr byte SIEBTRAEGER_COUNT = 4;
static constexpr uint8_t SIEBTRAEGER_NAME_MAX_CHARS = 16;
String siebtraeger[SIEBTRAEGER_COUNT] = {"Bodenloser ST         ", "1er-Siebtraeger        ", "2er-Siebtraeger        ", "Custom-ST              "};
byte selectedGefaess;
String gefaess[] = {"Gefaess 1             ", "Gefaess 2             ", "Gefaess 3             ", "Gefaess 4             "};
String menuentryTageReinigung;

static const byte PAGE_WIFI_NETWORK = 22;
static const byte PAGE_WIFI_SETUP_START = 24;
static const byte PAGE_WIFI_SETUP_ACTIVE = 25;
static const byte PAGE_WIFI_SETUP_SAVED = 26;
static const byte HMI_PAGE_COUNT = 27;

bool hmiWifiSetupWaitingForSave = false;
uint32_t hmiWifiSetupRevisionAtStart = 0;

static String fitHmiText(String text, uint8_t width = 24)
{
  text.trim();
  if (text.length() > width) {
    if (width > 3) {
      text = text.substring(0, width - 3) + "...";
    } else {
      text = text.substring(0, width);
    }
  }
  while (text.length() < width) {
    text += ' ';
  }
  return text;
}

static String trimSiebtraegerName(byte index)
{
  if (index >= SIEBTRAEGER_COUNT) {
    return String();
  }
  String name = siebtraeger[index];
  name.trim();
  return name;
}

static String sanitizeSiebtraegerName(String name)
{
  name.trim();
  name.replace("\r", " ");
  name.replace("\n", " ");
  while (name.indexOf("  ") >= 0) {
    name.replace("  ", " ");
  }
  if (name.length() > SIEBTRAEGER_NAME_MAX_CHARS) {
    name = name.substring(0, SIEBTRAEGER_NAME_MAX_CHARS);
    name.trim();
  }
  return name;
}

static void setSiebtraegerDisplayName(byte index, String name)
{
  if (index >= SIEBTRAEGER_COUNT) {
    return;
  }
  name = sanitizeSiebtraegerName(name);
  if (name.length() == 0) {
    name = String("Siebtraeger ") + String(index + 1);
  }
  siebtraeger[index] = fitHmiText(name);
}

static void syncSiebtraegerMenuItems();

static void normaliseSiebtraegerNamesForHmi()
{
  for (byte i = 0; i < SIEBTRAEGER_COUNT; ++i) {
    setSiebtraegerDisplayName(i, siebtraeger[i]);
  }
  syncSiebtraegerMenuItems();
}

static constexpr uint16_t DISPLAY_TIMEOUT_OFF_MINUTES = 0;
static constexpr uint16_t DISPLAY_TIMEOUT_DEFAULT_MINUTES = 10;

static bool isAllowedDisplayTimeoutMinutes(uint16_t minutes)
{
  return minutes == DISPLAY_TIMEOUT_OFF_MINUTES ||
         minutes == 1 ||
         minutes == 5 ||
         minutes == 10 ||
         minutes == 30;
}

static uint16_t normaliseDisplayTimeoutMinutes(uint16_t minutes)
{
  return isAllowedDisplayTimeoutMinutes(minutes) ? minutes : DISPLAY_TIMEOUT_DEFAULT_MINUTES;
}

static int hexValue(char c)
{
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

static String urlDecode(String encoded)
{
  String decoded;
  decoded.reserve(encoded.length());
  for (size_t i = 0; i < encoded.length(); ++i) {
    const char c = encoded.charAt(i);
    if (c == '%' && i + 2 < encoded.length()) {
      const int hi = hexValue(encoded.charAt(i + 1));
      const int lo = hexValue(encoded.charAt(i + 2));
      if (hi >= 0 && lo >= 0) {
        decoded += static_cast<char>((hi << 4) | lo);
        i += 2;
        continue;
      }
    }
    decoded += (c == '+') ? ' ' : c;
  }
  return decoded;
}

byte pageID = 0;
byte newPageID = 0;
ScaleUiMode scaleUiMode = SCALE_UI_MODE_SINGLE_DOSE;
const String headerOfPageID[] =
{ "Single-Dose-Waage        ",   // 0
  "Einstellungen             ",  // 1
  "Siebtraeger               ",  // 2
  "Shot-Waage                 ", // 3
  "Soll einstellen            ",   // 4
  "Gefaess messen 1/4       " ,  // 5
  "Kalibrieren 1/3          ",   // 6
  "Autodetect               ",        // 7
  "Pflege/Daten             ",        // 8
  "Gefaess messen 2/4       ",        // 9
  "Kalibrieren 2/3          ",        // 10
  "Reinigung Muehle         ",   // 11
  "Reinigung Kaffeem.       ",   // 12
  "Filterwechsel            ",   // 13
  "Pflege/Daten             ",   // 14  
  "Gefaess messen 3/4       ",   // 15
  "Kalibrieren 3/3          ",   // 16
  "Reinigung Muehle         ",   // 17
  "Reinigung Kaffeem.       ",   // 18
  "Filterwechsel            ",   // 19
  "Mahlgewicht              ",   // 20
  "Anzahl Shots             ",   // 21
  "WLAN / Netzwerk          ",   // 22
  "Gefaess messen 4/4       ",   // 23
  "WLAN-Setup aktiv         ",   // 24
  "WLAN-Setup aktiv         ",   // 25
  "WLAN gespeichert         "    // 26
};

String menuItemsOfPage[HMI_PAGE_COUNT][4] =
{  // Menu 0                      Menu 1                                 Menu 2                           Menu 3                               Page ID
  {"Einstellungen            ",  siebtraeger[selectedST],               "Shot                    ",       "Soll:              "},                   //0
  {"Gefaess messen         ",    "Kalibrieren               ",          "Autodetect            "        , "Pflege/Daten       "},               //1
  {"Bodenloser ST         ",     "1er-Siebtraeger         ",            "2er-Siebtraeger",                "Custom-ST          "},               //2
  {"                           ","                           ",         "                           ",    "                           "},       //3
  {"Einstellungen            ",  siebtraeger[selectedST],               "Shot                    ",       "Soll:              "},               //4
  {"Gefaess 1                ",  "Gefaess 2                         ",  "Gefaess 3              ",        "Gefaess 4            "},        //5
  {"Tarieren                 ",  "                              ",      "                              ", "                            "},      //6
  {"An                        ",  "Aus                         ",       "                              ", "                            "},      //7
  {"Reinigung Muehle    ",       "Reinigung Kaffeem.        ",          "Filterwechsel         ",         "Daten                  "},       //8
  {gefaess[selectedGefaess],     "Tarieren                   ",         "                              ", "                            "},      //9
  {"Gewicht aufl.       ",       "Gewicht:      ",                      "                              ", "                            "},      //10
  {menuentryTageReinigung   ,    "Reset                       ",        "                              ", "                            "},      //11
  {menuentryTageReinigung   ,    "Reset                       ",        "                              ", "                            "},      //12
  {menuentryTageReinigung   ,    "Reset                       ",        "                              ", "                            "},      //13
  {"Mahlgewichte         ",      "Shots                             ",  "WLAN/Netzwerk             ", "                            "},      //14
  {gefaess[selectedGefaess],     "Gefaess aufl.             ",          "                              ", "                            "},      //15
  {"Kalibrieren ok      ",       "OK                         ",         "                              ", "                            "},      //16
  {"Muehle reset?       ",       "OK                         ",         "                              ", "                            "},      //17
  {"Kaffeem. reset?     ",       "OK                         ",         "                              ", "                            "},      //18
  {"Filterwechsel reset?  ",     "OK                         ",         "                              ", "                            "},      //19
  {"Gesamt               ",      "Seit Reinigung                    ",  "OK                         ",    "                            "},      //20
  {"Gesamt               ",      "Seit Reinigung                    ",  "OK                         ",    "                            "},      //21
  {"SSID:                 ",     "                           ",        "IP:                         ",       "Setup starten          "},      //22
  {gefaess[selectedGefaess],     "Gefaess gemessen        ",            "OK                         ",    "                            "},      //23
  {"WLAN-Setup aktiv        ",      "WLAN: Waagen-Setup     ",             "Browser:192.168.4.1   ",       "Zurueck/Home: stoppen  "},      //24
  {"Mit Handy verbinden:",       "WLAN: Waagen-Setup     ",             "Browser: 192.168.4.1   ",       "Weiter                 "},      //25
  {"WLAN-Daten gespeich.",       "Neustart noetig        ",             "Neues WLAN aktiv       ",       "Beenden + Neustart     "},      //26
  
};   

static void syncSiebtraegerMenuItems()
{
  for (byte i = 0; i < SIEBTRAEGER_COUNT; ++i) {
    menuItemsOfPage[2][i] = siebtraeger[i];
  }
  menuItemsOfPage[0][1] = siebtraeger[selectedST];
  menuItemsOfPage[4][1] = siebtraeger[selectedST];
}

//pageID                                            0  1  2  3  4  5  6  7  8  9  10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25 26
const byte footerOfPageID[] =                      {0, 1, 1, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};                      // es gibt zwei unterschiedliche Footer, die dargestellt werden können
const byte firstMenuItemOnPage[] =                 {0, 0, 0, 4, 3, 0, 0, 0, 0, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 2, 2, 3, 2, 4, 3, 3};                 //  bei 4 wird der Curser nicht dargestellt
const byte lastMenuItemOnPage[] =                  {3, 3, 3, 4, 3, 3, 0, 1, 3, 1, 1, 1, 1, 1, 2, 1, 1, 1, 1, 1, 2, 2, 3, 2, 4, 3, 3};
byte highlightedMenuItemWhenEnteringPage[] =       {2, 0, 0, 4, 3, 1, 0, 0, 0, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 2, 2, 3, 2, 4, 3, 3};      // Wenn eine Seite betreten wird, wird der Cursor neben dieses Element gesetzt
const bool actualWeightDisplayed[] =               {1, 0, 0, 0, 1, 0, 1, 0, 0, 1, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0};            // Wird das Ist-Gewicht auf der Seite dargestellt? 0=Nein, 1=Ja
const bool setWeightDisplayed[] =                  {1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
const bool setWeightCalibrationdisplayed[] =       {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
const bool buttonMiddleActiveOnPage[] =            {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
const int parentPageOfPageID[] =                   {0, 0, 0, 0, 0, 1, 1, 1, 1, 5, 6, 8, 8, 8, 8, 9, 10,11,12,13,14,14,14,15,22,24,24};
const bool changeOfEncoderPosChangesMenuItem[] =   {1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};     // Auf den Seiten 4: Sollgewicht und 10: Kalibrieren,bekanntes Gewicht ändert der Encoder das Gewicht
const bool dateTimeDisplayed[] =                   {1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
const bool timeTillCleanMuehleDisplayed[] =        {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0};
const bool timeTillCleanKaffeemDisplayed[] =       {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0};
const bool timeTillChangeFilterDisplayed[] =       {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0};
const bool warnungenDisplayed[]=                   {1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 0, 0, 0, 1, 0, 0, 0};
bool  callFunctionOfPage[HMI_PAGE_COUNT] =         {0};
bool  callOfFunctionTerminated = 0;                                                          // pageEntered soll erst nach Beendigung der aufgerufenen Funktion auf 1 gestellt werden.
bool  encoderPosChanged = false;

const byte nextPageFromPageMenuCombi[HMI_PAGE_COUNT][5] =                                 // Abhängig von pageID und encPosition
{ // M1  M2  M3  M4   Page ID
  {  1,  2,  3,  4, 0},  //0
  {  5,  6,  7,  8, 0},  //1
  {  0,  0,  0,  0, 0},  //2
  {  3,  3,  3,  3, 3},  //3
  {  0,  0,  0,  0, 0},  //4
  {  9,  9,  9,  9, 0},  //5
  { 10,  0,  0,  0, 0},  //6
  {  0,  0,  0,  0, 0},  //7
  { 11, 12, 13, 14, 0},  //8
  {  0, 15,  0,  0, 0},  //9
  {  0, 16,  0,  0, 0},  //10
  {  0, 17,  0,  0, 0},  //11
  {  0, 18,  0,  0, 0},  //12
  {  0, 19,  0,  0, 0},  //13
  { 20, 21, 22,  0, 0},  //14
  {  0, 23,  0,  0, 0},  //15
  {  0,  0,  0,  0, 0},  //16
  {  0,  0,  0,  0, 0},  //17
  {  0,  0,  0,  0, 0},  //18
  {  0,  0,  0,  0, 0},  //19
  {  0,  0,  0,  0, 0},  //20
  {  0,  0,  0,  0, 0},  //21
  {  0,  0,  0, 24, 0},  //22
  {  0,  0,  0,  0, 0},  //23
  { 24, 24, 24, 24,24},  //24
  { 25, 25, 25, 25,25},  //25
  {  0,  0,  0, 26, 0}   //26
};

unsigned long timePageEntered = 0;
unsigned long timeEncoderPosChanged = 0;
bool ifPathEncoderPosChanged = 0;
bool ifPathPageEntered = 0;
const int timeToRefreshTFT = 5;
float weightGefaess[4] = {69.2, 400, 400, 400};
float weightST[4] = {458.7, 546.9, 606.8, 300.0};
float weightTrichter[4] = {100.4, 100.4, 60.9, 60.9};
float setWeightST[4] = {8.4, 8.4, 16.0, 15.0};
float oldsetWeightST[4] = {8.4, 8.4, 16.0, 15.0};
char setWeightSTAsChar[9] = {0};
String setWeightSTAsString;
float actualWeight = 5;
char actualWeightAsChar[9] = {0};
String actualWeightAsString;
String oldActualWeightAsString;

// Eigener ruhiger Gewichtspfad fuer die Shot-Waage. Die Single-Dose-Logik
// arbeitet weiterhin mit actualWeight; BLE, Shot-Erkennung und Shot-Anzeige
// verwenden im Shot-Modus diesen geglaetteten Pfad.
static float shotWeightFiltered = 0.0f;
static bool shotWeightFilterInitialized = false;
static constexpr float SHOT_FILTER_ALPHA = 0.12f;
static constexpr float SHOT_FILTER_CATCHUP_ALPHA = 0.32f;
static constexpr float SHOT_FILTER_CATCHUP_DELTA_G = 4.0f;

static bool oldBleStartedDisplayed = false;
static bool oldBleAdvertisingDisplayed = false;
static bool oldBleConnectedDisplayed = false;
static bool bleHeaderStatusInitialised = false;
static bool oldSetupApActiveDisplayed = false;
static bool setupApHeaderStatusInitialised = false;

static uint32_t oldShotDisplayTenths = UINT32_MAX;
static int32_t oldShotDisplayWeightTenths = INT32_MIN;
static int32_t oldShotDisplayFlowTenths = INT32_MIN;
static CoffeeShotSessionState oldShotDisplayState = CoffeeShotSessionState::Idle;
static bool oldShotDisplayArmed = false;
static bool oldShotDisplayRunning = false;
static bool oldShotDisplayCompleted = false;
static bool shotDisplayInitialised = false;
static bool shotBackgroundLockDisplayed = false;
static uint32_t oldShotBackgroundTenths = UINT32_MAX;
static int32_t oldShotBackgroundWeightTenths = INT32_MIN;
static int32_t oldShotBackgroundFlowTenths = INT32_MIN;
static char oldShotBackgroundTimeText[11] = {0};
static char oldShotBackgroundWeightText[8] = {0};
static char oldShotBackgroundFlowText[9] = {0};

#ifndef BLE_SCALE_START_DELAY_MS
#define BLE_SCALE_START_DELAY_MS 5000UL
#endif
static constexpr uint32_t kBleScaleStartDelayMs = BLE_SCALE_START_DELAY_MS;
static bool bleScaleStartAttempted = false;
static uint32_t lastBleLogSequenceCopied = UINT32_MAX;
char setWeightCalibrationAsChar[9] = {0};
String setWeightCalibrationAsString;

float encoderIncrement = 0;
const float minWeightST = 5.0;
const float maxWeightST = 25.0;
float calFactor = 1;
float setWeightCalibration = 200.0;
float oldsetWeightCalibration = 200.0;
const float minWeightCalibration = 1.0;
const float maxWeightCalibration = 800.0;
int menuItemPos = 2;                                                 // startet auf Shot im Root-Menue
bool autoDetect = 0;
bool webWizardActive = false;
bool webWizardAutodetectPaused = false;
bool webWizardPreviousAutodetect = false;
bool oldAutoDetect = 0;
float oldWeightAutoDetect = 0;
float weightToCompareAutoDetect = 0;
unsigned long lastTimeAutodetectPlace = 0;
unsigned long lastTimeAutodetectLift = 0;
const unsigned long AUTO_DETECT_SETTLE_MS = 500;
const unsigned long AUTO_DETECT_POST_TARA_SETTLE_MS = 500;
bool singleDoseAutomationResumePending = false;
unsigned long singleDoseAutomationResumeRequestedMs = 0;
const float AUTO_DETECT_PLACE_THRESHOLD_G = 40.0f;
const float AUTO_DETECT_LIFT_THRESHOLD_G = 30.0f;
const float AUTO_DETECT_GEFAESS_TOLERANCE_G = 2.0f;
const float SAVE_MIN_DOSE_G = 0.05f;
bool foundGefaess = false;
bool foundSelectedST = false;

bool ifPathAutoDetectPlace = false;
bool ifPathAutoDetectLift = false;

bool measurementAutoDetectReady = true;
bool ifpathSTWasLifted = false;
bool ifpathGefaessWasLifted = false;
unsigned long lastTimeSTWasLifted = 0;
unsigned long lastTimeGefaessWasLifted = 0;
unsigned long delayTimeSTWasLifted = 500;
unsigned long delayTimeGefaessWasLifted = 500;

enum class AutoDetectState : uint8_t {
  Idle,
  WaitPlaceSettle,
  WaitLiftSettle,
  WaitPostTara,
  WaitSecondPostTara
};

AutoDetectState autoDetectState = AutoDetectState::Idle;
bool autoDetectPostTaraPending = false;
bool autoDetectPostTaraSecondTara = false;
bool autoDetectPostTaraSaveReady = false;
unsigned long lastTimeAutoDetectPostTara = 0;

// Autodetect-/Save-Zielzustand:
// - Autodetect EIN: Nur ein erkanntes, bekanntes Gefaess darf nach Auto-Tara Save freigeben.
// - Unbekannte Lasten geben Save nicht frei.
// - Abheben einer Last sperrt Save sofort, tariert automatisch und laesst Save gesperrt.
// - Nach jedem Auto-Tara wird kurz gewartet, damit actualWeight auf den neuen Nullpunkt einschwingen kann.
// - Autodetect AUS: Manuelles Tara gibt Save frei; Abheben sperrt Save und tariert automatisch.

bool statusSwitchSaveWeightFell = 0;
bool statusSwitchSaveWeightRose = 0;
bool statuscompareWeight = 0;
bool loadCellInitializing = false;
volatile bool taraRequest = false;
unsigned long lastTimeTFTActualWeight = 0;
int delayTimeTFTActualWeight = 50;

bool ifpathWifi = 0;
bool ifpathWifiLogo = 0;
bool statuswlanConnected = 0;
bool oldstatuswlanConnected = 0;
uint8_t statuswlanSignalLevel = 0;
uint8_t oldstatuswlanSignalLevel = 255;

float startWeightGrinding = 0;
float stopWeightGrinding = 0;
float groundWeightForever = 0;
float groundWeightForeverDisplayed = 0;
float groundWeightSinceClean = 0;
float groundWeightSinceCleanDisplayed = 0;
float groundWeightSinceMachineClean = 0;
float groundWeightSinceFilterChange = 0;
unsigned long lastTimeGrindingMeasurement = 0; 
bool ifPathGrindingMeasurement = 0;
int delayTimeGrindingMeasurement = 450;

uint32_t shotCounterForever = 0;
uint32_t shotCounterSinceClean = 0;
uint32_t shotCounterSinceMachineClean = 0;
uint32_t shotCounterSinceFilterChange = 0;
uint32_t lastTimeMuehlenReinigungNTP = 0;
uint32_t lastTimeKaffeemReinigungNTP = 0;
uint32_t lastTimeFilterWechselNTP    = 0;
static constexpr uint32_t DEFAULT_DELAY_TIME_MUEHLEN_REINIGUNG = 2419200;   // 4 Wochen in Sekunden
static constexpr uint32_t DEFAULT_DELAY_TIME_KAFFEEM_REINIGUNG = 864000;    // 10 Tage in Sekunden
static constexpr uint32_t DEFAULT_DELAY_TIME_FILTER_WECHSEL = 7257600;      // 12 Wochen in Sekunden
uint32_t delayTimeMuehlenReinigung = DEFAULT_DELAY_TIME_MUEHLEN_REINIGUNG;
uint32_t delayTimeKaffeemReinigung = DEFAULT_DELAY_TIME_KAFFEEM_REINIGUNG;
uint32_t delayTimeFilterWechsel = DEFAULT_DELAY_TIME_FILTER_WECHSEL;
bool maintenanceMuehleEnabled = true;
bool maintenanceKaffeemEnabled = true;
bool maintenanceFilterEnabled = true;
bool displayMuehleReinigen = 0;
bool olddisplayMuehleReinigen = 0;
bool displayKaffeemReinigen = 0;
bool olddisplayKaffeemReinigen = 0;
bool displayFilterwechseln = 0;
bool olddisplayFilterwechseln = 0;
int anzahlWarnungen=0;
uint8_t oldanzahlWarnungenDisplayed = 0;

int tageBisMuehlenReinigung = 0;
int tageBisKaffeemReinigung = 0;
int tageBisFilterwechsel = 0;


//uint32_t timeBisMuehlenReinigung = 0;
int oldTimeBisMuehlenReinigungSS = 0;
int oldTimeBisMuehlenReinigungMM = 0;
int oldTimeBisMuehlenReinigungHH = 0;
int oldTimeBisMuehlenReinigungDD = 0;

long timeTillMuehlenClean = 0;
bool display_BisOderSeit_MuehlenClean = 0;
bool oldDisplay_BisOderSeit_MuehlenClean = 0;

//uint32_t timeBisKaffeemReinigung = 0;
int oldTimeBisKaffeemReinigungSS = 0;
int oldTimeBisKaffeemReinigungMM = 0;
int oldTimeBisKaffeemReinigungHH = 0;
int oldTimeBisKaffeemReinigungDD = 0;

long timeTillKaffeemClean = 0;
bool display_BisOderSeit_KaffeemClean = 0;
bool oldDisplay_BisOderSeit_KaffeemClean = 0;

//uint32_t timeBisFilterwechsel = 0;
int oldTimeBisFilterWechselSS = 0;
int oldTimeBisFilterWechselMM = 0;
int oldTimeBisFilterWechselHH = 0;
int oldTimeBisFilterWechselDD = 0;

long timeTillFilterChange = 0;
bool display_BisOderSeit_FilterChange = 0;
bool oldDisplay_BisOderSeit_FilterChange = 0;


uint16_t displayTimeoutMinutes = DISPLAY_TIMEOUT_DEFAULT_MINUTES;
unsigned long delayTimeDisplayOff = 600000;                      // Display ausschalten nach 10 Minuten
unsigned long lastActionAgainstDisplayOff = 0;
bool displayOff = 0;
float oldWeightDisplayOff = 0;

bool statusReadyToSave = 0;
float lastDoseWeightCandidate = 0.0f;

tm timeinfo;
time_t now;
static constexpr time_t MIN_VALID_EPOCH = 1700000000;

static bool readLocalTimeStable(tm& out)
{
  const time_t currentEpoch = time(nullptr);
  if (currentEpoch < MIN_VALID_EPOCH) {
    return false;
  }

  return localtime_r(&currentEpoch, &out) != nullptr;
}
const char* NTP_SERVER = "de.pool.ntp.org";
const char* TZ_INFO    = "CET-1CEST-2,M3.5.0/02:00:00,M10.5.0/03:00:00";  // enter your time zone (https://remotemonitoringsystems.ca/time-zone-abbreviations.php)
//const long  gmtOffset_sec = 7200;
//const int   daylightOffset_sec = 3600;
unsigned long epocheTimeStamp;
String timeHHMMSS;
String timeDDMMYY;
char timeCharDate[20];
int oldweekday = 10;
const char dayNames[7][10]={"So","Mo","Di","Mi","Do","Fr","Sa"};
char timeCharHH[8];
char timeCharMM[8];
char timeCharSS[8];
int oldtimeHH = 100;
int oldtimeMM = 100;
int oldtimeSS = 100;

bool stopWatchRunning = 0;
unsigned long elapsedTimeStopWatch = 0;
unsigned long oldElapsedTimeStopWatch = 0;
unsigned long stopTimeStopWatch = 0;
unsigned long startTimeStopWatch = 0;
int stopWatchZehntel = 0;
int stopWatchSS = 0;
int stopWatchMM = 0;
int stopWatchHH = 0;
int oldStopWatchZehntel = 0;
int oldStopWatchSS = 100;
int oldStopWatchMM = 100;
int oldStopWatchHH = 100;
//String stopWatchAsString;

const unsigned long MS_PER_TENTH = 100UL;
const unsigned long MS_PER_SEC = 1000UL;
const unsigned long MS_PER_MIN = 60UL * MS_PER_SEC;
const unsigned long MS_PER_HOUR = 60UL * MS_PER_MIN;


Preferences preferences;


// ----------------------------------------------------------------------------
// Connecting to the WiFi network
// ----------------------------------------------------------------------------

void initWiFi() {
  coffeeWifiBegin();
  debug("WiFi connect started: ");
  debugln(coffeeWifiStatusSummary());
}

void WiFiStationConnected(WiFiEvent_t event, WiFiEventInfo_t info){
  debugln("Connected to AP successfully!");
}

void WiFiGotIP(WiFiEvent_t event, WiFiEventInfo_t info){
  debug("WiFi connected with ");
  debugln(coffeeWifiStatusSummary());
  debug("IP address: ");
  debugln(WiFi.localIP());
  coffeeWifiMarkConnected();
}

void WiFiStationDisconnected(WiFiEvent_t event, WiFiEventInfo_t info){
  debugln("Disconnected from WiFi access point");
  debug("WiFi lost connection. Reason: ");
  debugln(info.wifi_sta_disconnected.reason);
  debugln("Trying to Reconnect");
  coffeeWifiReconnect();
}

// ----------------------------------------------------------------------------
// Web server initialization
// ----------------------------------------------------------------------------

static int32_t secondsUntilMaintenanceDue(uint32_t lastDoneEpoch, uint32_t intervalSeconds, time_t nowEpoch)
{
  int64_t dueEpoch = static_cast<int64_t>(lastDoneEpoch) + static_cast<int64_t>(intervalSeconds);
  int64_t seconds = dueEpoch - static_cast<int64_t>(nowEpoch);

  if (seconds > 2147483647LL) return 2147483647L;
  if (seconds < -2147483647LL) return -2147483647L;
  return static_cast<int32_t>(seconds);
}

static uint8_t wifiSignalLevelFromRssi(int32_t rssiDbm)
{
  if (rssiDbm >= -55) return 4;
  if (rssiDbm >= -67) return 3;
  if (rssiDbm >= -75) return 2;
  if (rssiDbm >= -83) return 1;
  return 0;
}

static const char* wifiSignalLabelFromLevel(uint8_t level)
{
  switch (level) {
    case 4: return "sehr gut";
    case 3: return "gut";
    case 2: return "mittel";
    case 1: return "schwach";
    default: return "sehr schwach";
  }
}

static void resetShotWeightFilter(float weightG = 0.0f)
{
  shotWeightFiltered = isfinite(weightG) ? weightG : 0.0f;
  shotWeightFilterInitialized = true;
}

static float updateShotWeightFilter(float weightG)
{
  const float input = isfinite(weightG) ? weightG : 0.0f;
  if (!shotWeightFilterInitialized) {
    resetShotWeightFilter(input);
    return shotWeightFiltered;
  }

  const float delta = fabsf(input - shotWeightFiltered);
  const float alpha = delta >= SHOT_FILTER_CATCHUP_DELTA_G
                        ? SHOT_FILTER_CATCHUP_ALPHA
                        : SHOT_FILTER_ALPHA;
  shotWeightFiltered += (input - shotWeightFiltered) * alpha;
  if (shotWeightFiltered > -0.05f && shotWeightFiltered < 0.05f) {
    shotWeightFiltered = 0.0f;
  }
  return shotWeightFiltered;
}

static float currentScaleDisplayWeight()
{
  const CoffeeShotSessionStatus shot = coffeeShotSessionStatus(millis());
  return (scaleUiMode == SCALE_UI_MODE_SHOT || shot.running)
           ? shotWeightFiltered
           : actualWeight;
}

static void updateCoffeeAppStateFromGlobals()
{
  const uint32_t nowMs = millis();
  const CoffeeShotSessionStatus shot = coffeeShotSessionStatus(nowMs);

  appState.weight.actual_g = currentScaleDisplayWeight();
  appState.weight.set_g = setWeightST[selectedST];
  appState.weight.stable = grinderWeightStability.isStable(nowMs);

  appState.status.save_ready = statusReadyToSave;
  if (statusReadyToSave) {
    appState.status.mode = APP_STATUS_SAVE_READY;
  } else if (shot.running) {
    appState.status.mode = APP_STATUS_MEASURING;
  } else if (appState.weight.stable) {
    appState.status.mode = APP_STATUS_STABLE;
  } else {
    appState.status.mode = APP_STATUS_IDLE;
  }

  // Die alte Stopwatch-Struktur bleibt vorerst als kompatibler Alias erhalten.
  // Inhaltlich stammt sie jetzt aus der automatischen Shot-Session.
  appState.stopwatch.ms = shot.elapsed_ms;
  appState.stopwatch.running = shot.running;

  appState.shot.session_id = shot.session_id;
  appState.shot.state = coffeeShotSessionStateName(shot.state);
  appState.shot.armed = shot.armed;
  appState.shot.running = shot.running;
  appState.shot.completed = shot.completed;
  appState.shot.elapsed_ms = shot.elapsed_ms;
  appState.shot.current_weight_g = shot.current_weight_g;
  appState.shot.peak_weight_g = shot.peak_weight_g;
  appState.shot.final_weight_g = shot.final_weight_g;
  appState.shot.current_flow_g_s = shot.current_flow_g_s;
  appState.shot.sample_count = shot.sample_count;
  appState.shot.sample_buffer_full = shot.sample_buffer_full;

  appState.selection.siebtraeger = selectedST;
  for (byte i = 0; i < SIEBTRAEGER_COUNT; ++i) {
    appState.selection.siebtraeger_names[i] = trimSiebtraegerName(i);
  }
  appState.selection.gefaess = selectedGefaess;
  appState.selection.autodetect = autoDetect;

  for (byte i = 0; i < SIEBTRAEGER_COUNT; ++i) {
    appState.grinder_profiles.portafilter_g[i] = weightST[i];
    appState.grinder_profiles.funnel_g[i] = weightTrichter[i];
  }
  appState.calibration.set_weight_g = setWeightCalibration;
  appState.calibration.factor = calFactor;
  for (int i = 0; i < 4; ++i) {
    appState.gefaesse.weights_g[i] = weightGefaess[i];
  }

  appState.stats.ground.total_g = groundWeightForever;
  appState.stats.ground.since_grinder_clean_g = groundWeightSinceClean;
  appState.stats.ground.since_machine_clean_g = groundWeightSinceMachineClean;
  appState.stats.ground.since_filter_change_g = groundWeightSinceFilterChange;

  appState.stats.shots.total = shotCounterForever;
  appState.stats.shots.since_grinder_clean = shotCounterSinceClean;
  appState.stats.shots.since_machine_clean = shotCounterSinceMachineClean;
  appState.stats.shots.since_filter_change = shotCounterSinceFilterChange;

  time_t currentEpoch = time(nullptr);
  bool timeValid = currentEpoch > 1600000000;

  appState.maintenance.grinder_clean_due = maintenanceMuehleEnabled && displayMuehleReinigen;
  appState.maintenance.machine_clean_due = maintenanceKaffeemEnabled && displayKaffeemReinigen;
  appState.maintenance.filter_change_due = maintenanceFilterEnabled && displayFilterwechseln;
  appState.maintenance.grinder_seconds_to_due = timeValid ? secondsUntilMaintenanceDue(lastTimeMuehlenReinigungNTP, delayTimeMuehlenReinigung, currentEpoch) : 0;
  appState.maintenance.machine_seconds_to_due = timeValid ? secondsUntilMaintenanceDue(lastTimeKaffeemReinigungNTP, delayTimeKaffeemReinigung, currentEpoch) : 0;
  appState.maintenance.filter_seconds_to_due = timeValid ? secondsUntilMaintenanceDue(lastTimeFilterWechselNTP, delayTimeFilterWechsel, currentEpoch) : 0;
  appState.maintenance.grinder_interval_seconds = delayTimeMuehlenReinigung;
  appState.maintenance.machine_interval_seconds = delayTimeKaffeemReinigung;
  appState.maintenance.filter_interval_seconds = delayTimeFilterWechsel;
  appState.maintenance.grinder_enabled = maintenanceMuehleEnabled;
  appState.maintenance.machine_enabled = maintenanceKaffeemEnabled;
  appState.maintenance.filter_enabled = maintenanceFilterEnabled;
  appState.maintenance.due_count = anzahlWarnungen;

  appState.time.valid = timeValid;
  appState.time.epoch = appState.time.valid ? static_cast<uint32_t>(currentEpoch) : 0;

  appState.system.wifi_connected = WiFi.status() == WL_CONNECTED;
  appState.system.ip = appState.system.wifi_connected ? WiFi.localIP().toString() : String();
  if (appState.system.wifi_connected) {
    const int32_t rssiDbm = WiFi.RSSI();
    const uint8_t signalLevel = wifiSignalLevelFromRssi(rssiDbm);
    appState.system.wifi_rssi_dbm = static_cast<int16_t>(rssiDbm);
    appState.system.wifi_signal_level = signalLevel;
    appState.system.wifi_signal_label = wifiSignalLabelFromLevel(signalLevel);
  } else {
    appState.system.wifi_rssi_dbm = 0;
    appState.system.wifi_signal_level = 0;
    appState.system.wifi_signal_label = "getrennt";
  }
  appState.system.web_wizard_active = webWizardActive;
  appState.system.autodetect_paused = webWizardActive && webWizardAutodetectPaused;
  appState.system.display_timeout_minutes = displayTimeoutMinutes;
  appState.system.scale_mode = scaleUiMode;
  appState.system.shot_mode = scaleUiMode == SCALE_UI_MODE_SHOT;
  appState.system.single_dose_automation_allowed = scaleUiMode == SCALE_UI_MODE_SINGLE_DOSE && !shot.running;
  appState.system.uptime_ms = millis();

  const CoffeeBleScaleStatus ble = coffeeBleScaleStatus();
  appState.ble.enabled = ble.enabled;
  appState.ble.started = ble.started;
  appState.ble.connected = ble.connected;
  appState.ble.advertising = ble.advertising;
  appState.ble.mode = ble.mode ? ble.mode : "aus";
  appState.ble.last_command = ble.last_command ? ble.last_command : "---";
  appState.ble.notify_hz = ble.notify_hz;
  appState.ble.last_weight_g = ble.last_weight_g;
  appState.ble.packets_sent = ble.packets_sent;
  appState.ble.commands_received = ble.commands_received;
  appState.ble.last_notify_age_ms = ble.last_notify_age_ms;
  appState.ble.log_sequence = ble.log_sequence;
  if (ble.log_sequence != lastBleLogSequenceCopied) {
    char logBuffer[1200];
    coffeeBleScaleCopyLog(logBuffer, sizeof(logBuffer));
    appState.ble.log_text = logBuffer;
    lastBleLogSequenceCopied = ble.log_sequence;
  }
}

void RefreshFooter();
void RefreshTFTSetWeightST();
void RefreshTFTDisplay();
static void refreshGrinderPreparationOnHmi();
static bool canRequestGrinderUserTare(uint32_t nowMs);
void RedrawTFTWarnungen();
void RefreshTFTCursor();
void RefreshTFTTaraWait();
void RefreshTFTTaraFinished();
void RedrawTFTShotPage();
void RefreshTFTShotPage();
void RedrawTFTShotBackgroundLock();
void RefreshTFTShotBackgroundLock();
void RefreshTFTBluetoothStatus();
void DisplayOnOff();
bool doTara();
void stringifySetWeight();
void CalibrateSetWeight();
void CalibrateFactor();

static const char* autoDetectStateName(AutoDetectState state)
{
  switch (state) {
    case AutoDetectState::Idle: return "Idle";
    case AutoDetectState::WaitPlaceSettle: return "WaitPlaceSettle";
    case AutoDetectState::WaitLiftSettle: return "WaitLiftSettle";
    case AutoDetectState::WaitPostTara: return "WaitPostTara";
    case AutoDetectState::WaitSecondPostTara: return "WaitSecondPostTara";
  }
  return "Unknown";
}

static void setAutoDetectState(AutoDetectState state)
{
  if (autoDetectState == state) {
    return;
  }

  debug("AutoDetect State: ");
  debug(autoDetectStateName(autoDetectState));
  debug(" -> ");
  debugln(autoDetectStateName(state));
  autoDetectState = state;
}

static bool isAutoDetectState(AutoDetectState state)
{
  return autoDetectState == state;
}

static void resetSaveCandidate()
{
  lastDoseWeightCandidate = 0.0f;
}

static void setSaveReady(bool ready)
{
  statusReadyToSave = ready ? 1 : 0;
  if (!ready) {
    resetSaveCandidate();
  }
  RefreshFooter();
}

static void updateSaveCandidateFromActualWeight()
{
  if (statusReadyToSave && actualWeight > SAVE_MIN_DOSE_G) {
    lastDoseWeightCandidate = actualWeight;
  }
}

static float getLastDoseWeight()
{
  // Primaer zaehlt die aktuelle positive Dosis seit dem letzten Tara.
  if (actualWeight > SAVE_MIN_DOSE_G) {
    return actualWeight;
  }

  // Fallback: Falls der Save-Klick genau zwischen zwei Mess-/UI-Zyklen kommt,
  // verwenden wir den zuletzt gesehenen positiven Dosierwert.
  if (lastDoseWeightCandidate > SAVE_MIN_DOSE_G) {
    return lastDoseWeightCandidate;
  }

  return 0.0f;
}

static void persistCoffeeStats()
{
  coffeeStorageSaveStats(
    preferences,
    groundWeightForever,
    groundWeightSinceClean,
    groundWeightSinceMachineClean,
    groundWeightSinceFilterChange,
    shotCounterForever,
    shotCounterSinceClean,
    shotCounterSinceMachineClean,
    shotCounterSinceFilterChange);
}

static void addCoffeeStatsDose(float dose_g)
{
  if (dose_g <= SAVE_MIN_DOSE_G) {
    return;
  }

  groundWeightForever += dose_g;
  shotCounterForever++;

  if (maintenanceMuehleEnabled) {
    groundWeightSinceClean += dose_g;
    shotCounterSinceClean++;
  }
  if (maintenanceKaffeemEnabled) {
    groundWeightSinceMachineClean += dose_g;
    shotCounterSinceMachineClean++;
  }
  if (maintenanceFilterEnabled) {
    groundWeightSinceFilterChange += dose_g;
    shotCounterSinceFilterChange++;
  }
}

static bool resetMuehlenReinigungCore()
{
  if (!readLocalTimeStable(timeinfo)) {
    debugln("Failed to obtain time");
    return false;
  }

  lastTimeMuehlenReinigungNTP = time(&now);
  debug("Timestamp Mühlenreinigung: ");
  debugln(lastTimeMuehlenReinigungNTP);
  groundWeightSinceClean = 0;
  shotCounterSinceClean = 0;

  coffeeStorageSaveGrinderMaintenanceReset(
    preferences,
    groundWeightSinceClean,
    shotCounterSinceClean,
    lastTimeMuehlenReinigungNTP);

  displayMuehleReinigen = 0;
  olddisplayMuehleReinigen = 0;
  return true;
}

static bool resetKaffeemReinigungCore()
{
  if (!readLocalTimeStable(timeinfo)) {
    debugln("Failed to obtain time");
    return false;
  }

  lastTimeKaffeemReinigungNTP = time(&now);
  debug("Timestamp Kaffeemaschinenreinigung: ");
  debugln(lastTimeKaffeemReinigungNTP);
  groundWeightSinceMachineClean = 0;
  shotCounterSinceMachineClean = 0;

  coffeeStorageSaveMachineMaintenanceReset(
    preferences,
    groundWeightSinceMachineClean,
    shotCounterSinceMachineClean,
    lastTimeKaffeemReinigungNTP);

  displayKaffeemReinigen = 0;
  olddisplayKaffeemReinigen = 0;
  return true;
}

static bool resetFilterWechselCore()
{
  if (!readLocalTimeStable(timeinfo)) {
    debugln("Failed to obtain time");
    return false;
  }

  lastTimeFilterWechselNTP = time(&now);
  debug("Timestamp Filterwechsel: ");
  debugln(lastTimeFilterWechselNTP);
  groundWeightSinceFilterChange = 0;
  shotCounterSinceFilterChange = 0;

  coffeeStorageSaveFilterMaintenanceReset(
    preferences,
    groundWeightSinceFilterChange,
    shotCounterSinceFilterChange,
    lastTimeFilterWechselNTP);

  displayFilterwechseln = 0;
  olddisplayFilterwechseln = 0;
  return true;
}

static bool debugForceMaintenanceDue(uint32_t& lastTime, unsigned long delaySeconds, const char* prefKey)
{
  if (!readLocalTimeStable(timeinfo)) {
    debugln("Failed to obtain time");
    return false;
  }

  const time_t currentEpoch = time(&now);
  lastTime = static_cast<uint32_t>(currentEpoch - static_cast<time_t>(delaySeconds) - 60);

  coffeeStorageSaveMaintenanceTimestamp(preferences, prefKey, lastTime);

  updateCoffeeAppStateFromGlobals();
  return true;
}

static void broadcastWebStateFromGlobals()
{
  updateCoffeeAppStateFromGlobals();
  coffeeWebBroadcastState(appState);
}

static void appendShotLog(const char* format, ...)
{
  char message[96];
  va_list args;
  va_start(args, format);
  vsnprintf(message, sizeof(message), format, args);
  va_end(args);
  coffeeBleScaleAppendLog(message);
}

static bool isShotRunningNow()
{
  return coffeeShotSessionStatus(millis()).running;
}

static bool isShotArmedOrRunningNow()
{
  const CoffeeShotSessionStatus shot = coffeeShotSessionStatus(millis());
  return shot.armed || shot.running;
}

static void suspendSingleDoseAutomationForBackgroundShot()
{
  autoDetectPostTaraPending = false;
  autoDetectPostTaraSecondTara = false;
  ifPathAutoDetectPlace = false;
  ifPathAutoDetectLift = false;
  ifpathGefaessWasLifted = false;
  measurementAutoDetectReady = false;
  setAutoDetectState(AutoDetectState::Idle);
  setSaveReady(false);
}

static void resumeSingleDoseAutomationAfterBackgroundShot()
{
  autoDetectPostTaraPending = false;
  autoDetectPostTaraSecondTara = false;
  ifPathAutoDetectPlace = false;
  ifPathAutoDetectLift = false;
  ifpathGefaessWasLifted = false;
  setAutoDetectState(AutoDetectState::Idle);
  oldWeightAutoDetect = actualWeight;
  weightToCompareAutoDetect = 0.0f;
  startWeightGrinding = actualWeight;
  stopWeightGrinding = actualWeight;
  measurementAutoDetectReady = autoDetect == 1;
  singleDoseAutomationResumePending = false;
  setSaveReady(false);
}

static void requestSingleDoseAutomationResume(uint32_t nowMs)
{
  suspendSingleDoseAutomationForBackgroundShot();
  singleDoseAutomationResumePending = true;
  singleDoseAutomationResumeRequestedMs = nowMs;
}

static void serviceSingleDoseAutomationResume(uint32_t nowMs)
{
  if (!singleDoseAutomationResumePending ||
      scaleUiMode != SCALE_UI_MODE_SINGLE_DOSE ||
      isShotArmedOrRunningNow()) {
    return;
  }

  if (nowMs - singleDoseAutomationResumeRequestedMs < AUTO_DETECT_POST_TARA_SETTLE_MS) {
    return;
  }

  resumeSingleDoseAutomationAfterBackgroundShot();
}

static void armShotSessionAfterTare()
{
  resetShotWeightFilter(0.0f);
  coffeeShotSessionArm(millis(), 0.0f);
  shotDisplayInitialised = false;
  appendShotLog("Shot bereit - warte auf ersten Tropfen");
  if (displayOff == 0 && pageID == 3) {
    RedrawTFTShotPage();
  }
}

static void handleShotSessionEvent(CoffeeShotSessionEvent event, uint32_t nowMs, float weightG)
{
  if (event == CoffeeShotSessionEvent::None) {
    return;
  }

  shotDisplayInitialised = false;
  if (event == CoffeeShotSessionEvent::Started) {
    appendShotLog("Shot gestartet bei %.1f g", static_cast<double>(weightG));
  } else if (event == CoffeeShotSessionEvent::Stopped) {
    const CoffeeShotSessionStatus shot = coffeeShotSessionStatus(nowMs);
    appendShotLog("Shot beendet: %.1f g in %.1f s",
                  static_cast<double>(shot.final_weight_g),
                  static_cast<double>(shot.elapsed_ms) / 1000.0);
    singleDoseAutomationResumePending = true;
    singleDoseAutomationResumeRequestedMs = nowMs;
  }

  if (displayOff == 0 && pageID == 3) {
    RedrawTFTShotPage();
  }
  broadcastWebStateFromGlobals();
}

static void tickShotSession(uint32_t nowMs)
{
  const CoffeeShotSessionStatus before = coffeeShotSessionStatus(nowMs);
  if (scaleUiMode != SCALE_UI_MODE_SHOT && !before.armed && !before.running) {
    return;
  }

  const CoffeeShotSessionEvent event = coffeeShotSessionTick(nowMs, shotWeightFiltered);
  handleShotSessionEvent(event, nowMs, shotWeightFiltered);

  const CoffeeShotSessionStatus after = coffeeShotSessionStatus(nowMs);
  if (before.armed && !after.armed && event == CoffeeShotSessionEvent::None) {
    appendShotLog("Shot-Bereitschaft beendet");
    shotDisplayInitialised = false;
  }
}

static bool selectSiebtraegerFromWeb(byte index)
{
  if (index >= 4) {
    return false;
  }

  selectedST = index;
  syncSiebtraegerMenuItems();

  if (displayOff == 0) {
    RefreshTFTDisplay();
    RefreshTFTCursor();
  }

  coffeeStorageSaveSelectedSiebtraeger(preferences, selectedST);

  updateCoffeeAppStateFromGlobals();
  coffeeWebBroadcastState(appState);
  return true;
}

static bool setSiebtraegerNameFromWeb(byte index, String name)
{
  if (index >= SIEBTRAEGER_COUNT) {
    return false;
  }

  name = sanitizeSiebtraegerName(name);
  if (name.length() == 0) {
    return false;
  }

  setSiebtraegerDisplayName(index, name);
  syncSiebtraegerMenuItems();

  coffeeStorageSaveSiebtraegerName(preferences, index, trimSiebtraegerName(index));

  if (displayOff == 0) {
    RefreshTFTDisplay();
    RefreshTFTCursor();
  }

  updateCoffeeAppStateFromGlobals();
  coffeeWebBroadcastState(appState);
  return true;
}

static bool setSelectedSiebtraegerWeightFromWeb(float weight_g)
{
  if (weight_g < minWeightST || weight_g > maxWeightST) {
    return false;
  }

  setWeightST[selectedST] = weight_g;
  oldsetWeightST[selectedST] = weight_g;
  stringifySetWeight();

  coffeeStorageSaveSiebtraegerSetWeights(preferences, setWeightST, sizeof(setWeightST));

  if (displayOff == 0) {
    RefreshTFTSetWeightST();
    RefreshFooter();
  }

  updateCoffeeAppStateFromGlobals();
  coffeeWebBroadcastState(appState);
  return true;
}

static void applyAutodetectRuntime(bool enabled, bool persist)
{
  autoDetect = enabled;
  measurementAutoDetectReady = enabled;
  statusReadyToSave = 0;

  if (persist) {
    coffeeStorageSaveAutodetect(preferences, autoDetect);
  }

  debug("autodetect = ");
  debugln(autoDetect);

  if (displayOff == 0) {
    RefreshTFTDisplay();
    RefreshTFTCursor();
    RefreshFooter();
  }
}

static void setAutodetectCore(bool enabled)
{
  webWizardPreviousAutodetect = enabled;
  webWizardAutodetectPaused = false;
  applyAutodetectRuntime(enabled, true);
}

static void beginWebWizardCore()
{
  if (!webWizardActive) {
    webWizardPreviousAutodetect = autoDetect;
  }

  webWizardActive = true;
  webWizardAutodetectPaused = webWizardPreviousAutodetect;

  if (autoDetect) {
    applyAutodetectRuntime(false, false);
  }

  broadcastWebStateFromGlobals();
}

static void endWebWizardCore()
{
  grinderProfileMeasurement.cancel();
  const bool wasActive = webWizardActive;
  const bool restoreAutodetect = webWizardPreviousAutodetect;

  webWizardActive = false;
  webWizardAutodetectPaused = false;

  if (wasActive && restoreAutodetect != autoDetect) {
    applyAutodetectRuntime(restoreAutodetect, false);
  }

  broadcastWebStateFromGlobals();
}


static bool setCalibrationWeightFromWeb(float weight_g)
{
  if (weight_g < minWeightCalibration || weight_g > maxWeightCalibration) {
    return false;
  }

  setWeightCalibration = weight_g;
  oldsetWeightCalibration = weight_g;
  CalibrateSetWeight();

  coffeeStorageSaveCalibrationWeight(preferences, setWeightCalibration);

  debug("SetWeightCalibration saved = ");
  debugln(setWeightCalibration);

  if (displayOff == 0) {
    RefreshTFTDisplay();
    RefreshTFTCursor();
  }

  broadcastWebStateFromGlobals();
  return true;
}

static bool applyCalibrationFromWeb()
{
  CalibrateFactor();
  LoadCell.setCalFactor(calFactor);

  coffeeStorageSaveCalibrationFactor(preferences, calFactor);

  debug("CalibrationFactor saved = ");
  debugln(calFactor);

  if (displayOff == 0) {
    RefreshTFTDisplay();
    RefreshTFTCursor();
  }

  broadcastWebStateFromGlobals();
  return true;
}

static bool selectGefaessFromWeb(byte index)
{
  if (index >= 4) {
    return false;
  }

  selectedGefaess = index;
  menuItemsOfPage[9][0] = gefaess[selectedGefaess];
  menuItemsOfPage[15][0] = gefaess[selectedGefaess];
  menuItemsOfPage[23][0] = gefaess[selectedGefaess];

  coffeeStorageSaveSelectedGefaess(preferences, selectedGefaess);

  debug("Selected Gefaess = ");
  debugln(selectedGefaess);

  if (displayOff == 0) {
    RefreshTFTDisplay();
    RefreshTFTCursor();
  }

  broadcastWebStateFromGlobals();
  return true;
}

static bool saveSelectedGefaessWeightFromWeb()
{
  if (selectedGefaess >= 4) {
    return false;
  }

  weightGefaess[selectedGefaess] = actualWeight;

  coffeeStorageSaveGefaessWeights(preferences, weightGefaess, sizeof(weightGefaess));

  debug("Selected Gefaess = ");
  debug(selectedGefaess);
  debug(" Gewicht: ");
  debugln(weightGefaess[selectedGefaess]);

  if (displayOff == 0) {
    RefreshTFTDisplay();
    RefreshTFTCursor();
  }

  broadcastWebStateFromGlobals();
  return true;
}

static bool deleteGefaessWeightFromWeb(byte index)
{
  if (index >= 4) {
    return false;
  }

  weightGefaess[index] = 0.0f;

  coffeeStorageSaveGefaessWeights(preferences, weightGefaess, sizeof(weightGefaess));

  debug("Gefaess geloescht = ");
  debugln(index);

  if (displayOff == 0) {
    RefreshTFTDisplay();
    RefreshTFTCursor();
  }

  broadcastWebStateFromGlobals();
  return true;
}

void updateStopWatch();
void updateStopWatchParts();
void RedrawTFTStopWatch();

static void toggleStopwatchCore()
{
  if (stopWatchRunning == 0) {
    updateStopWatch();
    stopWatchRunning = 1;
    startTimeStopWatch = millis();
    oldElapsedTimeStopWatch = elapsedTimeStopWatch;
  } else {
    stopTimeStopWatch = millis();
    elapsedTimeStopWatch = stopTimeStopWatch - startTimeStopWatch + oldElapsedTimeStopWatch;
    stopWatchRunning = 0;
  }

  updateStopWatchParts();
  if (displayOff == 0 && pageID == 3) {
    RedrawTFTStopWatch();
  }
}

static void resetStopwatchCore()
{
  stopTimeStopWatch = millis();
  startTimeStopWatch = stopTimeStopWatch;
  oldElapsedTimeStopWatch = 0;
  elapsedTimeStopWatch = 0;
  updateStopWatchParts();

  if (displayOff == 0 && pageID == 3) {
    RedrawTFTStopWatch();
  }
}

// =============================================================================
// WebUI command router
// =============================================================================
// Die WebUI soll keine fachliche Logik duplizieren. Sie sendet nur Kommandos;
// die Auswertung bleibt hier im Core-Kontext und aktualisiert anschliessend den
// gemeinsamen AppState fuer WebUI und HMI.

static bool cmdEquals(const char* cmd, const char* expected)
{
  return strcmp(cmd, expected) == 0;
}

static bool cmdStartsWith(const char* cmd, const char* prefix)
{
  return strncmp(cmd, prefix, strlen(prefix)) == 0;
}

static constexpr const char* CMD_SAVE_DOSE = "save_dose";
static constexpr const char* CMD_TARE = "tare";
static constexpr const char* CMD_MODE_SINGLE_DOSE = "mode_single_dose";
static constexpr const char* CMD_MODE_SHOT = "mode_shot";
static constexpr const char* CMD_MODE_DATA = "mode_data";
static constexpr const char* CMD_MODE_SETTINGS = "mode_settings";
static constexpr const char* CMD_AUTODETECT_ON = "autodetect_on";
static constexpr const char* CMD_AUTODETECT_OFF = "autodetect_off";
static constexpr const char* CMD_WEB_WIZARD_BEGIN = "web_wizard_begin";
static constexpr const char* CMD_WEB_WIZARD_END = "web_wizard_end";
static constexpr const char* CMD_WEB_WIZARD_TARE = "web_wizard_tare";
static constexpr const char* CMD_SCALE_CALIBRATION_APPLY = "scale_calibration_apply";
static constexpr const char* CMD_MEASURE_GEFAESS_SAVE = "measure_gefaess_save";
static constexpr const char* PREFIX_GBW_MEASURE_BEGIN = "gbw_measure_begin_";
static constexpr const char* PREFIX_GBW_MEASURE_ST = "gbw_measure_portafilter_";
static constexpr const char* PREFIX_GBW_MEASURE_COMBO = "gbw_measure_combination_";
static constexpr const char* CMD_MAINTENANCE_RESET_GRINDER = "maintenance_reset_grinder";
static constexpr const char* CMD_MAINTENANCE_RESET_MACHINE = "maintenance_reset_machine";
static constexpr const char* CMD_MAINTENANCE_RESET_FILTER = "maintenance_reset_filter";
static constexpr const char* CMD_RESTART_DEVICE = "restart_device";

static constexpr const char* PREFIX_SELECT_SIEBTRAEGER = "select_siebtraeger_";
static constexpr const char* PREFIX_SET_SELECTED_SIEBTRAEGER_WEIGHT = "set_selected_siebtraeger_weight_";
static constexpr const char* PREFIX_SET_SIEBTRAEGER_NAME = "set_siebtraeger_name_";
static constexpr const char* PREFIX_SCALE_CALIBRATION_SET_WEIGHT = "scale_calibration_set_weight_";
static constexpr const char* PREFIX_SCALE_CALIBRATION_APPLY_WEIGHT = "scale_calibration_apply_";
static constexpr const char* PREFIX_SELECT_GEFAESS = "select_gefaess_";
static constexpr const char* PREFIX_DELETE_GEFAESS = "delete_gefaess_";
static constexpr const char* PREFIX_SET_STATS_TOTALS = "set_stats_totals_";
static constexpr const char* PREFIX_SET_DISPLAY_TIMEOUT = "set_display_timeout_";
static constexpr const char* PREFIX_SET_MAINTENANCE_INTERVALS = "set_maintenance_intervals_";
static constexpr const char* PREFIX_SET_MAINTENANCE_ENABLED = "set_maintenance_enabled_";

static bool webCommandBlockedByRunningShot(const char* cmd)
{
  if (!cmd || !isShotRunningNow()) {
    return false;
  }

  if (cmdEquals(cmd, CMD_TARE) ||
      cmdEquals(cmd, CMD_SAVE_DOSE) ||
      cmdEquals(cmd, CMD_AUTODETECT_ON) ||
      cmdEquals(cmd, CMD_AUTODETECT_OFF) ||
      cmdEquals(cmd, CMD_WEB_WIZARD_BEGIN) ||
      cmdEquals(cmd, CMD_WEB_WIZARD_TARE) ||
      cmdEquals(cmd, CMD_SCALE_CALIBRATION_APPLY) ||
      cmdEquals(cmd, CMD_MEASURE_GEFAESS_SAVE) ||
      cmdStartsWith(cmd, PREFIX_GBW_MEASURE_BEGIN) ||
      cmdStartsWith(cmd, PREFIX_GBW_MEASURE_ST) ||
      cmdStartsWith(cmd, PREFIX_GBW_MEASURE_COMBO)) {
    return true;
  }

  return cmdStartsWith(cmd, PREFIX_SELECT_SIEBTRAEGER) ||
         cmdStartsWith(cmd, PREFIX_SET_SELECTED_SIEBTRAEGER_WEIGHT) ||
         cmdStartsWith(cmd, PREFIX_SCALE_CALIBRATION_SET_WEIGHT) ||
         cmdStartsWith(cmd, PREFIX_SCALE_CALIBRATION_APPLY_WEIGHT) ||
         cmdStartsWith(cmd, PREFIX_SELECT_GEFAESS) ||
         cmdStartsWith(cmd, PREFIX_DELETE_GEFAESS);
}

static bool handleWebSelectionCommand(const char* cmd, bool& handled)
{
  handled = true;

  if (cmdStartsWith(cmd, PREFIX_SELECT_SIEBTRAEGER)) {
    const int index = atoi(cmd + strlen(PREFIX_SELECT_SIEBTRAEGER));
    return selectSiebtraegerFromWeb(static_cast<byte>(index));
  }

  if (cmdStartsWith(cmd, PREFIX_SET_SELECTED_SIEBTRAEGER_WEIGHT)) {
    const float weight_g = atof(cmd + strlen(PREFIX_SET_SELECTED_SIEBTRAEGER_WEIGHT));
    return setSelectedSiebtraegerWeightFromWeb(weight_g);
  }

  if (cmdStartsWith(cmd, PREFIX_SET_SIEBTRAEGER_NAME)) {
    const char* payload = cmd + strlen(PREFIX_SET_SIEBTRAEGER_NAME);
    char* end = nullptr;
    const long index = strtol(payload, &end, 10);
    if (end == payload || *end != '_' || index < 0 || index >= SIEBTRAEGER_COUNT) {
      return false;
    }
    return setSiebtraegerNameFromWeb(static_cast<byte>(index), urlDecode(String(end + 1)));
  }

  if (cmdStartsWith(cmd, PREFIX_SCALE_CALIBRATION_SET_WEIGHT)) {
    beginWebWizardCore();
    const float weight_g = atof(cmd + strlen(PREFIX_SCALE_CALIBRATION_SET_WEIGHT));
    return setCalibrationWeightFromWeb(weight_g);
  }

  if (cmdStartsWith(cmd, PREFIX_SELECT_GEFAESS)) {
    beginWebWizardCore();
    const int index = atoi(cmd + strlen(PREFIX_SELECT_GEFAESS));
    return selectGefaessFromWeb(static_cast<byte>(index));
  }

  if (cmdStartsWith(cmd, PREFIX_DELETE_GEFAESS)) {
    const int index = atoi(cmd + strlen(PREFIX_DELETE_GEFAESS));
    return deleteGefaessWeightFromWeb(static_cast<byte>(index));
  }

  handled = false;
  return false;
}

void scheduleAutoDetectPostTara(bool saveReadyAfterTara, bool secondTara);

static bool handleWebTareCommand(const char* cmd, bool& handled)
{
  const bool webWizardTare = cmdEquals(cmd, CMD_WEB_WIZARD_TARE);
  if (!webWizardTare && !cmdEquals(cmd, CMD_TARE)) {
    handled = false;
    return false;
  }

  handled = true;

  // Same guard as the TFT middle key: never bypass a pending funnel decision
  // or re-tare a dose through the WebUI.
  if (!webWizardTare && scaleUiMode == SCALE_UI_MODE_SINGLE_DOSE &&
      !canRequestGrinderUserTare(millis())) {
    Serial.println("[GBW B3f] WebUI Tara blocked (SSR OFF)");
    return false;
  }
  if (webWizardTare) {
    beginWebWizardCore();
  }
  if (displayOff == 0) {
    if (pageID == 3) {
      tft.fillRect(92, 28, 208, 20, TFT_BLACK);
      tft.setTextDatum(TR_DATUM);
      tft.setFreeFont(FSS9);
      tft.setTextColor(TFT_YELLOW, TFT_BLACK);
      tft.drawString("Tarieren...", 300, 32, GFXFF);
    } else {
      RefreshTFTTaraWait();
    }
  }

  grinderExplicitManualTare = !webWizardTare &&
                              scaleUiMode == SCALE_UI_MODE_SINGLE_DOSE;
  const bool tareOk = doTara();
  grinderExplicitManualTare = false;
  if (!tareOk) return false;
  if (webWizardTare && grinderProfileMeasurement.active()) {
    grinderProfileMeasurement.confirmTare();
  }

  if (!webWizardTare && scaleUiMode == SCALE_UI_MODE_SHOT) {
    armShotSessionAfterTare();
  } else if (!webWizardTare && autoDetect == 0 && scaleUiMode == SCALE_UI_MODE_SINGLE_DOSE) {
    scheduleAutoDetectPostTara(true, false);
  }

  if (displayOff == 0) {
    if (pageID == 3) {
      RedrawTFTShotPage();
    } else {
      RefreshTFTTaraFinished();
      RefreshFooter();
    }
  }

  broadcastWebStateFromGlobals();
  return true;
}

static void appendBleCommandResult(CoffeeBleScaleCommand command, const char* result)
{
  char message[80];
  snprintf(message, sizeof(message), "BLE %s: %s", coffeeBleScaleCommandName(command), result ? result : "---");
  coffeeBleScaleAppendLog(message);
}

static void handleBleCommands()
{
  CoffeeBleScaleCommand command = CoffeeBleScaleCommand::None;
  while (coffeeBleScalePopCommand(command)) {
    if (scaleUiMode != SCALE_UI_MODE_SHOT && !isShotArmedOrRunningNow()) {
      appendBleCommandResult(command, "ignoriert - Single Dose aktiv");
      continue;
    }

    bool handled = false;
    switch (command) {
      case CoffeeBleScaleCommand::Tare:
        handleWebTareCommand(CMD_TARE, handled);
        break;
      case CoffeeBleScaleCommand::TimerStart: {
        const uint32_t nowMs = millis();
        const CoffeeShotSessionEvent event =
          coffeeShotSessionExternalStart(nowMs, shotWeightFiltered);
        handleShotSessionEvent(event, nowMs, shotWeightFiltered);
        handled = event != CoffeeShotSessionEvent::None;
        break;
      }
      case CoffeeBleScaleCommand::TimerStop: {
        const uint32_t nowMs = millis();
        const CoffeeShotSessionEvent event =
          coffeeShotSessionExternalStop(nowMs, shotWeightFiltered);
        handleShotSessionEvent(event, nowMs, shotWeightFiltered);
        handled = event != CoffeeShotSessionEvent::None;
        break;
      }
      case CoffeeBleScaleCommand::TimerReset:
        coffeeShotSessionArm(millis(), shotWeightFiltered);
        appendShotLog("Shot bereit per BLE-RESET");
        shotDisplayInitialised = false;
        handled = true;
        break;
      case CoffeeBleScaleCommand::None:
      default:
        break;
    }

    appendBleCommandResult(command, handled ? "ausgeführt" : "ohne Zustandsänderung");
    if (handled) {
      broadcastWebStateFromGlobals();
    }
  }
}

static void tickBleScale(uint32_t nowMs)
{
#if ENABLE_BLE_SCALE
  if (!bleScaleStartAttempted && nowMs >= kBleScaleStartDelayMs) {
    bleScaleStartAttempted = true;
    coffeeBleScaleBegin("WeighMyBru");
  }

  coffeeBleScaleTick(nowMs, currentScaleDisplayWeight(), true);
  handleBleCommands();
#else
  (void)nowMs;
#endif
}

// All three B3c commands require the wizard to be active. The normal
// WebSocket ACK is emitted ONLY when the action really succeeded.
static bool parseGrinderMeasureIndex(const char* cmd, const char* prefix, int& index)
{
  if (!cmdStartsWith(cmd, prefix)) return false;
  const char* tail = cmd + strlen(prefix);
  if (tail[0] < '0' || tail[0] > '3' || tail[1] != '\0') return false;
  index = tail[0] - '0';
  return true;
}

static bool handleGrinderMeasureCommand(const char* cmd, bool& handled)
{
  int index = -1;
  if (cmdStartsWith(cmd, PREFIX_GBW_MEASURE_BEGIN)) {
    handled = true;
    if (!webWizardActive || isShotRunningNow() ||
        !parseGrinderMeasureIndex(cmd, PREFIX_GBW_MEASURE_BEGIN, index)) return false;
    return grinderProfileMeasurement.begin(index);
  }
  if (cmdStartsWith(cmd, PREFIX_GBW_MEASURE_ST) ||
      cmdStartsWith(cmd, PREFIX_GBW_MEASURE_COMBO)) {
    handled = true;
    const bool captureSt = cmdStartsWith(cmd, PREFIX_GBW_MEASURE_ST);
    if (!parseGrinderMeasureIndex(cmd,
          captureSt ? PREFIX_GBW_MEASURE_ST : PREFIX_GBW_MEASURE_COMBO, index) ||
        !webWizardActive || isShotRunningNow() ||
        !grinderProfileMeasurement.activeFor(index) ||
        !grinderWeightStability.isStable(millis())) return false;
    const float grossG = grinderWeightStability.lastWeightG();
    if (captureSt) {
      const bool ok = grinderProfileMeasurement.capturePortafilter(grossG);
      if (ok) Serial.printf("[GBW B3c] ST %d staged: %.2f g\n", index + 1,
                            static_cast<double>(grossG));
      return ok;
    }
    GrinderProfileMeasurement::Result result{};
    if (!grinderProfileMeasurement.captureCombination(grossG, result)) return false;
    const float oldST = weightST[index];
    const float oldFunnel = weightTrichter[index];
    weightST[index] = result.portafilterG;
    weightTrichter[index] = result.funnelG;
    if (!coffeeStorageSaveGrinderProfileWeights(preferences,
          weightST, weightTrichter, sizeof(weightST))) {
      weightST[index] = oldST;
      weightTrichter[index] = oldFunnel;
      // Best-effort rollback if only the first NVS write succeeded.
      coffeeStorageSaveGrinderProfileWeights(preferences,
          weightST, weightTrichter, sizeof(weightST));
      return false;
    }
    grinderProfileMeasurement.cancel(); // The NVS save was verified.
    grinderPreviewProfilesDirty = true;
    Serial.printf("[GBW B3c] profile %d saved: ST=%.2f g funnel=%.2f g\n",
                  index + 1, static_cast<double>(result.portafilterG),
                  static_cast<double>(result.funnelG));
    broadcastWebStateFromGlobals();
    return true;
  }
  handled = false;
  return false;
}

static bool handleWebWizardCommand(const char* cmd, bool& handled)
{
  handled = true;

  if (cmdStartsWith(cmd, PREFIX_SCALE_CALIBRATION_APPLY_WEIGHT)) {
    beginWebWizardCore();
    const float weight_g = atof(cmd + strlen(PREFIX_SCALE_CALIBRATION_APPLY_WEIGHT));
    if (!setCalibrationWeightFromWeb(weight_g)) {
      return false;
    }
    return applyCalibrationFromWeb();
  }

  if (cmdEquals(cmd, CMD_SCALE_CALIBRATION_APPLY)) {
    beginWebWizardCore();
    return applyCalibrationFromWeb();
  }

  if (cmdEquals(cmd, CMD_WEB_WIZARD_BEGIN)) {
    beginWebWizardCore();
    return true;
  }

  if (cmdEquals(cmd, CMD_WEB_WIZARD_END)) {
    endWebWizardCore();
    return true;
  }

  if (cmdEquals(cmd, CMD_MEASURE_GEFAESS_SAVE)) {
    beginWebWizardCore();
    return saveSelectedGefaessWeightFromWeb();
  }

  handled = false;
  return false;
}

static bool resetMaintenanceAndBroadcast(bool resetOk)
{
  if (!resetOk) {
    return false;
  }
  broadcastWebStateFromGlobals();
  return true;
}

static bool handleWebMaintenanceCommand(const char* cmd, bool& handled)
{
  handled = true;

  if (cmdEquals(cmd, CMD_MAINTENANCE_RESET_GRINDER)) {
    return resetMaintenanceAndBroadcast(resetMuehlenReinigungCore());
  }

  if (cmdEquals(cmd, CMD_MAINTENANCE_RESET_MACHINE)) {
    return resetMaintenanceAndBroadcast(resetKaffeemReinigungCore());
  }

  if (cmdEquals(cmd, CMD_MAINTENANCE_RESET_FILTER)) {
    return resetMaintenanceAndBroadcast(resetFilterWechselCore());
  }

  handled = false;
  return false;
}

#if WEBUI_DEBUG_COMMANDS
static bool handleWebMaintenanceDebugCommand(const char* cmd, bool& handled)
{
  handled = true;

  // Debug-Kommandos fuer Wartungstests ohne echte Intervall-Aenderung.
  if (cmdEquals(cmd, "debug_maintenance_grinder_due")) {
    return resetMaintenanceAndBroadcast(debugForceMaintenanceDue(lastTimeMuehlenReinigungNTP, delayTimeMuehlenReinigung, "lstMhlRngng"));
  }

  if (cmdEquals(cmd, "debug_maintenance_machine_due")) {
    return resetMaintenanceAndBroadcast(debugForceMaintenanceDue(lastTimeKaffeemReinigungNTP, delayTimeKaffeemReinigung, "lstKffmRngng"));
  }

  if (cmdEquals(cmd, "debug_maintenance_filter_due")) {
    return resetMaintenanceAndBroadcast(debugForceMaintenanceDue(lastTimeFilterWechselNTP, delayTimeFilterWechsel, "lstFltwchsl"));
  }

  if (cmdEquals(cmd, "debug_maintenance_all_due")) {
    bool ok = true;
    ok = debugForceMaintenanceDue(lastTimeMuehlenReinigungNTP, delayTimeMuehlenReinigung, "lstMhlRngng") && ok;
    ok = debugForceMaintenanceDue(lastTimeKaffeemReinigungNTP, delayTimeKaffeemReinigung, "lstKffmRngng") && ok;
    ok = debugForceMaintenanceDue(lastTimeFilterWechselNTP, delayTimeFilterWechsel, "lstFltwchsl") && ok;
    return resetMaintenanceAndBroadcast(ok);
  }

  handled = false;
  return false;
}
#endif


static bool setCoffeeStatsTotalsFromWeb(uint32_t totalShots, float totalGround_g)
{
  if (totalGround_g < 0.0f) {
    return false;
  }

  shotCounterForever = totalShots;
  groundWeightForever = totalGround_g;

  persistCoffeeStats();

  broadcastWebStateFromGlobals();
  return true;
}

static bool parseAndSetCoffeeStatsTotalsFromWeb(const char* cmd)
{
  const char* payload = cmd + strlen(PREFIX_SET_STATS_TOTALS);
  char* end = nullptr;

  const unsigned long totalShots = strtoul(payload, &end, 10);
  if (end == payload || *end != '_') {
    return false;
  }

  const char* groundPayload = end + 1;
  const long totalGroundTenths = strtol(groundPayload, &end, 10);
  if (end == groundPayload || *end != '\0' || totalGroundTenths < 0) {
    return false;
  }

  return setCoffeeStatsTotalsFromWeb(
    static_cast<uint32_t>(totalShots),
    static_cast<float>(totalGroundTenths) / 10.0f
  );
}


static uint32_t clampMaintenanceIntervalSeconds(uint32_t seconds)
{
  static constexpr uint32_t MIN_INTERVAL_SECONDS = 60;
  static constexpr uint32_t MAX_INTERVAL_SECONDS = 370UL * 86400UL;
  if (seconds < MIN_INTERVAL_SECONDS) return MIN_INTERVAL_SECONDS;
  if (seconds > MAX_INTERVAL_SECONDS) return MAX_INTERVAL_SECONDS;
  return seconds;
}

static void persistMaintenanceSettings()
{
  coffeeStorageSaveMaintenanceSettings(
    preferences,
    delayTimeKaffeemReinigung,
    delayTimeMuehlenReinigung,
    delayTimeFilterWechsel,
    maintenanceKaffeemEnabled,
    maintenanceMuehleEnabled,
    maintenanceFilterEnabled);
}

static void forceMaintenanceRedraw()
{
  oldanzahlWarnungenDisplayed = 255;
  olddisplayMuehleReinigen = 0;
  olddisplayKaffeemReinigen = 0;
  olddisplayFilterwechseln = 0;
  if (displayOff == 0 && warnungenDisplayed[pageID] == 1) {
    RedrawTFTWarnungen();
  }
}

static bool setMaintenanceIntervalsFromWeb(uint32_t machineSeconds, uint32_t grinderSeconds, uint32_t filterSeconds)
{
  delayTimeKaffeemReinigung = clampMaintenanceIntervalSeconds(machineSeconds);
  delayTimeMuehlenReinigung = clampMaintenanceIntervalSeconds(grinderSeconds);
  delayTimeFilterWechsel = clampMaintenanceIntervalSeconds(filterSeconds);
  persistMaintenanceSettings();
  forceMaintenanceRedraw();
  broadcastWebStateFromGlobals();
  return true;
}

static bool parseAndSetMaintenanceIntervalsFromWeb(const char* cmd)
{
  const char* payload = cmd + strlen(PREFIX_SET_MAINTENANCE_INTERVALS);
  char* end = nullptr;

  const unsigned long machineSeconds = strtoul(payload, &end, 10);
  if (end == payload || *end != '_') return false;

  const char* grinderPayload = end + 1;
  const unsigned long grinderSeconds = strtoul(grinderPayload, &end, 10);
  if (end == grinderPayload || *end != '_') return false;

  const char* filterPayload = end + 1;
  const unsigned long filterSeconds = strtoul(filterPayload, &end, 10);
  if (end == filterPayload || *end != '\0') return false;

  return setMaintenanceIntervalsFromWeb(
    static_cast<uint32_t>(machineSeconds),
    static_cast<uint32_t>(grinderSeconds),
    static_cast<uint32_t>(filterSeconds));
}

static bool setMaintenanceEnabledFromWeb(const char* key, bool enabled)
{
  if (strcmp(key, "machine") == 0) {
    maintenanceKaffeemEnabled = enabled;
  } else if (strcmp(key, "grinder") == 0) {
    maintenanceMuehleEnabled = enabled;
  } else if (strcmp(key, "filter") == 0) {
    maintenanceFilterEnabled = enabled;
  } else {
    return false;
  }

  persistMaintenanceSettings();
  forceMaintenanceRedraw();
  broadcastWebStateFromGlobals();
  return true;
}

static bool parseAndSetMaintenanceEnabledFromWeb(const char* cmd)
{
  const char* payload = cmd + strlen(PREFIX_SET_MAINTENANCE_ENABLED);
  const char* separator = strrchr(payload, '_');
  if (!separator || separator == payload) return false;

  const String key = String(payload).substring(0, separator - payload);
  const int enabled = atoi(separator + 1);
  return setMaintenanceEnabledFromWeb(key.c_str(), enabled != 0);
}

static bool setDisplayTimeoutFromWeb(uint16_t minutes)
{
  if (!isAllowedDisplayTimeoutMinutes(minutes)) {
    return false;
  }

  displayTimeoutMinutes = normaliseDisplayTimeoutMinutes(minutes);
  delayTimeDisplayOff = static_cast<unsigned long>(displayTimeoutMinutes) * 60000UL;
  coffeeStorageSaveDisplayTimeoutMinutes(preferences, displayTimeoutMinutes);

  // Eine WebUI-Aenderung ist keine lokale Arbeit an der Waage. Deshalb weder
  // das ausgeschaltete HMI wecken noch den laufenden Display-Timeout verlaengern.
  broadcastWebStateFromGlobals();
  return true;
}

static bool setScaleUiModeAndHmiPageFromWeb(ScaleUiMode mode, byte targetPage)
{
  if (mode == SCALE_UI_MODE_SINGLE_DOSE && scaleUiMode != SCALE_UI_MODE_SINGLE_DOSE) {
    const uint32_t nowMs = millis();
    const CoffeeShotSessionStatus shot = coffeeShotSessionStatus(nowMs);
    if (shot.running) {
      appendShotLog("Shot läuft nach Seitenwechsel im Hintergrund");
    } else if (shot.armed) {
      coffeeShotSessionCancelArm();
      appendShotLog("Shot-Bereitschaft durch Seitenwechsel beendet");
    }
    requestSingleDoseAutomationResume(nowMs);
  }
  scaleUiMode = mode;
  shotDisplayInitialised = false;

  if (pageID != targetPage) {
    pageID = targetPage;
    newPageID = targetPage;
    encoderPos = highlightedMenuItemWhenEnteringPage[targetPage];
    menuItemPos = encoderPos;
    pageEntered = true;

    // Die HMI-Seite bleibt mit der WebUI synchron, aber Fernbedienung darf
    // weder das Backlight einschalten noch den lokalen Inaktivitaetstimer
    // zuruecksetzen. Beim naechsten lokalen Wakeup ist bereits die passende
    // Seite vorbereitet.
  }

  broadcastWebStateFromGlobals();
  return true;
}

static bool setScaleUiModeFromWeb(ScaleUiMode mode)
{
  const byte targetPage = mode == SCALE_UI_MODE_SHOT ? 3 : 0;
  return setScaleUiModeAndHmiPageFromWeb(mode, targetPage);
}

static bool handleWebRuntimeCommand(const char* cmd, bool& handled)
{
  handled = true;

  if (cmdEquals(cmd, CMD_MODE_SINGLE_DOSE)) {
    return setScaleUiModeFromWeb(SCALE_UI_MODE_SINGLE_DOSE);
  }

  if (cmdEquals(cmd, CMD_MODE_SHOT)) {
    return setScaleUiModeFromWeb(SCALE_UI_MODE_SHOT);
  }

  if (cmdEquals(cmd, CMD_MODE_DATA)) {
    // WebUI-Daten verlassen den Shot-Modus und zeigen im HMI nur die
    // Daten-Uebersicht. Unterseiten werden weiterhin lokal bedient.
    return setScaleUiModeAndHmiPageFromWeb(SCALE_UI_MODE_SINGLE_DOSE, 14);
  }

  if (cmdEquals(cmd, CMD_MODE_SETTINGS)) {
    // WebUI-Einstellungen verlassen den Shot-Modus und oeffnen im HMI nur
    // die Einstellungs-Startseite. Die WebUI-Untertabs steuern das HMI nicht.
    return setScaleUiModeAndHmiPageFromWeb(SCALE_UI_MODE_SINGLE_DOSE, 1);
  }

  if (cmdEquals(cmd, CMD_AUTODETECT_ON)) {
    setAutodetectCore(true);
    broadcastWebStateFromGlobals();
    return true;
  }

  if (cmdEquals(cmd, CMD_AUTODETECT_OFF)) {
    setAutodetectCore(false);
    broadcastWebStateFromGlobals();
    return true;
  }

  if (cmdStartsWith(cmd, PREFIX_SET_STATS_TOTALS)) {
    return parseAndSetCoffeeStatsTotalsFromWeb(cmd);
  }

  if (cmdStartsWith(cmd, PREFIX_SET_DISPLAY_TIMEOUT)) {
    const int minutes = atoi(cmd + strlen(PREFIX_SET_DISPLAY_TIMEOUT));
    if (minutes < 0) {
      return false;
    }
    return setDisplayTimeoutFromWeb(static_cast<uint16_t>(minutes));
  }

  if (cmdStartsWith(cmd, PREFIX_SET_MAINTENANCE_INTERVALS)) {
    return parseAndSetMaintenanceIntervalsFromWeb(cmd);
  }

  if (cmdStartsWith(cmd, PREFIX_SET_MAINTENANCE_ENABLED)) {
    return parseAndSetMaintenanceEnabledFromWeb(cmd);
  }

  if (cmdEquals(cmd, CMD_RESTART_DEVICE)) {
    coffeeOtaRequestReboot();
    broadcastWebStateFromGlobals();
    return true;
  }

  handled = false;
  return false;
}

static bool handleWebSaveDoseCommand(const char* cmd, bool& handled)
{
  if (!cmdEquals(cmd, CMD_SAVE_DOSE)) {
    handled = false;
    return false;
  }

  handled = true;

  // Defense in depth: do not persist simulated weights as a real dose,
  // even if legacy statusReadyToSave was set before the cycle started.
  // Also use the atomic state snapshot here: WebSocket callbacks do not
  // read mutable cycle-gate internals directly.
  if ((grinderWebSafetySnapshot.load(std::memory_order_acquire) & 0x100UL) != 0) {
    Serial.println("[GBW B4a.4] WebUI dose save blocked: simulated cycle (SSR OFF)");
    return false;
  }
  if (!statusReadyToSave) {
    return false;
  }

  updateSaveCandidateFromActualWeight();
  stopWeightGrinding = actualWeight;
  const float doseWeight = getLastDoseWeight();
  if (doseWeight <= SAVE_MIN_DOSE_G) {
    broadcastWebStateFromGlobals();
    return false;
  }

  addCoffeeStatsDose(doseWeight);

  persistCoffeeStats();

  setSaveReady(false);
  statusSwitchSaveWeightFell = 0;
  statusSwitchSaveWeightRose = 0;

  broadcastWebStateFromGlobals();
  return true;
}

static bool handleCoffeeWebCommand(const char* cmd)
{
  if (!cmd) {
    return false;
  }

  // All active-cycle WebUI *commands* are fail-closed. In particular, do not
  // permit wizard/calibration, mode and profile changes to run before the
  // next loop() safety tick. Passive WebSocket updates remain permitted.
  const uint32_t snapshot = grinderWebSafetySnapshot.load(std::memory_order_acquire);
  const auto webState = static_cast<GrinderController::State>(snapshot & 0xFFUL);
  const GrinderWebCommandPolicy webPolicy = grinderWebCommandPolicy(
      webState, (snapshot & 0x100UL) != 0, cmdEquals(cmd, CMD_SAVE_DOSE));
  if (webPolicy != GrinderWebCommandPolicy::Allow) {
    if (webPolicy == GrinderWebCommandPolicy::AbortAndReject) {
      // Queue the fault and latch physical OFF before returning to WebUI.
      grinderWebAbortRequested.store(true, std::memory_order_release);
      grinderRelayForceOff();
      Serial.println("[GBW B4a.4] WebUI command rejected: safety abort queued (SSR OFF)");
    } else {
      Serial.println("[GBW B4a.4] WebUI simulated dose save rejected (SSR OFF)");
    }
    return false;
  }

  // B4d.1: Remote motor start / top-up is categorically forbidden.
  // Only the local TFT encoder and right button may request a cycle.
  // The router below continues to reject all otherwise unknown commands.
  if (grinderWebIsMotorStartCommand(cmd)) {
    Serial.println("[GBW B4d.1] WebUI motor start rejected");
    return false;
  }

  if (webCommandBlockedByRunningShot(cmd)) {
    return false;
  }

  bool handled = false;
  bool ok = handleWebSelectionCommand(cmd, handled);
  if (handled) {
    return ok;
  }

  ok = handleWebTareCommand(cmd, handled);
  if (handled) {
    return ok;
  }

  ok = handleGrinderMeasureCommand(cmd, handled);
  if (handled) {
    return ok;
  }

  ok = handleWebWizardCommand(cmd, handled);
  if (handled) {
    return ok;
  }

  ok = handleWebMaintenanceCommand(cmd, handled);
  if (handled) {
    return ok;
  }

#if WEBUI_DEBUG_COMMANDS
  ok = handleWebMaintenanceDebugCommand(cmd, handled);
  if (handled) {
    return ok;
  }
#endif

  ok = handleWebRuntimeCommand(cmd, handled);
  if (handled) {
    return ok;
  }

  ok = handleWebSaveDoseCommand(cmd, handled);
  if (handled) {
    return ok;
  }

  return false;
}

void onRootRequest(AsyncWebServerRequest *request) {
  coffeeWebHandleRoot(request);
}

void initWebServer() {
    server.on("/", onRootRequest);
    coffeeWebSetCommandHandler(handleCoffeeWebCommand);
    coffeeWebBegin(server);
    coffeeOtaBegin(server);

    server.begin();
}

//##############################################################
// Time
//##############################################################

void printLocalTime()
{
  if(!readLocalTimeStable(timeinfo)){
    debugln("Failed to obtain time");
    return;
  }
  epocheTimeStamp = time(&now);
}

//##############################################################
// Funktionen Display
//##############################################################

void updateStopWatch()
{
  if (stopWatchRunning == 0) {
    elapsedTimeStopWatch = stopTimeStopWatch - startTimeStopWatch + oldElapsedTimeStopWatch;
  } else {
    elapsedTimeStopWatch = millis() - startTimeStopWatch + oldElapsedTimeStopWatch;
  }
}

void updateStopWatchParts()
{
  stopWatchZehntel = (elapsedTimeStopWatch / MS_PER_TENTH) % 10;
  stopWatchSS = (elapsedTimeStopWatch / MS_PER_SEC) % 60;
  stopWatchMM = (elapsedTimeStopWatch / MS_PER_MIN) % 60;
  stopWatchHH = (elapsedTimeStopWatch / MS_PER_HOUR);
}

void updateStopWatchForDisplay()
{
  updateStopWatch();
  updateStopWatchParts();
}

// Einträge Datum, Sekunden, Minuten und Stunden werden komplett neu gezeichnet 
void RedrawTFTStopWatch(){
  updateStopWatchForDisplay();
  char stopWatchAllesChar[22];
  sprintf(stopWatchAllesChar, "%02d:%02d:%02d.%i\n", stopWatchHH, stopWatchMM, stopWatchSS, stopWatchZehntel); //https://cplusplus.com/reference/cstdio/sprintf/
  oldStopWatchHH = stopWatchHH;                                                                                //https://cplusplus.com/reference/cstdio/printf/
  oldStopWatchMM = stopWatchMM;
  oldStopWatchSS = stopWatchSS;
  oldStopWatchZehntel = stopWatchZehntel;

  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS12);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(stopWatchAllesChar,170,72,GFXFF);
}

void RefreshTFTStopWatch(){
	
updateStopWatchForDisplay();

if(oldStopWatchHH != stopWatchHH){
   char stopWatchAllesChar[22];
   sprintf(stopWatchAllesChar, "%02d:%02d:%02d.%i\n", stopWatchHH, stopWatchMM, stopWatchSS, stopWatchZehntel);
   tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS12);                 // Select the font MonoSpace 12pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(stopWatchAllesChar,170,72,GFXFF);
   oldStopWatchHH = stopWatchHH;
   oldStopWatchMM = stopWatchMM;
   oldStopWatchSS = stopWatchSS;
   oldStopWatchZehntel = stopWatchZehntel;
}

if(oldStopWatchMM != stopWatchMM && oldStopWatchHH == stopWatchHH){
   //stopWatchAsString = (stopWatchMM < 10 ? "0" : "") + stopWatchMMString + (stopWatchSS < 10 ? "0" : "") + stopWatchSSString + stopWatchZehntelString;
   char stopWatchAllesChar[16];
   sprintf(stopWatchAllesChar, "%02d:%02d.%i\n", stopWatchMM, stopWatchSS, stopWatchZehntel);
   tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS12);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(stopWatchAllesChar,170,72,GFXFF);
   oldStopWatchMM = stopWatchMM;
   oldStopWatchSS = stopWatchSS;
   oldStopWatchZehntel = stopWatchZehntel;
}

if(oldStopWatchSS != stopWatchSS && oldStopWatchMM == stopWatchMM && oldStopWatchHH == stopWatchHH){
   //stopWatchAsString = (stopWatchSS < 10 ? "0" : "") + stopWatchSSString + stopWatchZehntelString; //Auffüllen mit "0" bei Werten kleiner als 10
   char stopWatchAllesChar[12];
   sprintf(stopWatchAllesChar, "%02d.%i\n", stopWatchSS, stopWatchZehntel);
   tft.setTextDatum(TR_DATUM); // Set datum to Top Right
   tft.setFreeFont(FSS12);                 // Select the font MonoSpace 9pt
   tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString(stopWatchAllesChar,170,72,GFXFF);
   oldStopWatchSS = stopWatchSS;
   oldStopWatchZehntel = stopWatchZehntel;
}


if(oldStopWatchZehntel != stopWatchZehntel && oldStopWatchSS == stopWatchSS && oldStopWatchMM == stopWatchMM && oldStopWatchHH == stopWatchHH){
   //stopWatchAsString = stopWatchZehntelString;
   char stopWatchAllesChar[6];
   sprintf(stopWatchAllesChar, "%i\n", stopWatchZehntel);
   tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS12);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(stopWatchAllesChar,170,72,GFXFF);
   oldStopWatchZehntel = stopWatchZehntel;
}



  
}

void EraseTFTStopWatch(){
    tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS12);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  
    tft.drawString("                         ",170,72,GFXFF);
}

static int32_t roundedTenths(float value)
{
  return static_cast<int32_t>(lroundf((isfinite(value) ? value : 0.0f) * 10.0f));
}

static void formatShotElapsed(uint32_t elapsedMs, char* destination, size_t destinationSize)
{
  const uint32_t totalTenths = elapsedMs / 100UL;
  const uint32_t tenths = totalTenths % 10UL;
  const uint32_t totalSeconds = totalTenths / 10UL;
  const uint32_t seconds = totalSeconds % 60UL;
  const uint32_t totalMinutes = totalSeconds / 60UL;
  const uint32_t minutes = totalMinutes % 60UL;
  const uint32_t hours = totalMinutes / 60UL;

  if (hours > 0) {
    snprintf(destination, destinationSize, "%02lu:%02lu:%02lu.%lu",
             static_cast<unsigned long>(hours),
             static_cast<unsigned long>(minutes),
             static_cast<unsigned long>(seconds),
             static_cast<unsigned long>(tenths));
  } else {
    snprintf(destination, destinationSize, "%02lu:%02lu.%lu",
             static_cast<unsigned long>(minutes),
             static_cast<unsigned long>(seconds),
             static_cast<unsigned long>(tenths));
  }
}

static const char* shotStatusText(const CoffeeShotSessionStatus& shot)
{
  if (shot.running) return "Shot laeuft";
  if (shot.armed) return "Warte auf Tropfen";
  if (shot.completed) return "Shot fertig";
  return "Tara druecken";
}

static uint16_t shotStatusColor(const CoffeeShotSessionStatus& shot)
{
  if (shot.running) return TFT_GREEN;
  if (shot.armed) return TFT_CYAN;
  if (shot.completed) return TFT_WHITE;
  return 0x7BEF;
}

void RedrawTFTShotPage()
{
  if (pageID != 3) {
    return;
  }

  tft.fillRect(0, 25, 320, 109, TFT_BLACK);
  tft.setTextDatum(TL_DATUM);
  tft.setFreeFont(FSS9);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString("Status:", 24, 32, GFXFF);
  tft.drawString("Zeit:", 24, 56, GFXFF);
  tft.drawString("Gewicht:", 24, 84, GFXFF);
  tft.drawString("Flow:", 24, 108, GFXFF);

  shotDisplayInitialised = false;
  RefreshTFTShotPage();
}

void RefreshTFTShotPage()
{
  if (pageID != 3 || displayOff != 0) {
    return;
  }

  const CoffeeShotSessionStatus shot = coffeeShotSessionStatus(millis());
  const uint32_t displayTenths = shot.elapsed_ms / 100UL;
  const int32_t weightTenths = roundedTenths(shotWeightFiltered);
  const int32_t flowTenths = roundedTenths(shot.current_flow_g_s);
  const bool stateChanged = !shotDisplayInitialised ||
                            oldShotDisplayState != shot.state ||
                            oldShotDisplayArmed != shot.armed ||
                            oldShotDisplayRunning != shot.running ||
                            oldShotDisplayCompleted != shot.completed;

  if (stateChanged) {
    tft.fillRect(90, 28, 210, 20, TFT_BLACK);
    tft.setTextDatum(TR_DATUM);
    tft.setFreeFont(FSS9);
    tft.setTextColor(shotStatusColor(shot), TFT_BLACK);
    tft.drawString(shotStatusText(shot), 300, 32, GFXFF);
    oldShotDisplayState = shot.state;
    oldShotDisplayArmed = shot.armed;
    oldShotDisplayRunning = shot.running;
    oldShotDisplayCompleted = shot.completed;
  }

  if (!shotDisplayInitialised || oldShotDisplayTenths != displayTenths) {
    char timeText[20];
    formatShotElapsed(shot.elapsed_ms, timeText, sizeof(timeText));
    tft.fillRect(92, 49, 208, 28, TFT_BLACK);
    tft.setTextDatum(TR_DATUM);
    tft.setFreeFont(FSS12);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString(timeText, 300, 52, GFXFF);
    oldShotDisplayTenths = displayTenths;
  }

  if (!shotDisplayInitialised || oldShotDisplayWeightTenths != weightTenths) {
    char weightText[24];
    snprintf(weightText, sizeof(weightText), "%.1f g",
             static_cast<double>(weightTenths) / 10.0);
    tft.fillRect(112, 80, 188, 22, TFT_BLACK);
    tft.setTextDatum(TR_DATUM);
    tft.setFreeFont(FSS9);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString(weightText, 300, 84, GFXFF);
    oldShotDisplayWeightTenths = weightTenths;
  }

  if (!shotDisplayInitialised || oldShotDisplayFlowTenths != flowTenths) {
    char flowText[24];
    snprintf(flowText, sizeof(flowText), "%.1f g/s",
             static_cast<double>(flowTenths) / 10.0);
    tft.fillRect(112, 104, 188, 22, TFT_BLACK);
    tft.setTextDatum(TR_DATUM);
    tft.setFreeFont(FSS9);
    tft.setTextColor(TFT_CYAN, TFT_BLACK);
    tft.drawString(flowText, 300, 108, GFXFF);
    oldShotDisplayFlowTenths = flowTenths;
  }

  shotDisplayInitialised = true;
}


//############################################################################################
//
//############################################################################################

void RedrawTFTTimeToCleanMuehle()
{
  if(!readLocalTimeStable(timeinfo)){
    debugln("Failed to obtain time");
    return;
  }
  epocheTimeStamp = time(&now);
  timeTillMuehlenClean = (lastTimeMuehlenReinigungNTP + delayTimeMuehlenReinigung) - time(&now);

  int timeBisMuehlenReinigungSS = (timeTillMuehlenClean/1) % 60;
  int timeBisMuehlenReinigungMM = (timeTillMuehlenClean/(60)) % 60;
  int timeBisMuehlenReinigungHH = (timeTillMuehlenClean/(60*60)) % 24;
  int timeBisMuehlenReinigungDD = (timeTillMuehlenClean/(86400));
  
  

  if (timeTillMuehlenClean >= 0) //lastTimeMuehlenReinigungNTP + delayTimeMuehlenReinigung >= time(&now))
      {
        //uint32_t timeBisReinigung = (delayTimeReinigung - (time(&now) - lastTimeReinigungNTP));
        //int tageBisReinigung = (delayTimeReinigung - (time(&now) - lastTimeReinigungNTP))/86400;
        menuentryTageReinigung = String("Reinigung in          ");
        menuItemsOfPage[11][0] = menuentryTageReinigung;
        tft.setTextDatum(TL_DATUM); // Set datum to Top Right
        tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.drawString(menuentryTageReinigung, 24,32,GFXFF);
        oldDisplay_BisOderSeit_MuehlenClean = display_BisOderSeit_MuehlenClean;
        //DrawTFTTageBisReinigungMuehle();
      }
  if (timeTillMuehlenClean < 0) //lastTimeMuehlenReinigungNTP + delayTimeMuehlenReinigung < time(&now))
      {
        //uint32_t timeBisReinigung = (time(&now) - (lastTimeMuehlenReinigungNTP + delayTimeMuehlenReinigung))/86400;
        menuentryTageReinigung = String("faellig seit              ");
        menuItemsOfPage[11][0] = menuentryTageReinigung;
        tft.setTextDatum(TL_DATUM); // Set datum to Top Right
        tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.drawString(menuentryTageReinigung, 24,32,GFXFF);
        oldDisplay_BisOderSeit_MuehlenClean = display_BisOderSeit_MuehlenClean;
        //DrawTFTTageBisReinigungMuehle();
      }
      
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(String(abs(timeBisMuehlenReinigungDD)) + ((abs(timeBisMuehlenReinigungDD) == 1? " Tag":" Tagen")),300,32,GFXFF);// Darstellung HH:MM:SS bis Reinigung 
       
  char timeBisMuehlenReinigungHHMMSSChar[20];
  sprintf(timeBisMuehlenReinigungHHMMSSChar, "%02d:%02d:%02d\n", abs(timeBisMuehlenReinigungHH), abs(timeBisMuehlenReinigungMM), abs(timeBisMuehlenReinigungSS));
  //timeHHMMSS = " " + String(timeChar) + " ";
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(timeBisMuehlenReinigungHHMMSSChar,300,52,GFXFF);
  
}

void RedrawTFTTimeToCleanKaffeem()
{
  if(!readLocalTimeStable(timeinfo)){
    debugln("Failed to obtain time");
    return;
  }
  epocheTimeStamp = time(&now);
  timeTillKaffeemClean = (lastTimeKaffeemReinigungNTP + delayTimeKaffeemReinigung) - time(&now);

  int timeBisKaffeemReinigungSS = (timeTillKaffeemClean/1) % 60;
  int timeBisKaffeemReinigungMM = (timeTillKaffeemClean/(60)) % 60;
  int timeBisKaffeemReinigungHH = (timeTillKaffeemClean/(60*60)) % 24;
  int timeBisKaffeemReinigungDD = (timeTillKaffeemClean/(86400));

  if (timeTillKaffeemClean >= 0)
      {
        //uint32_t timeBisReinigung = (delayTimeReinigung - (time(&now) - lastTimeReinigungNTP));
        //int tageBisReinigung = (delayTimeReinigung - (time(&now) - lastTimeReinigungNTP))/86400;
        menuentryTageReinigung = String("Reinigung in          ");
        menuItemsOfPage[11][0] = menuentryTageReinigung;
        tft.setTextDatum(TL_DATUM); // Set datum to Top Right
        tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.drawString(menuentryTageReinigung, 24,32,GFXFF);
        oldDisplay_BisOderSeit_KaffeemClean = display_BisOderSeit_KaffeemClean;
        //DrawTFTTageBisReinigungMuehle();
      }
  if (timeTillKaffeemClean < 0)
      {
        //uint32_t timeBisReinigung = (time(&now) - (lastTimeMuehlenReinigungNTP + delayTimeMuehlenReinigung))/86400;
        menuentryTageReinigung = String("faellig seit              ");
        menuItemsOfPage[11][0] = menuentryTageReinigung;
        tft.setTextDatum(TL_DATUM); // Set datum to Top Right
        tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.drawString(menuentryTageReinigung, 24,32,GFXFF);
        oldDisplay_BisOderSeit_KaffeemClean = display_BisOderSeit_KaffeemClean;
        //DrawTFTTageBisReinigungMuehle();
      }
       
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(String(abs(timeBisKaffeemReinigungDD)) + ((abs(timeBisKaffeemReinigungDD) == 1? " Tag":" Tagen")),300,32,GFXFF);// Darstellung HH:MM:SS bis Reinigung 
       
  char timeBisKaffeemReinigungHHMMSSChar[20];
  sprintf(timeBisKaffeemReinigungHHMMSSChar, "%02d:%02d:%02d\n", abs(timeBisKaffeemReinigungHH), abs(timeBisKaffeemReinigungMM), abs(timeBisKaffeemReinigungSS));
  //timeHHMMSS = " " + String(timeChar) + " ";
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(timeBisKaffeemReinigungHHMMSSChar,300,52,GFXFF);
  
}

void RedrawTFTTimeToChangeFilter()
{
  if(!readLocalTimeStable(timeinfo)){
    debugln("Failed to obtain time");
    return;
  }
  epocheTimeStamp = time(&now);
  timeTillFilterChange = (lastTimeFilterWechselNTP + delayTimeFilterWechsel) - time(&now);

  int timeBisFilterWechselSS = (timeTillFilterChange/1) % 60;
  int timeBisFilterWechselMM = (timeTillFilterChange/(60)) % 60;
  int timeBisFilterWechselHH = (timeTillFilterChange/(60*60)) % 24;
  int timeBisFilterWechselDD = (timeTillFilterChange/(86400));

  if (timeTillFilterChange >= 0)
      {
        //uint32_t timeBisReinigung = (delayTimeReinigung - (time(&now) - lastTimeReinigungNTP));
        //int tageBisReinigung = (delayTimeReinigung - (time(&now) - lastTimeReinigungNTP))/86400;
        menuentryTageReinigung = String("Filterwechsel in          ");
        menuItemsOfPage[11][0] = menuentryTageReinigung;
        tft.setTextDatum(TL_DATUM); // Set datum to Top Right
        tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.drawString(menuentryTageReinigung, 24,32,GFXFF);
        oldDisplay_BisOderSeit_FilterChange = display_BisOderSeit_FilterChange;
        //DrawTFTTageBisReinigungMuehle();
      }
  if (timeTillFilterChange < 0)
      {
        //uint32_t timeBisReinigung = (time(&now) - (lastTimeMuehlenReinigungNTP + delayTimeMuehlenReinigung))/86400;
        menuentryTageReinigung = String("faellig seit              ");
        menuItemsOfPage[11][0] = menuentryTageReinigung;
        tft.setTextDatum(TL_DATUM); // Set datum to Top Right
        tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.drawString(menuentryTageReinigung, 24,32,GFXFF);
        oldDisplay_BisOderSeit_FilterChange = display_BisOderSeit_FilterChange;
        //DrawTFTTageBisReinigungMuehle();
      }
       
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(String(abs(timeBisFilterWechselDD)) + ((abs(timeBisFilterWechselDD) == 1? " Tag":" Tagen")),300,32,GFXFF);// Darstellung HH:MM:SS bis Reinigung 
       
  char timeBisFilterWechselHHMMSSChar[20];
  sprintf(timeBisFilterWechselHHMMSSChar, "%02d:%02d:%02d\n", abs(timeBisFilterWechselHH), abs(timeBisFilterWechselMM), abs(timeBisFilterWechselSS));
  //timeHHMMSS = " " + String(timeChar) + " ";
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(timeBisFilterWechselHHMMSSChar,300,52,GFXFF);
  
}


void RefreshTFTTimeToCleanMuehle()
{
  if(!readLocalTimeStable(timeinfo)){
    debugln("Failed to obtain time");
    return;
  }
  epocheTimeStamp = time(&now);
  timeTillMuehlenClean = (lastTimeMuehlenReinigungNTP + delayTimeMuehlenReinigung) - time(&now);

  int timeBisMuehlenReinigungSS = (timeTillMuehlenClean/1) % 60;
  int timeBisMuehlenReinigungMM = (timeTillMuehlenClean/(60)) % 60;
  int timeBisMuehlenReinigungHH = (timeTillMuehlenClean/(60*60)) % 24;
  int timeBisMuehlenReinigungDD = (timeTillMuehlenClean/(86400));
  


  if (timeTillMuehlenClean >= 0 && oldDisplay_BisOderSeit_MuehlenClean != display_BisOderSeit_MuehlenClean) // + delayTimeMuehlenReinigung >= time(&now))
      {
        //uint32_t timeBisReinigung = (delayTimeReinigung - (time(&now) - lastTimeReinigungNTP));
        //int tageBisReinigung = (delayTimeReinigung - (time(&now) - lastTimeReinigungNTP))/86400;
        menuentryTageReinigung = String("Reinigung in          ");
        menuItemsOfPage[11][0] = menuentryTageReinigung;
        tft.setTextDatum(TL_DATUM); // Set datum to Top Right
        tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.drawString(menuentryTageReinigung, 24,32,GFXFF);
        oldDisplay_BisOderSeit_MuehlenClean = display_BisOderSeit_MuehlenClean;
        //DrawTFTTageBisReinigungMuehle();
      }
  if (timeTillMuehlenClean < 0 && oldDisplay_BisOderSeit_MuehlenClean != display_BisOderSeit_MuehlenClean) //lastTimeMuehlenReinigungNTP + delayTimeMuehlenReinigung < time(&now))
      {
        //uint32_t timeBisReinigung = (time(&now) - (lastTimeMuehlenReinigungNTP + delayTimeMuehlenReinigung))/86400;
        menuentryTageReinigung = String("faellig seit              ");
        menuItemsOfPage[11][0] = menuentryTageReinigung;
        tft.setTextDatum(TL_DATUM); // Set datum to Top Right
        tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.drawString(menuentryTageReinigung, 24,32,GFXFF);
        oldDisplay_BisOderSeit_MuehlenClean = display_BisOderSeit_MuehlenClean;
        //DrawTFTTageBisReinigungMuehle();
      }

       
  if (oldTimeBisMuehlenReinigungDD != timeBisMuehlenReinigungDD){
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(String(abs(timeBisMuehlenReinigungDD)) + ((abs(timeBisMuehlenReinigungDD) == 1? " Tag":" Tagen")),300,32,GFXFF);// Darstellung HH:MM:SS bis Reinigung 
       
  char timeBisReinigungHHMMSSChar[18];
  sprintf(timeBisReinigungHHMMSSChar, "%02d:%02d:%02d\n", abs(timeBisMuehlenReinigungHH), abs(timeBisMuehlenReinigungMM), abs(timeBisMuehlenReinigungSS));
  //timeHHMMSS = " " + String(timeChar) + " ";
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(timeBisReinigungHHMMSSChar,300,52,GFXFF);
  oldTimeBisMuehlenReinigungDD = timeBisMuehlenReinigungDD;
  oldTimeBisMuehlenReinigungHH = timeBisMuehlenReinigungHH;
  oldTimeBisMuehlenReinigungMM = timeBisMuehlenReinigungMM;
  oldTimeBisMuehlenReinigungSS = timeBisMuehlenReinigungSS;
  }

  if (oldTimeBisMuehlenReinigungHH != timeBisMuehlenReinigungHH){
  char timeBisReinigungHHMMSSChar[18];
  sprintf(timeBisReinigungHHMMSSChar, "%02d:%02d:%02d\n", abs(timeBisMuehlenReinigungHH), abs(timeBisMuehlenReinigungMM), abs(timeBisMuehlenReinigungSS));
  //timeHHMMSS = " " + String(timeChar) + " ";
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(timeBisReinigungHHMMSSChar,300,52,GFXFF);
  
  oldTimeBisMuehlenReinigungHH = timeBisMuehlenReinigungHH;
  oldTimeBisMuehlenReinigungMM = timeBisMuehlenReinigungMM;
  oldTimeBisMuehlenReinigungSS = timeBisMuehlenReinigungSS;
  
  }

  if (oldTimeBisMuehlenReinigungMM != timeBisMuehlenReinigungMM){
  char timeBisReinigungHHMMSSChar[14];
  sprintf(timeBisReinigungHHMMSSChar, "%02d:%02d\n", abs(timeBisMuehlenReinigungMM), abs(timeBisMuehlenReinigungSS));
  //timeHHMMSS = " " + String(timeChar) + " ";
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(timeBisReinigungHHMMSSChar,300,52,GFXFF);
  
  oldTimeBisMuehlenReinigungMM = timeBisMuehlenReinigungMM;
  oldTimeBisMuehlenReinigungSS = timeBisMuehlenReinigungSS;
  }

  if (oldTimeBisMuehlenReinigungSS != timeBisMuehlenReinigungSS){
  char timeBisReinigungHHMMSSChar[8];
  sprintf(timeBisReinigungHHMMSSChar, "%02d\n", abs(timeBisMuehlenReinigungSS));
  //timeHHMMSS = " " + String(timeChar) + " ";
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(timeBisReinigungHHMMSSChar,300,52,GFXFF);
  
  oldTimeBisMuehlenReinigungSS = timeBisMuehlenReinigungSS;
  }
        
}

void RefreshTFTTimeToCleanKaffeem()
{
  if(!readLocalTimeStable(timeinfo)){
    debugln("Failed to obtain time");
    return;
  }
  epocheTimeStamp = time(&now);
  timeTillKaffeemClean = (lastTimeKaffeemReinigungNTP + delayTimeKaffeemReinigung) - time(&now);
  
  int timeBisKaffemReinigungSS = (timeTillKaffeemClean/1) % 60;
  int timeBisKaffemReinigungMM = (timeTillKaffeemClean/(60)) % 60;
  int timeBisKaffemReinigungHH = (timeTillKaffeemClean/(60*60)) % 24;
  int timeBisKaffemReinigungDD = (timeTillKaffeemClean/(86400));

  
  if (timeTillKaffeemClean >= 0 && oldDisplay_BisOderSeit_KaffeemClean != display_BisOderSeit_KaffeemClean) // + delayTimeKaffeemReinigung >= time(&now))
      {
        //uint32_t timeBisReinigung = (delayTimeReinigung - (time(&now) - lastTimeReinigungNTP));
        //int tageBisReinigung = (delayTimeReinigung - (time(&now) - lastTimeReinigungNTP))/86400;
        menuentryTageReinigung = String("Reinigung in          ");
        menuItemsOfPage[11][0] = menuentryTageReinigung;
        tft.setTextDatum(TL_DATUM); // Set datum to Top Right
        tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.drawString(menuentryTageReinigung, 24,32,GFXFF);
        oldDisplay_BisOderSeit_KaffeemClean = display_BisOderSeit_KaffeemClean;
        //DrawTFTTageBisReinigungMuehle();
      }
  if (timeTillKaffeemClean < 0 && oldDisplay_BisOderSeit_KaffeemClean != display_BisOderSeit_KaffeemClean)
      {
        //uint32_t timeBisReinigung = (time(&now) - (lastTimeKaffeemReinigungNTP + delayTimeKaffeemReinigung))/86400;
        menuentryTageReinigung = String("faellig seit              ");
        menuItemsOfPage[11][0] = menuentryTageReinigung;
        tft.setTextDatum(TL_DATUM); // Set datum to Top Right
        tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.drawString(menuentryTageReinigung, 24,32,GFXFF);
        oldDisplay_BisOderSeit_KaffeemClean = display_BisOderSeit_KaffeemClean;
        //DrawTFTTageBisReinigungMuehle();
      }

       
  if (oldTimeBisKaffeemReinigungDD != timeBisKaffemReinigungDD){
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(String(abs(timeBisKaffemReinigungDD)) + ((abs(timeBisKaffemReinigungDD) == 1? " Tag":" Tagen")),300,32,GFXFF);// Darstellung HH:MM:SS bis Reinigung 
       
  char timeBisReinigungHHMMSSChar[18];
  sprintf(timeBisReinigungHHMMSSChar, "%02d:%02d:%02d\n", abs(timeBisKaffemReinigungHH), abs(timeBisKaffemReinigungMM), abs(timeBisKaffemReinigungSS));
  //timeHHMMSS = " " + String(timeChar) + " ";
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(timeBisReinigungHHMMSSChar,300,52,GFXFF);
  oldTimeBisKaffeemReinigungDD = timeBisKaffemReinigungDD;
  oldTimeBisKaffeemReinigungHH = timeBisKaffemReinigungHH;
  oldTimeBisKaffeemReinigungMM = timeBisKaffemReinigungMM;
  oldTimeBisKaffeemReinigungSS = timeBisKaffemReinigungSS;
  }

  if (oldTimeBisKaffeemReinigungHH != timeBisKaffemReinigungHH){
  char timeBisReinigungHHMMSSChar[18];
  sprintf(timeBisReinigungHHMMSSChar, "%02d:%02d:%02d\n", abs(timeBisKaffemReinigungHH), abs(timeBisKaffemReinigungMM), abs(timeBisKaffemReinigungSS));
  //timeHHMMSS = " " + String(timeChar) + " ";
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(timeBisReinigungHHMMSSChar,300,52,GFXFF);
  
  oldTimeBisKaffeemReinigungHH = timeBisKaffemReinigungHH;
  oldTimeBisKaffeemReinigungMM = timeBisKaffemReinigungMM;
  oldTimeBisKaffeemReinigungSS = timeBisKaffemReinigungSS;
  
  }

  if (oldTimeBisKaffeemReinigungMM != timeBisKaffemReinigungMM){
  char timeBisReinigungHHMMSSChar[14];
  sprintf(timeBisReinigungHHMMSSChar, "%02d:%02d\n", abs(timeBisKaffemReinigungMM), abs(timeBisKaffemReinigungSS));
  //timeHHMMSS = " " + String(timeChar) + " ";
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(timeBisReinigungHHMMSSChar,300,52,GFXFF);
  
  oldTimeBisKaffeemReinigungMM = timeBisKaffemReinigungMM;
  oldTimeBisKaffeemReinigungSS = timeBisKaffemReinigungSS;
  }

  if (oldTimeBisKaffeemReinigungSS != timeBisKaffemReinigungSS){
  char timeBisReinigungHHMMSSChar[8];
  sprintf(timeBisReinigungHHMMSSChar, "%02d\n", abs(timeBisKaffemReinigungSS));
  //timeHHMMSS = " " + String(timeChar) + " ";
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(timeBisReinigungHHMMSSChar,300,52,GFXFF);
  
  oldTimeBisKaffeemReinigungSS = timeBisKaffemReinigungSS;
  }
        
}

void RefreshTFTTimeToChangeFilter()
{
  if(!readLocalTimeStable(timeinfo)){
    debugln("Failed to obtain time");
    return;
  }
  epocheTimeStamp = time(&now);
  timeTillFilterChange = (lastTimeFilterWechselNTP + delayTimeFilterWechsel) - time(&now);

  int timeBisFilterWechselSS = (timeTillFilterChange/1) % 60;
  int timeBisFilterWechselMM = (timeTillFilterChange/(60)) % 60;
  int timeBisFilterWechselHH = (timeTillFilterChange/(60*60)) % 24;
  int timeBisFilterWechselDD = (timeTillFilterChange/(86400));

 
  if (timeTillKaffeemClean >= 0 && oldDisplay_BisOderSeit_FilterChange != display_BisOderSeit_FilterChange)
      {
        //uint32_t timeBisReinigung = (delayTimeReinigung - (time(&now) - lastTimeReinigungNTP));
        //int tageBisReinigung = (delayTimeReinigung - (time(&now) - lastTimeReinigungNTP))/86400;
        menuentryTageReinigung = String("Reinigung in          ");
        menuItemsOfPage[11][0] = menuentryTageReinigung;
        tft.setTextDatum(TL_DATUM); // Set datum to Top Right
        tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.drawString(menuentryTageReinigung, 24,32,GFXFF);
        oldDisplay_BisOderSeit_FilterChange = display_BisOderSeit_FilterChange;
        //DrawTFTTageBisReinigungMuehle();
      }
  if (timeTillKaffeemClean >= 0 && oldDisplay_BisOderSeit_FilterChange != display_BisOderSeit_FilterChange)
      {
        //uint32_t timeBisReinigung = (time(&now) - (lastTimeKaffeemReinigungNTP + delayTimeKaffeemReinigung))/86400;
        menuentryTageReinigung = String("faellig seit              ");
        menuItemsOfPage[11][0] = menuentryTageReinigung;
        tft.setTextDatum(TL_DATUM); // Set datum to Top Right
        tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.drawString(menuentryTageReinigung, 24,32,GFXFF);
        oldDisplay_BisOderSeit_FilterChange = display_BisOderSeit_FilterChange;
        //DrawTFTTageBisReinigungMuehle();
      }

       
  if (oldTimeBisFilterWechselDD != timeBisFilterWechselDD){
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(String(abs(timeBisFilterWechselDD)) + ((abs(timeBisFilterWechselDD) == 1? " Tag":" Tagen")),300,32,GFXFF);// Darstellung HH:MM:SS bis Reinigung 
       
  char timeBisReinigungHHMMSSChar[18];
  sprintf(timeBisReinigungHHMMSSChar, "%02d:%02d:%02d\n", abs(timeBisFilterWechselHH), abs(timeBisFilterWechselMM), abs(timeBisFilterWechselSS));
  //timeHHMMSS = " " + String(timeChar) + " ";
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(timeBisReinigungHHMMSSChar,300,52,GFXFF);
  oldTimeBisFilterWechselDD = timeBisFilterWechselDD;
  oldTimeBisFilterWechselHH = timeBisFilterWechselHH;
  oldTimeBisFilterWechselMM = timeBisFilterWechselMM;
  oldTimeBisFilterWechselSS = timeBisFilterWechselSS;
  }

  if (oldTimeBisFilterWechselHH != timeBisFilterWechselHH){
  char timeBisReinigungHHMMSSChar[18];
  sprintf(timeBisReinigungHHMMSSChar, "%02d:%02d:%02d\n", abs(timeBisFilterWechselHH), abs(timeBisFilterWechselMM), abs(timeBisFilterWechselSS));
  //timeHHMMSS = " " + String(timeChar) + " ";
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(timeBisReinigungHHMMSSChar,300,52,GFXFF);
  
  oldTimeBisFilterWechselHH = timeBisFilterWechselHH;
  oldTimeBisFilterWechselMM = timeBisFilterWechselMM;
  oldTimeBisFilterWechselSS = timeBisFilterWechselSS;
  
  }

  if (oldTimeBisFilterWechselMM != timeBisFilterWechselMM){
  char timeBisReinigungHHMMSSChar[14];
  sprintf(timeBisReinigungHHMMSSChar, "%02d:%02d\n", abs(timeBisFilterWechselMM), abs(timeBisFilterWechselSS));
  //timeHHMMSS = " " + String(timeChar) + " ";
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(timeBisReinigungHHMMSSChar,300,52,GFXFF);
  
  oldTimeBisFilterWechselMM = timeBisFilterWechselMM;
  oldTimeBisFilterWechselSS = timeBisFilterWechselSS;
  }

  if (oldTimeBisFilterWechselSS != timeBisFilterWechselSS){
  char timeBisReinigungHHMMSSChar[8];
  sprintf(timeBisReinigungHHMMSSChar, "%02d\n", abs(timeBisFilterWechselSS));
  //timeHHMMSS = " " + String(timeChar) + " ";
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(timeBisReinigungHHMMSSChar,300,52,GFXFF);
  
  oldTimeBisFilterWechselSS = timeBisFilterWechselSS;
  }
        
}
//############################################################################################
//
//############################################################################################


void RedrawTFTTime()
{
  // Auf der Single-Dose-Seite liegt waehrend eines laufenden Shots
  // die Sperranzeige im gleichen Inhaltsbereich wie Datum und Uhrzeit.
  // Deshalb darf die normale Uhr dort nichts ueberzeichnen.
  if (pageID == 0 && isShotRunningNow()) {
    return;
  }

  if(!readLocalTimeStable(timeinfo)){
    debugln("Failed to obtain time");
    return;
  }
    epocheTimeStamp = time(&now);
    // Darstellung Wochentag und Datum
    strftime(timeCharDate,sizeof(timeCharDate),"%d.%m.%y", &timeinfo);
    
    strftime(timeCharDate,sizeof(timeCharDate),"%d.%m.%y", &timeinfo);
    //String dateString = String(dayNames[timeinfo.tm_wday]);
    timeDDMMYY = "         " + String(timeCharDate) + " ";           //dateString + ", "+
    tft.setTextDatum(TR_DATUM); // Set datum to Top Right
    tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString(timeDDMMYY,300,32,GFXFF); 
    oldweekday = timeinfo.tm_wday;

    // Darstellung Zeit 
    char timeChar[20];
    strftime(timeChar,sizeof(timeChar),"%H:%M:%S", &timeinfo);
    timeHHMMSS = " " + String(timeChar) + " ";
    tft.setTextDatum(TR_DATUM); // Set datum to Top Right
    tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString(timeHHMMSS,300,52,GFXFF);

    // RedrawTFTTime() zeichnet Datum/Uhrzeit komplett neu.
    // Danach die Vergleichswerte synchronisieren, damit die
    // folgenden Teilupdates nicht auf einem alten Zustand aufsetzen.
    oldtimeHH = timeinfo.tm_hour;
    oldtimeMM = timeinfo.tm_min;
    oldtimeSS = timeinfo.tm_sec;
}
void EraseTFTTime()
{
    tft.setTextDatum(TR_DATUM); // Set datum to Top Right
    tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString("                      ",300,32,GFXFF);
    tft.drawString("                      ",300,52,GFXFF);
}
// Einträge Datum, Sekunden, Minuten und Stunden werden nur bei Veränderung neu gezeichnet 
void RefreshTFTTime()
  {
    // Solange ein Shot auf Seite 0 im Hintergrund weiterlaeuft,
    // aktualisiert ausschliesslich die Sperranzeige ihre Werte.
    // Die normale Uhr wuerde sonst Sekunden, Minuten und Stunden
    // wieder in den gesperrten Inhaltsbereich zeichnen.
    if (pageID == 0 && isShotRunningNow())
    {
      return;
    }

    if (dateTimeDisplayed[pageID]==1)
    {
    if(!readLocalTimeStable(timeinfo)){
    debugln("Failed to obtain time");
    return;
  }
  
    epocheTimeStamp = time(&now);
    // Darstellung Wochentag und Datum
    strftime(timeCharDate,sizeof(timeCharDate),"%d.%m.%y", &timeinfo);
    if (oldweekday != timeinfo.tm_wday)
    {
     strftime(timeCharDate,sizeof(timeCharDate),"%d.%m.%y", &timeinfo);
     //String dateString = String(dayNames[timeinfo.tm_wday]);
     timeDDMMYY = "         " + String(timeCharDate) + " ";        //dateString + ", "+
     tft.setTextDatum(TR_DATUM); // Set datum to Top Right
     tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
     tft.setTextColor(TFT_WHITE, TFT_BLACK);
     tft.drawString(timeDDMMYY,300,32,GFXFF); 
     oldweekday = timeinfo.tm_wday;
    }
    
   // Refresh nur, wenn sich die Zeit seit dem letzten Mal geändert hat, sonst flickert es.
    if (oldtimeHH != timeinfo.tm_hour)
    {
      strftime(timeCharHH,sizeof(timeCharHH),"%H", &timeinfo);
      strftime(timeCharMM,sizeof(timeCharMM),"%M", &timeinfo);
      strftime(timeCharSS,sizeof(timeCharSS),"%S", &timeinfo);
      timeHHMMSS = " " + String(timeCharHH) + ":" + String(timeCharMM) + ":" + String(timeCharSS) + " ";
      tft.setTextDatum(TR_DATUM); // Set datum to Top Right
      tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
      tft.setTextColor(TFT_WHITE, TFT_BLACK);
      tft.drawString(timeHHMMSS,300,52,GFXFF);
      oldtimeHH = timeinfo.tm_hour;
      oldtimeMM = timeinfo.tm_min;
      oldtimeSS = timeinfo.tm_sec;
    }
    if (oldtimeMM != timeinfo.tm_min && oldtimeHH == timeinfo.tm_hour)
    {
      strftime(timeCharHH,sizeof(timeCharHH),"%H", &timeinfo);
      strftime(timeCharMM,sizeof(timeCharMM),"%M", &timeinfo);
      strftime(timeCharSS,sizeof(timeCharSS),"%S", &timeinfo);
      timeHHMMSS = String(timeCharMM) + ":" + String(timeCharSS) + " ";
      tft.setTextDatum(TR_DATUM); // Set datum to Top Right
      tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
      tft.setTextColor(TFT_WHITE, TFT_BLACK);
      tft.drawString(timeHHMMSS,300,52,GFXFF);
      oldtimeMM = timeinfo.tm_min;
      oldtimeSS = timeinfo.tm_sec;
    }
    if (oldtimeSS != timeinfo.tm_sec && oldtimeMM == timeinfo.tm_min && oldtimeHH == timeinfo.tm_hour)
    {
      strftime(timeCharHH,sizeof(timeCharHH),"%H", &timeinfo);
      strftime(timeCharMM,sizeof(timeCharMM),"%M", &timeinfo);
      strftime(timeCharSS,sizeof(timeCharSS),"%S", &timeinfo);
      timeHHMMSS = String(timeCharSS) + " ";
      tft.setTextDatum(TR_DATUM); // Set datum to Top Right
      tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
      tft.setTextColor(TFT_WHITE, TFT_BLACK);
      tft.drawString(timeHHMMSS,300,52,GFXFF);
      oldtimeSS = timeinfo.tm_sec;
    }
    }
  }


void RefreshTFTMahlgewichte()
{
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  if (groundWeightForever <= 1000)
  {
    tft.drawString(String(groundWeightForever, 0) + " g",300,32,GFXFF);
  }
  if (groundWeightForever > 1000)
  {
    groundWeightForeverDisplayed = groundWeightForever/1000;
    tft.drawString(String(groundWeightForeverDisplayed, 1) + " kg",300,32,GFXFF);
  }
  if (!maintenanceMuehleEnabled)
  {
    tft.drawString("-",300,52,GFXFF);
  }
  else if (groundWeightSinceClean <= 1000)
  {
    tft.drawString(String(groundWeightSinceClean, 0) + " g",300,52,GFXFF);
  }
  else
  {
    groundWeightSinceCleanDisplayed = groundWeightSinceClean/1000;
    tft.drawString(String(groundWeightSinceCleanDisplayed, 1) + " kg",300,52,GFXFF);
  }

}

void RefreshTFTShots()
{
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(String(shotCounterForever),300,32,GFXFF);
  tft.drawString(maintenanceMuehleEnabled ? String(shotCounterSinceClean) : String("-"),300,52,GFXFF);
}



void RefreshTFTIPAdresse()
{
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  //localIPAsChar = WiFi.localIP();
  //localIPAsString = String(localIPAsChar);
  tft.drawString(String(WiFi.localIP().toString()),300,32,GFXFF);
  //debug("IP-Adresse: ");
  //debugln(localIPAsString);
}

void DrawTFTTageBisReinigungMuehle()
{
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(String(abs(tageBisMuehlenReinigung)) + ((tageBisMuehlenReinigung == 1? " Tag":" Tagen")),300,32,GFXFF);
}

void DrawTFTTageBisReinigungKaffeem()
{
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(String(abs(tageBisKaffeemReinigung)) + ((tageBisKaffeemReinigung == 1? " Tag":" Tagen")),300,32,GFXFF);
}

void DrawTFTTageBisFilterwechsel()
{
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(String(abs(tageBisFilterwechsel)) + ((tageBisFilterwechsel == 1? " Tag":" Tagen")),300,32,GFXFF);
}

void EraseTFTShotsIPMahlgew()
{
  
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString("                           ",300,32,GFXFF);
  tft.drawString("                           ",300,52,GFXFF);

}

void RedrawTFTWarnungen()
{
  if (warnungenDisplayed[pageID] == 0) {
    return;
  }

  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_RED, TFT_BLACK);
  if (warnungenDisplayed[pageID] == 1)
  {
  
    debug("anzahlWarnungen: ");
    debugln(anzahlWarnungen);

  if(displayMuehleReinigen == 1 && anzahlWarnungen == 1)    // olddisplayMuehleReinigen wird beim Klick auf den Encoder (buttonPressedRotarySW = 1), den mittleren oder den Rechten Button auf null gesetzt
  {
    tft.setTextDatum(TR_DATUM); // Set datum to Top Right
    tft.drawString(String("   Muehle reinigen"),300,112,GFXFF);
  
  }
  if(displayMuehleReinigen == 1 && anzahlWarnungen == 2)   
  {
    tft.setTextDatum(TR_DATUM); // Set datum to Top Right
    tft.drawString(String("   Muehle reinigen"),300,92,GFXFF);
    
  }
  if(displayMuehleReinigen == 1 && anzahlWarnungen == 3)  
  {
    tft.setTextDatum(TR_DATUM); // Set datum to Top Right
    tft.drawString(String("   Muehle reinigen"),300,72,GFXFF);
    
  }

  // Warnung Kaffeemaschine reinigen
  if((displayKaffeemReinigen == 1 && anzahlWarnungen == 1) || (displayKaffeemReinigen == 1 && anzahlWarnungen == 2 && displayMuehleReinigen == 1))    
  {
    tft.setTextDatum(TR_DATUM); // Set datum to Top Right
    tft.drawString(String("Kaffeem. reinigen"),300,112,GFXFF);
  }
  if((displayKaffeemReinigen == 1 && anzahlWarnungen == 3) || (displayKaffeemReinigen == 1 && anzahlWarnungen == 2 && displayFilterwechseln == 1))   
  {
    tft.setTextDatum(TR_DATUM); // Set datum to Top Right
    tft.drawString(String("Kaffeem. reinigen"),300,92,GFXFF);
  }


  // Warnung Filter wechseln
  if(displayFilterwechseln == 1)                                 // wird immer in der untersten Reihe angezeigt
  {
    
    if (displayFilterwechseln == 1)
    {
      tft.setTextDatum(TR_DATUM); // Set datum to Top Right
      tft.drawString(String("    Filter wechseln"),300,112,GFXFF);
    }
  }

  if (anzahlWarnungen == 0)
  {
    tft.setTextDatum(TR_DATUM); // Set datum to Top Right
    tft.drawString(String("                           "),300,72,GFXFF);
    tft.drawString(String("                             "),300,92,GFXFF);
    tft.drawString(String("                             "),300,112,GFXFF);
  }
  if (anzahlWarnungen == 1)
  {
    tft.setTextDatum(TR_DATUM); // Set datum to Top Right
    tft.drawString(String("                           "),300,72,GFXFF);
    tft.drawString(String("                             "),300,92,GFXFF);
  }
  if (anzahlWarnungen == 2)
  {
    tft.setTextDatum(TR_DATUM); // Set datum to Top Right
    tft.drawString(String("                           "),300,72,GFXFF);
  }

  
  
  }
}

static void drawTFTBluetoothRune(uint16_t color, bool crossedOut)
{
  const int x = 264;
  const int y = 0;
  tft.fillRect(x, y, 16, 16, TFT_BLACK);

  tft.drawLine(x + 7, y + 2, x + 7, y + 14, color);
  tft.drawLine(x + 7, y + 2, x + 12, y + 6, color);
  tft.drawLine(x + 12, y + 6, x + 7, y + 8, color);
  tft.drawLine(x + 7, y + 8, x + 12, y + 11, color);
  tft.drawLine(x + 12, y + 11, x + 7, y + 14, color);
  tft.drawLine(x + 7, y + 8, x + 3, y + 5, color);
  tft.drawLine(x + 7, y + 8, x + 3, y + 12, color);

  if (crossedOut) {
    tft.drawLine(x + 2, y + 14, x + 14, y + 2, color);
  }
}

void RefreshTFTBluetoothStatus()
{
  const CoffeeBleScaleStatus ble = coffeeBleScaleStatus();
  if (ble.connected) {
    drawTFTBluetoothRune(TFT_GREEN, false);
  } else if (ble.started || ble.advertising) {
    drawTFTBluetoothRune(TFT_BLUE, false);
  } else {
    drawTFTBluetoothRune(0x7BEF, true);
  }

  oldBleStartedDisplayed = ble.started;
  oldBleAdvertisingDisplayed = ble.advertising;
  oldBleConnectedDisplayed = ble.connected;
  bleHeaderStatusInitialised = true;
}

void RefreshTFTWLANConnected(uint8_t signalLevel)
{
   const int x = 284;
   const int y = 0;
   tft.fillRect(x, y, 16, 16, TFT_BLACK);

   // Kompakte quantitative WLAN-Anzeige im bestehenden 16x16-Headerfeld.
   // 0..4 Balken zeigen die Signalqualität; getrenntes WLAN nutzt weiterhin
   // das bestehende Disconnected-Bitmap.
   for (uint8_t i = 0; i < 4; ++i) {
     const int barW = 3;
     const int gap = 1;
     const int barX = x + 1 + i * (barW + gap);
     const int barH = 4 + i * 3;
     const int barY = y + 14 - barH;
     const bool filled = i < signalLevel;
     tft.drawRect(barX, barY, barW, barH, TFT_WHITE);
     if (filled) {
       tft.fillRect(barX + 1, barY + 1, barW - 2, barH - 2, TFT_WHITE);
     }
   }
}
void RefreshTFTWLANDisconnected()
{
   tft.fillRect(284, 0, 16, 16, TFT_BLACK);
   tft.drawBitmap(284, 0,wlandisconnected16x16, 16, 16, TFT_WHITE, TFT_BLACK);
}

void RefreshTFTSetupApStatus()
{
  const bool active = coffeeWifiSetupApActive();
  constexpr int setupApX = 192;
  constexpr int setupApWidth = 28;

  // Kleines Statusfeld zwischen Seitentitel und "Auto". Die komplette
  // Headerhoehe wird geloescht, damit nach dem Stop keine Glyphenreste bleiben.
  tft.fillRect(setupApX, 0, setupApWidth, 24, TFT_BLACK);

  if (active) {
    tft.setTextDatum(TL_DATUM);
    tft.setFreeFont(FSS9);
    tft.setTextColor(TFT_GREEN, TFT_BLACK);
    tft.drawString("AP", setupApX + 2, 2, GFXFF);
  }

  oldSetupApActiveDisplayed = active;
  setupApHeaderStatusInitialised = true;
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
}

void stringifySetWeight()
{
    dtostrf(setWeightST[selectedST],7,1,setWeightSTAsChar);
    setWeightSTAsString = String(setWeightSTAsChar) + " g   ";
}

void RefreshTFTSetWeightST()
{
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  
  if (autoDetect == 0 || (autoDetect == 1 && foundGefaess == true ) || (autoDetect == 1 && foundGefaess == false))
  {
    tft.drawString(setWeightSTAsString, 158,92,GFXFF);
  }
  
}

void stringifyActualWeight()
{
  float displayWeight = actualWeight;
  if (displayWeight < 0.0f && displayWeight > -0.5f) {
    displayWeight = 0.0f;
  }
  dtostrf(displayWeight,7,1,actualWeightAsChar);
  actualWeightAsString = "  " + String(actualWeightAsChar) + " g   ";
}

void RefreshTFTActualWeight()
{
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  if (taraRequest == true || loadCellInitializing == true)
  {
    tft.drawString("            ?  ", 158,112,GFXFF);
  }
  if (taraRequest == false && loadCellInitializing == false)
  {
    tft.drawString(actualWeightAsString, 158,112,GFXFF);
  }
  
}

void stringifySetWeightCalibration()
{
    dtostrf(setWeightCalibration,7,1,setWeightCalibrationAsChar);
    setWeightCalibrationAsString = String(setWeightCalibrationAsChar) + " g   ";
}

void RefreshTFTSetWeightCalibration()
{
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(setWeightCalibrationAsString, 158,52,GFXFF);
}


void RefreshTFTTaraWait()
{
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString("     wait", 158,72,GFXFF);
}
void RefreshTFTTaraFinished()
{
  tft.setTextDatum(TR_DATUM); // Set datum to Top Right
  tft.setFreeFont(FSS9);                 // Select the font
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString("         ", 158,72,GFXFF);
}

void RefreshFooter()
{  
  tft.drawLine(1, 134, 319, 134, TFT_GREEN);
  tft.setTextDatum(TL_DATUM); // Set datum to Top Left
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setFreeFont(FSS9);                 // Select the font
  if (footerOfPageID[pageID] == 0)
  {
    // Blank the entire footer label row before redrawing: space padding alone
    // leaves pixels behind when NACHM./HALTEN changes to a shorter label.
    tft.fillRect(0, 137, 320, 25, TFT_BLACK);
    const bool skipFunnel = !grinderCycleGate.cycleConsumed() &&
        autoDetect != 0 && !grinderProfilePreview.paused() &&
        grinderProfilePreview.state() == GrinderProfileDetector::State::WaitFunnel;
    tft.setTextDatum(TC_DATUM); // Set datum to Top Center
    tft.drawString("       Set       ",48,140,GFXFF);
    tft.setTextDatum(TC_DATUM); // Set datum to Top Center
    const bool taraAllowed = !grinderCycleGate.cycleConsumed() &&
      (scaleUiMode != SCALE_UI_MODE_SINGLE_DOSE ||
       canRequestGrinderUserTare(millis()));
    tft.drawString(taraAllowed ? "     Tara     " : "              ",166,140,GFXFF);
    tft.setTextDatum(TC_DATUM); // Set datum to Top Center
    if (skipFunnel)
      {tft.drawString("   Skip   ",258,140,GFXFF);}
    else if (grinderCycleGate.state() == GrinderController::State::ManualTopup)
      {tft.drawString("   HALTEN   ",258,140,GFXFF);}
    else if (grinderCycleGate.cycleConsumed())
      {tft.drawString((grinderCycleGate.state() == GrinderController::State::Complete &&
                       grinderTopupFooterVisible) ?
                      "   NACHM.   " : "            ",258,140,GFXFF);}
    else if (statusReadyToSave == 0)
      {tft.drawString("            ",258,140,GFXFF);}
    else
      {tft.drawString("   Save   ",258,140,GFXFF);}
    tft.setTextDatum(TL_DATUM); // Set datum to Top Left}
    u8f.setFontDirection(0);            // left to right (this is default)
    u8f.setForegroundColor(TFT_WHITE);  // apply colortft.print("     ");
    u8f.setBackgroundColor(TFT_BLACK);
    u8f.setFont(u8g2_font_unifont_t_symbols);     // extended font
    u8f.setFontMode(0);                 // use u8g2 transparent mode (this is default)

    u8f.drawGlyph(48,166,0x25bc); // Pfeil nach unten
    u8f.setForegroundColor(TFT_WHITE);
    u8f.setForegroundColor(taraAllowed ? TFT_WHITE : TFT_BLACK);
    u8f.drawGlyph(166,166,0x25bc);
    u8f.setForegroundColor((skipFunnel ||
       grinderCycleGate.state() == GrinderController::State::ManualTopup ||
       (grinderCycleGate.state() == GrinderController::State::Complete &&
        grinderTopupFooterVisible) ||
       (statusReadyToSave && !grinderCycleGate.cycleConsumed())) ? TFT_WHITE : TFT_BLACK);
    u8f.drawGlyph(258,166,0x25bc);
  }
  if (footerOfPageID[pageID] == 1)
  {
    const bool pageHasNoCursor = (firstMenuItemOnPage[pageID] == 4 && lastMenuItemOnPage[pageID] == 4);
    tft.setTextDatum(TC_DATUM); // Set datum to Top Center
    if (pageHasNoCursor)
    {
      tft.drawString("               ",48,140,GFXFF);
    }
    else
    {
      tft.drawString("      Set      ",48,140,GFXFF);
    }
    tft.setTextDatum(TC_DATUM); // Set datum to Top Center
    tft.drawString("   zurueck ",166,140,GFXFF);
    tft.setTextDatum(TC_DATUM); // Set datum to Top Center
    tft.drawString("Home",258,140,GFXFF);
    tft.setTextDatum(TL_DATUM); // Set datum to Top Left

    u8f.setFontDirection(0);            // left to right (this is default)
    u8f.setBackgroundColor(TFT_BLACK);
    u8f.setFont(u8g2_font_unifont_t_symbols);     // extended font
    u8f.setFontMode(0);                 // use u8g2 transparent mode (this is default)

    u8f.setForegroundColor(pageHasNoCursor ? TFT_BLACK : TFT_WHITE);
    u8f.drawGlyph(48,166,0x25bc); // Pfeil nach unten
    u8f.setForegroundColor(TFT_WHITE);
    u8f.drawGlyph(166,166,0x25bc);
    u8f.setForegroundColor(TFT_WHITE);
    u8f.drawGlyph(258,166,0x25bc);
  }
  if (footerOfPageID[pageID] == 2)
  {
    tft.setTextDatum(TC_DATUM); // Set datum to Top Center
    tft.drawString("Start/Stop",48,140,GFXFF);
    tft.setTextDatum(TC_DATUM); // Set datum to Top Center
    tft.drawString("Reset",166,140,GFXFF);
    tft.setTextDatum(TC_DATUM); // Set datum to Top Center
    tft.drawString("Home",258,140,GFXFF);
    tft.setTextDatum(TL_DATUM); // Set datum to Top Left

    u8f.setFontDirection(0);            // left to right (this is default)
    u8f.setForegroundColor(TFT_WHITE);  // apply colortft.print("     ");
    u8f.setBackgroundColor(TFT_BLACK);
    u8f.setFont(u8g2_font_unifont_t_symbols);     // extended font
    u8f.setFontMode(0);                 // use u8g2 transparent mode (this is default)

    u8f.drawGlyph(48,166,0x25bc); // Pfeil nach unten
    u8f.setForegroundColor(TFT_WHITE);
    u8f.drawGlyph(166,166,0x25bc);
    u8f.setForegroundColor(TFT_WHITE);
    u8f.drawGlyph(258,166,0x25bc);
  }
  if (footerOfPageID[pageID] == 3)
  {
    // Clear the complete footer text row before drawing the shorter Shot labels.
    // Otherwise remnants of the former Start/Stop/Reset labels stay visible.
    tft.fillRect(0, 135, 320, 25, TFT_BLACK);
    tft.drawLine(1, 134, 319, 134, TFT_GREEN);
    tft.setTextDatum(TC_DATUM);
    tft.drawString("Tara",168,140,GFXFF);
    tft.drawString("Home",258,140,GFXFF);
    tft.setTextDatum(TL_DATUM);

    u8f.setFontDirection(0);
    u8f.setBackgroundColor(TFT_BLACK);
    u8f.setFont(u8g2_font_unifont_t_symbols);
    u8f.setFontMode(0);
    u8f.setForegroundColor(TFT_BLACK);
    u8f.drawGlyph(48,166,0x25bc);
    u8f.setForegroundColor(TFT_WHITE);
    u8f.drawGlyph(166,166,0x25bc);
    u8f.drawGlyph(258,166,0x25bc);
  }
}

void RefreshTFTAutodetect()  // nur auf pageID == 0 und nur wenn autodetect == 1
{
  // Autodetect/Auto-Tara laeuft inzwischen auch dann weiter, wenn auf dem
  // TFT gerade eine andere Seite angezeigt wird. Die TFT-Aktualisierung darf
  // dann aber keine fremden Seiten ueberschreiben.
  if (pageID != 0 || isShotRunningNow()) {
    return;
  }

  tft.setTextDatum(TL_DATUM); // Set datum to Top Left
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(String(menuItemsOfPage[pageID][1]), 24, 52, GFXFF);
  tft.drawString(String(menuItemsOfPage[pageID][3]), 24, 92, GFXFF);
  

  if (setWeightDisplayed[pageID] == 1)
  {   
    stringifySetWeight();
    RefreshTFTSetWeightST();
  }
}

static void updateHmiWifiMenuItems()
{
  if (pageID == PAGE_WIFI_NETWORK) {
    String ssid = WiFi.status() == WL_CONNECTED ? WiFi.SSID() : coffeeWifiCurrentSsid();
    if (ssid.length() == 0) {
      ssid = "-";
    }
    const String ip = WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : String("0.0.0.0");

    menuItemsOfPage[PAGE_WIFI_NETWORK][0] = fitHmiText("SSID:");
    menuItemsOfPage[PAGE_WIFI_NETWORK][1] = fitHmiText(ssid);
    const bool setupApActive = coffeeWifiSetupApActive();
    menuItemsOfPage[PAGE_WIFI_NETWORK][2] = fitHmiText(setupApActive ? "AP: 192.168.4.1" : "IP: " + ip);
    menuItemsOfPage[PAGE_WIFI_NETWORK][3] = fitHmiText(setupApActive ? "Setup stoppen" : "Setup starten");
    return;
  }

  if (pageID == PAGE_WIFI_SETUP_START) {
    menuItemsOfPage[PAGE_WIFI_SETUP_START][0] = fitHmiText("WLAN-Setup aktiv");
    menuItemsOfPage[PAGE_WIFI_SETUP_START][1] = fitHmiText("WLAN: Waagen-Setup");
    menuItemsOfPage[PAGE_WIFI_SETUP_START][2] = fitHmiText("Browser:192.168.4.1");
    menuItemsOfPage[PAGE_WIFI_SETUP_START][3] = fitHmiText("Zurueck/Home: stoppen");
    return;
  }

  if (pageID == PAGE_WIFI_SETUP_ACTIVE) {
    menuItemsOfPage[PAGE_WIFI_SETUP_ACTIVE][0] = fitHmiText("WLAN-Setup aktiv");
    menuItemsOfPage[PAGE_WIFI_SETUP_ACTIVE][1] = fitHmiText("WLAN: Waagen-Setup");
    menuItemsOfPage[PAGE_WIFI_SETUP_ACTIVE][2] = fitHmiText("Browser:192.168.4.1");
    menuItemsOfPage[PAGE_WIFI_SETUP_ACTIVE][3] = fitHmiText("Warten...");
    return;
  }

  if (pageID == PAGE_WIFI_SETUP_SAVED) {
    menuItemsOfPage[PAGE_WIFI_SETUP_SAVED][0] = fitHmiText("Daten gespeichert");
    menuItemsOfPage[PAGE_WIFI_SETUP_SAVED][1] = fitHmiText("Neustart noetig");
    menuItemsOfPage[PAGE_WIFI_SETUP_SAVED][2] = fitHmiText("WebUI oder HMI");
    menuItemsOfPage[PAGE_WIFI_SETUP_SAVED][3] = fitHmiText("Neustart");
  }
}

static void checkHmiWifiSetupSaved()
{
  if (pageID != PAGE_WIFI_SETUP_START || !hmiWifiSetupWaitingForSave) {
    return;
  }

  if (coffeeWifiStoredCredentialsRevision() != hmiWifiSetupRevisionAtStart &&
      coffeeWifiHasStoredCredentials() &&
      coffeeWifiStoredCredentialsAreActive()) {
    hmiWifiSetupWaitingForSave = false;
    pageID = PAGE_WIFI_SETUP_SAVED;
    newPageID = PAGE_WIFI_SETUP_SAVED;
    pageEntered = true;
    return;
  }

  // The setup AP can also be stopped from the WebUI. Do not leave the HMI
  // on the setup instructions when the AP is no longer available.
  if (!coffeeWifiSetupApActive()) {
    hmiWifiSetupWaitingForSave = false;
    pageID = PAGE_WIFI_NETWORK;
    newPageID = PAGE_WIFI_NETWORK;
    pageEntered = true;
  }
}

static void formatShotBackgroundTime(uint32_t elapsedMs, char* destination, size_t destinationSize)
{
  char elapsed[24];
  formatShotElapsed(elapsedMs, elapsed, sizeof(elapsed));
  snprintf(destination, destinationSize, "%10s", elapsed);
}

static void drawChangedShotBackgroundField(char* previousText,
                                           const char* currentText,
                                           size_t fieldLength,
                                           int16_t x,
                                           int16_t y,
                                           uint16_t color,
                                           bool forceRedraw)
{
  tft.setFreeFont(FM9);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(color, TFT_BLACK);

  const int16_t cellWidth = tft.textWidth("0", GFXFF);
  const int16_t cellHeight = 20;
  for (size_t index = 0; index < fieldLength; ++index) {
    if (!forceRedraw && previousText[index] == currentText[index]) {
      continue;
    }

    const int16_t cellX = x + static_cast<int16_t>(index) * cellWidth;
    tft.fillRect(cellX, y, cellWidth, cellHeight, TFT_BLACK);
    if (currentText[index] != ' ') {
      char glyph[2] = {currentText[index], '\0'};
      tft.drawString(glyph, cellX, y, GFXFF);
    }
  }

  memcpy(previousText, currentText, fieldLength);
  previousText[fieldLength] = '\0';
}

static void drawShotBackgroundValues(const CoffeeShotSessionStatus& shot, bool forceRedraw)
{
  char timeText[11];
  char weightText[8];
  char flowText[9];

  formatShotBackgroundTime(shot.elapsed_ms, timeText, sizeof(timeText));

  const float safeWeight = constrain(isfinite(shot.current_weight_g) ? shot.current_weight_g : 0.0f,
                                     -99.9f, 999.9f);
  const float safeFlow = constrain(isfinite(shot.current_flow_g_s) ? shot.current_flow_g_s : 0.0f,
                                   -9.9f, 99.9f);
  snprintf(weightText, sizeof(weightText), "%5.1f g", static_cast<double>(safeWeight));
  snprintf(flowText, sizeof(flowText), "%4.1f g/s", static_cast<double>(safeFlow));

  drawChangedShotBackgroundField(oldShotBackgroundTimeText,
                                 timeText,
                                 sizeof(oldShotBackgroundTimeText) - 1,
                                 8,
                                 94,
                                 TFT_YELLOW,
                                 forceRedraw);
  drawChangedShotBackgroundField(oldShotBackgroundWeightText,
                                 weightText,
                                 sizeof(oldShotBackgroundWeightText) - 1,
                                 126,
                                 94,
                                 TFT_YELLOW,
                                 forceRedraw);
  drawChangedShotBackgroundField(oldShotBackgroundFlowText,
                                 flowText,
                                 sizeof(oldShotBackgroundFlowText) - 1,
                                 216,
                                 94,
                                 TFT_CYAN,
                                 forceRedraw);
}

void RedrawTFTShotBackgroundLock()
{
  if (pageID != 0 || !isShotRunningNow()) {
    return;
  }

  const CoffeeShotSessionStatus shot = coffeeShotSessionStatus(millis());

  tft.fillRect(0, 25, 320, 109, TFT_BLACK);
  tft.setFreeFont(FSS9);
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.drawString("Shot laeuft im Hintergrund", 160, 30, GFXFF);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString("Single-Dose-Waage gesperrt", 160, 51, GFXFF);

  tft.setFreeFont(FM9);
  const int16_t shotValueCellWidth = tft.textWidth("0", GFXFF);
  const int16_t shotTimeCenterX = 8 + (10 * shotValueCellWidth) / 2;
  const int16_t shotWeightCenterX = 126 + (7 * shotValueCellWidth) / 2;
  const int16_t shotFlowCenterX = 216 + (8 * shotValueCellWidth) / 2;

  tft.setFreeFont(FSS9);
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString("Zeit", shotTimeCenterX, 74, GFXFF);
  tft.drawString("Gewicht", shotWeightCenterX, 74, GFXFF);
  tft.drawString("Flow", shotFlowCenterX, 74, GFXFF);

  memset(oldShotBackgroundTimeText, 0, sizeof(oldShotBackgroundTimeText));
  memset(oldShotBackgroundWeightText, 0, sizeof(oldShotBackgroundWeightText));
  memset(oldShotBackgroundFlowText, 0, sizeof(oldShotBackgroundFlowText));
  drawShotBackgroundValues(shot, true);

  tft.setFreeFont(FSS9);
  tft.setTextDatum(TC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString("Encoder: zur Shot-Waage", 160, 115, GFXFF);

  tft.fillRect(0, 135, 320, 25, TFT_BLACK);
  tft.drawLine(1, 134, 319, 134, TFT_GREEN);
  tft.setTextDatum(TC_DATUM);
  tft.drawString("zur Shot", 48, 140, GFXFF);

  u8f.setFontDirection(0);
  u8f.setBackgroundColor(TFT_BLACK);
  u8f.setFont(u8g2_font_unifont_t_symbols);
  u8f.setFontMode(0);
  u8f.setForegroundColor(TFT_WHITE);
  u8f.drawGlyph(48,166,0x25bc);
  u8f.setForegroundColor(TFT_BLACK);
  u8f.drawGlyph(166,166,0x25bc);
  u8f.drawGlyph(258,166,0x25bc);

  oldShotBackgroundTenths = shot.elapsed_ms / 100U;
  oldShotBackgroundWeightTenths = roundedTenths(shot.current_weight_g);
  oldShotBackgroundFlowTenths = roundedTenths(shot.current_flow_g_s);
  shotBackgroundLockDisplayed = true;
}

void RefreshTFTShotBackgroundLock()
{
  if (pageID != 0 || displayOff != 0) {
    return;
  }

  const CoffeeShotSessionStatus shot = coffeeShotSessionStatus(millis());
  if (!shot.running) {
    if (shotBackgroundLockDisplayed) {
      shotBackgroundLockDisplayed = false;
      oldShotBackgroundTenths = UINT32_MAX;
      oldShotBackgroundWeightTenths = INT32_MIN;
      oldShotBackgroundFlowTenths = INT32_MIN;
      RefreshTFTDisplay();
      RefreshTFTCursor();
    }
    return;
  }

  if (!shotBackgroundLockDisplayed) {
    RedrawTFTShotBackgroundLock();
    return;
  }

  const uint32_t tenths = shot.elapsed_ms / 100U;
  const int32_t weightTenths = roundedTenths(shot.current_weight_g);
  const int32_t flowTenths = roundedTenths(shot.current_flow_g_s);
  if (tenths == oldShotBackgroundTenths &&
      weightTenths == oldShotBackgroundWeightTenths &&
      flowTenths == oldShotBackgroundFlowTenths) {
    return;
  }

  drawShotBackgroundValues(shot, false);

  oldShotBackgroundTenths = tenths;
  oldShotBackgroundWeightTenths = weightTenths;
  oldShotBackgroundFlowTenths = flowTenths;
}

static void ClearTFTContentArea()
{
  // Allgemeines Loeschen des Inhaltsbereichs zwischen Header und Footer.
  // Das verhindert Artefakte von laengeren Texten der vorherigen Seite,
  // ohne einzelne Sonder-fillRect() fuer bestimmte Seiten einzufuehren.
  tft.fillRect(0, 25, 320, 109, TFT_BLACK);
}

void RefreshTFTDisplay()
{
  updateHmiWifiMenuItems();
  ClearTFTContentArea();
  
  tft.setTextDatum(TL_DATUM); // Set datum to Top Left
  tft.setFreeFont(FSS9);                 // Select the font MonoSpace 9pt
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(String(headerOfPageID[pageID]),24,2,GFXFF);
  const bool shotBackgroundLock = pageID == 0 && isShotRunningNow();
  if (autoDetect == 1 && !shotBackgroundLock)
  {
    tft.setTextDatum(TR_DATUM); // Set datum to Top Right
    tft.drawString(String("Auto"),258,2,GFXFF);
  }
  if (autoDetect == 0 || shotBackgroundLock)
  {
    tft.setTextDatum(TR_DATUM); // Set datum to Top Right
    tft.drawString(String("         "),258,2,GFXFF);
  }
  RefreshTFTBluetoothStatus();
  RefreshTFTSetupApStatus();
  tft.drawLine(1, 24, 319, 24, TFT_GREEN);

  if (shotBackgroundLock)
  {
    RedrawTFTShotBackgroundLock();
    return;
  }

  shotBackgroundLockDisplayed = false;

  // MenuEntries der Seite
  
  tft.setTextDatum(TL_DATUM); // Set datum to Top Left
  tft.drawString(String(menuItemsOfPage[pageID][0]), 24, 32, GFXFF);
  tft.drawString(String(menuItemsOfPage[pageID][1]), 24, 52, GFXFF);
  tft.drawString(String(menuItemsOfPage[pageID][2]), 24, 72, GFXFF);
  if (autoDetect == 0 || (autoDetect == 1 && foundGefaess == true) || (autoDetect == 1 && foundGefaess == false))
  {
    tft.drawString(String(menuItemsOfPage[pageID][3]), 24, 92, GFXFF);
  }
  
  if (setWeightCalibrationdisplayed[pageID] == 1)  
  { 
     stringifySetWeightCalibration();
     RefreshTFTSetWeightCalibration();
  }
  if ((taraRequest == true || loadCellInitializing == true) && pageID == 0)
  {
    RefreshTFTTaraWait();
  }
  if ((taraRequest == false || loadCellInitializing == false) && pageID == 0)
  {
    RefreshTFTTaraFinished();
  }
  if (setWeightDisplayed[pageID] == 1)
  {   
    stringifySetWeight();
    RefreshTFTSetWeightST();
  }
  if (actualWeightDisplayed[pageID] == 0)
  {
    tft.setTextDatum(TL_DATUM); // Set datum to Top Left
    tft.drawString("                          ", 24, 112, GFXFF);
  }
  if (actualWeightDisplayed[pageID] == 1)
  {
    tft.setTextDatum(TL_DATUM); // Set datum to Top Left
    tft.setFreeFont(FSS9);                 // Select the font MonoSpace 12pt
    tft.drawString("Ist:               ", 24, 112, GFXFF);
    stringifyActualWeight();
    RefreshTFTActualWeight();
  }
  if (pageID == PAGE_WIFI_SETUP_START)
  {
    tft.setTextDatum(TL_DATUM);
    tft.setFreeFont(FSS9);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString(fitHmiText("Warten auf Speichern..."), 24, 112, GFXFF);
  }
  // Nach dem allgemeinen Loeschen des Inhaltsbereichs muessen Datum
  // und Uhrzeit auf Seiten mit Datums-/Uhrzeitanzeige komplett neu
  // gezeichnet werden. Sonst bleibt das Feld beim Ruecksprung auf
  // pageID 0 leer, bis sich einzelne Ziffern aendern.
  if (dateTimeDisplayed[pageID] == 1)
  {
    RedrawTFTTime();
  }
  // Nach dem allgemeinen Loeschen des Inhaltsbereichs muessen auch
  // Warnungen auf allen Seiten mit warnungenDisplayed[] komplett neu
  // gezeichnet werden. Sonst erscheinen sie beim Seitenwechsel kurz
  // und werden anschliessend von ClearTFTContentArea() ueberdeckt.
  if (warnungenDisplayed[pageID] == 1)
  {
    RedrawTFTWarnungen();
    oldanzahlWarnungenDisplayed = anzahlWarnungen;
    olddisplayMuehleReinigen = displayMuehleReinigen;
    olddisplayKaffeemReinigen = displayKaffeemReinigen;
    olddisplayFilterwechseln = displayFilterwechseln;
  }
  if (timeTillCleanMuehleDisplayed[pageID] == 1)
  {
    RedrawTFTTimeToCleanMuehle();
  }
  if (timeTillCleanKaffeemDisplayed[pageID] == 1)
  {
    RedrawTFTTimeToCleanKaffeem();
  }
  if (timeTillChangeFilterDisplayed[pageID] == 1)
  {
    RedrawTFTTimeToChangeFilter();
  }

  // Nach dem allgemeinen Loeschen des Inhaltsbereichs muessen auch
  // die Daten-Unterseiten ihre Werte komplett neu zeichnen. Sonst
  // werden Mahlgewichte/Shots beim Seitenwechsel kurz gezeichnet und
  // anschliessend durch ClearTFTContentArea() wieder geloescht.
  if (pageID == 20)
  {
    RefreshTFTMahlgewichte();
  }
  if (pageID == 21)
  {
    RefreshTFTShots();
  }
  if (pageID == 3)
  {
    RedrawTFTShotPage();
  }

  // Footer
  RefreshFooter();
  refreshGrinderPreparationOnHmi();
 
}

  void RefreshTFTCursor()
  {//Cursor Position

  if (pageID == 0 && isShotRunningNow())
  {
    return;
  }

  int menuPfeil = 0x2617;
  if (menuItemPos == 0)                    // Über Encoder ist Menüpunkt 0 ausgewählt
  {
    debugln("Cursor Position = 0");
    u8f.setFontDirection(1);            // left to right (this is default)
    
    u8f.setForegroundColor(TFT_GREEN);  // apply colortft.print("     ");
    u8f.setBackgroundColor(TFT_BLACK);
    u8f.setFont(u8g2_font_unifont_t_symbols);     // extended font
    u8f.setFontMode(0);                 // use u8g2 transparent mode (this is default)
    if(changeOfEncoderPosChangesMenuItem[pageID]==0)
    {menuPfeil = 0x2616;}
    u8f.drawGlyph(1,32,menuPfeil); // Block
    menuPfeil = 0x2617;
    u8f.setForegroundColor(TFT_BLACK);  // apply colortft.print("     ");
    u8f.drawGlyph(1,52,0x2617); // Block
  
    u8f.drawGlyph(1,72,0x2617); // Block
    
    u8f.drawGlyph(1,92,0x2617); // Block
    
  }
  else if (menuItemPos == 1)                 // Über Encoder ist Menüpunkt 1 ausgewählt
  {
    debugln("Cursor Position = 1");
    u8f.setFontDirection(1);            // left to right (this is default)
    u8f.setForegroundColor(TFT_BLACK);  // apply colortft.print("     ");
    u8f.setBackgroundColor(TFT_BLACK);
    u8f.setFont(u8g2_font_unifont_t_symbols);     // extended font
    u8f.setFontMode(0);                 // use u8g2 transparent mode (this is default)
    u8f.drawGlyph(1,32,0x2617); // Block
    if(changeOfEncoderPosChangesMenuItem[pageID]==0)
    {menuPfeil = 0x2616;}
    u8f.setForegroundColor(TFT_GREEN);  // apply colortft.print("     ");
    u8f.drawGlyph(1,52,menuPfeil); // Block
    menuPfeil = 0x2617;
    u8f.setForegroundColor(TFT_BLACK);  // apply colortft.print("     ");
    u8f.drawGlyph(1,72,0x2617); // Block

    u8f.drawGlyph(1,92,0x2617); // Block
  }
  else if (menuItemPos == 2)                 // Über Encoder ist Menüpunkt 2 ausgewählt
  {
    debugln("Cursor Position = 2");
    u8f.setFontDirection(1);            // left to right (this is default)
    u8f.setForegroundColor(TFT_BLACK);  // apply colortft.print("     ");
    u8f.setBackgroundColor(TFT_BLACK);
    u8f.setFont(u8g2_font_unifont_t_symbols);     // extended font
    u8f.setFontMode(0);                 // use u8g2 transparent mode (this is default)
    u8f.drawGlyph(1,32,0x2617); // Block
    
    u8f.drawGlyph(1,52,0x2617); // Block
    if(changeOfEncoderPosChangesMenuItem[pageID]==0)
    {menuPfeil = 0x2616;}
    u8f.setForegroundColor(TFT_GREEN);  // apply colortft.print("     ");
    u8f.drawGlyph(1,72,menuPfeil); // Block
    menuPfeil = 0x2617;
    u8f.setForegroundColor(TFT_BLACK);  // apply colortft.print("     ");
    u8f.drawGlyph(1,92,0x2617); // Block    
  }
  else if (menuItemPos == 3)                 // Über Encoder ist Menüpunkt3 ausgewählt
  {
    debugln("Cursor Position = 3");
    u8f.setFontDirection(1);            // left to right (this is default)
    u8f.setForegroundColor(TFT_BLACK);  // apply colortft.print("     ");
    u8f.setBackgroundColor(TFT_BLACK);
    u8f.setFont(u8g2_font_unifont_t_symbols);     // extended font
    u8f.setFontMode(0);                 // use u8g2 transparent mode (this is default)
    u8f.drawGlyph(1,32,0x2617); // Block
    
    u8f.drawGlyph(1,52,0x2617); // Block
   
    u8f.drawGlyph(1,72,0x2617); // Block
    if(changeOfEncoderPosChangesMenuItem[pageID]==0)
    {menuPfeil = 0x2616;}
    u8f.setForegroundColor(TFT_GREEN);  // apply colortft.print("     ");
    u8f.drawGlyph(1,92,menuPfeil); // Block
    menuPfeil = 0x2617;
  }
  else if(menuItemPos == 4){                 // Über Encoder ist Menüpunkt4 ausgewählt. Den gibt es nicht. Also wird gar kein Curser dargestellt. Ist bei Stoppuhr der Fall.
    debugln("Cursor Position = 4");
    u8f.setFontDirection(1);            // left to right (this is default)
    u8f.setForegroundColor(TFT_BLACK);  // apply colortft.print("     ");
    u8f.setBackgroundColor(TFT_BLACK);
    u8f.setFont(u8g2_font_unifont_t_symbols);     // extended font
    u8f.setFontMode(0);                 // use u8g2 transparent mode (this is default)
    u8f.drawGlyph(1,32,0x2617); // Block
    
    u8f.drawGlyph(1,52,0x2617); // Block
   
    u8f.drawGlyph(1,72,0x2617); // Block
    if(changeOfEncoderPosChangesMenuItem[pageID]==0)
    {menuPfeil = 0x2616;}
    u8f.setForegroundColor(TFT_BLACK);  // apply colortft.print("     ");
    u8f.drawGlyph(1,92,menuPfeil); // Block
    menuPfeil = 0x2617;
  }
  }

  

//##############################################################
// Funktionen 
//##############################################################




void saveGrindResult(){
  // Prevent Skip and legacy Save from consuming simulation test weights.
  // This remains inactive until B4a.3b can actually start a cycle.
  if (grinderCycleGate.cycleConsumed()) {
    buttonPressedbuttonRight = 0;
    buttonReleasedbuttonRight = 0;
    statusSwitchSaveWeightFell = 0;
    statusSwitchSaveWeightRose = 0;
    return;
  }

  // B3e: right key becomes Skip only while a known bare portafilter waits
  // for its optional funnel. Never let this press also reach legacy Save.
  if (buttonPressedbuttonRight == 1 && pageID == 0 && autoDetect != 0 &&
      !grinderProfilePreview.paused() && !isShotRunningNow() &&
      grinderProfilePreview.state() == GrinderProfileDetector::State::WaitFunnel) {
    const bool accepted = grinderProfilePreview.requestSkipFunnel(millis());
    buttonPressedbuttonRight = 0;
    buttonReleasedbuttonRight = 0;
    statusSwitchSaveWeightFell = 0;
    statusSwitchSaveWeightRose = 0;
    Serial.printf("[GBW B3e] Skip funnel %s (SSR OFF)\n",
                  accepted ? "accepted" : "rejected: weight not stable/matching");
    return;
  }

  if (isShotRunningNow())
  {
    buttonPressedbuttonRight = 0;
    buttonReleasedbuttonRight = 0;
    statusSwitchSaveWeightFell = 0;
    statusSwitchSaveWeightRose = 0;
    return;
  }

  if (buttonPressedbuttonRight == 1)
{ 
  statusSwitchSaveWeightFell = 1;
  buttonPressedbuttonRight = 0;                                                  // reset the button status so one press results in one action
  statusSwitchSaveWeightRose = 0;
} 

if (buttonReleasedbuttonRight == 1)
{
  statusSwitchSaveWeightRose = 1;
  buttonReleasedbuttonRight = 0;
}

if (statusReadyToSave == 1 && statusSwitchSaveWeightFell == 1){
     updateSaveCandidateFromActualWeight();
     stopWeightGrinding = actualWeight;
     const float doseWeight = getLastDoseWeight();
     if (doseWeight > SAVE_MIN_DOSE_G) {
       addCoffeeStatsDose(doseWeight);
       persistCoffeeStats();
     }
     setSaveReady(false);
     statusSwitchSaveWeightFell = 0;
  }

}

// B3f: this is the single policy for both TFT and WebUI user-tare actions.
// Wizard and internal automatic tare calls have their own protected paths.
static bool canRequestGrinderUserTare(uint32_t nowMs) {
  // In B4a.3b a simulated cycle must never be erased by user tare.
  if (grinderCycleGate.cycleConsumed()) return false;
  if (webWizardActive || loadCellInitializing || isShotArmedOrRunningNow() ||
      grinderProfilePreview.paused()) return false;
  // The pure detector enforces identical state policy for both user inputs.
  return grinderProfilePreview.canUserTare(nowMs);
}

bool doTara(){
  // This covers WebUI and HMI user tares. Detector-owned removal re-zero
  // remains possible even after a cycle (grinderDetectorTareInProgress).
  if (!grinderDetectorTareInProgress && grinderCycleGate.cycleConsumed()) {
    Serial.println("[GBW B4a.3a] User tare blocked during consumed grind cycle (SSR OFF)");
    return false;
  }
  bool trackedDetectorTare = false;
  if (!grinderDetectorTareInProgress) {
    const uint32_t requestMs = millis();
    if (grinderExplicitManualTare && scaleUiMode == SCALE_UI_MODE_SINGLE_DOSE &&
        !canRequestGrinderUserTare(requestMs)) {
      Serial.println("[GBW B3f] User Tara rejected: funnel pending, busy or not near stable zero (SSR OFF)");
      return false;
    }

    const bool retareReady = grinderExplicitManualTare &&
        scaleUiMode == SCALE_UI_MODE_SINGLE_DOSE && autoDetect != 0 &&
        grinderProfilePreview.readyToGrind();
    if (retareReady) {
      // Keep the recognized profile and readiness destination. Take exactly
      // one request, then suspend ready until a fresh zero is confirmed.
      trackedDetectorTare = grinderProfilePreview.requestRetare(requestMs);
      if (!trackedDetectorTare) return false;
      const auto kind = grinderProfilePreview.takeTareRequest();
      if (kind != GrinderProfileDetector::TareKind::ReTareAuto &&
          kind != GrinderProfileDetector::TareKind::ReTareNoFunnel) {
        grinderProfilePreview.invalidatePreparation();
        return false;
      }
      Serial.println("[GBW B3f] Re-tare accepted; readiness suspended (SSR OFF)");
    } else if (grinderExplicitManualTare &&
               scaleUiMode == SCALE_UI_MODE_SINGLE_DOSE && autoDetect == 0 &&
               grinderProfilePreview.state() == GrinderProfileDetector::State::ReadyManual) {
      // Manual mode: allow a near-zero drift correction without losing
      // ReadyManual. A filled portafilter cannot be re-tared by mistake.
      trackedDetectorTare = grinderProfilePreview.requestManualTare(requestMs);
      if (!trackedDetectorTare ||
          grinderProfilePreview.takeTareRequest() !=
            GrinderProfileDetector::TareKind::Manual) return false;
      Serial.println("[GBW B3g] Manual re-tare accepted; readiness suspended (SSR OFF)");
    } else {
      // Other user tares retain the legacy behaviour, but never create
      // auto-readiness. Autodetect OFF only creates ReadyManual when a real
      // vessel was already stably present before the tare.
      grinderProfilePreview.invalidatePreparation();
      if (grinderProfilePreview.autoDetect() != (autoDetect != 0)) {
        grinderProfilePreview.setAutoDetect(autoDetect != 0);
        grinderPreviewAutoEnabled = autoDetect != 0;
      }
      if (grinderExplicitManualTare && !webWizardActive && !loadCellInitializing &&
          scaleUiMode == SCALE_UI_MODE_SINGLE_DOSE && autoDetect == 0 &&
          grinderWeightStability.isStable(requestMs) &&
          grinderProfilePreview.selectManualProfile(selectedST)) {
        grinderProfilePreview.onWeightSample(grinderWeightStability.lastWeightG(),
                                              true, requestMs);
        trackedDetectorTare = grinderProfilePreview.requestManualTare(requestMs) &&
            grinderProfilePreview.takeTareRequest() ==
              GrinderProfileDetector::TareKind::Manual;
        if (!trackedDetectorTare) {
          Serial.println("[GBW B3g] Manual zero only: no stable vessel before tare; ready=0 (SSR OFF)");
        }
      }
    }
  }

  oldAutoDetect = autoDetect;
  autoDetect = 0;

  debugln("tare");
  LoadCell.tare(); // Existing blocking tare path.
  const bool successful = LoadCell.getTareStatus();
  if (successful) {
    grinderWeightStability.reset(); // Do not reuse pre-tare readings.
    debugln("Tare complete");
    taraRequest = false;
    oldWeightAutoDetect = actualWeight;
    weightToCompareAutoDetect = actualWeight - oldWeightAutoDetect;
    oldWeightDisplayOff = actualWeight;
    startWeightGrinding = actualWeight;
  }
  autoDetect = oldAutoDetect;
  if (trackedDetectorTare) {
    grinderProfilePreview.onTareResult(successful, millis());
  }
  return successful;
}

// B3d: the GBW detector owns automatic profile tare. The old Single-Dose
// autodetect must remain disabled; it also calls doTara() independently.
static void initGrinderProfilePreview()
{
  for (int i = 0; i < GrinderProfileDetector::kProfileCount; ++i) {
    const GrinderProfileDetector::Profile p(weightST[i], weightTrichter[i], setWeightST[i]);
    if (!grinderProfilePreview.setProfile(i, p)) {
      Serial.printf("[GBW B3b] profile %d invalid; check calibration/preset\n", i + 1);
    }
  }
  grinderPreviewAutoEnabled = autoDetect != 0;
  grinderProfilePreview.setAutoDetect(grinderPreviewAutoEnabled);
  if (!grinderPreviewAutoEnabled) {
    grinderProfilePreview.selectManualProfile(selectedST);
  }
  grinderPreviewManualSelection = selectedST;
  grinderPreviewLastState = GrinderProfileDetector::State::Fault;
  Serial.println("[GBW B3d] profile + auto-tare active; relay stays OFF");
}

static const char* grinderPreviewStateName(GrinderProfileDetector::State state)
{
  using State = GrinderProfileDetector::State;
  switch (state) {
    case State::WaitVessel: return "WaitVessel";
    case State::CheckingVessel: return "CheckingVessel";
    case State::WaitFunnel: return "WaitFunnel (Trichter auflegen)";
    case State::CheckingFunnel: return "CheckingFunnel";
    case State::UnknownVessel: return "UnknownVessel";
    case State::AmbiguousVessel: return "AmbiguousVessel";
    case State::CombinationPreview: return "CombinationPreview (Tara nur simuliert)";
    case State::AwaitTare: return "AwaitTare";
    case State::WaitPostTare: return "WaitPostTare";
    case State::ReadyAuto: return "ReadyAuto";
    case State::ReadyNoFunnel: return "ReadyNoFunnel";
    case State::ReadyManual: return "ReadyManual";
    case State::CheckingRemoval: return "CheckingRemoval";
    case State::Fault: return "Fault";
  }
  return "Unknown";
}

static void refreshGrinderPreparationOnHmi()
{
  if (pageID != 0 || displayOff != 0 || isShotRunningNow()) return;
  using State = GrinderProfileDetector::State;
  const auto state = grinderProfilePreview.state();
  const char* label = "";
  if (grinderCycleGate.cycleConsumed()) {
    using CycleState = GrinderController::State;
    switch (grinderCycleGate.state()) {
#if GRINDER_SSR_PHYSICAL_ENABLE == 1
      case CycleState::Grinding: label = "MAHLT"; break;
      case CycleState::ManualTopup: label = "NACHMAHLT"; break;
      case CycleState::Settling: label = "STOPP"; break;
      case CycleState::Complete: label = "FERTIG"; break;
      case CycleState::Fault: label = "FEHLER"; break;
#else
      case CycleState::Grinding: label = "SIM MAHLT"; break;
      case CycleState::ManualTopup: label = "SIM NACHMAHLT"; break;
      case CycleState::Settling: label = "SIM STOPP"; break;
      case CycleState::Complete: label = "SIM FERTIG"; break;
      case CycleState::Fault: label = "SIM FEHLER"; break;
#endif
      default: break;
    }
  } else if (autoDetect) {
    if (state == State::WaitFunnel) label = "Trichter auflegen";
    else if (state == State::AwaitTare) label = "Tarieren...";
    else if (state == State::WaitPostTare) label = "Tara pruefen";
    else if (state == State::ReadyAuto) label = "Bereit";
    else if (state == State::ReadyNoFunnel) label = "Bereit ohne Tr.";
    else if (state == State::Fault) label = "Tara-Fehler";
  } else if (state == State::ReadyManual) {
    label = "Manuell bereit";
  }
  // Right-hand side of the third menu row; do not modify menu navigation.
  tft.fillRect(157, 69, 163, 21, TFT_BLACK);
  if (label[0]) {
    tft.setTextDatum(TR_DATUM);
    tft.setFreeFont(FSS9);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.drawString(label, 316, 72, GFXFF);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
  }
  // Skip/Save text and right-button glyph follow the detector state.
  RefreshFooter();
}

static void serviceGrinderProfilePreview(bool newHx711Data, uint32_t nowMs)
{
  const bool shouldPause = webWizardActive || loadCellInitializing ||
                           scaleUiMode == SCALE_UI_MODE_SHOT || isShotArmedOrRunningNow();
  if (grinderProfilePreview.paused() != shouldPause) {
    grinderProfilePreview.setPaused(shouldPause);
    if (!shouldPause) {
      // A wizard/calibration may have changed the tare offset and profiles.
      grinderProfilePreview.invalidatePreparation();
      if (grinderPreviewProfilesDirty) {
        for (int i = 0; i < GrinderProfileDetector::kProfileCount; ++i) {
          grinderProfilePreview.setProfile(i,
            GrinderProfileDetector::Profile(weightST[i], weightTrichter[i], setWeightST[i]));
        }
        grinderPreviewProfilesDirty = false;
      }
      // After calibration/wizard the previous gross weight is no longer valid.
      grinderProfilePreview.setAutoDetect(autoDetect != 0);
      if (autoDetect == 0) grinderProfilePreview.selectManualProfile(selectedST);
      grinderPreviewLastState = GrinderProfileDetector::State::Fault;
    }
  }
  if (shouldPause) return;

  // HMI page 4 and the WebUI both edit setWeightST[]. setProfile()
  // intentionally rejects changes while a vessel is prepared. Defer until
  // WaitVessel, and block any future start while targets differ.
  GrinderProfileDetector::Profile desired[GrinderProfileDetector::kProfileCount];
  for (int i = 0; i < GrinderProfileDetector::kProfileCount; ++i)
    desired[i] = GrinderProfileDetector::Profile(
      weightST[i], weightTrichter[i], setWeightST[i]);
  if (!grinderCycleGate.cycleConsumed() &&
      grinderProfilePreview.state() == GrinderProfileDetector::State::WaitVessel &&
      !GrinderTargetSync::targetsMatch(grinderProfilePreview, desired)) {
    if (GrinderTargetSync::reconcileIfIdle(grinderProfilePreview, desired) &&
        autoDetect == 0) {
      grinderProfilePreview.selectManualProfile(selectedST);
    }
  }
  const bool targetPending = !GrinderTargetSync::targetsMatch(grinderProfilePreview, desired);
  if (targetPending != grinderTargetSyncPending) {
    Serial.printf("[GBW B4a.3a] Target sync %s (SSR OFF)\n",
                  targetPending ? "DEFERRED until unprepared" : "completed");
    grinderTargetSyncPending = targetPending;
  }

  const bool enabled = autoDetect != 0;
  if (enabled != grinderPreviewAutoEnabled) {
    if (grinderProfilePreview.setAutoDetect(enabled)) {
      grinderPreviewAutoEnabled = enabled;
      grinderPreviewLastState = GrinderProfileDetector::State::Fault;
    }
  }
  if (!enabled && (grinderPreviewManualSelection != selectedST ||
                   grinderProfilePreview.selectedProfile() < 0)) {
    grinderProfilePreview.selectManualProfile(selectedST);
  }
  grinderPreviewManualSelection = selectedST;

  if (newHx711Data) {
    grinderProfilePreview.onWeightSample(actualWeight,
      grinderWeightStability.isStable(nowMs), nowMs);
  }
  grinderProfilePreview.tick(nowMs);
  // B4a.2: only forward genuine HX711 samples, after the detector has
  // processed them and BEFORE any potentially blocking automatic tare.
  // A fresh post-tare zero will arrive separately through LoadCell.update().
  if (newHx711Data) {
    grinderCycleGate.onWeightSample(actualWeight,
      grinderWeightStability.isStable(nowMs), nowMs);
  }

  using TareKind = GrinderProfileDetector::TareKind;
  const TareKind requested = grinderProfilePreview.takeTareRequest();
  if (requested != TareKind::None) {
    // Removal re-zero applies to both ReadyManual (autodetect OFF) and the
    // automatic modes. Only initial combination/Skip require autodetect ON.
    const bool validAutomaticTare = !shouldPause &&
      (requested == TareKind::AfterRemoval ||
       (autoDetect && (requested == TareKind::AutoCombination ||
                       requested == TareKind::AutoNoFunnel)));
    // Never execute a stale or unexpected tare request, nor operate GPIO16.
    bool tareOk = false;
    if (validAutomaticTare) {
      Serial.printf("[GBW B3d] Auto-tare requested: %s\n",
                    requested == TareKind::AfterRemoval ? "removal" :
                    requested == TareKind::AutoNoFunnel ? "skip funnel" : "combination");
      grinderDetectorTareInProgress = true;
      tareOk = doTara();
      grinderDetectorTareInProgress = false;
    }
    grinderProfilePreview.onTareResult(tareOk, millis());
    Serial.printf("[GBW B3d] Auto-tare %s; waiting for stable zero=%d\n",
                  tareOk ? "completed" : "FAILED", tareOk ? 1 : 0);
  }

  // A dose/unstable reading can change whether zero correction is allowed
  // without changing detector state. Keep the footer in sync with this guard.
  static bool previousTareAllowed = false;
  static bool topupDisplayCandidate = false;
  static uint32_t topupCandidateSinceMs = 0;
  constexpr uint32_t kTopupDisplayDebounceMs = 500;
  const uint32_t footerNowMs = millis();
  const bool tareAllowed = canRequestGrinderUserTare(footerNowMs);
  const bool topupAllowed = grinderCycleGate.canRequestManualTopup(footerNowMs);
  if (topupAllowed != topupDisplayCandidate) {
    topupDisplayCandidate = topupAllowed;
    topupCandidateSinceMs = footerNowMs;
  }
  bool footerChanged = tareAllowed != previousTareAllowed;
  previousTareAllowed = tareAllowed;
  // Leave all controller limits untouched. Only the HMI waits for a
  // continuously valid/invalid indication before changing NACHM.
  if (grinderCycleGate.state() != GrinderController::State::Complete) {
    if (grinderTopupFooterVisible) {
      grinderTopupFooterVisible = false;
      footerChanged = true;
    }
  } else if (grinderTopupFooterVisible != topupDisplayCandidate &&
             footerNowMs - topupCandidateSinceMs >= kTopupDisplayDebounceMs) {
    grinderTopupFooterVisible = topupDisplayCandidate;
    footerChanged = true;
  }
  if (footerChanged && pageID == 0 && displayOff == 0) RefreshFooter();

  const auto currentState = grinderProfilePreview.state();
  const int selected = grinderProfilePreview.selectedProfile();
  if (currentState != grinderPreviewLastState || selected != grinderPreviewLastProfile) {
    grinderPreviewLastState = currentState;
    grinderPreviewLastProfile = selected;
    if (enabled && selected >= 0 && selected < SIEBTRAEGER_COUNT &&
        (currentState == GrinderProfileDetector::State::WaitFunnel ||
         currentState == GrinderProfileDetector::State::CheckingFunnel ||
         currentState == GrinderProfileDetector::State::AwaitTare ||
         currentState == GrinderProfileDetector::State::WaitPostTare ||
         currentState == GrinderProfileDetector::State::ReadyAuto ||
         currentState == GrinderProfileDetector::State::ReadyNoFunnel) &&
        selectedST != selected) {
      // Auto-selected preset is a runtime choice, not a permanent NVS edit.
      selectedST = static_cast<byte>(selected);
      syncSiebtraegerMenuItems();
      stringifySetWeight();
      if (displayOff == 0 && pageID == 0) {
        RefreshTFTDisplay();
        RefreshTFTCursor();
      }
      broadcastWebStateFromGlobals();
    }
    Serial.printf("[GBW B3d] %s profile=%d target=%.1f g ready=%d (SSR OFF)\n",
      grinderPreviewStateName(currentState), selected >= 0 ? selected + 1 : 0,
      static_cast<double>(grinderProfilePreview.selectedTargetG()),
      grinderProfilePreview.readyToGrind() ? 1 : 0);
    refreshGrinderPreparationOnHmi();
  }
}

void CalibrateSetWeight()
{
  LoadCell.update();
}
  

void CalibrateFactor()
{
  LoadCell.refreshDataSet(); // refresh the dataset to be sure that the known mass is measured correctly
  calFactor = LoadCell.getNewCalibration(setWeightCalibration); // get the new calibration value
}

void DisplayOnOff()
{
  if (displayOff == 0)
  {
    tft.writecommand(ST7789_SLPOUT); //turn on display
    digitalWrite(38, HIGH); //turn on lcd backlight
  }
  if (displayOff == 1)
  {
    tft.writecommand(ST7789_SLPIN); //turn off lcd display
    digitalWrite(38, LOW); //turn of lcd backlight
  }
}

static bool isKnownGefaessWeight(float deltaWeight, int &matchedIndex)
{
  for (int i = 0; i <= 3; i++)
  {
    if (fabs(deltaWeight - weightGefaess[i]) < AUTO_DETECT_GEFAESS_TOLERANCE_G)
    {
      matchedIndex = i;
      return true;
    }
  }
  return false;
}

static void finishUnknownAutodetectLoad()
{
  debugln("Kein Gefaess erkannt");
  oldWeightAutoDetect = actualWeight;
  weightToCompareAutoDetect = 0.0;
  measurementAutoDetectReady = true;
  setAutoDetectState(AutoDetectState::Idle);
  setSaveReady(false);
}

static void startAutoDetectPlaceCandidate()
{
  foundGefaess = false;
  setAutoDetectState(AutoDetectState::WaitPlaceSettle);
  lastTimeAutodetectPlace = millis();
  measurementAutoDetectReady = false;
  setSaveReady(false);
  debugln("Gewichtsaenderung > 40 g");
}

static void startAutoDetectLiftCandidate()
{
  foundGefaess = false;
  statusReadyToSave = 0;
  resetSaveCandidate();
  setAutoDetectState(AutoDetectState::WaitLiftSettle);
  lastTimeAutodetectLift = millis();
  measurementAutoDetectReady = false;
  RefreshFooter();
  debugln("Gewichtsaenderung < -30 g");
  debug("weightToCompareAutoDetect3 = ");
  debugln(weightToCompareAutoDetect);
}

void scheduleAutoDetectPostTara(bool saveReadyAfterTara, bool secondTara)
{
  autoDetectPostTaraPending = true;
  autoDetectPostTaraSecondTara = secondTara;
  autoDetectPostTaraSaveReady = saveReadyAfterTara;
  setAutoDetectState(AutoDetectState::WaitPostTara);
  lastTimeAutoDetectPostTara = millis();

  ifPathAutoDetectPlace = false;
  ifPathAutoDetectLift = false;
  ifpathGefaessWasLifted = false;
  measurementAutoDetectReady = false;
  // Direkt nach LoadCell.tare() kann actualWeight noch einen alten Messwert enthalten.
  // Darum Autodetect kurz pausieren und erst danach den neuen Nullpunkt als Basis uebernehmen.
  oldWeightAutoDetect = 0.0;
  weightToCompareAutoDetect = 0.0;
  setSaveReady(false);
}

static void finishAutoDetectPostTara()
{
  autoDetectPostTaraPending = false;
  autoDetectPostTaraSecondTara = false;
  setAutoDetectState(AutoDetectState::Idle);

  // Wenn waehrend der Post-Tara-Pause bereits wieder ein Gewicht aufgelegt wurde,
  // darf dieses Gewicht nicht als neue Basis verschluckt werden. Sonst wuerde
  // die naechste Gefaess-Erkennung ausbleiben. In diesem Fall bewusst gegen
  // 0 weitervergleichen, damit der normale Auflege-Pfad erneut starten kann.
  if (!autoDetectPostTaraSaveReady && actualWeight > AUTO_DETECT_PLACE_THRESHOLD_G) {
    oldWeightAutoDetect = 0.0;
  } else {
    oldWeightAutoDetect = actualWeight;
  }
  weightToCompareAutoDetect = 0.0;
  measurementAutoDetectReady = true;
  startWeightGrinding = actualWeight;
  stopWeightGrinding = actualWeight;
  setSaveReady(autoDetectPostTaraSaveReady);

  debugln("AutoDetect Tara-Phase abgeschlossen");
  RefreshFooter();
  RefreshTFTAutodetect();
}

static void startSecondAutoDetectPostTara()
{
  doTara();
  setAutoDetectState(AutoDetectState::WaitSecondPostTara);
  lastTimeAutoDetectPostTara = millis();
  oldWeightAutoDetect = 0.0;
  weightToCompareAutoDetect = 0.0;
  debugln("AutoDetect Nach-Tara 2 gestartet");
}

bool handleAutoDetectPostTara()
{
  if (!autoDetectPostTaraPending) {
    return false;
  }

  if (millis() - lastTimeAutoDetectPostTara < AUTO_DETECT_POST_TARA_SETTLE_MS) {
    return true;
  }

  if (autoDetectPostTaraSecondTara && isAutoDetectState(AutoDetectState::WaitPostTara)) {
    startSecondAutoDetectPostTara();
    return true;
  }

  finishAutoDetectPostTara();
  return false;
}

static void finishAutoDetectPlaceCandidate()
{
  weightToCompareAutoDetect = actualWeight - oldWeightAutoDetect;
  debug("weightToCompareAutoDetect1 = ");
  debugln(weightToCompareAutoDetect);

  int matchedGefaessIndex = -1;
  if (isKnownGefaessWeight(weightToCompareAutoDetect, matchedGefaessIndex))
  {
    selectedGefaess = matchedGefaessIndex;
    foundGefaess = true;
    debug("Gefaess erkannt: ");
    debugln(gefaess[selectedGefaess]);
    RefreshTFTAutodetect();

    doTara();
    scheduleAutoDetectPostTara(true, false);
    return;
  }

  finishUnknownAutodetectLoad();
}

static void finishAutoDetectLiftCandidate()
{
  doTara();
  scheduleAutoDetectPostTara(false, true);
  debug("foundGefaess beim Abheben = ");
  debugln(foundGefaess);
}

static void handleAutoDetectPlace()
{
  if (autoDetect == 1 && statusReadyToSave == 0 &&
      weightToCompareAutoDetect > AUTO_DETECT_PLACE_THRESHOLD_G &&
      measurementAutoDetectReady == true)
  {
    startAutoDetectPlaceCandidate();
  }

  if (autoDetect == 1 && isAutoDetectState(AutoDetectState::WaitPlaceSettle) &&
      millis() - lastTimeAutodetectPlace > AUTO_DETECT_SETTLE_MS)
  {
    finishAutoDetectPlaceCandidate();
  }
}

static void handleAutoDetectLift()
{
  if (weightToCompareAutoDetect < -AUTO_DETECT_LIFT_THRESHOLD_G && measurementAutoDetectReady == true)
  {
    startAutoDetectLiftCandidate();
  }

  if (isAutoDetectState(AutoDetectState::WaitLiftSettle) &&
      millis() - lastTimeAutodetectLift > AUTO_DETECT_SETTLE_MS)
  {
    finishAutoDetectLiftCandidate();
  }
}

static bool isHmiScaleAutomationBlocked()
{
  // Auf normalen Info-/Daten-/Wartungs-/WLAN-Seiten soll die Waagenlogik
  // weiterlaufen, damit WebUI und TFT parallel genutzt werden koennen.
  // Mess- und Kalibrierablaeufe bleiben gesperrt, damit Autodetect/Auto-Tara
  // nicht in Gefaess-Einmessen oder Kalibrierung hineinfunkt.
  switch (pageID) {
    case 6:   // Kalibrieren 1/3: Tarieren
    case 9:   // Gefaess messen 1/4: Gefaess auswaehlen / Tara
    case 10:  // Kalibrieren 2/3: Kalibriergewicht auflegen
    case 15:  // Gefaess messen 3/4: Gefaess auflegen
    case 16:  // Kalibrieren 3/3: Kalibrierung bestaetigen
    case 23:  // Gefaess messen 4/4: gemessenes Gefaess bestaetigen
      return true;
    default:
      return false;
  }
}

static void updateScaleUiModeFromHmiPage()
{
  if (pageID == 0) {
    if (scaleUiMode != SCALE_UI_MODE_SINGLE_DOSE) {
      const uint32_t nowMs = millis();
      const CoffeeShotSessionStatus shot = coffeeShotSessionStatus(nowMs);
      if (shot.running) {
        appendShotLog("Shot läuft nach Seitenwechsel im Hintergrund");
      } else if (shot.armed) {
        coffeeShotSessionCancelArm();
        appendShotLog("Shot-Bereitschaft durch Seitenwechsel beendet");
      }
      requestSingleDoseAutomationResume(nowMs);
      shotDisplayInitialised = false;
    }
    scaleUiMode = SCALE_UI_MODE_SINGLE_DOSE;
  } else if (pageID == 3) {
    scaleUiMode = SCALE_UI_MODE_SHOT;
  }
}

static bool shouldRunScaleAutomation()
{
  return scaleUiMode == SCALE_UI_MODE_SINGLE_DOSE &&
         !isShotRunningNow() &&
         !singleDoseAutomationResumePending &&
         !webWizardActive &&
         !isHmiScaleAutomationBlocked();
}

void Autodetect()
{
  if (handleAutoDetectPostTara()) {
    return;
  }

  updateSaveCandidateFromActualWeight();
  weightToCompareAutoDetect = actualWeight - oldWeightAutoDetect;

  handleAutoDetectPlace();
  handleAutoDetectLift();
}

void IRAM_ATTR readEncoderISR()
{
	rotaryEncoder.readEncoder_ISR();
}

void rotary_onButtonClick()
{
	static unsigned long lastTimePressed = 0;
	if (millis() - lastTimePressed < 50)
	{
		return;
	}
	lastTimePressed = millis();
	debugln("Rotary button pressed ");
	buttonPressedRotarySW = 1;
}

void rotaryMenu() { //This handles the bulk of the menu functions without needing to install/include/compile a menu library
  //DEBUGGING: Rotary encoder update display if turned

  if (rotaryEncoder.encoderChanged())
	{
		actualReadEncoder = rotaryEncoder.readEncoder();
    encoderIncrement = actualReadEncoder - oldReadEncoder;
    debug("Value: ");
    debugln(actualReadEncoder);
    debug("Change by: ");
    debugln(encoderIncrement);
    // encoderPos += rotaryIncrement; Wird erst auf den Seiten durchgeführt
    oldReadEncoder = actualReadEncoder;
    debug("Page selected: "); //DEBUGGING: print which mode has been selected
    debugln(pageID); //DEBUGGING: print which mode has been selected
    //debug("MenueItem selected: "); //DEBUGGING: print which mode has been selected
    //debugln(encoderPos); //DEBUGGING: print which mode has been selected
    oldEncPos = encoderPos;// DEBUGGING
    encoderPosChanged = true;
	}



  // On page 0, a long hold always consumes the click, even when a start
  // cannot be granted. This prevents executing a menu item on release.
  const bool simulationInputContext = kEnableGrinderSimulationLongPress &&
      pageID == 0 && displayOff == 0 &&
      scaleUiMode == SCALE_UI_MODE_SINGLE_DOSE &&
      !isShotArmedOrRunningNow();
  const GrinderEncoderButton::Event encoderEvent = grinderEncoderButton.update(
      digitalRead(rotarySW) == LOW, simulationInputContext, millis());
  if (encoderEvent == GrinderEncoderButton::Event::ShortClick) {
    const auto simState = grinderCycleGate.state();
    if (simulationInputContext && simState == GrinderController::State::Grinding) {
      const bool cancelled = grinderCycleGate.requestCancel(millis());
      Serial.printf("[GBW B4a.3b] Short click cancel=%d (SSR OFF)\n", cancelled ? 1 : 0);
      refreshGrinderPreparationOnHmi();
    } else if (simulationInputContext &&
               (simState == GrinderController::State::Settling ||
                simState == GrinderController::State::ManualTopup)) {
      // Do not invoke normal HMI actions while a simulation is settling.
      if (simState == GrinderController::State::ManualTopup)
        grinderCycleGate.requestSafetyAbort();
    } else {
      rotary_onButtonClick(); // preserve existing HMI menu behavior
    }
  } else if (encoderEvent == GrinderEncoderButton::Event::LongPress) {
    if (simulationInputContext &&
        grinderCycleGate.state() == GrinderController::State::Fault) {
      const bool acknowledged = grinderCycleGate.acknowledgeFault();
      Serial.printf("[GBW B4a.3b] Fault acknowledge=%d (SSR OFF)\n",
                    acknowledged ? 1 : 0);
    } else {
      const bool permitted = simulationInputContext && !webWizardActive &&
          !loadCellInitializing && !grinderTargetSyncPending &&
          grinderProfilePreview.selectedProfile() == selectedST;
      const bool started = permitted && grinderCycleGate.requestStart(millis());
      Serial.printf("[GBW B4a.3b] Long press start=%d ready=%d pending=%d (SSR OFF)\n",
                    started ? 1 : 0, grinderProfilePreview.readyToGrind() ? 1 : 0,
                    grinderTargetSyncPending ? 1 : 0);
      if (started) {
        Serial.printf("[GBW B4b.1] start profile=%d latency=%.2f g (RAM only, SSR OFF)\n",
                      grinderProfilePreview.selectedProfile() + 1,
                      static_cast<double>(grinderCycleGate.latencyG()));
      }
    }
    refreshGrinderPreparationOnHmi();
  }


    // Separate raw-right-key hold-to-top-up. A completed cycle is required;
    // even above target, only a new explicit press may start another 3s dose.
    const auto topupState = grinderCycleGate.state();
    const bool topupHmiContext = pageID == 0 && displayOff == 0 &&
        scaleUiMode == SCALE_UI_MODE_SINGLE_DOSE && !isShotArmedOrRunningNow() &&
        !webWizardActive && !loadCellInitializing && !grinderTargetSyncPending &&
        grinderProfilePreview.selectedProfile() == selectedST;
    const bool topupAllowed = topupHmiContext &&
        (topupState == GrinderController::State::ManualTopup ||
         grinderCycleGate.canRequestManualTopup(millis()));
    const auto holdEvent = grinderTopupHoldButton.update(
        digitalRead(buttonRight) == LOW, topupAllowed, millis());
    if (holdEvent == GrinderTopupHoldButton::Event::Press) {
      const bool started = grinderCycleGate.requestManualTopupPress(millis());
      Serial.printf("[GBW B4b.2] Right hold topup start=%d (SSR OFF)\n", started ? 1 : 0);
      refreshGrinderPreparationOnHmi();
    } else if (holdEvent == GrinderTopupHoldButton::Event::Release) {
      const bool stopped = grinderCycleGate.requestManualTopupRelease(millis());
      Serial.printf("[GBW B4b.2] Right raw release stop=%d (SSR OFF)\n", stopped ? 1 : 0);
      refreshGrinderPreparationOnHmi();
    } else if (holdEvent == GrinderTopupHoldButton::Event::Interrupted) {
      // The normal 3-second limit may have stopped a still-held top-up.
      // Do not turn that normal Settling state into a spurious Fault.
      if (grinderCycleGate.state() == GrinderController::State::ManualTopup) {
        const bool aborted = grinderCycleGate.requestSafetyAbort();
        Serial.printf("[GBW B4b.2] Topup context lost fault=%d (SSR OFF)\n", aborted ? 1 : 0);
      }
      refreshGrinderPreparationOnHmi();
    }

    byte buttonStatebuttonMiddle = digitalRead (buttonMiddle);
    if (buttonStatebuttonMiddle != oldButtonStatebuttonMiddle) 
    {
      if (millis () - buttonPressTime >= debounceTime) { // debounce
        buttonPressTime = millis ();  // when we closed the switch
        oldButtonStatebuttonMiddle =  buttonStatebuttonMiddle;  // remember for next time
        if (buttonStatebuttonMiddle == LOW) {
          debugln("Middle Button pressed"); // DEBUGGING: print that button has been closed
          buttonPressedbuttonMiddle = 1;
          debug("Page selected: "); //DEBUGGING: print which mode has been selected
          debugln(pageID); //DEBUGGING: print which mode has been selected
          debug("MenueItem selected: "); //DEBUGGING: print which mode has been selected
          debugln(encoderPos); //DEBUGGING: print which mode has been selected
        }
      }  // end if debounce time up
    } // end of state change
  

    byte buttonStatebuttonRight = digitalRead (buttonRight);
    if (buttonStatebuttonRight != oldButtonStatebuttonRight) {
      if (millis () - buttonPressTime >= debounceTime) { // debounce
        buttonPressTime = millis ();  // when we closed the switch
        oldButtonStatebuttonRight =  buttonStatebuttonRight;  // remember for next time
        if (buttonStatebuttonRight == LOW) {
          debugln("Right Button pressed"); // DEBUGGING: print that button has been closed
          buttonPressedbuttonRight = 1;
          debug("Page selected: "); //DEBUGGING: print which mode has been selected
          debugln(pageID); //DEBUGGING: print which mode has been selected
          //debug("MenueItem selected: "); //DEBUGGING: print which mode has been selected
          //debugln(encoderPos); //DEBUGGING: print which mode has been selected
        }
        if (buttonStatebuttonRight == HIGH) {
          debugln("Right Button released");
          buttonReleasedbuttonRight = 1;
          
        }
      }  // end if debounce time up
    } // end of state change
  


  if (pageEntered == true)
  {
   if (pageID == 3){
          encoderPos = highlightedMenuItemWhenEnteringPage[pageID];
          menuItemPos = encoderPos;
          RefreshTFTDisplay();
          RefreshTFTCursor();
          pageEntered = false;
  
        }
    if (pageID !=3){
  
    if (pageID == 0 && isShotRunningNow()) {
      encoderPos = 2;
    } else {
      encoderPos = highlightedMenuItemWhenEnteringPage[pageID];
    }
    menuItemPos = encoderPos;
    RefreshTFTDisplay();
    RefreshTFTCursor();
    pageEntered = false;
    }
  }



//###############################################################################

// Wenn der Rotary Encoder gedreht worden ist

//###############################################################################


  if (displayOff == 1 && encoderPosChanged == true)
  {  
    lastActionAgainstDisplayOff = millis();
    displayOff = 0;
    DisplayOnOff();
    encoderPosChanged = false;
  }  

  if (displayOff == 0 && encoderPosChanged == true)
  {  
    lastActionAgainstDisplayOff = millis();
  if (pageID == 0 && (grinderCycleGate.state() == GrinderController::State::Grinding ||
                       grinderCycleGate.state() == GrinderController::State::ManualTopup ||
                       grinderCycleGate.state() == GrinderController::State::Settling))
  {
    // Discard rotation while simulated grinding; only short click cancels.
    encoderPosChanged = false;
  }
  else if (pageID == 0 && isShotRunningNow())
  {
    encoderPos = 2;
    menuItemPos = 2;
  }
  else if (changeOfEncoderPosChangesMenuItem[pageID] == 1)           // für alle Seiten, auf denen mit dem Rotary Encoder der Menü-Eintrag eingestellt wird.
  { 
    encoderPos += encoderIncrement;
    
    if (encoderPos < firstMenuItemOnPage[pageID]) encoderPos = firstMenuItemOnPage[pageID]; // check we haven't gone out of bounds below 0 and start at maximum item number
    else if (encoderPos > lastMenuItemOnPage[pageID]) encoderPos = lastMenuItemOnPage[pageID]; // check we haven't gone out of bounds above modeMax and correct if we have
    debug("encoderPos: ");
    debugln(encoderPos);
    menuItemPos = encoderPos;                                   // eigene Variable für die Nummer des Menueeintrags
    debug("menuItemPos: ");
    debugln(menuItemPos);

  }
  else if (changeOfEncoderPosChangesMenuItem[pageID] == 0)       // für alle Seiten, auf denen ein Gewicht mit dem Rotary Encoder eingestellt werden soll (Seiten 4 und 10).
  {
    //#############################
    // Gewichtseinstellung Seite 4
    //#############################
    if  (pageID == 4)
    {
          debug("Increment = ");
          debug(encoderIncrement);
          setWeightST[selectedST] = oldsetWeightST[selectedST] + (encoderIncrement / 10);
          if (minWeightST > setWeightST[selectedST])
          {
            setWeightST[selectedST] = minWeightST;
          }
          if (maxWeightST < setWeightST[selectedST])
          {
            setWeightST[selectedST] = maxWeightST;
          }
          oldsetWeightST[selectedST] = setWeightST[selectedST];
          debug(" setWeightST[selectedST] = ");
          debugln(setWeightST[selectedST]);
          stringifySetWeight();
          RefreshTFTSetWeightST();
      }
    
    //#############################
    // Gewichtseinstellung Seite 10
    //#############################
    if (pageID == 10)
    {
          
          setWeightCalibration = oldsetWeightCalibration + (encoderIncrement / 10);
          if (minWeightCalibration > setWeightCalibration)
          {
            setWeightCalibration = minWeightCalibration;
          }
          if (maxWeightCalibration < setWeightCalibration)
          {
            setWeightCalibration = maxWeightCalibration;
          }
          oldsetWeightCalibration = setWeightCalibration;
          debug(" setWeightCalibration = ");
          debugln(setWeightCalibration);
          stringifySetWeightCalibration();
          RefreshTFTSetWeightCalibration();
          
        
    }
  }
    RefreshTFTCursor();
    encoderPosChanged = false;
  }

    
if (buttonPressedRotarySW && displayOff == 1) 
{
      lastActionAgainstDisplayOff = millis();
      displayOff = 0;
      DisplayOnOff();
      buttonPressedRotarySW = false;
}
if (buttonPressedRotarySW == 1 && displayOff == 0)
{  
    lastActionAgainstDisplayOff = millis();

    if (pageID == 0 && isShotRunningNow())
    {
      pageID = 3;
      newPageID = 3;
      scaleUiMode = SCALE_UI_MODE_SHOT;
      encoderPos = highlightedMenuItemWhenEnteringPage[3];
      menuItemPos = encoderPos;
      shotBackgroundLockDisplayed = false;
      buttonPressedRotarySW = 0;
      callOfFunctionTerminated = 0;
      pageEntered = true;
      broadcastWebStateFromGlobals();
      return;
    }

    if (isShotRunningNow() && pageID == 1 && menuItemPos <= 2)
    {
      buttonPressedRotarySW = 0;
      return;
    }

      callFunctionOfPage[pageID] = 1;                            // Zum Aufruf seitenspezifischer Funktionen
      
      if (callOfFunctionTerminated == 1){
       if (pageID == 3){
        // Auf der Shot-Waage gibt es keine manuelle Start/Stop-Bedienung mehr.
        // Der Timer startet automatisch beim ersten sicher erkannten Tropfen.
        buttonPressedRotarySW = 0;
        callOfFunctionTerminated = 0;
        pageEntered = false;
        }
       
       if (pageID != 3) 
       {
        highlightedMenuItemWhenEnteringPage[pageID] = menuItemPos;    //zum Merken des zuletzt gewählten Menu-Eintrags. Wird bei Neustart der Mühle wieder zurückgesetzt
       
       
       
       newPageID = nextPageFromPageMenuCombi[pageID][menuItemPos];
       /*
       if (warnungenDisplayed[pageID] == 0 && warnungenDisplayed[newPageID] ==1)
       {
        olddisplayMuehleReinigen = 0;
        olddisplayKaffeemReinigen = 0;
        olddisplayFilterwechseln = 0;
       }
       */
       if ((dateTimeDisplayed[newPageID] == 1  && dateTimeDisplayed[pageID] == 0) || (dateTimeDisplayed[newPageID] == 1  && dateTimeDisplayed[pageID] == 1))
       {
        RedrawTFTTime();
       }    
       if (dateTimeDisplayed[newPageID] == 0 && dateTimeDisplayed[pageID] == 1)
       {
        EraseTFTTime();
       }                    
       if (timeTillCleanMuehleDisplayed[newPageID] == 1)  
       {
        RedrawTFTTimeToCleanMuehle();
       }
       if (timeTillCleanKaffeemDisplayed[newPageID] == 1)
       {
        RedrawTFTTimeToCleanKaffeem();
       }
       if (timeTillChangeFilterDisplayed[newPageID] == 1)
       {
        RedrawTFTTimeToChangeFilter();
       }
       pageID = newPageID;

       
       debug("Page selected: "); //DEBUGGING: print which mode has been selected
       debugln(pageID); //DEBUGGING: print which mode has been selected
       debug("MenueItem selected: "); //DEBUGGING: print which mode has been selected
       debugln(encoderPos); //DEBUGGING: print which mode has been selected
       buttonPressedRotarySW = 0; // reset the button status so one press results in one action
       
       olddisplayMuehleReinigen = 0;
       olddisplayKaffeemReinigen = 0;
       olddisplayFilterwechseln = 0;

       callOfFunctionTerminated = 0;
       pageEntered = true;
  
      }
      }
      
}

  
  if (buttonPressedbuttonMiddle == 1 && displayOff == 1)    // Zurückbutton
  {
    lastActionAgainstDisplayOff = millis();
    displayOff = 0;
    tft.writecommand(ST7789_SLPOUT); //turn on display
    digitalWrite(38, HIGH); //turn on lcd backlight
    buttonPressedbuttonMiddle = false;
  }
    
  if (buttonPressedbuttonMiddle == 1 && displayOff == 0)
  { 
    buttonPressedbuttonMiddle = 0;
    lastActionAgainstDisplayOff = millis();
    if (buttonMiddleActiveOnPage[pageID] == 1)
  {
    if (pageID == 0 && isShotRunningNow())
       {
        RedrawTFTShotBackgroundLock();
       }
    else if (pageID == 0)
       {
        if (!canRequestGrinderUserTare(millis())) {
          Serial.println("[GBW B3f] TFT Tara blocked (SSR OFF)");
          RefreshFooter();
        } else {
          taraRequest = true;
          RefreshTFTTaraWait();
          debugln("doTara");
          grinderExplicitManualTare = true;
          const bool tareOk = doTara();
          grinderExplicitManualTare = false;
          if (tareOk && autoDetect == 0) {
            scheduleAutoDetectPostTara(true, false);
          }
          if (!tareOk) taraRequest = false;
          if (taraRequest == false) RefreshTFTTaraFinished();
          RedrawTFTTime();
        }
       }
    
    if (pageID == 3){
           taraRequest = true;
           tft.fillRect(90, 28, 210, 20, TFT_BLACK);
           tft.setTextDatum(TR_DATUM);
           tft.setFreeFont(FSS9);
           tft.setTextColor(TFT_YELLOW, TFT_BLACK);
           tft.drawString("Tarieren...", 300, 32, GFXFF);
           doTara();
           if (taraRequest == false) {
             armShotSessionAfterTare();
           }
           RedrawTFTShotPage();
     }
    //#######################################
    // zurück-Button    
    //#######################################
    if (pageID >= 1 && pageID != 3){             // Auf Seite 3 wird die Stoppuhr resetted
       
        highlightedMenuItemWhenEnteringPage[pageID] = menuItemPos;    //zum Merken des zuletzt gewählten Menu-Eintrags. Wird bei Neustart der Mühle wieder zurückgesetzt
       
        newPageID = parentPageOfPageID[pageID];

       if (pageID == PAGE_WIFI_SETUP_START) {
        coffeeWifiStopSetupAp();
        hmiWifiSetupWaitingForSave = false;
       }
    
       if (11 <= pageID <= 22)                       // alle Pflege/Daten-Untermenüs
       {
        EraseTFTShotsIPMahlgew();
       }
       
       if (timeTillCleanMuehleDisplayed[newPageID] == 1)  
       {
        RedrawTFTTimeToCleanMuehle();
       }
       if (timeTillCleanKaffeemDisplayed[newPageID] == 1)
       {
        RedrawTFTTimeToCleanKaffeem();
       }
       if (timeTillChangeFilterDisplayed[newPageID] == 1)
       {
        RedrawTFTTimeToChangeFilter();
       }

       if ((dateTimeDisplayed[newPageID] == 1  && dateTimeDisplayed[pageID] == 0) || (dateTimeDisplayed[newPageID] == 1  && dateTimeDisplayed[pageID] == 1))
       {
        RedrawTFTTime();
       }    
       if (dateTimeDisplayed[newPageID] == 0 && dateTimeDisplayed[pageID] == 1)
       {
        EraseTFTTime();
       } 
       
    pageID = newPageID;
    
    //selectedMenueItem[selectedMenueLevel+1] = encoderPos;
    debug("Page selected: "); 
    debugln(pageID); 
    debug("newPageID: "); 
    debugln(newPageID); 
    debug("MenueItem selected: ");
    debugln(encoderPos);
    
    
    olddisplayMuehleReinigen = 0;
    olddisplayKaffeemReinigen = 0;
    olddisplayFilterwechseln = 0;

    pageEntered = true;
    
  }
  }
  
  
  
  //buttonPressedbuttonMiddle = 0; 
  }
  

  if (buttonPressedbuttonRight == 1 && displayOff == 1)  // Homebutton/savebutton
  {                  
    lastActionAgainstDisplayOff = millis();
    displayOff = 0;
    tft.writecommand(ST7789_SLPOUT); //turn on display
    digitalWrite(38, HIGH); //turn on lcd backlight
    buttonPressedbuttonRight = false;
  }
    
  if (buttonPressedbuttonRight == 1 && displayOff == 0)
   {  
    lastActionAgainstDisplayOff = millis();   
    if (pageID >= 1){                       // Wenn nicht auf der Root-Seite  
      highlightedMenuItemWhenEnteringPage[pageID] = menuItemPos;    //zum Merken des zuletzt gewählten Menu-Eintrags. Wird bei Neustart der Mühle wieder zurückgesetzt
      debugln("Home");
      newPageID = 0;

      if (pageID == PAGE_WIFI_SETUP_START || pageID == PAGE_WIFI_SETUP_SAVED) {
        coffeeWifiStopSetupAp();
        hmiWifiSetupWaitingForSave = false;
      }

      RedrawTFTTime();
      
       
      pageID = newPageID;
     
      debug("Page selected: "); 
      debugln(pageID); 
      debug("newPageID: "); 
      debugln(newPageID); 
      debug("MenueItem selected: "); 
      debugln(encoderPos); 
      buttonPressedbuttonRight = 0;

      olddisplayMuehleReinigen = 0;
      olddisplayKaffeemReinigen = 0;
      olddisplayFilterwechseln = 0;

      pageEntered = true;
     
    }
        
  }
  


  //###########################################
  // Aufruf seitenspezifischer Funktionen
  //###########################################

  if (callFunctionOfPage[0] == 1)
  {
    if (menuItemPos == 2)
    { 
      callFunctionOfPage[0] = 0;
      callOfFunctionTerminated = 1;
    }
    else 
    {
     callFunctionOfPage[0] = 0;
     callOfFunctionTerminated = 1; 
    }
    
  }

  if (callFunctionOfPage[1] == 1)
  {
    
    callFunctionOfPage[1] = 0;
    callOfFunctionTerminated = 1;
  }

  if (callFunctionOfPage[2] == 1)
  {
    
    callFunctionOfPage[2] = 0;
    selectedST = encoderPos;
    syncSiebtraegerMenuItems();
    //menuItemsOfPage[7][0] = siebtraeger[selectedST];
    //menuItemsOfPage[8][0] = siebtraeger[selectedST];
    //menuItemsOfPage[9][0] = siebtraeger[selectedST];
    //menuItemsOfPage[10][0] = siebtraeger[selectedST];
    debug("Selected ST = ");
    debug(selectedST);
    debug(" = ");
    debugln(menuItemsOfPage[0][1]);
    
    coffeeStorageSaveSelectedSiebtraeger(preferences, selectedST);
    debugln("Selected ST saved");

    callOfFunctionTerminated = 1;
  }

  if (callFunctionOfPage[3] == 1){
    callFunctionOfPage[3] = 0;
    callOfFunctionTerminated = 1;
  }

  if (callFunctionOfPage[4] == 1)
  {
    
    callFunctionOfPage[4] = 0;
    coffeeStorageSaveSiebtraegerSetWeights(preferences, setWeightST, sizeof(setWeightST));
    debugln("Mahlgewichte saved");
    callOfFunctionTerminated = 1;
  }
  if (callFunctionOfPage[5] == 1)
  {
    
    callFunctionOfPage[5] = 0;
    selectedGefaess = encoderPos;
    menuItemsOfPage[9][0] = gefaess[selectedGefaess];
    menuItemsOfPage[15][0] = gefaess[selectedGefaess];
    menuItemsOfPage[23][0] = gefaess[selectedGefaess];
    
    debug("Selected Gefaess = ");
    debug(selectedGefaess);
    debug(" = ");
    debugln(menuItemsOfPage[0][1]);
    callOfFunctionTerminated = 1;
  }
  if (callFunctionOfPage[6] == 1)
  {
    
    callFunctionOfPage[6] = 0;
    taraRequest = true;
    RefreshTFTTaraWait();
    doTara();                                    // taraRequest = false; ist in doTara() enthalten
    RefreshTFTTaraFinished();
    callOfFunctionTerminated = 1;
  }

  if (callFunctionOfPage[7] == 1)
  {
    if (menuItemPos == 0)
    {
      callFunctionOfPage[7] = 0;
      autoDetect = 1; 
      measurementAutoDetectReady = true;
      coffeeStorageSaveAutodetect(preferences, autoDetect);
      debug("autodetect = ");
      debugln(autoDetect);                       
      callOfFunctionTerminated = 1;

    }

    if (menuItemPos == 1)
    {
      callFunctionOfPage[7] = 0;
      autoDetect = 0;
     
      measurementAutoDetectReady = false;
      coffeeStorageSaveAutodetect(preferences, autoDetect);
      debug("autodetect = ");
      debugln(autoDetect);
      callOfFunctionTerminated = 1;

    }

      
    callFunctionOfPage[7] = 0;
    statusReadyToSave = 0;
    callOfFunctionTerminated = 1;
  }

  if (callFunctionOfPage[9] == 1)
  {
    
    callFunctionOfPage[9] = 0;
    taraRequest = true;
    RefreshTFTTaraWait();
    doTara();                                    // taraRequest = false; ist in doTara() enthalten
    RefreshTFTTaraFinished();
    debug("Selected ST = ");
    debug(selectedST);
    debug(" = ");
    debugln(menuItemsOfPage[0][1]);
    callOfFunctionTerminated = 1;
  }

  if (callFunctionOfPage[15] == 1)
  {
    
    callFunctionOfPage[15] = 0;
    weightGefaess[selectedGefaess] = actualWeight;
    coffeeStorageSaveGefaessWeights(preferences, weightGefaess, sizeof(weightGefaess));
    debug("Selected Gefaess = ");
    debug(selectedGefaess);
    debug(" = ");
    debugln(gefaess[selectedGefaess]);
    debug("Gewicht: ");
    debugln(weightGefaess[selectedGefaess]);
    callOfFunctionTerminated = 1;
  }


  if (callFunctionOfPage[23] == 1)
  {
    callFunctionOfPage[23] = 0;
    callOfFunctionTerminated = 1;
  }

  if (callFunctionOfPage[10] == 1)
  {
    callFunctionOfPage[10] = 0;
    CalibrateSetWeight();
    coffeeStorageSaveCalibrationWeight(preferences, setWeightCalibration);
    debug("SetWeightCalibration saved = ");
    debugln(setWeightCalibration);
    callOfFunctionTerminated = 1;
  }

  if (callFunctionOfPage[16] == 1)
  {
    
    callFunctionOfPage[16] = 0;
    CalibrateFactor();
    coffeeStorageSaveCalibrationFactor(preferences, calFactor);
    debug("CalibrationFactor saved = ");
    debugln(calFactor);
    callOfFunctionTerminated = 1;
  }
  
  if (callFunctionOfPage[8] == 1)
  { 
    callFunctionOfPage[8] = 0;
    callOfFunctionTerminated = 1;
  }

  if (callFunctionOfPage[11] == 1)
  {
    //RedrawTFTTimeToCleanMuehle();
    callFunctionOfPage[11] = 0;
    callOfFunctionTerminated = 1;
  }

  if (callFunctionOfPage[12] == 1)
  {
    //RedrawTFTTimeToCleanKaffeem();
    callFunctionOfPage[12] = 0;
    callOfFunctionTerminated = 1;
  }

  if (callFunctionOfPage[13] == 1)
  {
    //RedrawTFTTimeToChangeFilter();
    callFunctionOfPage[13] = 0;
    callOfFunctionTerminated = 1;
  }

  if (callFunctionOfPage[17] == 1)
  {
    //RedrawTFTTimeToCleanMuehle();
    callFunctionOfPage[17] = 0;
    if (!resetMuehlenReinigungCore())
    {
      return;
    }
    callOfFunctionTerminated = 1;
  }

  

  if (callFunctionOfPage[18] == 1)
  {
    //RedrawTFTTimeToCleanKaffeem();
    callFunctionOfPage[18] = 0;
    if (!resetKaffeemReinigungCore())
    {
      return;
    }
    callOfFunctionTerminated = 1;
  }

  

  if (callFunctionOfPage[19] == 1)
  {
    //RedrawTFTTimeToChangeFilter();
    callFunctionOfPage[19] = 0;
    if (!resetFilterWechselCore())
    {
      return;
    }
    callOfFunctionTerminated = 1;
  }

  if (callFunctionOfPage[14] == 1)
  {
    callFunctionOfPage[14] = 0;
    if (menuItemPos == 0)
    {
      RefreshTFTMahlgewichte();
    }
    if (menuItemPos == 1)
    {
      RefreshTFTShots();
    }
    if (menuItemPos == 2)
    {
    debugln("IP-Adresse darstellen");
    RefreshTFTIPAdresse();
    debugln("IP-Adresse dargestellt");
    }
    
    callOfFunctionTerminated = 1;
  }

  if (callFunctionOfPage[20] == 1)
  {
    callFunctionOfPage[20] = 0;
    
    callOfFunctionTerminated = 1;
  }

  if (callFunctionOfPage[21] == 1)
  {
    callFunctionOfPage[21] = 0;
    
    callOfFunctionTerminated = 1;
  }

  if (callFunctionOfPage[22] == 1)
  {
    callFunctionOfPage[22] = 0;

    if (coffeeWifiSetupApActive()) {
      coffeeWifiStopSetupAp();
      hmiWifiSetupWaitingForSave = false;
    } else {
      hmiWifiSetupRevisionAtStart = coffeeWifiStoredCredentialsRevision();
      const bool setupStarted = coffeeWifiStartSetupAp();
      hmiWifiSetupWaitingForSave = setupStarted;

      // Only show the setup instructions when the AP actually started.
      // Handle the page transition here so the generic menu mechanism cannot
      // trigger the setup action a second time on the following loop pass.
      if (setupStarted) {
        pageID = PAGE_WIFI_SETUP_START;
        newPageID = PAGE_WIFI_SETUP_START;
      }
    }

    buttonPressedRotarySW = 0;
    callOfFunctionTerminated = 0;
    pageEntered = true;
  }

  if (callFunctionOfPage[24] == 1)
  {
    callFunctionOfPage[24] = 0;
    callOfFunctionTerminated = 1;
  }

  if (callFunctionOfPage[25] == 1)
  {
    callFunctionOfPage[25] = 0;
    callOfFunctionTerminated = 1;
  }

  if (callFunctionOfPage[26] == 1)
  {
    callFunctionOfPage[26] = 0;
    coffeeOtaRequestReboot();
    // Auf der WLAN-Abschlussseite soll OK keine weitere Seitennavigation
    // ausloesen, sondern ausschliesslich den Neustart anfordern.
    // Der Neustart erfolgt verzoegert ueber coffeeOtaLoop().
    buttonPressedRotarySW = 0;
    callOfFunctionTerminated = 0;
  }
}

void setup()
{
  // SSR zuerst in den AUS-Zustand bringen, bevor Display, NVS oder WLAN starten.
  // Phase A1: Keine Funktion in dieser Firmware darf die Muehle einschalten.
  grinderRelayInitOff();

  // #######################
  // Display section of setup
  // #######################
  Serial.begin(115200);
#if GRINDER_SSR_PHYSICAL_ENABLE == 1
  Serial.println("[GBW B4g.1] SSR mode=PHYSICAL (guard + heartbeat)");
#elif GRINDER_SSR_BENCH_ENABLE == 1
  Serial.println("[GBW B4g.1] SSR mode=BENCH (unloaded only)");
#else
  Serial.println("[GBW B4g.1] SSR mode=OFF-ONLY");
#endif
  // Serial.setDebugOutput(true);
  // while(!Serial);
  
  pinMode(PIN_POWER_ON, OUTPUT);
  digitalWrite(PIN_POWER_ON, HIGH);

  tft.init();
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);
  u8f.begin(tft);                     // connect u8g2 procedures to TFT_eSPI



// ############################################
// Read/Update savedValues with Preferences
// ############################################
  const bool nvsInitialised = coffeeStorageLoadOrInit(
    preferences,
    weightST,
    sizeof(weightST),
    weightTrichter,
    sizeof(weightTrichter),
    weightGefaess,
    sizeof(weightGefaess),
    setWeightST,
    sizeof(setWeightST),
    calFactor,
    selectedST,
    selectedGefaess,
    autoDetect,
    setWeightCalibration,
    groundWeightForever,
    groundWeightSinceClean,
    groundWeightSinceMachineClean,
    groundWeightSinceFilterChange,
    shotCounterForever,
    shotCounterSinceClean,
    shotCounterSinceMachineClean,
    shotCounterSinceFilterChange,
    lastTimeMuehlenReinigungNTP,
    lastTimeKaffeemReinigungNTP,
    lastTimeFilterWechselNTP);
  coffeeStorageLoadSiebtraegerNames(preferences, siebtraeger, SIEBTRAEGER_COUNT);
  normaliseSiebtraegerNamesForHmi();
  initGrinderProfilePreview();
  displayTimeoutMinutes = normaliseDisplayTimeoutMinutes(coffeeStorageLoadDisplayTimeoutMinutes(preferences, DISPLAY_TIMEOUT_DEFAULT_MINUTES));
  delayTimeDisplayOff = static_cast<unsigned long>(displayTimeoutMinutes) * 60000UL;
  coffeeStorageLoadMaintenanceSettings(
    preferences,
    delayTimeKaffeemReinigung,
    delayTimeMuehlenReinigung,
    delayTimeFilterWechsel,
    maintenanceKaffeemEnabled,
    maintenanceMuehleEnabled,
    maintenanceFilterEnabled);
  debug("Nonvolatile Storage (NVS) initialized = ");
  debugln(nvsInitialised);

  // #######################
  // Rotary encoder section of setup
  // #######################
  	//we must initialize rotary encoder
	rotaryEncoder.begin();
	rotaryEncoder.setup(readEncoderISR);
	//set boundaries and if values should cycle or not
	//in this example we will set possible values between 0 and 1000;
	//bool circleValues = true;
	//rotaryEncoder.setBoundaries(0, 1000, circleValues); //minValue, maxValue, circleValues true|false (when max go to min and vice versa)

	/*Rotary acceleration introduced 25.2.2021.
   * in case range to select is huge, for example - select a value between 0 and 1000 and we want 785
   * without accelerateion you need long time to get to that number
   * Using acceleration, faster you turn, faster will the value raise.
   * For fine tuning slow down.
   */
	//rotaryEncoder.disableAcceleration(); //acceleration is now enabled by default - disable if you dont need it
	rotaryEncoder.setAcceleration(250); //or set the value - larger number = more accelearation; 0 or 1 means disabled acceleration
  pinMode(rotarySW, INPUT_PULLUP);
  grinderEncoderButton.reset(digitalRead(rotarySW) == LOW, millis());
  
  pinMode(buttonMiddle, INPUT_PULLUP);
  pinMode(buttonRight, INPUT_PULLUP);
  grinderTopupHoldButton.reset(digitalRead(buttonRight) == LOW, millis());
  // Der SSR-Ausgang wurde bereits zu Beginn von setup() auf AUS gesetzt.

  syncSiebtraegerMenuItems();
  //menuItemsOfPage[3][1]  = siebtraeger[selectedST];
  //menuItemsOfPage[7][0]  = siebtraeger[selectedST];
  //menuItemsOfPage[8][0]  = siebtraeger[selectedST];
  //menuItemsOfPage[9][0]  = siebtraeger[selectedST];
  //menuItemsOfPage[10][0] = siebtraeger[selectedST];

  oldsetWeightST[0] = setWeightST[0];
  oldsetWeightST[1] = setWeightST[1];
  oldsetWeightST[2] = setWeightST[2];
  oldsetWeightST[3] = setWeightST[3];

  pageID = 0;
  scaleUiMode = SCALE_UI_MODE_SINGLE_DOSE;
  encoderPos = 2;
  oldEncPos = 2;
  encoderPosChanged = true;

  loadCellInitializing = true;
  LoadCell.begin();
  LoadCell.start(2000, true);                      // true: Wird am Anfang tariert.   
  LoadCell.setCalFactor(calFactor);
  loadCellInitializing = false;
  coffeeShotSessionReset();
  resetShotWeightFilter(0.0f);

  WiFi.disconnect(true, true);
  WiFi.onEvent(WiFiStationConnected, WiFiEvent_t::ARDUINO_EVENT_WIFI_STA_CONNECTED);
  WiFi.onEvent(WiFiGotIP, WiFiEvent_t::ARDUINO_EVENT_WIFI_STA_GOT_IP);
  WiFi.onEvent(WiFiStationDisconnected, WiFiEvent_t::ARDUINO_EVENT_WIFI_STA_DISCONNECTED);

  initWiFi();
  debugln("Wifi Initialisiert");
  //initWebSocket();
  initWebServer();
  debugln("Webserver initialisert");
  //init and get the time
  configTime(0, 0, NTP_SERVER);
  // See https://github.com/nayarsystems/posix_tz_db/blob/master/zones.csv for Timezone codes for your region
  setenv("TZ", TZ_INFO, 1);
  printLocalTime();
  if (WiFi.status() != WL_CONNECTED) RefreshTFTWLANDisconnected();
  if (WiFi.status() == WL_CONNECTED) RefreshTFTWLANConnected(wifiSignalLevelFromRssi(WiFi.RSSI()));
  
  pageEntered = true;
  
  
}


void loop(void)
{ 
  // B4c.2b: keep the previous output decision during normal loop work.
  // Forcing HIGH at every iteration would pulse an eventual real SSR.
  // Async aborts/OTA still latch HIGH immediately in the output driver.
  coffeeWebLoop();
  coffeeWifiLoop();
  coffeeOtaLoop();
  //ws.cleanupClients();
  rotaryMenu();
  // Publish an immediate snapshot after the Encoder may have started a cycle.
  publishGrinderWebSafetySnapshot();
  // WebSocket callbacks only set this flag. Process the fault here on the
  // single loop task, before feeding further HX711 data.
  if (grinderWebAbortRequested.exchange(false, std::memory_order_acq_rel)) {
    if (grinderCycleGate.requestSafetyAbort()) {
      Serial.println("[GBW B4a.4] WebUI safety abort applied (SSR OFF)");
    }
    publishGrinderWebSafetySnapshot();
  }
  const bool newLoadCellData = LoadCell.update();
  actualWeight = LoadCell.getData();
  if (newLoadCellData) {
    updateShotWeightFilter(actualWeight);
    grinderWeightStability.onSample(actualWeight, millis());
  }
  updateScaleUiModeFromHmiPage();
  const uint32_t nowLoopMs = millis();
  serviceGrinderProfilePreview(newLoadCellData, nowLoopMs);
  // Mode/page/target changes must abort a started run. This is independent
  // of the detector's (possibly later) readiness transition.
  const auto cycleStateBeforeTick = grinderCycleGate.state();
  if ((cycleStateBeforeTick == GrinderController::State::Grinding ||
       cycleStateBeforeTick == GrinderController::State::ManualTopup ||
       cycleStateBeforeTick == GrinderController::State::Settling) &&
      (pageID != 0 || scaleUiMode != SCALE_UI_MODE_SINGLE_DOSE ||
       webWizardActive || isShotArmedOrRunningNow() ||
       grinderTargetSyncPending ||
       grinderProfilePreview.selectedProfile() != selectedST)) {
    grinderCycleGate.requestSafetyAbort();
    Serial.println("[GBW B4a.3b] Safety abort: context changed (SSR OFF)");
  }
  // Always service B1 timeouts, including loops without a new HX711 sample.
  // millis() is read again: detector-owned tare may be blocking.
  grinderCycleGate.tick(millis());
  publishGrinderWebSafetySnapshot();
  // B4g.1: the independent output guard is the only path to the SSR driver.
  // The physical build requires an explicit flag and a live supervisor.
  const bool otaMotorInhibit = coffeeOtaMotorInhibitRequested();
  const bool grinderOutputContextValid =
      pageID == 0 && displayOff == 0 &&
      scaleUiMode == SCALE_UI_MODE_SINGLE_DOSE &&
      !webWizardActive && !loadCellInitializing &&
      !isShotArmedOrRunningNow() && !grinderTargetSyncPending &&
      grinderProfilePreview.selectedProfile() == selectedST &&
      grinderProfilePreview.readyToGrind();
  GrinderOutputGuard::Inputs outputInputs;
  outputInputs.logicRequest = grinderCycleGate.logicRunning();
  outputInputs.manualTopup =
      grinderCycleGate.state() == GrinderController::State::ManualTopup;
  outputInputs.contextValid = grinderOutputContextValid;
  outputInputs.sensorFresh = grinderWeightStability.hasFreshSample(millis());
  outputInputs.webAbortPending =
      grinderWebAbortRequested.load(std::memory_order_acquire);
  outputInputs.otaOrRebootPending = otaMotorInhibit;
  grinderOutputGuard.observe(outputInputs, millis());
  if (grinderOutputGuard.faultLatched() && grinderCycleGate.logicRunning()) {
    grinderCycleGate.requestSafetyAbort();
    publishGrinderWebSafetySnapshot();
  }
  if (grinderCycleGate.state() == GrinderController::State::Idle &&
      grinderProfilePreview.state() == GrinderProfileDetector::State::WaitVessel) {
    if (!grinderWebAbortRequested.load(std::memory_order_acquire) &&
        grinderOutputGuard.clearAfterUnprepared(true, true, otaMotorInhibit)) {
      grinderRelayRearmAfterUnprepared();
    }
  }
  grinderRelayApplyGuard(grinderOutputGuard); // OFF-only unless bench/physical explicitly enabled.
  static bool previousOutputCandidate = false;
  static GrinderOutputGuard::Reason previousOutputReason =
      GrinderOutputGuard::Reason::NoRequest;
  if (grinderOutputGuard.permitted() != previousOutputCandidate ||
      grinderOutputGuard.reason() != previousOutputReason) {
    previousOutputCandidate = grinderOutputGuard.permitted();
    previousOutputReason = grinderOutputGuard.reason();
    Serial.printf("[GBW B4g.1] wouldPermit=%d inhibit=%u (SSR output guarded)\n",
                  previousOutputCandidate ? 1 : 0,
                  static_cast<unsigned>(previousOutputReason));
  }
  static GrinderController::State lastGrinderSimulationState = GrinderController::State::Idle;
  if (grinderCycleGate.state() != lastGrinderSimulationState) {
    lastGrinderSimulationState = grinderCycleGate.state();
    Serial.printf("[GBW B4a.3b] state=%u reason=%u weight=%.2f target=%.2f "
                  "logicMotorRequest=%d (logical request, SSR guarded)\n",
                  static_cast<unsigned>(lastGrinderSimulationState),
                  static_cast<unsigned>(grinderCycleGate.stopReason()),
                  static_cast<double>(grinderCycleGate.lastWeightG()),
                  static_cast<double>(grinderCycleGate.targetG()),
                  grinderCycleGate.logicRunning() ? 1 : 0);
    if (lastGrinderSimulationState == GrinderController::State::Complete &&
        grinderCycleGate.stopReason() == GrinderController::StopReason::TargetReached) {
      Serial.printf("[GBW B4b.1] settled profile=%d latency=%.2f g (RAM only, SSR OFF)\n",
                    grinderProfilePreview.selectedProfile() + 1,
                    static_cast<double>(grinderCycleGate.latencyG()));
    }
    refreshGrinderPreparationOnHmi();
  }
#if GRINDER_WEIGHT_MONITOR_LOG
  if (nowLoopMs - lastGrinderWeightLogMs >= 2000UL) {
    lastGrinderWeightLogMs = nowLoopMs;
    const bool fresh = grinderWeightStability.hasFreshSample(nowLoopMs);
    if (fresh) {
      Serial.printf("[GBW B3a] weight=%.2f g fresh=1 stable=%d quiet_samples=%u\n",
                    static_cast<double>(grinderWeightStability.lastWeightG()),
                    grinderWeightStability.isStable(nowLoopMs) ? 1 : 0,
                    static_cast<unsigned>(grinderWeightStability.quietSampleCount()));
    } else {
      Serial.println("[GBW B3a] weight=invalid fresh=0 stable=0");
    }
    // Logical request only; the independent output guard controls GPIO16.
    Serial.printf("[GBW B4a.3b] state=%u gateWeight=%.2f g fresh=%d stable=%d "
                  "ready=%d profile=%d target=%.1f g consumed=%d "
                  "motorRequest=%d (logical request, SSR guarded)\n",
                  static_cast<unsigned>(grinderCycleGate.state()),
                  static_cast<double>(grinderCycleGate.lastWeightG()),
                  fresh ? 1 : 0,
                  grinderWeightStability.isStable(nowLoopMs) ? 1 : 0,
                  grinderProfilePreview.readyToGrind() ? 1 : 0,
                  grinderProfilePreview.selectedProfile() + 1,
                  static_cast<double>(grinderProfilePreview.selectedTargetG()),
                  grinderCycleGate.cycleConsumed() ? 1 : 0,
                  grinderCycleGate.logicRunning() ? 1 : 0);
  }
#endif
  tickShotSession(nowLoopMs);
  serviceSingleDoseAutomationResume(nowLoopMs);
  tickBleScale(nowLoopMs);
  updateCoffeeAppStateFromGlobals();
  checkHmiWifiSetupSaved();
  const unsigned long nowWebMs = millis();
  const float webWeightDelta = actualWeight - lastWebBroadcastWeightG;
  const bool webWeightChanged = !hasWebBroadcastWeight ||
    webWeightDelta > WEB_STATE_WEIGHT_BROADCAST_DELTA_G ||
    webWeightDelta < -WEB_STATE_WEIGHT_BROADCAST_DELTA_G;
  const bool shotTelemetryActive = appState.shot.armed || appState.shot.running;
  const bool fullStateDue =
    nowWebMs - lastWebStateBroadcastMs >= WEB_STATE_FULL_BROADCAST_INTERVAL_MS;
  const bool normalWeightStateDue = !shotTelemetryActive && webWeightChanged &&
    nowWebMs - lastWebWeightBroadcastMs >= WEB_STATE_WEIGHT_BROADCAST_MIN_INTERVAL_MS;
  const bool shotTelemetryDue = shotTelemetryActive &&
    nowWebMs - lastWebShotTelemetryBroadcastMs >= WEB_STATE_SHOT_BROADCAST_INTERVAL_MS;

  if (coffeeWebHasClients())
  {
    if (fullStateDue || normalWeightStateDue)
    {
      lastWebStateBroadcastMs = nowWebMs;
      lastWebShotTelemetryBroadcastMs = nowWebMs;
      lastWebWeightBroadcastMs = nowWebMs;
      lastWebBroadcastWeightG = actualWeight;
      hasWebBroadcastWeight = true;
      coffeeWebBroadcastState(appState);
    }
    else if (shotTelemetryDue)
    {
      lastWebShotTelemetryBroadcastMs = nowWebMs;
      coffeeWebBroadcastShotTelemetry(appState);
    }
  }
  
  
  //if (LoadCell.update()) newLoadCellDataReady = true;
  //if (newLoadCellDataReady)
  //  {
if (millis() - lastTimeTFTActualWeight >= delayTimeTFTActualWeight)
  {
      
    stringifyActualWeight();
    if (actualWeightDisplayed[pageID] == 1 &&
        !(pageID == 0 && isShotRunningNow()) &&
        oldActualWeightAsString != actualWeightAsString)
      {
        RefreshTFTActualWeight();
        oldActualWeightAsString = actualWeightAsString;
      }
    lastTimeTFTActualWeight = millis();
  }
 

  
  // B3d: do NOT run the Legacy Single-Dose Autodetect() in parallel.
  // All automatic tara requests belong exclusively to the GBW detector.
  // GPIO16 remains OFF; the driver ignores even an approved request.
  saveGrindResult();
  //################################
  // Shot-Waage
  //#########################################
  if (pageID == 3 ){
    RefreshTFTShotPage();
  }
  if (pageID == 0 ){
    RefreshTFTShotBackgroundLock();
  }
  if (pageID == 11 || pageID == 17){
    RefreshTFTTimeToCleanMuehle();
  }
  if (pageID == 12 || pageID == 18){
    RefreshTFTTimeToCleanKaffeem();
  }
  if (pageID == 13 || pageID == 19){
    RefreshTFTTimeToChangeFilter();
  }

  
  RefreshTFTTime();
  
 if (WiFi.status() == WL_CONNECTED)
 {
  statuswlanConnected = 1;
  statuswlanSignalLevel = wifiSignalLevelFromRssi(WiFi.RSSI());
 }
 if (WiFi.status() != WL_CONNECTED)
 {
  statuswlanConnected = 0;
  statuswlanSignalLevel = 0;
 }
 if (statuswlanConnected == 1 &&
     (oldstatuswlanConnected != statuswlanConnected || oldstatuswlanSignalLevel != statuswlanSignalLevel))
 {
  RefreshTFTWLANConnected(statuswlanSignalLevel);
  oldstatuswlanConnected = statuswlanConnected;
  oldstatuswlanSignalLevel = statuswlanSignalLevel;
 }

 if (statuswlanConnected == 0 && oldstatuswlanConnected != statuswlanConnected)
 {
  RefreshTFTWLANDisconnected();
  oldstatuswlanConnected = statuswlanConnected;
  oldstatuswlanSignalLevel = 255;
 }

 if (displayOff == 0)
 {
  const CoffeeBleScaleStatus bleHeader = coffeeBleScaleStatus();
  if (!bleHeaderStatusInitialised ||
      bleHeader.started != oldBleStartedDisplayed ||
      bleHeader.advertising != oldBleAdvertisingDisplayed ||
      bleHeader.connected != oldBleConnectedDisplayed)
  {
    RefreshTFTBluetoothStatus();
  }

  const bool setupApActiveNow = coffeeWifiSetupApActive();
  if (!setupApHeaderStatusInitialised || setupApActiveNow != oldSetupApActiveDisplayed)
  {
    RefreshTFTSetupApStatus();
    if (pageID == PAGE_WIFI_NETWORK) {
      RefreshTFTDisplay();
      RefreshTFTCursor();
    }
  }
 }

//##############################################
// Warnungen
//##############################################
 bool timeAvailableForWarnings = readLocalTimeStable(timeinfo);
 if(!timeAvailableForWarnings){
    debugln("Time not available yet");
  }
 if (timeAvailableForWarnings)
  {
    epocheTimeStamp = time(&now);
    displayMuehleReinigen = maintenanceMuehleEnabled && (time(&now) - lastTimeMuehlenReinigungNTP > delayTimeMuehlenReinigung);
    displayKaffeemReinigen = maintenanceKaffeemEnabled && (time(&now) - lastTimeKaffeemReinigungNTP > delayTimeKaffeemReinigung);
    displayFilterwechseln = maintenanceFilterEnabled && (time(&now) - lastTimeFilterWechselNTP > delayTimeFilterWechsel);
  }
  anzahlWarnungen = 0;
  if (displayMuehleReinigen == 1) anzahlWarnungen++;
  if (displayKaffeemReinigen == 1) anzahlWarnungen++;
  if (displayFilterwechseln == 1) anzahlWarnungen++;

  if (!(pageID == 0 && isShotRunningNow()) && warnungenDisplayed[pageID] == 1 && anzahlWarnungen != oldanzahlWarnungenDisplayed)
  {
    RedrawTFTWarnungen();
    oldanzahlWarnungenDisplayed = anzahlWarnungen;
  }

  if (!(pageID == 0 && isShotRunningNow()) && warnungenDisplayed[pageID] == 1 && (displayMuehleReinigen == 1 && olddisplayMuehleReinigen == 0))
  {
    RedrawTFTWarnungen();
    olddisplayMuehleReinigen = 1;
  }
  if (!(pageID == 0 && isShotRunningNow()) && warnungenDisplayed[pageID] == 1 && (displayKaffeemReinigen == 1 && olddisplayKaffeemReinigen == 0))
  {
    RedrawTFTWarnungen();
    olddisplayKaffeemReinigen = 1;
  }
  if (!(pageID == 0 && isShotRunningNow()) && warnungenDisplayed[pageID] == 1 && (displayFilterwechseln == 1 && olddisplayFilterwechseln == 0))
  {
    RedrawTFTWarnungen();
    olddisplayFilterwechseln = 1;
  }
  if (!(pageID == 0 && isShotRunningNow()) && warnungenDisplayed[pageID] == 1 && (displayMuehleReinigen == 0 && olddisplayMuehleReinigen == 0) && (displayKaffeemReinigen == 0 && olddisplayKaffeemReinigen == 0) && (displayFilterwechseln == 0 && olddisplayFilterwechseln == 0))
  {
    RedrawTFTWarnungen();
    olddisplayMuehleReinigen = 1;
    olddisplayKaffeemReinigen = 1;
    olddisplayFilterwechseln = 1;
  }

  // Pages without warning rows are cleared when the page is drawn. Do not
  // repeatedly erase these coordinates here because page 3 uses them for
  // live Shot weight and flow values.

  // Display off and on

  if (delayTimeDisplayOff > 0 && millis() - lastActionAgainstDisplayOff >= delayTimeDisplayOff)
  {
    displayOff = 1;       
    DisplayOnOff();                                                      // Display wird wieder angestellt bei drücken der tasten oder drehen oder drücken des Encoders oder Auflegen oder Abheben des Siebträgers.
  }
   if (oldWeightDisplayOff - actualWeight <=-30 || oldWeightDisplayOff - actualWeight >= 30)
  {
    displayOff = 0;       
    DisplayOnOff();
    oldWeightDisplayOff = actualWeight;
    lastActionAgainstDisplayOff = millis();
  }
}
// TFT Pin check
#if PIN_LCD_WR  != TFT_WR || \
    PIN_LCD_RD  != TFT_RD || \
    PIN_LCD_CS    != TFT_CS   || \
    PIN_LCD_DC    != TFT_DC   || \
    PIN_LCD_RES   != TFT_RST  || \
    PIN_LCD_D0   != TFT_D0  || \
    PIN_LCD_D1   != TFT_D1  || \
    PIN_LCD_D2   != TFT_D2  || \
    PIN_LCD_D3   != TFT_D3  || \
    PIN_LCD_D4   != TFT_D4  || \
    PIN_LCD_D5   != TFT_D5  || \
    PIN_LCD_D6   != TFT_D6  || \
    PIN_LCD_D7   != TFT_D7  || \
    PIN_LCD_BL   != TFT_BL  || \
    TFT_BACKLIGHT_ON   != HIGH  || \
    170   != TFT_WIDTH  || \
    320   != TFT_HEIGHT
#error  "Error! Please make sure <User_Setups/Setup206_LilyGo_T_Display_S3.h> is selected in <TFT_eSPI/User_Setup_Select.h>"
#error  "Error! Please make sure <User_Setups/Setup206_LilyGo_T_Display_S3.h> is selected in <TFT_eSPI/User_Setup_Select.h>"
#error  "Error! Please make sure <User_Setups/Setup206_LilyGo_T_Display_S3.h> is selected in <TFT_eSPI/User_Setup_Select.h>"
#error  "Error! Please make sure <User_Setups/Setup206_LilyGo_T_Display_S3.h> is selected in <TFT_eSPI/User_Setup_Select.h>"
#endif

#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5,0,0)
#error  "The current version is not supported for the time being, please use a version below Arduino ESP32 3.0"
#endif

/***************************************************
  Original sketch text:

  This is an example sketch for the Adafruit 2.2" SPI display.
  This library works with the Adafruit 2.2" TFT Breakout w/SD card
  ----> http://www.adafruit.com/products/1480

  Check out the links above for our tutorials and wiring diagrams
  These displays use SPI to communicate, 4 or 5 pins are required to
  interface (RST is optional)
  Adafruit invests time and resources providing this open source code,
  please support Adafruit and open-source hardware by purchasing
  products from Adafruit!

  Written by Limor Fried/Ladyada for Adafruit Industries.
  MIT license, all text above must be included in any redistribution
 ****************************************************/
