"""Merge files whose layout is known, record by record. Bytes nobody has explained stay together."""
from collections import Counter
from functools import lru_cache
import json
from pathlib import Path
import re
import struct

from tools.menu_mods.compiler.class_text import Txte
from tools.menu_mods.compiler.tor_formats import Pakd, Xlce

BATTLE = 'battle/battle_data_release.dat'
MENU = 'menu/menu_data.dat'
TABLES = {11: ('Equipment', 'armament'), 13: ('Items', 'commodity'),
          14: ('Classes', 'class'), 16: ('Spells & abilities', 'effect'),
          17: ('Battle settings', None), 18: ('Accuracy formulas', 'formula_hit_rate'),
          19: ('HP damage formulas', 'formula_hp_damage'), 20: ('HP healing formulas', 'formula_hp_restore'),
          21: ('MP damage formulas', 'formula_mp_damage'),
          23: ('Character sheets', 'template'),
          25: ('Skills', None), 26: ('Statuses', None), 27: ('AI profiles', None)}
TITLES = {1: 'Weapon pictures', 24: 'Terrain rules', 36: 'Factions', 38: 'Special class changes', 39: 'Active skill states', 44: 'Buried treasure',
          45: 'Starting areas', 49: 'Experience by level', 51: 'Who learns which spell', 54: 'Seasonal weather', 64: 'Relics',
          67: 'Bonus objectives', 68: 'Bonus objectives', 69: 'Bonus objectives', 70: 'Bonus rewards', 72: 'Automatic spells',
          73: 'Automatic finishers', 74: 'Sprites', 79: 'Victory experience by level'}
MENU_TITLES = {26: ('Shops', 'shop'), 29: ('Auction rewards', None), 30: ('Recruit clan chances', None), 33: ('Deneb’s shop route', None)}
TITLE_OF_FILE = (('battle/entry/', 'Battles'), ('event/scene/', 'Story'), ('event/chapter/', 'Story'), ('bg/', 'Maps'), ('object/', 'Sprites'),
                 ('menu/mapname/', 'Place names on the map'), ('menu/texture_x4/', 'Icons and pictures'), ('menu/menu_classface', 'Portraits'),
                 ('localize/', 'Texts'), ('effect/', 'Spell visuals'), ('worldmap/', 'World map'), ('system/', 'World map'),
                 ('event/event_data', 'Story'), ('WarrenReport/', 'Warren Report'), ('', 'Other files'))
# Tables that may grow: every row stands for its own number.
INDEXED = {11, 13, 14, 16, 23, 25, 26, 27, 51, 67, 70}
# Tables whose clashing additions got other numbers before (project_merge_numbers.py): one number is one thing in both.
SETTLED = {11, 13, 14, 16, 23, 25, 27}
RELICS, SPRITES = 64, 74
SCHEMAS = Path(__file__).resolve().parents[1]/'web/data/schemas'


class Undecided(Exception):
    """Both projects change the same thing in a way that has to be asked for the whole."""


def scalar(base, current, incoming):
    if current == incoming or incoming == base:
        return True, current
    if current == base:
        return True, incoming
    return False, None


def table_tail(table):
    return table.data[table.header + table.count*table.row_size:]


def shape(table):
    return table.data[:4] + table.data[8:table.header]


def pack_shape(pack):
    return (len(pack), pack.data[:8], pack.data[12+4*len(pack):pack.offsets[0]], pack.data[pack.total_size:])


def pure_rows(table):
    tail = table_tail(table)
    return len(tail) <= 16 and not any(tail)


def blank(row):
    return row is None or not any(row) or all(value == 255 for value in row)


@lru_cache(maxsize=None)
def fields(schema, row_size):
    if not schema:
        return []
    spec = json.loads((SCHEMAS/(schema+'.json')).read_bytes())
    if spec['rowSize'] != row_size:
        return []
    labels = Counter(field['label'] for group in spec['groups'] for field in group['fields'])
    result = sorted(((field['offset'], field['offset']+field['size'],
                      field if labels[field['label']] == 1 or not group['label'].strip('= ')
                      else {**field, 'label': f"{group['label'].strip('= ')}: {field['label']}"})
                     for group in spec['groups'] for field in group['fields']), key=lambda span: span[:2])
    return joined_spans(result, row_size)


