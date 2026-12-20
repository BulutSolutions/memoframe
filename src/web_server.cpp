#include "card_json.h"
#include "web_server.h"
#include "library_store.h"
#include "cycle_engine.h"
#include "wifi_manager.h"
#include <esp_system.h>
#include "settings_store.h"
#include "display_settings_policy.h"
#include "version.h"
#include "orientation_manager.h"
#include "battery_manager.h"
#include "factory_reset.h"
#include "hande_time.h"
#include "material_symbols_font.h"
#include "coloris_assets.h"

#include <WebServer.h>
#include <ESPmDNS.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <sys/time.h>

namespace {

static WebServer s_server(80);
static TaskHandle_t s_server_task = nullptr;
static char s_hostname[32] = "memoframe";
static SemaphoreHandle_t s_server_mutex = nullptr;
static bool s_server_initialized = false;
static bool s_server_active = false;

static const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0, viewport-fit=cover">
<meta name="theme-color" content="#f3efe6">
<link rel="icon" href="data:,">
<link rel="stylesheet" href="/coloris.min.css">
<title>MemoFrame Manager</title>
<style>
@font-face {
  font-family:'Material Symbols Outlined'; font-style:normal; font-weight:400;
  font-display:swap; src:url('/material-symbols.ttf') format('truetype');
}
.material-symbols-outlined {
  font-family: 'Material Symbols Outlined'; font-weight: normal; font-style: normal;
  font-size: 20px; line-height: 1; letter-spacing: normal; text-transform: none;
  display: inline-flex; white-space: nowrap; word-wrap: normal; direction: ltr;
  -webkit-font-feature-settings: 'liga'; -webkit-font-smoothing: antialiased;
  font-feature-settings:'liga'; font-variation-settings:'FILL' 0, 'wght' 400, 'GRAD' 0, 'opsz' 24;
}
:root { color-scheme:light; --bg:#f3efe6; --surface:#fffdf8; --surface-2:#e7eee9; --surface-input:#fbfaf5; --border:#c7d0c9; --border-strong:#788c84; --text:#182724; --muted:#5d6f69; --text-muted:var(--muted); --accent:#08776b; --accent-hover:#055b52; --accent-soft:#d9ece6; --accent-ink:#fffdf8; --warm:#bd6548; --warm-soft:#f4e4da; --on-dark:#fffdf8; --on-dark-muted:#c9d7d2; --danger:#a13f3a; --danger-soft:#faeae5; --success:#28785a; --space-1:4px; --space-2:8px; --space-3:12px; --space-4:16px; --space-5:20px; --space-6:24px; --space-7:32px; --space-8:48px; --radius:14px; --radius-sm:10px; --radius-lg:20px; --radius-pill:999px; --warning:#8a6410; --warning-soft:#f7f0e2; --info:var(--accent); --info-soft:var(--accent-soft); --accent-tap:rgba(8,119,107,.14); --placeholder:#73827c; --text-58:rgba(24,39,36,.58); --text-70:rgba(24,39,36,.72); --danger-border:#d7aaa3; --focus-color:rgba(8,119,107,.46); --text-display:clamp(2.55rem,7vw,4.7rem); --text-h1:clamp(1.65rem,4vw,2.4rem); --text-h2:1.25rem; --text-h3:1.06rem; --text-body:1rem; --text-small:.88rem; --text-caption:.78rem; --text-overline:.72rem; }
* { box-sizing:border-box; }
[hidden] { display:none !important; }
html { background:var(--bg); scroll-behavior:smooth; }
body { margin:0; min-height:100vh; overflow-x:hidden; background:var(--bg); color:var(--text); font-family:-apple-system,BlinkMacSystemFont,"Segoe UI Variable","Segoe UI",sans-serif; font-size:16px; line-height:1.55; letter-spacing:.002em; -webkit-tap-highlight-color:var(--accent-tap); }
button,input,select,textarea { font:inherit; touch-action:manipulation; }
button { color:inherit; }
h1,h2,h3,h4,p { margin:0; }
h1,h2,h3,h4 { font-family:"Iowan Old Style","Palatino Linotype",Palatino,Georgia,serif; text-wrap:balance; color:var(--text); }
.skip-link { position:fixed; top:8px; left:8px; z-index:500; padding:10px var(--space-4); background:var(--accent); color:var(--accent-ink); transform:translateY(-160%); }
.skip-link:focus { transform:translateY(0); }
.shell { width:min(1100px,100%); margin:0 auto; padding:var(--space-7) max(var(--space-6),env(safe-area-inset-right)) calc(96px + env(safe-area-inset-bottom)) max(var(--space-6),env(safe-area-inset-left)); }
header { display:flex; align-items:flex-start; justify-content:space-between; gap:var(--space-7); padding:clamp(var(--space-6),5vw,var(--space-8)); background:var(--text); border:1px solid var(--text); border-radius:var(--radius-lg); }
header > div:first-child { min-width:0; }
header h1 { color:var(--on-dark); }
.eyebrow,.settings-kicker { color:var(--warm); font-size:var(--text-overline); font-weight:700; letter-spacing:.16em; text-transform:uppercase; }
header .eyebrow { color:#efad92; }
h1 { margin-top:var(--space-1); font-size:var(--text-display); line-height:.98; letter-spacing:-.045em; font-weight:700; }
.header-copy { max-width:620px; margin-top:var(--space-3); color:var(--on-dark-muted); font-size:var(--text-body); }
.badge { display:inline-flex; align-items:center; gap:var(--space-2); padding:var(--space-2) var(--space-4); background:var(--warm-soft); border:1px solid #efad92; border-radius:var(--radius-pill); color:var(--text); font-size:var(--text-small); font-weight:700; white-space:nowrap; flex:none; }
.badge::before { content:""; width:9px; height:9px; border-radius:50%; background:var(--success); }
.status-strip { display:grid; grid-template-columns:minmax(0,1fr) auto; gap:var(--space-5); align-items:end; margin-top:var(--space-3); padding:var(--space-4) var(--space-5); background:var(--surface); border:1px solid var(--border); border-radius:var(--radius); }
.meter-box { min-width:0; }
.meter-bar { height:6px; overflow:hidden; margin-top:var(--space-2); background:var(--surface-2); border-radius:var(--radius-pill); }
.meter-fill { width:0%; height:100%; background:var(--accent); transition:width .3s ease; }
.meter-labels { display:flex; justify-content:space-between; gap:var(--space-4); color:var(--muted); font-size:var(--text-small); font-variant-numeric:tabular-nums; }
.tabs { position:sticky; top:var(--space-3); z-index:50; display:grid; grid-template-columns:repeat(4,1fr); gap:var(--space-2); width:100%; margin:var(--space-4) auto var(--space-8); padding:6px; background:var(--surface); border:1px solid var(--border-strong); border-radius:var(--radius); }
.tab-btn { min-height:52px; display:flex; align-items:center; justify-content:center; gap:var(--space-2); padding:var(--space-2) var(--space-3); background:transparent; border:1px solid transparent; border-radius:var(--radius-sm); color:var(--muted); font-size:var(--text-small); font-weight:700; cursor:pointer; }
.tab-btn:hover { background:var(--surface-2); color:var(--text); }
.tab-btn.active { background:var(--accent); color:var(--accent-ink); border-color:var(--accent); }
.tab-btn:focus-visible,.btn:focus-visible,.icon-btn:focus-visible,.batch-btn:focus-visible,.copy-btn:focus-visible,input:focus-visible,select:focus-visible,textarea:focus-visible { outline:3px solid var(--focus-color); outline-offset:2px; border-color:var(--accent); }
.tab-content { display:none; }
.tab-content.active { display:block; animation:reveal .18s ease-out; }
.section-heading { display:flex; justify-content:space-between; align-items:center; gap:var(--space-6); margin-bottom:var(--space-6); padding-left:var(--space-4); border-left:4px solid var(--warm); }
.section-heading h2 { font-size:var(--text-h1); line-height:1.08; letter-spacing:-.03em; font-weight:700; }
.section-heading p { max-width:520px; color:var(--muted); font-size:var(--text-small); }
.card { margin-bottom:var(--space-5); padding:clamp(var(--space-5),3vw,var(--space-7)); background:var(--surface); border:1px solid var(--border); border-top:4px solid var(--accent); border-radius:var(--radius-lg); }
.settings-grid { display:grid; grid-template-columns:repeat(2,minmax(0,1fr)); gap:var(--space-5); align-items:start; }
.settings-grid .card { margin:0; }
.settings-grid .device-card { grid-column:1/-1; }
.form-group { margin-bottom:var(--space-5); }
label,.field-label { display:block; margin-bottom:var(--space-2); color:var(--text); font-size:var(--text-small); font-weight:600; }
input[type="password"],input[type="text"],input[type="time"],select,textarea { width:100%; min-height:50px; padding:var(--space-3) var(--space-4); background:var(--surface-input); border:1px solid var(--border-strong); border-radius:var(--radius-sm); color:var(--text); }
textarea { min-height:180px; resize:vertical; }
input::placeholder,textarea::placeholder { color:var(--placeholder); }
select { color-scheme:light; }
.btn { min-height:50px; display:inline-flex; width:100%; align-items:center; justify-content:center; gap:var(--space-2); padding:var(--space-3) var(--space-5); background:var(--accent); color:var(--accent-ink); border:2px solid var(--accent); border-radius:var(--radius-sm); font-weight:700; cursor:pointer; text-align:center; text-decoration:none; }
.btn:hover { background:var(--accent-hover); border-color:var(--accent-hover); }
.btn:active { transform:translateY(1px); }
.btn-secondary { background:var(--surface); color:var(--text); border-color:var(--border-strong); }
.btn-secondary:hover { background:var(--accent-soft); color:var(--accent-hover); border-color:var(--accent); }
.btn-danger { background:var(--surface); color:var(--danger); border-color:var(--danger); }
.btn-danger:hover { background:var(--danger); color:var(--accent-ink); border-color:var(--danger); }
.deck-toolbar,.search-sort-bar { display:flex; gap:var(--space-3); margin-bottom:var(--space-3); padding:var(--space-3); background:var(--surface); border:1px solid var(--border); border-radius:var(--radius); }
.deck-toolbar select,.search-box { flex:1; min-width:0; }
.deck-toolbar .btn { width:auto; }
.search-box { position:relative; }
.search-box .field-icon { position:absolute; left:14px; top:50%; transform:translateY(-50%); color:var(--muted); pointer-events:none; }
.search-box input { padding-left:44px; }
.sort-box { width:170px; }
.list-meta { display:flex; align-items:center; justify-content:space-between; gap:var(--space-4); padding:var(--space-3) var(--space-2) var(--space-4); }
.select-all { display:flex; align-items:center; gap:var(--space-2); margin:0; cursor:pointer; }
.item-row { content-visibility:auto; contain-intrinsic-size:80px; display:grid; grid-template-columns:minmax(0,1fr) auto; align-items:center; gap:var(--space-4); margin-bottom:var(--space-2); padding:var(--space-4); background:var(--surface); border:1px solid var(--border); border-left:4px solid transparent; border-radius:var(--radius); }
.item-row:hover { border-left-color:var(--accent); background:var(--surface-input); }
.item-row:has(.item-check:checked) { background:var(--accent-soft); border-color:var(--accent); }
.item-row.paused { background:var(--surface-2); border-left-color:var(--border-strong); }
.item-row.paused .item-top,.item-row.paused .item-bot { color:var(--muted); }
.card-left { display:flex; align-items:center; min-width:0; }
.item-check { width:20px; height:20px; margin:0 var(--space-4) 0 0; cursor:pointer; accent-color:var(--accent); flex:none; }
.item-texts { min-width:0; overflow-wrap:anywhere; }
.item-text-edit { width:100%; padding:0; background:transparent; border:0; color:inherit; text-align:left; cursor:pointer; }
.item-text-edit:hover .item-top { color:var(--accent); }
.item-text-edit:focus-visible { outline:3px solid var(--focus-color); outline-offset:3px; border-radius:var(--radius-sm); }
.item-top { color:var(--text); font-size:var(--text-h3); font-weight:700; }
.item-bot { margin-top:2px; color:var(--muted); font-size:var(--text-small); }
.status-badge { display:inline-flex; margin-left:6px; padding:2px var(--space-2); background:var(--surface); border:1px solid var(--border-strong); border-radius:var(--radius-pill); color:var(--muted); font-size:var(--text-caption); vertical-align:middle; }
.item-actions { display:flex; gap:5px; }
.with-icon { display:inline-flex; align-items:center; justify-content:center; gap:var(--space-2); }
.icon-btn { width:44px; height:44px; display:inline-flex; align-items:center; justify-content:center; padding:0; background:var(--surface-input); border:1px solid var(--border); border-radius:var(--radius-sm); color:var(--muted); cursor:pointer; }
.icon-btn:hover { color:var(--text); border-color:var(--text); }
.icon-btn.is-active { color:var(--accent); border-color:var(--accent); }
.icon-btn.danger:hover { color:var(--danger); border-color:var(--danger); }
.batch-bar { display:none; position:sticky; top:88px; z-index:40; align-items:center; justify-content:space-between; gap:var(--space-3); padding:var(--space-3) var(--space-4); margin-bottom:var(--space-3); background:var(--accent-soft); border:2px solid var(--accent); border-radius:var(--radius); }
.batch-bar.show { display:flex; }
.batch-actions { display:flex; flex-wrap:wrap; gap:6px; }
.batch-btn,.copy-btn { min-height:40px; padding:var(--space-2) var(--space-3); background:var(--surface); border:1px solid var(--border-strong); border-radius:var(--radius-sm); color:var(--text); font-weight:700; cursor:pointer; }
.batch-btn-primary { background:var(--accent); color:var(--accent-ink); border-color:var(--accent); }
.batch-btn:disabled { opacity:.38; cursor:not-allowed; }
.batch-state { color:var(--muted); font-weight:600; }
.batch-btn-danger { color:var(--danger); border-color:var(--danger); }
.modal-overlay { display:none; position:fixed; inset:0; z-index:100; align-items:center; justify-content:center; padding:max(var(--space-5),env(safe-area-inset-top)) max(var(--space-5),env(safe-area-inset-right)) max(var(--space-5),env(safe-area-inset-bottom)) max(var(--space-5),env(safe-area-inset-left)); overflow-y:auto; overscroll-behavior:contain; background:var(--text-58); }
.modal-overlay.show { display:flex; }
.modal-card { width:min(520px,100%); max-height:90vh; overflow-y:auto; padding:var(--space-7); background:var(--surface); border:2px solid var(--text); border-radius:var(--radius-lg); }
.modal-actions { display:flex; gap:10px; margin-top:var(--space-5); }
.ai-box { margin-bottom:var(--space-5); padding:var(--space-5); background:var(--warm-soft); border:1px solid #dfb9a8; border-radius:var(--radius); }
.ai-header { display:flex; align-items:center; justify-content:space-between; gap:var(--space-3); margin-bottom:10px; }
.ai-title { color:var(--accent); font-size:var(--text-small); font-weight:700; }
.copy-btn:hover { color:var(--accent-ink); background:var(--accent); border-color:var(--accent); }
.ai-code { padding:var(--space-4); background:var(--surface); border-left:4px solid var(--warm); color:var(--muted); font-family:"SFMono-Regular",Consolas,monospace; font-size:var(--text-caption); line-height:1.55; white-space:pre-wrap; overflow-wrap:anywhere; }
.toast { position:fixed; bottom:calc(var(--space-6) + env(safe-area-inset-bottom)); left:50%; z-index:200; max-width:calc(100% - 40px); padding:10px var(--space-4); background:var(--text); color:var(--surface); border-radius:var(--radius-pill); font-size:var(--text-small); font-weight:700; opacity:0; pointer-events:none; transform:translate(-50%,12px); transition:opacity .2s ease,transform .2s ease; }
.toast.show { opacity:1; transform:translate(-50%,0); }
.busy-overlay { display:none; position:fixed; inset:0; z-index:300; align-items:center; justify-content:center; padding:var(--space-6); background:var(--text-70); }
.busy-overlay.show { display:flex; }
.busy-card { width:min(360px,100%); padding:var(--space-6); background:var(--surface); border:1px solid var(--border-strong); border-radius:var(--radius-lg); text-align:center; }
.busy-spinner { width:34px; height:34px; margin:0 auto var(--space-4); border:3px solid var(--border); border-top-color:var(--accent); border-radius:50%; animation:busy-spin .75s linear infinite; }
.busy-title { margin-bottom:5px; font-weight:800; }
.busy-detail,.settings-copy { color:var(--muted); font-size:var(--text-small); }
@keyframes busy-spin { to { transform:rotate(360deg); } }
@keyframes reveal { from { opacity:0; transform:translateY(4px); } }
.settings-kicker { margin-bottom:var(--space-2); }
.settings-copy { margin:6px 0 22px; line-height:1.5; }
.range-row { display:grid; grid-template-columns:1fr 58px; gap:var(--space-4); align-items:center; }
input[type="range"] { width:100%; accent-color:var(--accent); }
.range-value { padding:var(--space-2) 5px; background:var(--surface-input); border:1px solid var(--border-strong); border-radius:var(--radius-sm); font-variant-numeric:tabular-nums; text-align:center; font-size:var(--text-small); font-weight:800; }
.text-color-grid { display:grid; grid-template-columns:1fr 1fr; gap:10px; }
.color-control,.color-control .clr-field { display:block; width:100%; }
.color-control .clr-field input { padding-right:66px; }
.color-control .clr-field button { width:52px; border-left:1px solid var(--border-strong); border-radius:0 var(--radius-sm) var(--radius-sm) 0; pointer-events:auto; }
.hex-input { min-width:0; text-transform:uppercase; font-family:"SFMono-Regular",Consolas,monospace; }
.color-presets-row { display:flex; flex-wrap:wrap; align-items:center; gap:6px; margin-top:10px; }
.color-presets-label { font-size:var(--text-caption); color:var(--muted); font-weight:700; margin-right:4px; }
.color-preset-chip { display:inline-flex; align-items:center; gap:5px; padding:3px 8px; background:var(--surface-input); border:1px solid var(--border); border-radius:var(--radius-pill); font-size:var(--text-caption); font-weight:700; cursor:pointer; }
.color-preset-chip:hover { border-color:var(--accent); color:var(--accent); }
.preset-dots { display:inline-flex; gap:2px; }
.preset-dot { width:8px; height:8px; border-radius:50%; display:inline-block; box-shadow:inset 0 0 0 1px rgba(128,128,128,0.35); }
.frame-sim-wrap { margin-top:16px; margin-bottom:6px; display:flex; flex-direction:column; align-items:center; }
.frame-sim-bezel { position:relative; width:min(280px,100%); aspect-ratio:1/1; background:#050505; border:4px solid #222624; border-radius:28px; box-shadow:0 8px 24px rgba(0,0,0,0.18),inset 0 0 0 1px #38423d; overflow:hidden; display:flex; flex-direction:column; justify-content:space-between; padding:12px 14px; user-select:none; }
.frame-sim-hud-top { display:flex; justify-content:space-between; align-items:center; color:#95a7a0; font-size:0.72rem; font-family:"SFMono-Regular",Consolas,monospace; transition:opacity .35s ease; }
.frame-sim-hud-bot { display:flex; justify-content:space-between; align-items:center; color:#95a7a0; font-size:0.72rem; transition:opacity .35s ease; }
.frame-sim-hud-faded { opacity:0.12 !important; }
.frame-sim-screen { position:relative; flex:1; min-height:0; display:flex; align-items:center; justify-content:center; overflow:hidden; }
.frame-sim-card-slot { position:absolute; inset:0; display:flex; flex-direction:column; align-items:center; justify-content:center; text-align:center; padding:10px 6px; }
.frame-sim-card-slot strong { font-size:1.18rem; font-family:"Iowan Old Style","Palatino Linotype",Palatino,Georgia,serif; font-weight:700; line-height:1.2; text-wrap:balance; }
.frame-sim-card-slot span { margin-top:8px; font-size:0.92rem; font-weight:600; line-height:1.3; }
.frame-sim-card-slot span.reveal-tap-hidden { filter:blur(4px); opacity:0.3; cursor:pointer; }
.frame-sim-trans-none { transition:none !important; }
.frame-sim-trans-fade { transition:opacity .35s ease; }
.frame-sim-trans-slide { transition:transform .35s cubic-bezier(0.2,0.8,0.25,1),opacity .35s ease; }
.frame-sim-meta { display:flex; justify-content:space-between; align-items:center; flex-wrap:nowrap; gap:8px; width:min(280px,100%); margin-top:8px; font-size:var(--text-caption); color:var(--muted); font-variant-numeric:tabular-nums; }
.frame-sim-meta span { min-width:0; white-space:nowrap; overflow:hidden; text-overflow:ellipsis; }
.frame-sim-btn { flex-shrink:0; white-space:nowrap; background:none; border:1px solid var(--border); border-radius:var(--radius-pill); padding:2px 8px; font-size:var(--text-caption); font-weight:700; color:var(--muted); cursor:pointer; }
.frame-sim-btn:hover { border-color:var(--accent); color:var(--accent); }
.text-color-preview { display:grid; gap:4px; margin-top:12px; padding:16px; background:#000; border:1px solid #303630; border-radius:10px; text-align:center; }
.text-color-preview strong { color:var(--preview-top,#fff); font-size:1.1rem; overflow-wrap:anywhere; }
.text-color-preview span { color:var(--preview-bottom,#22c55e); font-size:.9rem; overflow-wrap:anywhere; }
.clr-picker { background:var(--surface); border:1px solid var(--border-strong); box-shadow:none; }
.clr-picker .clr-color { color:var(--text); }
.clr-picker .clr-swatches button { width:24px; height:24px; }
.switch-row { display:flex; align-items:center; justify-content:space-between; gap:var(--space-5); min-height:64px; margin:0; padding:var(--space-3) 0; border-top:1px solid var(--border); cursor:pointer; }
.switch-copy strong { display:block; margin-bottom:2px; color:var(--text); font-size:var(--text-body); }
.switch-copy span { display:block; color:var(--muted); font-size:var(--text-small); line-height:1.4; }
.switch-row input { appearance:none; width:46px; height:26px; margin:0; padding:2px; background:var(--border-strong); border:0; border-radius:var(--radius-pill); cursor:pointer; flex:none; }
.switch-row input::before { content:""; display:block; width:22px; height:22px; background:var(--surface); border-radius:50%; transition:transform .18s ease; }
.switch-row input:checked { background:var(--accent); }
.switch-row input:checked::before { transform:translateX(20px); background:var(--surface); }
.time-grid { display:grid; grid-template-columns:1fr 1fr; gap:10px; margin-top:10px; }
.danger-zone { border-color:var(--danger-border); border-top-color:var(--danger); background:var(--danger-soft); }
.danger-zone .settings-kicker { color:var(--danger); }
@media (max-width:760px) {
  .shell { padding-top:var(--space-4); padding-bottom:calc(112px + env(safe-area-inset-bottom)); }
  header { align-items:center; padding:var(--space-6); }
  .header-copy { display:none; }
  .tabs { position:fixed; top:auto; right:auto; bottom:max(var(--space-3),env(safe-area-inset-bottom)); left:50%; width:calc(100% - 24px); max-width:540px; margin:0; transform:translateX(-50%); border-color:var(--text); }
  .tab-btn { flex-direction:column; gap:2px; min-height:62px; padding:6px; font-size:var(--text-caption); }
  .settings-grid { grid-template-columns:1fr; }
  .settings-grid .device-card { grid-column:auto; }
  .section-heading { align-items:start; flex-direction:column; gap:6px; }
  .item-row { grid-template-columns:1fr; gap:var(--space-2); }
  .item-actions { padding-left:34px; }
  .batch-bar { top:10px; align-items:flex-start; flex-direction:column; }
  .toast { bottom:calc(94px + env(safe-area-inset-bottom)); }
}
@media (max-width:480px) {
  .shell { padding-inline:var(--space-4); }
  header { padding:var(--space-5); border-radius:var(--radius); }
  header h1 { font-size:2.4rem; }
  .badge { padding-inline:var(--space-3); }
  .status-strip { grid-template-columns:1fr; }
  .deck-toolbar,.search-sort-bar { flex-wrap:wrap; }
  .deck-toolbar .btn,.sort-box { width:100%; }
  .text-color-grid { grid-template-columns:1fr; }
  .item-actions { display:grid; grid-template-columns:repeat(4,44px); }
  .modal-actions { flex-direction:column-reverse; }
}
@media (prefers-color-scheme: dark) {
  :root {
    color-scheme:dark;
    --bg:#0f1412;
    --surface:#171e1b;
    --surface-2:#202925;
    --surface-input:#121815;
    --border:#2b3732;
    --border-strong:#3f514a;
    --text:#e3ece7;
    --muted:#8fa39a;
    --warm:#d87e60;
    --warm-soft:#2a1e19;
    --danger-soft:#2d1715;
    --text-58:rgba(0,0,0,.68);
    --text-70:rgba(0,0,0,.82);
  }
  header { background:#111714; border-color:#2b3732; }
  .badge { background:#241d1a; border-color:#d87e60; color:#e3ece7; }
  .frame-sim-bezel { box-shadow:0 12px 32px rgba(0,0,0,0.5),inset 0 0 0 1px #2a342f; }
}
@media (prefers-reduced-motion:reduce) { html { scroll-behavior:auto; } *,*::before,*::after { animation-duration:.01ms !important; transition-duration:.01ms !important; } }
</style>
</head>
<body>
<a class="skip-link" href="#mainContent">Skip to Content</a>
<div class="shell">
<header>
  <div>
    <div class="eyebrow">Local workspace</div>
    <h1>MemoFrame</h1>
    <p class="header-copy">Organize what appears on your frame. Detailed controls stay here so the device stays simple.</p>
  </div>
  <div id="deviceBadge" class="badge">Online</div>
</header>

<div class="status-strip" aria-label="MemoFrame status">
  <div class="meter-box">
    <div class="meter-labels">
      <span id="meterText">Loading storage…</span>
      <span id="itemCountText">0 cards</span>
    </div>
    <div class="meter-bar"><div id="meterFill" class="meter-fill"></div></div>
  </div>
</div>

<nav class="tabs" aria-label="MemoFrame sections" role="tablist">
  <button type="button" class="tab-btn active" role="tab" aria-selected="true" aria-controls="itemsTab" data-tab="itemsTab" onclick="switchTab('itemsTab')"><span class="material-symbols-outlined" aria-hidden="true">visibility</span><span>Cards</span></button>
  <button type="button" class="tab-btn" role="tab" aria-selected="false" aria-controls="addTab" data-tab="addTab" onclick="switchTab('addTab')"><span class="material-symbols-outlined" aria-hidden="true">add</span><span>Add</span></button>
  <button type="button" class="tab-btn" role="tab" aria-selected="false" aria-controls="importTab" data-tab="importTab" onclick="switchTab('importTab')"><span class="material-symbols-outlined" aria-hidden="true">content_copy</span><span>Import</span></button>
  <button type="button" class="tab-btn" role="tab" aria-selected="false" aria-controls="settingsTab" data-tab="settingsTab" onclick="switchTab('settingsTab')"><span class="material-symbols-outlined" aria-hidden="true">settings</span><span>Settings</span></button>
</nav>

<main id="mainContent">

<!-- CARDS TAB -->
<section id="itemsTab" class="tab-content active" role="tabpanel">
  <div class="section-heading">
    <div><div class="eyebrow">Library</div><h2>Card Library</h2></div>
    <p>Search, preview, and organize what appears on the device.</p>
  </div>
  <div class="deck-toolbar">
    <select id="deckSelect" aria-label="Active deck" name="active-deck" onchange="switchDeck(this.value)"></select>
    <button type="button" class="btn btn-secondary with-icon" onclick="openDeckModal()"><span class="material-symbols-outlined" aria-hidden="true">settings</span><span>Manage Decks</span></button>
  </div>

  <div class="search-sort-bar">
    <div class="search-box">
      <span class="material-symbols-outlined field-icon" aria-hidden="true">search</span>
      <input type="text" id="searchInput" name="card-search" placeholder="Search cards…" aria-label="Search cards" autocomplete="off" oninput="handleSearchSort()">
    </div>
    <div class="sort-box">
      <select id="sortSelect" name="card-sort" aria-label="Sort cards" onchange="handleSearchSort()">
        <option value="orig">Original</option>
        <option value="az">A → Z</option>
        <option value="za">Z → A</option>
        <option value="short">Shortest</option>
        <option value="long">Longest</option>
      </select>
    </div>
  </div>

  <div id="batchBar" class="batch-bar" aria-busy="false">
    <div style="font-size:0.85rem; font-weight:600;"><span id="selectedCount">0</span> selected <span id="selectedState" class="batch-state"></span></div>
    <div class="batch-actions">
      <button id="batchMoveBtn" type="button" class="batch-btn batch-btn-secondary" onclick="openMoveModal()">Move…</button>
      <button id="batchEnableBtn" type="button" class="batch-btn batch-btn-secondary" onclick="batchToggle(true)">Enable</button>
      <button id="batchPauseBtn" type="button" class="batch-btn batch-btn-secondary" onclick="batchToggle(false)">Pause</button>
      <button id="batchDeleteBtn" type="button" class="batch-btn batch-btn-danger" onclick="batchDelete()">Delete</button>
      <button id="batchClearBtn" type="button" class="batch-btn batch-btn-secondary with-icon" onclick="deselectAll()" title="Clear selection" aria-label="Clear selection"><span class="material-symbols-outlined" aria-hidden="true">close</span></button>
    </div>
  </div>

  <div class="list-meta">
    <label class="select-all" for="selectAllCheck">
      <input type="checkbox" id="selectAllCheck" class="item-check" onchange="toggleSelectAll(this.checked)"> Select All
    </label>
    <span id="matchCountText" style="font-size:0.8rem; color:var(--text-muted);"></span>
  </div>

  <div id="itemsList" aria-live="polite">Loading cards…</div>
</section>

<!-- ADD TAB -->
<section id="addTab" class="tab-content" role="tabpanel">
  <div class="section-heading"><div><div class="eyebrow">Create</div><h2>Add a Card</h2></div><p>Add one thought and preview it immediately on your MemoFrame.</p></div>
  <div class="card">
    <h3 style="margin-bottom:12px;">Card Details</h3>
    <div class="form-group">
      <label for="addDeckSelect">Target Deck</label>
      <select id="addDeckSelect" name="add-deck"></select>
    </div>
    <div class="form-group">
      <label for="addTop">Top Content</label>
      <input type="text" id="addTop" name="card-top" placeholder="Question, quote, formula, or word…" autocomplete="off">
    </div>
    <div class="form-group">
      <label for="addBottom">Bottom Content <span style="color:var(--muted);font-weight:400">(optional)</span></label>
      <input type="text" id="addBottom" name="card-bottom" placeholder="Answer, explanation, or translation…" autocomplete="off">
      <p style="font-size:0.75rem; color:var(--text-muted); margin-top:4px;">Tip: Leave bottom blank to show top text in full-screen hero mode.</p>
    </div>
    <button class="btn" onclick="submitAddItem()">Save & Preview on Device</button>
  </div>
</section>

<!-- IMPORT TAB -->
<section id="importTab" class="tab-content" role="tabpanel">
  <div class="section-heading"><div><div class="eyebrow">Batch Tools</div><h2>Import & Backup</h2></div><p>Turn a list into cards, or export a safe copy of your library.</p></div>
  <div class="card">
    <h3 style="margin-bottom:12px;">Paste a Card List</h3>
    <div class="form-group">
      <label for="importDeckSelect">Import into Deck</label>
      <select id="importDeckSelect" name="import-deck"></select>
    </div>

    <!-- AI Prompt Helper Card -->
    <div class="ai-box">
      <div class="ai-header">
        <span class="ai-title with-icon"><span class="material-symbols-outlined" aria-hidden="true">auto_awesome</span><span>AI Formatting Prompt</span></span>
        <button type="button" class="copy-btn with-icon" onclick="copyAiPrompt()"><span class="material-symbols-outlined" aria-hidden="true">content_copy</span><span>Copy Prompt</span></button>
      </div>
      <p style="font-size:0.75rem; color:var(--text-muted); margin-bottom:6px;">Copy this prompt to ChatGPT / Claude / Gemini along with your raw notes or data:</p>
      <div class="ai-code">Convert the following notes/data into MemoFrame card format:
- Exactly one card per line.
- Use format: Top Content - Bottom Content
- For standalone quotes or single reminders, write the text on a single line without a dash.
- Output ONLY the clean lines without bullets, numbers, or markdown code blocks.

Content:
[PASTE YOUR RAW TEXT / VOCABULARY / NOTES HERE]</div>
    </div>

    <p style="font-size:0.8rem; color:var(--text-muted); margin-bottom:8px;">Paste formatted cards below (supports " - ", " : ", " = ", or single lines):</p>
    <div class="form-group">
      <label for="importText">Card Lines</label>
      <textarea id="importText" name="import-lines" rows="8" autocomplete="off" placeholder="Photosynthesis - Plants convert light to energy…&#10;E = mc² - Energy equals mass times light speed squared…"></textarea>
    </div>
    <button class="btn" onclick="submitBulkImport()">Import Lines to Deck</button>
    <hr style="border-color:var(--border); margin:16px 0;">
    <h3 style="margin-bottom:12px;">Backup & Restore</h3>
    <a href="/api/export" class="btn btn-secondary" style="text-decoration:none; margin-bottom:8px;" download="memoframe_backup.json">Export JSON Backup</a>
  </div>
</section>

<!-- SETTINGS TAB -->
<section id="settingsTab" class="tab-content" role="tabpanel">
  <div class="section-heading"><div><div class="eyebrow">Preferences</div><h2>Frame Settings</h2></div><p>Adjust the display and study behavior while keeping the device interface simple.</p></div>
  <div class="settings-grid">
  <div class="card">
    <div class="settings-kicker">Device Appearance</div>
    <h3 style="margin-bottom:6px;">Display Appearance</h3>
    <p class="settings-copy">These controls apply to the display. The device menu stays intentionally minimal.</p>
    <div class="form-group">
      <label for="setBrightness">Brightness</label>
      <div class="range-row">
        <input id="setBrightness" type="range" min="10" max="100" step="1" value="86" oninput="updateBrightnessLabel(); scheduleDisplaySync(140)">
        <div id="brightnessValue" class="range-value">86%</div>
      </div>
    </div>
    <div class="form-group">
      <div class="text-color-grid">
        <div>
          <label for="setTopColorHex">Top Text Color</label>
          <div class="color-control">
            <input id="setTopColorHex" class="hex-input memoframe-color-input" data-coloris type="text" value="#FFFFFF" maxlength="7" inputmode="text" autocomplete="off" spellcheck="false" aria-label="Choose top text color" oninput="updateTextColorFromHex('top', this.value)">
          </div>
        </div>
        <div>
          <label for="setBottomColorHex">Bottom Text Color</label>
          <div class="color-control">
            <input id="setBottomColorHex" class="hex-input memoframe-color-input" data-coloris type="text" value="#22C55E" maxlength="7" inputmode="text" autocomplete="off" spellcheck="false" aria-label="Choose bottom text color" oninput="updateTextColorFromHex('bottom', this.value)">
          </div>
        </div>
      </div>
      <div class="color-presets-row" style="flex-wrap:wrap; row-gap:5px;">
        <span class="color-presets-label">Presets:</span>
        <button type="button" class="color-preset-chip" onclick="applyColorPreset('F2F5F8','00E599')">
          <span class="preset-dots"><span class="preset-dot" style="background:#F2F5F8"></span><span class="preset-dot" style="background:#00E599"></span></span>
          <span>Emerald</span>
        </button>
        <button type="button" class="color-preset-chip" onclick="applyColorPreset('FFFFFF','FFB347')">
          <span class="preset-dots"><span class="preset-dot" style="background:#FFFFFF"></span><span class="preset-dot" style="background:#FFB347"></span></span>
          <span>Amber</span>
        </button>
        <button type="button" class="color-preset-chip" onclick="applyColorPreset('F5F5F7','38BDF8')">
          <span class="preset-dots"><span class="preset-dot" style="background:#F5F5F7"></span><span class="preset-dot" style="background:#38BDF8"></span></span>
          <span>Cyan</span>
        </button>
        <button type="button" class="color-preset-chip" onclick="applyColorPreset('FFFFFF','E2E8F0')">
          <span class="preset-dots"><span class="preset-dot" style="background:#FFFFFF"></span><span class="preset-dot" style="background:#E2E8F0"></span></span>
          <span>Mono</span>
        </button>
        <button type="button" class="color-preset-chip" onclick="applyColorPreset('FFF8DC','FFD700')">
          <span class="preset-dots"><span class="preset-dot" style="background:#FFF8DC"></span><span class="preset-dot" style="background:#FFD700"></span></span>
          <span>Gold</span>
        </button>
        <button type="button" class="color-preset-chip" onclick="applyColorPreset('CCFFF9','00FFF5')">
          <span class="preset-dots"><span class="preset-dot" style="background:#CCFFF9"></span><span class="preset-dot" style="background:#00FFF5"></span></span>
          <span>Neon</span>
        </button>
        <button type="button" class="color-preset-chip" onclick="applyColorPreset('FFD6E7','FF2D78')">
          <span class="preset-dots"><span class="preset-dot" style="background:#FFD6E7"></span><span class="preset-dot" style="background:#FF2D78"></span></span>
          <span>Blaze</span>
        </button>
        <button type="button" class="color-preset-chip" onclick="applyColorPreset('DDFFAA','B5FF2D')">
          <span class="preset-dots"><span class="preset-dot" style="background:#DDFFAA"></span><span class="preset-dot" style="background:#B5FF2D"></span></span>
          <span>Matrix</span>
        </button>
        <button type="button" class="color-preset-chip" onclick="applyColorPreset('FFE8E8','FF6B6B')">
          <span class="preset-dots"><span class="preset-dot" style="background:#FFE8E8"></span><span class="preset-dot" style="background:#FF6B6B"></span></span>
          <span>Coral</span>
        </button>
        <button type="button" class="color-preset-chip" onclick="applyColorPreset('EBE0FF','B794FF')">
          <span class="preset-dots"><span class="preset-dot" style="background:#EBE0FF"></span><span class="preset-dot" style="background:#B794FF"></span></span>
          <span>Violet</span>
        </button>
        <button type="button" class="color-preset-chip" onclick="applyColorPreset('FFE8B5','FFB830')">
          <span class="preset-dots"><span class="preset-dot" style="background:#FFE8B5"></span><span class="preset-dot" style="background:#FFB830"></span></span>
          <span>Carbon</span>
        </button>
        <button type="button" class="color-preset-chip" onclick="applyColorPreset('CCE8FF','4FC3F7')">
          <span class="preset-dots"><span class="preset-dot" style="background:#CCE8FF"></span><span class="preset-dot" style="background:#4FC3F7"></span></span>
          <span>Void</span>
        </button>
      </div>


      <div class="frame-sim-wrap">
        <div id="frameSimBezel" class="frame-sim-bezel" aria-label="AMOLED display simulator" onclick="triggerSimTap()">
          <div id="frameSimHudTop" class="frame-sim-hud-top"><span>10:42</span><span>94%</span></div>
          <div id="frameSimScreen" class="frame-sim-screen">
            <div id="frameSimCardA" class="frame-sim-card-slot">
              <strong id="frameSimTopA">MemoFrame</strong>
              <span id="frameSimBotA">AMOLED Live Preview</span>
            </div>
            <div id="frameSimCardB" class="frame-sim-card-slot" style="opacity:0; pointer-events:none;">
              <strong id="frameSimTopB">Next Study Card</strong>
              <span id="frameSimBotB">Tap or toggle transition</span>
            </div>
          </div>
          <div id="frameSimHudBot" class="frame-sim-hud-bot"><span>Spanish Deck</span><span>Card 4/42</span></div>
        </div>
        <div class="frame-sim-meta">
          <span id="simEffectInfo">AMOLED 100%</span>
          <button type="button" class="frame-sim-btn" onclick="animateSimTransition()">Animate</button>
        </div>
      </div>
      <div id="textColorPreview" class="text-color-preview" aria-label="Text color preview" style="display:none;"><strong>Top text preview</strong><span>Bottom text preview</span></div>
    </div>
    <div class="form-group">
      <label for="setTransition">Card Transition</label>
      <select id="setTransition" name="card-transition" onchange="animateSimTransition(); scheduleDisplaySync(0)">
        <option value="crossfade">Crossfade</option>
        <option value="slide">Slide</option>
        <option value="none">Instant</option>
      </select>
    </div>
    <label class="switch-row" for="setNightDim">
      <div class="switch-copy">
        <strong>Night Dim</strong>
        <span>Uses one quarter of your selected brightness during the scheduled hours.</span>
      </div>
      <input id="setNightDim" name="night-dim" type="checkbox" onchange="updateNightControls(); scheduleDisplaySync(0)">
    </label>
    <div id="nightTimeGrid" class="time-grid">
      <div class="form-group">
        <label for="setNightStart">Starts</label>
        <input id="setNightStart" name="night-start" type="time" value="23:00" onchange="scheduleDisplaySync(0)">
      </div>
      <div class="form-group">
        <label for="setNightEnd">Ends</label>
        <input id="setNightEnd" name="night-end" type="time" value="07:00" onchange="scheduleDisplaySync(0)">
      </div>
    </div>
    <label class="switch-row" for="setHudAutoHide">
      <div class="switch-copy">
        <strong>Auto-Hide Status Bar (HUD)</strong>
        <span>Hides top clock/battery and bottom deck info after 5 seconds of inactivity. Turn off to keep HUD items always visible.</span>
      </div>
      <input id="setHudAutoHide" name="hud-auto-hide" type="checkbox" onchange="scheduleDisplaySync(0)">
    </label>
    <label class="switch-row" for="setIdleOff">
      <div class="switch-copy">
        <strong>Screen Off After Inactivity</strong>
        <span>Turns off AMOLED pixels after the selected idle time. Touch once to wake.</span>
      </div>
      <input id="setIdleOff" name="idle-off" type="checkbox" onchange="updateIdleControls(); scheduleDisplaySync(0)">
    </label>
    <div id="idleTimeRow" style="margin-top:12px;">
      <label for="setIdleHours" style="display:block;margin-bottom:6px;font-size:var(--text-small);color:var(--muted);">Idle timeout</label>
      <div class="range-row">
        <input id="setIdleHours" type="range" min="1" max="8" step="1" value="4" oninput="updateIdleHoursLabel(); scheduleDisplaySync(140)">
        <output id="idleHoursValue" class="range-value" for="setIdleHours">4 hours</output>
      </div>
    </div>
  </div>

  <div class="card">
    <div class="settings-kicker">Active Deck</div>
    <h3 style="margin-bottom:12px;">Study Behavior</h3>
    <div class="form-group">
      <label for="setStudyMode">Study Mode</label>
      <select id="setStudyMode" name="study-mode" onchange="scheduleDeckSync(0)">
        <option value="all">All Cards</option>
        <option value="starred">Starred Only</option>
        <option value="weighted">Spaced Repetition</option>
      </select>
    </div>
    <div class="form-group">
      <label for="setOrder">Order</label>
      <select id="setOrder" name="order-mode" onchange="scheduleDeckSync(0)">
        <option value="sequential">Sequential</option>
        <option value="shuffle">Shuffle — No Repeats</option>
      </select>
    </div>
    <div class="form-group">
      <label for="setReveal">Reveal</label>
      <select id="setReveal" name="reveal-mode" onchange="updateSimulatorVisuals(); scheduleDeckSync(0)">
        <option value="always">Always Show Both Sides</option>
        <option value="tap">Tap to Reveal Bottom</option>
      </select>
    </div>
    <div class="form-group">
      <label for="setDwell">Dwell Timing</label>
      <select id="setDwell" name="dwell-timing" onchange="scheduleDeckSync(0)">
        <option value="auto">Adaptive to Text Length</option>
        <option value="fixed">Fixed — 10 Seconds</option>
      </select>
    </div>
  </div>

  <div class="card device-card danger-zone">
    <div class="settings-kicker">Device</div>
    <p class="settings-copy" id="wifiHint">To manage networks, turn off Web Manager on the device and choose Set up Wi-Fi.</p>
    <div id="networkEditor" hidden>
      <label for="wifiName">Network name</label>
      <input type="text" id="wifiName" autocomplete="off" maxlength="32" autocapitalize="off" spellcheck="false">
      <label for="wifiKey">Password</label>
      <input type="password" id="wifiKey" autocomplete="new-password" maxlength="64">
      <button class="btn btn-secondary" onclick="editNetwork(false)">Save network</button>
      <button class="btn btn-secondary" onclick="editNetwork(true)">Forget network</button>
      <p id="networkResult" role="status" class="settings-copy"></p>
    </div>
    <button class="btn btn-danger" style="margin-top:10px;" onclick="resetMemoFrame()">Reset MemoFrame Data</button>
  </div>
</div>
</section>

<div id="toast" class="toast" role="status" aria-live="polite">Saved</div>
<div id="busyOverlay" class="busy-overlay" role="status" aria-live="polite" aria-busy="true">
  <div class="busy-card"><div class="busy-spinner"></div><div id="busyTitle" class="busy-title">Working…</div><div id="busyDetail" class="busy-detail">Please keep this page open.</div></div>
</div>

<!-- EDIT MODAL -->
<div id="editModal" class="modal-overlay" role="dialog" aria-modal="true" aria-labelledby="editModalTitle">
  <div class="modal-card">
    <h3 id="editModalTitle" style="margin-bottom:12px;">Edit Card</h3>
    <input type="hidden" id="editId">
    <div class="form-group">
      <label for="editTop">Top Content</label>
      <input type="text" id="editTop" name="edit-top" autocomplete="off">
    </div>
    <div class="form-group">
      <label for="editBottom">Bottom Content</label>
      <input type="text" id="editBottom" name="edit-bottom" autocomplete="off">
    </div>
    <div class="form-group">
      <label for="editDiff">Difficulty</label>
      <select id="editDiff" name="edit-difficulty">
        <option value="0">Normal (Standard Frequency)</option>
        <option value="1">Hard (3x Frequency)</option>
        <option value="2">Mastered (Low Frequency)</option>
      </select>
    </div>
    <div class="modal-actions">
      <button class="btn btn-secondary" style="flex:1;" onclick="closeEditModal()">Cancel</button>
      <button class="btn" style="flex:1;" onclick="saveEditCard()">Save Changes</button>
    </div>
  </div>
</div>

<!-- MOVE MODAL -->
<div id="moveModal" class="modal-overlay" role="dialog" aria-modal="true" aria-labelledby="moveModalTitle">
  <div class="modal-card">
    <h3 id="moveModalTitle" style="margin-bottom:12px;">Move Selected Cards</h3>
    <p style="font-size:0.85rem; color:var(--text-muted); margin-bottom:12px;">Select the destination deck:</p>
    <div class="form-group">
      <label for="moveTargetDeck">Destination Deck</label>
      <select id="moveTargetDeck" name="move-target"></select>
    </div>
    <div class="modal-actions">
      <button class="btn btn-secondary" style="flex:1;" onclick="closeMoveModal()">Cancel</button>
      <button class="btn" style="flex:1;" onclick="confirmMoveCards()">Move Cards</button>
    </div>
  </div>
</div>

<!-- DECK MANAGEMENT MODAL -->
<div id="deckModal" class="modal-overlay" role="dialog" aria-modal="true" aria-labelledby="deckModalTitle">
  <div class="modal-card">
    <h3 id="deckModalTitle" style="margin-bottom:12px;">Manage Decks</h3>
    <div class="form-group">
      <label for="currentDeckName">Active Deck</label>
      <input type="text" id="currentDeckName" name="current-deck-name" autocomplete="off">
    </div>
    <div style="display:flex; gap:8px; margin-bottom:16px;">
      <button class="btn btn-secondary" onclick="renameCurrentDeck()">Rename Active Deck</button>
      <button class="btn btn-danger" onclick="deleteCurrentDeck()">Delete Deck</button>
    </div>
    <hr style="border-color:var(--border); margin:12px 0;">
    <h4 style="margin-bottom:8px;">Create New Deck</h4>
    <div class="form-group">
      <label for="newDeckName">Deck Name</label>
      <input type="text" id="newDeckName" name="new-deck-name" autocomplete="off" placeholder="Spanish phrases or daily quotes…">
    </div>
    <button class="btn with-icon" onclick="createNewDeck()"><span class="material-symbols-outlined" aria-hidden="true">add</span><span>Create Deck</span></button>
    <div class="modal-actions" style="margin-top:12px;">
      <button class="btn btn-secondary" onclick="closeDeckModal()">Close</button>
    </div>
  </div>
</div>

</main>
</div>

<script src="/coloris.min.js"></script>
<script>
let allItems = [];
let allSections = [];
let activeSectionId = '';
let selectedIds = new Set();
let batchOperationInFlight = false;

function showToast(msg) {
  const t = document.getElementById('toast');
  t.innerText = msg;
  t.classList.add('show');
  setTimeout(() => t.classList.remove('show'), 2000);
}

// Keep the device awake only while the manager is actually being used. The
// page sends a debounced activity marker for user gestures; merely leaving a
// browser tab open does not keep the radio on indefinitely.
let activityTimer = 0;
function noteWebActivity() {
  clearTimeout(activityTimer);
  activityTimer = setTimeout(() => {
    fetch('/api/web/activity', { method:'POST', cache:'no-store' }).catch(() => {});
  }, 120);
}
['pointerdown','keydown','input','change','scroll'].forEach(type => {
  document.addEventListener(type, noteWebActivity, { passive:true });
});

function switchTab(tabId) {
  document.querySelectorAll('.tab-btn').forEach(b => {
    const active = b.dataset.tab === tabId;
    b.classList.toggle('active', active);
    b.setAttribute('aria-selected', active ? 'true' : 'false');
  });
  document.querySelectorAll('.tab-content').forEach(c => c.classList.remove('active'));
  document.getElementById(tabId).classList.add('active');
  history.replaceState(null, '', '#' + tabId.replace('Tab', ''));
  if (tabId === 'itemsTab') loadSectionsAndItems();
  if (tabId === 'settingsTab') {
    loadSettings();
    loadDisplaySettings();
  }
  if (tabId === 'addTab') {
    populateDeckSelects();
    if (matchMedia('(hover:hover) and (pointer:fine)').matches) {
      setTimeout(() => document.getElementById('addTop').focus(), 100);
    }
  }
  if (tabId === 'importTab') populateDeckSelects();
}

function escapeHtml(value) {
  return String(value ?? '').replace(/[&<>"']/g, ch => ({
    '&':'&amp;', '<':'&lt;', '>':'&gt;', '"':'&quot;', "'":'&#39;'
  })[ch]);
}

async function loadSectionsAndItems() {
  await loadSections();
  await loadItems();
}

async function loadSections() {
  try {
    const res = await fetch('/api/sections');
    const data = await res.json();
    allSections = data.sections || [];
    activeSectionId = data.active_id || (allSections[0] ? allSections[0].id : '');
    populateDeckSelects();
  } catch (e) {
    console.error('Failed to load sections', e);
  }
}

function populateDeckSelects() {
  const ds = document.getElementById('deckSelect');
  const as = document.getElementById('addDeckSelect');
  const is = document.getElementById('importDeckSelect');
  const ms = document.getElementById('moveTargetDeck');

  const optionsHtml = allSections.map(s => `
    <option value="${escapeHtml(s.id)}" ${s.id === activeSectionId ? 'selected' : ''}>${escapeHtml(s.name)} (${s.item_count})</option>
  `).join('');

  if (ds) ds.innerHTML = optionsHtml;
  if (as) as.innerHTML = optionsHtml;
  if (is) is.innerHTML = optionsHtml;
  if (ms) {
    ms.innerHTML = allSections.filter(s => s.id !== activeSectionId).map(s => `
      <option value="${escapeHtml(s.id)}">${escapeHtml(s.name)}</option>
    `).join('');
  }
  const curName = document.getElementById('currentDeckName');
  const act = allSections.find(s => s.id === activeSectionId);
  if (curName && act) curName.value = act.name;
}

async function switchDeck(secId) {
  if (!secId || secId === activeSectionId) return;
  await fetch('/api/sections/select', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ id: secId })
  });
  activeSectionId = secId;
  showToast('Deck switched!');
  loadSectionsAndItems();
}

function openDeckModal() {
  const act = allSections.find(s => s.id === activeSectionId);
  if (act) document.getElementById('currentDeckName').value = act.name;
  document.getElementById('deckModal').classList.add('show');
}

function closeDeckModal() {
  document.getElementById('deckModal').classList.remove('show');
}

async function createNewDeck() {
  const name = document.getElementById('newDeckName').value.trim();
  if (!name) return;
  const res = await fetch('/api/sections/create', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ name: name })
  });
  if (res.ok) {
    document.getElementById('newDeckName').value = '';
    showToast('New deck created!');
    closeDeckModal();
    loadSectionsAndItems();
  } else {
    alert('Failed to create deck');
  }
}

async function renameCurrentDeck() {
  const name = document.getElementById('currentDeckName').value.trim();
  if (!name || !activeSectionId) return;
  const res = await fetch('/api/sections/rename', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ id: activeSectionId, name: name })
  });
  if (res.ok) {
    showToast('Deck renamed!');
    closeDeckModal();
    loadSectionsAndItems();
  }
}

async function deleteCurrentDeck() {
  if (allSections.length <= 1) {
    alert('Cannot delete the only remaining deck.');
    return;
  }
  if (!confirm('Are you sure you want to delete this deck and all its cards?')) return;
  const res = await fetch('/api/sections/delete', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ id: activeSectionId })
  });
  if (res.ok) {
    showToast('Deck deleted!');
    closeDeckModal();
    loadSectionsAndItems();
  }
}

async function loadItems() {
  try {
    const res = await fetch(`/api/items?offset=0&limit=500&section_id=${activeSectionId}`);
    const data = await res.json();
    allItems = data.items || [];
    document.getElementById('itemCountText').innerText = `${data.total || allItems.length} cards`;
    updateStorageMeter(data.used_bytes || 0, data.free_bytes || 524288);
    selectedIds.clear();
    updateBatchBar();
    handleSearchSort();
  } catch (e) {
    document.getElementById('itemsList').innerText = 'Failed to load cards.';
  }
}

function handleSearchSort() {
  const query = (document.getElementById('searchInput').value || '').trim().toLowerCase();
  const sort = document.getElementById('sortSelect').value;

  let filtered = allItems.filter(item => {
    if (!query) return true;
    return (item.top && item.top.toLowerCase().includes(query)) ||
           (item.bottom && item.bottom.toLowerCase().includes(query));
  });

  if (sort === 'az') {
    filtered.sort((a, b) => (a.top || '').localeCompare(b.top || ''));
  } else if (sort === 'za') {
    filtered.sort((a, b) => (b.top || '').localeCompare(a.top || ''));
  } else if (sort === 'short') {
    filtered.sort((a, b) => ((a.top||'').length + (a.bottom||'').length) - ((b.top||'').length + (b.bottom||'').length));
  } else if (sort === 'long') {
    filtered.sort((a, b) => ((b.top||'').length + (b.bottom||'').length) - ((a.top||'').length + (a.bottom||'').length));
  }

  renderCards(filtered);
  updateBatchBar();
}

function renderCards(items) {
  const list = document.getElementById('itemsList');
  const countEl = document.getElementById('matchCountText');
  countEl.innerText = (items.length !== allItems.length) ? `Showing ${items.length} of ${allItems.length}` : `${items.length} cards`;

  if (items.length === 0) {
    list.innerHTML = '<p style="color:var(--text-muted); text-align:center; padding:20px;">No matching cards in this deck.</p>';
    return;
  }

  list.innerHTML = items.map(item => {
    const isSel = selectedIds.has(item.id);
    const isPaused = item.enabled === false;
    const isStarred = item.starred === true;
    const diffTag = item.difficulty === 1 ? '<span class="status-badge" style="color:#ef4444; border-color:#ef4444;">Hard</span>' : (item.difficulty === 2 ? '<span class="status-badge" style="color:#22c55e;">Mastered</span>' : '');

    return `
      <div class="item-row ${isPaused ? 'paused' : ''}">
        <div class="card-left">
          <input type="checkbox" class="item-check" aria-label="Select card" ${isSel ? 'checked' : ''} onchange="toggleSelectCard('${escapeHtml(item.id)}', this.checked)">
                <button type="button" class="item-texts item-text-edit" title="Edit card" aria-label="Edit card: ${escapeHtml(item.top)}" onclick="openEditModal('${escapeHtml(item.id)}')">
                  <div class="item-top">${escapeHtml(item.top)} ${isPaused ? '<span class="status-badge">Paused</span>' : ''} ${diffTag}</div>
                  <div class="item-bot">${escapeHtml(item.bottom || '')}</div>
                </button>
        </div>
        <div class="item-actions">
          <button class="icon-btn ${isStarred ? 'is-active' : ''}" title="${isStarred ? 'Remove favorite' : 'Add favorite'}" aria-label="${isStarred ? 'Remove favorite' : 'Add favorite'}" onclick="toggleItemStar('${item.id}')"><span class="material-symbols-outlined" aria-hidden="true">${isStarred ? 'star' : 'star_border'}</span></button>
          <button class="icon-btn" title="Preview on screen" aria-label="Preview on screen" onclick="previewItem('${item.id}')"><span class="material-symbols-outlined" aria-hidden="true">visibility</span></button>
          <button class="icon-btn ${isPaused ? '' : 'is-active'}" title="${isPaused ? 'Enable card' : 'Pause card'}" aria-label="${isPaused ? 'Enable card' : 'Pause card'}" onclick="toggleItemEnabled('${item.id}', ${isPaused})"><span class="material-symbols-outlined" aria-hidden="true">${isPaused ? 'play_arrow' : 'pause'}</span></button>
          <button class="icon-btn danger" title="Delete card" aria-label="Delete card" onclick="deleteItem('${item.id}')"><span class="material-symbols-outlined" aria-hidden="true">delete</span></button>
        </div>
      </div>
    `;
  }).join('');
}

function toggleSelectCard(id, checked) {
  if (checked) selectedIds.add(id);
  else selectedIds.delete(id);
  updateBatchBar();
}

function toggleSelectAll(checked) {
  if (checked) {
    allItems.forEach(it => selectedIds.add(it.id));
  } else {
    selectedIds.clear();
  }
  updateBatchBar();
  handleSearchSort();
}

function deselectAll() {
  selectedIds.clear();
  const sc = document.getElementById('selectAllCheck');
  if (sc) sc.checked = false;
  updateBatchBar();
  handleSearchSort();
}

function updateBatchBar() {
  const bar = document.getElementById('batchBar');
  const selectedItems = allItems.filter(item => selectedIds.has(item.id));
  const count = selectedItems.length;
  const enabledCount = selectedItems.filter(item => item.enabled !== false).length;
  const pausedCount = count - enabledCount;
  const enableBtn = document.getElementById('batchEnableBtn');
  const pauseBtn = document.getElementById('batchPauseBtn');
  const moveBtn = document.getElementById('batchMoveBtn');
  const deleteBtn = document.getElementById('batchDeleteBtn');
  const clearBtn = document.getElementById('batchClearBtn');
  const selectAll = document.getElementById('selectAllCheck');

  document.getElementById('selectedCount').innerText = count;
  document.getElementById('selectedState').innerText = count === 0 ? '' :
    (pausedCount === count ? '· all paused' :
      (enabledCount === count ? '· all active' :
        `· ${enabledCount} active, ${pausedCount} paused`));

  enableBtn.hidden = count === 0 || pausedCount === 0;
  pauseBtn.hidden = count === 0 || enabledCount === 0;
  enableBtn.classList.toggle('batch-btn-primary', pausedCount === count && count > 0);
  pauseBtn.classList.toggle('batch-btn-primary', enabledCount === count && count > 0);
  moveBtn.hidden = allSections.filter(section => section.id !== activeSectionId).length === 0;
  [enableBtn, pauseBtn, moveBtn, deleteBtn, clearBtn].forEach(button => {
    button.disabled = batchOperationInFlight;
  });
  bar.setAttribute('aria-busy', batchOperationInFlight ? 'true' : 'false');

  if (selectAll) {
    selectAll.checked = allItems.length > 0 && count === allItems.length;
    selectAll.indeterminate = count > 0 && count < allItems.length;
  }
  if (count > 0) bar.classList.add('show');
  else bar.classList.remove('show');
}

function setBatchBusy(busy) {
  batchOperationInFlight = busy;
  updateBatchBar();
}

function openMoveModal() {
  if (selectedIds.size === 0 || batchOperationInFlight) return;
  if (!allSections.some(section => section.id !== activeSectionId)) {
    showToast('Create another deck before moving cards');
    return;
  }
  populateDeckSelects();
  document.getElementById('moveModal').classList.add('show');
}

function closeMoveModal() {
  document.getElementById('moveModal').classList.remove('show');
}

async function confirmMoveCards() {
  const dstId = document.getElementById('moveTargetDeck').value;
  if (!dstId || dstId === activeSectionId || batchOperationInFlight) return;
  setBatchBusy(true);
  try {
    const res = await fetch('/api/items/move', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        src_section_id: activeSectionId,
        dst_section_id: dstId,
        ids: Array.from(selectedIds)
      })
    });
    if (!res.ok) throw new Error('Move failed');
    closeMoveModal();
    selectedIds.clear();
    showToast('Cards moved to deck!');
    await loadSectionsAndItems();
  } catch (error) {
    showToast('Could not move selected cards');
  } finally {
    setBatchBusy(false);
  }
}

