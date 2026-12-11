# OpenLR2 Arena

Arena は OpenLR2 のマルチプレイです。譜面と乱数シードを共有し、グラフ／ゲーム内ペースメーカーでライブスコアを見ます。部屋結果の保存は今後対応予定です。

Arena は **LAN msgpack WebSocket** 方式のみ対応です。オーバーレイ（`Insert`）で:

| モード | やること |
|---|---|
| **ローカル** | 1 台が **Start server**、他はそこへ接続（ポート **2222**）。Room code は任意。 |
| **リモート (room code)** | `openlr2-config.xml` の `arena_host`（ホスト、または `wss://…/arena-ws/` の URL）を設定し、**Username** + **Room code**（A–Z / 0–9、4–16 文字）→ **Connect**。 |

人数上限は OpenLR2 の固定値ではなくサーバが決めます。

## はじめ方

### ローカル (Start server)

1. ホスト PC: `Insert` → **Username** + **Room code**（任意）→ **Start server** → **Connect**（`127.0.0.1` に接続）。
2. 同じ LAN／VPN の他 PC: `arena_host` をホスト IP にして **Username** と **Room code** → **Connect**。

### リモート (room code)

1. `openlr2-config.xml` の `<network>`: `<arena_host>wss://your-host/arena-ws/</arena_host>`。既定は空（リモート時に設定; OpenLR2 は既定のサーバを内蔵しません）。ホスト名のみなら `ws://host:arena_port/`。
2. `Insert` → **Username** + **Room code** → **Connect**。同じコードなら同じ部屋（初回接続で作成）。

曲の途中で切断すると同期は止まりトーストが出ますが、**ローカルプレイは続きます**。退出するときは **Leave**。

## オーバーレイ

スキン対応の常駐ロビー／チャット／スコア表示。Arena スキン（Skinselect の **Arena** タイプ、`SKINTYPE_ARENA`）が製品 UI そのもので、旧内蔵 DxLib 窓は廃止されました（ウィンドウ位置・`builtinChrome` は無視）。スキン読込に失敗した場合は Connect / Leave のみの簡易パネルになります。サンプル: `LR2files/Theme/OpenLR2/Arena/openlr2-arena.lr2skin`。設定・キーは `LR2files/Config/arena.ini` に保存。

| 操作 | 既定 |
|---|---|
| ロビー開閉 | `Insert` |
| スコア／グラフ窓 | `Page Up`（または Settings） |
| チャット送信 | **Send** または Enter |
| アイテムモード | Lobby Settings または `F4` |
| ロビー表示中のゲーム入力ミュート | Settings — **既定 ON** |
| キー変更 | Settings → Bindings |
| ojama 使用 | **Backspace**（アイテムモード時） |
| Give host / Kick（ホスト） | ロビーでプレイヤーを右クリック |

- ミュート **ON**（既定）: ロビー表示中はゲームキーが効かない。
- ミュート **OFF**: ロビーを開いたまま選曲／プレイ可。チャット／room／LAN 入力中はキーボードがオーバーレイに取られる。
- オーバーレイの文字入力は **IME 非対応**（ラテン／貼り付け／UTF-8 表示は可）。
- オーバーレイが一切出ないときは、通常の描画経路でない環境（例: ソフトウェアレンダリング）の可能性があります。Arena は普段どおりのハードウェア描画が必要です。

## プレイの流れ

1. **ホスト**が先に譜面を選ぶと、ハッシュと乱数シードが共有される。
2. 全員が同じ譜面をローカルに持つ必要あり（MD5、`song.db`）。無い人はロビーで通知され ready できない。
3. 読み込み後、全員 ready になるまで待って同時スタート。
4. プレイ中、スコアはグラフ／ペースメーカーにだいたい秒間 10 回更新。
5. 曲終了後:
   - 部屋結果の保存は未対応（今後）。ピアの final スコアのみ。

`LR2files/Config/sample_*` のスキンプレビュー譜面は部屋選曲として送りません。

## ojama

ホストが Settings / `F4` でオン。コンボでアイテムを貯め（2×／3× で強化）、**Backspace** で相手に投げる（約 8 秒効果）。**Item settings** で重み／閾値を変えられ、他の人にも同期されます。

## ペースメーカー

ゲーム内ペースメーカーの目標は部屋の **相手の最高 EX**。スコア窓には全員が出ます。

## 補足

- 通信は WebSocket（`ws://` / `wss://`）で P2P ではありません。リモート中継では OpenLR2 経由で IP は相手に見えません。
- ローカルサーバは既定でポート **2222**（`arena_port`）。
- オーバーレイ直後の初回 Connect は一瞬止まることがあります。
- ライブ同期はスコア／グラフ／ペースメーカーのみ（相手ノートレーンのライブ表示なし）。