def joined_spans(result, row_size):
    if any(start < 0 or end > row_size or start >= end for start, end, _ in result):
        return []
    spans=[]
    for start,end,field in result:
        if spans and spans[-1][1]>start:
            old_start,old_end,old_field=spans.pop()
            label=old_field['label'].split(' / ')[0]
            spans.append((old_start,max(old_end,end),{'type':'bytes','label':label+' / shared bytes'}))
        else:
            spans.append((start,end,field))
    return spans


class Records:
    """How the rows of one table are shown and taken apart."""

    def __init__(self, names, index, title, spans, record):
        self.names, self.index, self.title, self.spans, self.record = names, index, title, spans, record

    def location(self, number, label=None):
        return (self.title, self.record(number)) + ((label,) if label else ())

    def value(self, field, data):
        if field['type'] == 'bytes':
            return data.hex(' ')
        number = int.from_bytes(data, 'little', signed=field['type'] == 'int')
        kind = self.names.reference(self.index, field['offset'], field['size'])
        if kind:
            return self.names.of(kind, number)
        if field.get('ref', '').startswith('name') and self.index in TABLES:
            called = self.names.text(self.names_key(field['ref'], number))
            return f'{called} (#{number})' if called else f'#{number}'
        label = next((label for value, label in field.get('options', []) if value == number), None)
        return f'{label} ({number})' if label else str(number)

    def summary(self, row):
        """The first few values of a whole record."""
        if row is None or not any(row):
            return 'Empty'
        parts=[f"{field['label']}: {self.value(field,row[start:end])}" for start,end,field in self.spans if any(row[start:end])]
        return ' · '.join(parts[:8]) or row.hex(' ')

    @staticmethod
    def names_key(ref, number):
        prefix, width = {'nameArms': ('ARMSTEXT_LC_ARMS_', 3), 'nameEffect': ('EFFECTTEXT_LC_EFFECT_', 3), 'nameSkill': ('SKILLTEXT_LC_SKILL_', 3),
                         'nameCommodity': ('COMMODITYTEXT_LC_COMMODITY_', 3)}.get(ref, ('', 0))
        return f'{prefix}{number:0{width}d}_NAME'


def battle_records(names, index, row_size):
    title, schema = TABLES.get(index, (TITLES.get(index, f'Battle data table {index}'), 'skill' if index == 25 else None))
    if index == 25:
        schema = 'skill'
    from .project_merge_names import STAGE_FIELDS, set_fields
    if index in (17, 51):
        spans = own_spans(STAGE_FIELDS if index == 17 else set_fields(row_size), row_size)
    else:
        spans = fields(schema, row_size)
    return Records(names, index, title, spans, lambda number: names.record(index, number))


def own_spans(rows, row_size):
    return joined_spans(sorted(((f['offset'], f['offset'] + f['size'], f) for f in rows), key=lambda span: span[:2]), row_size)


def unit_records(names, row_size, called):
    from .project_merge_names import UNIT_FIELDS
    return Records(names, 'unit', 'Battles', own_spans(UNIT_FIELDS, row_size) if row_size == 196 else [], called)


def merge_row(choose, about, number, base, current, incoming):
    resolved, value = scalar(base, current, incoming)
    if resolved:
        return value
    result = bytearray(current)

    def unknown(start, end):
        """Bytes without a name: in fours, which is the most one value takes."""
        at = start
        while at < end:
            stop = min(end, at - at % 4 + 4)
            result[at:stop] = choose(about.location(number, f'Details {at:X}–{stop-1:X}'), base[at:stop], current[at:stop], incoming[at:stop],
                                     again=f'{about.index}:{number}:{at}')
            at = stop
    cursor = 0
    for start,end,field in [*about.spans,(len(base),len(base),None)]:
        unknown(cursor, start)
        if field:
            result[start:end] = choose(about.location(number, field['label']), base[start:end], current[start:end],
                                       incoming[start:end], show=lambda data: about.value(field,data), again=f'{about.index}:{number}:{start}')
        cursor = end
    return bytes(result)


