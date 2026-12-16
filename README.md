# Koutai (光帯) – ESP8266 LED strip controller

Web page (served by the ESP8266 itself) to control a 5 V LED strip from any device on your Wi-Fi:

- **ON / OFF** button and **brightness slider** (smooth fade)
- **Effects**:
  - *Solid* – steady light
  - *Breathe* – smooth fade between near-dark and full
  - *Ocean waves* – overlapping swells at different speeds, never quite repeating
  - *Drift* – brightness wanders slowly and randomly between *Low* and the brightness slider
  - *Tide* – a slow breathe between *Low* and the brightness slider
  - *Sleep fade* – dims gradually to off over 1–60 min, then switches OFF
- **Timer**: "turn OFF (or ON) in X hours/minutes", with quick presets
- **Schedules**: up to 12 weekly entries (time + days + ON/OFF + brightness + effect), stored in flash, clock synced via NTP
- **Instant sync**: every open page (phone, PC…) updates the moment anything changes
- **Wi-Fi setup from your phone**: if the light can't connect, it opens its own **Koutai-Setup** network with a list of networks to pick from
- **Settings tab**: Wi-Fi, device name, timezone, admin password and strip power, without recompiling
- **Activity tab**: log of what happened and why ("Turned OFF · Sleep fade finished"), hours lit per day and estimated energy
- **Messages**: blink saved words in Morse code ("COFFEE" included), up to 8 messages
- **Backup / restore**: save schedules, messages, settings and usage history to a file and load them back
- **Install as an app**: home-screen icon that opens like an app
- **Home Assistant** (optional): joins over MQTT and appears there by itself as a dimmable light with the effects

> The sketch lives in the `koutai/` folder: open `koutai/koutai.ino` in the Arduino IDE.
> There are **no secrets in the code**: `config.h` holds only hardware settings and defaults, so it's safe to
> commit and identical on every machine. Wi-Fi details and the admin password are entered on the light's own page
> and stored on the light (see *First-time setup*).

## Files

| File | Purpose |
|---|---|
| `koutai.ino` | Main sketch (Wi-Fi + setup network, web server, live updates, API, timer, schedules, effects, log, stats, MQTT) |
| `webpage.h` | The web page (HTML/CSS/JS in flash, no internet needed to load it) |
| `icons.h` | App icons and manifest for "Add to Home Screen" (generated, no need to edit) |
| `config.h` | LED pin, PWM, default name/timezone, setup network (no secrets) |

## Wiring (single-colour 5 V strip, 2 wires: `+5V` and `−`)

The ESP8266 pin gives only 3.3 V / ~12 mA, so the strip is switched through an N-channel **logic-level** MOSFET on its negative wire (low-side switch).

```
 5V PSU (+) ───────────────┬──────────────────► LED strip +5V
                           │
                           └──► ESP8266 VIN / 5V pin

 ESP8266 D1 (GPIO5) ──[ 220 Ω ]──┬──► MOSFET Gate
                                 │
                              [ 10 kΩ ]
                                 │
 5V PSU (−) ──┬──────────────────┴──► MOSFET Source
              │
              └──► ESP8266 GND        MOSFET Drain ──► LED strip −
```

- Good MOSFETs: **IRLZ44N, IRLB8721, IRL540N** (TO-220) or **AO3400** (SMD). They switch fully at 3.3 V.
- Avoid IRF520 / IRFZ44N "modules" — they are *not* logic-level and will run hot or not turn fully on.
- The 10 kΩ pull-down keeps the strip off while the ESP boots.
- **The GND of the PSU and the ESP8266 must be connected.**
- Size the power supply from the strip's label (watts per metre × length ÷ 5 V) plus ~20 % headroom.
  Example: 2 m of 14.4 W/m strip ≈ 5.8 A → use a 5 V 7–8 A supply. For long runs, feed power at both ends.

## Setup

1. Arduino IDE → *File › Preferences* → Additional boards URL:
   `https://arduino.esp8266.com/stable/package_esp8266com_index.json`
2. *Tools › Board › Boards Manager* → install **esp8266** (3.x).
3. *Sketch › Include Library › Manage Libraries* → search **WebSockets** → install **"WebSockets" by Markus Sattler**,
   then search **PubSubClient** → install **"PubSubClient" by Nick O'Leary**.
