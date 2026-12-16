/*
  Koutai - ESP8266 LED strip web controller
  ---------------------------------------------
  - ON / OFF and brightness (PWM dimming through a logic-level MOSFET)
  - Effects: Solid, Breathe, Ocean waves, Drift, Tide, Sleep fade
  - Weekly schedules (time + days of week + action), synced with NTP
  - Countdown timer (turn ON or OFF when it ends)
  - Mobile-friendly web page served by the ESP8266 itself
  - Instant sync between all open pages (WebSocket on port 81)
  - Wi-Fi setup from a phone: opens a "Koutai-Setup" network when it
    can't connect, with a network list to pick from
  - Settings tab: Wi-Fi, device name, timezone, admin password, strip power
  - Activity log and usage statistics (hours on, estimated energy)
  - Backup / restore of schedules and settings to a file
  - Messages: saved words blinked in Morse code (e.g. "COFFEE")
  - Installs as an app on the phone's home screen (icon + manifest)
  - Firmware updates over Wi-Fi: Arduino IDE network port or /update page
  - Home Assistant (optional): MQTT with auto-discovery, set up in Settings

  Board: any ESP8266 (NodeMCU 1.0, Wemos D1 mini, ...)
  Core:  ESP8266 Arduino core 3.x (Boards Manager: "esp8266 by ESP8266 Community")
  Libraries (Library Manager): "WebSockets" by Markus Sattler,
                               "PubSubClient" by Nick O'Leary

  Configure the pin and defaults in config.h (it holds no secrets: Wi-Fi and
  the admin password are entered on the page and stored on the device).
*/

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>
#include <ESP8266HTTPUpdateServer.h>
#include <ArduinoOTA.h>
#include <DNSServer.h>
#include <WebSocketsServer.h>
#include <PubSubClient.h>
#include <EEPROM.h>
#include <time.h>
#include <stdarg.h>
#include <bearssl/bearssl_hash.h>
#include <libb64/cdecode.h>

#include "config.h"
#include "webpage.h"
#include "icons.h"

// Shown at the bottom of the page: handy to confirm an OTA update worked.
#define FW_VERSION "2.5.0"

// ---------------------------------------------------------------------------
//  Persistent data (emulated EEPROM, independent blocks with their own magic)
// ---------------------------------------------------------------------------
#define EEPROM_SIZE    1280  // grew from 1024 for MQTT; older blocks keep their place
#define ADDR_SETTINGS  0
#define ADDR_AUTH      160   // page login; Settings must stay below this
#define ADDR_NET       256
#define ADDR_STATS     512
#define ADDR_MSGS      704
#define ADDR_MQTT      1024
#define STATS_DAYS     14
#define MAX_MSGS       8
#define MSG_LEN        32
#define LOG_SIZE       40

static const uint32_t SETTINGS_MAGIC = 0x48494B06;  // bump when layout changes
static const uint32_t NET_MAGIC      = 0x4E455401;
static const uint32_t STATS_MAGIC    = 0x53544101;
static const uint32_t MSGS_MAGIC     = 0x4D534701;
static const uint32_t AUTH_MAGIC     = 0x4C4F4701;
static const uint32_t MQTT_MAGIC     = 0x4D515401;

struct Schedule {
  uint8_t used;        // slot occupied
  uint8_t enabled;     // active (user can pause without deleting)
  uint8_t hour;        // 0..23
  uint8_t minute;      // 0..59
  uint8_t days;        // bit0 = Sunday ... bit6 = Saturday
  uint8_t action;      // 0 = turn off, 1 = turn on
  uint8_t brightness;  // 1..100 (used when action = on)
  uint8_t effect;      // EFFECT_* (used when action = on)
};

enum Effect : uint8_t {
  EFFECT_SOLID = 0,
  EFFECT_BREATHE,
  EFFECT_OCEAN,
  EFFECT_DRIFT,
  EFFECT_TIDE,
  EFFECT_SLEEP,     // fades to off over `speed` minutes, then switches OFF
  EFFECT_COUNT
};
const char *const FX_NAMES[EFFECT_COUNT] = {
  "Solid", "Breathe", "Ocean waves", "Drift", "Tide", "Sleep fade"
};

struct Settings {
  uint32_t magic;
  uint8_t  isOn;
  uint8_t  brightness;  // 1..100
  uint8_t  effect;      // EFFECT_*
  uint8_t  speed;       // 1..100 (Sleep fade: duration in minutes, 1..60)
  uint8_t  low;         // 1..100, lowest level for Ocean / Drift / Tide (%)
  uint8_t  reserved[3];
  Schedule schedules[MAX_SCHEDULES];
};

// Values changeable from the Settings tab (defaults come from config.h).
struct NetConfig {
  uint32_t magic;
  char     ssid[33];
  char     pass[65];
  char     hostname[32];
  char     tz[64];
  char     adminPass[33];
  uint8_t  pad;
  uint16_t stripDeciWatts;  // strip power at 100%, in 0.1 W
};

struct DayStat {
  uint32_t day;    // YYYYMMDD (local time), 0 = empty
  uint32_t onSec;  // seconds the strip was lit
  float    wh;     // estimated energy, watt-hours
};

struct Stats {
  uint32_t magic;
  uint32_t totalOnSec;
  float    totalWh;
  DayStat  days[STATS_DAYS];  // [0] = most recent day
};

// Optional login for the Control page (Settings > Page login). Off by default.
// The password is kept only as a salted, repeated SHA-256 hash. `key` is the
// value of the "kt" cookie handed out at sign-in; making a new one signs every
// device out.
struct AuthConfig {
  uint32_t magic;
  uint8_t  enabled;
  uint8_t  hasPw;
  uint8_t  pad[2];
  char     user[24];
  uint8_t  salt[16];
  uint8_t  hash[32];
  uint8_t  key[16];
};

static_assert(ADDR_SETTINGS + sizeof(Settings) <= ADDR_AUTH, "Settings too big (lower MAX_SCHEDULES)");
static_assert(ADDR_AUTH + sizeof(AuthConfig) <= ADDR_NET, "AuthConfig too big");
static_assert(ADDR_NET + sizeof(NetConfig) <= ADDR_STATS, "NetConfig too big");
// Saved Morse messages ("Messages" card on the Control tab).
struct Messages {
  uint32_t magic;
  uint16_t unitMs;   // length of one Morse "dot", in ms
  uint8_t  repeat;   // 1..10 plays, 0 = until stopped
  uint8_t  pad;
  char     text[MAX_MSGS][MSG_LEN];   // empty string = free slot
};

static_assert(ADDR_STATS + sizeof(Stats) <= ADDR_MSGS, "Stats too big");
static_assert(ADDR_MSGS + sizeof(Messages) <= ADDR_MQTT, "Messages too big");

// Home Assistant link over MQTT (Settings > Home Assistant). Off by default.
struct MqttConfig {
  uint32_t magic;
  uint8_t  enabled;
  uint8_t  pad;
  uint16_t port;
  char     host[64];   // broker IP or DNS name (.local names don't resolve here)
  char     user[32];
  char     pass[64];
};
static_assert(ADDR_MQTT + sizeof(MqttConfig) <= EEPROM_SIZE, "MqttConfig too big");

Settings  settings;
AuthConfig auth;
NetConfig net;
Stats     stats;
Messages  msgs;
MqttConfig mqttCfg;

ESP8266WebServer        server(80);
ESP8266HTTPUpdateServer httpUpdater;
WebSocketsServer        webSocket(81);
DNSServer               dns;
bool otaStarted = false;
bool otaConfigured = false;   // OTA stays off until an admin password exists
void enableOta();

// Saving is deferred so dragging the slider doesn't wear out the flash.
bool     savePending = false;
uint32_t saveDueMs   = 0;
bool     statsDirty  = false;
uint32_t lastStatsSaveMs = 0;
uint32_t pendingOnSec = 0;   // usage counted before the clock was synced
float    pendingWh    = 0;

// Countdown timer (runtime only; not kept across reboots)
bool     timerActive = false;
uint32_t timerEndMs  = 0;
uint8_t  timerAction = 0;  // 0 = off, 1 = on

// Output / fade. Levels are perceptual (0..1, before gamma).
float    envLevel    = 0;   // ON/OFF envelope, fades 0 <-> 1
float    briLevel    = 1;   // brightness, fades towards the slider value
uint16_t currentDuty = 0;
uint32_t lastFrameMs = 0;
uint32_t effectStartMs = 0;

// Drift state: eases from one random level to the next
float    driftFrom = 1, driftTo = 1;
uint32_t driftStartMs = 0, driftDurMs = 0;
float    sleepStartLevel = 1;   // brightness when Sleep fade began

// Schedules / clock
int32_t lastScheduleMinute = -1;
bool    clockWasValid = false;

// Live updates
bool     statePending = false;
uint32_t lastBroadcastMs = 0;

// Home Assistant / MQTT link: 0 off, 1 connecting, 2 connected, 3 failing
uint8_t mqttStatus = 0;

// Pending restart (after changing name or password)
uint32_t restartAtMs = 0;

// ---------------------------------------------------------------------------
//  Activity log (RAM only: cleared on restart)
// ---------------------------------------------------------------------------
enum LogKind : uint8_t { LOG_SYSTEM, LOG_LIGHT, LOG_ADJUST };

struct LogEntry {
  uint32_t ms;     // millis() when it happened
  uint8_t  kind;
  char     msg[72];
};

LogEntry logBuf[LOG_SIZE];
uint8_t  logHead = 0;    // next slot to write
uint8_t  logCount = 0;
uint32_t logSeq = 0;     // increases on every change (pages refetch when it moves)
char     lastAdjustSrc[24] = "";

void notifyState() { statePending = true; }

void addLogV(uint8_t kind, bool coalesce, const char *fmt, va_list ap) {
  LogEntry *e;
  uint8_t last = (logHead + LOG_SIZE - 1) % LOG_SIZE;
  if (coalesce && logCount && logBuf[last].kind == kind && millis() - logBuf[last].ms < 15000) {
    e = &logBuf[last];   // e.g. dragging the slider: update the last line instead
  } else {
    e = &logBuf[logHead];
    logHead = (logHead + 1) % LOG_SIZE;
    if (logCount < LOG_SIZE) logCount++;
  }
  e->ms = millis();
  e->kind = kind;
  vsnprintf(e->msg, sizeof(e->msg), fmt, ap);
  logSeq++;
  Serial.printf("[log] %s\n", e->msg);
  notifyState();
}

void addLog(uint8_t kind, const char *fmt, ...) {
  va_list ap; va_start(ap, fmt); addLogV(kind, false, fmt, ap); va_end(ap);
}

// Same, but merges into the previous line if it's the same kind and recent.
void addLogMerge(uint8_t kind, bool merge, const char *fmt, ...) {
  va_list ap; va_start(ap, fmt); addLogV(kind, merge, fmt, ap); va_end(ap);
}

// Appends ", <text>" to a small buffer (used to build log lines).
void appendPart(char *buf, size_t size, const char *fmt, ...) {
  size_t n = strlen(buf);
  if (n && n + 2 < size) { strcat(buf, ", "); n += 2; }
  if (n >= size - 1) return;
  va_list ap; va_start(ap, fmt);
  vsnprintf(buf + n, size - n, fmt, ap);
  va_end(ap);
}

// ---------------------------------------------------------------------------
//  Storage
// ---------------------------------------------------------------------------
void copyStr(char *dst, size_t n, const char *src) {
  strncpy(dst, src, n - 1);
  dst[n - 1] = 0;
}

void netDefaults() {
  memset(&net, 0, sizeof(net));
  net.magic = NET_MAGIC;
  copyStr(net.hostname, sizeof(net.hostname), DEVICE_HOSTNAME);
  copyStr(net.tz, sizeof(net.tz), TZ_INFO);
  net.stripDeciWatts = (uint16_t)(STRIP_WATTS * 10 + 0.5f);
}

void authDefaults() {
  memset(&auth, 0, sizeof(auth));
  auth.magic = AUTH_MAGIC;
  ESP.random(auth.key, sizeof(auth.key));
}

void saveAll() {
  EEPROM.put(ADDR_SETTINGS, settings);
  EEPROM.put(ADDR_AUTH, auth);
  EEPROM.put(ADDR_NET, net);
  EEPROM.put(ADDR_STATS, stats);
  EEPROM.put(ADDR_MSGS, msgs);
  EEPROM.put(ADDR_MQTT, mqttCfg);
  EEPROM.commit();
  savePending = false;
  statsDirty = false;
  lastStatsSaveMs = millis();
  Serial.println(F("[cfg] saved"));
}

