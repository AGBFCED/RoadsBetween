# Roads Between 0.11.1 · 빠른 이동 버튼 정렬과 인카운터 개선

**설치 파일은 [RoadsBetween-0.11.1-MO2.zip](https://github.com/AGBFCED/RoadsBetween/releases/download/v0.11.1/RoadsBetween-0.11.1-MO2.zip)입니다.** MO2의 ‘파일에서 모드 설치’로 ZIP을 선택하세요. 기존 설정과 교체한 PNG는 업데이트 전에 백업해 주세요.

Skyrim SE 1.5.97, SKSE64 2.0.20, Address Library SE와 SKSE Menu Framework 3이 필요합니다. 한글은 프레임워크의 한글 지원 글꼴을 사용합니다. 지역 추가 모드나 별도의 ESP, 파피루스 스크립트는 필요하지 않습니다.

## 달라진 점

- **버튼 정렬**  출발·취소, 정차, 습격과 행동 완료 안내를 아이콘과 문구의 실제 폭에 맞춰 가운데 배치합니다. 인카운터 선택지의 키와 보상은 열을 맞춰 표시합니다.
- **검문소**  바닐라 내전 소속과 영지 점령군을 비교합니다. 적군에게 소속을 밝히면 병사 2명과 전투에 들어갑니다. 무소속은 신원 확인에 20분이 걸립니다.
- **짐마차**  수리 선택지를 하나로 합쳤습니다. 철 주괴 1개를 쓰면 30분에 45골드와 주괴 기본 가치를 받습니다. 주괴가 없어도 60분에 45골드를 받을 수 있습니다.
- **여행 화면**  여행 중 기존 지도 UI를 감춥니다. 행동 게이지가 차면 결말을 읽고 E 또는 패드 A로 계속할 수 있습니다.
- **사건별 확률**  SKSE Menu Framework의 인카운터 메뉴에서 습격 7종과 이야기 12종에 개별 확률을 설정할 수 있습니다. 기존 설정은 공통 확률을 유지합니다.

## 검증 범위

버튼 배치 864개 조합, 화면 크기와 배율별 배치, 시간 소모 행동 24개, 사건 및 정산 로직과 DLL 로딩을 자동 검사했습니다. 원본 경로 시험에서 본토 347개 중 339개, 솔스타임 52개 중 48개 경로가 연결됐습니다. 경로 탐색 방식은 유지했습니다. 실제 게임 내 화면과 전투는 검수 전입니다.

[설치 안내](https://github.com/AGBFCED/RoadsBetween/blob/v0.11.1/README.md) · [인카운터 기획서](https://github.com/AGBFCED/RoadsBetween/blob/v0.11.1/ENCOUNTERS.md) · [변경 이력](https://github.com/AGBFCED/RoadsBetween/blob/v0.11.1/CHANGELOG.md)

## 설치 ZIP SHA-256

`861b67287824ad4e5d1a1c4a3fc4cc376ab654d20ab0104a7a98ea8c42661d5a`