async function previewItem(id) {
  try {
    const res = await fetch('/api/items/preview', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ id: id })
    });
    if (res.ok) showToast('Previewing card on display!');
  } catch (e) {
    showToast('Failed to preview card');
  }
}

async function toggleItemStar(id) {
  const item = allItems.find(it => it.id === id);
  if (!item) return;
  try {
    const res = await fetch('/api/items/star', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ id: id })
    });
    if (!res.ok) throw new Error('Favorite update failed');
    item.starred = !item.starred;
    handleSearchSort();
    showToast(item.starred ? 'Starred' : 'Unstarred');
  } catch (error) {
    showToast('Could not update favorite');
  }
}

async function toggleItemEnabled(id, enable) {
  const item = allItems.find(it => it.id === id);
  if (!item) return;
  try {
    const res = await fetch('/api/items/update', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ id: id, top: item.top, bottom: item.bottom, enabled: enable, starred: item.starred, difficulty: item.difficulty || 0 })
    });
    if (!res.ok) throw new Error('Card update failed');
    item.enabled = enable;
    handleSearchSort();
    showToast(enable ? 'Card enabled!' : 'Card paused!');
  } catch (error) {
    showToast('Could not update card');
  }
}

function openEditModal(id) {
  const item = allItems.find(it => it.id === id);
  if (!item) return;
  document.getElementById('editId').value = item.id;
  document.getElementById('editTop').value = item.top || '';
  document.getElementById('editBottom').value = item.bottom || '';
  document.getElementById('editDiff').value = item.difficulty || 0;
  document.getElementById('editModal').classList.add('show');
}

