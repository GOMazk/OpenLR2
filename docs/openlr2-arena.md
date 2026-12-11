# OpenLR2 Arena

Arena is OpenLR2 multiplayer: share a chart and random seed, and watch live scores (graph / in-game pacemaker). Saving room results is planned for later.

Arena uses **LAN msgpack WebSocket** transport only. Two ways to play in the overlay (`Insert`):

| Mode | What you do |
|---|---|
| **Local** | One PC **Start server**, everyone connects to it (port **2222**). Room code optional. |
| **Remote (room code)** | Set `arena_host` in `openlr2-config.xml` (host, or a full `wss://…/arena-ws/` URL), then enter **Username** + **Room code** (A–Z / 0–9, 4–16 chars) → **Connect**. |

Room size (max players) is decided by the server, not by a fixed OpenLR2 cap.

## Getting started

### Local (Start server)

1. Host PC: `Insert` → **Username** + a **Room code** (your choice) → **Start server** → **Connect** (goes to `127.0.0.1`).
2. Other PCs on the same LAN / VPN: set `arena_host` to the host IP, enter **Username** and a **Room code** → **Connect**.

### Remote (room code)

1. In `openlr2-config.xml` `<network>`: `<arena_host>wss://your-host/arena-ws/</arena_host>`. Empty by default (set for remote; OpenLR2 ships with no hosted default). A bare host uses `ws://host:arena_port/`.
2. `Insert` → **Username** + **Room code** → **Connect**. Players with the same code share a room (created on first join).

If the connection drops mid-song, sync stops and a toast appears, but **you keep playing locally**. Use **Leave** to exit the lobby on purpose.

## Overlay

Persistent **skinnable** lobby / chat / score overlay (stays across Select / Play / Result). Skin path: Skinselect type **Arena** (`SKINTYPE_ARENA`) or `openlr2-config.xml` → `<skin><arena>…`. Sample: `LR2files/Theme/OpenLR2/Arena/openlr2-arena.lr2skin`. Keys / SFX: `LR2files/Config/arena.ini`.

| Action | Default |
|---|---|
| Open / close lobby | `Insert` |
| Score / graph window | `Page Up` |
| Send chat | **Send** or Enter |
| Item mode | Lobby Settings |
| Mute game input while lobby open | Settings — **ON** by default |
| Use ojama item | **Backspace** (while item mode is on) |
| Give host / Kick (host) | Select a player, then **Host** / **Kick** |

- Mute **ON** (default): while the lobby is open, play / select buttons (P1/P2 keys, pad, MIDI-mapped buttons), scratch, left / right / middle / X1 mouse buttons and the wheel are zeroed **after** the engine reads input; the same applies while the key-bind or item-settings modal is open (graph-only does not mute).
- Mute **OFF**: you can select charts / play with the lobby open. Typing in chat / room / LAN fields still captures the keyboard.
- Intentional delta vs the old ImGui overlay: ImGui swallowed raw `WM_KEYDOWN` / `WM_KEYUP` / `WM_CHAR`, so even non-player keys (e.g. Esc, Enter, F-keys) never reached the game. The skin overlay mutes at the engine input layer instead (zeroing the keyboard state table would make a held key re-fire as a new press when the lobby closes, and the overlay's own toggle keys read hardware state), so keys that are **not** bound to a play / select button may still reach scene code while the lobby is open. Middle mouse is muted here as it was by ImGui (the baseline cleared `mouse_buttonW`).
- **Graph**: with Settings → automatic graph (skin button 432) ON (default), the score graph opens when a chart starts loading for Play while connected (not for skin-preview sample charts), and closes again on returning to Select or the menu. Toggle it manually with `Page Up`.
- **Chat toast**: when the lobby is hidden, a new chat line from a player pops a toast (title = player name, body = message); `[#]` / `[!]` system lines pop a single-line toast.
- Overlay text fields do **not** support IME composition (Latin / UTF-8 display still work).
- The Arena skin **is** the product UI (lobby, settings, graph, item HUD and modals are all skin objects; ops 410-453 always fire). The old built-in DxLib windows are gone and `builtinChrome` / window positions in `arena.ini` are ignored. If the skin fails to load you get a toast and a minimal Connect / Leave panel only — fix the skin path (Skinselect **Arena** or `<skin><arena>`) to get everything back.
- **Choosing the Arena skin**: with no `<skin><arena>` set, the sample skin above is loaded automatically (no Skinselect needed). To pick another one in-game, your **Skinselect scene skin** needs a button with `op1 = 403` (`#SRC_BUTTON,…,403,…`, switches the Skinselect list to the Arena type; see `new_command(skin).md`); the stock LR2 Skinselect skin has no such button and is not shipped with OpenLR2, so with it use the config path (`<skin><arena>` in `openlr2-config.xml`, or edit and reload).

## Play flow

1. The **host** picks the chart first; everyone gets the hash and random seed.
2. Everyone must have that chart locally (same MD5 in `song.db`). Missing chart → notify in lobby; that player cannot ready.
3. After loading, the game waits until everyone is ready, then starts together.
4. During play, peer scores update on the graph / pacemaker (about 10 times per second).
5. After the song:
   - Room results are not saved yet (planned for later); peers see final scores only.

Skin-preview charts under `LR2files/Config/sample_*` are not sent as room charts.

## Ojama (item) mode

Host turns it on (Settings / `F4`) before / with chart select. Combo builds an item (stronger at 2× / 3× threshold); **Backspace** throws it at peers (~8s effects). Host can tune weights / threshold in **Item settings** (synced to others).

## Pacemaker

The in-game pacemaker targets the **highest opponent EX** in the room. The score window lists everyone.

## Notes

- Transport is WebSocket (`ws://` / `wss://`), not peer-to-peer. With a remote relay other players do not see your IP through OpenLR2.
- Local server listens on **2222** by default (`arena_port`).
- First Connect right after opening the overlay may hitch briefly.
- Live sync is scores / graph / pacemaker only (no live opponent note lanes).
