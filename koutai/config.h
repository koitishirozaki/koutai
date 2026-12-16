#pragma once

// ---------------------------------------------------------------------------
//  Koutai - configuration
//
//  This file contains NO secrets and is safe to commit and share.
//  Wi-Fi details and the admin password are never written in the code: you
//  enter them on the light's own web page, and they are stored on the light.
//  First power-up: join the "Koutai-Setup" Wi-Fi network from your phone,
//  create an admin password, then pick your Wi-Fi network.
//
//  Device name, timezone and strip power below are only first-boot defaults;
//  they can be changed later in the Settings tab.
// ---------------------------------------------------------------------------

// --- Wi-Fi -----------------------------------------------------------------
// Setup network created when the device has no Wi-Fi saved or can't join it.
// Password: 8+ characters, or "" for an open network. Even when open, nothing
// can be changed there without the admin password (except creating it the
// very first time).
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

// --- Admin login ---------------------------------------------------------------
// User name for the http://<device>/update page (not a secret). The password
// is created on the page at first setup and stored on the device; the same
// password protects the Settings tab and Arduino IDE network uploads.
// Until it exists, settings and firmware updates over Wi-Fi are locked.
#define ADMIN_USERNAME  "admin"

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

// Factory reset of the network settings. Set to true, upload over USB once,
// then set back to false and upload again: forgets the saved Wi-Fi, admin
// password, name, timezone and strip power, so the light starts the first-time
// setup again (e.g. if you forgot the admin password). It also turns the
// optional page login off. Schedules, messages and usage history are kept.
#define RESET_SAVED_NETWORK false

// Maximum number of schedule entries stored on the device (at most 18).
#define MAX_SCHEDULES   12

// --- Home Assistant (MQTT) ---------------------------------------------------
// Turned on and set up in Settings > Home Assistant (broker address, user and
// password are stored on the device). This is Home Assistant's MQTT discovery
// prefix; change it only if you changed it in Home Assistant too.
#define MQTT_DISCOVERY_PREFIX "homeassistant"
