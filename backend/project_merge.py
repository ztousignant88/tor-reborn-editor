"""Preview and save merges of two saved editor projects."""
from collections import defaultdict
from hashlib import sha1, sha256
import json
import os
from pathlib import Path
import re
import shutil
import struct
import sys
from uuid import uuid4

from . import art_registry
from . import battle_encounters
from . import icon_import
from . import modprep_equipperms
from . import modprep_groups
from . import modprep_sets
from . import modprep_spellsets
from . import starting_status_settings
from . import world_map
from tools.menu_mods.compiler.tor_formats import DatArchive, Pakd, Xlce
from . import project_merge_files
from . import project_merge_formats as formats
from . import project_merge_integrated as integrated
from . import project_merge_names
from . import project_merge_numbers as numbers
from . import project_merge_story as story
from .standalone import apply_result, clean_game, containers, credits

GROUPS = {
    'communityClassGroups': ('Class-change groups', modprep_groups.settings, modprep_groups.GROUP_START, modprep_groups.GROUP_LIMIT, 'templates'),
    'communityEquipmentSets': ('Equipment sets', modprep_sets.settings, modprep_sets.FIRST, modprep_sets.LIMIT, 'members'),
    'communitySpellSets': ('Spell permission groups', modprep_spellsets.settings, modprep_spellsets.FIRST, modprep_spellsets.LIMIT, 'classes'),
    'communitySkillSets': ('Skill permission groups', lambda rows: modprep_spellsets.settings(rows,'skill'), modprep_spellsets.FIRST, modprep_spellsets.SKILL_LIMIT, 'classes'),
    'communityEquipmentPermissions': ('Equipment permission groups', modprep_equipperms.settings, modprep_equipperms.FIRST, modprep_equipperms.LIMIT, 'classes'),
}
LINKED_SETTINGS = {'aiChoices', 'trapAiProfile', 'trapAiEnabled', 'specialClassChange', 'advancedBeastFamilies',
                   'genericSpecialRecruitment', 'equipmentSetBonuses', 'equipmentSetFreeSkills',
                   'modPreparation', 'rougesReborn', 'throwReborn', 'proficiencyII', 'pspSpellRuntime',
                   'pspActionSkills', 'pspResourceSkills', 'pspActionValues', 'rogueBalance', 'throwFinisherBalance'}
ENGLISH = 'localize/LocalizeText_en-us.dat'
HASH = re.compile(r'[0-9a-f]{40}')
ABSENT = object()


def digest(data):
    return sha1(data).hexdigest()


def stable(value):
    return json.dumps(value,sort_keys=True,ensure_ascii=True,separators=(',',':')).encode()


def describe(value):
    if value is ABSENT or value is None:
        return 'Absent'
    if isinstance(value, bytes):
        return value.hex(' ') if len(value)<=24 else f'{len(value):,} bytes · {digest(value)[:10]}'
    if isinstance(value, bool):
        return 'On' if value else 'Off'
    if isinstance(value, str):
        return value
    return json.dumps(value, ensure_ascii=False)


def remember_base(config, data, atomic):
    root=config.project_root/'.merge-bases'
    path=root/digest(data)
    if not path.is_file():
        root.mkdir(parents=True,exist_ok=True)
        atomic(path,data)


CHANGED = 'Both projects changed this.'


class Questions:
    """What both projects changed. location: the group, the thing, and what about it."""

    def __init__(self, values):
        if not isinstance(values,dict) or any(not isinstance(key,str) or not re.fullmatch(r'[0-9a-f]{24}',key)
                                             or side not in ('current','incoming','both') for key,side in values.items()):
            raise ValueError('Invalid merge choices')
        self.values=values
        self.conflicts=[]
        self.asked={}

    def mark(self):
        return len(self.conflicts)

    def back_to(self, mark):
        """Forget the questions after this mark: something bigger is asked instead."""
        for conflict in self.conflicts[mark:]:
            del self.asked[conflict['id']]
        del self.conflicts[mark:]

    def __call__(self, location, base, current, incoming, *, reason=CHANGED, show=describe,
                 both=ABSENT, captions=None, again=None, whole=False):
        settled,value=formats.scalar(base,current,incoming)
        if settled:
            return value
        ident=sha256(stable([*location,again and str(again)])).hexdigest()[:24]
        options={'current':current,'incoming':incoming}
        if both is not ABSENT:
            options['both']=both
        if ident in self.asked:                       # the same text in another language
            return options[self.asked[ident]]
        picked=self.values.get(ident)
        if picked not in options:
            picked=None
        details={key:show(val)[:360] for key,val in options.items()} if captions is None else captions
        if whole:
            details={}
        self.asked[ident]=picked or 'current'
        self.conflicts.append({'id':ident,'location':list(location),'reason':'' if reason==CHANGED else reason,
                               'original':show(base)[:360] if base is not ABSENT and not whole and captions is None else None,
                               'options':{key:details.get(key,'') for key in options},'choice':picked})
        return options[picked or 'current']