void loadAll() {
  EEPROM.begin(EEPROM_SIZE);
  bool dirty = false;

  EEPROM.get(ADDR_SETTINGS, settings);
  if (settings.magic != SETTINGS_MAGIC) {
    memset(&settings, 0, sizeof(settings));
    settings.magic = SETTINGS_MAGIC;
    settings.brightness = 100;
    settings.effect = EFFECT_SOLID;
    settings.speed = 50;
    settings.low = 30;
    dirty = true;
    Serial.println(F("[cfg] light settings: defaults"));
  }
  if (settings.brightness < 1 || settings.brightness > 100) settings.brightness = 100;
  if (settings.effect >= EFFECT_COUNT) settings.effect = EFFECT_SOLID;
  if (settings.speed < 1 || settings.speed > 100) settings.speed = 50;
  if (settings.low < 1 || settings.low > 100) settings.low = 30;
  if (!RESTORE_STATE_ON_BOOT) settings.isOn = 0;

  EEPROM.get(ADDR_NET, net);
  if (net.magic != NET_MAGIC || RESET_SAVED_NETWORK) {
    netDefaults();
    dirty = true;
    Serial.println(F("[cfg] network settings: from config.h"));
  }
  // Make sure every string is terminated even if flash held garbage.
  net.ssid[sizeof(net.ssid) - 1] = 0;
  net.pass[sizeof(net.pass) - 1] = 0;
  net.hostname[sizeof(net.hostname) - 1] = 0;
  net.tz[sizeof(net.tz) - 1] = 0;
  net.adminPass[sizeof(net.adminPass) - 1] = 0;
  if (!net.hostname[0]) copyStr(net.hostname, sizeof(net.hostname), DEVICE_HOSTNAME);
  if (!net.tz[0]) copyStr(net.tz, sizeof(net.tz), TZ_INFO);
  if (net.stripDeciWatts == 0 || net.stripDeciWatts > 2000) net.stripDeciWatts = (uint16_t)(STRIP_WATTS * 10 + 0.5f);

  // Login block: new on devices updated from older firmware (reads as "off").
  // RESET_SAVED_NETWORK also turns the login off and forgets it.
  EEPROM.get(ADDR_AUTH, auth);
  if (auth.magic != AUTH_MAGIC || RESET_SAVED_NETWORK) {
    authDefaults();
    dirty = true;
    Serial.println(F("[cfg] page login: off"));
  }
  auth.user[sizeof(auth.user) - 1] = 0;
  if (!auth.hasPw || !auth.user[0]) auth.enabled = 0;

  EEPROM.get(ADDR_STATS, stats);
  if (stats.magic != STATS_MAGIC) {
    memset(&stats, 0, sizeof(stats));
    stats.magic = STATS_MAGIC;
    dirty = true;
  }

  EEPROM.get(ADDR_MSGS, msgs);
  if (msgs.magic != MSGS_MAGIC) {
    memset(&msgs, 0, sizeof(msgs));
    msgs.magic = MSGS_MAGIC;
    msgs.unitMs = 250;
    msgs.repeat = 1;
    copyStr(msgs.text[0], MSG_LEN, "COFFEE");
    dirty = true;
  }
  for (uint8_t i = 0; i < MAX_MSGS; i++) msgs.text[i][MSG_LEN - 1] = 0;
  if (msgs.unitMs < 60 || msgs.unitMs > 1000) msgs.unitMs = 250;
  if (msgs.repeat > 10) msgs.repeat = 1;

  // MQTT block: new on devices updated from older firmware (reads as "off").
  EEPROM.get(ADDR_MQTT, mqttCfg);
  if (mqttCfg.magic != MQTT_MAGIC) {
    memset(&mqttCfg, 0, sizeof(mqttCfg));
    mqttCfg.magic = MQTT_MAGIC;
    mqttCfg.port = 1883;
    dirty = true;
  }
  mqttCfg.host[sizeof(mqttCfg.host) - 1] = 0;
  mqttCfg.user[sizeof(mqttCfg.user) - 1] = 0;
  mqttCfg.pass[sizeof(mqttCfg.pass) - 1] = 0;
  if (!mqttCfg.port) mqttCfg.port = 1883;
  if (!mqttCfg.host[0]) mqttCfg.enabled = 0;

  if (dirty) saveAll();
}

void requestSave() {
  savePending = true;
  saveDueMs = millis() + 3000;
  notifyState();
}

void handleSave() {
  if (savePending && (int32_t)(millis() - saveDueMs) >= 0) saveAll();
  else if (statsDirty && millis() - lastStatsSaveMs >= STATS_SAVE_MINUTES * 60000UL) saveAll();
}

// ---------------------------------------------------------------------------
//  Time helpers
// ---------------------------------------------------------------------------
bool timeIsValid() {
  return time(nullptr) > 1700000000;  // after Nov 2023 => NTP has synced
}

uint32_t todayKey() {
  time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);
  return (uint32_t)(t.tm_year + 1900) * 10000 + (t.tm_mon + 1) * 100 + t.tm_mday;
}

void applyTimezone() {
  configTime(net.tz, NTP_SERVER_1, NTP_SERVER_2);
}

// ---------------------------------------------------------------------------
//  Usage statistics
// ---------------------------------------------------------------------------
DayStat *todayStat() {
  if (!timeIsValid()) return nullptr;
  uint32_t key = todayKey();
  for (uint8_t i = 0; i < STATS_DAYS; i++)
    if (stats.days[i].day == key) return &stats.days[i];
  if (stats.days[0].day > key) return nullptr;   // clock went backwards: skip
  memmove(&stats.days[1], &stats.days[0], sizeof(DayStat) * (STATS_DAYS - 1));
  stats.days[0].day = key;
  stats.days[0].onSec = pendingOnSec;
  stats.days[0].wh = pendingWh;
  pendingOnSec = 0;
  pendingWh = 0;
  return &stats.days[0];
}

void tickStats() {
  static uint32_t last = 0;
  uint32_t now = millis();
  if (now - last < 1000) return;
  last = (now - last > 5000) ? now : last + 1000;
  if (currentDuty == 0) return;
  // Average current through PWM is proportional to the duty cycle.
  float wh = (net.stripDeciWatts / 10.0f) * ((float)currentDuty / PWM_RANGE) / 3600.0f;
  stats.totalOnSec++;
  stats.totalWh += wh;
  DayStat *d = todayStat();
  if (d) { d->onSec++; d->wh += wh; }
  else   { pendingOnSec++; pendingWh += wh; }
  statsDirty = true;
}

// ---------------------------------------------------------------------------
//  LED output
// ---------------------------------------------------------------------------
void writeDuty(uint16_t d) {
  analogWrite(LED_PIN, LED_ACTIVE_LOW ? (PWM_RANGE - d) : d);
}

// Period for the cyclic effects: speed 1 = slow, 100 = fast.
uint32_t effectPeriodMs(uint32_t slowest, uint32_t fastest) {
  return slowest - (uint32_t)((slowest - fastest) * (settings.speed - 1) / 99.0f);
}

uint32_t sleepDurationMs() {
  return (uint32_t)(settings.speed > 60 ? 60 : settings.speed) * 60000UL;
}

// Phase 0..1 of a repeating cycle of T ms.
static inline float cyc(uint32_t t, uint32_t T) { return (float)(t % T) / T; }

// Smooth 0 -> 1 -> 0 wave.
static inline float wave(float ph) { return (1.0f - cosf(ph * 2 * PI)) * 0.5f; }

// Multiplier 0..1 applied to the brightness by the current effect.
float effectFactor(uint32_t now) {
  uint32_t t = now - effectStartMs;
  // Floor for Ocean / Drift / Tide, as a fraction of the brightness slider.
  uint8_t loPct = settings.low < settings.brightness ? settings.low : settings.brightness;
  float lo = (float)loPct / settings.brightness;

  switch (settings.effect) {
    case EFFECT_BREATHE: {
      uint32_t T = effectPeriodMs(10000, 1500);
      return EFFECT_MIN_LEVEL + (1 - EFFECT_MIN_LEVEL) * wave(cyc(t, T));
    }
    case EFFECT_OCEAN: {
      // Three swells with unrelated periods: the pattern practically never repeats.
      uint32_t T = effectPeriodMs(14000, 3000);
      float w = 0.55f * sinf(cyc(t, T) * 2 * PI)
              + 0.30f * sinf(cyc(t, T * 61 / 100) * 2 * PI + 1.3f)
              + 0.15f * sinf(cyc(t, T * 37 / 100) * 2 * PI + 2.9f);
      w = (w + 1.0f) * 0.5f;          // -1..1 -> 0..1
      w = w * w * (3 - 2 * w);        // softer troughs and crests
      return lo + (1 - lo) * w;
    }
    case EFFECT_DRIFT: {
      if (driftDurMs == 0 || now - driftStartMs >= driftDurMs) {
        uint32_t base = effectPeriodMs(12000, 2500);
        driftFrom = driftTo;
        driftTo = random(0, 1001) / 1000.0f;
        driftStartMs = now;
        driftDurMs = base / 2 + random(base);   // irregular timing
      }
      float p = (float)(now - driftStartMs) / driftDurMs;
      float w = driftFrom + (driftTo - driftFrom) * (1.0f - cosf(p * PI)) * 0.5f;
      return lo + (1 - lo) * w;
    }
    case EFFECT_TIDE: {
      uint32_t T = effectPeriodMs(20000, 3000);
      return lo + (1 - lo) * wave(cyc(t, T));
    }
    case EFFECT_SLEEP: {
      uint32_t dur = sleepDurationMs();
      if (t >= dur) return 0.0f;
      return sleepStartLevel * (1.0f - (float)t / dur);
    }
    default:
      return 1.0f;
  }
}

// Ends Sleep fade: switch OFF and go back to Solid for the next time it's on.
void checkSleepFade() {
  if (settings.effect == EFFECT_SLEEP && settings.isOn &&
      millis() - effectStartMs >= sleepDurationMs()) {
    settings.effect = EFFECT_SOLID;
    settings.isOn = 0;
    envLevel = 0;   // already dark: no fade-out needed
    requestSave();
    addLog(LOG_LIGHT, "Turned OFF · Sleep fade finished");
  }
}

// ---------------------------------------------------------------------------
//  Morse messages
// ---------------------------------------------------------------------------
// International Morse code. Returns nullptr for characters it can't send.
const char *morseFor(char c) {
  switch (c) {
    case 'A': return ".-";     case 'B': return "-...";   case 'C': return "-.-.";
    case 'D': return "-..";    case 'E': return ".";      case 'F': return "..-.";
    case 'G': return "--.";    case 'H': return "....";   case 'I': return "..";
    case 'J': return ".---";   case 'K': return "-.-";    case 'L': return ".-..";
    case 'M': return "--";     case 'N': return "-.";     case 'O': return "---";
    case 'P': return ".--.";   case 'Q': return "--.-";   case 'R': return ".-.";
    case 'S': return "...";    case 'T': return "-";      case 'U': return "..-";
    case 'V': return "...-";   case 'W': return ".--";    case 'X': return "-..-";
    case 'Y': return "-.--";   case 'Z': return "--..";
    case '0': return "-----";  case '1': return ".----";  case '2': return "..---";
    case '3': return "...--";  case '4': return "....-";  case '5': return ".....";
    case '6': return "-....";  case '7': return "--...";  case '8': return "---..";
    case '9': return "----.";
    case '.': return ".-.-.-"; case ',': return "--..--"; case '?': return "..--..";
    case '!': return "-.-.--"; case '/': return "-..-.";  case '-': return "-....-";
    case '@': return ".--.-."; case '&': return ".-...";  case '=': return "-...-";
    case '+': return ".-.-.";  case ':': return "---..."; case '\'': return ".----.";
    default:  return nullptr;
  }
}

// Uppercases, trims and checks a message. Returns false if it's empty, too
// long or has a character Morse can't send.
bool normalizeMsg(const String &in, char *out, size_t outSize) {
  size_t n = 0;
  bool space = false;
  for (size_t i = 0; i < in.length(); i++) {
    char c = toupper((unsigned char)in[i]);
    if (c == ' ') { space = (n > 0); continue; }
    if (!morseFor(c)) return false;
    if (space) { if (n + 1 >= outSize) return false; out[n++] = ' '; space = false; }
    if (n + 1 >= outSize) return false;
    out[n++] = c;
  }
  out[n] = 0;
  return n > 0;
}

// Playback: the message is turned into a list of durations in "units":
// positive = light on (dot 1, dash 3), negative = dark (1 between symbols,
// 3 between letters, 7 between words, 10 before repeating).
int8_t   morseSeq[420];
uint16_t morseLen = 0, morseIdx = 0;
uint32_t morseStepMs = 0;
bool     morseActive = false, morseLit = false;
int8_t   morseLeft = 0;          // plays left, -1 = until stopped
char     morseText[MSG_LEN] = "";

bool buildMorse(const char *text) {
  morseLen = 0;
  for (const char *p = text; *p; p++) {
    if (*p == ' ') {
      if (morseLen && morseSeq[morseLen - 1] > 0) morseSeq[morseLen++] = -7;
      else if (morseLen) morseSeq[morseLen - 1] = -7;
      continue;
    }
    const char *code = morseFor(*p);
    if (!code) continue;
    if (morseLen && morseSeq[morseLen - 1] > 0) morseSeq[morseLen++] = -3;
    for (const char *s = code; *s; s++) {
      if ((size_t)morseLen + 3 >= sizeof(morseSeq)) return morseLen > 0;
      if (s != code) morseSeq[morseLen++] = -1;
      morseSeq[morseLen++] = (*s == '.') ? 1 : 3;
    }
  }
  if (!morseLen) return false;
  if (morseSeq[morseLen - 1] > 0) morseSeq[morseLen++] = -10;
  else morseSeq[morseLen - 1] = -10;
  return true;
}