function closeEditModal() {
  document.getElementById('editModal').classList.remove('show');
}

async function saveEditCard() {
  const id = document.getElementById('editId').value;
  const top = document.getElementById('editTop').value.trim();
  const bottom = document.getElementById('editBottom').value.trim();
  const diff = parseInt(document.getElementById('editDiff').value) || 0;
  if (!top && !bottom) return;

  const item = allItems.find(it => it.id === id);
  const enabled = item ? item.enabled : true;
  const starred = item ? item.starred : false;

  try {
    const res = await fetch('/api/items/update', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ id: id, top: top, bottom: bottom, enabled: enabled, starred: starred, difficulty: diff, preview: true })
    });
    if (res.ok) {
      closeEditModal();
      showToast('Card updated!');
      loadItems();
    } else {
      alert('Failed to update card');
    }
  } catch (e) {
    alert('Network error');
  }
}

async function batchDelete() {
  if (selectedIds.size === 0 || batchOperationInFlight) return;
  if (!confirm(`Delete ${selectedIds.size} selected cards?`)) return;
  setBatchBusy(true);
  try {
    const res = await fetch('/api/items/delete', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ ids: Array.from(selectedIds) })
    });
    if (!res.ok) throw new Error('Delete failed');
    selectedIds.clear();
    showToast('Cards deleted!');
    await loadItems();
  } catch (error) {
    showToast('Could not delete selected cards');
  } finally {
    setBatchBusy(false);
  }
}