def load_project(config, name):
    root=config.project_dir(name).resolve()
    if root.parent!=config.project_root.resolve():
        raise ValueError('Project folder escapes the projects directory')
    meta=config.project(name)
    files={}
    paths=set()
    for rel,entry in meta.get('files',{}).items():
        path=config.resolve(rel)
        if (config.rel(path)!=rel or rel.casefold() in paths or rel.casefold()=='filetable.bin'
                or path.suffix.lower() not in {'.dat','.bin','.efz'}):
            raise ValueError(f'Invalid project file path in {name}: {rel}')
        source=(root/'files'/rel).resolve()
        if (root/'files').resolve() not in source.parents or root not in source.parents:
            raise ValueError(f'Project file escapes its folder: {rel}')
        data=source.read_bytes()
        if len(data)!=entry['size'] or digest(data)!=entry['sha1']:
            raise ValueError(f'Project file changed in {name}: {rel}')
        if entry['base'] is not None and not HASH.fullmatch(entry['base']):
            raise ValueError(f'Invalid starting file hash: {rel}')
        paths.add(rel.casefold())
        files[rel]=(entry['base'],data)
    return meta,files


def find_base(config, rel, original):
    if original is None:
        return None
    for path in (config.project_root/'.merge-bases'/original, config.backup_root/rel, config.resolve(rel)):
        if path.is_file():
            data=path.read_bytes()
            if digest(data)==original:
                return data
    return None


class Common:
    """The files both projects started from. Where they started from different ones, the game's own."""

    def __init__(self, config, *projects):
        self.config,self.projects=config,projects
        self.game=clean_game.CleanGame(config.data_root,config.backup_root,config.project_root)
        self.raws,self.contents={},{}

    def raw(self, path):
        if path not in self.raws:
            starts={rows[path][0] for rows in self.projects if path in rows}
            data=find_base(self.config,path,next(iter(starts))) if len(starts)==1 else None
            if data is None and starts!={None} and path.lower() in self.game.stock:
                try:
                    data=self.game.read(path)
                except clean_game.NotOriginal:
                    pass
            self.raws[path]=data
        return self.raws[path]

    def content(self, path):
        if path not in self.contents:
            data=self.raw(path)
            self.contents[path]=containers.unpack(data)[2] if data is not None else None
        return self.contents[path]

    def stock_files(self):
        try:
            table=art_registry.parse(self.game.read('FileTable.bin'))
        except (clean_game.NotOriginal,FileNotFoundError):
            table=art_registry.parse(self.config.resolve('FileTable.bin').read_bytes())
        return {directory.id:{entry.id:entry.path for entry in directory.entries} for directory in table.directories}

    def class_names(self):
        content=self.content(ENGLISH)
        return {int(match[1]) for key in (numbers.texts(content) if content else ())
                if (match:=re.fullmatch(r'CLASS_TEXT_DATA_CLASS(\d+)_(?:MALE|FEMALE|HELP)',key))}


class Side:
    """One of the two projects, in the form the renumbering changes."""

    def __init__(self, name, meta, rows, runtime, original):
        self.name,self.rows=name,rows
        self.editor=json.loads(json.dumps(meta.get('editor') or {}))
        if 'customCharacters' not in self.editor and meta.get('customCharacters'):
            self.editor['customCharacters']=meta['customCharacters']
        self.files=project_merge_files.Files(rows,original)
        self.mods=runtime.project_settings({**meta,'editor':self.editor})

    def generated(self):
        """What Apply adds for the integrated battles and the World Map Events."""
        return battle_encounters.registrations(self.mods,world_map.custom(self.mods,self.editor))

    def registrations(self):
        return [*art_registry.registrations(self.editor.get('artEntries')),*self.generated()]


def captions(names):
    return {'current':f'From “{names[0]}”','incoming':f'From “{names[1]}”'}


def merge_files(ask, names, common, left, right):
    """{path: (SHA-1 of the starting file, data)} of both projects together."""
    mine,new=left.files.result(),right.files.result()
    own=captions((left.name,right.name))
    out=dict(mine)
    settled=merge_stories(ask,names,common,left,right,own)

    def start(path):
        starts={rows[path][0] for rows in (mine,new) if path in rows}
        if len(starts)==1:
            return next(iter(starts))
        raw=common.raw(path)
        return digest(raw) if raw is not None else mine[path][0]

    def put(path, content):
        if content is None:
            out.pop(path,None)
        elif path in mine and content==left.files.content(path):
            out[path]=(start(path),mine[path][1])
        elif path in new and content==right.files.content(path):
            out[path]=(start(path),new[path][1])
        else:
            kind,member,_=(left if path in mine else right).files.contents[path]
            out[path]=(start(path),containers.pack(kind,member,content))

    sprites=defaultdict(list)
    for path in sorted(set(mine)|set(new)):
        if path in settled:
            put(path,settled[path])
        elif path.startswith('object/'):
            sprites[re.sub(r'\d\d$','',path[7:-4]).casefold()].append(path)
        elif path not in mine:
            out[path]=new[path]
        elif path in new:
            put(path,merge_file(ask,names,common,path,left,right,own))
    for paths in sprites.values():
        # A sprite is several files, one for each colour: they stay together.
        if any(path in mine and path in new and not formats.scalar(common.raw(path),mine[path][1],new[path][1])[0] for path in paths):
            title=re.sub(r'\d\d$','',paths[0][7:-4])
            keep=ask(('Sprites',title),ABSENT,'current','incoming',captions=own,reason='Both projects change this sprite.')
        else:
            keep=None
        for path in paths:
            rows=[row for row in (mine.get(path),new.get(path)) if row]
            if keep:
                row=(mine if keep=='current' else new).get(path)
            else:
                row=rows[0] if len(rows)==1 else (start(path),formats.scalar(common.raw(path),mine[path][1],new[path][1])[1])
            out.pop(path,None)
            if row:
                out[path]=row
    return out