void stopMorse(const char *why) {
  if (!morseActive) return;
  morseActive = false;
  if (why) addLog(LOG_SYSTEM, "Message stopped · %s", why);
  notifyState();
}

void startMorse(const char *text, int repeat, const char *source) {
  if (!buildMorse(text)) return;
  copyStr(morseText, sizeof(morseText), text);
  morseIdx = 0;
  morseStepMs = millis();
  morseLit = morseSeq[0] > 0;
  morseLeft = repeat == 0 ? -1 : repeat;
  morseActive = true;
  addLog(LOG_LIGHT, "Message \"%s\" in Morse · %s", text, source);
  notifyState();
}

void tickMorse() {
  if (!morseActive) return;
  uint32_t dur = (uint32_t)abs(morseSeq[morseIdx]) * msgs.unitMs;
  if (millis() - morseStepMs < dur) return;
  morseStepMs += dur;
  if (++morseIdx >= morseLen) {
    morseIdx = 0;
    if (morseLeft > 0 && --morseLeft == 0) { stopMorse(nullptr); return; }
  }
  morseLit = morseSeq[morseIdx] > 0;
}

// Called every loop: renders the effect and fades ON/OFF and brightness.
void updateOutput() {
  uint32_t now = millis();
  if (now - lastFrameMs < 10) return;
  lastFrameMs = now;

  float envTarget = settings.isOn ? 1.0f : 0.0f;
  float briTarget = settings.brightness / 100.0f;
  if (FADE_ENABLED) {
    envLevel += (envTarget - envLevel) * 0.10f;
    briLevel += (briTarget - briLevel) * 0.12f;
    if (fabsf(envTarget - envLevel) < 0.002f) envLevel = envTarget;
    if (fabsf(briTarget - briLevel) < 0.002f) briLevel = briTarget;
  } else {
    envLevel = envTarget;
    briLevel = briTarget;
  }

  // A Morse message takes over the light (crisp on/off at the set
  // brightness) and hands it back exactly as it was when it ends.
  float level = morseActive ? (morseLit ? briLevel : 0.0f)
                            : envLevel * briLevel * effectFactor(now);
  uint16_t d = 0;
  if (level > 0.0005f) {
    d = (uint16_t)(powf(level, GAMMA) * PWM_RANGE + 0.5f);
    if (d < 1) d = 1;
    if (d > PWM_RANGE) d = PWM_RANGE;
  }
  if (d != currentDuty) { currentDuty = d; writeDuty(d); }
}

void restartEffect() {
  effectStartMs = millis();
  driftDurMs = 0;
  driftTo = 1;
  sleepStartLevel = 1;
}

// on: 0/1, -1 = unchanged. brightness 1..100, effect 0..EFFECT_COUNT-1,
// speed 1..100, low 1..100; -1 = unchanged for each.
// `source` is shown in the activity log, e.g. "Schedule #2" or "web 192.168.0.5".
void setLight(int on, int brightness, const char *source, int effect = -1, int speed = -1, int low = -1) {
  char parts[64] = "";
  bool major = false;   // on/off or effect change: always a new log line
#define add(...) appendPart(parts, sizeof(parts), __VA_ARGS__)

  if ((on == 0 || on == 1) && settings.isOn != on) {
    settings.isOn = on;
    if (on) restartEffect();   // e.g. Sleep fade restarts from full
    add("%s", on ? "Turned ON" : "Turned OFF");
    major = true;
  }
  if (brightness >= 1 && brightness <= 100 && brightness != settings.brightness) {
    settings.brightness = brightness;
    add("brightness %d%%", brightness);
  }
  if (effect >= 0 && effect < EFFECT_COUNT && effect != settings.effect) {
    // Sleep fade starts from whatever is lit right now, without a jump.
    float from = (settings.isOn && envLevel > 0) ? effectFactor(millis()) * envLevel : 1.0f;
    settings.effect = effect;
    restartEffect();
    if (effect == EFFECT_SLEEP) sleepStartLevel = from;
    add("effect %s", FX_NAMES[effect]);
    major = true;
  }
  if (speed >= 1 && speed <= 100 && speed != settings.speed) {
    settings.speed = speed;
    if (settings.effect == EFFECT_SLEEP) {   // new duration: restart from current level
      float from = settings.isOn ? effectFactor(millis()) : 1.0f;
      restartEffect();
      sleepStartLevel = from;
      add("fade duration %d min", speed > 60 ? 60 : speed);
    } else {
      add("speed %d", speed);
    }
  }
  if (low >= 1 && low <= 100 && low != settings.low) {
    settings.low = low;
    add("low %d%%", low);
  }
#undef add
  if (!parts[0]) return;

  parts[0] = toupper(parts[0]);
  requestSave();
  if (major) {
    addLog(LOG_LIGHT, "%s · %s", parts, source);
  } else {
    // Slider drags from the same place merge into one line.
    bool same = strncmp(lastAdjustSrc, source, sizeof(lastAdjustSrc) - 1) == 0;
    copyStr(lastAdjustSrc, sizeof(lastAdjustSrc), source);
    addLogMerge(LOG_ADJUST, same, "%s · %s", parts, source);
  }
}

// ---------------------------------------------------------------------------
//  Schedules / timer
// ---------------------------------------------------------------------------
void checkClock() {
  bool v = timeIsValid();
  if (v && !clockWasValid) {
    addLog(LOG_SYSTEM, "Clock synced with the internet");
    lastScheduleMinute = -1;
  }
  clockWasValid = v;
}

void checkSchedules() {
  if (!timeIsValid()) return;
  time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);

  int32_t minuteKey = (int32_t)(t.tm_year * 366 + t.tm_yday) * 1440 + t.tm_hour * 60 + t.tm_min;
  if (minuteKey == lastScheduleMinute) return;
  lastScheduleMinute = minuteKey;

  for (uint8_t i = 0; i < MAX_SCHEDULES; i++) {
    const Schedule &s = settings.schedules[i];
    if (!s.used || !s.enabled) continue;
    if (!(s.days & (1 << t.tm_wday))) continue;
    if (s.hour != t.tm_hour || s.minute != t.tm_min) continue;
    char src[24];
    snprintf(src, sizeof(src), "Schedule %02u:%02u", s.hour, s.minute);
    if (s.action) setLight(1, s.brightness, src, s.effect);
    else          setLight(0, -1, src);
  }
}

void checkTimer() {
  if (timerActive && (int32_t)(millis() - timerEndMs) >= 0) {
    timerActive = false;
    notifyState();
    setLight(timerAction ? 1 : 0, -1, "Timer");
  }
}

// ---------------------------------------------------------------------------
//  JSON helpers
// ---------------------------------------------------------------------------
void jsonStr(String &j, const char *s) {
  j += '"';
  for (; *s; s++) {
    char c = *s;
    if (c == '"' || c == '\\') { j += '\\'; j += c; }
    else if ((uint8_t)c < 0x20) { char b[8]; snprintf(b, sizeof(b), "\\u%04x", c); j += b; }
    else j += c;
  }
  j += '"';
}

const char *netModeName();

String buildState() {
  String j;
  j.reserve(1700);
  j += F("{\"on\":");
  j += settings.isOn ? F("true") : F("false");
  j += F(",\"brightness\":");  j += settings.brightness;
  j += F(",\"effect\":");      j += settings.effect;
  j += F(",\"speed\":");       j += settings.speed;
  j += F(",\"low\":");         j += settings.low;
  if (settings.effect == EFFECT_SLEEP && settings.isOn) {
    uint32_t el = millis() - effectStartMs, dur = sleepDurationMs();
    j += F(",\"sleepLeft\":");
    j += (unsigned long)(el >= dur ? 0 : (dur - el + 999) / 1000);
  }

  bool tv = timeIsValid();
  j += F(",\"timeValid\":");
  j += tv ? F("true") : F("false");
  if (tv) {
    time_t now = time(nullptr);
    struct tm t;
    localtime_r(&now, &t);
    j += F(",\"clock\":");  j += (long)(t.tm_hour * 3600 + t.tm_min * 60 + t.tm_sec);
    j += F(",\"wday\":");   j += t.tm_wday;
  }

  j += F(",\"timer\":{\"active\":");
  j += timerActive ? F("true") : F("false");
  if (timerActive) {
    int32_t remainingMs = (int32_t)(timerEndMs - millis());
    if (remainingMs < 0) remainingMs = 0;
    j += F(",\"remaining\":");  j += (long)((remainingMs + 999) / 1000);
    j += F(",\"action\":");     j += timerAction;
  }
  j += '}';

  j += F(",\"schedules\":[");
  bool first = true;
  for (uint8_t i = 0; i < MAX_SCHEDULES; i++) {
    const Schedule &s = settings.schedules[i];
    if (!s.used) continue;
    if (!first) j += ',';
    first = false;
    j += F("{\"id\":");      j += i;
    j += F(",\"enabled\":"); j += s.enabled ? F("true") : F("false");
    j += F(",\"hour\":");    j += s.hour;
    j += F(",\"minute\":");  j += s.minute;
    j += F(",\"days\":");    j += s.days;
    j += F(",\"action\":");  j += s.action;
    j += F(",\"brightness\":"); j += s.brightness;
    j += F(",\"effect\":");     j += s.effect;
    j += '}';
  }
  j += F("],\"maxSchedules\":");  j += MAX_SCHEDULES;
  j += F(",\"logSeq\":");         j += (unsigned long)logSeq;
  j += F(",\"msgs\":[");
  bool firstMsg = true;
  for (uint8_t i = 0; i < MAX_MSGS; i++) {
    if (!msgs.text[i][0]) continue;
    if (!firstMsg) j += ',';
    firstMsg = false;
    j += F("{\"id\":"); j += i;
    j += F(",\"text\":"); jsonStr(j, msgs.text[i]);
    j += '}';
  }
  j += F("],\"maxMsgs\":");  j += MAX_MSGS;
  j += F(",\"morseUnit\":"); j += msgs.unitMs;
  j += F(",\"morseRepeat\":"); j += msgs.repeat;
  j += F(",\"morse\":{\"playing\":");
  j += morseActive ? F("true") : F("false");
  if (morseActive) {
    j += F(",\"text\":"); jsonStr(j, morseText);
    j += F(",\"left\":"); j += (int)morseLeft;
  }
  j += '}';
  j += F(",\"net\":{\"mode\":\""); j += netModeName();
  j += F("\",\"ssid\":");          jsonStr(j, net.ssid);
  j += F(",\"ip\":\"");            j += WiFi.localIP().toString();
  j += F("\",\"rssi\":");          j += WiFi.RSSI();
  j += '}';
  j += F(",\"host\":");            jsonStr(j, net.hostname);
  j += F(",\"user\":");            jsonStr(j, ADMIN_USERNAME);
  j += F(",\"login\":");
  j += auth.enabled ? F("true") : F("false");
  j += F(",\"mqtt\":");      j += mqttStatus;
  j += F(",\"needPw\":");
  j += net.adminPass[0] ? F("false") : F("true");
  j += F(",\"fw\":\"" FW_VERSION "\"");
  j += '}';
  return j;
}

void sendJson(const String &j) {
  server.sendHeader(F("Cache-Control"), F("no-store"));
  server.send(200, "application/json", j);
}

void sendState() {
  if (!requireLogin()) return;
  sendJson(buildState());
}

void sendError(int code, const __FlashStringHelper *msg) {
  server.send(code, "text/plain", String(msg));
}

long argLong(const char *name, long def) {
  if (!server.hasArg(name)) return def;
  String v = server.arg(name);
  if (v.length() == 0) return def;
  return v.toInt();
}

// "web 192.168.0.23" - which device on the network made the change.
String webSource() {
  return String(F("web ")) + server.client().remoteIP().toString();
}

// Settings endpoints need the admin password (sent by the page as Basic auth).
// With no password created yet, everything protected stays locked.
bool checkAuth() {
  if (!net.adminPass[0]) {
    server.send(403, "text/plain", "Create an admin password first (Settings tab)");
    return false;
  }
  if (server.authenticate(ADMIN_USERNAME, net.adminPass)) return true;
  server.send(401, "text/plain", "Wrong password");
  return false;
}

// ---------------------------------------------------------------------------
//  Page login (optional, Settings > Page login)
//  When on, the page, the control API and the live updates need either the
//  "kt" cookie from signing in, or HTTP Basic auth (curl -u user:pass) with the
//  login or the admin account. The admin account always works, so it doubles
//  as the recovery path; RESET_SAVED_NETWORK in config.h turns the login off.
// ---------------------------------------------------------------------------
#define LOGIN_HASH_ROUNDS  1000   // ~tens of ms per check (guess, not measured)
#define LOGIN_MAX_FAILS    5      // wrong tries before a pause
#define LOGIN_LOCK_MS      30000UL
#define LOGIN_COOKIE_DAYS  365

uint8_t  loginFails = 0;
uint32_t loginLockUntil = 0;

