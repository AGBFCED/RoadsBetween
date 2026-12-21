"""Generate the two UI dictionaries, native choice table and standalone Korean spec."""
from pathlib import Path
import re,sys
def emit(path,s):
    path=Path(path)
    if '--check' in sys.argv:
        assert path.read_text(encoding='utf8')==s,path
    else:path.write_text(s,encoding='utf8',newline='\n')
def pairs(lines):
    return dict(row.split(' ',1) for row in lines.splitlines())
intro="""# 길 위의 스카이림 0.16.0 · 신규 인카운터 65종

기존 15편에 16~80번을 더했다. 번호는 SKSE Menu Framework의 모의 여행과 같다. 같은 이야기는 한 여행에 한 번만 등장한다. 여행을 취소하거나 모의 여행을 끝내면 선택 결과는 저장되지 않는다.\n\n예를 들어 21번 보물상자를 자물쇠 따기 45인 캐릭터가 열면 기본 성공률은 65%다. 성공하면 락픽 하나를 쓰고 보급품과 40골드를 얻는다. 실패해도 락픽은 소모된다.

## 선택과 정산

- E, R, Esc 순으로 선택한다. 패드는 A, X, B에 대응한다. 물품이나 골드가 부족하면 해당 선택지는 비활성화된다. 내기는 판돈을 보유해야 한다. 결과에 적힌 금액은 순손익이다.
- 기술 판정의 성공률은 현재 기술 수치에 20을 더한 뒤 열병 보정을 적용해 5~95%로 제한한다. 54번에서 열병에 걸리면 게임 시간 12시간 동안 신규 이야기의 기술 판정 성공률이 10%p 낮아진다. 열병은 53번의 기도로도 해제된다. 수치가 적힌 고정 판정은 기술과 무관하다. 표기된 비용은 기본 비용이며 결과의 추가 시간은 여기에 더한다. 기술 판정에 성공하면 해당 기술 수련치가 1 오른다. 영감을 얻은 뒤 이번 여행에서 성공하면 2를 받는다.
- 소지품과 축복, 현상금은 실제 하차나 도착이 확인된 뒤 정산한다. 체력·매지카·지구력의 회복과 소모는 각각 가속과 감속으로 반영한다. 선택 결과로 세 수치를 직접 바꾸지 않는다. 무작위 보급품은 빵 2개, 하급 치유 물약 2개, 충전된 극소형 소울젬 1개, 드워븐 금속 주괴 2개 중 하나다.
- **가속과 감속**은 선택한 지점부터 남은 길에만 적용한다. 기본 이동 시간이 100분이면 가속 한 번에 90분, 감속 한 번에 110분이 걸린다. 지도 아이콘 속도는 각각 약 1.11배와 0.91배다. 이미 걸은 시간과 선택지에 표시된 행동 시간은 그대로다.
- 가속 한 단계는 이동 시간 비율을 10%p 낮추고 감속 한 단계는 10%p 높인다. 60번에서 25골드를 내면 두 단계 가속한다. 야영지 휴식과 응급 처치는 한 단계씩 가속한다. 서로 상쇄되며 저주를 포함해 70~130%로 제한한다. 젖은 옷은 한 번만 감속한다. 가속과 감속은 저주를 제외하고 이번 여행에만 적용한다. 도착 결산의 시간 변동은 실제로 이동한 구간의 기본 시간과 비교한 값으로, 행동에 쓴 시간도 포함한다.
- 지름길은 위 비율을 적용한 남은 이동 시간을 20% 줄이고 아이콘 속도를 1.25배로 높인다. 일반 습격 확률은 절반이다. 지름길끼리는 중복되지 않는다. 야영지 단서는 다음 적격 지점의 야영지를 우선한다.
- 현상금은 사건이 벌어진 관할에 반영한다. 현상금 납부는 소지금에서 차감하고 수배액을 줄인다. 감옥 이동이나 장물 압수는 없다. 유품, 통행증, 돌, 소포는 전용 퀘스트 아이템을 만들지 않고 SKSE 저장 기록으로 관리한다.
- 52번의 유적 단서는 경로 중간에서 가장 가까운 던전의 이름과 방향을 알려 준다. 보상과 지명은 실제 스카이림 데이터를 사용한다. 이야기에만 등장하는 대화 상대는 화면의 글로 표현한다. 사건에서 싸우게 되는 적은 안전한 지점에 새로 배치한다.

## 설정과 조작

SKSE Menu Framework의 인카운터 탭에서 사건 번호를 지정하거나 이전 사건과 다음 사건 버튼을 누른다. 1~80번은 사건별 스위치와 개별 확률, 대기 시간, 희귀도를 조절한다. 81~89번은 기존 일반 습격의 대기 시간과 희귀도, 90번은 바닐라 사건 공통 대기 시간이다. 네 분류의 비중은 이야기 공통 추첨에만 0~200%로 적용한다. 기본 가중치는 일반 8, 희귀 4, 매우 희귀 2, 전설 1이다. 후보가 하나뿐이면 기준 가중치 8에 비례해 등장 여부를 한 번 더 정한다. 전투 분류 외의 사건도 선택에 따라 전투로 이어질 수 있다.

이동 중에는 마우스 이동, 클릭, 휠로 지도를 조작할 수 없다. 정차는 R 또는 패드 X, 취소는 Esc 또는 패드 B다. 사건 화면에서 좌클릭, 가운데 클릭, 우클릭은 각각 E, R, Esc로 동작한다. UI 탭에서 결산 알림과 이동 중 효과 표기를 켜고 끈다. 직전 여행의 물품 변동은 기본 설정 탭에서 확인한다.

## 번호로 찾기

- 16~20 길 위의 이야기 · 여행자, 야영지, 행상인, 주머니, 묘비
- 21~32 기술 판정 · 자물쇠, 사냥, 제련, 마법, 대련과 협상
- 33~37 환경 · 산사태, 안개, 폭우, 잃어버린 짐, 풍경
- 38~42 범죄 · 수배, 절도, 배달, 도주와 위조
- 43~57 스카이림의 만남 · 신앙, 마법, 사냥꾼과 드웨머
- 58~71 상태와 소속 · 소지금, 체력, 질병, 진영과 명성
- 72~80 연쇄 사건 · 보답과 보복, 저주, 내기와 유품

## 이어지는 사건

- 16번 동행 → 다음 여행부터 강도 습격 때 73번. 19번 주머니 → 72번 반환. 기존 4번 짐마차 습격 → 74번 보복.
- 17번 또는 47번 검은 돌 → 75번 속삭임 → 76번 망령. 저주를 받아들이면 53번 제단에서 정화할 때까지 이번 여행의 남은 길과 다음 여행에서도 아이콘이 느려지고 이동 시간 비율이 10%p 오른다.
- 77번 내기 승리 → 78번 판돈 두 배. 79번 유품 수락 → 도시나 마을을 목적지로 삼은 다음 여행부터 80번.
- 40번에서 맡는 소포에는 40% 확률로 스쿠마가 들어 있다. 목적지까지 배달하면 100골드를 받는다. 중간에 내리면 약속은 남는다. 스쿠마가 든 소포는 다음에 실제 검사를 받을 때 압수되고 현상금이 40골드 오른다. 포로 수배 기록이 없고 적군 소속을 직접 밝힐 상황이 아니면 E로 통행증을 낼 수 있다. 42번은 화술 판정에 실패하면 현상금이 40골드 오른다. 68번 면제증은 확정 통과다.
- 후속 사건도 활성화, 장소, 조우 한도와 대기 시간의 영향을 받는다. 희귀도와 분류 비중, 최근 기록은 공통 추첨에 적용한다. 개별 확률은 먼저 판정한다. 대기 시간은 다음 여행부터 판정하며 각 사건의 기본값은 72시간이다. 0~720시간 중에서 설정하며 0은 대기 해제다. 같은 여행에서 같은 이야기는 반복하지 않는다. 일반 습격은 같은 여행에서 다시 발생할 수 있다. 최근 7일 이내에 겪은 사건은 공통 추첨 비중이 절반이 된다.
"""
events="""lostHiker open P1|길을 잃은 여행자/Lost traveller|거꾸로 든 지도 위로 길을 묻는 손가락이 떨린다./A traveller with an upside-down map asks for directions.|갈림길마다 바위와 표지판을 맞춰 본다./You match the rocks to the signposts.|목적지까지 동행한다/Walk together:30 - escort|지도를 살핀다/Study the map:5 55 shortcut!lost
coldCamp camp P1|버려진 야영지/Abandoned camp|모닥불에 아직 온기가 남아 있다. 발자국은 한쪽으로만 이어진다./The ashes are warm. All the tracks lead out.|장작이 무너지며 불씨가 한 번 더 빛난다./A log falls and the embers flare.|짐을 수색한다/Search packs:10 sneak loot,stone!bandits|불가에서 쉰다/Rest by the fire:60 - refresh
greyDealer open C2|수상한 행상인/Shady peddler|행상인이 허리춤에서 봉인한 꾸러미를 꺼낸다./A peddler offers a sealed bundle.|봉랍에는 두 가문의 문장이 겹쳐 찍혀 있다./Two seals overlap in the wax.|100골드로 산다/Buy for 100:0 - g-100,loot|값을 깎는다/Haggle for 60:5 speech g-60,loot!refuse|출처를 추궁한다/Question the source:5 speech stolen!fled|거절한다/Decline:0 - pass
loosePurse noPurse P1|떨어진 동전 주머니/Lost purse|마른 풀 사이에 주머니가 걸렸다. 매듭에 이름이 수놓여 있다./A name is sewn into the knot of a lost purse.|가장 가까운 길손에게 수놓은 이름을 묻는다./You ask passersby about the name.|주머니를 챙긴다/Pocket it:0 - purse|주인을 찾아본다/Find its owner:20 60 g40!charity
oldStone grave P2|길가의 묘비/Roadside grave|글자는 닳았고 꽃 한 송이만 남았다./Only a wilted flower remains above the worn inscription.|이끼를 걷자 방패 모양의 문장이 드러난다./Moss gives way to a shield crest.|산악꽃을 바친다/Offer a mountain flower:0 - bloom-1,arkay|잠시 묵념한다/Pay respects:10 - refresh|무덤을 판다/Dig up the grave:15 55 gem!ghost
lockbox open P1|잠긴 보물상자/Locked coffer|묵직한 상자에 자물쇠 하나가 매달려 있다./A single lock guards a heavy coffer.|걸쇠가 걸리는 지점에서 손을 멈춘다./You pause at the catch.|락픽 1개로 연다/Pick the lock:10 lock pick-1,loot,g40!pick-1,broken|뚜껑을 비튼다/Pry it open:20 heavy g25!fatigue
logJam wood E1|길을 막은 통나무/Fallen trunk|벼락 맞은 나무가 길을 가로질러 누웠다./A lightning-struck tree blocks the road.|껍질 아래 벌어진 틈을 따라 쐐기를 박는다./A wedge bites into the split wood.|한 번에 쪼갠다/Split the trunk:5 heavy clear!slow|가지를 잘라낸다/Cut branches:25 - clear|돌아간다/Go around:35 - detour
toxicRing woodland E1|독버섯 군락/Poisonous ring|이끼를 뚫고 독버섯이 둥글게 솟았다./A ring of mushrooms grows in wet moss.|버섯을 뒤집어 주름의 색을 가린다./You inspect the gills under each cap.|독성 재료를 고른다/Identify toxins:10 alchemy cap2,pod1!fatigue|가장자리만 딴다/Harvest the edge:5 - cap1
deerRun woodland P1|사냥감 발견/Deer in the brush|풀숲 사이로 사슴의 흰 꼬리가 보인다./A white tail flickers in the brush.|바람이 바뀌기 전에 사슴을 따라붙는다./You close in before the wind turns.|활을 쏜다/Take a shot:15 archery hide1,meat2!fled|흔적을 관찰한다/Learn its trail:10 - warn
bentAxle road P1|휘어진 수레 축/Bent axle|짐꾼이 망치로 축을 두드릴수록 바퀴가 더 기운다./Each blow bends a porter's axle further.|달군 축을 평평한 돌 위에 올린다./You brace the hot axle on a stone.|축을 곧게 편다/Straighten the axle:10 smith g85!slow,g25|짐을 나눠 든다/Carry part of the load:35 - g35
runeCircle open E2|정체불명의 마법진/Runic circle|원을 이룬 룬들이 심장처럼 박동한다./A ring of runes pulses like a heartbeat.|룬 사이에서 푸른 빛 한 줄기를 끌어낸다./You draw out a thread of blue light.|마력을 추출한다/Draw power:10 enchant gem!fatigue|룬을 베껴 둔다/Copy the runes:15 - insight
fieldMedic road P2|부상당한 병사/Wounded soldier|병사가 피 묻은 장갑으로 화살촉을 감싸 쥐고 있다./A soldier grips an arrowhead in a bloody glove.|화살촉을 뽑을 때 병사가 이를 악문다./The soldier grits his teeth as the arrow comes out.|회복 주문을 쓴다/Cast a healing spell:5 restore fatigue,g65!fatigue,slow|붕대를 감는다/Bandage the wound:25 - g20
trailSigns open E1|수상한 발자국/Second set of tracks|여럿이 길 양편으로 흩어진 흔적이 보인다./Footprints split on either side of the road.|바닥에 손을 대고 흙의 온기를 확인한다./You feel the earth for warmth.|몰래 정찰한다/Scout ahead:10 sneak warn!danger|흔적을 지운다/Hide your tracks:15 - safe
bladeTutor battle B2|떠돌이 검객/Wandering fencer|검객이 칼집으로 땅에 원을 그린다. "한 수 겨루겠나?"/A fencer draws a circle. "Care for a bout?"|서로의 발을 보며 원을 한 바퀴 돈다./You circle, each watching the other move.|목검으로 대련한다/Spar with wood:15 light g35,insight!fatigue|진검 승부를 택한다/Draw steel:0 - duel
tollFraud road C1|가짜 통행세 징수원/False toll keeper|낯선 인장이 찍힌 징수장을 들이밀며 30골드를 요구한다./A dubious seal backs a demand for 30 gold.|징수장의 잉크를 문지르자 손끝이 검게 물든다./The ink on the writ stains your thumb.|허점을 지적한다/Expose the fraud:5 speech g30!slow|30골드를 낸다/Pay 30:0 - g-30|숲길로 돌아간다/Take a side trail:20 - detour
ruinedIdol open E2|무너진 석상/Broken idol|돌로 만든 손 아래에 작은 쇠상자가 끼어 있다./A stone hand pins a small case to the ground.|균열 사이로 마력을 흘려 넣는다./Magic runs through the cracks.|변이 마법으로 들어 올린다/Lift with Alteration:5 alter loot!fatigue|땅을 파낸다/Dig it free:30 - g35
fearfulWalker open P1|불안에 떠는 여행자/Panicked walker|길손은 자꾸 빈 수풀을 가리킨다./A shaking traveller keeps pointing into empty brush.|길손이 숨을 고르고 방금 본 일을 털어놓는다./The traveller slows their breathing and starts to speak.|안정 주문을 쓴다/Calm with Illusion:5 illusion warn!fled|이야기를 들어 준다/Listen:20 - refresh
rockfall mountain E2|산사태/Rockslide|산비탈이 주저앉아 앞길을 덮었다./A slope has collapsed across the road.|작은 돌부터 치우며 디딜 곳을 찾는다./You clear loose stones for a foothold.|바위를 치운다/Clear the rubble:45 - clear|비탈을 넘는다/Climb across:10 heavy clear!fatigue|다른 길을 찾는다/Find a detour:0 - reroute
mistBank mist E1|짙은 안개/Dense fog|앞사람의 발소리만 들리고 모습은 보이지 않는다./You hear footsteps without seeing their owner.|바람이 골짜기 안개를 조금씩 밀어낸다./Wind pushes mist along the hollow.|안개가 걷히길 기다린다/Wait it out:60 - clear|그대로 간다/Press on:0 - danger|횃불을 켠다/Light a torch:0 - torch-1,safe
cloudburst rain E1|갑작스러운 폭우/Cloudburst|빗소리가 거세져 뒤에서 오는 발소리도 묻힌다./Rain drowns out the footsteps behind you.|바위 틈에서 빗물이 쏟아진다./Water pours through the rocks.|비를 피한다/Take shelter:30 - clear|강행군한다/March on:0 - drenched,fatigue|야영지를 찾는다/Seek a camp:15 60 campLead!fatigue
tornPack money E1|풀어진 짐끈/Torn strap|찰랑이던 동전 소리가 끊겼다. 주머니가 비었다./The jingling stops. A pocket hangs empty.|돌 틈에 박힌 동전을 하나씩 주워 담는다./You retrieve coins from the gravel.|되돌아간다/Retrace steps:30 - found|주변만 찾는다/Search nearby:10 65 found!g-15|포기한다/Accept the loss:0 - g-15
skyVista clearSky P1|구름 사이의 햇살/Break in the clouds|발아래 드리운 구름 그림자가 천천히 움직인다./Cloud shadows drift over the valley below.|먼 산의 능선을 손가락으로 따라 그린다./You trace distant peaks with a finger.|풍경을 감상한다/Enjoy the view:15 - insight|이곳에 내린다/Stop here:0 - land
bountyMan bounty C2|현상금 사냥꾼/Bounty hunter|누군가 수배지 속 얼굴과 당신을 번갈아 본다./A hunter compares you to a wanted poster.|사냥꾼의 손이 칼자루 위에서 맴돈다./A hand hovers over the sword hilt.|현상금을 낸다/Settle the bounty:0 - pay|협상한다/Negotiate:5 speech discount!hunters|도망친다/Flee:10 sneak escaped!hunters|싸운다/Fight:0 - hunters
partner crime C2|도둑의 제안/A thief's offer|도둑이 상인의 가방을 가리킨다. "반씩 나누지."/A thief points to a satchel. "Half each."|도둑이 손가락으로 셋을 센다./The thief counts to three.|가담한다/Join in:10 sneak g140!fine|도둑을 붙잡는다/Catch the thief:10 light g65!fled|도둑의 주머니를 턴다/Pick the thief:5 pocket g55!fine|무시한다/Walk away:0 - pass
sealedParcel noParcel C2|수상한 소포/Sealed parcel|가면 쓴 여자가 목적지에서 100골드를 받으라고 한다./A masked woman promises 100 gold at your destination.|겹겹의 천 아래에서 유리병이 부딪친다./Glass clinks beneath layers of cloth.|배달을 맡는다/Carry it:0 - parcel|봉인을 뜯는다/Break the seal:5 - loot
runaway criminal C2|도망치는 범죄자/Fugitive|수갑이 끊어진 남자가 수풀을 가리키며 쉿 소리를 낸다./A man in broken cuffs gestures for silence.|추격대의 횃불이 길모퉁이를 비춘다./Torches sweep around the bend.|숨겨 준다/Hide him:5 - g45|위치를 알린다/Point him out:0 - discount|직접 붙잡는다/Make the arrest:10 speech g80!duel|관여하지 않는다/Stay out:0 - pass
forgedPass noPass C2|위조된 통행증/Forged papers|서기관이 아직 마르지 않은 통행증을 내민다./A clerk offers a pass with wet ink.|진짜 인장과 다른 부분을 찾는다./You check the seal for flaws.|40골드로 산다/Buy for 40:0 - g-40,forged|인장을 검토한다/Inspect the seal:10 speech g20!fled|경비병에게 신고한다/Report it:15 - g30
boaster road P1|허풍쟁이 모험가/Tall tales|"용의 이빨? 맨손으로 뽑았지!" 그가 늑대 송곳니를 자랑한다./"Pulled it from a dragon!" He holds up a wolf fang.|용은 이야기 속에서 점점 더 커진다./The dragon grows with every telling.|맞장구친다/Play along:10 - refresh|더 큰 허풍을 친다/Outdo him:5 speech g20!refuse
aleBet road P1|술에 취한 노드/Drunken Nord|노드가 벌꿀주 두 병과 판돈 20골드를 내려놓는다./A Nord sets down two bottles and a 20-gold stake.|한 병을 비우고 두 번째 병을 바라본다./One bottle down. One to go.|20골드를 건다/Bet 20:15 50 g20!g-20,fatigue|물만 마신다/Drink water:5 - refresh
talosWay mainland P2|탈로스 신도/Talos pilgrim|낡은 아뮬렛을 쥔 순례자가 함께 기도하자고 한다./A pilgrim with a worn amulet invites you to pray.|아홉 신의 이름이 바람을 타고 흩어진다./The names of the Nine drift away.|함께 기도한다/Pray together:10 - talos|10골드를 기부한다/Give 10:0 - g-10,charity
justiciar patrol B3|탈모어 순찰대/Thalmor patrol|심문관이 탈로스를 섬기는지 묻는다./A Justiciar demands to know if you worship Talos.|심문관의 눈이 목덜미에 머문다./The Justiciar studies your neck.|질문을 돌린다/Deflect:5 speech escaped!thalmor|신앙을 밝힌다/Profess faith:0 - thalmor|순찰대를 피해 간다/Go around:30 - detour
darkRelic noStone E4|데이드릭 유물/Daedric relic|검은 돌이 속삭인다. "금화와 네 꿈을 바꾸자."/A black stone whispers. "Gold for your dreams."|손바닥에 남은 문양이 뜨겁게 달아오른다./A sigil burns in your palm.|거래한다/Accept:0 - g125,stone|봉인한다/Seal it:20 enchant gem!fatigue
songRoad road P1|떠돌이 음유시인/Wandering bard|류트 줄을 고르던 음유시인이 노래 한 곡을 청한다./A bard tunes a lute and takes requests.|노랫말에 매복하기 좋은 고갯길이 나온다./The verse names a dangerous pass.|10골드로 소문을 듣는다/Pay 10 for news:10 - g-10,warn|함께 노래한다/Sing along:10 speech g20!refresh
addict road P2|스쿠마 중독자/Skooma addict|길손이 떨리는 손을 내민다. "스쿠마 한 병만 주시오. 한 병이면 돼요."/A traveller holds out a trembling hand. "One bottle of skooma. Just one."|길손이 손을 내민다./The traveller holds out a hand.|스쿠마를 준다/Give skooma:0 - skooma-1|10골드를 건넨다/Give 10:0 - g-10|지나친다/Move on:0 - pass
testMage open E2|떠돌이 마법사/Wandering mage|마법사가 보수를 약속하며 원 안에 서 달라고 한다./A mage offers coin if you stand in a circle.|마법사가 마지막 음절을 잘못 읽은 듯하다./The final syllable sounds wrong.|실험에 참가한다/Volunteer:15 65 g90,insight!g30,fatigue|주문을 고쳐 준다/Correct the spell:10 alter g55!refuse
scrapHeap open E2|드웨머 잔해/Dwemer debris|무너진 벽틈에서 황동 톱니가 돌아간다./A brass cog still turns in the rubble.|손가락 사이로 검은 기름이 흐른다./Black oil runs between your fingers.|부품을 떼어낸다/Salvage:15 - ingot1,oil1|동력원을 꺼낸다/Remove the core:10 enchant gem,oil1!fatigue
lastDiary ruins P2|죽은 모험가의 일기/Last journal|피 묻은 책갈피에 유적 입구가 그려져 있다./A bloodstained page shows a ruin entrance.|일기 속 지형과 주변 능선을 대조한다./You match the sketch to the ridgeline.|위치를 파악한다/Locate the ruin:10 - clue,warn|남은 물자를 챙긴다/Take supplies:5 - pick2,bread1
wayShrine open P2|길가의 제단/Roadside shrine|작은 제단에 세 신의 문양이 새겨져 있다./Three divine symbols share one altar.|먼지를 닦아 내자 문양이 희미하게 빛난다./The cleaned carvings gleam.|키나레스에게 기도한다/Pray to Kynareth:10 - kyne|제니타르에게 기도한다/Pray to Zenithar:10 - zenithar|저주를 정화한다/Cleanse the curse:15 - cleanse|지나친다/Pass:0 - pass
bitten night B2|뱀파이어의 희생자/Bite marks|길손의 목에 두 개의 작은 상처가 보인다./Two small wounds mark a traveller's neck.|빛을 피해 떨던 길손이 손을 내민다./The traveller reaches out from the shade.|질병 치료 물약을 준다/Give a cure:5 - cure-1,charity|맨손으로 치료한다/Treat by hand:15 restore g40!infection,fatigue
wolfProbe patrol B2|늑대인간 사냥꾼/Beast hunters|은검을 든 사냥꾼이 냄새를 맡으며 다가온다./A hunter with a silver sword sniffs the air.|사냥개가 발치에서 낮게 으르렁거린다./A hound growls at your heels.|조사에 응한다/Submit:5 - inspect|냄새를 감춘다/Hide your scent:10 alchemy escaped!inspect|멀리 돌아간다/Take a wide detour:30 - detour
scholar open P2|대학 연구원/College researcher|견습생이 시료를 모두 쏟았다며 도움을 청한다./An apprentice spilled the samples and asks for help.|견습생이 새 병에 번호를 적는다./The apprentice labels fresh vials.|충전된 극소형 소울젬을 준다/Give a filled petty gem:5 - soul-1,g65|데스벨을 준다/Give a deathbell:5 - flower-1,g25
clockwork battle B3|고장 난 드웨머 기계/Broken automaton|황동 거미의 다리에 작은 돌이 끼었다./A pebble jams a brass spider's leg.|거미의 눈에 푸른 불이 들어온다./A blue light appears in the spider's eye.|수리한다/Repair it:20 smith gem,ingot1!spider|분해한다/Dismantle:15 - oil1,ingot1|작동시킨다/Activate:0 40 loot!spider|지나친다/Pass:0 - pass
richMark rich B2|거물만 노리는 강도/Highway professionals|강도들이 당신의 묵직한 지갑을 알아봤다./The robbers have spotted your heavy purse.|강도들이 서로 눈빛을 주고받는다./The robbers exchange glances.|미끼 지갑을 던진다/Throw 100 gold:0 - g-100,escaped|몰래 빠진다/Slip away:5 sneak escaped!bandits|맞선다/Fight:0 - bandits
alms poor P1|자비로운 순례자/Generous pilgrim|주머니가 가벼워 보였는지 빵을 반으로 나눠 준다./A pilgrim offers half a loaf and a few coins.|따뜻한 빵을 나누며 고향 이야기를 한다./You share bread and stories of home.|도움을 받는다/Accept help:5 - bread1,g25|빵만 받는다/Take only bread:5 - bread1,refresh
lowHealer injured P1|길 위의 치료사/Road healer|치료사가 당신의 비틀거리는 걸음을 알아본다./A healer notices your unsteady gait.|깨끗한 천으로 상처를 덮는다./Fresh linen covers your wound.|25골드로 치료받는다/Pay 25:10 - g-25,revive|응급 처치만 받는다/Accept first aid:5 - refresh
sickness ill P1|약을 달이는 약초상/Herbalist|약초상이 기침 소리를 듣고 걸음을 멈춘다./A herbalist stops at the sound of coughing.|작은 솥에서 쓴 냄새가 올라온다./A bitter smell rises from the pot.|물약을 30골드에 산다/Buy a cure for 30:5 - g-30,cure1|직접 달인다/Brew a cure:20 alchemy cure1!lost
bigWrit notorious B2|전문 추적대/Elite bounty hunters|수배지를 든 추적대가 퇴로를 막는다./Veteran hunters surround you with a warrant.|추적대장이 수배지의 인장을 확인한다./Their leader checks the seal.|전액 납부한다/Pay in full:0 - pay|추적을 따돌린다/Lose the hunters:10 sneak escaped!hunters|맞선다/Fight:0 - hunters
fence thieves C2|길드의 장물 거래/Guild fence|길드 표식이 새겨진 나무 아래 거래상이 기다린다./A fence waits below a guild mark.|서로의 암호를 확인하고 짐을 바꾼다./You trade passwords and bundles.|50골드로 장물을 산다/Buy for 50:5 - g-50,loot|거래를 주선한다/Arrange a sale:10 speech g75!fled
blackNote brotherhood C3|검은 손의 의뢰/Black Hand contract|손바닥 자국 아래 도망친 밀고자의 얼굴이 그려져 있다./A black hand marks a sketch of a fleeing informant.|밀고자의 등불이 언덕 너머로 사라진다./The informant's lantern crests a hill.|은밀히 의뢰를 수행한다/Take the contract:30 sneak g180!duel|밀고자를 피신시킨다/Spare the informant:15 - warn
shieldHunt companion B2|동료 전사의 사냥/Shield-sibling hunt|동료가 곰 발자국 옆에서 당신을 기다린다./A shield-sibling waits beside bear tracks.|나뭇가지 사이로 거대한 등이 보인다./A hulking shape moves between the trees.|함께 사냥한다/Hunt together:20 archery pelt1,g50!bear|곰과 맞선다/Face the bear:0 - bear
fieldStudy college P2|대학의 현장 조사/Field study|대학 인장이 찍힌 관측 도구가 길 옆에 놓여 있다./A College survey frame stands by the trail.|관측 도구의 바늘이 북쪽을 가리킨다./The needle swings north.|마력을 측정한다/Measure magic:20 enchant gem,g45!fatigue|기록을 정리한다/Sort notes:15 - g30
admirer dragonborn P2|드래곤본을 알아본 시민/An admirer|아이와 부모가 드래곤본 이야기를 들려 달라고 한다./A family asks the Dragonborn for a story.|아이가 나뭇가지로 용을 그린다./A child draws a dragon with a twig.|이야기를 들려준다/Tell a story:15 - insight|짧게 인사한다/Greet them:0 - refresh
titleGuard thane P2|근위병의 예우/Thane's escort|경비병이 작위를 알아보고 길을 열어 준다./A guard recognises your title.|경비병이 통행증에 밀랍 인장을 찍는다./The guard stamps a safe conduct.|검문 면제증을 받는다/Accept a pass:5 - passSeal|길 안내를 청한다/Ask directions:10 - shortcut
sunHunters vampire B3|던가드 사냥꾼/Dawnguard hunters|쇠뇌가 당신을 겨눈다. "햇빛이 두렵나?"/A crossbow follows you. "Afraid of daylight?"|쇠뇌 시위가 당겨지는 소리가 들린다./A crossbow string creaks.|그림자 속으로 숨는다/Hide:5 sneak escaped!dawn|싸운다/Fight:0 - dawn|먼 길로 우회한다/Take the long way:45 - detour
silverBlade beast B3|실버 핸드/Silver Hand|은빛 도끼를 든 사냥꾼들이 퇴로를 끊는다./Hunters with silver axes cut off your retreat.|은빛 날이 달빛을 튕겨 낸다./Light flashes off silver blades.|흔적을 지운다/Mask your trail:10 alchemy escaped!silver|맞선다/Fight:0 - silver|우회한다/Detour:45 - detour
highDuel veteran B4|명성을 좇는 도전자/Challenger|흉터투성이 전사가 명성을 걸고 도전한다./A scarred veteran challenges your reputation.|검을 맞댄 채 상대의 중심을 읽는다./Blades meet as you test their balance.|명예 대련을 한다/Spar:20 light g95,insight!fatigue|결투를 받아들인다/Duel:0 - duel|도전을 거절한다/Decline:0 - pass
ownerPurse purseDue P2|주머니의 주인/The rightful owner|주인이 매듭에 새긴 이름을 읊는다./The stranger recites the name stitched into the knot.|주인이 주머니를 열어 동전을 센다./The owner counts the coins.|전액 돌려준다/Return the full amount:5 - refund|모른 척한다/Deny it:0 - keep
oldFriend ally P1|은혜를 갚는 길손/A debt repaid|강도가 활을 겨눈 순간 익숙한 목소리가 샛길을 알려 준다./As bows rise, a familiar voice calls from a side path.|길손이 수풀을 젖히고 빠져나갈 틈을 보여 준다./Your friend holds back the branches.|도움을 받는다/Follow your friend:5 - rescued|직접 막는다/Stand your ground:0 - bandits
tradeDebt revenge C2|상단의 복수/Caravan reprisal|부서진 수레 문장을 단 용병들이 배상을 요구한다./Mercenaries wearing a broken-wheel badge demand payment.|용병 대장이 계약서를 접는다./The captain folds the contract.|150골드를 배상한다/Pay 150:0 - g-150|협상한다/Negotiate:10 speech escaped!hunters|싸운다/Fight:0 - hunters
whispers haunted E2|잠들지 않는 돌/Whispering stone|짐 속의 돌에서 당신과 똑같은 목소리가 들린다./A stone in your pack whispers in your own voice.|목소리가 끊기자 등 뒤의 발소리가 더 선명해진다./The whisper stops. Footsteps remain.|목소리를 따라간다/Follow it:15 - g45,curse|천으로 감싼다/Wrap it:5 - curse
shadeHunt cursed B3|망령의 추격/Relentless shade|무너진 제단에 돌을 올리자 그림자가 다가온다./A shadow approaches as the stone touches a ruined altar.|돌의 균열이 제단 전체로 번진다./Cracks spread across the altar.|정화한다/Purify:20 - cleanse,arkay|저주를 받아들인다/Embrace it:0 - darkGift,g100|망령과 싸운다/Fight:0 - cleanse,ghost
diceGame noDice P2|떠돌이 도박꾼/Travelling gambler|도박꾼이 잔 밑에 주사위를 숨긴다./A gambler conceals dice under a cup.|잔이 멎고 주사위 하나가 탁자 끝에서 돈다./One die spins on the edge of the table.|30골드를 건다/Wager 30:10 50 g30,rematch!g-30|눈속임을 살핀다/Check the dice:5 sneak g15!refuse
diceAgain diceDue C2|두 배의 판돈/Double stakes|지난번 도박꾼이 금이 간 주사위를 또 꺼낸다./The same gambler produces a cracked die.|주사위 안에서 납이 흔들린다./Lead rattles inside the die.|60골드를 건다/Wager 60:10 40 g60!g-60|속임수를 밝힌다/Expose the trick:5 speech g40!fled
dyingWish noRelic P3|죽어가는 모험가/Final request|마지막 숨을 모아 반지를 가족에게 전해 달라고 한다./A dying adventurer asks you to return a ring.|반지를 싸며 가족의 이름을 되뇐다./You repeat the family name as you wrap the ring.|부탁을 받아들인다/Accept the ring:10 - ring|곁을 지킨다/Stay until the end:20 - refresh
kinRing family P1|기다리던 유족/Waiting family|도시로 향하는 수레에서 반지와 같은 문장을 발견한다./A family crest matches the ring on a city-bound cart.|유족이 반지 안쪽의 글씨를 읽는다./The family recognises the engraving.|유품을 돌려준다/Return the ring:10 - g80,charity|반지를 팔았다고 둘러댄다/Lie and sell it:5 - g120"""
gates=pairs("""open 일반 정차 지점
camp 야외 정차 지점
noPurse 주머니 반환 기록이 없을 때
grave 무덤 인근 또는 외딴 길
wood 숲이나 도로
woodland 숲 또는 외딴 길
road 도로
battle 정차 지점
mountain 산길 또는 고갯길
mist 흐린 날 또는 새벽 4~8시
rain 비 오는 날
money 15골드 이상 보유
clearSky 맑은 날
bounty 관할 영지에 현상금이 있을 때
crime 관할이 있는 길
noParcel 배달 중인 소포가 없을 때
criminal 현지 현상금이 있을 때
noPass 위조 통행증이 없고 내전이 진행 중일 때
mainland 스카이림 본토
patrol 본토 전투 지점
noStone 검은 돌과 저주가 없을 때
ruins 근처에 위치를 알려줄 수 있는 던전이 있을 때
night 오후 8시부터 오전 5시 전까지
rich 10000골드 이상 보유
poor 100골드 미만 보유
injured 체력 30% 미만
ill 질병 효과가 있을 때
notorious 현지 현상금 1000골드 이상
thieves 도둑 길드 소속
brotherhood 다크 브라더후드 소속
companion 컴패니언 소속
college 윈터홀드 대학 소속
dragonborn 드래곤의 준동 완료
thane 영주 작위 퀘스트 완료 후 내전 중
vampire 흡혈귀이며 던가드 배치 가능
beast 늑대인간
veteran 레벨 40 이상
purseDue 이전에 떨어진 주머니를 챙겼을 때
ally 길 잃은 여행자를 도운 뒤 강도에게 습격당할 때
revenge 짐마차를 습격한 다음 여행부터
haunted 야영지나 데이드릭 유물에서 검은 돌을 얻은 뒤
cursed 돌의 속삭임을 들은 다음 여행부터
noDice 재대결 기록 없이 30골드 이상 보유
diceDue 첫 내기 승리 후 60골드 이상 보유
noRelic 전달 중인 유품이 없을 때
family 유품을 맡고 도시나 마을로 향하는 다음 여정""")
effects=pairs("""escort 동행 보수 50~100골드/Escort fee 50-100 gold
shortcut 남은 구간 지름길/Shortcut ahead
lost 단서를 놓쳤다/Trail lost
loot 무작위 보급품/Random supplies
stone 검은 돌 획득/Black stone
bandits 강도 3~5명/Bandits
refuse 제안을 거절당했다/Offer refused
stolen 장물 회수, 35골드/Recovered goods, 35 gold
fled 상대가 달아났다/The target fled
pass 길을 계속 걷는다/Move on
purse 30~150골드와 주인의 흔적/30-150 gold and a name
charity 자애의 선물/Gift of Charity
arkay 아케이의 축복/Blessing of Arkay
refresh 아이콘 가속, 남은 이동 시간 -10%p/Faster travel, time -10 pp
revive 아이콘 가속 2단계, 남은 이동 시간 -20%p/Faster travel, time -20 pp
fatigue 아이콘 감속, 남은 이동 시간 +10%p/Slower travel, time +10 pp
gem 충전된 극소형 소울젬 1개/Filled petty soul gem
ghost 망령 마법사 1명/Ghost wizard
broken 락픽이 부러졌다/Pick broken
clear 길이 열렸다/Road cleared
slow 25분 추가/25 more minutes
detour 우회 완료/Detour complete
warn 일반 습격 지점 1회 건너뜀/Skip one ambush site
insight 이번 여행 기술 수련 보너스/Extra training this trip
danger 다음 일반 습격 판정 2회 중 하나라도 성공하면 조우/Two rolls at next ambush site
safe 다음 일반 습격 위험 절반/Half risk at next ambush site
duel 결투 상대 1명/One duelist
reroute 새 경로로 우회/Follow a new route
drenched 젖은 옷/Soaked
campLead 다음 야영지 단서/Camp lead
found 잃은 짐을 되찾았다/Pack recovered
land 현장 하차/Stop here
pay 현지 현상금 전액 납부/Pay local bounty in full
discount 현지 현상금 최대 50 감소/Reduce local bounty by up to 50
hunters 용병 3명/Mercenaries
escaped 추적을 벗어났다/You escaped
fine 현지 현상금 +40/Local bounty +40
parcel 목적지 배달 약속/Delivery pending
forged 위조 통행증 1회/Forged pass
talos 탈로스의 축복/Blessing of Talos
thalmor 탈모어 3명/Three Thalmor
clue 가까운 유적 이름과 방향/Ruin and bearing
kyne 키나레스의 축복/Blessing of Kynareth
zenithar 제니타르의 축복/Blessing of Zenithar
cleanse 검은 돌과 저주 제거/Remove the stone and curse
infection 열병 12시간/Fever for 12 hours
inspect 늑대인간이면 실버 핸드, 그 외 통과/Silver Hand if lycanthrope, otherwise clear
spider 드웨머 거미 1기/Dwarven spider
bear 곰 1마리/Bear
passSeal 다음 검문 면제/Skip next inspection
dawn 던가드 3명/Dawnguard
silver 실버 핸드 3명/Silver Hand
refund 주운 금액 전액 반환/Return the purse
keep 주머니를 갖는다/Keep the purse
rescued 강도 습격 회피/Ambush avoided
curse 망령의 추적 시작/Haunted
darkGift 저주로 정화 전까지 감속, 이동 시간 +10%p/Curse slows travel until cleansed, time +10 pp
rematch 재대결 약속/Rematch pending
ring 유품 전달 약속/Heirloom pending""")
items=pairs("""g 골드/Gold
potion 하급 치유 물약/Minor healing
torch 횃불/Torch
iron 철 주괴/Iron ingot
flower 데스벨/Deathbell
pod 늪지 곰팡이 꼬투리/Swamp pod
root 넌루트/Nirnroot
redRoot 붉은 넌루트/Crimson nirnroot
bloom 푸른 산악꽃/Blue mountain flower
pick 락픽/Lockpick
cap 독버섯/Mushroom
hide 사슴 가죽/Deer hide
meat 사슴고기/Venison
bread 빵/Bread
soul 충전 극소형 소울젬/Filled petty soul gem
cure 질병 치료 물약/Cure disease
skooma 스쿠마/Skooma
ingot 드워븐 금속 주괴/Dwarven ingot
oil 드워븐 기름/Dwarven oil
pelt 곰 가죽/Bear pelt""")
skills=pairs("""sneak 은신
heavy 양손무기
light 한손무기
alchemy 연금술
archery 궁술
lock 자물쇠 따기
enchant 마법부여
smith 제련
alter 변이마법
restore 회복마법
illusion 환영마법
speech 화술
pocket 소매치기""")
extra=pairs("""moreRoad 다른 선택/More options
roadReturn 이전 선택지/Back
roadPray 기도한다/Pray
roadFast 가속/Faster
roadSlower 감속/Slower
roadFever 열병 (기술 판정 -10%p)/Fever (-10 points)
roadPrev 이전 사건/Previous story
roadNext 다음 사건/Next story
roadNeed 자원 또는 조건 부족/Requirements unmet
roadSuccess 성공/Success
roadMiss 실패/Failure
roadArrive 여행 결산/Journey report
roadGoods 물품 변화/Items
roadHours 재등장 대기 (시간)/Cooldown (hours)
roadGrade 희귀도/Rarity
roadGrade0 일반/Common
roadGrade1 희귀/Uncommon
roadGrade2 매우 희귀/Rare
roadGrade3 전설/Legendary
roadInfo 1-80 이야기, 81-89 일반 습격, 90 바닐라. 0시간은 대기 해제입니다./1-80 stories, 81-89 attacks, 90 vanilla. Zero disables the cooldown.
roadRecent 최근 사건 비중 감소/Reduce recent repeats
roadSummary 도착 시 여행 결산/Show arrival summary
roadEffects 여행 중 효과 표시/Show journey effects
roadChains 후속 사건 활성화/Enable follow-ups
roadPage 사건 번호/Encounter number
roadCombat 전투 비중/Combat weight
roadPeace 평화 비중/Peaceful weight
roadCrime 범죄 비중/Crime weight
roadWild 환경 비중/Environment weight
roadMore 세부 설정/Details
roadRisk 경계 강화/Exposure
roadGuard 경계 중/Guarded
roadWet 젖은 옷/Soaked
roadFocus 영감/Inspired
roadHaunt 저주/Curse
roadLead 야영지 단서/Camp lead
roadMail 소포/Parcel
roadKin 유품/Heirloom
roadPass 통행증/Pass
roadTrip 지름길/Shortcut
roadCamp 다음 야영지에서 쉴 수 있다./You spot a camp ahead.
roadCount 조우/Encounters
roadDelay 시간 변동/Time change
roadLost 소포가 검문에 걸렸다. 현상금이 40골드 올랐다./Contraband seized. Bounty increased by 40.
roadStamp 병사가 인장을 확인하고 길을 비켜 준다./The guard accepts the seal.
roadFake 병사가 위조 인장을 발견했다. 현상금이 40골드 올랐다./The seal is false. Bounty increased by 40.
roadPermit 통행증을 내민다/Present papers
roadDelivered 소포 배달 보수 100골드/Delivery fee 100 gold
roadEnemy 현상금 사냥꾼/Bounty hunters
roadDuel 검객/Fencer
roadGhost 망령 마법사/Ghost wizard
roadThalmor 탈모어/Thalmor
roadSpider 드웨머 거미/Dwarven spider
roadSilver 실버 핸드/Silver Hand
roadDawn 던가드/Dawnguard
roadHint 유적 단서/Ruin clue
roadNorth 북/N
roadSouth 남/S
roadEast 동/E
roadWest 서/W
roadTrain 수련/Training
roadCampText 다음 정차 지점에서 야영지를 찾는다./Look for a camp at the next stop.
roadExposure 다음 검문 대비 수상한 짐/Contraband
roadCoin 수배액/Bounty
roadHidden 다음 위험을 피할 준비를 마쳤다./Ready for the next threat.
roadTally 여행 기록/Travel record
roadList 사건별 설정/Per-story settings
roadCategory 이야기 공통 추첨 비중/Shared story weights
roadPay 현상금 변동/Bounty change
roadPayNow 소포 압수/Parcel seized
roadDelayHint 일반 8, 희귀 4, 매우 희귀 2, 전설 1의 비중으로 뽑습니다./Shared weights from common to legendary are 8, 4, 2 and 1.
roadNew 신규 이야기/New stories
roadOff 끄기/Off""")
for i,(key,item) in enumerate(items.items()):extra['roadItem'+str(i)]=item
ids='none stranger snow checkpoint cart caravan tracks flood pilgrim dragon prisoner herbs ash maiq nazeem nirnroot'.split()
grades=['일반','희귀','매우 희귀','전설']
groups=['전투','평화','환경','범죄']
sections={16:'길 위의 이야기',21:'기술을 활용하는 선택',33:'환경과 날씨',38:'범죄와 도덕적 선택',43:'스카이림의 만남',58:'플레이어 상태와 소속',72:'선택을 기억하는 이야기'}
def declaration(name,values):return 'enum class '+name+' { '+', '.join(values)+' };\n'
cpp=declaration('Gate',gates)+declaration('Check',['none']+list(skills)+['count'])+declaration('Change',['none','item']+list(effects))
cpp+="""
struct Effect { Change op=Change::none; int amount=0,item=0; };
struct Outcome { const char* text=nullptr; Effect ops[5]{}; };
struct Pick {
    const char* label=nullptr;
    int minutes=0;
    Check skill=Check::none;
    int fixed=-1;
    Outcome yes{},no{};
};
struct Adventure {
    Gate gate;
    int category,grade;
    bool combat;
    const char* body;
    Pick picks[4];
};
constexpr Adventure adventures[]={
"""
def outcome(key,src):
    ops=[];desc=[[],[]]
    for token in src.split(','):
        m=re.fullmatch(r'([a-zA-Z]+)(-?\d+)',token)
        if m:
            code,number=m.groups()
            item=list(items).index(code)
            label=items[code]
            text='/'.join(f'{v} {int(number):+d}' for v in label.split('/'))
            ops.append('{Change::item,%s,%d}'%(number,item))
        else:
            text=effects[token];ops.append('{Change::%s}'%token)
        for i,v in enumerate(text.split('/')):desc[i].append(v)
    assert len(ops)<=5
    extra[key]='/'.join(', '.join(d) for d in desc)
    return '{"'+key+'",{'+','.join(ops)+'}}',extra[key].split('/')[0]