def merge_file(ask, names, common, path, left, right, own):
    """The unpacked file both projects have."""
    base,a,b=common.content(path),left.files.content(path),right.files.content(path)
    settled,value=formats.scalar(base,a,b)
    if settled:
        return value
    mark=ask.mark()
    try:
        if path.endswith('.efz') and base is not None:
            value=project_merge_files.merge_visuals(base,a,b)
            if value is not None:
                return value
        elif path.startswith('menu/texture_x4/') and base is not None:
            return merge_pictures(ask,names,common,path,left,right,own)
        else:
            return formats.merge_content(ask,names,path,base,a,b)
    except (formats.Undecided,ValueError,IndexError,struct.error,UnicodeError):
        pass
    ask.back_to(mark)
    keep=ask(formats.title_of(path,names),ABSENT,'current','incoming',captions=own,again=path,
             reason='Both projects change this, and it can only be taken as a whole.')
    return a if keep=='current' else b


def merge_pictures(ask, names, common, path, left, right, own):
    """An archive of icons or portraits, picture by picture."""
    labels=names.icons(path)
    for side in (right,left):
        for row in icon_import.catalog(side.editor.get('customIcons')):
            if icon_import.archive_path(row['bank'])==path:
                labels[icon_import.BANKS[row['bank']].format(row['id'])]=row['label']

    def resolve(name, *bodies):
        settled,value=formats.scalar(*bodies)
        if settled:
            return value
        match=re.fullmatch(r'icon_(\w+)_(\d+)',name)
        title=labels.get(name) or (f'{match[1].capitalize()} icon {int(match[2])}' if match else name)
        keep=ask(('Icons and pictures',title),ABSENT,'current','incoming',captions=own,again=(path,name))
        return bodies[1 if keep=='current' else 2]
    packs=[Pakd(content) for content in (common.content(path),left.files.content(path),right.files.content(path))]
    if any(len(pack)!=1 for pack in packs):
        raise formats.Undecided
    arcs=[project_merge_files.Pictures(pack.entry(0)) for pack in packs]
    bodies={}
    for name in [*arcs[1].rows,*(name for name in arcs[2].rows if name not in arcs[1].rows)]:
        body=resolve(name,*(arc.body(name) for arc in arcs))
        if body is not None:
            bodies[name]=body
    return project_merge_files.replaced(packs[1],{0:arcs[1].with_bodies(bodies)})


def merge_stories(ask, names, common, left, right, own):
    """{path: content or None} of the chapters and scenes that both projects change."""
    out={}
    for suffix in battle_encounters.CHAPTERS:
        chapter=f'event/chapter/chapter_{suffix}.dat'
        prefix='C'+suffix.upper() if suffix[0].isdigit() else suffix.upper()
        base=common.content(chapter)
        mine,new=(side.files.content(chapter) or base for side in (left,right))
        paths,scenes={},{}
        for path in {*left.files.rows,*right.files.rows}:
            match=story.SCENE.fullmatch(path)
            if match and match[1].upper()==prefix:
                paths[int(match[2])]=path
                values=common.content(path),left.files.content(path),right.files.content(path)
                if None not in values[1:] and not formats.scalar(*values)[0]:
                    scenes[int(match[2])]=values
        fights=[(stage,path) for stage,path in names.fights(prefix) if path in left.files.rows and path in right.files.rows
                and formats.regrouped(common.content(path),left.files.content(path),right.files.content(path))]
        touched=mine!=base or new!=base or any(path in side.files.rows for path in paths.values() for side in (left,right))
        crowded={stage for stage,_ in fights} if touched else set()
        if base is None or not scenes and not crowded and formats.scalar(base,mine,new)[0]:
            continue

        def whole_scene(stage, reason):
            return ask(('Story',names.scene(prefix,stage)),ABSENT,'current','incoming',captions=own,reason=reason,again=(prefix,stage))

        def one(location, a, b, reason):
            return ask(location,ABSENT,'current','incoming',captions=own,reason=reason)
        mark=ask.mark()
        try:
            together=story.Together(prefix,base,mine,new,scenes,crowded,whole_scene,one)
            content=together.run()
        except (ValueError,IndexError,KeyError,struct.error):
            ask.back_to(mark)
            continue                                          # asked as a whole file
        out[chapter]=content
        for stage in scenes:
            if stage not in together.lost:
                out[paths[stage]]=together.merged[stage]
        for stage,path in fights:
            if stage in together.lost:
                out[path]=(right if together.lost[stage]=='current' else left).files.content(path)
        for stage,side in together.lost.items():
            if stage in paths:
                out[paths[stage]]=(right if side=='current' else left).files.content(paths[stage])
    return out


def unique_records(a,b):
    return list({stable(row):row for row in [*a,*b]}.values())


def group_summary(rows):
    descriptions=[]
    for row in rows:
        details={key:value for key,value in row.items() if key not in ('id','name','levels')}
        if 'levels' in row:
            details['Learning levels']=', '.join(f'{ident}={level}' for ident,level in enumerate(row['levels']) if level!=255) or 'None'
        text='\n'.join(f'{key.capitalize()}: {describe(value)}' for key,value in details.items())
        descriptions.append(f"{row['name']} (#{row['id']})\n{text}")
    return '\n'.join(descriptions)