void hashLoginPass(const char *pw, const uint8_t *salt, uint8_t *out) {
  br_sha256_context c;
  br_sha256_init(&c);
  br_sha256_update(&c, salt, 16);
  br_sha256_update(&c, pw, strlen(pw));
  br_sha256_out(&c, out);
  for (int i = 1; i < LOGIN_HASH_ROUNDS; i++) {
    br_sha256_init(&c);
    br_sha256_update(&c, out, 32);
    br_sha256_update(&c, salt, 16);
    br_sha256_out(&c, out);
  }
}

bool sameBytes(const uint8_t *a, const uint8_t *b, size_t n) {
  uint8_t d = 0;
  for (size_t i = 0; i < n; i++) d |= a[i] ^ b[i];
  return d == 0;
}

String loginKeyHex() {
  static const char hx[] = "0123456789abcdef";
  String h;
  h.reserve(sizeof(auth.key) * 2);
  for (uint8_t i = 0; i < sizeof(auth.key); i++) { h += hx[auth.key[i] >> 4]; h += hx[auth.key[i] & 15]; }
  return h;
}

// True when a Cookie header holds kt=<current key>.
bool cookieHasKey(const String &c) {
  String want = String(F("kt=")) + loginKeyHex();
  int i = c.indexOf(want);
  while (i >= 0) {
    bool startOk = (i == 0 || c[i - 1] == ' ' || c[i - 1] == ';');
    size_t end = i + want.length();
    bool endOk = (end == c.length() || c[end] == ';' || c[end] == ' ');
    if (startOk && endOk) return true;
    i = c.indexOf(want, i + 1);
  }
  return false;
}

bool loginLocked() {
  return loginFails >= LOGIN_MAX_FAILS && (int32_t)(millis() - loginLockUntil) < 0;
}

// Checks a user name and password against the login and the admin account.
bool loginCredentialsOk(const String &user, const String &pass) {
  if (net.adminPass[0] && user == ADMIN_USERNAME && pass == net.adminPass) return true;
  if (!auth.enabled || !auth.hasPw || user != auth.user) return false;
  uint8_t h[32];
  hashLoginPass(pass.c_str(), auth.salt, h);
  return sameBytes(h, auth.hash, sizeof(h));
}

void loginResult(bool ok) {
  if (ok) { loginFails = 0; return; }
  if (loginFails < 255) loginFails++;
  if (loginFails >= LOGIN_MAX_FAILS) loginLockUntil = millis() + LOGIN_LOCK_MS;
}

// "Authorization: Basic ..." from scripts (curl -u). Not sent by the page.
bool basicLoginOk() {
  String h = server.header("Authorization");
  if (!h.startsWith(F("Basic "))) return false;
  if (loginLocked()) return false;
  String b64 = h.substring(6);
  b64.trim();
  if (b64.length() == 0 || b64.length() > 120) return false;
  char dec[96];
  int n = base64_decode_chars(b64.c_str(), b64.length(), dec);
  if (n <= 0 || n >= (int)sizeof(dec)) return false;
  dec[n] = 0;
  char *colon = strchr(dec, ':');
  if (!colon) return false;
  *colon = 0;
  bool ok = loginCredentialsOk(String(dec), String(colon + 1));
  loginResult(ok);
  return ok;
}

bool loggedIn() {
  if (!auth.enabled) return true;
  if (cookieHasKey(server.header("Cookie"))) return true;
  return basicLoginOk();
}

// For the control endpoints: true if allowed, otherwise answers 401.
bool requireLogin() {
  if (loggedIn()) return true;
  server.send(401, "text/plain", "Sign in first");
  return false;
}

void setLoginCookie() {
  String c = String(F("kt=")) + loginKeyHex() +
             F("; Path=/; Max-Age=") + String(LOGIN_COOKIE_DAYS * 86400L) +
             F("; HttpOnly; SameSite=Strict");
  server.sendHeader(F("Set-Cookie"), c);
}

// Live updates: when the login is on, the WebSocket handshake must carry the
// cookie too (browsers send it to port 81 as well, cookies ignore the port).
const char *WS_LOGIN_HEADERS[] = {"Cookie"};
bool wsHeaderOk(String name, String value) {
  if (!auth.enabled || !name.equalsIgnoreCase(F("Cookie"))) return true;
  return cookieHasKey(value);
}
void applyWsLogin() {
  webSocket.onValidateHttpHeader(wsHeaderOk, WS_LOGIN_HEADERS, auth.enabled ? 1 : 0);
}

// New cookie value: every signed-in device (and live connection) is signed out.
void rotateLoginKey() {
  ESP.random(auth.key, sizeof(auth.key));
  webSocket.disconnect();
}

// ---------------------------------------------------------------------------
//  Live updates (WebSocket)
// ---------------------------------------------------------------------------
void onWsEvent(uint8_t num, WStype_t type, uint8_t *payload, size_t length) {
  (void)payload; (void)length;
  if (type == WStype_CONNECTED) {
    String j = buildState();
    webSocket.sendTXT(num, j);
  }
}

void handleBroadcast() {
  uint32_t now = millis();
  // Push changes right away (max 10/s while a slider is dragged), and a
  // refresh every 30 s so the pages' clocks and signal stay current.
  if ((statePending && now - lastBroadcastMs >= 100) || now - lastBroadcastMs >= 30000) {
    statePending = false;
    lastBroadcastMs = now;
    if (webSocket.connectedClients() > 0) {
      String j = buildState();
      webSocket.broadcastTXT(j);
    }
  }
}

// ---------------------------------------------------------------------------
//  Wi-Fi: normal connection, setup network (captive portal), switching
// ---------------------------------------------------------------------------
enum NetState : uint8_t { NET_CONNECTING, NET_ONLINE, NET_PORTAL };
enum TryState : uint8_t { TRY_IDLE, TRY_TRYING, TRY_OK, TRY_FAILED, TRY_REVERTED };

NetState netState = NET_CONNECTING;
uint32_t netSinceMs = 0;
uint32_t netTimeoutMs = WIFI_CONNECT_TIMEOUT_S * 1000UL;
bool     mdnsStarted = false;

// Portal
const IPAddress AP_IP(192, 168, 4, 1);
uint32_t portalRetryMs = 0;     // last background retry of the saved network
bool     portalRetrying = false;
uint32_t portalRetryStartMs = 0;
uint32_t portalCloseAtMs = 0;

// Network change requested from the page
TryState tryState = TRY_IDLE;
uint32_t tryStartMs = 0;
char     tryReason[24] = "";
bool     havePrev = false;
char     prevSsid[33], prevPass[65];

const char *netModeName() {
  switch (netState) {
    case NET_ONLINE: return "online";
    case NET_PORTAL: return "portal";
    default:         return "connecting";
  }
}

void beginSta(const char *ssid, const char *pass) {
  WiFi.begin(ssid, pass[0] ? pass : nullptr);
}

void onNetworkUp() {
  Serial.print(F("[wifi] connected, IP: "));
  Serial.println(WiFi.localIP());
  addLog(LOG_SYSTEM, "Wi-Fi connected to \"%s\" (%s)", net.ssid, WiFi.localIP().toString().c_str());
  if (!mdnsStarted) {
    if (MDNS.begin(net.hostname)) {
      MDNS.addService("http", "tcp", 80);
      MDNS.enableArduino(8266, true);   // shows up as a network port in the IDE
      mdnsStarted = true;
      Serial.printf("[mdns] http://%s.local\n", net.hostname);
    }
  } else {
    MDNS.notifyAPChange();
  }
  if (!otaStarted && otaConfigured) {
    ArduinoOTA.begin(false);   // mDNS is already handled above
    otaStarted = true;
  }
  notifyState();
}

void startPortal(const char *why) {
  WiFi.setAutoReconnect(false);
  WiFi.disconnect();                  // stop background scanning (it would make the setup network drop)
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAPConfig(AP_IP, AP_IP, IPAddress(255, 255, 255, 0));
  const char *apPass = strlen(SETUP_AP_PASSWORD) >= 8 ? SETUP_AP_PASSWORD : nullptr;
  WiFi.softAP(SETUP_AP_NAME, apPass);
  dns.setErrorReplyCode(DNSReplyCode::NoError);
  dns.start(53, "*", AP_IP);
  netState = NET_PORTAL;
  portalRetryMs = millis();
  portalRetrying = false;
  portalCloseAtMs = 0;
  addLog(LOG_SYSTEM, "Setup network \"%s\" opened (%s)", SETUP_AP_NAME, why);
  Serial.printf("[wifi] setup network \"%s\" at http://%s\n", SETUP_AP_NAME, AP_IP.toString().c_str());
}

void stopPortal() {
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  netState = NET_ONLINE;
  addLog(LOG_SYSTEM, "Setup network closed");
}

void setupWifi() {
  WiFi.persistent(false);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);  // snappier page, steady PWM
  WiFi.hostname(net.hostname);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  if (!net.ssid[0]) {
    startPortal("no Wi-Fi saved yet");
    return;
  }
  Serial.printf("[wifi] connecting to \"%s\"\n", net.ssid);
  beginSta(net.ssid, net.pass);
  netState = NET_CONNECTING;
  netSinceMs = millis();
  netTimeoutMs = WIFI_CONNECT_TIMEOUT_S * 1000UL;
}

// Runs a network change requested from the page (see handleWifiSave).
void handleTry(bool up) {
  if (tryState != TRY_TRYING) return;
  if (up) {
    tryState = TRY_OK;
    havePrev = false;
    return;   // the state machine below logs the connection
  }
  if (millis() - tryStartMs < 20000) return;

  int st = (int)WiFi.status();
  // 6 = WL_WRONG_PASSWORD, 1 = WL_NO_SSID_AVAIL
  copyStr(tryReason, sizeof(tryReason), st == 6 ? "wrong password" : st == 1 ? "network not found" : "no response");
  addLog(LOG_SYSTEM, "Couldn't connect to \"%s\" (%s)", net.ssid, tryReason);
  if (havePrev) {
    copyStr(net.ssid, sizeof(net.ssid), prevSsid);
    copyStr(net.pass, sizeof(net.pass), prevPass);
    havePrev = false;
    saveAll();
    beginSta(net.ssid, net.pass);
    tryState = TRY_REVERTED;
    addLog(LOG_SYSTEM, "Going back to \"%s\"", net.ssid);
    if (netState != NET_PORTAL) {
      netState = NET_CONNECTING;
      netSinceMs = millis();
      netTimeoutMs = WIFI_LOST_TIMEOUT_S * 1000UL;
    }
  } else {
    tryState = TRY_FAILED;
    if (netState == NET_PORTAL) {
      WiFi.disconnect();
      portalRetryMs = millis();
    }
  }
}

void handleWifi() {
  bool up = WiFi.status() == WL_CONNECTED;
  handleTry(up);

  switch (netState) {
    case NET_CONNECTING:
      if (up) {
        netState = NET_ONLINE;
        onNetworkUp();
      } else if (tryState != TRY_TRYING && millis() - netSinceMs > netTimeoutMs) {
        char why[48];
        snprintf(why, sizeof(why), "couldn't reach \"%.24s\"", net.ssid);
        startPortal(why);
      }
      break;

    case NET_ONLINE:
      if (!up) {
        netState = NET_CONNECTING;
        netSinceMs = millis();
        netTimeoutMs = WIFI_LOST_TIMEOUT_S * 1000UL;
        addLog(LOG_SYSTEM, "Wi-Fi lost, reconnecting");
      }
      break;

    case NET_PORTAL:
      dns.processNextRequest();
      if (up) {
        if (!portalCloseAtMs) {
          onNetworkUp();
          portalRetrying = false;
          // Keep the setup network a minute so the phone can show the new address.
          portalCloseAtMs = millis() + (WiFi.softAPgetStationNum() ? 60000 : 1);
        } else if ((int32_t)(millis() - portalCloseAtMs) >= 0) {
          stopPortal();
        }
      } else {
        portalCloseAtMs = 0;
        if (portalRetrying && millis() - portalRetryStartMs > 15000) {
          WiFi.disconnect();
          portalRetrying = false;
          portalRetryMs = millis();
        } else if (!portalRetrying && tryState != TRY_TRYING && net.ssid[0] &&
                   WiFi.softAPgetStationNum() == 0 && millis() - portalRetryMs > 120000) {
          // Nobody is using the setup network: try the saved Wi-Fi again
          // (e.g. the router was just slower to start than the light).
          beginSta(net.ssid, net.pass);
          portalRetrying = true;
          portalRetryStartMs = millis();
        }
      }
      break;
  }
}

// On the setup network, phones probe random addresses to detect a "login
// page". Send them all to our page so it pops up automatically.
bool captiveRedirect() {
  if (netState != NET_PORTAL) return false;
  String host = server.hostHeader();
  String apIp = AP_IP.toString();
  if (host.length() == 0 || host == apIp || host == WiFi.localIP().toString() ||
      host.startsWith(net.hostname)) return false;
  server.sendHeader("Location", String("http://") + apIp + "/", true);
  server.send(302, "text/plain", "");
  return true;
}

// ---------------------------------------------------------------------------
//  HTTP handlers: light
// ---------------------------------------------------------------------------
void handleRoot() {
  if (captiveRedirect()) return;
  server.sendHeader(F("Cache-Control"), F("no-cache"));
  if (!loggedIn()) return server.send_P(200, "text/html", LOGIN_HTML);
  server.send_P(200, "text/html", INDEX_HTML);
}

