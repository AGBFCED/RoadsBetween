# Roads Between · 개발 및 검증

## 삽화 자원

원화는 Encounters 폴더에 포함했다. 문양을 다시 만들 때만 Node와 Playwright 환경에서 ‘node tools/insignia.cjs’를 실행한다. 삽화 번호와 문양 연결은 src/illustrations.hpp에서 관리한다.

## 대사 검수

프로젝트 루트에서 ‘python tools/review.py’를 실행하면 dist에 한국어 검수본 HTML과 Markdown이 생긴다. 처음 15개 이야기와 후속 장면은 선택 처리 코드가 바뀌면 대응표도 확인한다. 16~80번과 91~126번은 기획 데이터에서 분기를 읽는다. 신규 사건의 한국어·영어 대사와 판정은 tools/lessons.json에서 수정하고 python tools/expansion.py로 다시 생성한다.

## 빌드

Windows x64, VS 2022 Community C++ 도구와 Windows SDK, CMake 3.22 이상, Python 3.10 이상, Git을 사용한다. 소스 루트에서 아래 명령을 실행한다. 이미 준비된 작업 폴더는 마지막 명령만 필요하다.

```powershell
git clone https://github.com/CharmedBaryon/CommonLibSSE-NG.git build/lib
git -C build/lib checkout b93280e832f263dbef44e44cbe2936622a02f91a
git clone --depth 1 --branch v1.11.0 https://github.com/gabime/spdlog.git build/spdlog
git clone --depth 1 --branch v8.80 https://github.com/d99kris/rapidcsv.git build/rapidcsv
git clone --depth 1 --branch v1.3.2 https://github.com/madler/zlib.git build/zlib
.\build.cmd
```

MSVC 14.32 x64 Release, 동적 MSVC 런타임을 사용했다. 별도 C++ 런타임이 필요할 때는 Microsoft Visual C++ 2015–2022 x64 Redistributable이 필요하다. 빌드는 JSON을 검사한 뒤 C++ 헤더를 생성하고, 테스트와 DLL 로드 검사 후 dist에 MO2 ZIP을 만든다. 라이브러리 고지는 설치본의 licenses에 포함한다.

## 게임 버전별 빌드와 검증

개발 중에는 ‘.\build.cmd’로 1.5.97만 빌드하고 검사한다. ‘python tools/pack.py’도 기본으로 1.5.97 설치 ZIP만 만든다. 릴리즈 요청 시에만 ‘.\build.cmd release’로 1.6.1170을 포함하고 설치 ZIP 두 개와 소스 ZIP을 만든다.

해와 달 배경은 저장소에 포함된 SkyDay.png, SkyDusk.png, SkyNight.png를 그대로 사용한다. 그림을 다시 생성하려면 Playwright와 Chromium이 설치된 개발 환경에서 ‘node tools/sky.cjs’를 실행한다. 다른 Chromium 실행 파일을 쓰려면 CHROME_PATH로 경로를 지정한다.

### 0.17.0 도착 위치 검증

1. `python tests/check_data.py "<Data 경로>\Skyrim.esm"`으로 도시와 DLC 마커의 월드 및 연결 참조를 확인한다. NetworkTests에 Skyrim.esm과 Dragonborn.esm 경로를 순서대로 주면 부두 두 곳과 협곡 입구, 나루터까지 경로를 검사한다.
2. 게임에서 발견한 도시 대표 마커와 하위 마커를 각각 선택한다. 같은 도시 안에서도 푸른 궁전과 도둑 길드를 선택해 본다. 로그의 `road`와 `landing`을 비교하고 실제 위치와 경과 시간을 확인한다.
3. 솔스트하임 왕복과 두 요새 이동에서 마지막 지도 위치와 실제 도착 위치를 대조한다. 출발 부두에 서서 왕복도 시험한다. 완주한 세션마다 `move once`와 `arrived`가 한 번씩 기록되는지 확인한다.
4. 중도 정차, 전투, 취소, 모의 여행에서 최종 도착점으로 이동하지 않는지 확인한다.

