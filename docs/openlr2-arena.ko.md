# OpenLR2 Arena

Arena는 OpenLR2 멀티플레이입니다. 차트·랜덤 시드를 공유하고, 그래프/인게임 페이스메이커로 라이브 점수를 봅니다. 방 결과 저장은 추후 지원 예정입니다.

Arena는 **LAN msgpack WebSocket** 방식만 지원합니다. 오버레이(`Insert`)에서:

| 모드 | 하는 일 |
|---|---|
| **로컬** | 한 PC가 **Start server**, 나머지는 그 PC에 접속(포트 **2222**). Room code는 선택. |
| **원격 (room code)** | `openlr2-config.xml`의 `arena_host`(호스트 또는 `wss://…/arena-ws/` 전체 URL)를 설정하고 **Username** + **Room code**(A–Z / 0–9, 4–16자) → **Connect**. |

방 인원 상한은 OpenLR2 고정값이 아니라 서버가 정합니다.

## 시작하기

### 로컬 (Start server)

1. 호스트 PC: `Insert` → **Username** + **Room code**(임의) → **Start server** → **Connect**(`127.0.0.1`로 접속).
2. 같은 LAN/VPN의 다른 PC: `arena_host`를 호스트 IP로 설정하고 **Username**과 **Room code** 입력 → **Connect**.

### 원격 (room code)

1. `openlr2-config.xml` `<network>`: `<arena_host>wss://your-host/arena-ws/</arena_host>`. 기본값은 빈 값(원격 접속 시 설정; OpenLR2는 기본 서버 주소를 내장하지 않음). 호스트만 쓰면 `ws://host:arena_port/`.
2. `Insert` → **Username** + **Room code** → **Connect**. 같은 코드를 쓰면 같은 방(첫 접속 시 생성).

플레이 중 연결이 끊기면 동기화는 멈추고 토스트가 뜨지만, **로컬 플레이는 계속**됩니다. 의도적으로 나갈 때는 **Leave**.

## 오버레이

스킨 기반 상주 로비 / 채팅 / 점수 오버레이. Arena 스킨(Skinselect의 **Arena** 타입, `SKINTYPE_ARENA`)이 제품 UI이며 기존 내장 DxLib 창은 제거되었습니다(창 위치·`builtinChrome` 무시). 스킨 로드에 실패하면 Connect / Leave만 있는 최소 패널이 표시됩니다. 샘플: `LR2files/Theme/OpenLR2/Arena/openlr2-arena.lr2skin`. 설정·키는 `LR2files/Config/arena.ini`에 저장됩니다.

| 동작 | 기본 |
|---|---|
| 로비 열기/닫기 | `Insert` |
| 점수/그래프 창 | `Page Up` (또는 Settings) |
| 채팅 전송 | **Send** 또는 Enter |
| 아이템 모드 | Lobby Settings 또는 `F4` |
| 로비 연 동안 게임 입력 뮤트 | Settings — **기본 ON** |
| 키 변경 | Settings → Bindings |
| ojama 사용 | **Backspace** (아이템 모드일 때) |
| Give host / Kick (호스트) | 로비에서 플레이어 우클릭 |

- 뮤트 **ON**(기본): 로비가 열려 있으면 게임 키가 막힙니다.
- 뮤트 **OFF**: 로비를 연 채로 선곡·플레이 가능. 채팅/room/LAN 입력 중에는 키보드가 오버레이에 잡힙니다.
- 오버레이 입력란은 **IME 변환을 지원하지 않습니다**(라틴/붙여넣기/UTF-8 표시는 가능).
- 오버레이가 전혀 안 보이면, 일반 그래픽 경로가 아닌 환경(예: 소프트웨어 렌더링)일 수 있습니다. Arena는 평소처럼 하드웨어 렌더링이 필요합니다.

## 진행

1. **호스트**가 차트를 먼저 고르면 hash·랜덤 시드가 공유됩니다.
2. 전원 로컬에 같은 차트(MD5, `song.db`)가 있어야 합니다. 없으면 로비에 알림이 뜨고 ready할 수 없습니다.
3. 로딩이 끝나면 모두 ready할 때까지 기다린 뒤 같이 시작합니다.
4. 플레이 중 점수는 그래프/페이스메이커에 대략 초당 10회 갱신됩니다.
5. 곡이 끝나면:
   - 방 결과 저장은 아직 없음(추후). 피어 final 점수만 표시.

`LR2files/Config/sample_*` 스킨 프리뷰 차트는 방 선곡으로 보내지 않습니다.

## ojama

호스트가 Settings / `F4`로 켭니다. 콤보로 아이템을 모으고(2×/3×에서 강화), **Backspace**로 상대에게 던집니다(~8초 효과). **Item settings**에서 가중치·임계값을 바꿀 수 있고 다른 사람에게도 동기화됩니다.

## 페이스메이커

인게임 페이스메이커 목표는 방 안 **상대 최고 EX**입니다. 점수 창에는 전원이 나옵니다.

## 참고

- 통신은 WebSocket(`ws://` / `wss://`)이며 P2P가 아닙니다. 원격 릴레이를 쓰면 OpenLR2를 통해 상대에게 IP가 보이지 않습니다.
- 로컬 서버는 기본 **2222** 포트(`arena_port`).
- 오버레이를 연 직후 첫 Connect는 짧게 멈출 수 있습니다.
- 라이브 동기화는 점수/그래프/페이스메이커만입니다(상대 노트 레인 라이브 없음).