// POST /api/light   on=0|1|toggle  brightness=1..100  effect=0..5  speed=1..100  low=1..100
void handleLight() {
  if (!requireLogin()) return;
  int on = -1;
  if (server.hasArg("on")) {
    String v = server.arg("on");
    if (v == "toggle") on = settings.isOn ? 0 : 1;
    else on = v.toInt() ? 1 : 0;
  }
  long b = argLong("brightness", -1);
  if (b != -1 && (b < 1 || b > 100)) return sendError(400, F("brightness must be 1..100"));
  long e = argLong("effect", -1);
  if (e != -1 && (e < 0 || e >= EFFECT_COUNT)) return sendError(400, F("invalid effect"));
  long sp = argLong("speed", -1);
  if (sp != -1 && (sp < 1 || sp > 100)) return sendError(400, F("speed must be 1..100"));
  long lo = argLong("low", -1);
  if (lo != -1 && (lo < 1 || lo > 100)) return sendError(400, F("low must be 1..100"));
  if (on == -1 && b == -1 && e == -1 && sp == -1 && lo == -1) return sendError(400, F("nothing to change"));
  String src = webSource();
  if (on != -1) stopMorse(src.c_str());   // the power button always wins
  // Moving the slider or picking an effect while the strip is off turns it on.
  if ((b != -1 || e != -1) && on == -1 && !settings.isOn) on = 1;
  setLight(on, (int)b, src.c_str(), (int)e, (int)sp, (int)lo);
  sendState();
}

// POST /api/timer   seconds=N  action=0|1      or   cancel=1
void handleTimer() {
  if (!requireLogin()) return;
  String src = webSource();
  if (argLong("cancel", 0) == 1) {
    if (timerActive) addLog(LOG_SYSTEM, "Timer cancelled · %s", src.c_str());
    timerActive = false;
    notifyState();
    return sendState();
  }
  long secs = argLong("seconds", -1);
  if (secs < 1 || secs > 7L * 24 * 3600) return sendError(400, F("seconds must be 1..604800"));
  long action = argLong("action", 0);
  timerAction = action ? 1 : 0;
  timerEndMs = millis() + (uint32_t)secs * 1000UL;
  timerActive = true;
  long m = (secs + 59) / 60;
  if (m >= 60) addLog(LOG_SYSTEM, "Timer: turn %s in %ld h %02ld min · %s", timerAction ? "ON" : "OFF", m / 60, m % 60, src.c_str());
  else         addLog(LOG_SYSTEM, "Timer: turn %s in %ld min · %s", timerAction ? "ON" : "OFF", m, src.c_str());
  sendState();
}

// POST /api/schedule  id (optional; omitted = new)  enabled hour minute days action brightness effect
void handleScheduleSave() {
  if (!requireLogin()) return;
  long id = argLong("id", -1);
  if (id < -1 || id >= MAX_SCHEDULES) return sendError(400, F("invalid id"));
  bool isNew = (id == -1);
  if (isNew) {
    for (uint8_t i = 0; i < MAX_SCHEDULES; i++) {
      if (!settings.schedules[i].used) { id = i; break; }
    }
    if (id == -1) return sendError(409, F("schedule list is full"));
  }
  Schedule &s = settings.schedules[id];
  String src = webSource();

  // Partial update: only "enabled" -> just toggle it
  if (s.used && server.hasArg("enabled") && !server.hasArg("hour")) {
    s.enabled = argLong("enabled", 1) ? 1 : 0;
    addLog(LOG_SYSTEM, "Schedule %02u:%02u %s · %s", s.hour, s.minute, s.enabled ? "enabled" : "paused", src.c_str());
    requestSave();
    return sendState();
  }

  long hour = argLong("hour", -1), minute = argLong("minute", -1);
  long days = argLong("days", 0), action = argLong("action", 1);
  long bright = argLong("brightness", 100);
  long effect = argLong("effect", EFFECT_SOLID);
  if (hour < 0 || hour > 23 || minute < 0 || minute > 59) return sendError(400, F("invalid time"));
  if (days < 1 || days > 127) return sendError(400, F("select at least one day"));
  if (bright < 1 || bright > 100) bright = 100;
  if (effect < 0 || effect >= EFFECT_COUNT) effect = EFFECT_SOLID;

  s.used = 1;
  s.enabled = argLong("enabled", 1) ? 1 : 0;
  s.hour = hour;
  s.minute = minute;
  s.days = days;
  s.action = action ? 1 : 0;
  s.brightness = bright;
  s.effect = effect;
  addLog(LOG_SYSTEM, "Schedule %02ld:%02ld %s (%s) · %s", hour, minute, isNew ? "added" : "changed",
         action ? "ON" : "OFF", src.c_str());
  requestSave();
  sendState();
}

// POST /api/schedule/delete  id
void handleScheduleDelete() {
  if (!requireLogin()) return;
  long id = argLong("id", -1);
  if (id < 0 || id >= MAX_SCHEDULES) return sendError(400, F("invalid id"));
  Schedule &s = settings.schedules[id];
  if (s.used) {
    String src = webSource();
    addLog(LOG_SYSTEM, "Schedule %02u:%02u deleted · %s", s.hour, s.minute, src.c_str());
  }
  memset(&s, 0, sizeof(Schedule));
  requestSave();
  sendState();
}

// ---------------------------------------------------------------------------
//  HTTP handlers: activity log and statistics
// ---------------------------------------------------------------------------
// GET /api/log  -> newest first
void handleLog() {
  if (!requireLogin()) return;
  String j;
  j.reserve(LOG_SIZE * 100);
  j += F("{\"seq\":");
  j += (unsigned long)logSeq;
  j += F(",\"entries\":[");
  bool tv = timeIsValid();
  time_t now = time(nullptr);
  uint32_t nowMs = millis();
  for (uint8_t k = 0; k < logCount; k++) {
    const LogEntry &e = logBuf[(logHead + LOG_SIZE - 1 - k) % LOG_SIZE];
    if (k) j += ',';
    j += F("{\"ago\":");
    j += (unsigned long)((nowMs - e.ms) / 1000);
    if (tv) {
      time_t at = now - (time_t)((nowMs - e.ms) / 1000);
      struct tm t;
      localtime_r(&at, &t);
      char buf[20];
      strftime(buf, sizeof(buf), "%H:%M", &t);
      j += F(",\"time\":\"");  j += buf;
      strftime(buf, sizeof(buf), "%a %d %b", &t);
      j += F("\",\"date\":\""); j += buf;
      j += '"';
    }
    j += F(",\"kind\":");  j += e.kind;
    j += F(",\"msg\":");   jsonStr(j, e.msg);
    j += '}';
  }
  j += F("]}");
  sendJson(j);
}

// GET /api/stats
void handleStats() {
  if (!requireLogin()) return;
  String j;
  j.reserve(900);
  j += F("{\"today\":");
  j += timeIsValid() ? (unsigned long)todayKey() : 0UL;
  j += F(",\"watts\":");
  j += String(net.stripDeciWatts / 10.0f, 1);
  j += F(",\"totalOn\":");
  j += (unsigned long)stats.totalOnSec;
  j += F(",\"totalWh\":");
  j += String(stats.totalWh, 2);
  j += F(",\"days\":[");
  bool first = true;
  for (uint8_t i = 0; i < STATS_DAYS; i++) {
    const DayStat &d = stats.days[i];
    if (!d.day) continue;
    if (!first) j += ',';
    first = false;
    j += F("{\"d\":");    j += (unsigned long)d.day;
    j += F(",\"on\":");   j += (unsigned long)d.onSec;
    j += F(",\"wh\":");   j += String(d.wh, 2);
    j += '}';
  }
  j += F("]}");
  sendJson(j);
}

// ---------------------------------------------------------------------------
//  HTTP handlers: settings and Wi-Fi
// ---------------------------------------------------------------------------
// POST /api/auth  (checks the password typed on the Settings tab)
void handleAuth() {
  if (!checkAuth()) return;
  server.send(200, "application/json", "{\"ok\":true}");
}

// GET /api/settings (needs password)
void handleSettingsGet() {
  if (!checkAuth()) return;
  String j;
  j.reserve(460);
  j += F("{\"host\":");   jsonStr(j, net.hostname);
  j += F(",\"tz\":");     jsonStr(j, net.tz);
  j += F(",\"watts\":");  j += String(net.stripDeciWatts / 10.0f, 1);
  j += F(",\"ssid\":");   jsonStr(j, net.ssid);
  j += F(",\"login\":{\"on\":"); j += auth.enabled ? F("true") : F("false");
  j += F(",\"user\":");  jsonStr(j, auth.user);
  j += F(",\"hasPw\":"); j += auth.hasPw ? F("true") : F("false");
  j += F("},\"mqtt\":{\"on\":"); j += mqttCfg.enabled ? F("true") : F("false");
  j += F(",\"host\":");  jsonStr(j, mqttCfg.host);
  j += F(",\"port\":");  j += mqttCfg.port;
  j += F(",\"user\":");  jsonStr(j, mqttCfg.user);
  j += F(",\"hasPw\":"); j += mqttCfg.pass[0] ? F("true") : F("false");
  j += F("}}");
  sendJson(j);
}

bool validHostname(const String &h) {
  if (h.length() < 1 || h.length() > 31) return false;
  if (h[0] == '-' || h[h.length() - 1] == '-') return false;
  for (size_t i = 0; i < h.length(); i++) {
    char c = h[i];
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
  }
  return true;
}

bool printableAscii(const String &s) {
  for (size_t i = 0; i < s.length(); i++)
    if (s[i] < 0x20 || s[i] > 0x7e) return false;
  return true;
}

bool validAdminPass(const String &p) {
  return p.length() >= 8 && p.length() <= 32 && printableAscii(p);
}

// POST /api/admin/create  pw=...   First-time setup only: works while no admin
// password exists, then never again (changing it needs the current one).
void handleAdminCreate() {
  if (net.adminPass[0]) return sendError(403, F("An admin password already exists"));
  String pw = server.arg("pw");
  if (!validAdminPass(pw)) return sendError(400, F("Password: 8-32 characters (letters, numbers, symbols)"));
  copyStr(net.adminPass, sizeof(net.adminPass), pw.c_str());
  saveAll();
  enableOta();
  String src = webSource();
  addLog(LOG_SYSTEM, "Admin password created · %s", src.c_str());
  notifyState();
  sendJson(F("{\"ok\":true}"));
}

// POST /api/settings  host tz watts [newpw]   (needs password)
// Name or password changes restart the device so everything picks them up.
void handleSettingsSave() {
  if (!checkAuth()) return;
  String host = server.arg("host");
  host.toLowerCase();
  String tz = server.arg("tz");
  String watts = server.arg("watts");
  String newpw = server.arg("newpw");

  if (!validHostname(host)) return sendError(400, F("Name: 1-31 characters, a-z, 0-9 and '-'"));
  if (tz.length() < 3 || tz.length() >= sizeof(net.tz) || !printableAscii(tz)) return sendError(400, F("Invalid timezone"));
  float w = watts.toFloat();
  if (w < 0.1f || w > 200.0f) return sendError(400, F("Strip power: 0.1-200 W"));
  if (newpw.length() && !validAdminPass(newpw))
    return sendError(400, F("Password: 8-32 characters (letters, numbers, symbols)"));

  bool restart = (host != net.hostname) || (newpw.length() && newpw != net.adminPass);
  bool tzChanged = (tz != net.tz);

  copyStr(net.hostname, sizeof(net.hostname), host.c_str());
  copyStr(net.tz, sizeof(net.tz), tz.c_str());
  net.stripDeciWatts = (uint16_t)(w * 10 + 0.5f);
  if (newpw.length()) copyStr(net.adminPass, sizeof(net.adminPass), newpw.c_str());
  saveAll();

  String src = webSource();
  addLog(LOG_SYSTEM, "Settings changed · %s", src.c_str());
  if (tzChanged) { applyTimezone(); lastScheduleMinute = -1; }
  if (restart) restartAtMs = millis() + 1500;

  String j = F("{\"ok\":true,\"restart\":");
  j += restart ? F("true") : F("false");
  j += '}';
  sendJson(j);
}

// POST /api/login  user pw   (the sign-in page; also accepts the admin account)
void handleLogin() {
  if (!auth.enabled) { setLoginCookie(); return sendJson(F("{\"ok\":true}")); }
  if (loginLocked()) return sendError(429, F("Too many wrong tries. Wait 30 seconds."));
  String user = server.arg("user");
  String pw = server.arg("pw");
  bool ok = user.length() && user.length() < 40 && pw.length() <= 64 && loginCredentialsOk(user, pw);
  loginResult(ok);
  String src = webSource();
  if (!ok) {
    addLog(LOG_SYSTEM, "Wrong sign-in · %s", src.c_str());
    return sendError(401, F("Wrong user name or password"));
  }
  addLog(LOG_SYSTEM, "Signed in · %s", src.c_str());
  setLoginCookie();
  sendJson(F("{\"ok\":true}"));
}

// POST /api/logout   (this browser only)
void handleLogout() {
  server.sendHeader(F("Set-Cookie"), F("kt=; Path=/; Max-Age=0; HttpOnly; SameSite=Strict"));
  sendJson(F("{\"ok\":true}"));
}

