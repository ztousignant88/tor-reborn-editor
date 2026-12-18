"""Rivals Atlas. Compile group formations and ground routes for the active project."""
from collections import deque, defaultdict
from pathlib import Path
import json
import struct
import itertools
import hashlib
from .battle_encounters import archive, Xlce, u16, u32

SIDECAR='rival-placements.bin'
DIR=((1,0),(0,1),(-1,0),(0,-1))
def add(p,d,n=1):return p[0]+n*d[0],p[1]+n*d[1]
def dist(p,q):return abs(p[0]-q[0])+abs(p[1]-q[1])
def rim(p,w,h):return min(p[0],p[1],w-1-p[0],h-1-p[1])
def flood(graph,seeds,limit=9999,restrict=None):
    d={p:0 for p in seeds if p in graph}
    q=deque(d)
    while q:
        p=q.popleft()
        if d[p]>=limit:continue
        for t in graph[p]:
            if t not in d and (restrict is None or t in restrict):d[t]=d[p]+1;q.append(t)
    return d
def groups(g):
    sizes={};left=set(g)
    while left:
        c=flood(g,[min(left)])
        sizes.update({p:len(c) for p in c})
        left.difference_update(c)
    return sizes

def formations(g, views, w, h, origins, rs, spawns, doors, exits):
    """Adapted from the Rivals Atlas planner. Always use the effective roster."""
    sizes=groups(g)
    blocked=set();friends=set();hosts=set();lanes=set();long=set();enemy=set()
    for row in rs:
        p=tuple(row[10:12]);blocked.add(p)
        if row[16] in (1,3):friends.add(p)
        if row[16]!=2:continue
        enemy.add(p)
        if row[13]in (1,2):hosts.add(p)
        for sign in [-1,1]:
            facing=DIR[row[12]&3]
            lanes.add(add(p,facing,sign))
            long.update(add(p,facing,j*sign) for j in (2,3))
    seeds=hosts.intersection(g)
    for p in hosts-g.keys():
        seeds.update(q for d in DIR if (q:=add(p,d)) in g)
    if not seeds and hosts and all(all(t.get(p,[0,0])[1] in (29,47) for t in views)for p in hosts):
        # The boss stands in a glyph field. Use it only to find a reachable perimeter,
        # never to place actors. Each map version must independently reach the bank.
        banks=[]
        for t in views:
            transit={p for p,val in t.items() if val[1] in (29,47) and not val[4] and val[2]==65535}
            path={p:[q for d in DIR if (q:=add(p,d)) in transit|g.keys() and abs(t[p][0]-t[q][0])<=1] if p in transit else [] for p in transit|g.keys()}
            banks.append(set(flood(path,hosts))&g.keys())
        seeds=set.intersection(*banks)
    if not hosts or not origins or not seeds:return None
    reach=flood(g,seeds)
    # Preserve the existing geometric exclusion distances, even for alternate rosters.
    openp={p for p in reach if p not in blocked|spawns|lanes and sizes[p]>=6 and all(dist(p,q)>=6 for q in origins) and all(dist(p,q)>=4 for q in friends) and any(q not in blocked|spawns for q in g[p])}
    # A current or alternative route must not start on a door, and reserve space around each one.
    openp={p for p in openp if all(dist(p,d)>1 for d in doors)}
    ledge={p for t in views for q,val in t.items() if val[4] in (30,31)for v in DIR for p in (add(q,v),)}
    approach=flood(g, [q for p in origins for q in g if dist(p,q)<=2])
    def penalty(p):
        return (18*(bool(approach) and p not in approach)+5*(p in long)+5*any(dist(p,t)==1 for t in enemy)+3*(p in ledge)+4*(len(g[p])<3)+4*(views[0][p][1]in (26,28))+2*(rim(p,w,h)==0))
    cost={p:penalty(p) for p in openp}
    def parties(mode,inset=2,minDist=6,thin=3):
        def allowed(p):
            if mode=='edge':return p in exits
            if mode=='inside':return rim(p,w,h)>=inset
            return True
        def rank(p):
            if mode=='opening':return cost[p]+2*abs(reach[p]-3)
            if mode=='inside':return cost[p]+(abs(w-1-2*p[0])+abs(h-1-2*p[1]))*.36+max(0,3-reach[p])*2
            return cost[p]+.35*reach[p]
        choices={}
        for p in sorted(openp):
            if not allowed(p):continue
            candidates=flood(g,[p],3,openp)
            def samearea(q):
                if mode=='inside':return rim(q,w,h)>=inset
                if mode=='edge':return rim(q,w,h)>=1 or exits.get(p)==exits.get(q)
                return True
            near=[q for q in candidates if p!=q and samearea(q)]
            def pref(q):
                dz=max(abs(v[p][0]-v[q][0]) for v in views)
                return (8*candidates[q]+cost[q]+dz*3,dist(p,q),q)
            near.sort(key=pref)
            compact=[q for q in near if candidates[q]<=2 and all(abs(t[q][0]-t[p][0])<=1 for t in views)]
            pool=compact if len(compact)>=2 else near
            if len(pool)<2:continue
            pool=pool[:7]
            # Rank orientations separately. Retain several pairs per leader and only use
            # a wider spread if the local pocket is short of space.
            def pair(ab):
                a,b=ab
                straight=(a[0]==b[0]==p[0] or a[1]==b[1]==p[1])
                return pref(a)[0]+pref(b)[0]+6*straight+6*(dist(a,b)==1)+4*max(0,dist(a,b)-3)
            pairs=sorted(itertools.combinations(pool,2),key=pair)
            best=pair(pairs[0])
            pairs=[ab for ab in pairs if pair(ab)<=best+16][:8]
            pool=[q for q in pool if any(q in ab for ab in pairs)]
            score=rank(p)+.35*best+max(0,5-len(pool))*2+12*(len(compact)<2)
            choices[p]=(score,dict(leader=p,deployRoute=(p in approach) if origins else None,component=sizes[p],pool=pool,pairs=[(pool.index(a),pool.index(b))for a,b in pairs],steps=max(candidates[q] for q in pool),**({'side':exits[p]}if mode=='edge'else {})))
        selected=[]
        for _ in range(8):
            if not choices:break
            def weight(q):
                sep=min((dist(q,a['leader'])for a in selected),default=9)
                same=mode=='edge' and any(a['side']==exits[q]for a in selected)
                return choices[q][0]+max(0,8-sep)*3+14*same,q
            p=min(choices,key=weight)
            selected.append(choices.pop(p)[1])
            for t in list(choices):
                if dist(p,t)<thin:del choices[t]
        return selected
    strict=set(openp)
    opening=parties('opening')
    if len(opening)<3:opening=parties('opening',thin=1)
    mid=parties('inside')
    edge=parties('edge')
    smallEdge=[p for p in sorted(exits) if p in openp]
    trial=[]
    # Optional effect-only landing after the army has left the deployment area.
    # Keep the full 2-cell inset. Recheck against live players before any use.
    if len(mid)<3:
        for threshold in (5,4,3,2):
            openp={p for p in reach if p not in blocked|spawns|lanes and sizes[p]>=6 and all(dist(p,q)>=threshold for q in origins) and all(dist(p,q)>=4 for q in friends) and any(q not in blocked|spawns for q in g[p]) and all(dist(p,d)>1 for d in doors)}
            cost={p:penalty(p) for p in openp}
            trial=parties('inside',thin=1)
            trial=[i for i in trial if i['leader'] not in [a['leader'] for a in mid]]
            for item in trial:item['originMin']=threshold
            if len(mid)+len(trial)>=3:break

    if not (mid or trial):
        # Tight boards. Allow a one-cell inset, without releasing any roster positions.
        for threshold in (6,5,4,3,2):
            openp={p for p in reach if p not in blocked|spawns|lanes and sizes[p]>=6 and all(dist(p,q)>=threshold for q in origins) and all(dist(p,q)>=4 for q in friends) and any(q not in blocked|spawns for q in g[p]) and all(dist(p,d)>1 for d in doors)}
            cost={p:penalty(p) for p in openp}
            trial=parties('inside',inset=1,thin=1)
            for item in trial:item.update(originMin=threshold,inset=1)
            if trial:break
    if not (mid or trial):
        # A moving enemy no longer covers its original axis. Re-evaluate its current facing.
        for inset in [2,1]:
            for threshold in (6,5,4,3,2):
                openp={p for p in reach if p not in blocked|spawns and sizes[p]>=6 and all(dist(p,q)>=threshold for q in origins) and all(dist(p,q)>=4 for q in friends) and any(q not in blocked|spawns for q in g[p]) and all(dist(p,d)>1 for d in doors)}
                cost={p:penalty(p)+10*(p in lanes) for p in openp}
                trial=parties('inside',inset=inset,thin=1)
                for item in trial:item.update(originMin=threshold,inset=inset,requireChangedFacing=True)
                if trial:break
            if trial:break
    if not (mid or trial):
        # Only a generic random enemy's square can be reclaimed after the draw.
        movable={tuple(row[10:12])for row in rs if row[16]==2 and row[13]==2 and not any(row[i]for i in [0,1,4,17,18,19,25,26,31])}
        fixed=blocked-movable
        for inset in (2,1):
            openp={p for p in reach if p not in fixed|spawns and sizes[p]>=6 and all(dist(p,q)>=6 for q in origins) and all(dist(p,q)>=4 for q in friends) and any(q not in fixed|spawns for q in g[p]) and all(dist(p,d)>1 for d in doors)}
            cost={p:penalty(p)+10*(p in lanes)+10*(p in movable) for p in openp}
            trial=parties('inside',inset=inset,thin=1)
            for item in trial:item.update(originMin=6,inset=inset,requireChangedFacing=True,requireVacated=[a for a in [item['leader']]+item['pool'] if a in movable])
            if trial:break

    start=[p for p in g if any(dist(p,q)<=2 for q in origins)]
    access=dict.fromkeys(approach,1)
    for k in (2,3):
        wider={p:[q for d in DIR if (q:=add(p,d))in g and all(abs(t[p][0]-t[q][0])<=k for t in views)]for p in g}
        for p in flood(wider,start):access.setdefault(p,k)
    duo=[]
    for p in smallEdge:
        qs=[q for q in g[p] if q not in blocked|spawns|lanes and (rim(q,w,h)>=1 or exits.get(q)==exits[p])
            and all(dist(q,o)>=6 for o in origins) and all(dist(q,o)>=4 for o in blocked-enemy)
            and all(dist(q,d)>1 for d in doors)]
        if qs:duo.append(dict(leader=p,pool=qs))
    solo=[dict(leader=p,pool=[]) for p in smallEdge]
    pools=(opening,mid,edge,trial,duo,solo)
    for pool in pools:
        for a in pool:a['routeStep']=access.get(a['leader'],0)
        pool.sort(key=lambda a:a['routeStep'] or 99)
    return pools,strict,reach

