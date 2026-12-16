# OpenLR2 Arena (LAN MVP)

[English](openlr2-arena.md) | 한국어 | [简体中文](openlr2-arena.zh-Hans.md) | [日本語](openlr2-arena.ja.md)

[LR2ArenaEx](https://github.com/SayakaIsBaka/LR2ArenaEx) 와이어와 호환되는 LAN 클라이언트입니다. 서버는 내장하지 않습니다. LR2ArenaEx(또는 standalone)를 띄운 뒤 접속하세요.

오버레이 스킨 / 그래프 / 아이템 / 룸코드 UI는 이 MVP(`feat/arena`)에 **없습니다**. `feat/arena_overlay`에 있습니다.

## 설정

1. **LR2ArenaEx**(또는 standalone)를 켜서 `2222`에서 대기.
2. `LR2files/Config/openlr2-config.xml`:

```xml
<network>
	<arena_host>127.0.0.1</arena_host>
	<arena_port>2222</arena_port>
	<arena_username>Player</arena_username>
</network>
```

다른 PC는 호스트 LAN IP를 넣습니다.

## 테스터 조작

| 키 | 동작 |
| --- | --- |
| **Insert** | 미접속이면 Connect / 접속 중이면 Leave |

유저명은 `arena_username`. MVP에는 **룸코드 입력 없음** (기본 로비만).

## 매치

1. 전원 **Insert**로 접속.
2. **호스트**(첫 접속자)가 곡 선택 후 플레이.
3. 게스트는 동일 해시 검색 / 미보유 시 알림.
4. 로드 후 전원 ready까지 대기 → 공유 시드로 시작.
5. 플레이 중·결과에서 점수 전송.

## MVP 제외

스킨 로비·그래프·item·룸코드·랜덤플립·키바인드·내장 서버 → `feat/arena_overlay`.