async function batchToggle(enable) {
  if (selectedIds.size === 0 || batchOperationInFlight) return;
  const ids = allItems
    .filter(item => selectedIds.has(item.id) && item.enabled !== enable)
    .map(item => item.id);
  if (ids.length === 0) {
    updateBatchBar();
    return;
  }
  setBatchBusy(true);
  try {
    const res = await fetch('/api/items/enabled', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ ids: ids, enabled: enable })
    });
    if (!res.ok) throw new Error('Update failed');
    allItems.forEach(item => {
      if (ids.includes(item.id)) item.enabled = enable;
    });
    showToast(`${ids.length} ${ids.length === 1 ? 'card' : 'cards'} ${enable ? 'enabled' : 'paused'}`);
    handleSearchSort();
  } catch (error) {
    showToast('Could not update selected cards');
  } finally {
    setBatchBusy(false);
  }
}

function updateStorageMeter(used, free) {
  const total = used + free;
  const pct = Math.min(100, Math.round((used / total) * 100));
  document.getElementById('meterFill').style.width = pct + '%';
  document.getElementById('meterText').innerText = `Used: ${(used/1024).toFixed(1)} KB / ${(total/1024).toFixed(0)} KB`;
}

async function submitAddItem() {
  const top = document.getElementById('addTop').value.trim();
  const bot = document.getElementById('addBottom').value.trim();
  const secId = document.getElementById('addDeckSelect').value || activeSectionId;
  if (!top && !bot) return;

  try {
    const res = await fetch('/api/items/add', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ section_id: secId, top: top, bottom: bot, enabled: true })
    });
    if (res.ok) {
      document.getElementById('addTop').value = '';
      document.getElementById('addBottom').value = '';
      document.getElementById('addTop').focus();
      showToast('Card added & previewed!');
      loadSections();
    } else {
      const err = await res.json();
      alert('Error: ' + (err.error || 'Failed to add card'));
    }
  } catch (e) {
    alert('Network error');
  }
}

