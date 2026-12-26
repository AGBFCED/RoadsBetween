"""Build the Korean script proof from the same dictionary as the installed DLL."""
import json, re, runpy, sys
from pathlib import Path
sys.argv = [sys.argv[0], '--check']
g = runpy.run_path('tools/expansion.py')
ko = dict(x.split('=',1) for x in Path('data/ko.txt').read_text('utf8').splitlines() if '=' in x)
ids = g['ids']
entries=[]
def entry(code,title,gate=''):
    entries.append(dict(code=str(code).zfill(2),title=ko[title],gate=gate,scenes=[]))
def scene(body,note='',title=None):
    e=entries[-1]
    e['scenes'].append(dict(title=ko[title] if title else e['title'],body=ko[body] if body else '',note=note,options=[]))
def choice(key,label,result='',minutes='',odds='',note='',mid=None):
    caption=ko[label]
    if odds:caption+=' · '+ko['redSuccess' if label=='pickRoot' else 'success']+' '+str(odds)+'%'
    stages=[]
    if minutes:
        stages=[ko[label+'Begin'],ko[mid or label+'Mid']]
    ends=[]
    for branch in result.split('|'):
        condition,_,value=branch.rpartition(':')
        output,_,action=value.partition('>')
        ends.append([condition,ko[output] if output else '',action or ('여행 재개' if not output else '')])
    entries[-1]['scenes'][-1]['options'].append(dict(key=key,label=caption,time=str(minutes),note=note,stages=stages,ends=ends))
def basic(i,body,note=''):
    entry(i,ids[i])
    scene(body,note)
def skip():choice('Esc','moveOn')
basic(1,'strangerBody')
choice('E','approach','부상자:>부상 확인|매복:>강도와 전투')
choice('R','observe','부상자:woundSeen>부상 확인|매복 감지:trapSeen>매복 확인|매복 중 실패:banditsClose>강도와 전투',10,65,'매복할 수 없으면 확률 생략')
choice('Esc','around','escaped',20)
scene('wounded','부상 확인')
choice('E','givePotion','charity',note='하급 치유 물약 보유')
choice('R','bindWound','warned',25)
skip()
scene('trapFound','매복 확인')
choice('E','challenge','>강도와 전투')
choice('Esc','around','escaped',20)
basic(2,'snowBody')
choice('E','light','>사냥꾼의 제안')
choice('R','burn','torchLit',note='횃불 보유')
choice('Esc','waitSnow','stormOver',60)
scene('hunterOffers','사냥꾼의 제안')
choice('E','tradeHunter','>거래')
choice('R','directions','warned',10)
skip()
scene('hunterOffers','거래')
choice('E','buyTorch','boughtTorch',note='10골드 필요')
choice('R','meetHunter','>사냥꾼이 있는 현장으로 이동')
skip()
entry(3,'checkpoint','검문소를 지키는 군대에 따라 ‘'+ko['empireGate']+'’ 또는 ‘'+ko['sonsGate']+'’가 뜬다. 밀수품 압수 시 별도 알림 ‘'+ko['roadLost']+'’')
for body,condition in zip('traveller friendly opposing wanted vouched bounty'.split(),['무소속','아군','적군','포로를 숨겨 줌','포로를 넘겨줌','현상금이 있음']):
    scene(body,condition,'sonsGate' if body in ('opposing','vouched','wanted') else 'empireGate')
    if body in ('traveller','wanted','vouched','bounty'):
        choice('E','declareNeutral','통과:neutralCleared|발각:checkpointClose>병사와 전투' if body=='wanted' else 'neutralCleared',20,75 if body=='wanted' else '', '무소속')
    if body not in ('opposing','traveller'):
        choice('E','declare',{'wanted':'미발각:>추가 심문|발각:>병사와 전투','bounty':'>추가 심문'}.get(body,'cleared'),odds=75 if body=='wanted' else '',note='아군')
    if body not in ('friendly','traveller'):
        choice('E','declareEnemy','>병사와 전투',note='적대 진영')
    if body not in ('opposing','wanted'):
        choice('E','roadPermit','roadStamp',note='면제증이 있으면 소속 선택 대체')
        choice('E','roadPermit','성공:roadStamp|실패:roadFake',odds=80 if body=='vouched' else 45 if body=='bounty' else 65,note='위조 통행증')
    choice('R','persuade','성공:cleared|설득 실패:>추가 심문'+('|발각:>병사와 전투' if body=='wanted' else ''),odds={'bounty':45,'wanted':37.5,'vouched':80}.get(body,65),note='화술과 전력에 따라 변동')
    choice('Esc','detourRoad','escaped',30)
