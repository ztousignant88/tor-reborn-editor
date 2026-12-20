"""Compile extra deployment positions from the project's own battle data."""
import json
import struct
from collections import defaultdict
from functools import lru_cache
from pathlib import Path
from . import rival_maps
from .rival_partners import PARTNERS, key as partner_key
from .battle_encounters import archive, Xlce, BATTLE, u16, u32

KEY = 'rivals'
VALUES = 'rivalRules'
OMISSIONS = 'rivalOmissions'
# Battle stages, not terrain IDs. Stage 70 is the army version of Leonar's
# duel. Both phases of Dorgalua use 141. Rodrick and Warren share 235.
DEFAULT_OMISSIONS = (69, 141, 235)

@lru_cache(maxsize=1)
def battle_stages():
    battles=json.loads((Path(__file__).parents[1]/'web/data/battle_links.json').read_bytes())['battles']
    return frozenset(c['stage'] for b in battles.values() for c in b['contexts']
                     if c.get('map') and 4<=c['stage']<540)

def omissions(v):
    raw=v.get(OMISSIONS,{})
    if type(raw) is not dict or set(raw)-{'enabled','stages'}:
        raise ValueError('Invalid Rivals battle exclusions')
    enabled=raw.get('enabled',True)
    stages=raw.get('stages',list(DEFAULT_OMISSIONS))
    if (type(enabled) is not bool or type(stages) is not list or
            any(type(s) is not int or s not in battle_stages() for s in stages)):
        raise ValueError('Choose battles from the Rivals omitted battles list')
    return {'enabled':enabled,'stages':sorted(set(stages))}
# Defaults and the supported editor ranges are also consumed by the UI.
LIMITS = dict(story=(40,0,100), scaled=(40,0,100), random=(50,0,100),
              returnChance=(80,0,100), doubleChance=(20,0,100), thirdChance=(10,0,100),
              startStone=(50,0,100), startSilent=(25,0,100),
              finalStone=(50,0,100), apparent=(20,0,100),
              recovery=(65,0,100), legend=(8,0,100), intermediate=(70,0,100),
              slots=(6,1,6), points=(12,1,12), cast=(3,1,10), extras=(3,1,3),
              rest=(2,0,12), gap=(1,0,12), companion=(30,0,100),
              rareCompanion=(4,0,100), lines=(1,0,1), test=(0,0,1),
              retreatHP=(30,1,100), retreatChance=(70,0,100), shiftChance=(50,0,100),
              waveChance=(35,0,100), waveWait=(1,1,4),
              hiddenChance=(35,0,100), pairStart=(8,0,100), trioStart=(10,0,100),
              undeadChance=(20,0,100), bondChance=(100,0,100),
              pumpkinChance=(10,0,100), lichChance=(5,0,100), divineChance=(5,0,100),
              formsTest=(0,0,1), grudgeChance=(75,0,100), fearChance=(55,0,100),
              assassinChance=(15,0,100), madnessChance=(8,0,100),
              secondCompanion=(10,0,100), beastUpgrade=(15,0,100),
              raiseCompanion=(12,0,100), retainerChance=(35,0,100),
              warlockPumpkin=(10,0,100), expressiveUndead=(0,0,1),
              poisonChance=(20,0,100), windChance=(10,0,100), waterChance=(10,0,100),
              fireChance=(10,0,100), earthChance=(10,0,100), lightningChance=(10,0,100),
              iceChance=(10,0,100), lightChance=(10,0,100), stepChance=(10,0,100),
              woundChance=(10,0,100), saddleChance=(10,0,100), interiorChance=(25,0,100), smokeChance=(50,0,100))

def rules(v):
    raw = v.get(VALUES,{})
    if type(raw) is not dict or set(raw)-LIMITS.keys():
        raise ValueError('Invalid Rivals of Valeria settings')
    # A project that explicitly disabled reserves previously opened with everyone.
    if raw.get('waveChance') == 0 and not {'hiddenChance','pairStart','trioStart'} & raw.keys():
        raw = dict(raw, hiddenChance=0, pairStart=100, trioStart=100)
    out = {}
    for k,(default,lo,hi) in LIMITS.items():
        x = raw.get(k,default)
        if type(x) is not int or not lo <= x <= hi:
            raise ValueError(f'Rivals setting {k} must be a whole number from {lo} to {hi}')
        out[k] = x
    for key,other in (('startStone','startSilent'),('finalStone','apparent')):
        if out[key]+out[other]>100:
            raise ValueError(f'Rivals percentages for {key} and {other} cannot total more than 100%')
    return out