async function deleteItem(id) {
  if (!confirm('Delete this card?')) return;
  await fetch('/api/items/delete', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ ids: [id] })
  });
  loadItems();
}

async function submitBulkImport() {
  const text = document.getElementById('importText').value;
  const secId = document.getElementById('importDeckSelect').value || activeSectionId;
  const lines = text.split('\n');
  const cards = [];
  for (const line of lines) {
    const trimmed = line.trim();
    if (!trimmed) continue;
    let parts = trimmed.split(/[-–:\t=]/);
    let top = '';
    let bot = '';
    if (parts.length >= 2) {
      top = parts[0].trim();
      bot = parts.slice(1).join('-').trim();
    } else {
      top = trimmed;
      bot = '';
    }
    if (top.length > 0) {
      cards.push({top: top, bottom: bot, enabled: true});
    }
  }
  if (!cards.length) return;
  showBusy('Importing cards', `0 of ${cards.length}`);
  let count = 0;
  try {
    for (let start = 0; start < cards.length; start += 32) {
      const chunk = cards.slice(start, start + 32);
      const res = await fetch('/api/items/import/chunk', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ section_id: secId, items: chunk })
      });
      if (!res.ok) throw new Error('Import failed');
      const result = await res.json();
      count += Number(result.added || 0);
      updateBusy(`${Math.min(start + chunk.length, cards.length)} of ${cards.length}`);
    }
    document.getElementById('importText').value = '';
    showToast(`Imported ${count} cards!`);
    switchTab('itemsTab');
    loadSectionsAndItems();
  } catch (error) {
    alert(`Import stopped after ${count} cards. Saved cards remain safe.`);
  } finally {
    hideBusy();
  }
}

function showBusy(title, detail) {
  document.getElementById('busyTitle').innerText = title;
  document.getElementById('busyDetail').innerText = detail;
  document.getElementById('busyOverlay').classList.add('show');
}
function updateBusy(detail) { document.getElementById('busyDetail').innerText = detail; }
function hideBusy() { document.getElementById('busyOverlay').classList.remove('show'); }

function copyAiPrompt() {
  const p = `Convert the following notes/data into MemoFrame card format:
- Exactly one card per line.
- Use format: Top Content - Bottom Content
- For standalone quotes or single reminders, write the text on a single line without a dash.
- Output ONLY the clean lines without bullets, numbers, or markdown code blocks.

Content:
[PASTE YOUR RAW TEXT / VOCABULARY / NOTES HERE]`;

  if (navigator.clipboard && navigator.clipboard.writeText) {
    navigator.clipboard.writeText(p).then(() => showToast('AI Prompt copied to clipboard!'));
  } else {
    const el = document.createElement('textarea');
    el.value = p;
    document.body.appendChild(el);
    el.select();
    document.execCommand('copy');
    document.body.removeChild(el);
    showToast('AI Prompt copied to clipboard!');
  }
}

async function loadSettings() {
  try {
    const res = await fetch('/api/settings');
    if (!res.ok) throw new Error('Could not load deck settings');
    const d = await res.json();
    document.getElementById('setOrder').value = d.order || 'sequential';
    document.getElementById('setReveal').value = d.reveal || 'always';
    document.getElementById('setDwell').value = d.dwell || 'auto';
    document.getElementById('setStudyMode').value = d.study_mode || 'all';
    updateSimulatorVisuals();
  } catch (error) {
    showToast('Deck settings unavailable');
  }
}

let deckSyncTimer = null;
let deckSyncInFlight = false;
let deckSyncPending = false;
let displaySyncTimer = null;
let displaySyncInFlight = false;
let displaySyncPending = false;

function scheduleDeckSync(delay = 0) {
  deckSyncPending = true;
  clearTimeout(deckSyncTimer);
  deckSyncTimer = setTimeout(saveSettings, delay);
}

async function saveSettings() {
  if (deckSyncInFlight) return;
  deckSyncPending = false;
  deckSyncInFlight = true;
  try {
    const res = await fetch('/api/settings', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        order: document.getElementById('setOrder').value,
        reveal: document.getElementById('setReveal').value,
        dwell: document.getElementById('setDwell').value,
        study_mode: document.getElementById('setStudyMode').value
      })
    });
    if (!res.ok) throw new Error('Save failed');
  } catch (error) {
    showToast('Could not sync deck settings');
  } finally {
    deckSyncInFlight = false;
    if (deckSyncPending) {
      clearTimeout(deckSyncTimer);
      deckSyncTimer = setTimeout(saveSettings, 0);
    }
  }
}

let simCurrentSlot = 'A';
let simAnimInFlight = false;
let simRevealed = false;

function applyColorPreset(topHex, botHex) {
  updateTextColor('top', topHex, false);
  updateTextColor('bottom', botHex, true);
  showToast('Applied color preset');
}

function updateBrightnessLabel() {
  const val = document.getElementById('setBrightness').value;
  document.getElementById('brightnessValue').innerText = val + '%';
  updateSimulatorVisuals();
}

