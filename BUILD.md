# Roads Between · 개발 및 검증

## 빌드

Windows x64, VS 2022 Community C++ 도구와 Windows SDK, CMake 3.22 이상, Python 3.10 이상, Git을 사용한다. 소스 루트에서 아래 명령을 실행한다. 이미 준비된 작업 폴더는 마지막 명령만 필요하다.

```powershell
git clone https://github.com/CharmedBaryon/CommonLibSSE-NG.git build/lib
git -C build/lib checkout b93280e832f263dbef44e44cbe2936622a02f91a
git clone --depth 1 --branch v1.11.0 https://github.com/gabime/spdlog.git build/spdlog
git clone --depth 1 --branch v8.80 https://github.com/d99kris/rapidcsv.git build/rapidcsv
.\build.cmd
```

MSVC 14.32 x64 Release, 동적 MSVC 런타임을 사용했다. 별도 C++ 런타임이 필요할 때는 Microsoft Visual C++ 2015–2022 x64 Redistributable이 필요하다. 빌드는 JSON을 검사한 뒤 C++ 헤더를 생성하고, 테스트와 DLL 로드 검사 후 dist에 MO2 ZIP을 만든다. 라이브러리 고지는 설치본의 licenses에 포함한다.

## 도로 데이터

`data/road.json`의 points는 Tamriel 월드 좌표 XYZ의 배열이다. 인덱스가 노드 ID이고 인접 쌍이 양방향 간선이다. 단일 도로라 두 지점 사이에 유일한 경로가 있다. 3차원 거리 합계를 게임 분당 405 유닛으로 나눈다. 노면 계수 1과 속도는 조정용 초깃값이다. 시작점부터 가장 가까운 도로 투영점까지 거리도 포함한다. 목적지 바인딩은 Skyrim.esm 로컬 ID를 쓴다. 화이트런의 0162CE는 선택용이며 외부 하차에는 0E732C xWhiterunGate를 사용한다. stops는 하차 가능 인덱스이고 zones는 실제 조우 시 양쪽 접근 방향별 다섯 좌표를 제공한다. 변경한 JSON은 재빌드해야 반영된다.

다음 명령은 보유 중인 Skyrim.esm을 읽기 전용으로 열어 수동으로 기록한 도로 좌표와 외부 NAVM 삼각형을 대조한다. 결과는 build에만 생성된다. `tools/survey.py`의 도로를 변경한 뒤 새 초안을 검토하고 data/road.json에 반영한다.

```powershell
$master = 'C:\SteamLibrary\steamapps\common\Skyrim Special Edition\Data\Skyrim.esm'
python tools/survey.py $master
python tests/check_data.py $master
```

## 검증 구분

- `tests/road.cpp`는 게임 없이 경로 보간, 양방향 출발, 중단, 중복 확정 거부, 회피, 재출발, 시간 차감, 자정 및 프레임 독립성을 검증한다. 150분과 사건 60분은 고정 시험 데이터다. 게임의 실제 시각을 측정한 결과로 해석하면 안 된다.
- `tests/check_data.py`는 두 방향의 매복 좌표, 69개 경로점, 잘못된 데이터 거부, Skyrim.esm의 세 레벨 목록을 확인한다. 기본 게임 위에서 작동하는 추가 모드는 읽지 않는다.
- `tools/pack.py`는 Windows에서 DLL을 열어 export와 모의 SKSEPlugin_Query를 실행한다. SKSEPlugin_Load, 메인 메뉴 초기화, 게임 스레드 동작은 게임을 실행해 확인해야 한다. README의 검수가 남아 있다.
- SE 1.5.97에서 [CommonLibSSE NG](https://github.com/CharmedBaryon/CommonLibSSE-NG), [Papyrus Extender의 확인 처리](https://github.com/powerof3/PapyrusExtenderSSE/blob/master/src/Game/HookedEventHandler.cpp), [Engine Fixes의 달력 호출 위치](https://github.com/aers/EngineFixesSkyrim64/blob/master/src/fixes/calendar_skipping.h)를 참조했다. Papyrus Extender와 Engine Fixes는 필수 설치물이 아니다. 게임 리소스와 지도 캡처는 패키지에 포함하지 않는다.

## 0.1.0-dev 변경 기록

최초 빌드에 기존 지도 확인 연동, 양방향 경로, 가상 여행 시계, 정차, 한 종류의 강도 조우와 회피, 게임 월드 시험 모드, 한국어와 영어, 진단 로그를 추가했다.
