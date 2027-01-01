"""What "Apply project to the game" would put into an untouched game, computed without writing anything."""
import json
from pathlib import Path

from . import clean_game

EXCLUDED = {'rushMode': 'Rush Mode', 'versusEnabled': 'Versus Mode'}


class Result:
    """files: {path in Data: content}; table: FileTable.bin; runtime: {file beside the game: content}"""


def applied(serve, game, projects, name, progress=lambda percent, text: None, settings=None):
    from backend import (ai_validation, art_registry, battle_encounters, icon_import, menu_runtime, versus, world_map)
    source = Path(projects) / name
    original = json.loads((source / serve.PROJECT_FILE).read_text(encoding='utf-8'))
    meta = json.loads(json.dumps(original))
    editor = meta.setdefault('editor', {})
    left_out, extra = [], settings or {}
    settings = {**menu_runtime.project_settings(meta), **extra}
    for key, label in EXCLUDED.items():
        if settings.get(key):
            left_out.append(label)
            settings[key] = False
    if left_out or extra:
        editor['menuMods'] = settings
        editor.pop(versus.PILOT_KEY, None)
    config = clean_game.config(serve, game, projects, name, meta)
    handler = object.__new__(serve.Handler)
    handler.config = config
    files = meta.get('files', {})
    value, generated, _c, _w, _s, _a, class_payload, read, item_text = handler._project_payload(
        name, meta, {}, False, progress)
    effective = lambda rel: generated[rel] if rel in generated else read(rel)
    if not value[battle_encounters.KEY]:
        battle_encounters.validate_battle_limit(effective(config.rel(config.resolve(battle_encounters.BATTLE))),
                                                battle_encounters.STOCK_CAPACITY)
    ai_validation.project(config, name, files, set(), generated)
    action_icons = any(row['bank'] != 'itemicon' for row in icon_import.catalog(editor.get('customIcons')))
    runtime = menu_runtime.prepare(config, value, name, class_payload, action_icons, read=effective,
                                   item_text_section=item_text)
    result = Result()
    result.project = {rel: read(rel) for rel in sorted(files)}
    result.files = {**result.project, **generated}
    registrations = (art_registry.registrations(editor.get('artEntries'))
                     + battle_encounters.registrations(value, world_map.custom(value, editor)))
    result.stock_table = game.read(serve.TABLE_NAME)
    result.registrations = registrations
    result.table = art_registry.reconcile(result.stock_table, registrations,
                                          {rel: len(data) for rel, data in result.files.items()}, [])
    result.runtime = {entry['name']: entry['after'] for entry in runtime['entries'] if entry['after'] is not None}
    result.settings, result.meta, result.left_out = runtime['settings'], original, left_out
    result.game = game
    result.read = lambda rel: result.files[rel] if rel in result.files else game.read(rel)
    # Only what differs from the untouched game has to travel.
    result.changed = {rel: data for rel, data in sorted(result.files.items())
                      if rel.lower() not in game.stock or game.read(rel) != data}
    return result
