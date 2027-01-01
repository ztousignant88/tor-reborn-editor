"""Map event titles are drawn in pure Python, about 15 seconds each. Draw them side by side before the build asks for them."""
import json
import os
from concurrent.futures import ProcessPoolExecutor


def wanted(meta):
    from backend import battle_encounters as encounters, menu_runtime, world_map
    editor = meta.get('editor', {})
    if '"art"' not in json.dumps(editor.get(world_map.KEY, '')):
        return []
    value = menu_runtime.project_settings(meta)
    jobs = {(fight.get('nameId', fight['node']), fight['art'])
            for fight in encounters.selected(value, world_map.custom(value, editor)).values() if 'art' in fight}
    jobs |= {(int(node), row['art']) for node, row in world_map.edits(editor.get(world_map.KEY))['locations'].items()
             if 'title' in row}
    return sorted(jobs)


def draw(job):
    from backend import world_map
    return world_map.banner(*job)


def prepare(meta, progress=lambda done, total: None):
    """Afterwards world_map.banner answers at once for the titles of this project."""
    from backend import world_map
    jobs, real, made = wanted(meta), world_map.banner, {}
    if len(jobs) < 2:
        return
    progress(0, len(jobs))
    # Every process needs about 150 MB and one core; two cores stay free.
    with ProcessPoolExecutor(max(1, min(len(jobs), (os.cpu_count() or 4) - 2, 8))) as pool:
        for job, data in zip(jobs, pool.map(draw, jobs)):
            made[job] = data
            progress(len(made), len(jobs))
    world_map.banner = lambda node, png: made.get((node, png)) or real(node, png)