def ini(v):
    if not v[KEY]: return ''
    text='[Rivals]\r\nEnabled=1\r\n'+''.join(f'{k}={x}\r\n' for k,x in rules(v).items())+'\r\n'
    skip=omissions(v)
    if skip['enabled'] and skip['stages']:
        text+='[RivalOmissions]\r\n'+''.join(f'{s}=1\r\n' for s in skip['stages'])+'\r\n'
    return text

def dry_kinds(rules):
    """Native material kind is the panel name ID, not always the table index."""
    if rules.row_size!=34:raise ValueError('Unsupported movement cost table')
    result=set()
    for i in range(rules.count):
        row=rules.row(i)
        kind=u16(row,30)-3460
        if kind>=0 and not any((row[16],row[17],row[29])) and 255 not in row[1:4]:
            result.add(kind)
    return result

def terrain(data,walkable=None):
    scene = archive(data)[1].entry(0)
    w,h = struct.unpack_from('<HH',scene,0x56)
    if not (0<w<=127 and 0<h<=127 and u16(scene,0x50)==w*h):return {},None
    at = u32(scene,0x28)+16
    materials=u32(scene,0x38)+16
    if walkable is not None and materials+32*32>len(scene):return {},None
    result = {}
    for y in range(h):
        for x in range(w):
            length = u32(scene,at)
            if length < 76 or at+length>len(scene): return {},None
            code=scene[at+72]
            if not scene[at+73] and u16(scene,at+74)==65535 and (walkable is None or
                    (code<32 and u16(scene,materials+32*code) in walkable)):
                result[x,y] = (u16(scene,at+70),code)
            at += length
    return result,(w,h)

def grid(data):
    return terrain(data)[0]

def signature(rows):
    n=2166136261
    for r in rows:
        for i in (2,3,6,10,11,13,16):
            n=((n^r[i])*16777619)&0xffffffff
    return n

def candidates(tiles,rows,origin):
    # Keep the entire deployment area, script spawns and random candidates clear.
    blocked={tuple(r[10:12]) for r in rows}
    friends=[tuple(r[10:12]) for r in rows if r[16] in (1,3)]
    # The enemy side defines the route. A beast, faerie, dragon or undead
    # formation is just as valid a destination as a human formation.
    hosts={tuple(r[10:12]) for r in rows if r[16]==2 and r[13] in (1,2)}
    if not hosts or origin==(255,255):return {}
    def dist(a,b):return abs(a[0]-b[0])+abs(a[1]-b[1])
    def neighbors(p):
        x,y=p
        for q in ((x-1,y),(x+1,y),(x,y-1),(x,y+1)):
            if q in tiles and abs(tiles[p][0]-tiles[q][0])<=1:yield q
    # Flood only walkable terrain linked to the enemy formation. Flying
    # units can start over water, so also consider a dry bank by the host.
    distance={p:0 for p in hosts if p in tiles}
    for x,y in hosts-distance.keys():
        for q in ((x-1,y),(x+1,y),(x,y-1),(x,y+1)):
            if q in tiles:distance.setdefault(q,1)
    queue=sorted(distance,key=distance.get)
    for p in queue:
        for q in neighbors(p):
            if q not in distance:
                distance[q]=distance[p]+1
                queue.append(q)
    def safe(p):
        if p in blocked or dist(p,origin)<6 or any(dist(p,q)<4 for q in friends):return False
        return p in distance and any(q not in blocked for q in neighbors(p))
    return {p:distance[p] for p in tiles if safe(p)}

def interior_positions(loc,size):
    """Keep several compact landing zones in the common, walkable part of the map."""
    w,h=size
    middle={(x,y) for x,y in loc if min(x,y,w-1-x,h-1-y)>=2}
    def distance(a,b):return abs(a[0]-b[0])+abs(a[1]-b[1])
    def rank(p):return (abs(2*p[0]+1-w)+abs(2*p[1]+1-h),loc[p],p)
    # Prefer clusters of three. Move to a fresh pocket for the next wave,
    # retaining nearby spares for movement during the fight.
    points=[]
    while middle and len(points)<18:
        fresh=[p for p in middle if all(distance(p,q)>=3 for q in points)]
        anchor=min(fresh or middle,key=rank)
        group=sorted((p for p in middle if distance(p,anchor)<=2),
                     key=lambda p:(distance(p,anchor),rank(p)))[:3]
        points.extend(group)
        middle.difference_update(group)
    return points[:18]