def merge_groups(choose, a, b, spec):
    title,validate,first,limit,exclusive=spec
    left={row['id']:row for row in validate(a)}
    right={row['id']:row for row in validate(b)}
    occupied=set(left)|set(right)
    result={}
    right_ids={}
    for ident in sorted(occupied):
        l,r=left.get(ident),right.get(ident)
        if l is None or r is None or l==r:
            result[ident]=dict(l or r)
            continue
        free=next((i for i in range(first,limit) if i not in occupied and i not in result),None)
        both=[l,{**r,'id':free}] if free is not None else ABSENT
        picked=choose((title,f'Group {ident}'),ABSENT,[l],[r],both=both,
                      reason=('The groups use the same ID. Keep both assigns the incoming group a free ID.'
                              if free is not None else 'The groups use the same ID and all group IDs are occupied.'),
                      show=group_summary)
        for row in picked:
            result[row['id']]=dict(row)
        if len(picked)==2:
            right_ids[ident]=free
    assignments=defaultdict(list)
    for ident,row in result.items():
        for member in row[exclusive]:
            assignments[member].append(ident)
    l_owner={member:ident for ident,row in left.items() for member in row[exclusive]}
    r_owner={member:right_ids.get(ident,ident) for ident,row in right.items() for member in row[exclusive]}
    for member, owners in assignments.items():
        if len(owners)>1:
            keep=choose((title,f'{exclusive.capitalize()} ID {member}'),ABSENT,l_owner[member],r_owner[member],
                        reason='This entry can belong to only one group.',show=lambda ident: result[ident]['name'])
            for ident in owners:
                if ident!=keep:
                    result[ident][exclusive]=[item for item in result[ident][exclusive] if item!=member]
    return validate(list(result.values()))


HIRING=('shopHiringPlan','shopHiringReopen','shopHiringRoster','shopHiringRotation')
# Groups of values that can be put together one by one, and other settings without a title of their own.
ONE_BY_ONE={'enemySkillRules':'Skills enemies may use','enemyClassMinimums':'From which rating enemies get a class','pspActionValues':'Values of the PSP skills',
            'randomEncounterValues':'Random encounters','rivalRules':'Rivals of Valeria','rogueBalance':'Rogue values','throwFinisherBalance':'Throw finishers'}
OTHER_TITLES={'classXpRate':'Class EXP rate','classXpCatchUpRate':'Class EXP catch-up rate','enemyTrainingTier':'Training battle rating',
              'classCharmAmounts':'Class EXP Charms','enemyClassCounts':'Number of extra enemy classes','enemyClassPercents':'Levels of extra enemy classes',
              'enemyClassRatings':'Enemy class ratings','openingPortrait':'Opening portrait','rivalOmissions':'Battles without rivals'}


def words(name):
    return re.sub(r'\b(mp|hp|psp)\b',lambda part: part[0].upper(),re.sub(r'(?<=[a-z])(?=[A-Z])',' ',name).lower().capitalize())


SETTING_TITLES={'versusPilot':'Versus battles','pspEquipmentRankTest':'Ranked equipment','mapBackdrops':'Map backdrops'}


def merge_registrations(choose, a, b, own):
    """Files the projects add to the game: one number, one file."""
    left,right=(art_registry.registrations(None if rows is ABSENT else rows) for rows in (a,b))
    result={row['path']:row for row in left}
    numbers_={(row['directory'],row['id']):row for row in left}
    for row in right:
        other=result.get(row['path']) or numbers_.get((row['directory'],row['id']))
        if other is None or other==row:
            result[row['path']]=row
            continue
        name=row['path'].rsplit('/',1)[-1]
        if choose(('Added files',name),ABSENT,'current','incoming',captions=own,again=row['path'],
                  reason='Both projects add a file with this name or number.')=='incoming':
            result.pop(other['path'],None)
            result[row['path']]=row
    return list(result.values())


def merge_keyed(choose, title, a, b, key, name, own):
    """Lists of things that have a number of their own."""
    def number(row):
        return tuple(row[k] for k in key) if isinstance(key,tuple) else row[key]
    left,right=({number(row): row for row in ([] if rows is ABSENT else rows or [])} for rows in (a,b))
    result=[]
    for ident in [*left,*(k for k in right if k not in left)]:
        rows=left.get(ident),right.get(ident)
        result.append(next(row for row in rows if row) if None in rows else
                      choose((title,name(rows[0])),ABSENT,*rows,show=lambda row: row_text(row),again=ident))
    return result


def row_text(row):
    return ' · '.join(f'{key}: {describe(value)}' for key,value in row.items() if value not in (None,'',0))


def merge_world(choose, names, a, b, own):
    """Places that were moved or renamed, and battles added to the world map."""
    result={'locations':{},'events':{}}
    for number in sorted(set(a['locations'])|set(b['locations']),key=int):
        l,r=a['locations'].get(number,{}),b['locations'].get(number,{})
        place=names.place(int(number)) or f'Place {number}'
        row={}
        position=choose(('World map',place,'Position'),ABSENT,l.get('position',ABSENT),r.get('position',ABSENT),
                        show=lambda value: ' / '.join(f'{v:g}' for v in value) if isinstance(value,(list,tuple)) else describe(value))
        if position is not ABSENT:
            row['position']=position
        titles=[{k: side[k] for k in ('title','art') if k in side} or ABSENT for side in (l,r)]
        name=choose(('World map',place,'Name'),ABSENT,*titles,show=lambda value: value['title'] if value is not ABSENT else describe(value))
        if name is not ABSENT:
            row.update(name)
        result['locations'][number]=row
    for slot in [slot for slot in world_map.SLOTS if slot in a['events'] or slot in b['events']]:
        result['events'][slot]=choose(('World map',f'Battle at {slot}'),ABSENT,a['events'].get(slot,ABSENT),b['events'].get(slot,ABSENT),
                                      show=lambda value: value['title'])
    return result


