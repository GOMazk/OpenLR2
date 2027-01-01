# OpenLR2 Arena (LAN MVP)

[English](openlr2-arena.md) | 한국어 | [简体中文](openlr2-arena.zh-Hans.md) | [日本語](openlr2-arena.ja.md)

OpenLR2는 [LR2ArenaEx](https://github.com/SayakaIsBaka/LR2ArenaEx) 프로토콜과 호환되는 LAN 멀티플레이 클라이언트입니다. 서버는 별도로 실행합니다.

오버레이 스킨 / 그래프 / 아이템 / 룸코드 UI는 이 MVP(`feat/arena`)에 **없습니다**. `feat/arena_overlay`에 있습니다.

## 서버 선택

LAN에서 플레이하려면 호스트 PC 한 대에서 서버를 실행하세요. C++ 서버 빌드와 실행 방법은 [LR2ArenaEx standalone](https://github.com/SayakaIsBaka/LR2ArenaEx/tree/master/LR2ArenaEx/standalone), Java 서버 사용법은 [JLR2ArenaEx](https://github.com/Catizard/JLR2ArenaEx)를 참고하세요. 아래 예시는 포트 `2222`를 사용합니다.

Stellaverse IR 서버에 접속하려면 각 PC의 `arena_host`에 `wss://ir.stellabms.xyz/arena-ws/`를 입력하세요. 별도 서버를 실행하거나 방 코드를 입력할 필요가 없습니다.

## 클라이언트 설정

`LR2files/Config/openlr2-config.xml`에서 네트워크 설정을 수정하세요.

```xml
<network>
	<arena_host>127.0.0.1</arena_host>
</network>
```

서버를 실행하는 PC에서는 `127.0.0.1`을, 다른 PC에서는 서버의 LAN IP 주소를 사용하세요. 호스트만 입력하면 포트 `2222`를 사용합니다. 다른 포트를 따로 설정했다면 `192.168.0.10:3333`처럼 `arena_host`에 포트도 입력하세요. `ws://` 또는 `wss://`로 시작하는 전체 URL도 사용할 수 있습니다.

## 테스터 조작

| 키 | 동작 |
| --- | --- |
| **Insert** | 미접속이면 Connect / 접속 중이면 Leave |

Arena는 OpenLR2 플레이어 ID를 표시 이름으로 서버에 전송합니다. ID가 비어 있으면 `Player`를 사용합니다. 모든 플레이어는 방 코드 없이 기본 로비에 접속합니다.

## 매치

1. 전원 **Insert**로 접속.
2. **호스트**(첫 접속자)가 곡 선택 후 플레이.
3. 게스트는 동일 해시 검색 / 미보유 시 알림.
4. 로드 후 전원 ready까지 대기 → 공유 시드로 시작.
5. 플레이 중·결과에서 점수 전송.

호스트와 같은 채보를 선택하세요. 준비 중 상대가 나가거나 채보 미보유 알림을 받으면 선곡 화면으로 돌아갑니다. 60초 안에 전원이 준비하지 못해도 마찬가지입니다. 연결이 끊겼다면 Insert로 재접속하세요.

## MVP 제외

스킨 로비, 그래프, 아이템, 룸 코드, 랜덤플립, 키 설정, 내장 서버
