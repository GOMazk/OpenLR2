# OpenLR2 Arena (LAN MVP)

[English](openlr2-arena.md) | [한국어](openlr2-arena.ko.md) | [简体中文](openlr2-arena.zh-Hans.md) | 日本語

[LR2ArenaEx](https://github.com/SayakaIsBaka/LR2ArenaEx) 互換の LAN クライアントです。サーバーは内蔵しません。LR2ArenaEx（または standalone）を起動して接続してください。

オーバーレイ / グラフ / アイテム / ルームコード UI は本 MVP（`feat/arena`）に**ありません**。`feat/arena_overlay` 側です。

## 設定

1. **LR2ArenaEx**（または standalone）を `2222` で起動。
2. `LR2files/Config/openlr2-config.xml`:

```xml
<network>
	<arena_host>127.0.0.1</arena_host>
	<arena_port>2222</arena_port>
	<arena_username>Player</arena_username>
</network>
```

## テスター操作

| キー | 動作 |
| --- | --- |
| **Insert** | 未接続なら Connect / 接続中なら Leave |

ユーザー名は `arena_username`。MVP にルームコード入力はありません（デフォルトロビーのみ）。

詳細・対象外は [English](openlr2-arena.md) を参照。
