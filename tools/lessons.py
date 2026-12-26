"""Roadside lessons. Keep N01..N36 in order for saves and paintings."""
import json
from pathlib import Path

skills = {
    '한손무기':('light','One-Handed'), '양손무기':('heavy','Two-Handed'),
    '궁술':('archery','Archery'), '방어':('block','Block'), '제련':('smith','Smithing'),
    '중갑':('heavyArmor','Heavy Armor'), '경갑':('lightArmor','Light Armor'),
    '소매치기':('pocket','Pickpocket'), '자물쇠 따기':('lock','Lockpicking'),
    '은신':('sneak','Sneak'), '연금술':('alchemy','Alchemy'), '화술':('speech','Speech'),
    '변화마법':('alter','Alteration'), '소환마법':('conjure','Conjuration'),
    '파괴마법':('destroy','Destruction'), '환영마법':('illusion','Illusion'),
    '회복마법':('restore','Restoration'), '마법부여':('enchant','Enchanting')
}
ops = {'없음':'none','가속':'refresh','감속':'fatigue','지름길':'shortcut','한적':'quiet',
       '번화':'lively','경고':'warn','자수정':'item,1,20','산악꽃':'item,2,8',
       '현상금':'fine','강도전':'bandits','화염전':'fireSpirit','망령전':'ghost'}

def generate(ids,extra):
    lessons=json.loads(Path(__file__).with_name('lessons.json').read_text(encoding='utf8'))
    assert len(lessons)==36
    tally={k:[] for k in skills}
    extra.update(lessonXp='기술 성장 사건 경험치 지급/Grant roadside skill experience',
        lessonRate='기술 성장 사건 경험치 배율/Skill experience multiplier',
        lessonHint='확정 수련 3%, 일반 성공 5%, 희귀 성공 10%. 여행 종료 시 지급합니다./Practice 3%, common success 5%, rare success 10%. Granted on arrival.',
        roadItem20='자수정/Amethyst',roadFlame='불꽃 아트로나크/Flame Atronach')
    for ko,(key,en) in skills.items():
        extra['learn'+key]=f'{ko} 경험치를 얻었습니다./You gained {en} experience.'
    result=[]
    for n,event in enumerate(lessons,1):
        assert event['id']==f'N{n:02}' and event['rare']==(n>27)
        key='lesson'+event['id']
        ids.append(key)
        extra[key]='/'.join(event['title'])
        extra[key+'Text']='/'.join(event['body'])
        combat=n in (7,14,28,30,34)
        category=0 if combat else 3 if n in (8,33) else 2 if n in (2,4,12,13,15,16,21,25,26,29,31,32,36) else 1
        result.append('    {Gate::lesson,%d,%d,%s,"%sText",{\n'%(category,event['rare'],str(combat).lower(),key))
        for j,c in enumerate(event['choices']):
            label=key+'Opt'+'ABC'[j]
            ko,en=c['label']
            skill=c['skill']
            xp=c['xp']
            outcomes=[]
            if skill:
                check,name=skills[skill]
                tally[skill].append(xp)
                ko+=' ('+skill+')'
                en+=' ('+name+')'
                assert xp==(10 if event['rare'] else 5 if len(c['results'])==2 else 3)
            else:assert j==2 and xp==0
            extra[label]=ko+'/'+en
            if c['minutes']:
                extra[label+'Begin']='/'.join(c['begin'])
                extra[label+'Mid']='/'.join(c['mid'])
                for k,out in enumerate(c['results']):
                    line=label+('No' if k else 'Yes')
                    extra[line]='/'.join(out['line'])
                    effect=out['effect']
                    changes=['delayBy,'+effect[3:-1] if effect.startswith('추가 ') else ops[effect]]
                    if not k and xp:changes.append('practice,%d,int(Check::%s)'%(xp,check))
                    outcomes.append('{"'+line+'",{'+','.join('{Change::'+v+'}' for v in changes)+'}}')
            else:assert not skill
            roll=check if len(outcomes)==2 else 'none'
            outcomes+=['{}']*(2-len(outcomes))
            result.append('        {"%s",%d,Check::%s,-1,%s,%s},\n'%(label,c['minutes'],roll,*outcomes))
        result.append('    }},\n')
    assert all(sorted(v)==[3,5,5,10] for v in tally.values())
    return ''.join(result)