def merge_table(choose, about, entries, grows):
    base,current,incoming = map(Xlce,entries)
    if len({shape(t) for t in (base,current,incoming)})!=1:
        raise Undecided
    resized = len({t.count for t in (base,current,incoming)})!=1
    if resized and (min(current.count,incoming.count)<base.count or not all(map(pure_rows,(base,current,incoming)))):
        raise Undecided
    if resized and not grows and min(current.count,incoming.count)>base.count and current.data!=incoming.data:
        raise Undecided                                  # both add rows, and nobody knows what their numbers mean
    rows=[]
    for ident in range(max(current.count,incoming.count)):
        a,b,c=(table.row(ident) if ident<table.count else None for table in (base,current,incoming))
        if a is not None and blank(a) and not (blank(b) or blank(c)) and about.index not in SETTLED:
            rows.append(choose(about.location(ident),a,b,c,show=about.summary,reason='Both projects use this free place for something of their own.'))
        elif a is not None:
            rows.append(merge_row(choose,about,ident,a,b,c))
        elif blank(c) or blank(b) or b==c:
            rows.append(c if blank(b) and c is not None else b)
        elif about.index in SETTLED:
            rows.append(merge_row(choose,about,ident,bytes(base.row_size),b,c))
        else:
            rows.append(choose(about.location(ident),None,b,c,show=about.summary,reason='Both projects add a record with this number.'))
    if not resized:
        tails=[table_tail(t) for t in (base,current,incoming)]
        resolved,tail=scalar(*tails)
        if not resolved:
            raise Undecided
        return base.data[:base.header]+b''.join(rows)+tail
    header=bytearray(base.data[:base.header])
    struct.pack_into('<I',header,4,len(rows))
    data=bytes(header)+b''.join(rows)
    return data+b'\0'*(16-len(data)%16)


def merge_keyed(choose, about, entries, key):
    """A list whose rows belong to the number they carry, not to their place."""
    tables=list(map(Xlce,entries))
    if len({shape(t) for t in tables})!=1 or not all(map(pure_rows,tables)):
        raise Undecided
    lists=[[t.row(i) for i in range(t.count)] for t in tables]
    maps=[{key(row): row for row in rows} for rows in lists]
    if any(len(m)!=len(rows) for m,rows in zip(maps,lists)):
        raise Undecided
    base,current,incoming=maps
    out=[]
    for ident in [*current,*(k for k in incoming if k not in current)]:
        a,b,c=(m.get(ident) for m in maps)
        if a is not None and None not in (b,c):
            row=merge_row(choose,about,ident,a,b,c)
        else:
            row=choose(about.location(ident),a,b,c)
        if row is not None:
            out.append(row)
    from .project_merge_files import table_with
    return table_with(tables[1],out)


def merge_sprites(choose, about, entries):
    """The list of sprites: every row ends in the name of its files, which stands behind the table."""
    tables=list(map(Xlce,entries))
    if len({shape(t) for t in tables})!=1 or tables[0].row_size!=24:
        raise Undecided
    maps=[]
    for table in tables:
        rows={}
        for number in range(table.count):
            row=table.row(number)
            at=struct.unpack_from('<Q',row)[0]
            rows[struct.unpack_from('<I',row,8)[0]]=(table.data[at:table.data.index(0,at)],row[8:])
        if len(rows)!=table.count:
            raise Undecided
        maps.append(rows)
    base,current,incoming=maps
    merged={}
    for ident in [*current,*(k for k in incoming if k not in current)]:
        value=choose(about.location(ident),*(m.get(ident) for m in maps),show=lambda pair: pair[0].decode('ascii','replace') if pair else 'Absent')
        if value is not None:
            merged[ident]=value
    header=bytearray(tables[1].data[:tables[1].header])
    struct.pack_into('<I',header,4,len(merged))
    rows,strings,at=bytearray(),bytearray(),len(header)+24*len(merged)
    at=(at+15)&~15
    for name,rest in merged.values():
        rows+=struct.pack('<Q',at+len(strings))+rest
        strings+=name+b'\0'
        strings+=bytes(-len(strings)%16)
    return bytes(header+rows).ljust(at,b'\0')+bytes(strings)