scene('suspicion','추가 심문')
choice('E','questioning','cleared',45)
choice('R','guardStop','>경비병에게 이동',note='경비병이 있는 경우')
choice('Esc','detourRoad','escaped',30)
entry(4,'cart')
for wood in [False, True]:
    scene('cartWood' if wood else 'cartBody','철 주괴 없음' if wood else '철 주괴 보유')
    if wood:choice('E','fixWood','paidWood',60)
    else:choice('E','fix','paidFix',30)
    choice('R','raidCart','>상단 호위대 3명과 전투 · 현상금 40골드',note='관할 진영과 전투 지점 필요')
    skip()
basic(5,'caravanBody')
choice('E','trade','>상인이 있는 현장으로 이동')
choice('R','accompany','convoy','동행 구간에 따라 변동')
skip()
basic(6,'tracksBody')
choice('E','track','늑대:wolvesClose>전투|사슴:deerClose>사슴이 있는 현장으로 이동',10)
choice('R','sellInfo','hunterPaid',5,note='근처에 야영지가 있는 경우')
skip()
basic(7,'floodBody')
choice('E','waitWater','waterDown',60)
choice('R','bridge','dryBridge','우회로에 따라 변동',note='우회로가 있는 경우')
choice('Esc','wade','crossed',15,60,'성공 시')
choice('Esc','wade','soaked',40,60,'실패 시 45%부터 다른 대사','recoverGear')
basic(8,'pilgrimBody')
choice('E','protect','walking>다음 정차점에서 관 확인',10)
choice('R','inspect','첫 번째 경우:coffinAlive|두 번째 경우:coffinAsh',5)
skip()
for idx,k in enumerate(['coffinAlive','coffinAsh'],1):
    scene(k,'관 확인 '+str(idx))
    choice('E','finishEscort','farewell')
    choice('Esc','leaveEscort','partWays')
basic(9,'dragonBody')
choice('E','shelter','dragonGone',25)
choice('R','rush','성공:dragonGone|실패:>용이 있는 현장으로 이동',odds=65,note='은신 판정')
choice('Esc','landHere','>용이 있는 현장으로 이동')
entry(10,'prisoner')
for body in ['prisonerBody','prisonerStorm']:
    scene(body,'제국군' if body=='prisonerBody' else '스톰클록')
    choice('E','hideMan','성공:hiddenMan|발각:pursuersClose>추격대와 전투',10,70,'기본 설정')
    choice('R','turnIn','caught')
    skip()
entry(11,'herbs')
for skilled in [False,True]:
    scene('knownHerb' if skilled else 'herbsBody','연금술 45 이상' if skilled else '연금술 45 미만')
    choice('E','harvest','herbBoth' if skilled else 'twoBloom',15)
    choice('R','gather','oneBloom',5)
    skip()
basic(12,'ashBody')
choice('E','askGuide','쉼터 있음:hut|쉼터 없음:warned',note='10골드 필요')
choice('R','wipe','쉼터 있음:hut|쉼터 없음:warned',15)
choice('Esc','blindWalk','lost',30)
basic(13,'maiqApproach','마이크가 다가올 때')
choice('E','listenMaiq','maiqStory',5,note='남은 기본 이동이 30분 이하면 게이지 없이 결과 표시')
choice('R','askMaiq','maiqReply')
skip()
scene('maiqAttack','마이크가 공격받을 때')
choice('E','saveMaiq','>강도와 전투')
choice('R','maiqDistract','성공:maiqSafe|실패:maiqClose>강도와 전투',10,65,'은신 판정')
skip()
basic(14,'cloudDistrict')
choice('E','sayYes','nazeemYes')
choice('R','sayNo','nazeemNo')
choice('Esc','duelOffer','>결투 확인')
scene('duelConfirm','결투 확인')
choice('E','duelStart','>나짐이 있는 현장으로 이동')
choice('Esc','leaveNazeem')
entry(15,'nirnroot')
for unlocked in [False,True]:
    scene('rootKnown' if unlocked else 'rootSound','붉은 넌루트 조건 충족' if unlocked else '일반 채집')
    choice('E','pickRoot','성공:foundRed|실패:foundRoot' if unlocked else 'foundRoot',10,20 if unlocked else '')
    skip()