4. Open `koutai/koutai.ino`, check the LED pin in `config.h`, select your board (e.g. *NodeMCU 1.0* or
   *LOLIN(WEMOS) D1 mini*), set *Tools › Flash Size* to a layout with OTA space (e.g. `4MB (FS:2MB OTA:~1019KB)`) and upload over USB.
5. Do the **first-time setup** below from your phone.
6. From then on, open **http://koutai.local** from any device on your Wi-Fi.

## First-time setup

1. On your phone, join the Wi-Fi network **Koutai-Setup**. A "sign in to network" page should pop up;
   if it doesn't, open **http://192.168.4.1**.
2. The page opens on **Settings** and asks you to **create an admin password** (8-32 characters).
   It protects the Settings tab, the `/update` page and Arduino IDE network uploads; until it exists they are all locked.
   It's stored only on the light and can't be read back, so keep it in a password manager.
3. **Scan for networks**, pick yours, type its password and tap **Connect**.
4. When it says *Connected*, switch your phone back to your home Wi-Fi and open **http://koutai.local**.

Firmware updates keep everything entered here, so new versions never need secrets.
Future features that need one (e.g. an API key) get a field in Settings and are stored the same way.

Tip: reserve the ESP's IP in your router (DHCP reservation) so the address never changes, and bookmark it / "Add to Home Screen" on your phone.

## Wi-Fi setup from your phone

If the light can't join your Wi-Fi (none saved, wrong password, new router…) it opens its own network:

1. On your phone, join the Wi-Fi network **Koutai-Setup**. A "sign in to network" page should pop up;
   if it doesn't, open **http://192.168.4.1** in the browser.
