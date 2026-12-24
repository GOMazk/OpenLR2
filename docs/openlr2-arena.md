# OpenLR2 Arena (LAN MVP)

English | [한국어](openlr2-arena.ko.md) | [简体中文](openlr2-arena.zh-Hans.md) | [日本語](openlr2-arena.ja.md)

LAN multiplayer client compatible with [LR2ArenaEx](https://github.com/SayakaIsBaka/LR2ArenaEx) wire protocol. OpenLR2 does **not** embed a server — run LR2ArenaEx (or its standalone server) and point the client at it.

Overlay skin / graph / items / room-code UI are **not** in this MVP branch (`feat/arena`). They live on `feat/arena_overlay`.

## Setup

1. Start **LR2ArenaEx** (or standalone) so it listens on port `2222` (default).
2. In `LR2files/Config/openlr2-config.xml`:

```xml
<network>
	<arena_host>127.0.0.1</arena_host>
	<arena_port>2222</arena_port>
	<arena_username>Player</arena_username>
</network>
```

Use the host PC’s LAN IP for other machines. Full `ws://` / `wss://` URL bases are also accepted for `arena_host` (then `arena_port` is ignored).

## Tester controls

| Key | Action |
| --- | --- |
| **Insert** | Connect if offline / Leave if connected |

Username comes from `arena_username`. There is **no room-code input** in MVP — everyone joins the default ArenaEx lobby.

Connection messages appear in the upper-left corner. Notifications are hidden during the play scene, including the ready wait. Their timers resume when you leave the scene.

## Match flow

1. All players press **Insert** to connect.
2. **Host** (first connected peer) selects a chart and plays as usual.
3. Guests get a song-select search for the host chart hash when they have the file; missing charts are reported on the wire.
4. After load, the client waits until everyone is ready, then play starts with a shared random seed.
5. Live score is sent during play; final score on result.

Choose the same chart as the host. If a player leaves, reports a missing chart, or the ready wait exceeds 60 seconds, select the chart again from song select. Reconnect with Insert if the server disconnected.

## Out of scope (MVP)

- Arena overlay skin / lobby UI / chat panel
- Live score graph
- Item / ojama mode
- Room code (`?room=`)
- Random flip / custom keybinds / embedded Start Server
