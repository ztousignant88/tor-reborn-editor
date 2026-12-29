"""Compile v4 numerical parameters for the game-side classifier. No unit imagery."""
import json, struct, hashlib, zlib

def build(folder, out, catalog):
    base=folder/'parameters'
    rows=sorted(catalog.items())
    profiles=json.loads((base/'styles.json').read_bytes())
    params=(base/'styles.bin').read_bytes()
    assert hashlib.sha256(params).hexdigest()==profiles['hash']
    data=bytearray()
    for family in ('context','outline'):
        weights=(base/(family+'.bin')).read_bytes()
        assert len(weights)==45056*4*3
        data+=weights
    nodes,leaves=[],[]
    def visit(v):
        if len(v)==8:
            leaves.append(bytes(v))
            return -len(leaves)
        feat,cut,left,right=v
        assert 0<=feat<75 and cut==int(cut)
        idx=len(nodes)
        nodes.append(None)
        nodes[idx]=struct.pack('<iiHh',visit(left),visit(right),feat,int(cut))
        return idx
    roots=[visit(t) for t in json.loads((base/'corners.json').read_bytes())]
    assert len(roots)==7
    header=['#define PF_NODES '+str(len(nodes)),'#define PF_LEAVES '+str(len(leaves)),
            'static const int pf_roots[]={'+','.join(map(str,roots))+'};']
    data+=b''.join(nodes)+b''.join(leaves)
    assert len(data)%4==0
    tones=(base/'tones.bin').read_bytes()
    assert len(tones)==12*45056*4 and hashlib.sha256(tones).hexdigest()==profiles['tones']
    data+=bytes((-len(data))%64)
    header.append('#define PF_TONE_WEIGHTS '+str(len(data)//4))
    data+=tones
    spans=[]
    header.append('static const unsigned short pf_regions[][4]={')
    start=0
    for cells in profiles['layouts']:
        spans.append((start,len(cells)))
        for region in cells:
            assert len(region)==4 and all(0<=n<=512 for n in region)
            header.append('{'+','.join(map(str,region))+'},')
        start+=len(cells)
    header.append('};')
    styles={(entry['actor'].casefold(),entry['sheet']):entry for items in profiles['bySheet'].values() for entry in items}
    header.append('static const PfStyle pf_style[][2]={')
    for actor,_ in rows:
        sheets=[]
        for sheet in range(2):
            k=styles.get((actor.casefold(),sheet))
            if not k: assert actor=='DorgaluaXL'
            offs=0
            if k and k['length']:
                v=zlib.decompress(params[k['offset']:k['offset']+k['length']])
                assert len(v)==49600
                offs=len(data)
                data+=v
            limits=(k or {}).get('outlines') or [101]*8
            assert len(limits)==8 and all(0<=t<=101 for t in limits)
            pos,count=spans[k['layout']] if k else (0,0)
            sheets.append('{'+str(offs)+',{'+','.join(map(str,limits))+'},'+str(pos)+','+str(count)+'}')
        header.append('{'+','.join(sheets)+'},')
    header.append('};')
    # Independent XL model appended after the complete shared v4 parameter block.
    xl=(base/'dorgalua_xl.bin').read_bytes()
    if len(xl)!=356352 or hashlib.sha256(xl).hexdigest()!='b080dc88a50784146b8874bfce85207326f6131448ae8362ff53bdf0a0ecdfec':
        raise ValueError('Incorrect Dorgalua XL weights')
    data+=bytes((-len(data))%64)
    header.append('#define PF_XL_OFFSET '+str(len(data)))
    header.append('#define PF_XL_ACTOR '+str(sorted(catalog).index('DorgaluaXL')))
    data+=xl
    header.append('#define PF_BYTES '+str(len(data)))
    (out/'pf_model.h').write_text('\n'.join(header)+'\n',encoding='ascii')
    (out/'pf_model.bin').write_bytes(data)