def one_by_one(base, a, b):
    """A group of values: what only one project changed is settled. Returns the rest as mine and as theirs."""
    if type(a)!=type(b) or len(a)!=len(b) or isinstance(a,dict) and not a.keys()==b.keys()==base.keys():
        return a,b
    mine,theirs=(dict,dict) if isinstance(a,dict) else (list,list)
    mine,theirs=mine(a),theirs(b)
    for at in (list(a) if isinstance(a,dict) else range(min(len(a),len(base)))):
        settled,value=formats.scalar(base[at],a[at],b[at])
        if settled:
            mine[at]=theirs[at]=value
    return mine,theirs


def merge_editor(choose, runtime, left_meta, right_meta, left, right, linked, names, own):
    merged={}
    if not linked:
        # Which place the pointer goes to next is worked out from all battles on the map.
        slots=[set((side.get(world_map.KEY) or {}).get('events') or {}) for side in (left,right)]
        for side,now in ((left,slots[0]),(right,slots[1])):
            edits=side.get('integratedContentEdits') or {}
            if now!=slots[0]|slots[1] and '4' in edits.get(battle_encounters.SYSTEM,{}):
                kept={entry: rows for entry,rows in edits[battle_encounters.SYSTEM].items() if entry!='4'}
                side['integratedContentEdits']={**edits,battle_encounters.SYSTEM:kept}
    safe=(left if linked=='current' else right) if linked else None
    for key in sorted(set(left)|set(right)):
        if key=='menuMods':
            continue
        a,b=left.get(key,ABSENT),right.get(key,ABSENT)
        if safe is not None:
            value=safe.get(key,ABSENT)
        elif key == modprep_groups.OVERRIDES:
            l=modprep_groups.override_settings(left.get(key))
            r=modprep_groups.override_settings(right.get(key))
            value={}
            sheets={}
            for sheet in sorted(set(l.get(modprep_groups.SHEETS,{}))|set(r.get(modprep_groups.SHEETS,{})),key=int):
                choice=choose(('Built-in class-change groups','Character sheets',f'Sheet {sheet}'),ABSENT,
                              l.get(modprep_groups.SHEETS,{}).get(sheet,ABSENT),r.get(modprep_groups.SHEETS,{}).get(sheet,ABSENT))
                if choice is not ABSENT:
                    sheets[sheet]=choice
            if sheets:
                value[modprep_groups.SHEETS]=sheets
            for group in sorted((set(l)|set(r))-{modprep_groups.SHEETS},key=int):
                first,second=l.get(group,{}),r.get(group,{})
                choices={}
                for klass in sorted(set(first)|set(second),key=int):
                    choice=choose(('Built-in class-change groups',f'Group {group}',f'Class {klass}'),ABSENT,
                                  first.get(klass,ABSENT),second.get(klass,ABSENT))
                    if choice is not ABSENT:
                        choices[klass]=choice
                if choices:
                    value[group]=choices
        elif key == 'integratedContentEdits':
            value={}
            for path in sorted(set((left.get(key) or {})) | set((right.get(key) or {}))):
                tables={}
                l=(left.get(key) or {}).get(path, {})
                r=(right.get(key) or {}).get(path, {})
                for entry in sorted(set(l) | set(r)):
                    records={}
                    for record in sorted(set(l.get(entry, {})) | set(r.get(entry, {}))):
                        edit=choose(('Integrated mod content',path,f'Table {entry}',record),ABSENT,
                                    l.get(entry, {}).get(record, ABSENT),r.get(entry, {}).get(record, ABSENT))
                        if edit is not ABSENT:
                            records[record]=edit
                    if records:
                        tables[entry]=records
                if tables:
                    value[path]=tables
        elif key in GROUPS:
            value=merge_groups(choose,None if a is ABSENT else a,None if b is ABSENT else b,GROUPS[key])
        elif key=='artEntries':
            value=merge_registrations(choose,a,b,own)
        elif key=='customCharacters':
            value=merge_keyed(choose,'Characters',a,b,'template',lambda row: row['name'],own)
        elif key=='customPeople':
            value=merge_keyed(choose,'Warren Report',a,b,'template',lambda row: row['name'],own)
        elif key=='customIcons':
            value=merge_keyed(choose,'Icons and pictures',a,b,('bank','id'),lambda row: row['label'],own)
        elif key=='artImports':
            value=unique_records(left.get(key) or [],right.get(key) or [])
        elif key==world_map.KEY:
            value=merge_world(choose,names,world_map.edits(None if a is ABSENT else a),world_map.edits(None if b is ABSENT else b),own)
        elif key==battle_encounters.ROSTER_EDITS:
            l,r=left.get(key) or {},right.get(key) or {}
            value={name: choose(('Battles',f'Units of the world map battle {name}'),ABSENT,l.get(name,ABSENT),r.get(name,ABSENT),captions=own)
                   for name in sorted(set(l)|set(r))}
        elif key=='spellVisuals':
            value={}
            for path in sorted(set(left.get(key) or {})|set(right.get(key) or {})):
                l,r=(left.get(key) or {}).get(path,{}),(right.get(key) or {}).get(path,{})
                value[path]={number: choose(('Spell visuals',f'Name of visual #{number}'),ABSENT,l.get(number,ABSENT),r.get(number,ABSENT),
                                            show=lambda row: row['name'],again=(path,number)) for number in sorted(set(l)|set(r),key=int)}
        elif key in HIRING:
            if key!=min(k for k in HIRING if k in left or k in right):
                continue
            blocks=[{k: side[k] for k in HIRING if k in side} for side in (left,right)]
            blocks=[block if any(block.values()) else ABSENT for block in blocks]
            merged.update(choose(('Shops','People for hire'),ABSENT,*blocks,captions=own) if blocks!=[ABSENT,ABSENT] else {k: left.get(k,right.get(k)) for k in HIRING if k in left or k in right})
            continue
        elif key=='restrictionGroups':
            l=(left.get(key) or {}).get('groups',{})
            r=(right.get(key) or {}).get('groups',{})
            value={'version':1,'groups':{ident:choose(('Restriction group names',f'Group {ident}'),ABSENT,
                         l.get(ident,ABSENT),r.get(ident,ABSENT)) for ident in sorted(set(l)|set(r))}}
        elif key == 'mapBackdrops':
            l, r = left.get(key) or {}, right.get(key) or {}
            value = {}
            for name in sorted(l.keys() | r.keys()):
                ident = choose(('Map backdrops', name), ABSENT, l.get(name, ABSENT), r.get(name, ABSENT))
                if ident is not ABSENT:
                    value[name] = ident
        else:
            value=choose(('Project settings',SETTING_TITLES.get(key,key)),ABSENT,a,b,again=key)
        if value is not ABSENT:
            merged[key]=value

    defaults=runtime.settings()
    a,b=runtime.project_settings(left_meta),runtime.project_settings(right_meta)
    level_keys=('enemyLevelScaling','enemyLevelOffset')
    settings={}
    values=[{key:source[key] for key in level_keys} for source in (defaults,a,b)]
    settings.update(choose(('Integrated mods','Enemy levels'),*values,
                           show=lambda value: ('Enabled' if value['enemyLevelScaling'] else 'Disabled')+
                           f" · +{value['enemyLevelOffset']} levels"))
    rank_keys=('enemyProficiency40','enemyProficiencyLevel','enemyProficiencySpread')
    ranks=[{key:source[key] for key in rank_keys} for source in (defaults,a,b)]
    settings.update(choose(('Integrated mods','Enemy weapon proficiency'),*ranks,
                           show=lambda value: f"Match enemy level (max 40, spread {value['enemyProficiencySpread']})" if value['enemyProficiencyLevel']
                           else 'Always rank 40' if value['enemyProficiency40'] else 'Game default'))
    ai_keys=()
    if any('aiPlusProfiles' in source for source in (a,b)):
        ai_keys=('aiPlusProfiles','aiPlusReplacements','aiChoices','aiStatus','aiStatusAll')
        choices=[{key:source[key] for key in ai_keys if key in source} for source in (defaults,a,b)]
        settings.update(choose(('Integrated mods','AI Plus profiles and status scoring'),*choices))
    labels={**OTHER_TITLES,**ONE_BY_ONE,**runtime.LABELS,'formationLimit':'Formation limit','trapAiProfile':'Trap AI profile','trapAiEnabled':'Enable Trap AI preset',
            'enemyStartingCards':'Enemy starting cards','playerStartingCards':'Player starting cards',
            'enemyStartingStatus':'Enemy starting statuses','playerStartingStatus':'Player starting statuses',
            'startingStatusAllowCure':'Allow cures for persistent starting statuses'}
    for key,base in defaults.items():
        if key in (*level_keys,*rank_keys,*ai_keys):
            continue
        if linked and key in LINKED_SETTINGS:
            settings[key]=(a if linked=='current' else b)[key]
            continue
        both=ABSENT
        if key in starting_status_settings.LOADOUTS and a[key]['persistent']==b[key]['persistent']:
            combined={'conditions':sorted(set(a[key]['conditions'])|set(b[key]['conditions'])), 'persistent':a[key]['persistent']}
            try:
                starting_status_settings.settings({**starting_status_settings.defaults(),key:combined})
                both=combined
            except ValueError:
                pass
        if key=='enemyEquipmentOverrides':
            selected={}
            for ident in sorted(set(a[key])|set(b[key]),key=int):
                first,second=a[key].get(ident,{}),b[key].get(ident,{})
                entry={}
                for field in ('allowed','level'):
                    result=choose(('Enemy equipment pool',f'Equipment ID {ident}',field),ABSENT,
                                  first.get(field,ABSENT),second.get(field,ABSENT))
                    if result is not ABSENT:
                        entry[field]=result
                if entry:
                    selected[ident]=entry
            settings[key]=selected
        elif key in ONE_BY_ONE:
            mine,theirs=one_by_one(base,a[key],b[key])
            try:
                for source,value in ((a,mine),(b,theirs)):
                    runtime.settings({**source,key:value})
            except ValueError:                        # these values only work together
                mine,theirs=a[key],b[key]
            settings[key]=choose(('Integrated mods',labels[key]),base,mine,theirs,
                                 show=lambda value,mine=mine,theirs=theirs: ', '.join(
                                     f'{words(at) if isinstance(value,dict) else f"#{at+1}"}: {describe(value[at])}'
                                     for at in (value if isinstance(value,dict) else range(len(value))) if mine[at]!=theirs[at]))
        elif key=='enemyItemPool':
            settings[key]=choose(('Integrated mods',labels[key]),base,a[key],b[key],both=a[key]|b[key],
                                 show=runtime.enemy_item_pool_label)
        else:
            settings[key]=choose(('Integrated mods',labels.get(key,key)),base,a[key],b[key],both=both)
    # classes listed as always available in either project stay listed
    always=sorted(set(a.get(runtime.CUSTOM_CLASSES,[]))|set(b.get(runtime.CUSTOM_CLASSES,[])))
    if always:
        settings[runtime.CUSTOM_CLASSES]=always
    skill_icons = {}
    first, second = (icon_import.stock_skill_icons(value) for value in (a, b))
    effect_choices = [{ident: {"bank": kind, "icon": icon} for kind, choices in value.items()
                       if kind != "skill" for ident, icon in choices.items()} for value in (first, second)]
    for ident in sorted(effect_choices[0].keys() | effect_choices[1].keys(), key=int):
        selection = choose(("Stock icons", f"Effect #{ident}"), ABSENT,
                           *(choices.get(ident, ABSENT) for choices in effect_choices))
        if selection is not ABSENT:
            skill_icons.setdefault(selection["bank"], {})[ident] = selection["icon"]
    left_skills, right_skills = first.get("skill", {}), second.get("skill", {})
    for ident in sorted(left_skills.keys() | right_skills.keys(), key=int):
        icon = choose(("Stock icons", f"Skill #{ident}"), ABSENT,
                      left_skills.get(ident, ABSENT), right_skills.get(ident, ABSENT))
        if icon is not ABSENT:
            skill_icons.setdefault("skill", {})[ident] = icon
    if skill_icons:
        settings[icon_import.STOCK_SKILL_ICONS] = skill_icons
    if world_map.requires_expansion(merged):
        settings[world_map.EXPANSION]=True
    merged['menuMods']=runtime.settings(settings)
    return merged


