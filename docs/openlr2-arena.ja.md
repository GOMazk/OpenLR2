# OpenLR2 Arena (LAN MVP)

[English](openlr2-arena.md) | [한국어](openlr2-arena.ko.md) | [简体中文](openlr2-arena.zh-Hans.md) | 日本語

OpenLR2 は [LR2ArenaEx](https://github.com/SayakaIsBaka/LR2ArenaEx) プロトコルに対応した LAN 対戦クライアントです。サーバーは別途起動します。

オーバーレイ / グラフ / アイテム / ルームコード UI は本 MVP（`feat/arena`）に**ありません**。`feat/arena_overlay` 側です。

## サーバーの選択

LAN 対戦ではホスト PC 1 台でサーバーを起動します。C++ 版のビルドと起動方法は [LR2ArenaEx standalone](https://github.com/SayakaIsBaka/LR2ArenaEx/tree/master/LR2ArenaEx/standalone)、Java 版の使い方は [JLR2ArenaEx](https://github.com/Catizard/JLR2ArenaEx) を参照してください。以下の例ではポート `2222` を使用します。

Stellaverse IR サーバーに接続するには、各 PC の `arena_host` に `wss://ir.stellabms.xyz/arena-ws/` を指定します。ローカルサーバーの起動やルームコードの入力は不要です。

## クライアント設定

`LR2files/Config/openlr2-config.xml` のネットワーク設定を編集します。

```xml
<network>
	<arena_host>127.0.0.1</arena_host>
</network>
```

サーバーを起動した PC では `127.0.0.1`、他の PC ではサーバーの LAN IP アドレスを指定します。 ホストのみの場合はポート `2222` を使用します。別のポートを個別に設定していた場合は、`192.168.0.10:3333` のように `arena_host` にポートも指定してください。`ws://` または `wss://` で始まる完全な URL も使用できます。

## テスター操作

| キー | 動作 |
| --- | --- |
| **Insert** | 未接続なら Connect / 接続中なら Leave |

Arena は OpenLR2 のプレイヤー ID を表示名としてサーバーに送信します。ID が空の場合は `Player` を使用します。全員がルームコードなしでデフォルトロビーに参加します。

詳細・対象外は [English](openlr2-arena.md) を参照。

ホストと同じ譜面を選択してください。準備中に参加者が退出した場合、譜面未所持の通知を受けた場合、または60秒以内に全員の準備が整わない場合は選曲画面に戻ります。切断された場合は Insert で再接続してください。