function normalizeColor(value) {
  const color = String(value || '').trim().replace(/^#/, '').toUpperCase();
  return /^[0-9A-F]{6}$/.test(color) ? color : null;
}

function updateTextColor(role, value, shouldSync = false) {
  const color = normalizeColor(value);
  if (!color) return;
  const prefix = role === 'top' ? 'Top' : 'Bottom';
  const field = document.getElementById('set' + prefix + 'ColorHex');
  field.value = '#' + color;
  const wrapper = field.closest('.clr-field');
  if (wrapper) wrapper.style.color = '#' + color;
  document.getElementById('textColorPreview').style.setProperty(
    role === 'top' ? '--preview-top' : '--preview-bottom', '#' + color);
  updateSimulatorVisuals();
  if (shouldSync) scheduleDisplaySync(125);
}

function updateTextColorFromHex(role, value) {
  const color = normalizeColor(value);
  if (color) updateTextColor(role, color, true);
}

function updateSimulatorVisuals() {
  const bezel = document.getElementById('frameSimBezel');
  if (!bezel) return;
  const topColor = '#' + (normalizeColor(document.getElementById('setTopColorHex').value) || 'FFFFFF');
  const botColor = '#' + (normalizeColor(document.getElementById('setBottomColorHex').value) || '22C55E');
  const bVal = Number(document.getElementById('setBrightness').value) || 86;
  const nightDim = document.getElementById('setNightDim').checked;
  const hudAutoHide = document.getElementById('setHudAutoHide').checked;

  const topA = document.getElementById('frameSimTopA');
  const botA = document.getElementById('frameSimBotA');
  const topB = document.getElementById('frameSimTopB');
  const botB = document.getElementById('frameSimBotB');
  if (topA) topA.style.color = topColor;
  if (topB) topB.style.color = topColor;
  if (botA) botA.style.color = botColor;
  if (botB) botB.style.color = botColor;

  const hudTop = document.getElementById('frameSimHudTop');
  const hudBot = document.getElementById('frameSimHudBot');
  if (hudTop && hudBot) {
    hudTop.classList.toggle('frame-sim-hud-faded', hudAutoHide);
    hudBot.classList.toggle('frame-sim-hud-faded', hudAutoHide);
  }

  // Calculate visual opacity/glow simulating AMOLED brightness
  const effBrightness = nightDim ? Math.round(bVal * 0.25) : bVal;
  const screenOpacity = Math.max(0.25, effBrightness / 100);
  const screen = document.getElementById('frameSimScreen');
  if (screen) screen.style.opacity = screenOpacity.toFixed(2);

  const info = document.getElementById('simEffectInfo');
  if (info) {
    info.innerText = `AMOLED ${effBrightness}%${nightDim ? ' (Night Dim)' : ''}`;
  }

  // Update tap-to-reveal mode visual state
  const revealMode = document.getElementById('setReveal') ? document.getElementById('setReveal').value : 'always';
  if (botA) botA.classList.toggle('reveal-tap-hidden', revealMode === 'tap' && !simRevealed);
  if (botB) botB.classList.toggle('reveal-tap-hidden', revealMode === 'tap' && !simRevealed);
}

function triggerSimTap() {
  const revealMode = document.getElementById('setReveal') ? document.getElementById('setReveal').value : 'always';
  if (revealMode === 'tap' && !simRevealed) {
    simRevealed = true;
    updateSimulatorVisuals();
    return;
  }
  animateSimTransition();
}

function animateSimTransition() {
  if (simAnimInFlight) return;
  const transition = document.getElementById('setTransition').value || 'crossfade';
  const slotA = document.getElementById('frameSimCardA');
  const slotB = document.getElementById('frameSimCardB');
  if (!slotA || !slotB) return;

  simAnimInFlight = true;
  simRevealed = false;
  const outSlot = simCurrentSlot === 'A' ? slotA : slotB;
  const inSlot = simCurrentSlot === 'A' ? slotB : slotA;

  outSlot.className = 'frame-sim-card-slot';
  inSlot.className = 'frame-sim-card-slot';

  if (transition === 'none') {
    outSlot.style.opacity = '0';
    outSlot.style.pointerEvents = 'none';
    outSlot.style.transform = 'none';
    inSlot.style.opacity = '1';
    inSlot.style.pointerEvents = 'auto';
    inSlot.style.transform = 'none';
    simCurrentSlot = simCurrentSlot === 'A' ? 'B' : 'A';
    simAnimInFlight = false;
    updateSimulatorVisuals();
  } else if (transition === 'slide') {
    inSlot.classList.add('frame-sim-trans-none');
    inSlot.style.transform = 'translateX(100%)';
    inSlot.style.opacity = '0';
    inSlot.style.pointerEvents = 'auto';

    // Force reflow
    void inSlot.offsetWidth;

    outSlot.classList.add('frame-sim-trans-slide');
    inSlot.classList.add('frame-sim-trans-slide');
    outSlot.style.transform = 'translateX(-100%)';
    outSlot.style.opacity = '0';
    inSlot.style.transform = 'translateX(0)';
    inSlot.style.opacity = '1';

    setTimeout(() => {
      outSlot.style.pointerEvents = 'none';
      simCurrentSlot = simCurrentSlot === 'A' ? 'B' : 'A';
      simAnimInFlight = false;
      updateSimulatorVisuals();
    }, 360);
  } else {
    // Crossfade
    inSlot.classList.add('frame-sim-trans-none');
    inSlot.style.transform = 'none';
    inSlot.style.opacity = '0';
    inSlot.style.pointerEvents = 'auto';

    void inSlot.offsetWidth;

    outSlot.classList.add('frame-sim-trans-fade');
    inSlot.classList.add('frame-sim-trans-fade');
    outSlot.style.opacity = '0';
    inSlot.style.opacity = '1';

    setTimeout(() => {
      outSlot.style.pointerEvents = 'none';
      simCurrentSlot = simCurrentSlot === 'A' ? 'B' : 'A';
      simAnimInFlight = false;
      updateSimulatorVisuals();
    }, 360);
  }
}

function updateNightControls() {
  const enabled = document.getElementById('setNightDim').checked;
  document.getElementById('nightTimeGrid').style.opacity = enabled ? '1' : '0.45';
  document.getElementById('setNightStart').disabled = !enabled;
  document.getElementById('setNightEnd').disabled = !enabled;
  updateSimulatorVisuals();
}

function updateIdleHoursLabel() {
  const input = document.getElementById('setIdleHours');
  const value = Math.max(1, Math.min(8, Number(input.value) || 4));
  input.value = value;
  document.getElementById('idleHoursValue').innerText =
    value + (value === 1 ? ' hour' : ' hours');
}

function updateIdleControls() {
  const enabled = document.getElementById('setIdleOff').checked;
  document.getElementById('idleTimeRow').style.opacity = enabled ? '1' : '0.45';
  document.getElementById('setIdleHours').disabled = !enabled;
}

async function loadDisplaySettings() {
  try {
    const res = await fetch('/api/display-settings');
    if (!res.ok) throw new Error('Could not load display settings');
    const d = await res.json();
    document.getElementById('setBrightness').value = d.brightness_percent ?? 86;
    if (d.bottom_color) {
      const accentHex = '#' + d.bottom_color;
      document.documentElement.style.setProperty('--accent', accentHex);
      document.documentElement.style.setProperty('--focus-color', accentHex + '66');
    }
    updateTextColor('top', d.top_color || 'FFFFFF');
    updateTextColor('bottom', d.bottom_color || '22C55E');
    document.getElementById('setTransition').value = d.transition || 'crossfade';
    document.getElementById('setNightDim').checked = d.night_dim !== false;
    document.getElementById('setNightStart').value = String(d.night_start ?? 23).padStart(2, '0') + ':00';
    document.getElementById('setNightEnd').value = String(d.night_end ?? 7).padStart(2, '0') + ':00';
    document.getElementById('setHudAutoHide').checked = d.hud_auto_hide !== false;
    document.getElementById('setIdleOff').checked = d.screen_off_4h !== false;
    document.getElementById('setIdleHours').value =
      Math.max(1, Math.min(8, Number(d.screen_off_idle_hours) || 4));
    updateBrightnessLabel();
    updateNightControls();
    updateIdleHoursLabel();
    updateIdleControls();
    updateSimulatorVisuals();
  } catch (error) {
    showToast('Display settings unavailable');
  }
}

function scheduleDisplaySync(delay = 0) {
  displaySyncPending = true;
  clearTimeout(displaySyncTimer);
  displaySyncTimer = setTimeout(saveDisplaySettings, delay);
}

async function saveDisplaySettings() {
  if (displaySyncInFlight) return;
  displaySyncPending = false;
  displaySyncInFlight = true;
  const start = Number(document.getElementById('setNightStart').value.split(':')[0]);
  const end = Number(document.getElementById('setNightEnd').value.split(':')[0]);
  try {
    const res = await fetch('/api/display-settings', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        brightness_percent: Number(document.getElementById('setBrightness').value),
        top_color: normalizeColor(document.getElementById('setTopColorHex').value),
        bottom_color: normalizeColor(document.getElementById('setBottomColorHex').value),
        transition: document.getElementById('setTransition').value,
        night_dim: document.getElementById('setNightDim').checked,
        night_start: start,
        night_end: end,
        hud_auto_hide: document.getElementById('setHudAutoHide').checked,
        screen_off_4h: document.getElementById('setIdleOff').checked,
        screen_off_idle_hours: Number(document.getElementById('setIdleHours').value)
      })
    });
    if (!res.ok) throw new Error('Save failed');
  } catch (error) {
    showToast('Could not sync display settings');
  } finally {
    displaySyncInFlight = false;
    if (displaySyncPending) {
      clearTimeout(displaySyncTimer);
      displaySyncTimer = setTimeout(saveDisplaySettings, 0);
    }
  }
}

async function syncBrowserTime() {
  let zone = '';
  try { zone = Intl.DateTimeFormat().resolvedOptions().timeZone || ''; } catch (error) {}
  try {
    await fetch('/api/system/time', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ epoch: Math.floor(Date.now() / 1000), zone: zone })
    });
  } catch (error) {
    // Time is an enhancement; card management remains fully offline-capable.
  }
}

async function networkSetup() {
  try {
    const res = await fetch('/api/system/status', {cache:'no-store'});
    if (res.ok && (await res.json()).wifi_mode === 'hotspot') {
      document.getElementById('networkEditor').hidden = false;
      document.getElementById('wifiHint').textContent = 'Save up to five networks. Close and reopen Web Manager on your device to connect.';
    }
  } catch (_) { /* Keep the setup instructions visible. */ }
}
async function editNetwork(remove) {
  const name = document.getElementById('wifiName').value;
  const field = document.getElementById('wifiKey');
  const note = document.getElementById('networkResult');
  if (!name) { note.textContent = 'Enter the network name.'; return; }
  if (remove && !confirm('Forget this network?')) return;
  if (!remove && !field.value && !confirm('Save an open network without a password?')) return;
  const body = JSON.stringify({name, key:remove ? '' : field.value, remove});
  field.value = '';
  try {
    const result = await fetch('/api/network', {method:'POST',headers:{'Content-Type':'application/json'},body});
    note.textContent = result.ok ? (remove ? 'Network forgotten.' : 'Saved. Reopen Web Manager to connect.') :
      'Check the network name, password and five-network limit.';
  } catch (_) { note.textContent = 'Reconnect to the device hotspot and try again.'; }
}

async function resetMemoFrame() {
  if (!confirm('Request a factory reset? Confirm on the device to erase all cards, settings and saved networks.')) return;
  try {
    const res = await fetch('/api/system/reset', {method:'POST'});
    showToast(res.ok ? 'Confirm reset on the device.' : 'Device busy. Please try again.');
  } catch (_) { showToast('Device unavailable.'); }
}

Coloris({
  el: '.memoframe-color-input',
  themeMode: 'light',
  format: 'hex',
  alpha: false,
  focusInput: false,
  selectInput: false,
  swatches: [
    '#FFF4D6','#FFB3C7','#FFC59B','#FFE58F',
    '#B8D8BA','#A8E6CF','#9FE7E5','#A7C7E7',
    '#B7B9F4','#D0B4E8','#E3B5E8','#E8A0BF'
  ]
});

const initialTab = ({cards:'itemsTab',add:'addTab',import:'importTab',settings:'settingsTab'})[location.hash.slice(1)] || 'itemsTab';
switchTab(initialTab);
loadSectionsAndItems();
syncBrowserTime();
networkSetup();
</script>
</body>
</html>
)rawliteral";

String normalized_authority(String value) {
    value.trim();
    value.toLowerCase();
    const int scheme = value.indexOf("://");
    if (scheme >= 0) value = value.substring(scheme + 3);
    const int slash = value.indexOf('/');
    if (slash >= 0) value = value.substring(0, slash);
    const int colon = value.indexOf(':');
    if (colon >= 0) value = value.substring(0, colon);
    return value;
}

bool authority_allowed(const String &value) {
    const String authority = normalized_authority(value);
    char current_ip[20]{};
    wifi_copy_ip(current_ip, sizeof(current_ip));
    const String hostname = String(s_hostname);
    return authority.equalsIgnoreCase("localhost") ||
           authority.equalsIgnoreCase("127.0.0.1") ||
           authority.equalsIgnoreCase(current_ip) ||
           authority.equalsIgnoreCase(hostname) ||
           authority.equalsIgnoreCase(hostname + ".local");
}

bool require_allowed_host() {
    const String host = s_server.hostHeader();
    const String origin = s_server.header("Origin");
    if (!host.length() || !authority_allowed(host) ||
        (origin.length() && !authority_allowed(origin))) {
        s_server.send(403, "application/json", "{\"error\":\"Forbidden origin\"}");
        return false;
    }
    const auto mode = wifi_web_mode();
    if (mode == WifiWebMode::LAN) {
        if (!wifi_session_code()[0] || !s_server.authenticate("memo", wifi_session_code())) {
            s_server.requestAuthentication(DIGEST_AUTH, "MemoFrame", "See Web Manager on your device.");
            return false;
        }
    } else if (mode != WifiWebMode::HOTSPOT) {
        s_server.send(503, "text/plain", "Session closed");
        return false;
    }
    s_server.sendHeader("Cache-Control", "no-store");
    return true;
}

void handle_import_chunk() {
    if (!require_allowed_host()) return;
    if (!s_server.hasArg("plain")) {
        s_server.send(400, "application/json", "{\"error\":\"Missing body\"}");
        return;
    }

    JsonDocument doc(card_json_allocator());
    if (deserializeJson(doc, s_server.arg("plain"))) {
        s_server.send(400, "application/json", "{\"error\":\"Invalid JSON\"}");
        return;
    }

    JsonArrayConst items_arr = doc["items"].as<JsonArrayConst>();
    if (items_arr.size() == 0 || items_arr.size() > 32) {
        s_server.send(400, "application/json", "{\"error\":\"Chunk must contain 1-32 cards\"}");
        return;
    }
    const char* sec_id = doc["section_id"] | "";
    const char* tops[32] = {};
    const char* bottoms[32] = {};
    bool enabled_values[32] = {};
    size_t input_count = 0;
    for (JsonObjectConst obj : items_arr) {
        tops[input_count] = obj["top"] | "";
        bottoms[input_count] = obj["bottom"] | "";
        enabled_values[input_count] = obj["enabled"] | true;
        ++input_count;
    }
    bool persisted = false;
    const size_t added = library_store_add_items_batch(
        sec_id, tops, bottoms, enabled_values, input_count, &persisted);
    if (!persisted) {
        s_server.send(500, "application/json", "{\"error\":\"Import chunk was not persisted\"}");
        return;
    }
    cycle_engine_notify_library_changed();
    String resp = "{\"status\":\"ok\",\"added\":" + String(added) + "}";
    s_server.send(200, "application/json", resp);
}

void handle_root() {
    if (!require_allowed_host()) return;
    // The portal is firmware-owned. Never let a phone keep showing an older
    // embedded page after an OTA or USB update.
    s_server.sendHeader("Cache-Control",
                        "no-store, no-cache, must-revalidate, max-age=0");
    s_server.sendHeader("Pragma", "no-cache");
    s_server.send_P(200, "text/html", INDEX_HTML);
}

void handle_get_sections() {
    if (!require_allowed_host()) return;
    Library& lib = library_store_get_library();
    JsonDocument doc;
    JsonArray sec_arr = doc["sections"].to<JsonArray>();

    for (size_t s = 0; s < lib.section_count; ++s) {
        JsonObject obj = sec_arr.add<JsonObject>();
        obj["id"] = lib.sections[s].id;
        obj["name"] = lib.sections[s].name;
        obj["item_count"] = lib.sections[s].item_count;
        obj["is_active"] = (s == lib.active_section_idx);
        obj["study_mode"] = (lib.sections[s].study_mode == STUDY_STARRED_ONLY) ? "starred" : ((lib.sections[s].study_mode == STUDY_WEIGHTED_SRS) ? "weighted" : "all");
    }
    if (lib.section_count > 0 && lib.active_section_idx < lib.section_count) {
        doc["active_id"] = lib.sections[lib.active_section_idx].id;
    } else {
        doc["active_id"] = "";
    }

    String resp;
    serializeJson(doc, resp);
    s_server.send(200, "application/json", resp);
}

void handle_create_section() {
    if (!require_allowed_host()) return;
    if (!s_server.hasArg("plain")) {
        s_server.send(400, "application/json", "{\"error\":\"Missing body\"}");
        return;
    }
    JsonDocument doc;
    if (deserializeJson(doc, s_server.arg("plain"))) {
        s_server.send(400, "application/json", "{\"error\":\"Invalid JSON\"}");
        return;
    }
    const char* name = doc["name"] | "";
    if (strlen(name) == 0) {
        s_server.send(400, "application/json", "{\"error\":\"Deck name cannot be empty\"}");
        return;
    }
    char new_id[SECTION_ID_MAX] = {};
    if (library_store_create_section(name, new_id, sizeof(new_id))) {
        library_store_select_section_by_id(new_id);
        cycle_engine_notify_library_changed();
        s_server.send(200, "application/json", "{\"status\":\"ok\",\"id\":\"" + String(new_id) + "\"}");
    } else {
        s_server.send(409, "application/json", "{\"error\":\"Deck limit reached\"}");
    }
}

void handle_select_section() {
    if (!require_allowed_host()) return;
    if (!s_server.hasArg("plain")) {
        s_server.send(400, "application/json", "{\"error\":\"Missing body\"}");
        return;
    }
    JsonDocument doc;
    if (deserializeJson(doc, s_server.arg("plain"))) {
        s_server.send(400, "application/json", "{\"error\":\"Invalid JSON\"}");
        return;
    }
    const char* id = doc["id"] | "";
    if (library_store_select_section_by_id(id)) {
        cycle_engine_notify_library_changed();
        s_server.send(200, "application/json", "{\"status\":\"ok\"}");
    } else {
        s_server.send(404, "application/json", "{\"error\":\"Deck not found\"}");
    }
}