# Expansion options use generated labels, outcome keys, time adjustments and page order.
for i,row in enumerate(g['events'].splitlines(),16):
    head,_,_,_,*options=row.split('|')
    name,gate,_=head.split()
    entry(i,name,g['gates'][gate])
    if len(options)<3:options.append('지나친다/Move on:0 - pass')
    pages=[[0,1,2]]
    if len(options)==4:pages=[['roadPray',2,3],[0,1,'roadReturn']] if i==53 else [[0,1,'moreRoad'],[2,3,'roadReturn']]
    for idx,page in enumerate(pages):
        scene(name+'Text',('첫 화면' if idx==0 else ko[pages[0][0 if i==53 else 2]]) if len(pages)>1 else '')
        for key,j in zip(['E','R','Esc'],page):
            if isinstance(j,str):
                choice(key,j,'>'+('첫 화면' if j=='roadReturn' else ko[j]))
                continue
            opt=name+'Opt'+chr(65+j)
            mins,skill,changes=options[j].split(':')[1].split()
            note=[]
            odds=''
            if skill in g['skills']:
                odds=65
                note.append(g['skills'][skill]+' 판정')
            elif skill.isdigit(): odds=skill
            if i==76 and j==2:note.append('전투 지점에서만 표시')
            if 'reroute' in changes:mins='우회로에 따라 변동'
            elif mins=='0':mins=''
            outcomes=[]
            for b,ops in enumerate(changes.split('!')):
                ops=ops.split(',')
                if 'slow' in ops:note.append('실패 시 25분 추가')
                fight=any(k in ops for k in 'bandits ghost duel hunters thalmor spider bear dawn silver'.split())
                action='전투' if fight else '현장으로 이동' if 'land' in ops else '늑대인간이면 전투' if 'inspect' in ops else ''
                text='' if action and not mins else opt+('No' if b else 'Yes')
                outcomes.append((('실패:' if b else '성공:') if odds else '')+text+('>'+action if action else ''))
            choice(key,opt,'|'.join(outcomes),mins,odds,' · '.join(note))
for i,(t,low,high) in enumerate(zip('bandit vampire cultist wolf bear sabre troll imperials stormcloaks'.split(),[3,2,2,3,1,1,1,3,3],[5,3,3,5,1,2,1,5,5]),81):
    unit=ko['animals' if 84<=i<=87 else 'people']
    entry(i,t,'인원에 따라 제목이 달라진다.' if low!=high else '')
    for count in range(low,high+1):
        scene('',str(count)+unit)
        entries[-1]['scenes'][-1]['title']=ko['ambush']+'    |    '+ko[t]+'  '+str(count)+unit
        choice('E','face','>현장 전투')
        choice('Esc','avoid','성공:>여행 재개|실패:>현장 전투',odds=65,note='은신 판정')
entry(90,'vanilla','현장 NPC와 이후 대사는 게임이 선택한다.')
scene('',title='vanillaPrompt')
choice('E','look','>바닐라 조우 지점으로 이동')
choice('Esc','pass','성공:>여행 재개|실패:>바닐라 조우 지점으로 이동',odds=65,note='은신 판정')
for page,event in enumerate(json.loads(Path("tools/lessons.json").read_text("utf8")),91):
    key="lesson"+event["id"]
    entry(page,key,event["site"])
    scene(key+"Text")
    for j,c in enumerate(event["choices"]):
        opt=key+"Opt"+"ABC"[j]
        ends=[]
        outcomes=c.get("results",[])
        for k,res in enumerate(outcomes):
            effect=res["effect"]
            cond=("실패:" if k else "성공:") if len(outcomes)==2 else ""
            action="현장으로 이동" if effect in ("강도전","화염전","망령전") else "여행 재개"
            if effect.startswith("추가 "):action=effect+" 후 "+action
            ends.append(cond+opt+("No" if k else "Yes")+">"+action)
        choice(("E","R","Esc")[j],opt,"|".join(ends),c["minutes"] or "",65 if len(outcomes)==2 else "")
