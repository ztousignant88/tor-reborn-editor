"""Measures which numbers the integrated mods take for themselves and writes tools/integrated-numbers.json.

Run it from the editor's folder after an integrated mod was added or got other numbers:
    python tools/update_integrated_numbers.py            shows what is different
    python tools/update_integrated_numbers.py --write    writes the list
The list holds numbers and text keys only. "Merge" uses it to move a project's own things out of the way.
"""
import argparse
from concurrent.futures import ProcessPoolExecutor
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
TARGET = ROOT / 'tools/integrated-numbers.json'
# Mods that need another one, and mods that take more numbers together.
NEEDS = {'specialClassChange': ['modPreparation'], 'advancedBeastFamilies': ['modPreparation', 'specialClassChange'],
         'genericSpecialRecruitment': ['modPreparation', 'specialClassChange'], 'equipmentSetFreeSkills': ['equipmentSetBonuses'],
         'pspLoreEquipment': ['pspLoremasterSkills'], 'pspAugmentEquipment': ['pspAugmentSkills'],
         'classLevelsActiveAtCharLevel': ['classLevels'], 'enemyClassLevels': ['classLevels']}
TOGETHER = [['proficiencyII', 'throwReborn']]
LEFT_OUT = {'rushMode', 'versusEnabled', 'trapAiEnabled',
            'dorgaluaXLFix'}         # corrects skills where they stand, takes none for itself


def measure(job):
    data, switches = job
    import serve
    from backend import menu_runtime
    from backend import project_merge_numbers as N
    from backend.project_merge_files import BATTLE, Pakd, Xlce, rows_of, u16
    from backend.standalone import clean_game, containers
    game = clean_game.CleanGame(data, data.parent / 'editor/backups/original', data.parent / 'editor/projects')
    meta = {'name': 'Integrated Mods', 'files': {}, 'editor': {'menuMods': {
        **menu_runtime.project_settings({'editor': {}}), **dict.fromkeys(switches, True)}}}
    handler = object.__new__(serve.Handler)
    handler.config = clean_game.config(serve, game, game.data_root, meta['name'], meta)
    try:
        generated = handler._project_payload(meta['name'], meta, {}, False)[1]
    except ValueError as error:
        return switches, str(error)

    def both(path):
        return (containers.unpack(data)[2] for data in (game.read(path), generated[path]))
    out = {}
    if BATTLE in generated:
        old, new = map(Pakd, both(BATTLE))
        names = {int(key[21:25]) for key in N.texts(containers.unpack(game.read(N.ENGLISH))[2]) if key.startswith('CLASS_TEXT_DATA_CLASS')}
        for name, kind in N.KINDS.items():
            before, after = Xlce(old.entry(kind.table)), Xlce(new.entry(kind.table))
            rows = [i for i in range(1, before.count) if before.row(i) != after.row(i)
                    and (N.unused(name, before.row(i), names) or name == 'skill' and i in N.SKILLS_NOT_FREE)]
            if rows and before.row_size == after.row_size:
                out[name] = rows
    if N.ENGLISH in generated:
        before, after = map(N.texts, both(N.ENGLISH))
        prefixes = tuple(kind.text[0] for kind in N.KINDS.values() if kind.text)
        keys = sorted(key for key, text in after.items() if before.get(key) != text and key.startswith(prefixes))
        if keys:
            out['texts'] = keys
    if N.MENU in generated:
        before, after = ({u16(row, 0) for row in rows_of(Xlce(Pakd(data).entry(N.SHOPS)))} for data in both(N.MENU))
        if after - before:
            out['shop'] = sorted(after - before)
    return switches, out


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--data', type=Path, help="the game's Data folder")
    parser.add_argument('--write', action='store_true')
    options = parser.parse_args()
    import serve
    from backend import menu_runtime
    data = (options.data or ROOT.parent / 'Data').resolve()
    switches = [key for key, value in menu_runtime.project_settings({'editor': {}}).items() if value is False and key not in LEFT_OUT]
    jobs = [[*NEEDS.get(key, ()), key] for key in switches] + TOGETHER
    found, problems = [], []
    with ProcessPoolExecutor(8) as pool:
        for keys, out in pool.map(measure, [(data, keys) for keys in jobs]):
            if isinstance(out, str):
                problems.append(f'{keys[-1]}: {out}')
            elif out:
                known = {}
                for row in found:
                    if set(row['when']) < set(keys):
                        for kind, numbers in row.items():
                            known.setdefault(kind, set()).update(numbers)
                out = {kind: rest for kind, numbers in out.items() if (rest := [n for n in numbers if n not in known.get(kind, ())])}
                if out:
                    found.append({'when': keys, **out})
    text = '[\n' + ',\n'.join('  ' + json.dumps(row) for row in found) + '\n]\n'
    same = TARGET.is_file() and TARGET.read_text(encoding='utf-8') == text
    print(*problems, sep='\n')
    print(f'{len(found)} integrated mods take numbers.', 'The list is up to date.' if same else 'The list is different.')
    if options.write and not same:
        TARGET.write_text(text, encoding='utf-8', newline='\n')
        print('Written.')
    return 0 if same or options.write else 1


if __name__ == '__main__':
    sys.exit(main())