bool validLoginUser(const String &u) {
  if (u.length() < 1 || u.length() >= sizeof(auth.user) || !printableAscii(u)) return false;
  return u.indexOf(':') < 0;
}

// POST /api/login/save  on=0|1  user  [pw]  [signout=1]   (needs admin password)
// Turning the login on, changing its password or signout=1 signs every
// device out, except the one making the change (it gets the new cookie).
void handleLoginSave() {
  if (!checkAuth()) return;
  bool on = server.arg("on") == "1";
  String user = server.arg("user");
  user.trim();
  String pw = server.arg("pw");
  bool signout = server.arg("signout") == "1";

  if (on || user.length()) {
    if (!validLoginUser(user)) return sendError(400, F("User name: 1-23 characters, no ':'"));
  }
  if (pw.length() && (pw.length() < 4 || pw.length() > 32 || !printableAscii(pw)))
    return sendError(400, F("Login password: 4-32 characters (letters, numbers, symbols)"));
  if (on && !pw.length() && !auth.hasPw) return sendError(400, F("Choose a login password"));

  bool rotate = signout || (on && !auth.enabled) || pw.length() || (on && user != auth.user);
  if (user.length()) copyStr(auth.user, sizeof(auth.user), user.c_str());
  if (pw.length()) {
    ESP.random(auth.salt, sizeof(auth.salt));
    hashLoginPass(pw.c_str(), auth.salt, auth.hash);
    auth.hasPw = 1;
  }
  bool was = auth.enabled;
  auth.enabled = on ? 1 : 0;
  if (rotate) rotateLoginKey();
  saveAll();
  applyWsLogin();

  String src = webSource();
  if (on != was) addLog(LOG_SYSTEM, on ? "Page login turned on · %s" : "Page login turned off · %s", src.c_str());
  else if (rotate) addLog(LOG_SYSTEM, "Page login changed, devices signed out · %s", src.c_str());
  if (auth.enabled) setLoginCookie();
  notifyState();
  sendJson(F("{\"ok\":true}"));
}

// GET /api/wifi/scan -> {"scanning":true} until results are ready
void handleWifiScan() {
  if (!requireLogin()) return;
  int n = WiFi.scanComplete();
  if (n == -2) {                 // not started yet
    WiFi.scanNetworks(true, false);
    return sendJson(F("{\"scanning\":true}"));
  }
  if (n == -1) return sendJson(F("{\"scanning\":true}"));

  // Strongest first, one entry per name.
  int idx[40];
  int cnt = 0;
  for (int i = 0; i < n && cnt < 40; i++) {
    if (WiFi.SSID(i).length() == 0) continue;
    bool dup = false;
    for (int k = 0; k < cnt; k++) {
      if (WiFi.SSID(idx[k]) == WiFi.SSID(i)) {
        if (WiFi.RSSI(i) > WiFi.RSSI(idx[k])) idx[k] = i;
        dup = true;
        break;
      }
    }
    if (!dup) idx[cnt++] = i;
  }
  for (int a = 0; a < cnt; a++)
    for (int b = a + 1; b < cnt; b++)
      if (WiFi.RSSI(idx[b]) > WiFi.RSSI(idx[a])) { int t = idx[a]; idx[a] = idx[b]; idx[b] = t; }

  String j;
  j.reserve(60 * cnt + 40);
  j += F("{\"scanning\":false,\"networks\":[");
  for (int k = 0; k < cnt; k++) {
    int i = idx[k];
    if (k) j += ',';
    j += F("{\"ssid\":");   jsonStr(j, WiFi.SSID(i).c_str());
    j += F(",\"rssi\":");   j += WiFi.RSSI(i);
    j += F(",\"lock\":");   j += (WiFi.encryptionType(i) != ENC_TYPE_NONE) ? F("true") : F("false");
    j += '}';
  }
  j += F("]}");
  WiFi.scanDelete();
  sendJson(j);
}

// POST /api/wifi/save  ssid pass   (needs password)
void handleWifiSave() {
  if (!checkAuth()) return;
  String ssid = server.arg("ssid");
  String pass = server.arg("pass");
  if (ssid.length() < 1 || ssid.length() > 32) return sendError(400, F("Network name: 1-32 characters"));
  if (pass.length() && (pass.length() < 8 || pass.length() > 64)) return sendError(400, F("Wi-Fi password: 8-64 characters (or empty for an open network)"));

  // If we're online now, remember the current network so we can go back to
  // it automatically if the new one doesn't work.
  havePrev = (netState == NET_ONLINE && net.ssid[0]);
  if (havePrev) {
    copyStr(prevSsid, sizeof(prevSsid), net.ssid);
    copyStr(prevPass, sizeof(prevPass), net.pass);
  }
  copyStr(net.ssid, sizeof(net.ssid), ssid.c_str());
  copyStr(net.pass, sizeof(net.pass), pass.c_str());
  saveAll();

  String src = webSource();
  addLog(LOG_SYSTEM, "Switching Wi-Fi to \"%s\" · %s", net.ssid, src.c_str());

  String j = F("{\"ok\":true,\"portal\":");
  j += (netState == NET_PORTAL) ? F("true") : F("false");
  j += '}';
  sendJson(j);
  server.client().flush();
  delay(200);   // let the reply leave before the radio switches networks

  tryState = TRY_TRYING;
  tryStartMs = millis();
  tryReason[0] = 0;
  portalRetrying = false;
  WiFi.disconnect();
  beginSta(net.ssid, net.pass);
  if (netState != NET_PORTAL) {
    netState = NET_CONNECTING;
    netSinceMs = millis();
    netTimeoutMs = WIFI_LOST_TIMEOUT_S * 1000UL;
  }
}

// GET /api/wifi/status
void handleWifiStatus() {
  if (!requireLogin()) return;
  static const char *const names[] = {"idle", "trying", "connected", "failed", "reverted"};
  String j;
  j.reserve(160);
  j += F("{\"state\":\"");  j += names[tryState];
  j += F("\",\"mode\":\""); j += netModeName();
  j += F("\",\"ssid\":");   jsonStr(j, net.ssid);
  j += F(",\"ip\":\"");     j += WiFi.localIP().toString();
  j += F("\",\"host\":");   jsonStr(j, net.hostname);
  j += F(",\"reason\":");   jsonStr(j, tryReason);
  j += '}';
  sendJson(j);
}

// POST /api/restart  (needs password)
void handleRestart() {
  if (!checkAuth()) return;
  String src = webSource();
  addLog(LOG_SYSTEM, "Restart requested · %s", src.c_str());
  sendJson(F("{\"ok\":true}"));
  restartAtMs = millis() + 1000;
}

// ---------------------------------------------------------------------------
//  HTTP handlers: messages
// ---------------------------------------------------------------------------
const char MSG_RULES[] = "Use up to 31 letters, numbers, spaces and . , ? ! / - @ & = + : '";

// POST /api/morse/play   id=N  or  text=...   [repeat=0..10] [unit=60..1000]
void handleMorsePlay() {
  if (!requireLogin()) return;
  long unit = argLong("unit", -1), rep = argLong("repeat", -1);
  if (unit != -1 && (unit < 60 || unit > 1000)) return sendError(400, F("unit must be 60..1000 ms"));
  if (rep != -1 && (rep < 0 || rep > 10)) return sendError(400, F("repeat must be 0..10"));
  if (unit != -1 && unit != msgs.unitMs) { msgs.unitMs = unit; requestSave(); }
  if (rep != -1 && rep != msgs.repeat) { msgs.repeat = rep; requestSave(); }

  char text[MSG_LEN];
  long id = argLong("id", -1);
  if (id >= 0) {
    if (id >= MAX_MSGS || !msgs.text[id][0]) return sendError(404, F("No such message"));
    copyStr(text, sizeof(text), msgs.text[id]);
  } else if (!normalizeMsg(server.arg("text"), text, sizeof(text))) {
    return server.send(400, "text/plain", MSG_RULES);
  }
  String src = webSource();
  startMorse(text, msgs.repeat, src.c_str());
  sendState();
}

// POST /api/morse/stop
void handleMorseStop() {
  if (!requireLogin()) return;
  String src = webSource();
  stopMorse(src.c_str());
  sendState();
}

// POST /api/morse/settings   unit=60..1000  repeat=0..10
void handleMorseSettings() {
  if (!requireLogin()) return;
  long unit = argLong("unit", -1), rep = argLong("repeat", -1);
  if (unit != -1 && (unit < 60 || unit > 1000)) return sendError(400, F("unit must be 60..1000 ms"));
  if (rep != -1 && (rep < 0 || rep > 10)) return sendError(400, F("repeat must be 0..10"));
  if (unit != -1) msgs.unitMs = unit;
  if (rep != -1) msgs.repeat = rep;
  requestSave();
  sendState();
}

// POST /api/morse/save   [id=N to edit]  text=...
void handleMorseSave() {
  if (!requireLogin()) return;
  char text[MSG_LEN];
  if (!normalizeMsg(server.arg("text"), text, sizeof(text)))
    return server.send(400, "text/plain", MSG_RULES);
  long id = argLong("id", -1);
  if (id >= MAX_MSGS) return sendError(400, F("invalid id"));
  if (id < 0) {
    for (uint8_t i = 0; i < MAX_MSGS; i++) if (!msgs.text[i][0]) { id = i; break; }
    if (id < 0) return sendError(409, F("The message list is full"));
  }
  copyStr(msgs.text[id], MSG_LEN, text);
  String src = webSource();
  addLog(LOG_SYSTEM, "Message \"%s\" saved · %s", text, src.c_str());
  requestSave();
  sendState();
}

// POST /api/morse/delete   id=N
void handleMorseDelete() {
  if (!requireLogin()) return;
  long id = argLong("id", -1);
  if (id < 0 || id >= MAX_MSGS) return sendError(400, F("invalid id"));
  if (msgs.text[id][0]) {
    String src = webSource();
    addLog(LOG_SYSTEM, "Message \"%s\" deleted · %s", msgs.text[id], src.c_str());
  }
  // Close the gap so the list keeps its order.
  for (uint8_t i = id; i + 1 < MAX_MSGS; i++) memcpy(msgs.text[i], msgs.text[i + 1], MSG_LEN);
  msgs.text[MAX_MSGS - 1][0] = 0;
  requestSave();
  sendState();
}

// ---------------------------------------------------------------------------
//  Backup / restore
// ---------------------------------------------------------------------------
// GET /api/backup[?wifi=1]   (needs password) -> JSON file
void handleBackup() {
  if (!checkAuth()) return;
  bool withPass = argLong("wifi", 0) == 1;
  String j;
  j.reserve(2600);
  j += F("{\"type\":\"koutai-backup\",\"version\":1,\"fw\":\"" FW_VERSION "\"");
  if (timeIsValid()) {
    time_t now = time(nullptr);
    struct tm t;
    localtime_r(&now, &t);
    char buf[20];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &t);
    j += F(",\"created\":\""); j += buf; j += '"';
  }
  j += F(",\"light\":{\"brightness\":"); j += settings.brightness;
  j += F(",\"effect\":");  j += settings.effect;
  j += F(",\"speed\":");   j += settings.speed;
  j += F(",\"low\":");     j += settings.low;
  j += F("},\"schedules\":[");
  bool first = true;
  for (uint8_t i = 0; i < MAX_SCHEDULES; i++) {
    const Schedule &s = settings.schedules[i];
    if (!s.used) continue;
    if (!first) j += ',';
    first = false;
    j += F("{\"hour\":");       j += s.hour;
    j += F(",\"minute\":");     j += s.minute;
    j += F(",\"days\":");       j += s.days;
    j += F(",\"action\":");     j += s.action;
    j += F(",\"brightness\":"); j += s.brightness;
    j += F(",\"effect\":");     j += s.effect;
    j += F(",\"enabled\":");    j += s.enabled ? F("true") : F("false");
    j += '}';
  }
  j += F("],\"messages\":{\"unit\":"); j += msgs.unitMs;
  j += F(",\"repeat\":"); j += msgs.repeat;
  j += F(",\"list\":[");
  first = true;
  for (uint8_t i = 0; i < MAX_MSGS; i++) {
    if (!msgs.text[i][0]) continue;
    if (!first) j += ',';
    first = false;
    jsonStr(j, msgs.text[i]);
  }
  j += F("]},\"device\":{\"host\":"); jsonStr(j, net.hostname);
  j += F(",\"tz\":");     jsonStr(j, net.tz);
  j += F(",\"watts\":");  j += String(net.stripDeciWatts / 10.0f, 1);
  j += F("},\"wifi\":{\"ssid\":"); jsonStr(j, net.ssid);
  if (withPass) { j += F(",\"pass\":"); jsonStr(j, net.pass); }
  j += F("},\"stats\":{\"totalOn\":"); j += (unsigned long)stats.totalOnSec;
  j += F(",\"totalWh\":");  j += String(stats.totalWh, 2);
  j += F(",\"days\":[");
  first = true;
  for (uint8_t i = 0; i < STATS_DAYS; i++) {
    const DayStat &d = stats.days[i];
    if (!d.day) continue;
    if (!first) j += ',';
    first = false;
    j += F("{\"d\":");   j += (unsigned long)d.day;
    j += F(",\"on\":");  j += (unsigned long)d.onSec;
    j += F(",\"wh\":");  j += String(d.wh, 2);
    j += '}';
  }
  j += F("]}}");

  String src = webSource();
  addLog(LOG_SYSTEM, "Backup downloaded%s · %s", withPass ? " (with Wi-Fi password)" : "", src.c_str());
  server.sendHeader(F("Content-Disposition"), F("attachment; filename=\"koutai-backup.json\""));
  sendJson(j);
}