def merge_text(choose, names, entries):
    from .project_merge_numbers import words
    tables=list(map(Txte,entries))
    if len({t.header[:4]+t.header[8:] for t in tables})!=1:
        raise Undecided
    records=[]
    for table in tables:                            # some languages have a key twice, for two places on the screen
        seen={}
        records.append({(r[0],seen.setdefault(r[0],[]).append(0) or len(seen[r[0]])): r for r in table.rows})
    keys=dict.fromkeys(key for mapping in records for key in mapping)
    rows=[]
    for key in keys:
        values=[r.get(key) for r in records]
        resolved,row=scalar(*values)
        if not resolved:
            called,part=names.key(key[0].decode('utf-8'))
            # One answer for all languages of the text.
            row=choose(('Texts',called,part) if part else ('Texts',called),*values,again=key,
                       show=lambda value: words(value[1]) if value else 'Absent')
        if row is not None:
            rows.append(row)
    header=tables[0].header
    result=bytearray(header+b'\0'*(32*len(rows)))
    struct.pack_into('<I',result,4,len(rows))
    for i,row in enumerate(rows):
        for column,value in enumerate(row):
            struct.pack_into('<Q',result,len(header)+32*i+8*column,len(result))
            result.extend(value+b'\0')
    result.extend(b'\0'*(16-len(result)%16))
    assert Txte(result).rows==rows
    return bytes(result)


def regrouped(*contents):
    """Both projects added units to a battle, or took some out: a unit's place no longer means the same unit."""
    base,a,b=contents
    if None in contents or scalar(*contents)[0]:
        return False
    units=[Pakd(content).entry(0) for content in contents]
    return not scalar(*units)[0] and len({Xlce(data).count for data in units})!=1


def merge_battle_file(choose, names, path, entries):
    """The units of one battle, and the sprites that are loaded for them."""
    packs=list(map(Pakd,entries))
    if any(len(p)!=2 for p in packs):
        raise Undecided
    units=[p.entry(0) for p in packs]
    resolved,data=scalar(*units)
    if not resolved:
        tables=list(map(Xlce,units))
        if len({t.count for t in tables})!=1:
            raise Undecided                           # units were added or taken out: their places no longer match
        battle=names.battle(path)

        def called(number):
            row=next((t.row(number) for t in tables[1:]),b'')
            who=names.plain('name',int.from_bytes(row[:2],'little')) or names.plain('class',row[6])
            return f'{battle}: unit {number+1}'+(f', {who}' if who else '')
        data=merge_table(choose,unit_records(names,tables[0].row_size,called),units,False)
    looks=[]
    for pack in packs:
        part=pack.entry(1)
        count=struct.unpack_from('<I',part)[0]
        if 16+8*count>len(part):
            raise Undecided
        looks.append([struct.unpack_from('<II',part,16+8*i) for i in range(count)])
    base,current,incoming=looks
    merged=[p for p in current if p in incoming or p not in base]
    merged+=[p for p in dict.fromkeys(incoming) if p not in current and p not in base]
    if merged==current:
        part=packs[1].entry(1)
    elif merged==incoming:
        part=packs[2].entry(1)
    else:
        part=struct.pack('<I',len(merged))+packs[1].entry(1)[4:16]+b''.join(struct.pack('<II',*p) for p in merged)
        part+=bytes(-len(part)%16)
    from .project_merge_files import build_pack
    return build_pack([data,part])


def merge_part(choose, names, path, index, entries):
    """One part of an archive both projects changed."""
    head={entry[:4] for entry in entries}
    if path==BATTLE:
        if head=={b'xlce'}:
            about=battle_records(names,index,Xlce(entries[0]).row_size)
            if index==RELICS:
                about.record=lambda number: names.of('equipment',number)
                return merge_keyed(choose,about,entries,lambda row: int.from_bytes(row[:2],'little'))
            if index==SPRITES:
                return merge_sprites(choose,about,entries)
            return merge_table(choose,about,entries,index in INDEXED)
    elif path==MENU and head=={b'xlce'}:
        title,schema=MENU_TITLES.get(index,('Menus',None))
        size=Xlce(entries[0]).row_size
        about=Records(names,None,title,fields(schema,size),lambda number: f'Entry {number}')
        if index==26:
            about.record=lambda number: names.of('thing',number)
            return merge_keyed(choose,about,entries,lambda row: int.from_bytes(row[:2],'little'))
        return merge_table(choose,about,entries,False)
    if head=={b'txte'}:
        return merge_text(choose,names,entries)
    if head=={b'xlce'}:
        size=Xlce(entries[0]).row_size
        title=next(title for start,title in TITLE_OF_FILE if path.startswith(start))
        name=path.rsplit('/',1)[-1]
        return merge_table(choose,Records(names,None,title,[],lambda number: f'{name}, list {index}, entry {number}'),entries,False)
    if head=={b'pakd'}:
        return merge_pack(choose,names,path,entries,f'{index}.')
    raise Undecided