def choose_positions(distances,origin,tiles):
    def dist(a,b):return abs(a[0]-b[0])+abs(a[1]-b[1])
    choices=list(distances)
    # Prefer nearby tiles and open flanks. Extend outward only on a packed
    # formation. Keep the companion position close to the opening rival.
    if choices:
        limit=sorted(distances.values())[min(2,len(choices)-1)]
        choices=[p for p in choices if distances[p]<=limit]
    chosen=[]
    while choices and len(chosen)<3:
        p=max(choices,key=lambda p:(min([dist(p,q) for q in chosen]+[4]),dist(p,origin),p))
        chosen.append(p)
        choices.remove(p)
    # Two rivals can cover different flanks. Reserve the third verified
    # position near the first so a companion can benefit from its owner's aura.
    if len(chosen)==3:
        leader=chosen[0]
        chosen[2]=min(choices+[chosen[2]],key=lambda p:(
            dist(p,leader),tiles[p][1]!=tiles[leader][1],
            abs(tiles[p][0]-tiles[leader][0]),-dist(p,origin),p))
    # Keep the initial positions stable for old suspend files. Add a pair
    # of nearby, reachable squares per rival, reusing the third square above.
    remaining=set(distances).difference(chosen)
    for i in range(6):
        if not remaining:break
        leader=chosen[i%3]
        p=min(remaining,key=lambda p:(
            dist(p,leader)+distances[p],tiles[p][1]!=tiles[leader][1],
            abs(tiles[p][0]-tiles[leader][0]),-dist(p,origin),p))
        chosen.append(p)
        remaining.remove(p)
    return chosen

def positions(tiles,rows,origin):
    return choose_positions(candidates(tiles,rows,origin),origin,tiles)

# Keep class-specific donors beside the original broad entries for old saves.
EXACT = {(tid,p.job):partner_key(i)
         for i,p in enumerate(PARTNERS) if p.job and not p.living and i not in (15,16)
         for tid in range(p.template,p.template+(8 if p.template in (159,183,191) else 4))}