2. The page opens on **Settings**. Type the admin password and tap *Unlock* (or create one, if it's the very first setup).
3. Tap *Scan for networks*, pick yours, type its password and tap *Connect*.
4. When it says *Connected*, switch your phone back to your home Wi-Fi and open **http://koutai.local**.

When does the setup network open?
- At power-up, if your Wi-Fi isn't reachable within `WIFI_CONNECT_TIMEOUT_S` (30 s).
- If the light was connected and loses Wi-Fi for `WIFI_LOST_TIMEOUT_S` (2 min), e.g. the router restarts.
  While nobody is connected to the setup network, it keeps retrying your Wi-Fi every 2 minutes and closes
  the setup network by itself as soon as it reconnects. The light, schedules and timer keep working meanwhile
  (schedules need the clock, which keeps running once it has synced).

Changing networks from the Settings tab while connected is safe: if the new network doesn't work within
20 seconds, the light goes back to the previous one by itself.

## Settings tab

Protected by the admin password you created at first setup. It covers
Wi-Fi, the device **name** (the `http://<name>.local` address), **timezone**, the **admin password** and the
**strip power** used for energy estimates. Changing the name or password restarts the light.
**Forgot the admin password?** Set `RESET_SAVED_NETWORK` to `true` in `config.h`, upload over USB, then set it
back to `false` and upload again. The light forgets its Wi-Fi, password, name, timezone and strip power and starts the
first-time setup again; schedules, messages and usage history are kept. It also turns the page login off.

### Page login (optional)

Off by default. Turn on **Require login** in Settings › *Page login* and choose a user name and password (4-32
characters). From then on the page shows a sign-in screen, and the control API and the live updates refuse anyone
who isn't signed in. A browser stays signed in for a year (cookie), until you tap **Sign out** or
**Sign out all other devices**. The admin account (`admin` + admin password) is always accepted on the sign-in
screen, so you can't lock yourself out. Only a salted hash of the login password is stored. After 5 wrong tries,
sign-in pauses for 30 seconds.

### Home Assistant (optional)

Off by default. The light talks to Home Assistant over MQTT and announces itself (MQTT discovery), so it shows up
as a light with on/off, brightness and the effects list, and every change made on the page, by a schedule or by the
timer shows up in Home Assistant right away.

1. In Home Assistant: *Settings › Apps › Install app* (called *Add-ons* before 2026.2) → install **Mosquitto broker** and start it.
2. *Settings › People › Users* (advanced mode on) → add a user for the light, e.g. `koutai`, with a password.
   Mosquitto accepts any Home Assistant user.
3. *Settings › Devices & services*: Home Assistant offers to set up the discovered **MQTT** integration → *Submit*.
4. On the light: Settings › *Home Assistant* → tick **Connect to Home Assistant**, type Home Assistant's **IP address**
   (e.g. `192.168.0.10`; `homeassistant.local` doesn't work from the ESP8266), port `1883`, the user and password → *Save*.
   The status line turns to *connected* and the light appears under *Settings › Devices & services › MQTT*.

Topics (`<name>` is the device name): `koutai/<name>/set` (commands, JSON), `koutai/<name>/state` (retained JSON),
`koutai/<name>/status` (`online`/`offline`, also sent by the broker if the light drops off). The discovery config is at
`homeassistant/light/koutai_<chip id>/config`. Unticking the box removes the light from Home Assistant.
If the broker is down the light keeps working and retries every 5 s, backing off to every 5 min.
The MQTT password is stored on the light as-is (like the Wi-Fi password) and is not included in backups.

## Activity tab

- **Usage**: hours lit today and over the last 7 days, estimated energy over 14 days, and a bar per day.
  Energy = strip power × brightness actually output, so dimmed or breathing light counts proportionally.
  Daily totals are saved to flash every `STATS_SAVE_MINUTES` (60) and whenever the light is switched, so a
  power cut loses at most the last hour.
- **Activity log**: the last 40 events with what caused them (web + which device's IP, schedule, timer,
  Sleep fade, Wi-Fi, restarts). It lives in RAM and starts fresh after each restart.

## Messages (Morse code)

The **Messages** card on the Control tab holds up to 8 saved messages; "COFFEE" is there to start with.

- **▶** blinks a message: light on for dots and dashes, dark in between, at the current brightness.
  When it finishes, the light goes back to exactly what it was doing (off, on, or an effect).
- **Speed**: Slow / Normal / Fast (a dot lasts 400 / 250 / 150 ms). "COFFEE" takes about 17 s at Normal.
- **Repeat**: once, 3 times, or until you press **Stop**. The power button also stops a message.
- **+ Add message**: up to 31 characters: letters, numbers, spaces and `. , ? ! / - @ & = + : '`.
  The Morse code appears under the text as you type; **Try** blinks it without saving.
  Tap a saved message to edit it.

Timing follows the standard: dash = 3 dots, 1 dot between symbols, 3 between letters, 7 between words.

## Backup and restore

In **Settings › Backup** (after unlocking):

- **Download backup** saves a `.json` file with your schedules, light settings (brightness, effect, speed, Low),
  device name, timezone, strip power and usage history. The Wi-Fi password is only included if you tick the box;
  the admin password is never included.
- **Restore from file** shows what the file contains and lets you choose which parts to load:
  schedules and light settings, device settings, Wi-Fi (only if the file has the password) and usage history.
  Restoring replaces those parts completely (e.g. the schedule list), and the file is fully checked before anything changes.
  If the name or Wi-Fi changes, the light restarts.

Handy after `RESET_SAVED_NETWORK`, after a firmware change that resets saved settings, or to set up a second light the same way.

## Install as an app

Settings has an **Install as app** card with the right steps for the device you're using:

- **iPhone / iPad (Safari):** Share → *Add to Home Screen*. Opens full-screen with the 光 icon.
- **Android (Chrome):** ⋮ → *Add to Home screen*. Because the light uses plain `http`, Chrome adds a shortcut that
  opens in a normal Chrome tab. For the full-screen app version: open `chrome://flags/#unsafely-treat-insecure-origin-as-secure`,
  add `http://koutai.local` (and/or `http://<the light's IP>`), set it to *Enabled*, relaunch Chrome, then
  reopen the page: an **Install** button appears on the card.
- **Windows / Mac (Chrome or Edge):** menu → *Save and share* → *Create shortcut* → tick *Open as window*.

The icon works best if the address doesn't change: use `http://koutai.local`, or reserve the light's IP in your router.

## Updating over Wi-Fi (OTA)

The first upload must be over USB. After that, either method works:

1. Network updates are available once the admin password exists (first-time setup).
   *Tools › Flash Size* must be a layout with OTA space, e.g. `4MB (FS:2MB OTA:~1019KB)`.
2. **From the Arduino IDE:** *Tools › Port* lists `koutai at 192.168.x.x` under network ports.
   Select it and press Upload; enter the admin password when asked.
   If the port doesn't appear, allow the IDE through Windows Firewall (private networks) and restart the IDE.
3. **From a browser:** *Sketch › Export compiled binary* creates a `.bin` in the sketch folder.
   Open `http://koutai.local/update` (or the *Firmware update* link at the bottom of the page),
   log in with user `admin` and the admin password, choose the `.bin` and click *Update Firmware*.

The version shown at the bottom of the page (`FW_VERSION` in the sketch) confirms the new firmware is running.
Settings and schedules are kept. If an update ever breaks Wi-Fi (e.g. a wrong password), reflash over USB.

## HTTP API (if you want to automate it)

| Method | Path | Params |
|---|---|---|
| GET  | `/api/state` | – (returns JSON with state, timer, schedules, clock, network) |
| POST | `/api/light` | `on=0\|1\|toggle`, `brightness=1..100`, `effect=0..5` (Solid, Breathe, Ocean waves, Drift, Tide, Sleep fade), `speed=1..100` (Sleep fade: minutes 1..60), `low=1..100` |
| POST | `/api/timer` | `seconds=N&action=0\|1` or `cancel=1` |
| POST | `/api/schedule` | `id` (omit for new), `hour`, `minute`, `days` (bitmask, bit0=Sun), `action`, `brightness`, `effect`, `enabled` |
| POST | `/api/schedule/delete` | `id` |
| GET  | `/api/log` | – (activity log, newest first) |
| GET  | `/api/stats` | – (daily usage for the last 14 days + totals) |
| POST | `/api/morse/play` | `id=N` (saved message) or `text=...`, optional `repeat=0..10` (0 = until stopped), `unit=60..1000` (ms per dot) |
| POST | `/api/morse/stop` | – |
| POST | `/api/morse/save` | `text=...`, optional `id=N` to edit |
| POST | `/api/morse/delete` | `id=N` |
| GET  | `/api/backup[?wifi=1]` | – (backup file; needs password) |
| POST | `/api/restore` | parts of a backup, sent by the Settings page (needs password) |
| WS   | `ws://koutai.local:81/` | Pushes the same JSON as `/api/state` whenever something changes |

Settings endpoints (`/api/settings`, `/api/wifi/save`, `/api/restart`, `/api/backup`, `/api/restore`) need HTTP Basic auth with
user `admin` and the admin password. `POST /api/admin/create pw=...` creates the password and only works while none exists.

When the page login is on, every control endpoint above (and the WebSocket) also needs to be signed in: scripts
can send HTTP Basic auth with the login or the admin account, e.g.
`curl -u myuser:mypass -X POST -d on=toggle http://koutai.local/api/light`.
`POST /api/login user=..&pw=..` signs a browser in, `POST /api/logout` signs it out, and
`POST /api/login/save on=0|1 user=.. [pw=..] [signout=1]` (admin auth) changes the login.
`POST /api/mqtt/save on=0|1 host=.. port=.. user=.. [pw=..]` (admin auth) changes the Home Assistant link.

## Security notes

- No passwords or keys are in the source code or the repository.
- Secrets live in the light's flash memory. Someone with physical access to the board could read them out,
  as with most microcontroller projects.
- The light uses plain HTTP (the ESP8266 is too small for HTTPS with a web server), so passwords are only as private as
  your Wi-Fi. Keep it on a password-protected network and don't port-forward it to the internet.
- Backups include the Wi-Fi password only if you tick that box; the admin password is never included.
  The page login isn't included either, so set it again after restoring onto a new light.
- The admin password is stored as-is on the light, because the Arduino IDE upload and `/update` need it that way.
  The page login password is stored only as a salted hash.

Example: `curl -X POST -d on=toggle http://koutai.local/api/light`

## Notes

- The timer lives in RAM: it is cancelled if the board reboots. Schedules, brightness and (optionally) the ON/OFF state survive power cuts.
- Schedules need internet access for NTP; until the clock syncs the page shows a warning and schedules wait.
- The control and activity pages have no login — anyone on your Wi-Fi can use them. Settings and `/update` need the admin password. Don't port-forward the light to the internet (plain HTTP).
- Dimming uses PWM on the LED pin, so that pin must support it (D1, D2, D5, D6, D7). D0 (GPIO16) can only switch on/off.
- Tip: a 23:00 schedule with *ON · Sleep fade* dims the strip to off over the duration set on the page. Schedules use the speed / duration and Low values currently set on the page.