void handle_rename_section() {
    if (!require_allowed_host()) return;
    if (!s_server.hasArg("plain")) {
        s_server.send(400, "application/json", "{\"error\":\"Missing body\"}");
        return;
    }
    JsonDocument doc;
    if (deserializeJson(doc, s_server.arg("plain"))) {
        s_server.send(400, "application/json", "{\"error\":\"Invalid JSON\"}");
        return;
    }
    const char* id = doc["id"] | "";
    const char* name = doc["name"] | "";
    if (library_store_rename_section(id, name)) {
        s_server.send(200, "application/json", "{\"status\":\"ok\"}");
    } else {
        s_server.send(404, "application/json", "{\"error\":\"Deck not found\"}");
    }
}

void handle_delete_section() {
    if (!require_allowed_host()) return;
    if (!s_server.hasArg("plain")) {
        s_server.send(400, "application/json", "{\"error\":\"Missing body\"}");
        return;
    }
    JsonDocument doc;
    if (deserializeJson(doc, s_server.arg("plain"))) {
        s_server.send(400, "application/json", "{\"error\":\"Invalid JSON\"}");
        return;
    }
    const char* id = doc["id"] | "";
    if (library_store_delete_section(id)) {
        cycle_engine_notify_library_changed();
        s_server.send(200, "application/json", "{\"status\":\"ok\"}");
    } else {
        s_server.send(400, "application/json", "{\"error\":\"Cannot delete deck\"}");
    }
}

void handle_move_items() {
    if (!require_allowed_host()) return;
    if (!s_server.hasArg("plain")) {
        s_server.send(400, "application/json", "{\"error\":\"Missing body\"}");
        return;
    }
    JsonDocument doc;
    if (deserializeJson(doc, s_server.arg("plain"))) {
        s_server.send(400, "application/json", "{\"error\":\"Invalid JSON\"}");
        return;
    }
    const char* src_sec = doc["src_section_id"] | "";
    const char* dst_sec = doc["dst_section_id"] | "";
    JsonArrayConst ids_arr = doc["ids"].as<JsonArrayConst>();
    const char* ids[MAX_ITEMS];
    size_t count = 0;
    for (const char* id : ids_arr) {
        if (count < MAX_ITEMS) ids[count++] = id;
    }
    if (library_store_move_items(src_sec, dst_sec, ids, count)) {
        cycle_engine_notify_library_changed();
        s_server.send(200, "application/json", "{\"status\":\"ok\"}");
    } else {
        s_server.send(400, "application/json", "{\"error\":\"Move failed\"}");
    }
}

void handle_toggle_star() {
    if (!require_allowed_host()) return;
    if (!s_server.hasArg("plain")) {
        s_server.send(400, "application/json", "{\"error\":\"Missing body\"}");
        return;
    }
    JsonDocument doc;
    if (deserializeJson(doc, s_server.arg("plain"))) {
        s_server.send(400, "application/json", "{\"error\":\"Invalid JSON\"}");
        return;
    }
    const char* id = doc["id"] | "";
    if (library_store_toggle_item_star(id)) {
        s_server.send(200, "application/json", "{\"status\":\"ok\"}");
    } else {
        s_server.send(404, "application/json", "{\"error\":\"Card not found\"}");
    }
}

void handle_preview_item() {
    if (!require_allowed_host()) return;
    if (!s_server.hasArg("plain")) {
        s_server.send(400, "application/json", "{\"error\":\"Missing body\"}");
        return;
    }
    JsonDocument doc;
    if (deserializeJson(doc, s_server.arg("plain"))) {
        s_server.send(400, "application/json", "{\"error\":\"Invalid JSON\"}");
        return;
    }
    const char* id = doc["id"] | "";
    if (strlen(id) > 0) {
        cycle_engine_preview_item(id);
        s_server.send(200, "application/json", "{\"status\":\"ok\"}");
    } else {
        s_server.send(400, "application/json", "{\"error\":\"Missing id\"}");
    }
}

// One bounded buffer for the item list and backups. The web task is the only
// writer. No second full copy of the response is built in internal memory.
class ChunkedPrint final : public Print {
public:
    size_t write(uint8_t value) override { return write(&value, 1); }
    size_t write(const uint8_t* data, size_t size) override {
        size_t sent = 0;
        while (sent < size) {
            const size_t space = sizeof(buffer_) - used_;
            const size_t n = size - sent < space ? size - sent : space;
            memcpy(buffer_ + used_, data + sent, n);
            used_ += n;
            sent += n;
            if (used_ == sizeof(buffer_)) finish();
        }
        return sent;
    }
    void finish() {
        if (used_) s_server.sendContent(buffer_, used_);
        used_ = 0;
    }
private:
    char buffer_[1024];
    size_t used_ = 0;
};

void handle_get_items() {
    if (!require_allowed_host()) return;
    uint16_t offset = s_server.hasArg("offset") ? s_server.arg("offset").toInt() : 0;
    uint16_t limit = s_server.hasArg("limit") ? s_server.arg("limit").toInt() : 500;
    if (limit > 500) limit = 500;

    Section* sec = nullptr;
    if (s_server.hasArg("section_id") && s_server.arg("section_id").length() > 0) {
        Library& lib = library_store_get_library();
        String req_sec = s_server.arg("section_id");
        for (size_t s = 0; s < lib.section_count; ++s) {
            if (req_sec.equals(lib.sections[s].id)) {
                sec = &lib.sections[s];
                break;
            }
        }
    }
    if (!sec) {
        sec = library_store_get_active_section();
    }
    if (!sec) {
        s_server.send(200, "application/json", "{\"items\":[],\"total\":0}");
        return;
    }

    JsonDocument doc(card_json_allocator());
    doc["total"] = sec->item_count;
    doc["used_bytes"] = library_store_get_used_bytes();
    doc["free_bytes"] = library_store_get_free_bytes();
    doc["section_id"] = sec->id;
    doc["section_name"] = sec->name;

    JsonArray items_arr = doc["items"].to<JsonArray>();
    for (size_t i = offset; i < sec->item_count && i < offset + limit; ++i) {
        JsonObject obj = items_arr.add<JsonObject>();
        obj["id"] = sec->items[i].id;
        obj["top"] = sec->items[i].top;
        obj["bottom"] = sec->items[i].bottom;
        obj["enabled"] = sec->items[i].enabled;
        obj["starred"] = sec->items[i].starred;
        obj["difficulty"] = sec->items[i].difficulty;
        obj["order"] = sec->items[i].order;
    }

    if (doc.overflowed()) {
        s_server.send(503, "application/json", R"({"error":"Not enough memory for this page"})");
        return;
    }
    s_server.setContentLength(measureJson(doc));
    s_server.send(200, "application/json", "");
    ChunkedPrint out;
    serializeJson(doc, out);
    out.finish();

}

void handle_add_item() {
    if (!require_allowed_host()) return;
    if (!s_server.hasArg("plain")) {
        s_server.send(400, "application/json", "{\"error\":\"Missing body\"}");
        return;
    }

    JsonDocument doc;
    if (deserializeJson(doc, s_server.arg("plain"))) {
        s_server.send(400, "application/json", "{\"error\":\"Invalid JSON\"}");
        return;
    }

    const char* top = doc["top"] | "";
    const char* bot = doc["bottom"] | "";
    bool enabled = doc["enabled"] | true;
    const char* sec_id = doc["section_id"] | "";

    if (strlen(top) == 0 && strlen(bot) == 0) {
        s_server.send(400, "application/json", "{\"error\":\"Empty content\"}");
        return;
    }

    if (library_store_add_item(sec_id, top, bot, enabled)) {
        cycle_engine_notify_library_changed();
        s_server.send(200, "application/json", "{\"status\":\"ok\"}");
    } else {
        s_server.send(409, "application/json", "{\"error\":\"Duplicate or full\"}");
    }
}

void handle_update_item() {
    if (!require_allowed_host()) return;
    if (!s_server.hasArg("plain")) {
        s_server.send(400, "application/json", "{\"error\":\"Missing body\"}");
        return;
    }

    JsonDocument doc;
    if (deserializeJson(doc, s_server.arg("plain"))) {
        s_server.send(400, "application/json", "{\"error\":\"Invalid JSON\"}");
        return;
    }

    const char* id = doc["id"] | "";
    const char* top = doc["top"] | "";
    const char* bot = doc["bottom"] | "";
    bool enabled = doc["enabled"] | true;
    bool starred = doc["starred"] | false;
    uint8_t diff = doc["difficulty"] | 0;

    if (library_store_update_item_full(id, top, bot, enabled, starred, diff)) {
        const bool preview = doc["preview"] | false;
        if (preview && enabled) cycle_engine_preview_item(id);
        else cycle_engine_notify_library_changed();
        s_server.send(200, "application/json", "{\"status\":\"ok\"}");
    } else {
        s_server.send(404, "application/json", "{\"error\":\"Not found\"}");
    }
}

void handle_set_items_enabled() {
    if (!require_allowed_host()) return;
    if (!s_server.hasArg("plain")) {
        s_server.send(400, "application/json", "{\"error\":\"Missing body\"}");
        return;
    }

    JsonDocument doc;
    if (deserializeJson(doc, s_server.arg("plain")) ||
        !doc["ids"].is<JsonArray>() || !doc["enabled"].is<bool>()) {
        s_server.send(400, "application/json", "{\"error\":\"Invalid bulk update\"}");
        return;
    }

    const char* ids[MAX_ITEMS] = {};
    size_t count = 0;
    for (const char* id : doc["ids"].as<JsonArrayConst>()) {
        if (id && id[0] != '\0' && count < MAX_ITEMS) ids[count++] = id;
    }
    if (count == 0) {
        s_server.send(400, "application/json", "{\"error\":\"No card ids\"}");
        return;
    }

    if (!library_store_set_items_enabled(
            ids, count, doc["enabled"].as<bool>())) {
        s_server.send(500, "application/json",
                      "{\"error\":\"Bulk update was not persisted\"}");
        return;
    }
    cycle_engine_notify_library_changed();
    s_server.send(200, "application/json", "{\"status\":\"ok\"}");
}

void handle_delete_item() {
    if (!require_allowed_host()) return;
    if (!s_server.hasArg("plain")) {
        s_server.send(400, "application/json", "{\"error\":\"Missing body\"}");
        return;
    }

    JsonDocument doc;
    if (deserializeJson(doc, s_server.arg("plain"))) {
        s_server.send(400, "application/json", "{\"error\":\"Invalid JSON\"}");
        return;
    }

    JsonArrayConst ids_arr = doc["ids"].as<JsonArrayConst>();
    const char* ids[MAX_ITEMS];
    size_t count = 0;
    for (const char* id : ids_arr) {
        if (count < MAX_ITEMS) ids[count++] = id;
    }

    if (library_store_delete_items(ids, count)) {
        cycle_engine_notify_library_changed();
        s_server.send(200, "application/json", "{\"status\":\"ok\"}");
    } else {
        s_server.send(500, "application/json", "{\"error\":\"Delete failed\"}");
    }
}

void handle_get_settings() {
    if (!require_allowed_host()) return;
    OrderMode order = ORDER_SEQUENTIAL;
    RevealMode reveal = REVEAL_ALWAYS;
    DwellMode dwell = DWELL_AUTO;
    uint16_t fixed_dwell_s = 10;
    StudyMode study = STUDY_ALL;
    if (!library_store_get_active_section_settings(
            &order, &reveal, &dwell, &fixed_dwell_s, &study)) {
        s_server.send(500, "application/json", "{\"error\":\"No active section\"}");
        return;
    }

    JsonDocument doc;
    doc["order"] = order == ORDER_SHUFFLE ? "shuffle" : "sequential";
    doc["reveal"] = reveal == REVEAL_TAP ? "tap" : "always";
    doc["dwell"] = dwell == DWELL_AUTO ? "auto" : "fixed";
    doc["dwell_s"] = fixed_dwell_s;
    doc["study_mode"] = study == STUDY_STARRED_ONLY
        ? "starred" : (study == STUDY_WEIGHTED_SRS ? "weighted" : "all");

    String resp;
    serializeJson(doc, resp);
    s_server.send(200, "application/json", resp);
}

void handle_post_settings() {
    if (!require_allowed_host()) return;
    if (!s_server.hasArg("plain")) {
        s_server.send(400, "application/json", "{\"error\":\"Missing body\"}");
        return;
    }

    JsonDocument doc;
    if (deserializeJson(doc, s_server.arg("plain"))) {
        s_server.send(400, "application/json", "{\"error\":\"Invalid JSON\"}");
        return;
    }

    const char* order_text = doc["order"] | "";
    const char* reveal_text = doc["reveal"] | "";
    const char* dwell_text = doc["dwell"] | "";
    const char* study_text = doc["study_mode"] | "";
    const bool valid =
        (strcmp(order_text, "sequential") == 0 ||
         strcmp(order_text, "shuffle") == 0) &&
        (strcmp(reveal_text, "always") == 0 ||
         strcmp(reveal_text, "tap") == 0) &&
        (strcmp(dwell_text, "auto") == 0 ||
         strcmp(dwell_text, "fixed") == 0) &&
        (strcmp(study_text, "all") == 0 ||
         strcmp(study_text, "starred") == 0 ||
         strcmp(study_text, "weighted") == 0);
    if (!valid) {
        s_server.send(400, "application/json",
                      "{\"error\":\"Invalid deck settings\"}");
        return;
    }

    const OrderMode order = strcmp(order_text, "shuffle") == 0
        ? ORDER_SHUFFLE : ORDER_SEQUENTIAL;
    const RevealMode reveal = strcmp(reveal_text, "tap") == 0
        ? REVEAL_TAP : REVEAL_ALWAYS;
    const DwellMode dwell = strcmp(dwell_text, "fixed") == 0
        ? DWELL_FIXED : DWELL_AUTO;
    StudyMode study = STUDY_ALL;
    if (strcmp(study_text, "starred") == 0) study = STUDY_STARRED_ONLY;
    if (strcmp(study_text, "weighted") == 0) study = STUDY_WEIGHTED_SRS;

    if (!library_store_update_active_section_settings(order, reveal, dwell,
                                                       study)) {
        s_server.send(500, "application/json",
                      "{\"error\":\"Deck settings were not persisted\"}");
        return;
    }
    cycle_engine_notify_library_changed();
    s_server.send(200, "application/json", "{\"status\":\"ok\"}");
}

void rgb_hex(uint32_t rgb, char output[7]) {
    snprintf(output, 7, "%06lX",
             static_cast<unsigned long>(rgb & 0xFFFFFFU));
}

bool parse_rgb_hex(const char* text, uint32_t* output) {
    if (!text || !output || strlen(text) != 6) return false;
    uint32_t value = 0;
    for (size_t index = 0; index < 6; ++index) {
        const char ch = text[index];
        uint8_t digit = 0;
        if (ch >= '0' && ch <= '9') digit = static_cast<uint8_t>(ch - '0');
        else if (ch >= 'A' && ch <= 'F') digit = static_cast<uint8_t>(ch - 'A' + 10);
        else if (ch >= 'a' && ch <= 'f') digit = static_cast<uint8_t>(ch - 'a' + 10);
        else return false;
        value = (value << 4U) | digit;
    }
    *output = value;
    return true;
}