for i,line in enumerate("""seal Hand Keep Sent Held 일반 소포
coast Return Hide Gone Kept 밀수품이 든 소포
post Spend Save Used Left 검문 면제증 또는 위조 통행증
fork Alone Together Clear Meal 동행 인연이 있고 안전한 전투 지점이 없을 때
debt Work Refuse Clear Letter 상단의 원한이 있고 안전한 전투 지점이 없을 때
water Wash Stay Gone Voice 저주를 받아들인 뒤
fever Drink Rest Cured Shade 열병이 지속 중일 때
scout Hide Ask Quiet Crowd 포로 관련 전력이 남았고 경로에 검문이 없었을 때
fire Rest Meet Quiet Voices 야영지 단서를 얻었을 때""".splitlines(),1):
    t,a,b,x,y,trigger=line.split(' ',5)
    entry('F'+str(i),t+'Name',trigger)
    for body,note in ([('Hunt','포로를 숨겨 줌'),('Friend','포로를 넘겨줌')] if t=='scout' else [('Story','')]):
        scene(t+body,note)
        choice('E',t+a,t+x,note='질병 치료 물약 필요' if t=='fever' else '')
        choice('R',t+b,t+y)
assert len(entries)==135
status=' · '.join(ko[k] for k in 'roadMail roadKin purseHeld stoneHeld spiritNear roadHaunt sealHeldPass forgedHeld friendNear debtNear diceNear huntNear watchFriend pilgrim caravan busier quieter roadFast roadSlower roadTrip roadGuard roadRisk roadWet roadFocus feverHeld roadLead'.split())
guide=[
'한국어판 PC 기준입니다. 굵은 글씨는 선택지이고, 따옴표로 묶은 부분은 게임에 표시되는 문구입니다. 괄호 안은 검수용 설명입니다. 문구가 없이 장면이 바뀌면 전환만 적었습니다.',
'기술 45, 열병 없음, 은신 회피율 65%를 예로 들었습니다. 화술은 전력과 현상금에 따라 변합니다. 고정 확률과 포로·검문·붉은 넌루트는 기본 설정을 적용했습니다. 가운데점이 없는 폰트에서는 구분자가 /로 표시됩니다.',
'행동이 길어지면 ‘'+ko['working']+' 25%’에서 ‘'+ko['workDone']+'’로 바뀝니다. 다음 화면에 따라 E ‘'+ko['resumeRoad']+'’, ‘'+ko['nextChoice']+'’, ‘'+ko['goToScene']+'’가 표시됩니다. 조건이 부족할 때는 ‘'+ko['roadNeed']+'’가 뜹니다. 도착 시각과 현상금은 현재 여정에 따라 달라집니다.',
'이동 패널 위에 나타나는 상태 문구는 다음과 같습니다.\n\n'+status]
def script(e):
    block=['## '+e['code']+' · '+e['title']]
    if e['gate']:block.append('('+e['gate']+')')
    for sc in e['scenes']:
        head=' · '.join(filter(None,[sc['note'],sc['title'] if sc['title']!=e['title'] else '']))
        if head:block.append('### '+head)
        if sc['body']:block.append('“'+sc['body']+'”')
        for op in sc['options']:
            duration=op['time']
            if duration.isdigit():duration='+'+duration+'분'
            hint=' · '.join(filter(None,[duration,op['note']]))
            lines=['**'+op['key']+'  '+op['label']+'**'+(' ('+hint+')' if hint else '')]
            for stage,line in zip(['전반','후반'],op['stages']):lines.append(stage+'　“'+line+'”')
            for cond,line,action in op['ends']:
                lines.append((cond or '결과')+'　'+('“'+line+'”' if line else '')+(' ('+action+')' if action else ''))
            block.append('  \n'.join(lines))
    return '\n\n'.join(block)
out=Path('dist')
out.mkdir(exist_ok=True)
build=Path('build')
build.mkdir(exist_ok=True)
blocks=[script(e) for e in entries]
payload=json.dumps(dict(guide=guide,blocks=blocks),ensure_ascii=False)
(build/'review190.json').write_text(payload,'utf8')
prefix=out/'RoadsBetween-0.19.0-Review'
Path(str(prefix)+'.md').write_text('\n\n'.join(['# 길 위의 스카이림 0.19.0 · 대사 검수']+guide+blocks)+'\n','utf8')
print(len(entries),'entries,',sum(len(e['scenes']) for e in entries),'scenes,',len(payload),'chars')


data=json.dumps(dict(entries=entries,guide=guide),ensure_ascii=False).replace('<',r'\u003c')
template=Path('tools/review.html').read_text('utf8')
assert template.count('__DATA__')==1
Path(str(prefix)+'.html').write_text(template.replace('__DATA__',data),'utf8')
script_text="\n".join(blocks)
# Never drop either half of a timed sequence from the proof.
assert not [key for key,value in ko.items() if key.endswith(('Begin','Mid')) and value not in script_text], 'Missing activity'
