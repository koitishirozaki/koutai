#pragma once
#include <pgmspace.h>

// Single-page web UI, stored in flash. No internet/CDN needed.
const char INDEX_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#111318">
<link rel="manifest" href="/manifest.webmanifest">
<link rel="icon" type="image/png" href="/icon-192.png">
<link rel="apple-touch-icon" href="/apple-touch-icon.png">
<meta name="mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-status-bar-style" content="black-translucent">
<meta name="apple-mobile-web-app-title" content="Koutai">
<title>Koutai</title>
<style>
:root{--bg:#111318;--card:#1b1e26;--line:#2a2f3a;--txt:#e9ecf2;--mut:#8a92a3;--acc:#ffc24b;--on:#ffc24b;--danger:#ff6b6b;--ok:#5ccf8a;--r:16px}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
body{margin:0;font:16px/1.4 system-ui,-apple-system,Segoe UI,Roboto,sans-serif;background:var(--bg);color:var(--txt)}
main{max-width:520px;margin:0 auto;padding:calc(16px + env(safe-area-inset-top)) 16px calc(40px + env(safe-area-inset-bottom))}
header{display:flex;justify-content:space-between;align-items:baseline;margin:4px 2px 14px}
h1{font-size:22px;margin:0;letter-spacing:.5px}
h2{font-size:13px;text-transform:uppercase;letter-spacing:1.2px;color:var(--mut);margin:0 0 12px;font-weight:600}
#clock{color:var(--mut);font-size:14px;font-variant-numeric:tabular-nums}
#conn{display:inline-block;width:8px;height:8px;border-radius:50%;background:var(--ok);margin-left:6px;vertical-align:middle}
#conn.off{background:var(--danger)}
nav.tabs{display:flex;gap:4px;background:var(--card);border:1px solid var(--line);border-radius:12px;padding:4px;margin-bottom:14px}
nav.tabs button{flex:1;border:0;background:transparent;color:var(--mut);padding:9px 0;border-radius:9px}
nav.tabs button.sel{background:#2a303c;color:var(--txt);font-weight:600}
.banner{background:rgba(255,194,75,.12);border:1px solid rgba(255,194,75,.4);color:var(--acc);border-radius:12px;padding:10px 12px;font-size:14px;margin-bottom:14px}
.card{background:var(--card);border:1px solid var(--line);border-radius:var(--r);padding:16px;margin-bottom:14px}
.power{width:100%;aspect-ratio:2.6/1;border:0;border-radius:14px;font-size:22px;font-weight:700;letter-spacing:1px;cursor:pointer;background:#252a35;color:var(--mut);transition:.25s}
.power.on{background:var(--on);color:#2a1f00;box-shadow:0 0 calc(var(--b,1)*40px) rgba(255,194,75,calc(var(--b,1)*.55))}
input[type=range]{width:100%;accent-color:var(--acc);height:28px}
.val{min-width:48px;text-align:right;font-variant-numeric:tabular-nums;color:var(--mut)}
.row{display:flex;gap:10px;align-items:center}
.row+.row{margin-top:12px}
.grow{flex:1}
button{font:inherit;border:1px solid var(--line);background:#252a35;color:var(--txt);border-radius:10px;padding:10px 14px;cursor:pointer}
button:active{transform:scale(.97)}
button.pri{background:var(--acc);border-color:var(--acc);color:#2a1f00;font-weight:600}
button.ghost{background:transparent}
button.danger{color:var(--danger)}
button:disabled{opacity:.4}
input[type=number],input[type=time],input[type=text],input[type=password],select{font:inherit;background:#12151b;color:var(--txt);border:1px solid var(--line);border-radius:10px;padding:9px 10px;width:100%}
label.s{font-size:13px;color:var(--mut);display:block;margin-bottom:4px}
.hint{font-size:13px;color:var(--mut);margin-top:6px}
.fx{display:grid;grid-template-columns:repeat(3,1fr);gap:8px}
.fx button{padding:10px 4px;font-size:14px}
.fx button.sel{background:var(--acc);border-color:var(--acc);color:#2a1f00;font-weight:600}
.presets{display:flex;flex-wrap:wrap;gap:8px}
.presets button{flex:1;padding:8px 6px;font-size:14px}
.countdown{font-size:34px;font-weight:700;font-variant-numeric:tabular-nums;text-align:center;margin:4px 0 2px}
.sub{text-align:center;color:var(--mut);font-size:14px;margin-bottom:12px}
.days{display:flex;gap:5px}
.days label{flex:1}
.days input{display:none}
.days span{display:block;text-align:center;padding:9px 0;border:1px solid var(--line);border-radius:9px;font-size:13px;color:var(--mut);cursor:pointer;user-select:none}
.days input:checked+span{background:var(--acc);border-color:var(--acc);color:#2a1f00;font-weight:600}
.sched{display:flex;align-items:center;gap:10px;padding:12px 0;border-top:1px solid var(--line)}
.sched:first-child{border-top:0;padding-top:0}
.sched .t{font-size:22px;font-weight:700;font-variant-numeric:tabular-nums}
.sched .d{font-size:13px;color:var(--mut)}
.sched.dis .t,.sched.dis .info{opacity:.4}
.tag{font-size:12px;padding:2px 8px;border-radius:20px;background:#252a35;color:var(--mut);margin-left:6px;vertical-align:middle}
.tag.on{background:rgba(255,194,75,.18);color:var(--acc)}
.sw{position:relative;width:46px;height:26px;flex:none}
.sw input{opacity:0;width:0;height:0}
.sw i{position:absolute;inset:0;background:#353b48;border-radius:26px;transition:.2s;cursor:pointer}
.sw i:before{content:"";position:absolute;width:20px;height:20px;left:3px;top:3px;background:#fff;border-radius:50%;transition:.2s}
.sw input:checked+i{background:var(--acc)}
.sw input:checked+i:before{transform:translateX(20px)}
.empty{color:var(--mut);font-size:14px;text-align:center;padding:6px 0}
.hidden{display:none!important}
#toast{position:fixed;left:50%;bottom:20px;transform:translateX(-50%);background:#333a48;color:#fff;padding:10px 16px;border-radius:10px;font-size:14px;opacity:0;transition:.3s;pointer-events:none;max-width:90%}
#toast.show{opacity:1}
.warn{color:var(--acc);font-size:13px;margin-top:8px}
.stats{display:flex;gap:8px;text-align:center}
.stats div{flex:1}
.stats b{display:block;font-size:21px;font-variant-numeric:tabular-nums}
.stats span{font-size:12px;color:var(--mut)}
.bars{display:flex;align-items:flex-end;gap:4px;height:120px;margin-top:16px}
.bars div{flex:1;display:flex;flex-direction:column;justify-content:flex-end;align-items:center;height:100%;cursor:pointer}
.bars i{display:block;width:100%;background:rgba(255,194,75,.45);border-radius:4px 4px 0 0;min-height:2px}
.bars div.today i,.bars div.sel i{background:var(--acc)}
.bars small{font-size:11px;color:var(--mut);margin-top:4px}
.log{list-style:none;margin:0;padding:0}
.log li{display:flex;gap:10px;padding:8px 0;border-top:1px solid var(--line);font-size:14px}
.log li:first-child{border-top:0;padding-top:0}
.log li.day{color:var(--mut);font-size:12px;text-transform:uppercase;letter-spacing:1px;border-top:0;padding:12px 0 2px}
.log time{color:var(--mut);min-width:64px;font-variant-numeric:tabular-nums;font-size:13px;padding-top:1px}
.log li.light span{color:var(--txt)}
.log li.sys span{color:#c3c9d4}
.net{display:flex;justify-content:space-between;gap:10px;padding:10px 2px;border-top:1px solid var(--line);cursor:pointer}
.net:first-child{border-top:0}
.net.sel{color:var(--acc)}
.net .m{color:var(--mut);font-size:13px;white-space:nowrap}
.msg-row{display:flex;align-items:center;gap:10px;padding:11px 0;border-top:1px solid var(--line)}
.msg-row:first-child{border-top:0;padding-top:0}
.msg-row .mt{font-weight:600;letter-spacing:1px;word-break:break-word}
.msg-row .mc,.mono{font-family:ui-monospace,SFMono-Regular,Consolas,monospace;font-size:12px;color:var(--mut);word-break:break-all;letter-spacing:1px}
.msg-row button{padding:8px 12px}
.morse-now{background:rgba(255,194,75,.1);border:1px solid rgba(255,194,75,.35);border-radius:12px;padding:12px;margin-bottom:12px;text-align:center}
.morse-now b{display:block;font-size:22px;letter-spacing:2px;color:var(--acc)}
.chk{display:flex;gap:10px;align-items:center;font-size:14px;margin:10px 0;cursor:pointer}
.chk input{width:18px;height:18px;margin:0;accent-color:var(--acc)}
.steps{margin:6px 0 0;padding-left:20px;font-size:14px;color:#c3c9d4}
.steps li{margin:4px 0}
.msg{font-size:14px;margin-top:12px;color:var(--mut)}
.msg.err{color:var(--danger)}
.msg.ok{color:var(--ok)}
/* Responsive: one column on phones; cards spread into columns on wider screens. */
@media (min-width:760px){
main{max-width:1040px}
.cols{display:grid;gap:0 14px;align-items:start;grid-template-columns:1fr 1fr}
#tab-ctl{grid-template-areas:"a c" "b c";grid-template-rows:auto 1fr}
.ga{grid-area:a}.gb{grid-area:b}.gc{grid-area:c}
#tab-set{columns:2;column-gap:14px}
#setBody{display:contents}
#tab-set .card{break-inside:avoid}
}
@media (min-width:1200px){
main{max-width:1440px}
#tab-ctl{grid-template-columns:repeat(3,1fr);grid-template-areas:"a b c";grid-template-rows:auto}
#tab-set{columns:3}
}
</style>
</head>
<body>
<main>
<header>
  <h1>&#x5149;&#x5E2F; Koutai</h1>
  <div id="clock">--:--<span id="conn" class="off"></span></div>
</header>

<div id="banner" class="banner hidden"></div>

<nav class="tabs">
  <button data-tab="ctl" class="sel">Control</button>
  <button data-tab="act">Activity</button>
  <button data-tab="set">Settings</button>
</nav>

<!-- ======================= CONTROL ======================= -->
<div id="tab-ctl" class="cols">
<div class="ga">
<section class="card">
  <button id="power" class="power">OFF</button>
  <div class="row" style="margin-top:14px">
    <span>&#9728;</span>
    <input id="bright" class="grow" type="range" min="1" max="100" value="100" aria-label="Brightness">
    <span id="brightVal" class="val">100%</span>
  </div>
</section>

<section class="card">
  <h2>Effect</h2>
  <div id="fx" class="fx"></div>
  <div class="row" id="speedRow" style="margin-top:14px">
    <span id="speedLbl" style="min-width:64px;color:var(--mut);font-size:14px">Speed</span>
    <input id="speed" class="grow" type="range" min="1" max="100" value="50" aria-label="Effect speed">
    <span id="speedVal" class="val">50</span>
  </div>
  <div class="row" id="lowRow">
    <span style="min-width:64px;color:var(--mut);font-size:14px">Low</span>
    <input id="low" class="grow" type="range" min="1" max="100" value="30" aria-label="Lowest level">
    <span id="lowVal" class="val">30%</span>
  </div>
  <div id="sleepInfo" class="sub hidden" style="margin:10px 0 0"></div>
</section>
</div>

<div class="gb">
<section class="card">
  <h2>Messages</h2>
  <div id="mNow" class="morse-now hidden">
    <b id="mNowText"></b>
    <div id="mNowCode" class="mono" style="margin:6px 0 4px"></div>
    <div id="mNowSub" class="hint" style="margin:0 0 10px"></div>
    <button id="mStop" class="danger" style="width:100%">Stop</button>
  </div>
  <div id="mList"></div>
  <div class="row" style="margin-top:12px">
    <div class="grow"><label class="s">Speed</label>
      <select id="mSpeed"><option value="400">Slow</option><option value="250">Normal</option><option value="150">Fast</option></select></div>
    <div class="grow"><label class="s">Repeat</label>
      <select id="mRep"><option value="1">Once</option><option value="3">3 times</option><option value="0">Until stopped</option></select></div>
  </div>
  <div class="row"><button id="mAdd" class="grow">+ Add message</button></div>
  <div id="mForm" class="hidden" style="margin-top:14px;border-top:1px solid var(--line);padding-top:14px">
    <div class="row"><div class="grow"><label class="s">Message</label>
      <input id="mText" type="text" maxlength="31" autocapitalize="characters" autocomplete="off" spellcheck="false" placeholder="e.g. DINNER IS READY"></div></div>
    <div id="mPreview" class="mono" style="margin-top:8px;min-height:16px"></div>
    <div id="mErr" class="msg err hidden"></div>
    <div class="row">
      <button id="mCancel" class="ghost grow">Cancel</button>
      <button id="mTry" class="grow">Try</button>
      <button id="mSave" class="pri grow">Save</button>
    </div>
  </div>
</section>
</div>

<div class="gc">
<section class="card">
  <h2>Timer</h2>
  <div id="timerRun" class="hidden">
    <div id="countdown" class="countdown">00:00</div>
    <div id="timerSub" class="sub"></div>
    <button id="timerCancel" class="danger" style="width:100%">Cancel timer</button>
  </div>
  <div id="timerSet">
    <div class="presets">
      <button data-min="5">5 min</button><button data-min="15">15 min</button>
      <button data-min="30">30 min</button><button data-min="60">1 h</button><button data-min="120">2 h</button>
    </div>
    <div class="row">
      <div class="grow"><label class="s">Hours</label><input id="tH" type="number" min="0" max="168" value="0" inputmode="numeric"></div>
      <div class="grow"><label class="s">Minutes</label><input id="tM" type="number" min="0" max="59" value="30" inputmode="numeric"></div>
    </div>
    <div class="row">
      <div class="grow"><label class="s">When it ends</label>
        <select id="tAct"><option value="0">Turn OFF</option><option value="1">Turn ON</option></select></div>
    </div>
    <div class="row"><button id="timerStart" class="pri grow">Start timer</button></div>
  </div>
</section>

<section class="card">
  <h2>Schedules</h2>
  <div id="schedList"></div>
  <div id="timeWarn" class="warn hidden">&#9888; Device clock not synced yet (no internet / NTP). Schedules will run once it syncs.</div>
  <div class="row" style="margin-top:12px"><button id="addBtn" class="grow">+ Add schedule</button></div>

  <div id="form" class="hidden" style="margin-top:14px;border-top:1px solid var(--line);padding-top:14px">
    <div class="row">
      <div class="grow"><label class="s">Time</label><input id="fTime" type="time" value="07:00" required></div>
      <div class="grow"><label class="s">Action</label>
        <select id="fAct"><option value="1">Turn ON</option><option value="0">Turn OFF</option></select></div>
    </div>
    <div class="row"><div class="grow"><label class="s">Days</label><div id="fDays" class="days"></div></div></div>
    <div class="row" id="fBrightRow">
      <div class="grow"><label class="s">Brightness</label><input id="fBright" type="range" min="1" max="100" value="100"></div>
      <span id="fBrightVal" class="val">100%</span>
    </div>
    <div class="row" id="fFxRow">
      <div class="grow"><label class="s">Effect</label><select id="fFx"></select></div>
    </div>
    <div class="row">
      <button id="fCancel" class="ghost grow">Cancel</button>
      <button id="fSave" class="pri grow">Save</button>
    </div>
  </div>
</section>
</div>
</div>

<!-- ======================= ACTIVITY ======================= -->
<div id="tab-act" class="cols hidden">
<section class="card">
  <h2>Usage</h2>
  <div class="stats">
    <div><b id="sToday">&ndash;</b><span>today</span></div>
    <div><b id="sWeek">&ndash;</b><span>last 7 days</span></div>
    <div><b id="sWh">&ndash;</b><span>energy, 14 days</span></div>
  </div>
  <div id="bars" class="bars"></div>
  <div id="barInfo" class="sub" style="margin:10px 0 0">Tap a bar for details</div>
  <div id="sTotal" class="hint" style="text-align:center"></div>
</section>
<section class="card">
  <h2>Activity log</h2>
  <ul id="log" class="log"></ul>
  <div class="hint" style="text-align:center;margin-top:12px">The log keeps the last 40 events and is cleared when the light restarts.</div>
</section>
</div>

<!-- ======================= SETTINGS ======================= -->
<div id="tab-set" class="hidden">
<section class="card hidden" id="createCard">
  <h2>Create admin password</h2>
  <div class="hint" style="margin:0 0 12px">First-time setup. This password protects the settings and firmware updates.
    It's stored only on the light and never shown again, so keep it somewhere safe.</div>
  <div class="row"><div class="grow"><input id="cPw" type="password" autocomplete="new-password" placeholder="New password (8-32 characters)"></div></div>
  <div class="row"><div class="grow"><input id="cPw2" type="password" autocomplete="new-password" placeholder="Repeat password"></div></div>
  <div class="row"><button id="cBtn" class="pri grow">Create password</button></div>
  <div id="cMsg" class="msg hidden"></div>
</section>

<section class="card" id="lockCard">
  <h2>Admin password</h2>
  <div class="hint" style="margin:0 0 12px">Needed to change settings. It's the same password used for firmware updates.</div>
  <div class="row">
    <input id="pw" type="password" class="grow" placeholder="Password" autocomplete="current-password">
    <button id="unlockBtn" class="pri">Unlock</button>
  </div>
</section>

<section class="card" id="appCard">
  <h2>Install as app</h2>
  <div id="appInstalled" class="hint hidden" style="margin:0">&#10003; You're using the installed app.</div>
  <div id="appHow">
    <div class="hint" style="margin:0">Add the light to your home screen so it opens like an app, with its own icon.</div>
    <div class="row" id="installRow" style="margin-top:12px"><button id="installBtn" class="pri grow">Install</button></div>
    <ol class="steps" id="howIos">
      <li>Open this page in <b>Safari</b>.</li>
      <li>Tap the <b>Share</b> button, then <b>Add to Home Screen</b>.</li>
    </ol>
    <ol class="steps" id="howAndroid">
      <li>Open this page in <b>Chrome</b>.</li>
      <li>Tap the <b>&#8942;</b> menu, then <b>Add to Home screen</b>.</li>
    </ol>
    <div class="hint" id="howAndroidNote">Android opens it in a Chrome tab, because the light uses plain http. See the README for how to get the full-screen version.</div>
    <ol class="steps" id="howDesktop">
      <li>In Chrome or Edge, use the install icon at the right of the address bar, or the menu &rarr; <b>Save and share &rarr; Create shortcut</b> (tick "Open as window").</li>
    </ol>
  </div>
</section>

<div id="setBody" class="hidden">
<section class="card">
  <h2>Wi-Fi</h2>
  <div id="wifiCur" class="hint" style="margin:0 0 12px"></div>
  <div id="nets"></div>
  <div class="row" style="margin-top:8px"><button id="scanBtn" class="grow">Scan for networks</button></div>
  <div class="row"><div class="grow"><label class="s">Network name</label><input id="wSsid" type="text" autocapitalize="off" autocorrect="off" spellcheck="false"></div></div>
  <div class="row"><div class="grow"><label class="s">Wi-Fi password</label><input id="wPass" type="password" autocomplete="off" placeholder="Leave empty for an open network"></div></div>
  <div class="row"><button id="wSave" class="pri grow">Connect</button></div>
  <div id="wMsg" class="msg hidden"></div>
</section>

<section class="card">
  <h2>Device</h2>
  <div class="row"><div class="grow"><label class="s">Name</label><input id="dHost" type="text" autocapitalize="off" autocorrect="off" spellcheck="false" maxlength="31"></div></div>
  <div class="hint" id="dHostHint"></div>
  <div class="row"><div class="grow"><label class="s">Timezone</label><select id="dTz"></select></div></div>
  <div class="row hidden" id="dTzCustomRow"><div class="grow"><label class="s">Custom timezone (POSIX format, e.g. &lt;-03&gt;3)</label><input id="dTzCustom" type="text" autocapitalize="off" spellcheck="false" maxlength="63"></div></div>
  <div class="hint" id="dTzHint"></div>
  <div class="row"><div class="grow"><label class="s">Strip power at 100% (watts)</label><input id="dWatts" type="number" min="0.1" max="200" step="0.1" inputmode="decimal"></div></div>
  <div class="hint">Volts &times; amps. Used for the energy estimate on the Activity tab.</div>
  <div class="row"><div class="grow"><label class="s">New admin password (optional, 8-32 characters)</label><input id="newPw" type="password" autocomplete="new-password" placeholder="Leave empty to keep the current one"></div></div>
  <div class="row"><div class="grow"><input id="newPw2" type="password" autocomplete="new-password" placeholder="Repeat new password"></div></div>
  <div class="row"><button id="dSave" class="pri grow">Save</button></div>
  <div id="dMsg" class="msg hidden"></div>
</section>

<section class="card">
  <h2>Page login</h2>
  <div class="hint" style="margin:0 0 4px">Ask for a user name and password before anyone can use the light from this page, the app or the HTTP API.
    The admin account always works too, so you can't lock yourself out.</div>
  <label class="chk"><input type="checkbox" id="lOn"> Require login</label>
  <div class="row"><div class="grow"><label class="s">User name</label><input id="lUser" type="text" autocapitalize="off" autocorrect="off" spellcheck="false" maxlength="23" autocomplete="off"></div></div>
  <div class="row"><div class="grow"><label class="s" id="lPwLbl">Login password (4-32 characters)</label><input id="lPw" type="password" autocomplete="new-password"></div></div>
  <div class="row"><div class="grow"><input id="lPw2" type="password" autocomplete="new-password" placeholder="Repeat login password"></div></div>
  <div class="row"><button id="lSave" class="pri grow">Save</button></div>
  <div class="row"><button id="lOut" class="ghost grow">Sign out all other devices</button></div>
  <div id="lMsg" class="msg hidden"></div>
</section>

<section class="card">
  <h2>Home Assistant</h2>
  <div class="hint" style="margin:0 0 4px">Connect to Home Assistant's MQTT broker (e.g. the Mosquitto add-on). The light then appears there by itself, with brightness and effects.</div>
  <label class="chk"><input type="checkbox" id="qOn"> Connect to Home Assistant</label>
  <div class="row"><div class="grow"><label class="s">Broker IP address</label><input id="qHost" type="text" autocapitalize="off" autocorrect="off" spellcheck="false" maxlength="63" placeholder="e.g. 192.168.0.10"></div>
    <div style="width:90px"><label class="s">Port</label><input id="qPort" type="number" min="1" max="65535" inputmode="numeric"></div></div>
  <div class="hint">Use the Home Assistant IP address: names ending in .local don't work here.</div>
  <div class="row"><div class="grow"><label class="s">MQTT user</label><input id="qUser" type="text" autocapitalize="off" autocorrect="off" spellcheck="false" maxlength="31" autocomplete="off"></div></div>
  <div class="row"><div class="grow"><label class="s">MQTT password</label><input id="qPw" type="password" autocomplete="new-password" maxlength="63"></div></div>
  <div class="row"><button id="qSave" class="pri grow">Save</button></div>
  <div id="qStat" class="hint"></div>
  <div id="qMsg" class="msg hidden"></div>
</section>

<section class="card">
  <h2>Backup</h2>
  <div class="hint" style="margin:0 0 4px">Save schedules, light and device settings and usage history to a file. Restore it after a reset, or onto another light.</div>
  <label class="chk"><input type="checkbox" id="bkWifi"> Include the Wi-Fi password</label>
  <div class="row"><button id="bkBtn" class="grow">Download backup</button></div>
  <div class="row"><button id="rsPick" class="grow">Restore from file&hellip;</button></div>
  <input id="rsFile" type="file" accept=".json,application/json" class="hidden">
  <div id="rsBox" class="hidden" style="margin-top:14px;border-top:1px solid var(--line);padding-top:12px">
    <div id="rsInfo" class="hint" style="margin:0 0 4px"></div>
    <label class="chk"><input type="checkbox" id="rsLight" checked> Schedules, messages and light settings</label>
    <label class="chk" id="rsDevL"><input type="checkbox" id="rsDev" checked> <span id="rsDevT">Name, timezone and strip power</span></label>
    <label class="chk" id="rsWifiL"><input type="checkbox" id="rsWifi"> <span id="rsWifiT">Wi-Fi network</span></label>
    <label class="chk" id="rsStatsL"><input type="checkbox" id="rsStats" checked> Usage history</label>
    <div class="row"><button id="rsCancel" class="ghost grow">Cancel</button><button id="rsGo" class="pri grow">Restore</button></div>
  </div>
  <div id="bkMsg" class="msg hidden"></div>
</section>

<section class="card">
  <h2>System</h2>
  <div class="row">
    <button id="fwBtn" class="grow">Firmware update</button>
    <button id="restartBtn" class="grow">Restart</button>
  </div>
  <div class="row"><button id="lockBtn" class="ghost grow">Lock settings</button><button id="outBtn" class="ghost grow hidden">Sign out</button></div>
</section>
</div>
</div>

<footer style="text-align:center;color:var(--mut);font-size:13px;margin-top:6px">
  <span id="fw"></span> &middot; <span id="live">connecting&hellip;</span>
</footer>
</main>
<div id="toast"></div>

<script>
const $=s=>document.querySelector(s);
const DAYS=['Sun','Mon','Tue','Wed','Thu','Fri','Sat'];
const ORDER=[1,2,3,4,5,6,0];
const FX=['Solid','Breathe','Ocean waves','Drift','Tide','Sleep fade'];
const SLEEP=5,USES_LOW=[2,3,4];
const MORSE={A:'.-',B:'-...',C:'-.-.',D:'-..',E:'.',F:'..-.',G:'--.',H:'....',I:'..',J:'.---',K:'-.-',L:'.-..',M:'--',
 N:'-.',O:'---',P:'.--.',Q:'--.-',R:'.-.',S:'...',T:'-',U:'..-',V:'...-',W:'.--',X:'-..-',Y:'-.--',Z:'--..',
 '0':'-----','1':'.----','2':'..---','3':'...--','4':'....-','5':'.....','6':'-....','7':'--...','8':'---..','9':'----.',
 '.':'.-.-.-',',':'--..--','?':'..--..','!':'-.-.--','/':'-..-.','-':'-....-','@':'.--.-.','&':'.-...','=':'-...-',
 '+':'.-.-.',':':'---...',"'":'.----.'};
// Shows Morse with dots/dashes; letters separated by spaces, words by " / ".
function toMorse(t){return t.toUpperCase().trim().split(/\s+/).map(w=>[...w].map(c=>MORSE[c]||'?').join(' ')).join(' / ').replace(/\./g,'·').replace(/-/g,'–')}
function badChars(t){return[...new Set([...t.toUpperCase()].filter(c=>c!==' '&&!MORSE[c]))].join(' ')}
const TZ=[
 ['Brasilia, Sao Paulo (UTC-3)','<-03>3'],['Manaus (UTC-4)','<-04>4'],['Rio Branco (UTC-5)','<-05>5'],
 ['Fernando de Noronha (UTC-2)','<-02>2'],['Lisbon','WET0WEST,M3.5.0/1,M10.5.0'],['London','GMT0BST,M3.5.0/1,M10.5.0'],
 ['Central Europe (Paris, Berlin, Madrid)','CET-1CEST,M3.5.0,M10.5.0/3'],['Eastern Europe (Athens, Kyiv)','EET-2EEST,M3.5.0/3,M10.5.0/4'],
 ['New York','EST5EDT,M3.2.0,M11.1.0'],['Chicago','CST6CDT,M3.2.0,M11.1.0'],['Denver','MST7MDT,M3.2.0,M11.1.0'],
 ['Los Angeles','PST8PDT,M3.2.0,M11.1.0'],['Tokyo','JST-9'],['Sydney','AEST-10AEDT,M10.1.0,M4.1.0/3'],['UTC','UTC0']];
let st=null,dragging=false,editId=-1,lastSend=0,sendTimer=null,speedDrag=false,lowDrag=false;
let curTab='ctl',lastLogSeq=-1,actTimer=null,portalShown=false,pw=null,ws=null,wsOk=false;
try{pw=sessionStorage.getItem('kt_pw')}catch(e){}

function toast(m){const t=$('#toast');t.textContent=m;t.classList.add('show');clearTimeout(t._h);t._h=setTimeout(()=>t.classList.remove('show'),2600)}
const p2=n=>String(n).padStart(2,'0');
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
function fmtDur(s){const h=Math.floor(s/3600),m=Math.floor(s%3600/60),x=s%60;return(h?h+':'+p2(m):m)+':'+p2(x)}
function daysText(d){
  if(d===127)return'Every day';if(d===62)return'Weekdays';if(d===65)return'Weekends';
  return ORDER.filter(i=>d&(1<<i)).map(i=>DAYS[i]).join(', ');
}
function msg(id,text,kind){const m=$('#'+id);m.textContent=text;m.className='msg'+(kind?' '+kind:'');}

// ---------- talking to the light ----------
async function api(path,params){
  try{
    const r=await fetch(path,{method:'POST',body:new URLSearchParams(params)});
    if(r.status===401)return signedOut();
    if(!r.ok)throw new Error(await r.text());
    render(await r.json());return true;
  }catch(e){toast(e.message||'Request failed');return false}
}
function setConn(ok){$('#conn').classList.toggle('off',!ok);$('#live').textContent=ok?(wsOk?'live':'connected'):'offline'}
async function refresh(){
  try{const r=await fetch('/api/state',{cache:'no-store'});if(r.status===401)return signedOut();render(await r.json());setConn(true)}
  catch(e){setConn(false)}
}
// Page login is on and this browser isn't signed in (any more): the server
// answers "/" with the sign-in page.
function signedOut(){location.replace('/');return false}
// Live updates: every open page gets changes instantly through a WebSocket.
// If it can't connect (e.g. a captive-portal browser), the page polls instead.
function connectWs(){
  if(!('WebSocket' in window))return;
  try{ws=new WebSocket('ws://'+location.hostname+':81/')}catch(e){setTimeout(connectWs,5000);return}
  ws.onopen=()=>{wsOk=true;setConn(true)};
  ws.onmessage=ev=>{try{render(JSON.parse(ev.data));setConn(true)}catch(e){}};
  ws.onclose=()=>{wsOk=false;setConn(false);setTimeout(connectWs,3000)};
}
setInterval(()=>{if(!wsOk)refresh()},3000);
document.addEventListener('visibilitychange',()=>{if(!document.hidden){refresh();if(!wsOk&&ws&&ws.readyState>1)connectWs()}});

// ---------- tabs ----------
function showTab(t){
  curTab=t;
  ['ctl','act','set'].forEach(x=>$('#tab-'+x).classList.toggle('hidden',x!==t));
  document.querySelectorAll('nav.tabs button').forEach(b=>b.classList.toggle('sel',b.dataset.tab===t));
  clearInterval(actTimer);
  if(t==='act'){loadActivity();actTimer=setInterval(loadActivity,60000)}
  if(t==='set'&&pw&&$('#setBody').classList.contains('hidden'))unlock(pw,true);
}
document.querySelectorAll('nav.tabs button').forEach(b=>b.onclick=()=>showTab(b.dataset.tab));

// ---------- render state ----------
function render(s){
  st=s;st._rx=Date.now();
  if(s.fw)$('#fw').textContent='v'+s.fw;
  const pwb=$('#power');
  pwb.textContent=s.on?'ON':'OFF';pwb.classList.toggle('on',s.on);
  pwb.style.setProperty('--b',(s.brightness/100).toFixed(2));
  if(!dragging){$('#bright').value=s.brightness;$('#brightVal').textContent=s.brightness+'%'}
  document.querySelectorAll('#fx button').forEach((b,i)=>b.classList.toggle('sel',i===s.effect));
  setSpeedUi(s.effect,speedDrag?+$('#speed').value:s.speed);
  $('#lowRow').classList.toggle('hidden',!USES_LOW.includes(s.effect));
  if(!lowDrag){$('#low').value=s.low;$('#lowVal').textContent=s.low+'%'}
  const si=$('#sleepInfo'),sl=s.on&&s.effect===SLEEP&&s.sleepLeft!=null;
  si.classList.toggle('hidden',!sl);
  if(sl){st._sEnd=Date.now()+s.sleepLeft*1000;tickSleep()}
  tickClock();
  $('#timeWarn').classList.toggle('hidden',s.timeValid);

  const t=s.timer;
  $('#timerRun').classList.toggle('hidden',!t.active);
  $('#timerSet').classList.toggle('hidden',t.active);
  if(t.active){
    st._tEnd=Date.now()+t.remaining*1000;
    $('#timerSub').textContent='then turn '+(t.action?'ON':'OFF');
    tick();
  }

  const L=$('#schedList');L.innerHTML='';
  if(!s.schedules.length)L.innerHTML='<div class="empty">No schedules yet</div>';
  s.schedules.sort((a,b)=>a.hour*60+a.minute-(b.hour*60+b.minute)).forEach(x=>{
    const el=document.createElement('div');el.className='sched'+(x.enabled?'':' dis');
    el.innerHTML='<div class="grow info" style="cursor:pointer"><div><span class="t">'+p2(x.hour)+':'+p2(x.minute)+'</span>'+
      '<span class="tag '+(x.action?'on':'')+'">'+(x.action?'ON '+x.brightness+'%'+(x.effect?' · '+FX[x.effect]:''):'OFF')+'</span></div>'+
      '<div class="d">'+daysText(x.days)+'</div></div>'+
      '<label class="sw"><input type="checkbox" '+(x.enabled?'checked':'')+'><i></i></label>'+
      '<button class="ghost danger" title="Delete">&#10005;</button>';
    el.querySelector('.info').onclick=()=>openForm(x);
    el.querySelector('input').onchange=e=>api('/api/schedule',{id:x.id,enabled:e.target.checked?1:0});
    el.querySelector('button').onclick=()=>{if(confirm('Delete this schedule?'))api('/api/schedule/delete',{id:x.id})};
    L.appendChild(el);
  });
  $('#addBtn').disabled=s.schedules.length>=s.maxSchedules;
  renderMsgs(s);

  // Network / setup mode
  const n=s.net||{},b=$('#banner');
  if(s.needPw){
    b.textContent=n.mode==='portal'
      ?'First-time setup: create an admin password, then pick your Wi-Fi network (Settings tab).'
      :'Create an admin password in Settings to protect settings and firmware updates.';
    b.classList.remove('hidden');
    if(!portalShown){portalShown=true;showTab('set')}
  }else if(n.mode==='portal'){
    b.textContent='Setup mode: the light isn\'t connected to your Wi-Fi. Pick your network in Settings.';
    b.classList.remove('hidden');
    if(!portalShown){portalShown=true;showTab('set')}
  }else b.classList.add('hidden');
  $('#outBtn').classList.toggle('hidden',!s.login);
  $('#qStat').textContent='Status: '+MQ[s.mqtt||0];
  $('#createCard').classList.toggle('hidden',!s.needPw);
  if(s.needPw){$('#lockCard').classList.add('hidden');$('#setBody').classList.add('hidden')}
  else if($('#setBody').classList.contains('hidden'))$('#lockCard').classList.remove('hidden');
  renderWifiCur();

  if(s.logSeq!==lastLogSeq){
    lastLogSeq=s.logSeq;
    if(curTab==='act'){clearTimeout(render._lt);render._lt=setTimeout(loadActivity,400)}
  }
}

function tickClock(){
  const c=$('#clock').firstChild;
  if(!st)return;
  if(!st.timeValid){c.textContent='clock not synced';return}
  const s=st.clock+Math.floor((Date.now()-st._rx)/1000),d=Math.floor(s/86400),x=s%86400;
  c.textContent=DAYS[(st.wday+d)%7]+' '+p2(Math.floor(x/3600))+':'+p2(Math.floor(x%3600/60));
}
setInterval(tickClock,1000);

function tick(){
  if(!st||!st.timer.active)return;
  const r=Math.max(0,Math.round((st._tEnd-Date.now())/1000));
  $('#countdown').textContent=fmtDur(r);
}
setInterval(tick,1000);

// ---------- power + brightness ----------
$('#power').onclick=()=>api('/api/light',{on:'toggle'});
const br=$('#bright');
function sendBright(){lastSend=Date.now();api('/api/light',{brightness:br.value})}
br.addEventListener('input',()=>{
  dragging=true;$('#brightVal').textContent=br.value+'%';
  clearTimeout(sendTimer);
  if(Date.now()-lastSend>150)sendBright();else sendTimer=setTimeout(sendBright,150);
});
br.addEventListener('change',()=>{clearTimeout(sendTimer);sendBright();setTimeout(()=>dragging=false,400)});

// ---------- effects ----------
FX.forEach((n,i)=>{const b=document.createElement('button');b.textContent=n;
  b.onclick=()=>api('/api/light',{effect:i});$('#fx').appendChild(b);
  $('#fFx').insertAdjacentHTML('beforeend','<option value="'+i+'">'+n+'</option>')});
function tickSleep(){
  if(!st||st._sEnd==null||$('#sleepInfo').classList.contains('hidden'))return;
  const r=Math.max(0,Math.round((st._sEnd-Date.now())/1000));
  $('#sleepInfo').textContent='Off in '+fmtDur(r);
}
setInterval(tickSleep,1000);
$('#low').addEventListener('input',()=>{lowDrag=true;$('#lowVal').textContent=$('#low').value+'%'});
$('#low').addEventListener('change',async()=>{await api('/api/light',{low:$('#low').value});lowDrag=false});
function setSpeedUi(fx,v){
  const sr=fx===SLEEP,sp=$('#speed');
  $('#speedRow').classList.toggle('hidden',fx===0);
  $('#speedLbl').textContent=sr?'Duration':'Speed';
  sp.max=sr?60:100;
  if(!speedDrag)sp.value=Math.min(v,+sp.max);
  $('#speedVal').textContent=sr?sp.value+' min':sp.value;
}
$('#speed').addEventListener('input',()=>{speedDrag=true;setSpeedUi(st?st.effect:0,+$('#speed').value)});
$('#speed').addEventListener('change',async()=>{await api('/api/light',{speed:$('#speed').value});speedDrag=false});

// ---------- messages (Morse) ----------
let mEditId=-1;
function renderMsgs(s){
  const L=$('#mList');L.innerHTML='';
  const list=s.msgs||[];
  if(!list.length)L.innerHTML='<div class="empty">No messages yet</div>';
  list.forEach(m=>{
    const el=document.createElement('div');el.className='msg-row';
    const info=document.createElement('div');info.className='grow';info.style.cursor='pointer';
    const t=document.createElement('div');t.className='mt';t.textContent=m.text;
    const c=document.createElement('div');c.className='mc';c.textContent=toMorse(m.text);
    info.append(t,c);info.onclick=()=>openMsgForm(m);
    const play=document.createElement('button');play.className='pri';play.innerHTML='&#9654;';play.title='Blink it';
    play.onclick=()=>api('/api/morse/play',{id:m.id});
    const del=document.createElement('button');del.className='ghost danger';del.innerHTML='&#10005;';del.title='Delete';
    del.onclick=()=>{if(confirm('Delete "'+m.text+'"?'))api('/api/morse/delete',{id:m.id})};
    el.append(info,play,del);L.appendChild(el);
  });
  $('#mAdd').disabled=list.length>=(s.maxMsgs||8);
  if(document.activeElement!==$('#mSpeed'))$('#mSpeed').value=String(s.morseUnit);
  if(document.activeElement!==$('#mRep'))$('#mRep').value=String(s.morseRepeat);
  const mo=s.morse||{},box=$('#mNow');
  box.classList.toggle('hidden',!mo.playing);
  if(mo.playing){
    $('#mNowText').textContent=mo.text;
    $('#mNowCode').textContent=toMorse(mo.text);
    $('#mNowSub').textContent='Blinking'+(mo.left<0?', repeating until stopped':mo.left>1?', '+mo.left+' times left':'');
  }
}
function openMsgForm(m){
  mEditId=m?m.id:-1;
  $('#mText').value=m?m.text:'';
  $('#mSave').textContent=m?'Update':'Save';
  $('#mErr').classList.add('hidden');
  $('#mForm').classList.remove('hidden');$('#mAdd').classList.add('hidden');
  $('#mText').oninput();$('#mText').focus();
}
function closeMsgForm(){$('#mForm').classList.add('hidden');$('#mAdd').classList.remove('hidden');mEditId=-1}
$('#mText').oninput=()=>{
  const v=$('#mText').value,bad=badChars(v);
  $('#mPreview').textContent=v.trim()?toMorse(v):'';
  if(bad)msg('mErr','Morse can\'t send: '+bad,'err');else $('#mErr').classList.add('hidden');
};
function msgOk(){
  const v=$('#mText').value.trim();
  if(!v){msg('mErr','Type a message','err');return null}
  const bad=badChars(v);
  if(bad){msg('mErr','Morse can\'t send: '+bad,'err');return null}
  return v;
}
$('#mAdd').onclick=()=>openMsgForm(null);
$('#mCancel').onclick=closeMsgForm;
$('#mTry').onclick=()=>{const v=msgOk();if(v)api('/api/morse/play',{text:v})};
$('#mSave').onclick=async()=>{
  const v=msgOk();if(!v)return;
  const p={text:v};if(mEditId>=0)p.id=mEditId;
  if(await api('/api/morse/save',p)){closeMsgForm();toast('Message saved')}
};
$('#mText').onkeydown=e=>{if(e.key==='Enter')$('#mSave').onclick()};
$('#mStop').onclick=()=>api('/api/morse/stop',{});
$('#mSpeed').onchange=()=>api('/api/morse/settings',{unit:$('#mSpeed').value});
$('#mRep').onchange=()=>api('/api/morse/settings',{repeat:$('#mRep').value});

// ---------- timer ----------
document.querySelectorAll('.presets button').forEach(b=>b.onclick=()=>{
  const m=+b.dataset.min;$('#tH').value=Math.floor(m/60);$('#tM').value=m%60;
});
$('#timerStart').onclick=()=>{
  const secs=(+$('#tH').value||0)*3600+(+$('#tM').value||0)*60;
  if(secs<60){toast('Set at least 1 minute');return}
  api('/api/timer',{seconds:secs,action:$('#tAct').value});
};
$('#timerCancel').onclick=()=>api('/api/timer',{cancel:1});

// ---------- schedule form ----------
const fd=$('#fDays');
ORDER.forEach(i=>{fd.insertAdjacentHTML('beforeend','<label><input type="checkbox" value="'+i+'"><span>'+DAYS[i][0]+DAYS[i].slice(1,2)+'</span></label>')});
function openForm(x){
  editId=x?x.id:-1;
  $('#fTime').value=x?p2(x.hour)+':'+p2(x.minute):'07:00';
  $('#fAct').value=x?x.action:1;
  const d=x?x.days:127;
  fd.querySelectorAll('input').forEach(c=>c.checked=!!(d&(1<<c.value)));
  $('#fBright').value=x?x.brightness:100;$('#fBrightVal').textContent=$('#fBright').value+'%';
  $('#fFx').value=x?(x.effect||0):0;
  syncForm();
  $('#fSave').textContent=x?'Update':'Save';
  $('#form').classList.remove('hidden');$('#addBtn').classList.add('hidden');
}
function closeForm(){$('#form').classList.add('hidden');$('#addBtn').classList.remove('hidden');editId=-1}
$('#addBtn').onclick=()=>openForm(null);
$('#fCancel').onclick=closeForm;
function syncForm(){const off=$('#fAct').value==='0';$('#fBrightRow').classList.toggle('hidden',off);$('#fFxRow').classList.toggle('hidden',off)}
$('#fAct').onchange=syncForm;
$('#fBright').oninput=()=>$('#fBrightVal').textContent=$('#fBright').value+'%';
$('#fSave').onclick=async()=>{
  const tv=$('#fTime').value;if(!tv){toast('Pick a time');return}
  let days=0;fd.querySelectorAll('input:checked').forEach(c=>days|=1<<c.value);
  if(!days){toast('Pick at least one day');return}
  const [h,m]=tv.split(':');
  const p={hour:+h,minute:+m,days:days,action:$('#fAct').value,brightness:$('#fBright').value,effect:$('#fFx').value,enabled:1};
  if(editId>=0)p.id=editId;
  if(await api('/api/schedule',p)){closeForm();toast('Schedule saved')}
};

// ---------- activity ----------
function fmtH(sec){if(sec<60)return sec?'<1 min':'0 h';if(sec<3600)return Math.round(sec/60)+' min';return(sec/3600).toFixed(sec<36000?1:0)+' h'}
function fmtWh(wh){return wh>=1000?(wh/1000).toFixed(2)+' kWh':wh.toFixed(wh<10?1:0)+' Wh'}
function keyDate(k){return new Date(Date.UTC(Math.floor(k/10000),Math.floor(k/100)%100-1,k%100))}
function dateKey(d){return d.getUTCFullYear()*10000+(d.getUTCMonth()+1)*100+d.getUTCDate()}
const MONTHS=['Jan','Feb','Mar','Apr','May','Jun','Jul','Aug','Sep','Oct','Nov','Dec'];
function agoText(s){if(s<60)return'just now';if(s<3600)return Math.floor(s/60)+' min ago';return Math.floor(s/3600)+' h ago'}

async function loadActivity(){
  try{
    const [a,l]=await Promise.all([
      fetch('/api/stats',{cache:'no-store'}).then(r=>r.json()),
      fetch('/api/log',{cache:'no-store'}).then(r=>r.json())]);
    renderStats(a);renderLog(l);
  }catch(e){}
}
function renderStats(s){
  const bars=$('#bars');bars.innerHTML='';
  $('#sTotal').textContent='All time: '+fmtH(s.totalOn)+' lit, about '+fmtWh(s.totalWh)+' (strip set to '+s.watts+' W at 100%).';
  if(!s.today){
    ['#sToday','#sWeek','#sWh'].forEach(x=>$(x).textContent='–');
    bars.innerHTML='<div class="empty" style="align-self:center;cursor:default">Daily totals start once the clock syncs</div>';
    return;
  }
  const map={};s.days.forEach(d=>map[d.d]=d);
  const t=keyDate(s.today),list=[];
  for(let i=13;i>=0;i--){const d=new Date(t.getTime()-i*86400000);list.push({d:d,v:map[dateKey(d)]||{on:0,wh:0}})}
  const max=Math.max(3600,...list.map(x=>x.v.on));
  list.forEach((x,i)=>{
    const el=document.createElement('div');
    if(i===13)el.className='today';
    el.innerHTML='<i style="height:'+(x.v.on/max*100).toFixed(1)+'%"></i><small>'+DAYS[x.d.getUTCDay()][0]+'</small>';
    el.onclick=()=>{
      bars.querySelectorAll('div').forEach(b=>b.classList.remove('sel'));el.classList.add('sel');
      $('#barInfo').textContent=(i===13?'Today':DAYS[x.d.getUTCDay()]+' '+x.d.getUTCDate()+' '+MONTHS[x.d.getUTCMonth()])+': '+fmtH(x.v.on)+' lit · '+fmtWh(x.v.wh);
    };
    bars.appendChild(el);
  });
  $('#sToday').textContent=fmtH(list[13].v.on);
  $('#sWeek').textContent=fmtH(list.slice(7).reduce((a,x)=>a+x.v.on,0));
  $('#sWh').textContent=fmtWh(list.reduce((a,x)=>a+x.v.wh,0));
}
function renderLog(l){
  const u=$('#log');u.innerHTML='';
  if(!l.entries.length){u.innerHTML='<li class="empty" style="justify-content:center">Nothing yet</li>';return}
  let lastDate=null;
  l.entries.forEach(e=>{
    if(e.date&&e.date!==lastDate){
      lastDate=e.date;
      const d=document.createElement('li');d.className='day';d.textContent=e.date;u.appendChild(d);
    }
    const li=document.createElement('li');li.className=e.kind===0?'sys':'light';
    const tm=document.createElement('time');tm.textContent=e.time||agoText(e.ago);
    const sp=document.createElement('span');sp.textContent=e.msg;
    li.append(tm,sp);u.appendChild(li);
  });
}

// ---------- settings ----------
const tzSel=$('#dTz');
TZ.forEach(z=>{const o=document.createElement('option');o.value=z[1];o.textContent=z[0];tzSel.appendChild(o)});
tzSel.insertAdjacentHTML('beforeend','<option value="__custom">Custom&hellip;</option>');
tzSel.onchange=()=>$('#dTzCustomRow').classList.toggle('hidden',tzSel.value!=='__custom');
try{$('#dTzHint').textContent='This phone/computer is set to: '+Intl.DateTimeFormat().resolvedOptions().timeZone}catch(e){}
function setTz(v){
  if(TZ.some(z=>z[1]===v)){tzSel.value=v;$('#dTzCustomRow').classList.add('hidden')}
  else{tzSel.value='__custom';$('#dTzCustom').value=v;$('#dTzCustomRow').classList.remove('hidden')}
}
function getTz(){return tzSel.value==='__custom'?$('#dTzCustom').value.trim():tzSel.value}
$('#dHost').oninput=()=>{$('#dHostHint').textContent='Address: http://'+($('#dHost').value.trim().toLowerCase()||'?')+'.local'};

const ascii=/^[\x20-\x7e]*$/;
function authHdr(){return{'Authorization':'Basic '+btoa(((st&&st.user)||'admin')+':'+pw)}}
async function aFetch(path,opt){
  opt=opt||{};opt.headers=Object.assign({},opt.headers||{},authHdr());
  const r=await fetch(path,opt);
  if(r.status===401){lockSettings();throw new Error('Wrong password')}
  if(!r.ok)throw new Error(await r.text());
  return r.json();
}
async function unlock(p,quiet){
  if(!p){toast('Type the admin password');return}
  if(!ascii.test(p)){toast('Wrong password');return}
  pw=p;
  try{
    const s=await aFetch('/api/settings');
    try{sessionStorage.setItem('kt_pw',p)}catch(e){}
    $('#lockCard').classList.add('hidden');$('#setBody').classList.remove('hidden');
    $('#dHost').value=s.host;$('#dHost').oninput();
    setTz(s.tz);$('#dWatts').value=s.watts;
    if(!$('#wSsid').value)$('#wSsid').value=s.ssid;
    $('#newPw').value='';$('#newPw2').value='';$('#pw').value='';
    renderLogin(s.login||{});
    renderMqtt(s.mqtt||{});
    renderWifiCur();
  }catch(e){pw=null;if(!quiet)toast(e.message)}
}
function lockSettings(){
  pw=null;try{sessionStorage.removeItem('kt_pw')}catch(e){}
  $('#setBody').classList.add('hidden');$('#lockCard').classList.remove('hidden');
}
$('#unlockBtn').onclick=()=>unlock($('#pw').value);
$('#cBtn').onclick=async()=>{
  const a=$('#cPw').value,b=$('#cPw2').value;
  if(a.length<8||a.length>32||!ascii.test(a)){msg('cMsg','Password: 8-32 characters, no accents or emoji','err');return}
  if(a!==b){msg('cMsg','The passwords don\'t match','err');return}
  try{
    const r=await fetch('/api/admin/create',{method:'POST',body:new URLSearchParams({pw:a})});
    if(!r.ok)throw new Error(await r.text());
    $('#cPw').value='';$('#cPw2').value='';$('#createCard').classList.add('hidden');
    toast('Password created');
    await refresh();
    unlock(a);
  }catch(e){msg('cMsg',e.message||'Failed','err')}
};
$('#pw').onkeydown=e=>{if(e.key==='Enter')unlock($('#pw').value)};
$('#lockBtn').onclick=lockSettings;
$('#fwBtn').onclick=()=>{location.href='/update'};
$('#restartBtn').onclick=async()=>{
  if(!confirm('Restart the light? It will be back in about 10 seconds.'))return;
  try{await aFetch('/api/restart',{method:'POST'});toast('Restarting…')}catch(e){toast(e.message)}
};

// ---------- page login ----------
let loginCfg={};
function renderLogin(l){
  loginCfg=l;$('#lOn').checked=!!l.on;$('#lUser').value=l.user||'';
  $('#lPw').value='';$('#lPw2').value='';
  $('#lPwLbl').textContent=l.hasPw?'New login password (leave empty to keep it)':'Login password (4-32 characters)';
  $('#lOut').classList.toggle('hidden',!l.on);
}
async function saveLogin(extra){
  const on=$('#lOn').checked,u=$('#lUser').value.trim(),a=$('#lPw').value,b=$('#lPw2').value;
  if(on&&!u){msg('lMsg','Type a user name','err');return}
  if(a&&(a.length<4||a.length>32||!ascii.test(a))){msg('lMsg','Password: 4-32 characters, no accents or emoji','err');return}
  if(a!==b){msg('lMsg','The passwords don\'t match','err');return}
  if(on&&!a&&!loginCfg.hasPw){msg('lMsg','Choose a login password','err');return}
  try{
    await aFetch('/api/login/save',{method:'POST',body:new URLSearchParams(Object.assign({on:on?1:0,user:u,pw:a},extra||{}))});
    const s=await aFetch('/api/settings');renderLogin(s.login||{});
    msg('lMsg',extra?'Other devices are signed out':on?'Login is on':'Login is off','ok');
    refresh();
  }catch(e){msg('lMsg',e.message,'err')}
}
$('#lSave').onclick=()=>saveLogin();
$('#lOut').onclick=()=>{if(confirm('Sign out every other phone and computer? They will need the login again.'))saveLogin({signout:1})};
// ---------- Home Assistant (MQTT) ----------
const MQ=['off','connecting\u2026','connected','can\'t reach the broker (details in the Activity log)'];
function renderMqtt(q){
  $('#qOn').checked=!!q.on;$('#qHost').value=q.host||'';$('#qPort').value=q.port||1883;$('#qUser').value=q.user||'';
  $('#qPw').value='';$('#qPw').placeholder=q.hasPw?'Leave empty to keep it':'';
}
$('#qSave').onclick=async()=>{
  const on=$('#qOn').checked,h=$('#qHost').value.trim(),u=$('#qUser').value.trim(),a=$('#qPw').value,p=$('#qPort').value||1883;
  if(on&&!h){msg('qMsg','Type the broker address','err');return}
  if(/\.local\.?$/i.test(h)){msg('qMsg','Use the IP address: .local names don\'t work here','err');return}
  if(!ascii.test(h+u+a)){msg('qMsg','No accents or emoji, please','err');return}
  try{
    await aFetch('/api/mqtt/save',{method:'POST',body:new URLSearchParams({on:on?1:0,host:h,port:p,user:u,pw:a})});
    const s=await aFetch('/api/settings');renderMqtt(s.mqtt||{});
    msg('qMsg',on?'Saved, connecting\u2026':'Off, and removed from Home Assistant','ok');
  }catch(e){msg('qMsg',e.message,'err')}
};
$('#outBtn').onclick=async()=>{
  try{await fetch('/api/logout',{method:'POST'})}catch(e){}
  lockSettings();location.replace('/');
};

function renderWifiCur(){
  if(!st||!st.net)return;
  const n=st.net,el=$('#wifiCur');
  const q=Math.max(0,Math.min(100,2*(n.rssi+100)));
  if(n.mode==='online')el.textContent='Connected to "'+n.ssid+'" · signal '+q+'% · '+n.ip;
  else if(n.mode==='portal')el.textContent=n.ssid?'Can\'t reach "'+n.ssid+'". Pick a network below.':'No Wi-Fi saved yet. Pick your network below.';
  else el.textContent='Connecting to "'+n.ssid+'"…';
}

$('#scanBtn').onclick=async()=>{
  const b=$('#scanBtn');b.disabled=true;b.textContent='Scanning…';
  try{
    for(let i=0;i<25;i++){
      const r=await (await fetch('/api/wifi/scan',{cache:'no-store'})).json();
      if(!r.scanning){showNets(r.networks);break}
      await sleep(800);
    }
  }catch(e){toast('Scan failed, try again')}
  b.disabled=false;b.textContent='Scan again';
};
function showNets(list){
  const box=$('#nets');box.innerHTML='';
  if(!list.length){box.innerHTML='<div class="empty">No networks found</div>';return}
  list.forEach(n=>{
    const d=document.createElement('div');d.className='net';
    const a=document.createElement('span');a.textContent=n.ssid;
    const m=document.createElement('span');m.className='m';
    m.textContent=Math.max(0,Math.min(100,2*(n.rssi+100)))+'%'+(n.lock?' \u{1F512}':'');
    d.append(a,m);
    d.onclick=()=>{
      box.querySelectorAll('.net').forEach(x=>x.classList.remove('sel'));d.classList.add('sel');
      $('#wSsid').value=n.ssid;$('#wPass').value='';
      if(n.lock)$('#wPass').focus();
    };
    box.appendChild(d);
  });
}

$('#wSave').onclick=async()=>{
  const ssid=$('#wSsid').value,pass=$('#wPass').value,host=(st&&st.host)||'koutai';
  if(!ssid){msg('wMsg','Choose or type a network name','err');return}
  if(pass&&(pass.length<8||pass.length>64)){msg('wMsg','Wi-Fi passwords are 8-64 characters (leave it empty for an open network)','err');return}
  if(!confirm('Connect the light to "'+ssid+'"?'))return;
  let r;
  try{r=await aFetch('/api/wifi/save',{method:'POST',body:new URLSearchParams({ssid:ssid,pass:pass})})}
  catch(e){msg('wMsg',e.message,'err');return}
  msg('wMsg','Connecting to "'+ssid+'"… this takes up to 20 seconds.'+(r.portal?' Your phone may briefly drop off the setup network; keep this page open.':''));
  const t0=Date.now();
  while(Date.now()-t0<50000){
    await sleep(2000);
    try{
      const s=await (await fetch('/api/wifi/status',{cache:'no-store'})).json();
      if(s.state==='connected'){
        msg('wMsg','Connected to "'+s.ssid+'"! Address: http://'+s.host+'.local (or http://'+s.ip+')'+
          (r.portal?'. Now reconnect your phone to your home Wi-Fi and open that address.':'.'),'ok');
        return;
      }
      if(s.state==='failed'){msg('wMsg','Couldn\'t connect ('+s.reason+'). Check the name and password and try again.','err');return}
      if(s.state==='reverted'){msg('wMsg','Couldn\'t connect ('+s.reason+'), so the light went back to "'+s.ssid+'".','err');return}
    }catch(e){}
  }
  msg('wMsg',r.portal
    ?'Lost contact with the light. That usually means it joined your Wi-Fi and closed the setup network: reconnect your phone to your home Wi-Fi and open http://'+host+'.local'
    :'Lost contact with the light. If it joined "'+ssid+'", connect this device to that network and open http://'+host+'.local. If it didn\'t, it goes back to the previous network on its own.');
};

$('#dSave').onclick=async()=>{
  const host=$('#dHost').value.trim().toLowerCase(),tz=getTz(),watts=$('#dWatts').value,np=$('#newPw').value,np2=$('#newPw2').value;
  if(!/^[a-z0-9]([a-z0-9-]{0,29}[a-z0-9])?$/.test(host)){msg('dMsg','Name: letters a-z, numbers and "-" (up to 31, not starting or ending with "-")','err');return}
  if(!tz){msg('dMsg','Pick a timezone','err');return}
  if(np||np2){
    if(np!==np2){msg('dMsg','The new passwords don\'t match','err');return}
    if(np.length<8||np.length>32||!ascii.test(np)){msg('dMsg','Password: 8-32 characters, no accents or emoji','err');return}
  }
  try{
    const r=await aFetch('/api/settings',{method:'POST',body:new URLSearchParams({host:host,tz:tz,watts:watts,newpw:np})});
    if(np){pw=np;try{sessionStorage.setItem('kt_pw',np)}catch(e){}}
    $('#newPw').value='';$('#newPw2').value='';
    msg('dMsg',r.restart?'Saved. The light is restarting; open http://'+host+'.local in about 10 seconds.':'Saved.','ok');
  }catch(e){msg('dMsg',e.message,'err')}
};

// ---------- backup / restore ----------
$('#bkBtn').onclick=async()=>{
  const withPw=$('#bkWifi').checked;
  try{
    const r=await fetch('/api/backup'+(withPw?'?wifi=1':''),{headers:authHdr(),cache:'no-store'});
    if(r.status===401){lockSettings();throw new Error('Wrong password')}
    if(!r.ok)throw new Error(await r.text());
    const blob=await r.blob(),d=new Date();
    const name=((st&&st.host)||'koutai')+'-backup-'+d.getFullYear()+'-'+p2(d.getMonth()+1)+'-'+p2(d.getDate())+'.json';
    const a=document.createElement('a');a.href=URL.createObjectURL(blob);a.download=name;
    document.body.appendChild(a);a.click();
    setTimeout(()=>{URL.revokeObjectURL(a.href);a.remove()},2000);
    msg('bkMsg','Saved as '+name+(withPw?'. It contains your Wi-Fi password, so keep it private.':'.'),'ok');
  }catch(e){msg('bkMsg',e.message||'Download failed','err')}
};

let rsData=null;
$('#rsPick').onclick=()=>$('#rsFile').click();
$('#rsFile').onchange=async()=>{
  const f=$('#rsFile').files[0];
  if(!f)return;
  try{
    const j=JSON.parse(await f.text());
    if(!j||!['koutai-backup','hikaritai-backup'].includes(j.type))throw new Error('That isn\'t a Koutai backup file');
    rsData=j;
    const n=(j.schedules||[]).length,parts=[n+' schedule'+(n===1?'':'s')];
    if(j.messages){const k=(j.messages.list||[]).length;parts.push(k+' message'+(k===1?'':'s'))}
    if(j.stats&&j.stats.days)parts.push(j.stats.days.length+' days of usage');
    $('#rsInfo').textContent='Backup'+(j.created?' from '+j.created:'')+(j.fw?' (v'+j.fw+')':'')+': '+parts.join(', ')+'.';
    $('#rsLight').checked=true;
    const dev=!!j.device;
    $('#rsDevL').classList.toggle('hidden',!dev);$('#rsDev').checked=dev;
    if(dev)$('#rsDevT').textContent='Name "'+j.device.host+'", timezone and strip power ('+j.device.watts+' W)';
    const wifi=!!(j.wifi&&j.wifi.ssid&&j.wifi.pass!=null);
    $('#rsWifiL').classList.toggle('hidden',!wifi);$('#rsWifi').checked=false;
    if(wifi)$('#rsWifiT').textContent='Wi-Fi network "'+j.wifi.ssid+'" (with password)';
    const stats=!!j.stats;
    $('#rsStatsL').classList.toggle('hidden',!stats);$('#rsStats').checked=stats;
    $('#rsBox').classList.remove('hidden');$('#bkMsg').classList.add('hidden');
  }catch(e){msg('bkMsg',e instanceof SyntaxError?'Couldn\'t read that file (not valid JSON)':e.message,'err')}
  $('#rsFile').value='';
};
$('#rsCancel').onclick=()=>{rsData=null;$('#rsBox').classList.add('hidden')};
$('#rsGo').onclick=async()=>{
  const j=rsData;if(!j)return;
  const p={};
  if($('#rsLight').checked){
    if(j.light){const L=j.light;p.light=[L.brightness,L.effect,L.speed,L.low].join(',')}
    p.sched=(j.schedules||[]).map(x=>[x.hour,x.minute,x.days,x.action,x.brightness,x.effect,x.enabled?1:0].join(',')).join(';');
    if(j.messages)p.msgs=[j.messages.unit+','+j.messages.repeat].concat(j.messages.list||[]).join('\n');
  }
  if($('#rsDev').checked&&j.device){p.host=j.device.host;p.tz=j.device.tz;p.watts=j.device.watts}
  if($('#rsWifi').checked&&j.wifi){p.ssid=j.wifi.ssid;p.pass=j.wifi.pass||''}
  if($('#rsStats').checked&&j.stats)
    p.stats=[j.stats.totalOn,j.stats.totalWh].join(',')+'|'+(j.stats.days||[]).map(d=>[d.d,d.on,d.wh].join(',')).join(';');
  if(!Object.keys(p).length){msg('bkMsg','Nothing selected','err');return}
  if(!confirm('Replace the selected parts on this light with the backup?'))return;
  try{
    const r=await aFetch('/api/restore',{method:'POST',body:new URLSearchParams(p)});
    rsData=null;$('#rsBox').classList.add('hidden');
    msg('bkMsg',r.restart?'Restored. The light is restarting; open http://'+(p.host||(st&&st.host)||'koutai')+'.local in about 10 seconds.':'Restored.','ok');
    if(!r.restart){refresh();unlock(pw,true)}
  }catch(e){msg('bkMsg',e.message,'err')}
};

// ---------- install as app ----------
let installEvt=null;
const isStandalone=()=>matchMedia('(display-mode: standalone)').matches||navigator.standalone===true;
const ua=navigator.userAgent;
const isIos=/iPad|iPhone|iPod/.test(ua)||(navigator.platform==='MacIntel'&&navigator.maxTouchPoints>1);
const isAndroid=/Android/.test(ua);
function renderInstall(){
  const inst=isStandalone();
  $('#appInstalled').classList.toggle('hidden',!inst);
  $('#appHow').classList.toggle('hidden',inst);
  $('#installRow').classList.toggle('hidden',!installEvt);
  $('#howIos').classList.toggle('hidden',!!installEvt||!isIos);
  $('#howAndroid').classList.toggle('hidden',!!installEvt||!isAndroid);
  $('#howAndroidNote').classList.toggle('hidden',!!installEvt||!isAndroid);
  $('#howDesktop').classList.toggle('hidden',!!installEvt||isIos||isAndroid);
}
window.addEventListener('beforeinstallprompt',e=>{e.preventDefault();installEvt=e;renderInstall()});
window.addEventListener('appinstalled',()=>{installEvt=null;renderInstall();toast('Installed')});
$('#installBtn').onclick=async()=>{if(!installEvt)return;installEvt.prompt();try{await installEvt.userChoice}catch(e){}installEvt=null;renderInstall()};
renderInstall();

refresh();connectWs();
</script>
</body>
</html>
)rawliteral";

// Sign-in page, served at "/" instead of the app while the page login is on
// and the browser has no valid cookie.
const char LOGIN_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#111318">
<link rel="manifest" href="/manifest.webmanifest">
<link rel="icon" type="image/png" href="/icon-192.png">
<link rel="apple-touch-icon" href="/apple-touch-icon.png">
<meta name="apple-mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-status-bar-style" content="black-translucent">
<meta name="apple-mobile-web-app-title" content="Koutai">
<title>Koutai - Sign in</title>
<style>
body{margin:0;font:16px/1.4 system-ui,-apple-system,Segoe UI,Roboto,sans-serif;background:#111318;color:#e9ecf2;
 min-height:100vh;display:flex;align-items:center;justify-content:center}
form{width:100%;max-width:340px;margin:16px;background:#1b1e26;border:1px solid #2a2f3a;border-radius:16px;padding:22px}
h1{font-size:22px;margin:0 0 4px;letter-spacing:.5px}
p{color:#8a92a3;font-size:14px;margin:0 0 16px}
input,button{width:100%;box-sizing:border-box;font:inherit;border-radius:10px;padding:12px;margin-bottom:10px}
input{background:#111318;color:#e9ecf2;border:1px solid #2a2f3a}
input:focus{outline:none;border-color:#ffc24b}
button{background:#ffc24b;color:#111318;border:0;font-weight:600;cursor:pointer}
button:disabled{opacity:.6}
#m{color:#ff6b6b;font-size:14px;min-height:20px}
</style>
</head>
<body>
<form id="f">
  <h1>&#x5149;&#x5E2F; Koutai</h1>
  <p>Sign in to use the light.</p>
  <input id="u" name="username" autocomplete="username" autocapitalize="off" autocorrect="off" spellcheck="false" placeholder="User name" required>
  <input id="p" name="password" type="password" autocomplete="current-password" placeholder="Password" required>
  <button id="b">Sign in</button>
  <div id="m"></div>
</form>
<script>
const f=document.getElementById('f'),b=document.getElementById('b'),m=document.getElementById('m');
f.onsubmit=async e=>{
  e.preventDefault();b.disabled=true;m.textContent='';
  try{
    const r=await fetch('/api/login',{method:'POST',body:new URLSearchParams({user:f.u.value.trim(),pw:f.p.value})});
    if(r.ok){location.replace('/');return}
    m.textContent=await r.text();f.p.value='';f.p.focus();
  }catch(x){m.textContent='The light is not answering'}
  b.disabled=false;
};
</script>
</body>
</html>
)rawliteral";