// Reads comma-separated numbers ("1,2.5,3") into out[]. Returns how many,
// or -1 if the text isn't a clean list of numbers.
int parseNums(const char *s, double *out, int max) {
  int n = 0;
  while (*s) {
    if (n >= max) return -1;
    char *end;
    double v = strtod(s, &end);
    if (end == s) return -1;
    out[n++] = v;
    s = end;
    if (*s == ',') s++;
    else if (*s) return -1;
  }
  return n;
}

// Splits "a;b;c" and calls fn(part) for each non-empty part; stops on false.
template <typename Fn>
bool forEachPart(const String &all, Fn fn) {
  int start = 0;
  while (start < (int)all.length()) {
    int end = all.indexOf(';', start);
    if (end < 0) end = all.length();
    String part = all.substring(start, end);
    start = end + 1;
    if (part.length() && !fn(part)) return false;
  }
  return true;
}

// POST /api/restore   (needs password)
// The page reads the backup file and sends only the parts the user ticked:
//   light=b,e,speed,low   sched=h,m,days,action,b,e,enabled;...   host tz watts
//   ssid pass             stats=totalOn,totalWh|day,on,wh;...
//   msgs=unit,repeat<newline>TEXT<newline>TEXT...
// Everything is checked first; nothing changes unless all of it is valid.
void handleRestore() {
  if (!checkAuth()) return;
  Settings  ns  = settings;
  NetConfig nn  = net;
  Stats     nst = stats;
  Messages  nm  = msgs;
  bool doLight = false, doSched = false, doDev = false, doWifi = false, doStats = false, doMsgs = false;
  double v[8];

  if (server.hasArg("light")) {
    if (parseNums(server.arg("light").c_str(), v, 4) != 4 ||
        v[0] < 1 || v[0] > 100 || v[1] < 0 || v[1] >= EFFECT_COUNT ||
        v[2] < 1 || v[2] > 100 || v[3] < 1 || v[3] > 100)
      return sendError(400, F("Backup file: invalid light settings"));
    ns.brightness = v[0]; ns.effect = v[1]; ns.speed = v[2]; ns.low = v[3];
    doLight = true;
  }

  if (server.hasArg("sched")) {
    memset(ns.schedules, 0, sizeof(ns.schedules));
    int count = 0;
    bool ok = forEachPart(server.arg("sched"), [&](const String &part) {
      if (count >= MAX_SCHEDULES) return false;
      if (parseNums(part.c_str(), v, 7) != 7) return false;
      if (v[0] < 0 || v[0] > 23 || v[1] < 0 || v[1] > 59 || v[2] < 1 || v[2] > 127 ||
          v[4] < 1 || v[4] > 100 || v[5] < 0 || v[5] >= EFFECT_COUNT) return false;
      Schedule &s = ns.schedules[count++];
      s.used = 1;
      s.hour = v[0]; s.minute = v[1]; s.days = v[2];
      s.action = v[3] ? 1 : 0; s.brightness = v[4]; s.effect = v[5];
      s.enabled = v[6] ? 1 : 0;
      return true;
    });
    if (!ok) return sendError(400, F("Backup file: invalid schedules"));
    doSched = true;
  }

  if (server.hasArg("host")) {
    String host = server.arg("host");
    host.toLowerCase();
    String tz = server.arg("tz");
    float w = server.arg("watts").toFloat();
    if (!validHostname(host) || tz.length() < 3 || tz.length() >= sizeof(nn.tz) ||
        !printableAscii(tz) || w < 0.1f || w > 200.0f)
      return sendError(400, F("Backup file: invalid device settings"));
    copyStr(nn.hostname, sizeof(nn.hostname), host.c_str());
    copyStr(nn.tz, sizeof(nn.tz), tz.c_str());
    nn.stripDeciWatts = (uint16_t)(w * 10 + 0.5f);
    doDev = true;
  }

  if (server.hasArg("ssid")) {
    String ssid = server.arg("ssid"), pass = server.arg("pass");
    if (ssid.length() < 1 || ssid.length() > 32 || (pass.length() && (pass.length() < 8 || pass.length() > 64)))
      return sendError(400, F("Backup file: invalid Wi-Fi settings"));
    copyStr(nn.ssid, sizeof(nn.ssid), ssid.c_str());
    copyStr(nn.pass, sizeof(nn.pass), pass.c_str());
    doWifi = true;
  }

  if (server.hasArg("stats")) {
    String a = server.arg("stats");
    int bar = a.indexOf('|');
    if (bar < 0 || parseNums(a.substring(0, bar).c_str(), v, 2) != 2 || v[0] < 0 || v[1] < 0)
      return sendError(400, F("Backup file: invalid usage history"));
    nst.totalOnSec = v[0];
    nst.totalWh = v[1];
    memset(nst.days, 0, sizeof(nst.days));
    int count = 0;
    bool ok = forEachPart(a.substring(bar + 1), [&](const String &part) {
      if (parseNums(part.c_str(), v, 3) != 3) return false;
      if (v[0] < 20000101 || v[0] > 21001231 || v[1] < 0 || v[1] > 86400 || v[2] < 0) return false;
      if (count >= STATS_DAYS) return true;   // keep the first 14, ignore extras
      DayStat d = {(uint32_t)v[0], (uint32_t)v[1], (float)v[2]};
      int k = count++;
      while (k > 0 && nst.days[k - 1].day < d.day) { nst.days[k] = nst.days[k - 1]; k--; }   // newest first
      nst.days[k] = d;
      return true;
    });
    if (!ok) return sendError(400, F("Backup file: invalid usage history"));
    doStats = true;
  }

  if (server.hasArg("msgs")) {
    String a = server.arg("msgs");
    int nl = a.indexOf('\n');
    String head = nl < 0 ? a : a.substring(0, nl);
    if (parseNums(head.c_str(), v, 2) != 2 || v[0] < 60 || v[0] > 1000 || v[1] < 0 || v[1] > 10)
      return sendError(400, F("Backup file: invalid messages"));
    memset(nm.text, 0, sizeof(nm.text));
    nm.unitMs = v[0];
    nm.repeat = v[1];
    int count = 0, start = nl < 0 ? a.length() : nl + 1;
    while (start < (int)a.length()) {
      int end = a.indexOf('\n', start);
      if (end < 0) end = a.length();
      String line = a.substring(start, end);
      start = end + 1;
      if (!line.length()) continue;
      if (count >= MAX_MSGS || !normalizeMsg(line, nm.text[count], MSG_LEN))
        return sendError(400, F("Backup file: invalid messages"));
      count++;
    }
    doMsgs = true;
  }

  if (!doLight && !doSched && !doDev && !doWifi && !doStats && !doMsgs) return sendError(400, F("Nothing to restore"));

  bool restart = (doDev && strcmp(nn.hostname, net.hostname) != 0) ||
                 (doWifi && (strcmp(nn.ssid, net.ssid) != 0 || strcmp(nn.pass, net.pass) != 0));
  bool tzChanged = doDev && strcmp(nn.tz, net.tz) != 0;

  settings = ns;
  net = nn;
  stats = nst;
  if (doMsgs) { msgs = nm; stopMorse(nullptr); }
  if (doLight) restartEffect();
  if (doStats) { pendingOnSec = 0; pendingWh = 0; }
  saveAll();
  if (tzChanged) applyTimezone();
  lastScheduleMinute = -1;

  char parts[64] = "";
  if (doLight) appendPart(parts, sizeof(parts), "light");
  if (doSched) appendPart(parts, sizeof(parts), "schedules");
  if (doDev)   appendPart(parts, sizeof(parts), "device");
  if (doWifi)  appendPart(parts, sizeof(parts), "Wi-Fi");
  if (doStats) appendPart(parts, sizeof(parts), "usage");
  if (doMsgs)  appendPart(parts, sizeof(parts), "messages");
  String src = webSource();
  addLog(LOG_SYSTEM, "Restored from backup (%s) · %s", parts, src.c_str());
  if (restart) restartAtMs = millis() + 1500;

  String j = F("{\"ok\":true,\"restart\":");
  j += restart ? F("true") : F("false");
  j += '}';
  sendJson(j);
}

// ---------------------------------------------------------------------------
//  App icon / manifest ("Add to Home Screen")
// ---------------------------------------------------------------------------
void sendPng(const uint8_t *data, size_t len) {
  server.sendHeader(F("Cache-Control"), F("max-age=604800"));
  server.send_P(200, "image/png", (PGM_P)data, len);
}

void handleManifest() {
  server.sendHeader(F("Cache-Control"), F("max-age=86400"));
  server.send_P(200, "application/manifest+json", MANIFEST_JSON);
}

void handleNotFound() {
  if (captiveRedirect()) return;
  sendError(404, F("Not found"));
}

// ---------------------------------------------------------------------------
//  Home Assistant over MQTT (optional, Settings > Home Assistant)
//  The light joins Home Assistant through its MQTT broker (e.g. the Mosquitto
//  add-on) and announces itself with MQTT discovery, so it shows up on its
//  own as a dimmable light with the effects list. Every change, from any
//  source (page, schedule, timer, Home Assistant), is sent back as state.
//  Topics: koutai/<name>/set, /state, /status (online/offline, retained).
// ---------------------------------------------------------------------------
#define MQTT_RETRY_MIN_MS 5000UL
#define MQTT_RETRY_MAX_MS 300000UL

WiFiClient   mqttNet;
PubSubClient mqtt(mqttNet);
uint32_t mqttRetryAtMs = 0;
uint32_t mqttRetryDelayMs = MQTT_RETRY_MIN_MS;
bool     mqttWasUp = false;
bool     mqttAnnounce = false;               // (re)send discovery + availability
int16_t  pubOn = -1, pubBri = -1, pubFx = -1; // last state sent
uint32_t pubAtMs = 0;
char     mqttBase[48];   // "koutai/<name>"
char     mqttId[20];     // "koutai_<chip id>", also the Home Assistant unique id

void mqttTopic(char *buf, size_t n, const char *suffix) {
  snprintf(buf, n, "%s/%s", mqttBase, suffix);
}

void mqttDiscoveryTopic(char *buf, size_t n) {
  snprintf(buf, n, MQTT_DISCOVERY_PREFIX "/light/%s/config", mqttId);
}

// Retained config that makes the light appear in Home Assistant.
void mqttPublishDiscovery() {
  String j;
  j.reserve(720);
  j += F("{\"~\":\""); j += mqttBase;
  j += F("\",\"name\":null,\"uniq_id\":\""); j += mqttId;
  j += F("\",\"schema\":\"json\",\"cmd_t\":\"~/set\",\"stat_t\":\"~/state\",\"avty_t\":\"~/status\""
         ",\"brightness\":true,\"brightness_scale\":100,\"supported_color_modes\":[\"brightness\"]"
         ",\"effect\":true,\"effect_list\":[");
  for (uint8_t i = 0; i < EFFECT_COUNT; i++) {
    if (i) j += ',';
    jsonStr(j, FX_NAMES[i]);
  }
  j += F("],\"dev\":{\"ids\":[\""); j += mqttId;
  j += F("\"],\"name\":");          jsonStr(j, net.hostname);
  j += F(",\"mf\":\"Koutai\",\"mdl\":\"ESP8266 LED strip\",\"sw\":\"" FW_VERSION "\",\"configuration_url\":\"http://");
  j += WiFi.localIP().toString();
  j += F("/\"}}");

  char t[80];
  mqttDiscoveryTopic(t, sizeof(t));
  // Streamed, so the client's small receive buffer is enough.
  mqtt.beginPublish(t, j.length(), true);
  mqtt.print(j);
  mqtt.endPublish();
}

void mqttPublishState() {
  char t[64], b[100];
  mqttTopic(t, sizeof(t), "state");
  snprintf(b, sizeof(b), "{\"state\":\"%s\",\"brightness\":%u,\"effect\":\"%s\",\"color_mode\":\"brightness\"}",
           settings.isOn ? "ON" : "OFF", settings.brightness, FX_NAMES[settings.effect]);
  if (mqtt.publish(t, b, true)) {
    pubOn = settings.isOn; pubBri = settings.brightness; pubFx = settings.effect;
  }
  pubAtMs = millis();
}

// Points at the value after "key": in a flat JSON object, or nullptr.
const char *jsonVal(const char *s, const char *key) {
  char pat[16];
  snprintf(pat, sizeof(pat), "\"%s\"", key);
  const char *p = strstr(s, pat);
  if (!p) return nullptr;
  p += strlen(pat);
  while (*p == ' ') p++;
  if (*p != ':') return nullptr;
  p++;
  while (*p == ' ') p++;
  return p;
}