void handle_get_display_settings() {
    if (!require_allowed_host()) return;
    const DisplaySettings settings = settings_store_snapshot();
    JsonDocument doc;
    doc["brightness_percent"] =
        (static_cast<uint16_t>(settings.brightness) * 100U + 127U) / 255U;
    doc["accent"] = settings.accent_color_idx;
    char top_color[7] = {};
    char bottom_color[7] = {};
    rgb_hex(settings.top_text_rgb, top_color);
    rgb_hex(settings.bottom_text_rgb, bottom_color);
    doc["top_color"] = top_color;
    doc["bottom_color"] = bottom_color;
    doc["transition"] = settings.global_transition == TRANSITION_NONE
        ? "none" : (settings.global_transition == TRANSITION_SLIDE
            ? "slide" : "crossfade");
    doc["night_dim"] = settings.night_dim_enabled;
    doc["night_start"] = settings.night_start_hour;
    doc["night_end"] = settings.night_end_hour;
    doc["screen_off_4h"] = settings.screen_off_4h_idle;
    doc["hud_auto_hide"] = settings.hud_auto_hide;
    doc["screen_off_idle_hours"] = settings.screen_off_idle_hours;
    doc["timezone_configured"] = hande_time_zone_known();
    String response;
    serializeJson(doc, response);
    s_server.send(200, "application/json", response);
}

void handle_post_display_settings() {
    if (!require_allowed_host()) return;
    if (!s_server.hasArg("plain")) {
        s_server.send(400, "application/json", "{\"error\":\"Missing body\"}");
        return;
    }
    JsonDocument doc;
    if (deserializeJson(doc, s_server.arg("plain"))) {
        s_server.send(400, "application/json", "{\"error\":\"Invalid JSON\"}");
        return;
    }
    if (!doc["brightness_percent"].is<int>() ||
        !doc["top_color"].is<const char*>() ||
        !doc["bottom_color"].is<const char*>() ||
        !doc["transition"].is<const char*>() || !doc["night_dim"].is<bool>() ||
        !doc["night_start"].is<int>() || !doc["night_end"].is<int>() ||
        !doc["screen_off_4h"].is<bool>()) {
        s_server.send(400, "application/json",
                      "{\"error\":\"Missing or invalid display setting\"}");
        return;
    }

    const int brightness_percent = doc["brightness_percent"].as<int>();
    uint32_t top_color = 0;
    uint32_t bottom_color = 0;
    if (!parse_rgb_hex(doc["top_color"].as<const char*>(), &top_color) ||
        !parse_rgb_hex(doc["bottom_color"].as<const char*>(), &bottom_color)) {
        s_server.send(400, "application/json",
                      "{\"error\":\"Text colors must be 6-digit RGB hex\"}");
        return;
    }
    const int night_start = doc["night_start"].as<int>();
    const int night_end = doc["night_end"].as<int>();
    const int idle_hours = doc["screen_off_idle_hours"].is<int>()
        ? doc["screen_off_idle_hours"].as<int>()
        : display_settings_policy::kDefaultIdleScreenOffHours;
    const char* transition = doc["transition"].as<const char*>();
    if (brightness_percent < 10 || brightness_percent > 100 ||
        night_start < 0 || night_start > 23 || night_end < 0 ||
        night_end > 23 ||
        idle_hours < display_settings_policy::kMinimumIdleScreenOffHours ||
        idle_hours > display_settings_policy::kMaximumIdleScreenOffHours ||
        (strcmp(transition, "crossfade") != 0 &&
         strcmp(transition, "slide") != 0 &&
         strcmp(transition, "none") != 0)) {
        s_server.send(400, "application/json",
                      "{\"error\":\"Display setting out of range\"}");
        return;
    }

    DisplaySettings settings = settings_store_snapshot();
    uint16_t brightness =
        static_cast<uint16_t>((brightness_percent * 255 + 50) / 100);
    if (brightness < display_settings_policy::kMinimumBrightness) {
        brightness = display_settings_policy::kMinimumBrightness;
    }
    settings.brightness = static_cast<uint8_t>(brightness);
    settings.top_text_rgb = top_color;
    settings.bottom_text_rgb = bottom_color;
    settings.global_transition = strcmp(transition, "none") == 0
        ? TRANSITION_NONE : (strcmp(transition, "slide") == 0
            ? TRANSITION_SLIDE : TRANSITION_CROSSFADE);
    settings.night_dim_enabled = doc["night_dim"].as<bool>();
    settings.night_start_hour = static_cast<uint8_t>(night_start);
    settings.night_end_hour = static_cast<uint8_t>(night_end);
    if (doc["hud_auto_hide"].is<bool>()) {
        settings.hud_auto_hide = doc["hud_auto_hide"].as<bool>();
    }
    settings.screen_off_4h_idle = doc["screen_off_4h"].as<bool>();
    settings.screen_off_idle_hours = static_cast<uint8_t>(idle_hours);
    if (!settings_store_update(settings)) {
        s_server.send(500, "application/json",
                      "{\"error\":\"Display settings were not persisted\"}");
        return;
    }
    s_server.send(200, "application/json", "{\"status\":\"ok\"}");
}

void handle_system_time_sync() {
    if (!require_allowed_host()) return;
    if (!s_server.hasArg("plain")) {
        s_server.send(400, "application/json", "{\"error\":\"Missing body\"}");
        return;
    }
    JsonDocument doc;
    if (deserializeJson(doc, s_server.arg("plain")) || !doc["epoch"].is<uint32_t>()) {
        s_server.send(400, "application/json", "{\"error\":\"Invalid time\"}");
        return;
    }
    const uint32_t epoch = doc["epoch"].as<uint32_t>();
    if (epoch < 1700000000U) {
        s_server.send(400, "application/json", "{\"error\":\"Time out of range\"}");
        return;
    }
    // Browser supplies local time and time zone, even offline.
    const char* zone = doc["zone"].is<const char*>() ? doc["zone"].as<const char*>() : nullptr;
    hande_time_set_from_browser(static_cast<int64_t>(epoch), zone);
    s_server.send(200, "application/json", "{\"status\":\"ok\"}");
}

void handle_export() {
    // The export returns the user's entire library, so it gets the same
    // authority check as the mutating routes rather than being world-readable
    // to any page that can reach the device by IP.
    if (!require_allowed_host()) return;

    s_server.sendHeader("Content-Disposition",
                        "attachment; filename=memoframe_library.json");
    s_server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    s_server.send(200, "application/json", "");

    ChunkedPrint out;
    library_store_export_stream(out);
    out.finish();
    s_server.sendContent("");  // terminating zero-length chunk
}

void handle_import() {
    if (!require_allowed_host()) return;
    if (!s_server.hasArg("plain")) {
        s_server.send(400, "application/json", "{\"error\":\"Missing body\"}");
        return;
    }

    JsonDocument doc(card_json_allocator());
    if (deserializeJson(doc, s_server.arg("plain"))) {
        s_server.send(400, "application/json", "{\"error\":\"Invalid JSON\"}");
        return;
    }

    if (library_store_import_json(doc)) {
        cycle_engine_notify_library_changed();
        s_server.send(200, "application/json", "{\"status\":\"ok\"}");
    } else {
        s_server.send(500, "application/json", "{\"error\":\"Import failed\"}");
    }
}

void handle_system_status() {
    if (!require_allowed_host()) return;
    JsonDocument doc;
    doc["version"] = FIRMWARE_VERSION_STRING;
    doc["build"] = FIRMWARE_BUILD_NUMBER;
    doc["uptime_s"] = millis() / 1000;
    doc["wifi_connected"] = wifi_is_connected();
    doc["wifi_mode"] = wifi_web_mode() == WifiWebMode::HOTSPOT
        ? "hotspot" : (wifi_web_mode() == WifiWebMode::LAN ? "lan" : "off");
    char current_ip[20]{};
    wifi_copy_ip(current_ip, sizeof(current_ip));
    doc["ip"] = current_ip;
    doc["rssi"] = wifi_get_rssi();
    doc["total_items"] = library_store_get_total_items();
    doc["orientation_available"] = orientation_is_available();
    doc["orientation_degrees"] = orientation_get_degrees();
    const BatteryStatus battery = battery_manager_snapshot();
    doc["battery_available"] = battery.available;
    doc["battery_present"] = battery.present;
    doc["battery_percent"] = battery.percent;
    doc["battery_charging"] = battery.charging;
    doc["external_power"] = battery.external_power;
    doc["rtc_available"] = hande_time_valid();

    String resp;
    serializeJson(doc, resp);
    s_server.send(200, "application/json", resp);
}

void handle_web_activity() {
    if (!require_allowed_host()) return;
    wifi_web_note_activity();
    s_server.send(204, "text/plain", "");
}

void handle_material_symbols_font() {
    s_server.sendHeader("Cache-Control", "public, max-age=31536000, immutable");
    s_server.send_P(200, "font/ttf",
                    reinterpret_cast<PGM_P>(kMaterialSymbolsFont),
                    kMaterialSymbolsFontSize);
}

void handle_coloris_css() {
    s_server.sendHeader("Cache-Control", "public, max-age=31536000, immutable");
    s_server.send_P(200, "text/css",
                    reinterpret_cast<PGM_P>(kColorisCss), kColorisCssSize);
}

void handle_coloris_js() {
    s_server.sendHeader("Cache-Control", "public, max-age=31536000, immutable");
    s_server.send_P(200, "application/javascript",
                    reinterpret_cast<PGM_P>(kColorisJs), kColorisJsSize);
}

void handle_network() {
    if (!require_allowed_host()) return;
    if (wifi_web_mode() != WifiWebMode::HOTSPOT || !s_server.hasArg("plain")) {
        s_server.send(403, "text/plain", "Use the device hotspot");
        return;
    }
    const String& body = s_server.arg("plain");
    JsonDocument doc;
    if (body.length() > 768 || deserializeJson(doc, body) ||
        !doc["name"].is<const char*>() || !doc["key"].is<const char*>() ||
        !doc["remove"].is<bool>() ||
        !wifi_edit_network(doc["name"].as<const char*>(), doc["key"].as<const char*>(),
                           doc["remove"].as<bool>())) {
        s_server.send(400, "text/plain", "Network not saved");
        return;
    }
    s_server.send(204, "text/plain", "");
}

void handle_factory_reset() {
    if (!require_allowed_host()) return;
    if (!factory_reset_begin()) {
        s_server.send(409, "application/json", "{\"error\":\"Reset already active\"}");
        return;
    }
    s_server.send(202, "application/json", "{\"status\":\"confirmation_requested\"}");
}

void server_task_fn(void*) {
    for (;;) {
        bool active = false;
        if (s_server_mutex &&
            xSemaphoreTake(s_server_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
            active = s_server_active;
            if (active) s_server.handleClient();
            xSemaphoreGive(s_server_mutex);
        }
        vTaskDelay(pdMS_TO_TICKS(active ? 5 : 100));
    }
}

} // namespace

bool web_server_init() {
    if (s_server_initialized) return true;
    if (!s_server_mutex) {
        s_server_mutex = xSemaphoreCreateMutex();
        if (!s_server_mutex) return false;
    }
    const char* collected_headers[] = {"Origin"};
    s_server.collectHeaders(collected_headers, 1);

    s_server.on("/", HTTP_GET, handle_root);
    s_server.on("/material-symbols.ttf", HTTP_GET,
                handle_material_symbols_font);
    s_server.on("/coloris.min.css", HTTP_GET, handle_coloris_css);
    s_server.on("/coloris.min.js", HTTP_GET, handle_coloris_js);
    s_server.on("/api/sections", HTTP_GET, handle_get_sections);
    s_server.on("/api/sections/create", HTTP_POST, handle_create_section);
    s_server.on("/api/sections/select", HTTP_POST, handle_select_section);
    s_server.on("/api/sections/rename", HTTP_POST, handle_rename_section);
    s_server.on("/api/sections/delete", HTTP_POST, handle_delete_section);
    s_server.on("/api/items", HTTP_GET, handle_get_items);
    s_server.on("/api/items/add", HTTP_POST, handle_add_item);
    s_server.on("/api/items/update", HTTP_POST, handle_update_item);
    s_server.on("/api/items/enabled", HTTP_POST, handle_set_items_enabled);
    s_server.on("/api/items/delete", HTTP_POST, handle_delete_item);
    s_server.on("/api/items/move", HTTP_POST, handle_move_items);
    s_server.on("/api/items/star", HTTP_POST, handle_toggle_star);
    s_server.on("/api/items/preview", HTTP_POST, handle_preview_item);
    s_server.on("/api/items/import/chunk", HTTP_POST, handle_import_chunk);
    s_server.on("/api/settings", HTTP_GET, handle_get_settings);
    s_server.on("/api/settings", HTTP_POST, handle_post_settings);
    s_server.on("/api/display-settings", HTTP_GET,
                handle_get_display_settings);
    s_server.on("/api/display-settings", HTTP_POST,
                handle_post_display_settings);
    s_server.on("/api/system/time", HTTP_POST, handle_system_time_sync);
    s_server.on("/api/web/activity", HTTP_POST, handle_web_activity);
    s_server.on("/api/export", HTTP_GET, handle_export);
    s_server.on("/api/import", HTTP_POST, handle_import);
    s_server.on("/api/system/status", HTTP_GET, handle_system_status);
    s_server.on("/api/network", HTTP_POST, handle_network);
    s_server.on("/api/system/reset", HTTP_POST, handle_factory_reset);

    s_server_initialized = true;
    return true;
}

bool web_server_start() {
    if (!s_server_initialized && !web_server_init()) return false;
    if (!s_server_mutex ||
        xSemaphoreTake(s_server_mutex, pdMS_TO_TICKS(500)) != pdTRUE) {
        return false;
    }
    if (!s_server_active) {
        snprintf(s_hostname, sizeof(s_hostname), "memoframe-%04x", unsigned(esp_random() & 0xffffu));
        if (MDNS.begin(s_hostname)) {
            MDNS.addService("http", "tcp", 80);
            Serial.printf("[WEB] mDNS started: http://%s.local\n", s_hostname);
        }
        s_server.begin();
        s_server_active = true;
        Serial.println("[WEB] HTTP server started on port 80");
    }
    xSemaphoreGive(s_server_mutex);
    return true;
}

void web_server_stop() {
    if (!s_server_mutex ||
        xSemaphoreTake(s_server_mutex, portMAX_DELAY) != pdTRUE) {
        return;
    }
    if (s_server_active) {
        s_server.stop();
        MDNS.end();
        s_server_active = false;
        Serial.println("[WEB] HTTP server stopped");
    }
    xSemaphoreGive(s_server_mutex);
}

void web_server_start_task() {
    if (s_server_task != nullptr) return;
    xTaskCreatePinnedToCore(server_task_fn, "web_srv", 8192, nullptr, 2, &s_server_task, 0);
}