doc=[]
for row in events.splitlines():
    head,title,body,mid,*choices=row.split('|')
    id,gate,cat=head.split()
    group='BPEC'.index(cat[0]);grade=int(cat[1])-1
    i=len(ids);ids.append(id)
    if i in sections:doc.append('## '+sections[i]+'\n')
    combat=bool(re.search(r'\b(bandits|ghost|duel|hunters|thalmor|inspect|spider|bear|dawn|silver)\b',row))
    extra[id]=title;extra[id+'Text']=body
    doc+=['### '+str(i)+'. '+title.split('/')[0]+'\n',body.split('/')[0]+'\n',
          '**'+groups[group]+' · '+grades[grade]+'** · '+gates[gate]+(' · 적 배치 공간 필요' if combat else '')+'\n']
    if len(choices)<3:choices.append('지나친다/Move on:0 - pass')
    assert 2<=len(choices)<=4
    if id=='wayShrine':
        doc.append('첫 화면에서 **E 기도한다**를 누르면 신을 고를 수 있다. 기도 화면에서 Esc를 누르면 첫 화면으로 돌아간다. 첫 화면의 R은 검은 돌을 지녔거나 저주를 받았을 때만 쓸 수 있다.\n')
        keys=['기도 E','기도 R','R','Esc']
    else:keys=['E','R','Esc' if len(choices)==3 else '다른 선택 E','다른 선택 R']
    if len(choices)>3 and id!='wayShrine':doc.append('Esc로 다른 선택을 연 뒤 E 또는 R을 누른다.\n')
    cpp+='    {Gate::%s,%d,%d,%s,"%sText",{\n'%(gate,group,grade,str(combat).lower(),id)
    for j,choice in enumerate(choices):
        key=id+'Opt'+chr(65+j)
        label,action=choice.split(':')
        extra[key]=label
        mins,skill,changes=action.split()
        good,*bad=changes.split('!')
        assert bool(bad)==(skill!='-')
        yes,result=outcome(key+'Yes',good)
        no='{}'
        if bad:
            no,failure=outcome(key+'No',bad[0]);result+=' / 실패하면 '+failure
        if mins!='0' or good=='reroute':
            extra[key+'Begin']='/'.join(x+'...' for x in label.split('/'))
            extra[key+'Mid']=mid
        spec=skills[skill] if skill in skills else (skill+'%' if skill!='-' else '')
        details=' · '.join(x for x in [(mins+'분' if int(mins)>0 else ''),spec] if x)
        doc.append('- **'+keys[j]+' '+label.split('/')[0]+'**'+(' ('+details+')' if details else '')+' — '+result)
        cpp+='        {"%s",%s,Check::%s,%s,%s,%s},\n'%(key,mins,skill if skill in skills else 'none',skill if skill.isdigit() else '-1',yes,no)
    doc.append('')
    cpp+='    }},\n'
