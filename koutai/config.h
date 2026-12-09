#pragma once

// ---------------------------------------------------------------------------
//  Koutai - user configuration
//  Edit this file before uploading the sketch.
//
//  Wi-Fi, device name, timezone, admin password and strip power can also be
//  changed later from the web page (Settings tab). Once changed there, the
//  values saved on the device are used instead of the ones below.
// ---------------------------------------------------------------------------

// --- Wi-Fi -----------------------------------------------------------------
// Optional starting network. Leave as "" to set it up from your phone:
// if the device can't connect, it opens its own Wi-Fi network (SETUP_AP_NAME)
// where you pick your network from a list.
#define WIFI_SSID       "YOUR_WIFI_NAME"
#define WIFI_PASSWORD   "YOUR_WIFI_PASSWORD"

// Setup network created when the device can't join your Wi-Fi.
// Password: 8+ characters, or "" for an open network (changing settings
// still needs the admin password below).
#define SETUP_AP_NAME     "Koutai-Setup"
#define SETUP_AP_PASSWORD ""

// Seconds to wait for your Wi-Fi at power-up before opening the setup network.
// If an already-connected device loses Wi-Fi for WIFI_LOST_TIMEOUT_S, the setup
// network opens too, while it keeps retrying your Wi-Fi every 2 minutes.
#define WIFI_CONNECT_TIMEOUT_S 30
#define WIFI_LOST_TIMEOUT_S    120

// Network name. The page will also be reachable at http://koutai.local
// (works on Windows 10+, macOS, iOS, Linux and recent Android versions).
#define DEVICE_HOSTNAME "koutai"

// --- Admin password / firmware updates over Wi-Fi (OTA) -------------------
// Used by the Arduino IDE network upload, the http://<device>/update page and
// the Settings tab. CHANGE THE PASSWORD before the first upload.
// Allowed: 4-32 printable ASCII characters.
#define OTA_USERNAME    "admin"
#define OTA_PASSWORD    "change-me"

// --- LED output ------------------------------------------------------------
// GPIO that drives the MOSFET gate. 5 = D1 on NodeMCU / Wemos D1 mini.
// Good alternatives: 4 (D2), 14 (D5), 12 (D6), 13 (D7).
// Avoid 0 (D3), 2 (D4), 15 (D8): they affect boot.
#define LED_PIN         5

// The onboard LED lights when its pin is LOW, so it is inverted automatically.
// For an external strip, replace with true only if it turns ON when LOW
// (e.g. many relay modules, or a P-channel MOSFET high-side switch).
#define LED_ACTIVE_LOW  (LED_PIN == LED_BUILTIN)

// --- Dimming (PWM) -----------------------------------------------------------
// The pin must support PWM: 4 (D2), 5 (D1), 12 (D6), 13 (D7), 14 (D5).
// GPIO16 (D0) cannot dim.
// 1 kHz is flicker-free to the eye; raise to 2000-4000 if a phone camera
// shows banding. A range of 1023 gives smooth steps at low brightness.
#define PWM_FREQUENCY   1000
#define PWM_RANGE       1023

// Perceptual brightness correction, so 50% on the slider looks like half.
#define GAMMA           2.2f

// Smooth fade when switching on/off or changing brightness.
#define FADE_ENABLED    true

// Lowest level the Breathe effect dims down to (0.0 - 1.0 of the chosen
// brightness). 0.05 keeps a soft glow instead of going fully dark.
// (Ocean, Drift and Tide use the "Low" slider on the page instead.)
#define EFFECT_MIN_LEVEL 0.05f

// What to do after a power cut / reboot:
//   true  -> restore the last ON/OFF state (brightness is always remembered)
//   false -> always start OFF
#define RESTORE_STATE_ON_BOOT false

// --- Time (needed for schedules) --------------------------------------------
// POSIX timezone string. "<-03>3" = Brasilia time (UTC-3, no DST).
// Other examples: "EST5EDT,M3.2.0,M11.1.0" (New York),
//                 "CET-1CEST,M3.5.0,M10.5.0/3" (Central Europe).
#define TZ_INFO         "<-03>3"
#define NTP_SERVER_1    "a.st1.ntp.br"
#define NTP_SERVER_2    "pool.ntp.org"

// --- Usage statistics --------------------------------------------------------
// Power of the strip at 100% brightness, in watts (volts x amps).
// Your strip: 5 V x ~0.6 A = 3 W. Can also be changed in Settings.
#define STRIP_WATTS     3.0f

// How often usage statistics are saved to flash (minutes). Lower = less data
// lost on a power cut, but more flash wear. They are also saved every time
// the light is switched or a setting changes.
#define STATS_SAVE_MINUTES 60

// Set to true, upload once, then set back to false: forgets the Wi-Fi, name,
// timezone, password and strip power saved from the web page and goes back
// to the values in this file (e.g. if you forgot the admin password).
#define RESET_SAVED_NETWORK false

// Maximum number of schedule entries stored on the device.
#define MAX_SCHEDULES   12