def copied_before(left, right):
    """Characters of the added project that were copied into the open one: they stay there and leave the added side."""
    copied={}
    for character in art_registry.characters(left.editor.get('customCharacters')):
        origin=character.get('copiedFrom')
        if origin and origin['project']==right.name:
            copied[(origin['stem'].casefold(),origin['template'],origin['actor'],origin['appearance'])]=character['template']
    known={}
    if copied:
        kept,dropped=[],set()
        for character in art_registry.characters(right.editor.get('customCharacters')):
            key=(character['stem'].casefold(),character['template'],character['actor'],character['appearance'])
            if key in copied:
                known[character['template']]=copied[key]
                dropped|={f"object/{character['stem']}.dat".casefold(),f"object/{character['stem']}00.dat".casefold()}
            else:
                kept.append(character)
        right.editor['customCharacters']=kept
        right.editor['artEntries']=[entry for entry in art_registry.registrations(right.editor.get('artEntries'))
                                    if entry['path'].casefold() not in dropped]
        for path in [path for path in right.files.rows if path.casefold() in dropped]:
            right.files.drop(path)
    return known


def preview(config, runtime, current, incoming, decisions):
    left_meta,left_rows=load_project(config,current)
    right_meta,right_rows=load_project(config,incoming)
    choose=Questions(decisions)
    common=Common(config,left_rows,right_rows)

    def sides():
        return Side(current,left_meta,left_rows,runtime,common.raw),Side(incoming,right_meta,right_rows,runtime,common.raw)
    left,right=sides()
    renumbered,unsafe=[],None
    try:
        stock,classes=common.stock_files(),common.class_names()
        fixed=integrated.Integrated(left.mods,right.mods) or None
        for side,other in ((left,right),(right,left)):
            others=integrated.Integrated(other.mods,without=side.mods)
            if others:
                renumbered+=numbers.Numbers(side,others,common.content,stock,classes,fixed).leave().notes
        known=copied_before(left,right)
        made=numbers.Numbers(left,right,common.content,stock,classes,fixed).make_room()
        added=numbers.Numbers(right,left,common.content,stock,classes,fixed)
        added.moves['sheet'].update(known)
        added.run()
        renumbered+=[*made.notes,*added.notes]
    except numbers.Unsafe as error:
        unsafe=str(error)
    except (ValueError,IndexError,KeyError,struct.error,UnicodeError) as error:
        unsafe=f'New numbers could not be given out ({error}).'
    own=captions((current,incoming))
    linked=None
    if unsafe:
        left,right=sides()
        renumbered=[]
        linked=choose(('Whole project',),ABSENT,'current','incoming',reason=unsafe+' Only one of the two projects can keep its game files.',
                      captions={'current':f'Use the game files of “{current}”','incoming':f'Use the game files of “{incoming}”'})
        files=left_rows if linked=='current' else right_rows
        names=None
    else:
        names=project_merge_names.of_projects((left,right),common.content)
        files=merge_files(choose,names,common,left,right)
    editor=merge_editor(choose,runtime,{**left_meta,'editor':left.editor},{**right_meta,'editor':right.editor},
                        left.editor,right.editor,linked,names,own)
    if not linked and editor.get('artEntries'):
        # A file the project without it won: its registration goes as well.
        editor['artEntries']=[row for row in editor['artEntries'] if row['path'] in files]
        registered={row['path'] for row in editor['artEntries']}
        for path in [path for path,(base,_) in files.items() if base is None and path not in registered
                     and any(row['path']==path for side in (left,right) for row in side.editor.get('artEntries') or ())]:
            del files[path]
    if len({path.casefold() for path in files})!=len(files):
        raise ValueError('The projects contain different spellings of the same file path')
    files=dict(sorted(files.items()))
    entries={path:{'base':base,'sha1':digest(data),'size':len(data)} for path,(base,data) in files.items()}
    token=sha256(stable((current,incoming,left_meta,right_meta,entries,editor,choose.conflicts,
                         str(config.data_root),config.state().get('applied')))).hexdigest()
    pending=sum(conflict['choice'] is None for conflict in choose.conflicts)
    meta={'files':entries,'editor':editor,'merge':{'sources':[current,incoming],
          'choices':{conflict['id']:conflict['choice'] for conflict in choose.conflicts}}}
    based=credits.joined(credits.listed(left_meta),credits.listed(right_meta))
    if based:
        meta[credits.KEY]=based
    return meta,files,{'token':token,'conflicts':choose.conflicts,'pending':pending,'files':list(entries),
                       'mods':runtime.enabled_labels(editor['menuMods']), 'linked':bool(linked),
                       'renumbered':renumbered}