def grid(blob):
    scene=archive(blob)[1].entry(0)
    w,h=struct.unpack_from('<HH',scene,0x56)
    if not (1<w<=32 and 1<h<=32 and w*h==u16(scene,0x50)):
        raise ValueError('Invalid rival map dimensions')
    at=u32(scene,0x28)+16
    mat=u32(scene,0x38)+16
    cells={}
    for y in range(h):
        for x in range(w):
            length=u32(scene,at)
            if length<76 or at+length>len(scene):raise ValueError('Invalid rival map tile')
            code=scene[at+72]
            cells[x,y]=(u16(scene,at+70),u16(scene,mat+32*code) if code<32 else 65535,
                        u16(scene,at+74),code,scene[at+73])
            at+=length
    return cells,(w,h)

def checksum(data):
    h=2166136261
    for x in data:h=((h^x)*16777619)&0xffffffff
    return h

def cell(p):return p[0]+32*p[1]

class Compiler:
    def __init__(self,read,rules,dry):
        self.read=read
        self.catalog=json.loads(Path(__file__).with_name('rival_exits.json').read_bytes())
        self.dry={i for i in dry if i not in (27,29,41,42,47,48,50) and i<rules.count
                  and not any(rules.row(i)[k] for k in (16,17,29)) and 255 not in rules.row(i)[1:4]}
        self.events=defaultdict(set)
        self.doors=defaultdict(set)
        events=Xlce(archive(read('event/event_data.dat'))[1].entry(2))
        if events.row_size!=20:raise ValueError('Unsupported progression event table')
        for i in range(events.count):
            r=events.row(i)
            p=tuple(r[12:14])
            self.events[u16(r,0)].add(p)
            if r[14]:self.doors[u16(r,0)].add(p)
        self.cache={}
        self.data=bytearray()
        self.index=defaultdict(dict)

    def board(self,number,name):
        if name not in self.cache:
            blob=self.read('bg/'+name+'.dat')
            cells,size=grid(blob)
            self.cache[name]=cells,size,hashlib.sha256(blob).hexdigest()
        return self.cache[name]

    def compile(self,key,bindings,stage,rows):
        nums=sorted({num for num,_,_ in bindings})
        if any(str(n) not in self.catalog for n in nums) or len(nums)>2:return None
        origins={o for _,_,o in bindings if o!=(255,255)}
        views=[]
        dims=set()
        exits={}
        for n in nums:
            desc=self.catalog[str(n)]
            named={name for num,name,_ in bindings if num==n}
            files=desc['files']
            exact=named.issubset(files)
            for name in sorted(named|files.keys()):
                t,size,digest=self.board(n,name)
                views.append(t)
                dims.add(size)
                exact &= digest==files.get(name)
            if exact and len(nums)==1:
                exits={tuple(p):side for side,run in desc['exits'].items() for p in run}
        events=set.union(*(self.events[n] for n in nums))
        doors=set.union(*(self.doors[n] for n in nums))
        spawns={tuple(stage[i:i+2]) for i in range(60,78,3)
                if any(stage[i:i+3]) and 255 not in stage[i:i+2]}
        safe=set.intersection(*[{p for p,(z,k,obj,_,override) in v.items()
                                if obj==65535 and not override and k in self.dry and z<127} for v in views])-events
        g={p:tuple(q for d in DIR if (q:=add(p,d)) in safe and
                   all(abs(t[p][0]-t[q][0])<=1 for t in views)) for p in sorted(safe)}
        exits={p:v for p,v in exits.items() if p in g and p not in spawns and all(dist(p,d)>1 for d in doors)}
        w,h=next(iter(dims)) if len(dims)==1 else (0,0)
        result=formations(g,views,w,h,origins,rows,spawns,doors,exits)
        if not result:return None
        pools,strict,reach=result
        if not pools[0]:return None
        if not w:pools=(pools[0],[],[],[],[],[])
        # One byte per tile. High bit marks approved exits. 255 is impassable.
        heights=bytearray([255])*1024
        for p in g:
            if p not in spawns and all(dist(p,d)>1 for d in doors):
                heights[cell(p)]=views[0][p][0] | (128 if p in exits else 0)
        st,sig=key.split('_')
        record=bytearray(struct.pack('<4sIIIHHBB6B',b'RVA1',int(st),int(sig,16),
                    checksum(bytes(r[12] for r in rows)),nums[0],nums[-1],w,h,*map(len,pools)))
        record.extend(heights)
        for pool in pools:
            for a in pool:
                pts=[a['leader']]+a['pool']
                pairs=a.get('pairs',())
                assert all(heights[cell(p)]!=255 for p in pts)
                record.extend(struct.pack('<8H4B8B',*map(cell,pts),*([0]*(8-len(pts))),
                    len(pts),len(pairs),a['routeStep'],0,
                    *(x|(y<<4) for x,y in pairs),*([0]*(8-len(pairs)))))
        self.index[int(st)//32][key]=(len(self.data),len(record),checksum(record))
        self.data.extend(record)
        # The legacy lists stay within their original fixed capacities.
        # Keep the first group together, then add distinct safe spares.
        def flatten(group):
            return list(dict.fromkeys(p for a in group for p in [a['leader']]+a['pool']))
        ranked=flatten(pools[0])
        others=sorted(strict-set(ranked),key=lambda p:(reach[p],p))
        opening=(ranked+others)[:9]
        backup=[p for p in flatten(pools[2])+ranked+others if p not in opening]
        return opening,list(dict.fromkeys(backup))[:18],flatten(pools[1])[:18],(w,h) if w else None

    def directory(self):
        # Suspended battles from before the atlas only stored the leader
        # tile. Preserve the ordering needed to reconstruct those groups.
        old=json.loads(Path(__file__).with_name('rival_previous.json').read_bytes())
        text='\r\n[RivalAtlas]\r\nVersion=1\r\n'
        for bank,d in sorted(self.index.items()):
            text+=f'\r\n[RivalLayouts{bank}]\r\n'
            for key,(offset,size,hash_) in sorted(d.items()):
                text+=f'{key}={offset:08x}{size:08x}{hash_:08x}\r\n'
            previous=[(k,old[k]) for k in sorted(d) if k in old]
            if previous:
                text+=f'\r\n[RivalPrevious{bank}]\r\n'
                for key,tiles in previous:text+=f'{key}={tiles}\r\n'
        return text
