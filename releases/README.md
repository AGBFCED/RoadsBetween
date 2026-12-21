# Roads Between 0.16.0 · Steam 1.5.97 / 1.6.1170

**SkyrimSE.exe의 파일 버전에 맞는 ZIP 하나만 설치하세요.** 두 패키지는 같은 경로에 버전별 DLL을 설치합니다. 기존 사용자 설정과 개인 스킨은 먼저 백업하세요.

| 게임 버전 | MO2 설치 파일 | SKSE64 | Address Library |
| --- | --- | --- | --- |
| **Steam 1.6.1170** | [1.6.1170용 ZIP](https://github.com/AGBFCED/RoadsBetween/releases/download/v0.16.0/RoadsBetween-0.16.0-Skyrim-1.6.1170-MO2.zip) | [2.2.6](https://github.com/ianpatt/skse64/blob/v2.2.6/skse64_common/skse_version.h) | AE |
| **Steam 1.5.97** | [1.5.97용 ZIP](https://github.com/AGBFCED/RoadsBetween/releases/download/v0.16.0/RoadsBetween-0.16.0-Skyrim-1.5.97-MO2.zip) | 2.0.20 | SE |

공통 선행 모드는 [SKSE64](https://skse.silverlock.org/), [Address Library](https://www.nexusmods.com/skyrimspecialedition/mods/32444), [SKSE Menu Framework 3](https://www.nexusmods.com/skyrimspecialedition/mods/120352)입니다. GOG와 VR은 지원하지 않습니다.

## 0.12.0 이후 주요 변경

- Steam 1.5.97과 1.6.1170에 같은 기능을 제공합니다. 캐릭터의 질병 상태와 게임 시계는 각 버전에 맞춰 조회합니다.
- 선택형 이야기 80종, 일반 습격 9종, 바닐라 사건 연동을 제공합니다. [기존 이야기와 공통 규칙](https://github.com/AGBFCED/RoadsBetween/blob/v0.16.0/ENCOUNTERS.md)과 [16~80번 선택지와 결과](https://github.com/AGBFCED/RoadsBetween/blob/v0.16.0/ENCOUNTERS-0.15.md)를 확인하세요.
- 이야기의 확률, 희귀도, 재등장 대기 시간과 후속 사건을 SKSE Menu Framework에서 조절할 수 있습니다. 군인과 검문소는 입대 선서와 현재 소속을 확인합니다.
- 이동 중 월드맵 마커를 유지하고 마우스 입력을 차단합니다. 49번 스쿠마 중독자와 53번 길가의 제단은 첫 화면에서 Esc로 지나갈 수 있습니다.
- 회복과 소모는 여행자 아이콘의 속도와 도착 시각에 반영합니다. 야영지 휴식과 응급 처치는 남은 이동 시간 비율을 10%p, 25골드 치료는 20%p 낮춥니다. 행동 시간은 별도로 더합니다.

## 검증 범위

두 DLL의 x64 로딩, SKSE 버전 판정, 호환되지 않는 조합의 거부, 1.6.1170의 플러그인 버전 정보와 모의 시계 연결을 검사했습니다. 신규 이야기 65종의 선택지 201개와 결과 257개를 자동 테스트했습니다. 두 설치 ZIP은 DLL을 제외한 모든 파일이 동일합니다.

**두 버전 모두 이번 빌드의 실제 게임 실행 검수는 남아 있습니다.** 처음에는 별도로 저장한 뒤 기본 설정에서 게임 시계 연결과 모의 여행을 확인해 주세요.

[설치 안내](https://github.com/AGBFCED/RoadsBetween/blob/v0.16.0/README.md) · [변경 이력](https://github.com/AGBFCED/RoadsBetween/blob/v0.16.0/CHANGELOG.md) · [검증 절차](https://github.com/AGBFCED/RoadsBetween/blob/v0.16.0/BUILD.md)

## 설치 ZIP SHA-256

- 1.6.1170 · `401d54e5c5f0f3d1a6238850f101ef3e16422e195a8b000ceed853d29fae31a0`
- 1.5.97 · `04370ba293e93ddd33266d4ff09cbbaeceb26da402929626ef6dd37ccd34a239`