def validate_assets(meta, files):
    editor=meta['editor']
    registrations=art_registry.registrations(editor.get('artEntries'))
    available={(row['directory'],row['id'],row['path']) for row in registrations}
    for row in registrations:
        if row['path'] not in files:
            raise ValueError(f"Merged art is missing its project file: {row['path']}")
    for row in icon_import.catalog(editor.get('customIcons')):
        if icon_import.fingerprint(files, row) is None:
            raise ValueError(f"Merged project is missing the texture for {row['label']}")
    characters=art_registry.characters(editor.get('customCharacters'))
    if characters:
        if formats.BATTLE not in files:
            raise ValueError('Merged characters need the project’s character sheets')
        table=Xlce(Pakd(DatArchive.read(files[formats.BATTLE][1]).pack).entry(23))
        for row in characters:
            required={(20,row['actor'],'object/'+row['stem']+'.dat'),(30,row['appearance'],'object/'+row['stem']+'00.dat')}
            sheet=table.row(row['template'])
            if not required<=available or int.from_bytes(sheet[0x3a:0x3c],'little')!=row['actor']:
                raise ValueError(f"Merged character {row['name']} is missing a matching sheet or art registration")


_checked={}          # token of the last preview -> what Apply would say about it


def handle(handler, body, runtime, now, atomic):
    config=handler.config
    if (not isinstance(body,dict) or type(body.get('commit',False)) is not bool
            or any(not isinstance(body.get(key),str) for key in ('current','incoming','name'))):
        raise ValueError('Choose two saved projects and a name for the result')
    current,incoming,name=(body[key].strip() for key in ('current','incoming','name'))
    with config.write_lock:
        if current!=config.open_project() or current.casefold()==incoming.casefold():
            raise ValueError('Open the starting project and choose a different project to merge')
        target=config.project_dir(name)
        if target.exists() or target.is_symlink():
            raise FileExistsError('Choose a new name for the merged project')
        meta,files,result=preview(config,runtime,current,incoming,body.get('choices',{}))
        if result['pending']:
            if body.get('commit'):
                raise ValueError('Resolve every merge conflict before creating the project')
            return result
        if not body.get('commit') and not body.get('check'):
            return result
        if body.get('commit') and body.get('token')!=result['token']:
            raise ValueError('The projects changed since the preview. Review the merge again')
        validate_assets(meta,files)
        meta.update(name=name,created=now(),saved=now())
        config.project_root.mkdir(parents=True,exist_ok=True)
        stage=config.project_root/('.merge-stage-'+uuid4().hex)
        stage.mkdir()
        try:
            draft=stage/name
            (draft/'files').mkdir(parents=True)
            for path,(_,data) in files.items():
                copy=draft/'files'/path
                copy.parent.mkdir(parents=True,exist_ok=True)
                copy.write_bytes(data)
            (draft/'project.json').write_bytes(stable(meta))
            # Can Apply work with it? Looked at on an untouched game: what is in the game now does not matter here.
            checked=_checked.get(result['token'])
            if checked is None:
                checked={}
                try:
                    apply_result.applied(sys.modules[type(handler).__module__],
                                         clean_game.CleanGame(config.data_root,config.backup_root,config.project_root),stage,name)
                except clean_game.NotOriginal:
                    pass                    # an original is missing: Apply will say what to do
                except (OSError,ValueError,AssertionError,struct.error) as error:
                    checked['applyIssue']=str(error)
                _checked.clear()
                _checked[result['token']]=checked
            result.update(checked,checked=True)
            if not body.get('commit'):
                return result
            for path,(base,_) in files.items():
                original=find_base(config,path,base)
                if original is not None:
                    remember_base(config,original,atomic)
            os.rename(draft,target)
        finally:
            if stage.resolve().parent==config.project_root.resolve():
                shutil.rmtree(stage)
        return {**result,'ok':True,'project':name}
