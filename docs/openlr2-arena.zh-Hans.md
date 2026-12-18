# OpenLR2 Arena (LAN MVP)

[English](openlr2-arena.md) | [한국어](openlr2-arena.ko.md) | 简体中文 | [日本語](openlr2-arena.ja.md)

兼容 [LR2ArenaEx](https://github.com/SayakaIsBaka/LR2ArenaEx) 协议的 LAN 客户端。不内置服务器，请先启动 LR2ArenaEx（或 standalone）。

皮肤大厅 / 图表 / 道具 / 房间码 UI **不在**本 MVP（`feat/arena`），见 `feat/arena_overlay`。

## 配置

1. 启动 **LR2ArenaEx**（或 standalone）监听 `2222`。
2. `LR2files/Config/openlr2-config.xml`:

```xml
<network>
	<arena_host>127.0.0.1</arena_host>
	<arena_port>2222</arena_port>
	<arena_username>Player</arena_username>
</network>
```

## 测试操作

| 键 | 动作 |
| --- | --- |
| **Insert** | 未连接则 Connect / 已连接则 Leave |

用户名来自 `arena_username`。MVP **无房间码输入**（仅默认大厅）。

详情见 [English](openlr2-arena.md)。

请选择与房主相同的谱面。准备期间如果有人退出、收到缺少谱面的通知，或 60 秒内未能全员准备就绪，将返回选曲画面。断线后按 Insert 重新连接。