assert len(ids)==81 and len(set(ids))==81
cpp+='};\n'+declaration('Tale',['%s = %d'%(s,i) for i,s in enumerate(ids)])
cpp+='constexpr std::array<const char*,81> taleNames{"randomTale",'+','.join('"'+x+'"' for x in ids[1:])+'};\n'
emit('src/adventures.hpp','// Generated by tools/expansion.py. Keep existing numeric IDs stable in saves.\n'+cpp)
for i,lang in enumerate(['ko','en']):
    path='data/'+lang+'.txt'
    base=Path(path).read_text(encoding='utf8').split('\nmoreRoad=')[0].rstrip()+'\n'
    for key,val in extra.items():
        assert len(val.split('/'))==2,(key,val)
        base+=key+'='+val.split('/')[i]+'\n'
    emit(path,base)
path='data/RoadsBetween.ini'
base=Path(path).read_text(encoding='utf8').split('\n; Expansion')[0].rstrip()+'\n; Expansion 0.15\n'
for key in ids[16:]:base+=key+'=1\nRate_'+key+'=-1\n'
for i,key in enumerate(ids[1:],1):
    grade=int(events.splitlines()[i-16].split('|')[0][-1])-1 if i>=16 else (2 if key=='maiq' else 0)
    base+='Hours_'+key+'=72\nGrade_'+key+'='+str(grade)+'\n'
for key in "bandit vampire cultist wolf bear sabre troll imperials stormcloaks vanilla".split():
    base+='Hours_'+key+'=72\nGrade_'+key+'=0\n'
emit(path,base+'Recent=1\nFollowUps=1\nSummary=1\nEffects=1\nCombatWeight=100\nPeaceWeight=100\nWildWeight=100\nCrimeWeight=100\n')
emit('ENCOUNTERS-0.15.md',intro.strip()+'\n\n'+'\n'.join(doc))
