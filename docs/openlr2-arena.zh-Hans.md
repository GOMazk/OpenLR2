# OpenLR2 Arena (LAN MVP)

[English](openlr2-arena.md) | [한국어](openlr2-arena.ko.md) | 简体中文 | [日本語](openlr2-arena.ja.md)

OpenLR2 是兼容 [LR2ArenaEx](https://github.com/SayakaIsBaka/LR2ArenaEx) 协议的局域网对战客户端。服务器需单独运行。

皮肤大厅 / 图表 / 道具 / 房间码 UI **不在**本 MVP（`feat/arena`），见 `feat/arena_overlay`。

## 选择服务器

局域网对战时，只需在一台主机上运行服务器。C++ 版的构建和运行方法请参阅 [LR2ArenaEx standalone](https://github.com/SayakaIsBaka/LR2ArenaEx/tree/master/LR2ArenaEx/standalone)，Java 版的使用方法请参阅 [JLR2ArenaEx](https://github.com/Catizard/JLR2ArenaEx)。下例使用端口 `2222`。

要连接到 Stellaverse IR 服务器，请在每台电脑上将 `arena_host` 设为 `wss://ir.stellabms.xyz/arena-ws/`。无需启动本地服务器或输入房间代码。

## 客户端配置

修改 `LR2files/Config/openlr2-config.xml` 中的网络设置。

```xml
<network>
	<arena_host>127.0.0.1</arena_host>
</network>
```

在运行服务器的电脑上使用 `127.0.0.1`，其他电脑使用服务器的局域网 IP 地址。 仅填写主机名或 IP 地址时，默认使用端口 `2222`。如果之前单独设置了其他端口，请将端口写入 `arena_host`，例如 `192.168.0.10:3333`。也可填写以 `ws://` 或 `wss://` 开头的完整 URL。

## 测试操作

| 键 | 动作 |
| --- | --- |
| **Insert** | 未连接则 Connect / 已连接则 Leave |

Arena 将 OpenLR2 玩家 ID 作为显示名称发送给服务器。若 ID 为空，则使用 `Player`。所有玩家无需房间码即可加入默认大厅。

详情见 [English](openlr2-arena.md)。

请选择与房主相同的谱面。准备期间如果有人退出、收到缺少谱面的通知，或 60 秒内未能全员准备就绪，将返回选曲画面。断线后按 Insert 重新连接。
