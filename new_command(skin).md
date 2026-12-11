# New Command(.lr2skin)
Legacy LR2 command doccumentation.

[English](https://lr2skinhelp.vercel.app/) [日本語](https://right-stick.sub.jp/lr2skinhelp.html)
## `#INFORMATION`
`#INFORMATION` now can declare it's own size.

```
//before
#INFORMATION,{type},{title},{maker},{thumbnail},
//after
#INFORMATION,{type},{title},{maker},{thumbnail},{width},{height}
```

## `#RESOLUTION` (From Beatoraja)
* 251126

```csv
#RESOLUTION,0 //SD 480p
#RESOLUTION,1 //HD 720p
#RESOLUTION,2 //FULLHD 1080p
#RESOLUTION,3 //ULTRAHD 2160p
```

## `#SRC_IMAGE`
### gr:`106`
Used in SkinSelect

## dst_option
### `626`

Imported score displayed

### `270` (OpenLR2 lift)
* 260807

Also active while Start/Select is held and lift is on (same timing as Sudden+ value display). Shows the lift value HUD when lift is enabled.

### `274`
* 260817

is 1P lanecover enabled

### `275`
* 260817

is 2P lanecover enabled

## bargraph_type
### `48` (from LR2 with Fast/Slow)
* 260624

1P Slow count %
### `49` (from LR2 with Fast/Slow)
* 260624

1P Fast count %
### `58` (from LR2 with Fast/Slow)
* 260624

2P Slow count %
### `59` (from LR2 with Fast/Slow)
* 260624

2P Fast count %

## num
### `201` (from LR2 with Fast/Slow)
1P hit offset (ms)

### `210` (from LR2 with Fast/Slow)
1P FAST/SLOW

### `211` (from LR2 with Fast/Slow)
2P FAST/SLOW

### `212` (from LR2 with Fast/Slow)
Fast count

### `213` (from LR2 with Fast/Slow)
2P hit offset (ms)

### `214` (from LR2 with Fast/Slow)
Slow count

### `216` (from LR2 with Fast/Slow)
Combo Breaks

### `217` (from LR2 with Fast/Slow)
Remaining notes

### `218` (from LR2 with Fast/Slow)
Running notes

### `295` (from LR2OOL)
* 251128

1P random pattern

### `301` (from LR2HelperG and LR2 with Fast/Slow)
* REPLACEME after 2026-11-15

.bms #TOTAL

### `418` (from LR2OOL)
* 251128

2P random pattern

### `421` (OpenLR2 lift)
* 260807

1P lift value (0–100). Drawn only when lift is on.

### `422` (OpenLR2 lift)
* 260807

2P lift value (0–100). Drawn only when lift is on.

## slider_type
### `27` (OpenLR2 lift)
* 260807

1P lift cover / range. `op2` is lane height used for note offset. Active only when lift is on.

### `28` (OpenLR2 lift)
* 260807

2P lift cover / range. `op2` is lane height used for note offset. Active only when lift is on.

## button_type
### `55` (div:`5`)
* 251128
Main BPM

### `400` (div:`3`)
* 260710
scaling filter

### `401` (div:`2`)
* 260710
stretch

### `331` (div:`2`)
* 260807

Lift ON/OFF (song select). Same 0/1 pattern as Sudden+ shutter (`46`).


## text_st
### type:`74`, div:`5`
* 251128
Main BPM

### type:`300`, div:`3`
* 260710
scaling filter

### type:`301`, div:`2`
* 260710
stretch

### type:`302`
* 260807

Lift ON/OFF label text (song select).

## Arena overlay (`SKINTYPE_ARENA` = 21)

Persistent overlay skin (not a scene). Config: `openlr2-config.xml` `<skin><arena>`. Sample: `LR2files/Theme/OpenLR2/Arena/openlr2-arena.lr2skin`.

### `#INFORMATION` type
`21` — Arena overlay.

Bound every frame by `arena_overlay::BindArenaSkinState`. TEXT / NUMBER / dst_option slots below are the **only** values the Arena skin sees; the Select scene keeps its own TEXT slots (`300`/`301`/`302` are Select filter / stretch / lift labels — the Arena overlay no longer writes them).

### dst_option flags (`#DST_*` op1..op3, negate with `-id`)
IDs `1000..1039` (`831..899` untouched; `800..830` are Po4select / resource flags). `1028..1039` reserved.

| ID | Name | 1 when |
|----|------|--------|
| 1000 | `A_LOBBY` | Menu window open, not collapsed, no item edit modal, tab = Lobby |
| 1001 | `A_GRAPH` | Graph window open |
| 1002 | `A_HUD` | Item HUD visible (graph open + connected + item mode) |
| 1003 | `A_SETTINGS` | Menu window open, not collapsed, no item edit modal, tab = Settings |
| 1004 | `A_ITEMEDIT` | Item-settings modal open |
| 1005 | `A_CONNECTED` | Arena session connected |
| 1006 | `A_DISCONNECTED` | not connected |
| 1007 | `A_TRANSPORT_IR` | **Retired**: always off (Arena is LAN wire only) |
| 1008 | `A_TRANSPORT_LAN` | **Retired**: always off (do not gate skin objects on it) |
| 1009 | `A_SELF_HOST` | local player is the room host |
| 1010 | `A_LEAVE_BLOCKED` | Leave suppressed by join grace |
| 1011 | `A_MENU` | Menu window open (any tab, collapsed or not) — use it for the window title row |
| 1012 | `A_COLLAPSED` | Menu window open and collapsed (BUTTON 439; persisted as arena.ini `menuCollapsed`) |
| 1013 | `A_LOBBY_CHAT` | `A_LOBBY` and Lobby sub-tab = Chat (BUTTON 420) |
| 1014 | `A_LOBBY_ROOMSET` | `A_LOBBY` and Lobby sub-tab = Room settings (BUTTON 421) |
| 1015 | `A_MUTE` | "Disable game inputs when overlay is shown" on |
| 1016 | `A_AUTOGRAPH` | "Hide/show graph automatically" on |
| 1017 | `A_RANDOMFLIP` | Random flip on |
| 1018 | `A_ITEMMODE` | Local host item / ojama mode flag on (sent with chart select) |
| 1019 | `A_LAN_SERVER` | LAN server running |
| 1020 | `A_LEAVE_CONFIRM` | Leave armed: the next BUTTON 411 within 3 s leaves |
| 1021 | `A_HELD_ITEM` | An item is held (HUD) |
| 1022 / 1023 / 1024 | `A_HELD_LV1/2/3` | Held item level 1 / 2 / 3 |
| 1025 | `A_BIND_WAIT` | Key-bind capture active (BUTTON 435) |
| 1026 | `A_CAN_JOIN` | **Retired**: always off |
| 1027 | `A_CAN_CONNECT` | Disconnected, username typed and (local server running or room code typed) (BUTTON 414 would act) |

While the item edit modal is open (`1004`), `1000` / `1003` / `1013` / `1014` are 0 so the modal can reuse the Menu rect (the sample skin does).

Note: `#IF` conditions only address `0..999`, so these ids work in `#DST_*` options, not in `#IF`.

### TEXT slots (`#SRC_TEXT` st, `txtStruct.objectStr[500..799]`)
| Slot | Meaning |
|------|---------|
| 500 | Title (`OpenLR2 Arena`) |
| 501 | (unused) Room summary retired — use IMAGE `Room`/`-`/`players` + TEXT `506` + NUMBER `500` |
| 502 | Room chart title |
| 503 | Room chart artist |
| 504 | Room chart path (relative; empty if not found locally) |
| 505 | Selected peer name (host list selection) |
| 506 | Room ID (empty when disconnected) |
| 507 | (unused) former transport label; always empty |
| 510–529 | Player list rows (`*` host, `[R]` ready on current chart) |
| 530–541 | Chat log lines (last 12; `542–559` reserved) |
| 560–567 | Item SFX row names, visible row `r` = `ListSfx()[r + scroll]` (4 SFX today). Bound every frame |
| 568–575 | Item SFX row path (custom path or `(Default)`), same rows |
| 576 | Static caption `SFX volume` (Settings; NUMBER `505` + BUTTON `454`/`455`) |
| 577–579 | Reserved |
| 580 | Static caption `Give host` (BUTTON 422) |
| 581 | Static caption `Kick` (BUTTON 423) |
| 582 | Static caption `Send` (BUTTON 417) |
| 583 | Static caption `Score` (BUTTON 428) |
| 584 | Static caption `BP` (BUTTON 429) |
| 585 | Static caption `MAX COMBO` (BUTTON 430) |
| 586 | Static caption `Pick` (BUTTON 436) |
| 587 | Static caption `Play` (BUTTON 437) |
| 588 | Static caption `Reset all SFXs` (BUTTON 438) |
| 589 | Leave caption: `Leave`, `Confirm?` (armed, `1020`) or `Leave (wait)` (join grace, `1010`) |
| 600–615 | Item edit row names (`<icon> <name>`), visible row `r` = item `r + scroll`; empty while the modal is closed |
| 616–679 | Item edit values, slot `616 + r*4 + field` (field 0..2 = Lv1..Lv3 as `N%` or the Acceleration mode `None/Accel/Decel/Random`, 3 = weight) |
| 680 | Item edit threshold (`N%`) |
| 681 | HUD held item label (`Empty` when nothing is held) |
| 682–685 | HUD "Current effects" lines (`<icon> (mm:ss)`) |
| 686–689 | Key binding rows `Label: Key`, visible row `r` = binding `r + scroll` (3 bindings today) |
| 690–693 | Room chart path **wrapped** to the width / font of the first `#SRC_TEXT` with st `690` (DST w - 4 px); one line per slot, max 4 |
| 694 | Bind capture title `Binding key for: <label>` (empty when not capturing) |
| 695 | Bind capture status `Press any button...` / `<key> is already bound, please select another key` |
| 696 | `Item mode from room: on/off` |
| 697 | LAN server status `Listening on :2222` / `Server stopped` |
| 698 | (retired) lobby status; use IMAGE + opts `1005`/`1006` |
| 699 | Collapse caption `[-]` (expanded) / `[+]` (collapsed) |
| 700–729 | Static captions: 700 `Join room`, 701 `Username`, 702 `LAN` (retired), 703 `Connect`, 704 `Start server`, 705 `Stop server`, 706 `Lobby`, 707 `Settings`, 708 `Chat`, 709 `Room settings`, 710 `Item settings...`, 711 `Save`, 712 `Cancel`, 713 `Reset settings`, 714 `Disable game inputs when overlay is shown`, 715 `Hide/show graph automatically on scene transitions`, 716 `Enable random flip`, 717 `Enable item / ojama mode`, 718 `Bind`, 719 `X`, 720 `Use item`, 721 `-`, 722 `+`, 723 `Item`, 724–726 `Lv1`–`Lv3`, 727 `Wt`, 728 `Threshold`, 729 `Current effects` |

The `objectStr` array holds 800 entries; TEXT types 800–999 draw nothing (types ≥ 1000 keep their readme / song-title meaning).

### NUMBER slots (`#SRC_NUMBER` op1)
`-1` hides the number (not connected / no value).

| Slot | Meaning |
|------|---------|
| 500 | Player count (`-1` / hidden when disconnected) |
| 501 | Self EX score (`pgreat*2 + great`) |
| 502 | Self BP (`bad + poor`) |
| 503 | Self max combo |
| 509 | Item-edit threshold tmp (`-1` while modal closed) |
| 510–553 | Item-edit values: `510 + itemIndex*4 + field` (field 0..2 = Lv1..Lv3, 3 = weight; 11 items). Hidden (`-1`) while modal closed |
| 504 | Item threshold (%) |
| 505 | Item SFX volume (%) |
| 506 | Chart max EX (hidden until known) |
| 507 | Held item level 1..3 (hidden when nothing is held) |
| 508 | Item progress toward the next level, 0..100 % |
| 509 | Item edit threshold % (hidden while the modal is closed) |
| 510–599 | Reserved |

NUMBER ops `500..599` are Arena-only; scene ops use other ranges.

`#SRC_SLIDER` is drawn by the Arena skin at its authored position only (static, decorative): no Arena value source exists, so it never moves and is not mouse-bound. Use BARGRAPH (below) for live values.

### BARGRAPH types (`#SRC_BARGRAPH` type)
| Type | Value |
|------|-------|
| 500 | Item progress toward the next level (0..1; `combo / threshold - level`, ImGui-era formula). Tint it per level with `1021`–`1024` (sample: HSV((level + 3) / 7, 0.6, 0.6), level 3 stays at 5 / 7) |

Other types draw nothing in the Arena skin.

### BUTTON `op1`
Place ordinary `#SRC_BUTTON` / `#DST_BUTTON`; the DST rect is the click area, fired on the press edge (the last-declared visible button under the cursor wins). The optional **15th SRC field** (`op4`, after `op3`, default 0) is the row / index argument where noted.

```
#SRC_BUTTON,<n>,<gr>,<x>,<y>,<w>,<h>,<div_x>,<div_y>,<cycle>,<timer>,<op1>,<op2>,<op3>,<arg>
```

| op1 | Action (all are no-ops when the guard does not hold) |
|-----|--------|
| 403 | Skinselect → select Arena type (Skinselect scene). Add to a Skinselect skin as `#SRC_BUTTON,<n>,<gr>,<x>,<y>,<w>,<h>,1,2,0,0,403,0,0,0` + `#DST_BUTTON`. Stock LR2 Skinselect has no such button (not shipped): without it, set `<skin><arena>` in `openlr2-config.xml` (empty = sample skin). |
| 410 | Legacy alias of 414 (Connect with username + optional room id) |
| 411 | Leave: only while connected; **no-op during join grace** (`1010`); first press arms (`1020`, caption TEXT 589 = `Confirm?`), a second press within 3 s leaves |
| 412 / 413 | **Retired** (formerly IR / LAN transport toggle): no-op |
| 414 | Connect with the username buffer + optional room id buffer (disconnected, username typed = `1027`). Host comes from `openlr2-config.xml` `arena_host` (empty by default; bare host or full `ws://` / `wss://` URL) and `arena_port` (default 2222, bare host only). With a local server running it connects to `127.0.0.1`; otherwise `arena_host` and a room code (A-Z0-9, 4-16) are required |
| 415 / 416 | Start / stop the LAN server (`1019` = running) |
| 417 | Send chat (TEXTINPUT kind 3 buffer, then clear; connected + non-empty) |
| 418 / 419 | Menu tab Lobby / Settings |
| 420 / 421 | Lobby sub-tab Chat / Room settings (`1013` / `1014`) |
| 422 / 423 | Give host / Kick the selected peer (see "Host actions" below) |
| 424 | Open item settings (host only, `1009`) → `1004` |
| 425 / 426 / 427 | Item settings Save (rejects all-zero weights with a toast) / Cancel / Reset to defaults (edit copy only; Save applies) |
| 428 / 429 / 430 | Graph tab Score (EX) / BP / MAX COMBO (see "Graph" below) |
| 431 / 432 / 433 | Toggle mute game inputs / automatic graph / random flip (state `1015` / `1016` / `1017`, persisted to arena.ini) |
| 434 | Toggle item / ojama mode (host only; state `1018`) |
| 435 | Start key-bind capture for binding row `<arg>` (+ scroll; 0 Menu toggle, 1 Graph toggle, 2 Use item). While capturing (`1025`) the next key / pad / MIDI press is bound (duplicate → TEXT 695 warns), **any 435 press or Esc cancels** |
| 436 / 437 / 438 | Item SFX file pick (row `<arg>`) / preview (row `<arg>`) / reset all (see "Item SFX rows" below) |
| 439 | Collapse / expand the Menu window (`1012`, persisted as arena.ini `menuCollapsed`) |
| 440 / 441 | Close the Menu / Graph window |
| 442 | Use the held item (`1021`) |
| 450 / 451 | Item edit value − / +, `<arg>` = `row*4 + field` (row + scroll; field 0..2 = Lv1..Lv3, 3 = weight). Lv steps 5 within 0..100 %, weight steps 10 within 0..1000, **clamped (no wrap)**; Acceleration levels cycle None/Accel/Decel/Random both ways |
| 452 / 453 | Item edit threshold − / + 1 (1..100 %) |
| 454 / 455 | Item SFX volume − / + 5 % (0..100, NUMBER `505`, persisted to arena.ini) |
| 456–479 | Reserved |

**When they fire.** Inside the Arena overlay skin, ops `410`–`442` / `450`–`479` always fire: the skin is the product UI and the old DxLib built-in chrome is retired (no `builtinChrome` switch any more). Scene skins (e.g. Select) may also place these ops; they run through the same handler (`arena_overlay::DispatchButtonOp`) with the same guards.

**Modals.** While item settings is open (`1004`) only 425–427 and 450–453 act; while key-bind capture is active (`1025`) only 435 (cancel) acts. Hiding both overlay windows cancels the item edit.

**Row lists scroll inside their buttons (I4).** For 435 (binds), 436/437 (SFX) and 450/451 (item edit) the visible row count is `max(<arg>) + 1` (item edit: `max(<arg>) / 4 + 1`); the **wheel** over the union of those visible buttons scrolls the list by one row per notch, and the matching TEXT rows (686+, 560+/568+, 600+/616+) follow the scroll.

The Arena skin is the only product UI: lobby, graph, HUD, settings and both modals (item edit, key bind) are skin objects. The only non-skin drawing is toasts and, **if the skin fails to load** (missing / empty file), a thin fallback panel with username + room id + Connect and Leave; settings, graph and HUD are not available until a valid Arena skin loads. Skin objects are authored in absolute screen coordinates (the overlay windows are no longer draggable; `menuPos` / `graphPos` / `hudPos` in `arena.ini` are ignored).

### `#SRC_ARENA_TEXTINPUT` / `#DST_ARENA_TEXTINPUT` (Arena only)
An editable single-line text field bound to one of the overlay's input buffers. Not recognised by scene skins (they ignore it).

```
#SRC_ARENA_TEXTINPUT,<id>,<font>,<kind>,<align>,<pad>,<boxstyle>
#DST_ARENA_TEXTINPUT,<id>,<time>,<x>,<y>,<w>,<h>,<acc>,<a>,<r>,<g>,<b>,<blend>,<filter>,<angle>,<center>,<loop>,<timer>,<op1>,<op2>,<op3>
```

`#DST_ARENA_TEXTINPUT` uses the same fields as every other `#DST_*` (the rect `x,y,w,h` is both the box and the click area; `a,r,g,b` colour the text and box; `op1..op3` are dst_option conditions such as `1000`/`1006`/`1007`). The `#DST` line belongs to the most recent `#SRC_ARENA_TEXTINPUT`.

| SRC field | Meaning |
|-----------|---------|
| `id` | Free-form object number (not used for binding) |
| `font` | Index of a `#FONT` line (`-1` / out of range = DxLib default font) |
| `kind` | Which buffer the field edits (**locked**, 0–3, table below). Any other value is a load error and the object is skipped |
| `align` | Text alignment when it fits: `0` left, `1` centre, `2` right. Overflowing text is right-aligned so the caret end stays visible |
| `pad` | Inner horizontal padding in px (default `0`) |
| `boxstyle` | `0` = draw the default box (fill + border, highlighted when focused); `1` = no box (the skin draws its own backdrop with `#SRC_IMAGE`) |

| `kind` | Buffer | Typed characters | Enter (field focused) |
|--------|--------|------------------|------------------------|
| 0 | `arena::RoomIdInputBuf()` (room code; optional only with a local server) | ASCII letters/digits, upper-cased | Connect when the username is non-empty (empty room allowed only with a local server; otherwise 4–16 chars A-Z0-9) |
| 1 | `arena::LanHostInputBuf()` (unused; host is `arena_host` in config) | any UTF-8 except space | none (kept for compat; skins should not use it) |
| 2 | `arena::LanUserInputBuf()` (username) | any UTF-8 except space | Connect when the username is non-empty |
| 3 | overlay chat buffer | any UTF-8 (space allowed) | Send chat, clear field |

Behaviour:
* Click inside the DST rect to focus; click anywhere else (outside every skin field) clears focus if the focused field is skin-provided. Only the focused field receives characters. Opening the Lobby while disconnected focuses the username field.
* **Backspace deletes one UTF-8 codepoint**, never a single byte (multi-byte text such as Japanese never leaves a broken sequence). Typed multi-byte characters are assembled and validated; a codepoint that would not fit the buffer is dropped whole.
* A field is only drawn / clickable while its `#DST` options hold (e.g. `1000,1006,0` = Lobby, disconnected).
* A field of a given `kind` exists only if the skin places a TEXTINPUT for it (the fallback panel provides the username + room code fields).
* Connect / Leave are BUTTON 414 (410 legacy alias) / 411; Enter on kind 0 / 2 also Connects. Lobby label `Username` is TEXT slot `731`.
* Editing: click / Shift+click / drag place the caret and select; Left / Right / Home / End / Delete (Shift extends); Ctrl+A / C / X / V (Unicode clipboard; pasted line breaks become blanks and every character goes through the kind's filter). Long text scrolls to keep the caret visible.
* IME (kinds 1–3; the room id is ASCII and keeps the IME off): the composition is drawn inline at the caret with clause underlines, and the candidate list below the field. The Enter that confirms a conversion does not commit the field.
* Fonts: every Arena `#FONT` gets a JA (Meiryo / Yu Gothic / MS Gothic, first installed) then KO (Malgun Gothic) glyph fallback, so mixed JA/KO text renders with any `fontname`. Fields with font `-1` use the DxLib default font without fallback.

### `#SRC_ARENA_PLAYERLIST` / `#DST_ARENA_PLAYERLIST` (Arena only)
The lobby roster (`ArenaRoomState::players`): one row per peer, scrollable, selectable, resizable. Not recognised by scene skins.

```
#SRC_ARENA_PLAYERLIST,<id>,<font>,<rowH>,<align>,<pad>,<boxstyle>[,<gr>,<sx>,<sy>,<sw>,<sh>]
#DST_ARENA_PLAYERLIST,<id>,<time>,<x>,<y>,<w>,<h>,<acc>,<a>,<r>,<g>,<b>,<blend>,<filter>,<angle>,<center>,<loop>,<timer>,<op1>,<op2>,<op3>
```

| SRC field | Meaning |
|-----------|---------|
| `id` | Free-form object number (not used for binding) |
| `font` | Index of a `#FONT` line (`-1` / out of range = DxLib default font) |
| `rowH` | Row height in px. `0` = font height + 4 |
| `align` | Row text alignment when it fits: `0` left, `1` centre, `2` right |
| `pad` | Inner horizontal padding in px (default `0`) |
| `boxstyle` | `0` = default box (fill + border); `1` = no box (the skin draws its own backdrop) |
| `gr,sx,sy,sw,sh` | Optional host-badge crop from `#IMAGE` index `gr`. When set, host rows draw this IMAGE instead of a `* ` text prefix |

`#DST` is the same as every other `#DST_*`. The rect `x,y,w,h` is the list viewport: **max visible rows = `floor(h / rowH)`** (at least 1); extra peers scroll. `a,r,g,b` colour the text/box. `op1..op3` are dst_option conditions (typically `1000` Lobby + `1005` Connected). While disconnected the list is empty.

Row label: `[R] ` when the peer is ready on the room's current chart, then the username. Host: skin host IMAGE when `gr..sh` is set, else a `* ` text prefix.

Behaviour:
* **Wheel** over the list scrolls by one row per notch (clamped; a scrollbar thumb is drawn when rows overflow).
* **Click** a row to select it (highlighted). The selection is tracked by player id, so a roster change (someone leaves/joins) never moves it to another peer; it clears when the peer leaves or you disconnect. TEXT slot `505` carries the selected peer's name. Code API: `openlr2::arena_skin::SelectedPeerIndex()` (index into `players`, `-1` = none).
* **Resize**: drag the list's right edge (±4 px strip, a highlight bar shows when grabbed). The width is clamped to 48–1280 px, applies to every PLAYERLIST object, and is saved on release to `LR2files/Config/arena.ini` as `playerListW=<px>` (absent / `0` = use the DST `w`).
* Drawn in the same pass as TEXTINPUT, **above** the plain skin objects. Selection is shared with BUTTON 422 / 423 (Give host / Kick).
* Hit-testing follows the Menu panel drag offset like every other Arena skin object.

### `#SRC_ARENA_CHATLOG` / `#DST_ARENA_CHATLOG` (Arena only)
The room chat (`ArenaRoomState::chatLog`): word-wrapped, scrollable, pinned to the newest line. Not recognised by scene skins.

```
#SRC_ARENA_CHATLOG,<id>,<font>,<lineH>,<pad>,<boxstyle>
#DST_ARENA_CHATLOG,<id>,<time>,<x>,<y>,<w>,<h>,<acc>,<a>,<r>,<g>,<b>,<blend>,<filter>,<angle>,<center>,<loop>,<timer>,<op1>,<op2>,<op3>
```

| SRC field | Meaning |
|-----------|---------|
| `id` | Free-form object number (not used for binding) |
| `font` | Index of a `#FONT` line (`-1` / out of range = DxLib default font) |
| `lineH` | Line height in px. `0` = font height + 2 |
| `pad` | Inner horizontal padding in px (default `0`) |
| `boxstyle` | `0` = default box (fill + border); `1` = no box (the skin draws its own backdrop) |

`#DST` is the same as every other `#DST_*`. `x,y,w,h` is the viewport: **visible lines = `floor(h / lineH)`** (at least 1). `r,g,b` colour the text. `op1..op3` are dst_option conditions (typically `1000` Lobby + `1005` Connected). While disconnected the log is empty.

Behaviour:
* **Wrap width = `w - 2*pad - 6`** (6 px is always reserved for the scrollbar so text never reflows when it appears). Each chat entry is wrapped to that width using DxLib font metrics per codepoint: it breaks at the last blank that fits, otherwise inside the word at a codepoint boundary (CJK wraps anywhere). The blank at a break is dropped; continuation lines are not indented. Explicit CJK font fallback is Task 11 (I10): until then glyph widths are whatever the selected `#FONT` provides.
* **Wheel** over the log scrolls one wrapped line per notch (clamped; scrollbar thumb when it overflows).
* **Stick-to-bottom**: while the view is at the end it follows new messages. Scrolling up un-sticks (a new message then leaves the view where it is); scrolling back to the end, or sending a chat line yourself, sticks again.
* Scroll / stick state is shared by every CHATLOG object. The wrap result is cached and recomputed only when the log, width or font changes.
* Drawn in the same pass as TEXTINPUT / PLAYERLIST, **above** the plain skin objects.
* Pair it with `#SRC_ARENA_TEXTINPUT` **kind 3** (Enter sends) and a Send button, see the sample skin: input at the bottom, `#SRC_BUTTON` `op1` = **417** with caption TEXT `582`.

**BUTTON 417 (Send)** and Enter in the kind-3 field both send. It is a no-op when disconnected or the chat buffer is empty.

### `#SRC_ARENA_GRAPH` / `#DST_ARENA_GRAPH` (Arena only)
The peer score graph and its numbers (the former ImGui/ImPlot Graph window). One command, three **parts**: use one object per part, each with its own `#DST`. Not recognised by scene skins.

```
#SRC_ARENA_GRAPH,<id>,<font>,<part>,<rowH>,<pad>,<colW>,<minW>,<boxstyle>
#DST_ARENA_GRAPH,<id>,<time>,<x>,<y>,<w>,<h>,<acc>,<a>,<r>,<g>,<b>,<blend>,<filter>,<angle>,<center>,<loop>,<timer>,<op1>,<op2>,<op3>
```

| SRC field | Meaning |
|-----------|---------|
| `id` | Free-form object number (not used for binding) |
| `font` | Index of a `#FONT` line (`-1` / out of range = DxLib default font) |
| `part` | `0` = **Bars** (plot), `1` = **Details** (table), `2` = **Footer** (Option/Gauge chips for the local player / host). Other values load as `0` |
| `rowH` | Details only: row height in px (header row uses the same). `0` = font height + 4 |
| `pad` | Inner horizontal padding in px (default `0`) |
| `colW` | Bars only: per-player column width for the width policy below. `0` = fixed width (`#DST` `w`) |
| `minW` | Bars only: base width for the width policy (ignored when `colW` = 0) |
| `boxstyle` | `0` = default box (fill + border; Bars / Details only); `1` = no box (the skin draws its own backdrop) |

`#DST` is the same as every other `#DST_*`. `r,g,b` colour **player nicknames only** (`#FONT` / `#LR2FONT` via `font`), `a` is the alpha. Numbers, headers, rank guides and Option/Gauge chips are drawn from **`graph.png` chrome** (`atlas_map.json` / `arena_graph_atlas.h`: `digits_y`, `digits_w`, `hdr_row`, `rank_*`, `lbl_*`, `opt_*`, `gauge_*`). `op1..op3` are dst_option conditions (typically `1001` Graph layer). The active tab (Score / BP / MAX COMBO) is **shared** by all parts.

**Bars** — one bar per peer, ordered descending by the active tab (ties by player id): Score = EX (`pgreat*2 + great`), BP = `bad + poor`, MAX COMBO = max combo. Bar scale: Score fills at the chart max EX (hidden-until-known falls back to `ChartMaxEx`), BP at the highest BP in the room, MAX COMBO at `max(chartMaxEx / 2, highest combo)`. The Score tab also draws the **A / AA / AAA** guide lines at 66.6 % / 77.7 % / 88.8 % of the chart max EX on the same scale as the bars (rank labels = chrome images). Each bar has its value above it (`digits_y`) and the player name below (font); bar width = `clamp((width - 20) / players, 18, 48)` with an 8 px gap and 16 px lead. While disconnected the empty hint is a skin **IMAGE** (not GRAPH text).

**Width policy (I5)**: with `colW > 0` the plot width is `minW + players * colW`, clamped to the room left on screen (`skinSizeX - x`) and at least 1 px; the box and the bars use that width, `#DST` `w` is ignored. With `colW = 0` the width is `#DST` `w` (also screen-clamped). Pick `minW` / `colW` so the largest expected lobby still fits inside your panel image.

**Details** — header strip (`hdr_row`) plus one row per peer in the same order. Column starts scale from the old table's 0/120/170/240/280/320/360/400 px on a 480 px design width to the inner width. Numeric cells use `digits_w` (`0-9.%/`); only the Player column uses font. **Scroll (I15)**: visible rows = `floor((h - rowH) / rowH)` (at least 1); when there are more peers the **wheel** over the table scrolls one row per notch (clamped, a scrollbar thumb appears; the header stays fixed). Scroll state is shared by every Details object.

**Footer** — Option/Gauge chrome chips for self (else host), vertically centred. NONRAN hides the Option chip; Gauge always shows (GROOVE…).

Tabs: place `#SRC_BUTTON` / `#DST_BUTTON` with `op1` = **428** (Score), **429** (BP) or **430** (MAX COMBO); close the Graph window with **441**.

Behaviour:
* Drawn in the same pass as TEXTINPUT / PLAYERLIST / CHATLOG, **above** the plain skin objects; the panel frame, title, close button and tabs are ordinary skin IMAGE / BUTTON objects.
* Hit-testing / drawing follow the Menu panel drag offset like every other Arena skin object.

### Host actions: BUTTON `422` / `423`
They act on the PLAYERLIST selection (host only).

| op1 | Action |
|-----|--------|
| 422 | Give host to the selected peer (`ArenaBackend::SetHost`) |
| 423 | Kick the selected peer (`ArenaBackend::KickUser`) |

Both are **no-ops** unless: connected, you are the room host (`A_SELF_HOST`, id `1009`), a peer is selected and that peer is not you. Show them only while `1009` holds (as in the sample skin) so players never see dead buttons. Captions: TEXT `580` = `Give host`, `581` = `Kick`. Note: `421`/`422` also exist as *Select-scene* NUMBER ids for lift; that is a separate id space from BUTTON `op1`, so there is no collision.

### Item SFX rows: BUTTON `436` / `437` / `438`
Item SFX settings (Settings tab).

```
#SRC_BUTTON,<n>,<gr>,<x>,<y>,<w>,<h>,<div_x>,<div_y>,<cycle>,<timer>,<op1>,<op2>,<op3>,<row>
```

| op1 | Action |
|-----|--------|
| 436 | Open the audio file dialog (`PickAudioFile`) for row `<row>`, then `SetSfxCustomPath` + persist to arena.ini + success toast |
| 437 | Preview (`PlaySfx`) the sound of row `<row>` |
| 438 | Reset all custom SFX to the defaults (clears arena.ini paths + toast); `<row>` ignored |

`<row>` is the **15th SRC field** (`op4`, right after `op3`; default 0) = visible row; the SFX index is `row + scroll` into the item SFX list (`item_get`, `item_upgrade`, `item_received`, `item_send` = 0..3; the wheel over the 436/437 buttons scrolls when the list is longer than the rows you placed). An out-of-range row is a no-op. Show the row texts with TEXT `560 + row` (name) and `568 + row` (path / `(Default)`); they are refreshed every frame. The current volume is NUMBER `505`. Captions: TEXT `586` Pick, `587` Play, `588` Reset all SFXs. The sample skin (`openlr2-arena.lr2skin`) ships a Settings panel (dst_option `1003`) with 4 rows + Reset.