def companion_candidate(r):
    """Use a real generic of the right race and class, including its AI profile."""
    if (u16(r,0) or not r[5] or r[16]!=2 or r[13] not in (1,2)
        or any(r[i] for i in (17,18,19,25,26,31,155,194)) or not r[28]):return
    tid,job=u16(r,2),r[6]
    key=EXACT.get((tid,job))
    if 159<=tid<=166 and job in (17,18):key='lich' if job==17 else 'angel'
    if 183<=tid<=190 and job in (1,2,6,7):key='skeleton'
    if 191<=tid<=198 and job in (3,15):key='ghost'
    if 199<=tid<=210 and job==22:key=('faerie','gremlin','pumpkin')[(tid-199)//4]
    if 219<=tid<=222 and job==40:key='gryphon'
    if 211<=tid<=214 and 27<=job<=34:key='dragon'
    if 235<=tid<=238 and job in (36,37,38,39):key='golem'
    if not key:return
    # Leave normal skill, proficiency, AI and spell decisions to the donor
    # and active project. Strip script IDs, fixed items and all loot.
    row=bytearray(r)
    for i in (4,8,9,10,11,14,15,30,32,33,150,151,154,155,177,195):row[i]=0
    row[13]=1
    row[21]=min(row[21],55)
    row[0x4a:0x86]=bytes(60)
    row[0xad:0xb1]=bytes(4)
    row[0xb2:0xc2]=bytes(16)
    # Prefer an ordinary early-game setup without preassigned high ranks.
    score=sum(u16(row,i) for i in range(0x24,0x32,4))+row[7]
    if r[30]:score+=1024  # Prefer a naturally living generic before stripping Zombie.
    if not any(row[0x22:0x32]):score+=200
    if not row[148]:score+=100
    return key,(score,bytes(row))

def placement_ini(read):
    return placement_files(read)[0]

def placement_files(read):
    if read is None: raise ValueError('Rivals of Valeria needs the effective project data')
    idx=json.loads((Path(__file__).parents[1]/'web/data/battle_links.json').read_bytes())
    battle=archive(read(BATTLE))[1]
    walkable=dry_kinds(Xlce(battle.entry(24)))
    forms=Xlce(battle.entry(45))
    stages=Xlce(battle.entry(17))
    if forms.row_size!=12 or stages.row_size!=230:
        raise ValueError('Unsupported Rivals map layout')
    atlas=rival_maps.Compiler(read,Xlce(battle.entry(24)),walkable)
    bounds={}
    groups=defaultdict(dict)
    layouts=defaultdict(set)
    sources={}
    escorts={}
    hawks=[]
    people=Xlce(battle.entry(23))
    jobs=Xlce(battle.entry(14))
    for key,b in idx['battles'].items():
        contexts=[r for r in b['contexts'] if 4<=r['stage']<540 and r.get('map')]
        if not contexts:continue
        try:
            table=Xlce(archive(read('battle/entry/'+key+'.dat'))[1].entry(0))
            if not 0<table.count<50 or table.row_size!=196:continue
            rows=[table.row(i) for i in range(table.count)]
            sig=signature(rows)
            for r in rows:
                # No ordinary Vartan enemy in the campaign. Use only a generic
                # Hawkman's sheet and AI, with a fresh class-appropriate loadout.
                tid=u16(r,2)
                if 167<=tid<=170 and r[6] in (1,5) and not r[30]:
                    hawk=bytearray(r)
                    hawk[6]=58
                    hawk[0x22:0x96]=bytes(0x96-0x22)
                    hawk[148]=r[148]
                    h=companion_candidate(hawk)
                    if h:hawks.append(h[1])
                candidate=companion_candidate(r)
                if candidate:
                    kind,entry=candidate
                    if kind not in escorts or entry<escorts[kind]:escorts[kind]=entry
                    exact=EXACT.get((tid,r[6]))
                    if exact and (exact not in escorts or entry<escorts[exact]):escorts[exact]=entry
                    if kind=='golem':
                        specific=('clay','stone','iron','baldur')[r[6]-36]
                        if specific not in escorts or entry<escorts[specific]:escorts[specific]=entry
        except (FileNotFoundError,ValueError,struct.error,IndexError):continue
        for ctx in contexts:
            st=ctx['stage']
            if st>=stages.count or not 0<ctx['mapNumber']<forms.count:continue
            row=stages.row(st)
            face=row[14]
            if st in (250,486,488,489) and not u16(row,40):
                face={250:1,486:3,488:1,489:2}[st]
            if face>3:continue
            form=forms.row(ctx['mapNumber'])
            origin=tuple(form[face*2:face*2+2])
            name=ctx['map']
            id_=f'{st}_{sig:08x}'
            layouts[id_].add((ctx['mapNumber'],name,origin))
            sources[id_]=row,rows
    if hawks and 'vartan' not in escorts and jobs.count>58 and people.count>170:
        entry=min(hawks)
        group=people.row(u16(entry[1],2))[56]
        if group<64 and jobs.row(58)[136+group//8] & (1<<(group%8)):
            escorts['vartan']=entry
    entries={}
    interior={}
    for key,bindings in sorted(layouts.items()):
        result=atlas.compile(key,bindings,*sources[key])
        if result:
            points,entries[key],interior[key],bounds[key]=result
            groups[int(key.split('_')[0])//32][key]=points
    text=''
    for bank,d in sorted(groups.items()):
        text+=f'\r\n[RivalTiles{bank}]\r\n'
        for key,points in sorted(d.items()):
            if points:text+=key+'='+''.join(f'{x:02x}{y:02x}' for x,y in points)+'\r\n'
    if '=' not in text:raise ValueError('No verified extra deployment tiles in this project')
    for bank,d in sorted(groups.items()):
        text+=f'\r\n[RivalEntries{bank}]\r\n'
        for key in sorted(d):
            if entries.get(key):
                text+=key+'='+''.join(f'{x:02x}{y:02x}' for x,y in entries[key])+'\r\n'
    for bank,d in sorted(groups.items()):
        text+=f'\r\n[RivalInterior{bank}]\r\n'
        for key in sorted(d):
            if interior.get(key):
                text+=key+'='+''.join(f'{x:02x}{y:02x}' for x,y in interior[key])+'\r\n'
    for bank,d in sorted(groups.items()):
        text+=f'\r\n[RivalBounds{bank}]\r\n'
        for key,points in sorted(d.items()):
            if points and bounds[key]:
                w,h=bounds[key]
                if 1<w<=32 and 1<h<=32:text+=f'{key}={w:02x}{h:02x}\r\n'
    text+=atlas.directory()
    text+='\r\n[RivalCompanions]\r\nCatalog=2\r\n'
    for kind,(_,entry) in sorted(escorts.items()):text+=kind+'='+entry.hex()+'\r\n'
    return text.encode('ascii'),bytes(atlas.data)
