# OpenLR2 Arena

Arena 是 OpenLR2 的多人模式：共享谱面与随机种子，用图表／游戏内节拍器查看实时分数。房间结果保存计划后续支持。

Arena 仅支持 **LAN msgpack WebSocket** 方式。在覆盖层（`Insert`）中：

| 模式 | 做什么 |
|---|---|
| **本地** | 一台 **Start server**，其他人连接它（端口 **2222**）。Room code 可选。 |
| **远程 (room code)** | 在 `openlr2-config.xml` 设置 `arena_host`（主机名或 `wss://…/arena-ws/` 完整 URL），填写 **Username** + **Room code**（A–Z / 0–9，4–16 位）→ **Connect**。 |

房间人数上限不是 OpenLR2 的固定值，由服务器决定。

## 开始使用

### 本地 (Start server)

1. 主机：`Insert` → **Username** + **Room code**（自拟）→ **Start server** → **Connect**（连接 `127.0.0.1`）。
2. 同一 LAN／VPN 的其他电脑：把 `arena_host` 设为主机 IP，填写 **Username** 与 **Room code** → **Connect**。

### 远程 (room code)

1. `openlr2-config.xml` 的 `<network>`：`<arena_host>wss://your-host/arena-ws/</arena_host>`。默认为空（远程时需设置; OpenLR2 不内置默认服务器）。仅主机名则为 `ws://host:arena_port/`。
2. `Insert` → **Username** + **Room code** → **Connect**。相同代码进入同一房间（首次加入时创建）。

曲中断线会停止同步并弹出提示，但 **本地游玩继续**。主动退出请用 **Leave**。

## 覆盖层

可换皮肤的常驻大厅／聊天／分数覆盖层。Arena 皮肤（Skinselect 的 **Arena** 类型，`SKINTYPE_ARENA`）即产品界面，旧的内置 DxLib 窗口已移除（窗口位置与 `builtinChrome` 将被忽略）。皮肤加载失败时仅显示只有 IR Join / Leave 的简易面板。示例：`LR2files/Theme/OpenLR2/Arena/openlr2-arena.lr2skin`。设置与按键保存在 `LR2files/Config/arena.ini`。

| 操作 | 默认 |
|---|---|
| 打开／关闭大厅 | `Insert` |
| 分数／图表窗 | `Page Up`（或 Settings） |
| 发送聊天 | **Send** 或 Enter |
| 道具模式 | Lobby Settings 或 `F4` |
| 大厅打开时屏蔽游戏输入 | Settings — **默认开启** |
| 改键 | Settings → Bindings |
| 使用 ojama | **Backspace**（道具模式开启时） |
| 转让房主／踢人（房主） | 在大厅右键玩家 |

- 屏蔽 **ON**（默认）：大厅打开时游戏按键无效。
- 屏蔽 **OFF**：可在大厅打开时选谱／游玩。在聊天／room／LAN 框输入时键盘仍会被覆盖层占用。
- 覆盖层输入框 **不支持 IME 组字**（拉丁／粘贴／UTF-8 显示可用）。
- 若覆盖层完全不出现，可能是非正常图形路径（例如软件渲染）。Arena 需要平时的硬件渲染。

## 流程

1. **房主**先选谱，共享 hash 与随机种子。
2. 全员本地需有同一谱面（MD5，`song.db`）。缺失会在大厅提示，且无法 ready。
3. 加载结束后等待全员 ready，然后同时开始。
4. 游玩中分数大约每秒更新 10 次（图表／节拍器）。
5. 曲终后：
   - 房间结果暂不保存（后续）。仅同伴最终分数。

`LR2files/Config/sample_*` 皮肤预览谱面不会作为房间选谱发送。

## ojama

房主用 Settings／`F4` 开启。连击积攒道具（2×／3× 加强），**Backspace** 扔给同伴（约 8 秒效果）。可在 **Item settings** 调整权重／阈值并同步给他人。

## 节拍器

游戏内节拍器目标为房间内 **对手最高 EX**。分数窗显示所有人。

## 说明

- 通信为 WebSocket（`ws://` / `wss://`），非 P2P。使用远程中继时不会通过 OpenLR2 暴露你的 IP。
- 本地服务器默认监听 **2222**（`arena_port`）。
- 刚打开覆盖层后首次 Connect 可能短暂卡顿。
- 实时同步仅为分数／图表／节拍器（无对手音符轨直播）。