def merge_pack(choose, names, path, entries, inside=''):
    """An archive part by part: by their numbers if they have some, else by their places."""
    from .project_merge_files import build_pack, pack_ids, replaced
    packs=list(map(Pakd,entries))
    ids=[pack_ids(p) for p in packs]
    if all(ids) and any(i!=ids[0] for i in ids) and all(len(set(i))==len(i) for i in ids):
        maps=[dict(zip(i,(p.entry(k) for k in range(len(p))))) for i,p in zip(ids,packs)]
        merged={}
        for ident in sorted(set().union(*maps)):
            values=[m.get(ident) for m in maps]
            resolved,data=scalar(*values)
            if not resolved:
                if None in values:
                    raise Undecided
                data=merge_part(choose,names,path,f'{inside}{ident}' if inside else ident,values)
            if data is not None:
                merged[ident]=data
        return build_pack(list(merged.values()),list(merged))
    if min(len(p) for p in packs[1:])<len(packs[0]):
        raise Undecided
    if len({len(p) for p in packs})!=1:
        longest=max(packs[1:],key=len)
        other=packs[1] if longest is packs[2] else packs[2]
        if any(other.entry(i)!=longest.entry(i) for i in range(len(packs[0]),len(other))):
            raise Undecided
    else:
        longest=packs[1]
        if len({pack_shape(p) for p in packs})!=1:
            raise Undecided
    replacements={}
    for index in range(len(packs[0])):
        parts=[p.entry(index) for p in packs]
        resolved,data=scalar(*parts)
        if not resolved:
            place=f'{inside}{index}' if inside else index
            if isinstance(choose,Whole) or inside:
                data=merge_part(choose,names,path,place,parts)
            else:
                mark=choose.mark()
                try:
                    data=merge_part(choose,names,path,place,parts)
                except (Undecided,ValueError,IndexError,struct.error,UnicodeError):
                    choose.back_to(mark)
                    title=(TITLES.get(index) or TABLES.get(index,('Battle data',None))[0]) if path==BATTLE else MENU_TITLES.get(index,('Menus',None))[0] if path==MENU else title_of(path,names)[1]
                    data=choose((title,f'The whole list ({path}, part {index})'),*parts,whole=True,
                                reason='Both projects change this list in a way that cannot be combined.')
        if data!=longest.entry(index):
            replacements[index]=data
    return replaced(longest,replacements) if replacements else longest.data


class Whole:
    """Asks nothing: the first question means that the file has to be asked for as a whole."""

    def __call__(self, location, base, current, incoming, **_):
        resolved,value=scalar(base,current,incoming)
        if resolved:
            return value
        raise Undecided


def asked_in_parts(path):
    """Files whose parts have names somebody can choose by."""
    return path in (BATTLE,MENU) or path.startswith('localize/') or re.fullmatch(r'battle/entry/entry_unit_\w+\.dat',path,re.I)


def merge_content(choose, names, path, base, current, incoming):
    """The unpacked file from its three versions. Undecided: somebody has to pick the whole file."""
    resolved,value=scalar(base,current,incoming)
    if resolved:
        return value
    if base is None or any(value[:4]!=b'pakd' for value in (base,current,incoming)):
        raise Undecided
    ask=choose if asked_in_parts(path) else Whole()
    try:
        if re.fullmatch(r'battle/entry/entry_unit_\w+\.dat',path,re.I):
            return merge_battle_file(ask,names,path,(base,current,incoming))
        return merge_pack(ask,names,path,(base,current,incoming))
    except (ValueError,IndexError,struct.error,UnicodeError) as error:
        raise Undecided from error


def title_of(path, names):
    """(group, name) for a question about a whole file."""
    group=next(title for start,title in TITLE_OF_FILE if path.startswith(start))
    if group=='Battles':
        return group,names.battle(path)
    return group,path