// Commands from Home Assistant: {"state":"ON","brightness":40,"effect":"Drift"}
void onMqttMessage(char *topic, uint8_t *payload, unsigned int len) {
  char m[200];
  if (len >= sizeof(m)) return;
  memcpy(m, payload, len);
  m[len] = 0;

  if (strcmp(topic, MQTT_DISCOVERY_PREFIX "/status") == 0) {
    if (strncmp(m, "online", 6) == 0) mqttAnnounce = true;   // Home Assistant restarted
    return;
  }

  int on = -1, b = -1, e = -1;
  const char *v;
  if ((v = jsonVal(m, "state"))) {
    if (strncmp(v, "\"ON\"", 4) == 0) on = 1;
    else if (strncmp(v, "\"OFF\"", 5) == 0) on = 0;
  }
  if ((v = jsonVal(m, "brightness"))) b = constrain(atoi(v), 1, 100);
  if ((v = jsonVal(m, "effect")) && *v == '"') {
    v++;
    for (uint8_t i = 0; i < EFFECT_COUNT; i++) {
      size_t n = strlen(FX_NAMES[i]);
      if (strncmp(v, FX_NAMES[i], n) == 0 && v[n] == '"') e = i;
    }
  }
  if (on == -1 && b == -1 && e == -1) return;

  const char *src = "Home Assistant";
  if (on != -1) stopMorse(src);   // like the power button on the page
  if ((b != -1 || e != -1) && on == -1 && !settings.isOn) on = 1;
  setLight(on, b, src, e);
  pubOn = -1;   // always answer, so Home Assistant shows what really happened
}

const char *mqttErrText(int s) {
  switch (s) {
    case MQTT_CONNECTION_TIMEOUT:     return "no answer";
    case MQTT_CONNECT_FAILED:         return "not reachable";
    case MQTT_CONNECT_BAD_CREDENTIALS:
    case MQTT_CONNECT_UNAUTHORIZED:   return "wrong user or password";
    default:                          return "refused";
  }
}

// Disconnects. forget = also remove the light from Home Assistant.
void mqttStop(bool forget) {
  if (mqtt.connected()) {
    char t[80];
    if (forget) {
      mqttDiscoveryTopic(t, sizeof(t));
      mqtt.publish(t, (const uint8_t *)"", 0, true);
      mqttTopic(t, sizeof(t), "state");
      mqtt.publish(t, (const uint8_t *)"", 0, true);
    }
    mqttTopic(t, sizeof(t), "status");
    mqtt.publish(t, "offline", true);
    mqtt.disconnect();
  }
  mqttWasUp = false;
}

// Applies the saved settings (at start-up and after saving them).
void mqttBegin() {
  snprintf(mqttId, sizeof(mqttId), "koutai_%06x", ESP.getChipId());
  snprintf(mqttBase, sizeof(mqttBase), "koutai/%s", net.hostname);
  mqtt.setServer(mqttCfg.host, mqttCfg.port);
  mqtt.setCallback(onMqttMessage);
  mqttNet.setTimeout(2000);   // a broker that's down stalls the loop at most ~2 s per try
  mqttRetryAtMs = millis();
  mqttRetryDelayMs = MQTT_RETRY_MIN_MS;
  mqttStatus = mqttCfg.enabled ? 1 : 0;
  notifyState();
}

void mqttLoop() {
  if (!mqttCfg.enabled) return;
  if (netState != NET_ONLINE || WiFi.status() != WL_CONNECTED) {
    if (mqttWasUp) { mqtt.disconnect(); mqttWasUp = false; mqttStatus = 1; notifyState(); }
    return;
  }
  if (!mqtt.connected()) {
    if (mqttWasUp) {
      mqttWasUp = false;
      mqttStatus = 1;
      addLog(LOG_SYSTEM, "Home Assistant link lost, reconnecting");
      mqttRetryAtMs = millis() + MQTT_RETRY_MIN_MS;
      mqttRetryDelayMs = MQTT_RETRY_MIN_MS;
    }
    if ((int32_t)(millis() - mqttRetryAtMs) < 0) return;

    char will[64], cid[24];
    mqttTopic(will, sizeof(will), "status");
    snprintf(cid, sizeof(cid), "koutai-%06x", ESP.getChipId());
    bool hasUser = mqttCfg.user[0] != 0;
    if (!mqtt.connect(cid, hasUser ? mqttCfg.user : nullptr, hasUser ? mqttCfg.pass : nullptr,
                      will, 0, true, "offline")) {
      mqttRetryAtMs = millis() + mqttRetryDelayMs;
      mqttRetryDelayMs = std::min<uint32_t>(mqttRetryDelayMs * 2, MQTT_RETRY_MAX_MS);
      if (mqttStatus != 3) {
        mqttStatus = 3;
        addLog(LOG_SYSTEM, "Home Assistant: can't connect to %s (%s)", mqttCfg.host, mqttErrText(mqtt.state()));
      }
      return;
    }
    mqttWasUp = true;
    mqttStatus = 2;
    mqttRetryDelayMs = MQTT_RETRY_MIN_MS;
    addLog(LOG_SYSTEM, "Home Assistant connected (MQTT %s)", mqttCfg.host);
    char t[64];
    mqttTopic(t, sizeof(t), "set");
    mqtt.subscribe(t);
    mqtt.subscribe(MQTT_DISCOVERY_PREFIX "/status");
    mqttAnnounce = true;
  }
  mqtt.loop();
  if (mqttAnnounce) {
    mqttAnnounce = false;
    mqttPublishDiscovery();
    char t[64];
    mqttTopic(t, sizeof(t), "status");
    mqtt.publish(t, "online", true);
    pubOn = -1;
  }
  // Slider drags send at most 4 updates a second.
  if ((pubOn != settings.isOn || pubBri != settings.brightness || pubFx != settings.effect) &&
      millis() - pubAtMs >= 250) mqttPublishState();
}

// POST /api/mqtt/save  on host port user [pw]   (needs password)
// Turning it off also removes the light from Home Assistant.
void handleMqttSave() {
  if (!checkAuth()) return;
  bool on = server.arg("on") == "1";
  String host = server.arg("host"); host.trim();
  String user = server.arg("user"); user.trim();
  String pw = server.arg("pw");
  long port = argLong("port", 1883);

  if (on && !host.length()) return sendError(400, F("Type the broker address"));
  if (host.length() >= sizeof(mqttCfg.host) || !printableAscii(host) || host.indexOf(' ') >= 0)
    return sendError(400, F("Invalid broker address"));
  if (port < 1 || port > 65535) return sendError(400, F("Port: 1-65535"));
  if (user.length() >= sizeof(mqttCfg.user) || !printableAscii(user)) return sendError(400, F("User: up to 31 characters"));
  if (pw.length() >= sizeof(mqttCfg.pass) || !printableAscii(pw)) return sendError(400, F("Password: up to 63 characters"));

  mqttStop(mqttCfg.enabled && !on);
  copyStr(mqttCfg.host, sizeof(mqttCfg.host), host.c_str());
  copyStr(mqttCfg.user, sizeof(mqttCfg.user), user.c_str());
  if (pw.length()) copyStr(mqttCfg.pass, sizeof(mqttCfg.pass), pw.c_str());
  if (!user.length()) mqttCfg.pass[0] = 0;
  mqttCfg.port = (uint16_t)port;
  bool was = mqttCfg.enabled;
  mqttCfg.enabled = on ? 1 : 0;
  saveAll();
  mqttBegin();

  String src = webSource();
  if (on != was) addLog(LOG_SYSTEM, on ? "Home Assistant link turned on · %s" : "Home Assistant link turned off · %s", src.c_str());
  else addLog(LOG_SYSTEM, "Home Assistant settings changed · %s", src.c_str());
  sendJson(F("{\"ok\":true}"));
}

// ---------------------------------------------------------------------------
//  OTA
// ---------------------------------------------------------------------------
void setupOta() {
  ArduinoOTA.setHostname(net.hostname);
  ArduinoOTA.setPassword(net.adminPass);
  ArduinoOTA.onStart([]() {
    Serial.println(F("[ota] update started"));
    saveAll();   // keep settings and today's usage
  });
  ArduinoOTA.onEnd([]() { Serial.println(F("\n[ota] done, rebooting")); });
  ArduinoOTA.onProgress([](unsigned int done, unsigned int total) {
    static uint8_t last = 255;
    uint8_t pct = done * 100 / total;
    if (pct / 10 != last / 10) { last = pct; Serial.printf("[ota] %u%%\n", pct); }
  });
  ArduinoOTA.onError([](ota_error_t e) { addLog(LOG_SYSTEM, "Firmware update failed (error %u)", (unsigned)e); });

  // Browser upload page at /update, protected by user name + admin password.
  httpUpdater.setup(&server, "/update", ADMIN_USERNAME, net.adminPass);
}

// Turns on Arduino IDE uploads and the /update page, but only once an admin
// password exists (an empty password would leave them open to anyone).
void enableOta() {
  if (otaConfigured || !net.adminPass[0]) return;
  setupOta();
  otaConfigured = true;
  if (netState == NET_ONLINE && !otaStarted) {
    ArduinoOTA.begin(false);
    otaStarted = true;
  }
}

// ---------------------------------------------------------------------------
//  Setup / loop
// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(50);
  Serial.println(F("\n\nKoutai LED controller " FW_VERSION));

  pinMode(LED_PIN, OUTPUT);
  analogWriteRange(PWM_RANGE);
  analogWriteFreq(PWM_FREQUENCY);
  writeDuty(0);  // start OFF; the loop fades to the saved state

  loadAll();
  randomSeed(ESP.getChipId() ^ micros());
  briLevel = settings.brightness / 100.0f;
  restartEffect();

  addLog(LOG_SYSTEM, "Started (v" FW_VERSION ", %s)", ESP.getResetReason().c_str());
  applyTimezone();
  setupWifi();

  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/state", HTTP_GET, sendState);
  server.on("/api/light", HTTP_POST, handleLight);
  server.on("/api/timer", HTTP_POST, handleTimer);
  server.on("/api/schedule", HTTP_POST, handleScheduleSave);
  server.on("/api/schedule/delete", HTTP_POST, handleScheduleDelete);
  server.on("/api/log", HTTP_GET, handleLog);
  server.on("/api/stats", HTTP_GET, handleStats);
  server.on("/api/auth", HTTP_POST, handleAuth);
  server.on("/api/settings", HTTP_GET, handleSettingsGet);
  server.on("/api/settings", HTTP_POST, handleSettingsSave);
  server.on("/api/wifi/scan", HTTP_GET, handleWifiScan);
  server.on("/api/wifi/save", HTTP_POST, handleWifiSave);
  server.on("/api/wifi/status", HTTP_GET, handleWifiStatus);
  server.on("/api/restart", HTTP_POST, handleRestart);
  server.on("/api/morse/play", HTTP_POST, handleMorsePlay);
  server.on("/api/morse/stop", HTTP_POST, handleMorseStop);
  server.on("/api/morse/settings", HTTP_POST, handleMorseSettings);
  server.on("/api/morse/save", HTTP_POST, handleMorseSave);
  server.on("/api/morse/delete", HTTP_POST, handleMorseDelete);
  server.on("/api/backup", HTTP_GET, handleBackup);
  server.on("/api/restore", HTTP_POST, handleRestore);
  server.on("/manifest.webmanifest", HTTP_GET, handleManifest);
  server.on("/icon-192.png", HTTP_GET, []() { sendPng(ICON_192, sizeof(ICON_192)); });
  server.on("/icon-512.png", HTTP_GET, []() { sendPng(ICON_512, sizeof(ICON_512)); });
  server.on("/apple-touch-icon.png", HTTP_GET, []() { sendPng(ICON_APPLE_180, sizeof(ICON_APPLE_180)); });
  server.on("/apple-touch-icon-precomposed.png", HTTP_GET, []() { sendPng(ICON_APPLE_180, sizeof(ICON_APPLE_180)); });
  server.on("/favicon.ico", HTTP_GET, []() { sendPng(ICON_192, sizeof(ICON_192)); });
  server.on("/api/admin/create", HTTP_POST, handleAdminCreate);
  server.on("/api/login", HTTP_POST, handleLogin);
  server.on("/api/logout", HTTP_POST, handleLogout);
  server.on("/api/login/save", HTTP_POST, handleLoginSave);
  server.on("/api/mqtt/save", HTTP_POST, handleMqttSave);
  server.collectHeaders("Cookie");   // for the page login cookie
  server.onNotFound(handleNotFound);
  enableOta();
  server.begin();

  webSocket.begin();
  webSocket.onEvent(onWsEvent);
  applyWsLogin();
  mqttBegin();
  Serial.println(F("[http] page on port 80, live updates on port 81"));
}

void loop() {
  handleWifi();
  server.handleClient();
  webSocket.loop();
  if (otaStarted) ArduinoOTA.handle();
  if (mdnsStarted) MDNS.update();

  checkClock();
  checkTimer();
  checkSchedules();
  checkSleepFade();
  tickMorse();
  updateOutput();
  tickStats();
  handleSave();
  handleBroadcast();
  mqttLoop();

  if (restartAtMs && (int32_t)(millis() - restartAtMs) >= 0) {
    mqttStop(false);
    saveAll();
    delay(100);
    ESP.restart();
  }
}