- 1.5.97은 SKSE64 2.0.20과 SE용 주소 파일을 사용한다.
- Steam 1.6.1170은 [SKSE64 2.2.6](https://github.com/ianpatt/skse64/blob/v2.2.6/skse64_common/skse_version.h)과 AE용 주소 파일을 사용한다. SKSEPlugin_Version에서 이 런타임만 선언하고 1.6.629 이후 구조를 사용한다고 표시한다. [로더의 판정 기준](https://github.com/ianpatt/skse64/blob/v2.2.6/skse64/PluginManager.cpp)에 따라 Load에서도 게임과 SKSE 버전을 확인한다.
- src/runtime.hpp에 두 버전의 시간 갱신 호출 위치를 분리했다. 이동 시 사용하는 함수가 다른 호출 위치 한 곳 이상과 일치할 때만 실제 여행을 허용한다. 테스트에서는 모의 호출로 누락과 불일치가 거부되는지 검사한다.
- dist에서 해당 버전의 설치 ZIP을 선택한다. 실제 검수는 두 버전에서 각각 메뉴 등록, 게임 시계 연결, 미리보기, 일반 도착, 자정 경과, 중단, 조우 순으로 진행한다. 로그에서 게임 버전과 Calendar callsites validated 결과를 확인한다.

## 스킨

`tools/skin.ps1`을 실행하면 배포용 PNG 원본을 build/skin에 생성한다. 배포에는 Interface/RoadsBetween/Textures의 그림을 사용한다. 게임 실행 중에는 SKSE Menu Framework의 렌더링 콜백에서 텍스처를 읽고 같은 경로의 캐시를 교체한다.

## 전역 경로와 바닐라 사건

DataLoaded에서 TESDataHandler의 로드 순서와 각 플러그인의 마스터 목록을 이용해 FormID를 변환한다. WRLD 그룹에서 영구 참조와 이동망 레코드를 인덱싱하고, 뒤에서 덮어쓴 NAVM과 삭제를 반영한다. 본토와 솔스타임은 시작할 때, 그 외 월드는 처음 경로를 요청할 때 구성한다. 양 끝점이 같은 연결 영역에 있으면 그 영역을 사용하고, 서로 다르면 주 이동망과 가까운지 확인한다. 바닐라 WETrigger는 외부 셀이 로드되기 전에도 등록 위치를 조회하고, 하차 후 활성 스크립트와 상태를 다시 확인한다. 이동 거리를 분당 405 유닛으로 나눈 값이 게임 내 소요 시간이다.

`src/events.hpp`에는 원본 이벤트 지점의 로컬 FormID가 들어 있다. 필요할 때만 `python tools/events.py $data`로 재생성하고 다시 빌드한다. 플레이 중 각 지점의 위치, 상태와 스크립트는 게임에서 조회한다. [SKSE Menu Framework 3](https://github.com/QTR-Modding/SKSE-Menu-Framework-3)의 C API를 PostLoad에서 동적으로 연결한다. 프레임워크 DLL은 설치본에 포함하지 않는다.

아래 명령은 빌드 후 실제 마스터의 지도 마커와 사건 위치를 사용해 경로와 하차 후보를 검증한다. 임시 파일은 build 안에 남는다.

```powershell
$data = 'C:\SteamLibrary\steamapps\common\Skyrim Special Edition\Data'
python tests/coverage.py $data
.\build\outvs\Release\NetworkTests.exe "$data\Skyrim.esm" "$data\Dragonborn.esm" --coverage
```

MO2 프로필을 이용한 추가 검증에서는 테스트용 ID를 부여한다. 실제 게임의 런타임 ID와 다를 수 있다. 팔스카알을 설치한 프로필에서 실행한다. 프로필 경로와 로컬 데이터가 들어간 build 폴더는 배포하지 않는다.

```powershell
$mo = "$env:LOCALAPPDATA\ModOrganizer\Skyrim Special Edition"
python tests/profile.py $data $mo "$mo\profiles\테스트프로필"
.\build\outvs\Release\NetworkTests.exe --profile --coverage
```

## 기존 리버우드 도로 검증

리버우드 인근에서 화이트런으로 향할 때는 전역 탐색을 우선하고 실패하면 기존에 검수한 `data/road.json` 구간을 사용한다. JSON을 변경한 뒤에는 다시 빌드한다.

다음 명령은 보유 중인 Skyrim.esm을 읽기 전용으로 열어 수동으로 기록한 도로 좌표와 외부 NAVM 삼각형을 대조한다. 결과는 build에만 생성된다. `tools/survey.py`의 도로를 변경한 뒤 새 초안을 검토하고 data/road.json에 반영한다.

```powershell
$master = 'C:\SteamLibrary\steamapps\common\Skyrim Special Edition\Data\Skyrim.esm'
python tools/survey.py $master
python tests/check_data.py $master
```

## 검증 구분

- `tests/road.cpp`는 게임 없이 경로 보간, 양방향 출발, 중단, 중복 확정 거부, 회피, 재출발, 시간 차감, 자정 및 프레임 독립성을 검증한다. 150분과 사건 60분은 고정 시험 데이터다. 게임의 실제 시각을 측정한 결과로 해석하면 안 된다.
- `tests/check_data.py`는 두 방향의 매복 좌표, 69개 경로점, 잘못된 데이터 거부, Skyrim.esm의 강도와 병사 레벨 목록, 마이크와 나짐 참조, 붉은 넌루트 퀘스트 및 재료, 자애의 선물 원본 효과를 확인한다. 기본 게임 위에서 작동하는 추가 모드는 읽지 않는다.
- `tools/pack.py`는 SE DLL의 export, 모의 SKSEPlugin_Query, 호환되지 않는 버전의 Load 거부를 검사한다. 정상적인 SKSEPlugin_Load 초기화와 게임 스레드 동작은 게임을 실행해 확인해야 한다. README의 검수가 남아 있다.
- [CommonLibSSE NG](https://github.com/CharmedBaryon/CommonLibSSE-NG), [Papyrus Extender의 확인 처리](https://github.com/powerof3/PapyrusExtenderSSE/blob/master/src/Game/HookedEventHandler.cpp), [Engine Fixes의 달력 호출 위치](https://github.com/aers/EngineFixesSkyrim64/blob/master/src/fixes/calendar_skipping.h)를 참조했다. Papyrus Extender와 Engine Fixes는 필수 설치물이 아니다. 게임 리소스와 지도 캡처는 패키지에 포함하지 않는다.

## 0.16.0 신규 사건과 입력 검사

- 17번 휴식은 한 단계만 가속한다. 60번 치료사는 유료 치료 두 단계, 무료 응급 처치 한 단계, 지나가기 변화 없음으로 확인한다. 두 런타임에서 질병 판정은 캐릭터의 AsMagicTarget을 통해 활성 효과를 조회한다.
- 49번에서 스쿠마 한 병과 10골드 중 하나만 내거나 Esc로 지나간다. 53번 첫 화면에서 Esc로 통과하고 E로 기도할 신을 고른다. 두 번째 화면의 Esc는 첫 화면으로 돌아간다.
- 35번 강행군으로 남은 기본 이동 시간이 100분에서 125분으로 는다. 67번에서 짧게 인사하면 100분에서 약 83분으로 줄어든다. 행동 시간은 별도로 더한다. 자동 검사에는 시간 상한과 하한, 중간 하차, 저주 정화와 지름길을 포함한다.

- `tools/expansion.py`에서 이야기와 선택지 데이터를 관리한다. `python tools/expansion.py`로 헤더, 한국어와 영어 문구, 기본 설정, 신규 기획서를 갱신하고 `python tools/expansion.py --check`로 일치 여부를 검사한다. 기존 번호는 세이브 키이므로 바꾸지 않는다.
- RoadTests의 신규 선택지 201개, 결과 257개와 모의 여행 65종을 확인한다. 16번 동행 뒤 강도 습격, 40번 소포 뒤 검문과 정상 배달, 74번 용병의 추격에서 저장과 불러오기를 실제 게임에서도 비교한다.
- 이동 중 지도 아이콘을 가로질러 마우스를 움직이고 휠과 좌우 클릭을 시험한다. 아이콘 강조나 이동 취소가 없어야 한다. 사건에서 마우스 선택이 가능하며, 취소·도착·지도 닫기 뒤 커서와 조작이 복구되는지 점검한다.

## 0.16.0 검문과 수리, 행동 진행 및 습격 검증

- RoadTests에서 마이크와 짐마차의 공통 추첨 비율, 지름길 적용 후 습격 빈도, 중간 하차와 최종 도착 시각, 다음 여행 초기화, 검문 복합 성공률을 검사한다.
- 게임에서 상단 습격 직전과 직후 해당 영지의 현상금을 비교한다. 차이는 40골드이며 로그에 caravan raid 항목이 한 번 남아야 한다. 포로와 검문의 발각은 기존 현상금을 유지한다. 세 경우 모두 플레이어가 선제공격을 하지 않아도 적이 먼저 공격하는지 확인한다.
- 여행 중 월드맵 아이콘과 지명이 보이고 조작 안내가 가려지는지 확인한다. 한국어 대화 따옴표와 성공률 구분 기호를 확인한다.

- RoadTests에서 30·60·144fps로 잰 진행 시간과 완료 후 확인 대기, 입력 연타, 양쪽 여울 결과, 다리 경로와 동행 시간 중복 계산을 검사한다.
- tools/pack.py가 시간 비용이 있는 선택지 27개의 시작과 중간 문구를 두 언어에서 찾는다. 누락되면 패키지 생성을 중단한다.
- RoadTests의 combatTest는 실제 전투 처리 코드에 모의 NPC를 연결해 로딩 지연, 일부 전투 요청 거절, 중복 호출, 다른 지역으로 이동한 대상과 이전 조우 정리 조건을 검증한다.
- Skyrim.esm에서 CW01A와 CW01B의 선서 완료(200), 선서 전(160), 실패(999) 플래그를 검사한다. NetworkTests --profile은 윈드헬름에서 화이트런으로 가는 길에 스톰클록 검문소와 임시 제국군 소속을 가정해 20분 후 무사 통과를 확인한다.
- 실제 게임에서는 RoadsBetween.log의 verified side가 미입대 시 0, 제국군 1, 스톰클록 2인지 확인한다. 전투는 combat group 로그에서 자연 교전과 요청 전달을 구분한다. 요청 전달 후 실제 교전 여부와 재이동 시 안정성은 별도로 검수한다.
- 양 진영의 적대·아군·무소속 판정, 철 주괴 1개와 90골드 정산, 주괴 없는 수리와 개별 확률의 0·100% 및 공통 확률 복귀를 검사한다.
- 포로 탈출과 검문 발각을 0%와 100%로 고정하고 우회 시 기록 유지, 전투 시 한 번만 소비되는지 점검한다. NN01 미완료와 완료 상태를 각각 시험한다.
- 원본 넌루트 자생지를 갱신할 때는 python tools/terrain.py $data로 좌표를 다시 추출한다. NetworkTests의 --profile은 리버우드에서 화이트런으로 가는 도중 나짐 선택과 배치 좌표를 확인한다.
- 게임에서 여행 취소, 중간 하차, 정상 도착 뒤 지도를 다시 열어 표식과 조작 안내가 복원되는지 확인한다. 개별 확률을 저장하고 게임을 재시작한 뒤 값이 유지되는지 확인한다.
- 실제 게임에서는 [기획서](ENCOUNTERS.md)의 테스트 순서대로 모의 여행을 확인한다. 별도 저장본으로 전환해 NPC와 보상을 점검한다. 트롤은 레벨 21과 22에서 각각 일반 트롤과 설원 트롤이 나오는지 확인한다.

## 버튼과 커서 검증

tools/buttons.ps1로 대체 버튼 6종을 build/buttons에 생성한다. 배포 파일은 Interface/RoadsBetween/Textures/Buttons에 있다. RoadTests는 864개 조합에서 버튼과 문구를 합친 폭의 좌우 여백, 항목 간격, 긴 문구 처리와 단일 선택지의 중심을 확인한다. 패널 폭은 420·700·1060을 쓴다. 장치 전환, 미세 입력, 버튼이 없는 행과 화면 크기별 배치를 확인한다.

1. 도보 여행 미리보기, 진행, 정차, 사건 선택에서 커서가 사라지는지 확인한다. 마우스로 선택하고 취소한 뒤 일반 지도에서는 원래 커서가 돌아와야 한다. 콘솔이나 설정 창을 열었을 때도 확인한다.
2. 키보드 입력 후 E·R·Esc, 패드 입력 후 A·X·B 중 해당 상황의 버튼만 보여야 한다. 화면 비율과 지도 스킨에 따라 위치와 크기를 확인한다.
3. 버튼 PNG 파일을 교체하고 UI 다시 읽기를 시험한다. PNG 스킨을 끈 상태에서도 키를 구분할 수 있어야 한다.

## 0.9.0 선택형 사건 검증

원본 지형 분류표는 Skyrim.esm과 Dragonborn.esm이 있는 폴더를 지정해 `python tools/terrain.py $data`로 다시 만들 수 있다. 소스에 `src/terrain.hpp`가 들어 있어 일반 빌드에는 필요하지 않다. RoadTests는 선택과 후속 처리, 지불 가능 여부, 취소와 정산, 시간대, 조우 제한을 검사한다. `NetworkTests.exe --profile`은 실제 프로필 데이터에서 횡단 경로와 낮의 수리 사건을 점검한다.

1. 모의 여행을 켜고 1~116을 차례대로 고른다. 첫 선택과 후속 선택의 문구, 키, 시간, 비용, 결과를 확인한다. 모의 여행 전후의 위치, 물품과 시계가 같아야 한다.
2. 실제 여행은 별도 저장본으로 확인한다. 낮에 짐마차만 켜고 이야기 확률을 100%로 둔다. 철 주괴가 없는 상태, 보유한 상태, 취소, 도착 후의 금액을 비교한다.
3. 내전 중 포로 선택 뒤 저장하고 불러온다. 다음 검문에 반영되는지 확인한다. 폭우 중 다리를 우회할 때 기존 경로 앞부분과 도착지가 유지되는지 확인한다.
4. 상단과 드래곤은 실제 개체와 맞는지, 임시 사냥꾼과 사슴은 다음 여행 후 정리되는지 확인한다. 마지막에 모의 여행과 발생 확률을 원래대로 돌린다.

## 기존 기능 게임 내 검수 항목

1. SKSE 로그에서 메뉴 등록, 경로 데이터, 달력 연결을 확인한다. 프레임워크에서 모의 여행을 켜고 이전 구간 외의 두 야외 지점으로 출발, 취소, 도중 정차를 확인한다.
2. 별도 저장본에서 모의 여행을 끄고 사건을 모두 끈 뒤 일반 도착 위치와 경과 시간을 비교한다. 성문 출발, 자정을 넘는 장거리와 솔스타임도 각각 확인한다.
3. 한 번에 한 종류씩 강제 사건을 설정한다. 강도 인원과 AI, 회피 판정, 바닐라 지점의 WETrigger 로그와 퀘스트 반응, 지나가기 후 도착을 확인한다. 강제 설정은 원본 스토리 매니저의 조건을 우회하지 않는다.

4. 지도를 확대하거나 회전한 뒤 출발해 여행자 추적과 정차 시 화면 중심을 확인한다. 로그의 follow 항목은 네 구간에서 아이콘 위치와 카메라 보정량, 커서 숨김 상태를 기록한다. 선택창, 취소, 재출발에서 점선과 커서를 확인한다.
5. 짧은 구간과 4시간 이상의 경로에서 연출 시간, 실제 경과 시간, 인카운터 처리와 화면 하단 고정을 확인한다. 승마 중 지도 이동과 마부 대화는 기존 게임의 처리로 남아 있어야 한다.
6. 왼쪽 메뉴의 기본 설정, 인카운터, UI를 각각 열고 UI 색상과 불투명도를 변경해 저장한다. 다시 읽은 뒤 값과 다음 여행에서의 색상을 확인한다. PNG 색조를 흰색으로 되돌린 뒤 원본과 비교한다.
7. 개별 PNG 교체와 도형 모드를 확인한다. 설치본에는 SKSE 및 Interface 두 폴더만 있어야 한다.

8. 조우 후보가 충분한 장거리에서 상한 0, 1, 3을 각각 시험한다. 선택창에 횟수가 보이지 않는지, 로그에 기록된 횟수와 회피 이후 간격, 중간 정차와 조우 실패 시 위치를 확인한다.
9. 승마 지도 이동을 취소한 경우와 완주한 경우를 대조한다. 완료 이벤트 로그와 저장 후 재로딩, 설정한 게임 시간 전후에 승마 재시도, 말 교체, 도보 이동, 제한 해제를 확인한다. 이전 버전의 저장 파일에 RBHC 기록이 없으면 승마 제한 없이 시작한다.

10. 리프튼에서 솔리튜드까지 지도를 확대하고 장거리 이동한다. 출발·도착 마커가 화면 경계를 지날 때 경로가 유지되는지, 카메라 추적을 켜고 껐을 때 위치가 어긋나지 않는지 확인한다.
11. 승마 이동 직후 재시도하여 휴식 안내와 잔여 시각을 확인한다. 원본 `DLC2WE09`와 `DLC1WE07`의 진행 조건 전후로 다른 습격을 끄고 `road eligibility` 로그와 선택지를 대조한다. 원본 퀘스트를 강제로 진행시키지 않는다.

## 0.1.0-dev 변경 기록

최초 빌드에 기존 지도 확인 연동, 양방향 경로, 가상 여행 시계, 정차, 한 종류의 강도 조우와 회피, 게임 월드 시험 모드, 한국어와 영어, 진단 로그를 추가했다.
