# Roads Between 0.12.0 · Steam 1.6.1170 지원

**SkyrimSE.exe의 파일 버전에 맞는 ZIP 하나만 설치하세요.** 두 패키지는 같은 경로에 버전별 DLL을 설치합니다. 기존 사용자 설정과 개인 스킨은 먼저 백업하세요.

| 게임 버전 | MO2 설치 파일 | SKSE64 | Address Library |
| --- | --- | --- | --- |
| **Steam 1.6.1170** | [1.6.1170용 ZIP](https://github.com/AGBFCED/RoadsBetween/releases/download/v0.12.0/RoadsBetween-0.12.0-Skyrim-1.6.1170-MO2.zip) | [2.2.6](https://github.com/ianpatt/skse64/blob/v2.2.6/skse64_common/skse_version.h) | AE |
| **Steam 1.5.97** | [1.5.97용 ZIP](https://github.com/AGBFCED/RoadsBetween/releases/download/v0.12.0/RoadsBetween-0.12.0-Skyrim-1.5.97-MO2.zip) | 2.0.20 | SE |

공통 선행 모드는 [SKSE64](https://skse.silverlock.org/), [Address Library](https://www.nexusmods.com/skyrimspecialedition/mods/32444), [SKSE Menu Framework 3](https://www.nexusmods.com/skyrimspecialedition/mods/120352)입니다. GOG와 VR은 지원하지 않습니다.

## 변경 내용

- 1.6.1170용 DLL에 전용 로딩 정보, 입력 상태와 캐릭터 데이터 처리, 게임 시계 연결을 적용했습니다.
- 1.5.97용 DLL도 함께 제공합니다. 두 패키지 모두 금색 테두리의 후드 여행자 아이콘을 기본으로 사용합니다. **UI → PNG 스킨 사용**에서 표시할 수 있습니다.
- 기존 경로와 인카운터, 설정 파일 및 저장 데이터 형식은 유지했습니다.

## 검증 범위

두 DLL의 x64 로딩, SKSE 버전 판정, 호환되지 않는 조합의 거부, 1.6.1170의 플러그인 버전 정보와 모의 시계 연결을 검사했습니다. 두 ZIP에 포함된 여행자 PNG가 원본과 일치하는 것도 확인했습니다.

**두 버전 모두 이번 빌드의 실제 게임 실행 검수는 남아 있습니다.** 처음에는 별도로 저장한 뒤 기본 설정에서 게임 시계 연결과 모의 여행을 확인해 주세요.

[설치 안내](https://github.com/AGBFCED/RoadsBetween/blob/v0.12.0/README.md) · [변경 이력](https://github.com/AGBFCED/RoadsBetween/blob/v0.12.0/CHANGELOG.md) · [검증 절차](https://github.com/AGBFCED/RoadsBetween/blob/v0.12.0/BUILD.md)

## 설치 ZIP SHA-256

- 1.6.1170 · `79a57b257a304ec3d84d14d70cb5bc6c54e3d3e4ab06ff078e7e22bdc8f6839d`
- 1.5.97 · `a97c3ed7d4229b9938bd13d02347aacd0e2c5f14d57438ddae1ff9acc11b189e`
