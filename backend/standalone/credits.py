"""Whose work a project holds: the standalone projects it was opened from or that were added to it.

project.json keeps them under "basedOn", the first one first. They go into the read me and the text for the mod page
of every project that is built from it, and into the package, so they are still there when somebody opens that one.
"""
from . import texts

KEY = 'basedOn'
FIELDS = ('name', 'version', 'author', 'link', 'credits')
MOST = 60


def _row(value):
    """One entry, or None if somebody wrote nonsense into the file."""
    if not isinstance(value, dict) or not isinstance(value.get('name'), str):
        return None
    try:
        row = texts.cleaned({**{key: value[key] for key in FIELDS if isinstance(value.get(key), str)},
                             'version': value.get('version') or '1.0'})
    except ValueError:
        return None
    return {key: row[key] for key in FIELDS if row[key]}


def listed(meta):
    rows = meta.get(KEY)
    return [row for value in (rows[:MOST] if isinstance(rows, list) else []) if (row := _row(value))]


def _same(one, two):
    return all(one.get(key, '').casefold() == two.get(key, '').casefold() for key in ('name', 'author'))


def joined(*lists):
    """All of them, each mod once: the later version of it counts."""
    result = []
    for row in (row for rows in lists for row in rows):
        at = next((i for i, old in enumerate(result) if _same(old, row)), None)
        if at is None:
            result.append(row)
        else:
            result[at] = row
    return result[:MOST]


def about(info, short):
    """What the package says about itself. info: the answers of its author; short: the few lines the loader reads."""
    row = _row(info) or _row(short)
    return {'version': '', 'author': '', **(row or {'name': 'Standalone project'})}


def with_this(meta, this):
    return joined(listed(meta), [{key: value for key, value in this.items() if value}])


def others(meta, info):
    """What has to be named when somebody builds this project: everything but an earlier version of the same mod."""
    return [row for row in listed(meta) if not _same(row, info)]


def line(row):
    return row['name'] + (f' {row["version"]}' if row.get('version') else '') + (f' by {row["author"]}' if row.get('author') else '') \
        + (f' ({row["link"]})' if row.get('link') else '')
