"""Prepare exact mod-reference replacements; the caller owns backup/commit/rollback.

Only profile mod lists and save dependency metadata are eligible. Vehicle/save
game.sii data and versioned profile backups are never rewritten.
"""
from pathlib import Path
import hashlib
import re


def rename_references(text, game, field):
    old = 'GT_Tanker_Combinations_' + game
    new = 'GT_' + ('ETS' if game == 'ETS2' else 'ATS') + '_Mods_Pack'
    display = 'GT ' + ('ETS' if game == 'ETS2' else 'ATS') + ' Mods Pack'
    prefix = 'mod|' if field == 'dependencies' else ''
    pattern = re.compile(r'(?m)^(\s*' + field + r'\[(\d*)\]\s*:\s*")([^"\r\n]*)("[^\r\n]*)')
    items = list(pattern.finditer(text))
    # Compare identifiers, not substrings (another mod may contain our old name).
    def identity(value):
        parts = value.split('|')
        return parts[1] if prefix and len(parts) > 1 and parts[0] == 'mod' else (parts[0] if not prefix else '')
    old_items = [m for m in items if identity(m[3]) == old]
    if not old_items:
        return text
    if len(old_items) != 1 or any(identity(m[3]) == new for m in items):
        raise ValueError('Both old and new pack references, or duplicate references, are active. Resolve the mod list before upgrading.')
    counts = re.findall(r'(?m)^\s*' + field + r'\s*:\s*(\d+)\s*$', text)
    if len(counts) != 1 or int(counts[0]) != len(items):
        raise ValueError('Cannot verify the saved mod list count')
    indices = [m[2] for m in items]
    if indices != [str(i) for i in range(len(items))] and any(indices):
        raise ValueError('Cannot verify the saved mod list order')
    selected = old_items[0]
    return text[:selected.start(3)] + prefix + new + '|' + display + text[selected.end(3):]


def prepare(request, read_sii):
    game = request['game']
    if game not in ('ATS', 'ETS2'):
        raise ValueError('Unknown game')
    home = Path(request['game_home']).absolute()
    def checked(path):
        for parent in (path, *path.parents):
            if parent.exists() and getattr(parent.lstat(), 'st_file_attributes', 0) & 0x400:
                raise ValueError('Pack migration cannot follow a profile link')
            if parent == home:
                break
        if not path.resolve().is_relative_to(home.resolve()):
            raise ValueError('Profile path escapes the game folder')
        return path
    files = []
    for kind in ('profiles', 'steam_profiles'):
        folder = checked(home / kind)
        if not folder.exists():
            continue
        for profile in sorted(folder.iterdir()):
            if not re.fullmatch(r'[a-fA-F0-9]+', profile.name):
                continue
            checked(profile)
            if not profile.is_dir():
                continue
            candidates = [(profile / 'profile.sii', 'active_mods')]
            saves = checked(profile / 'save')
            if saves.exists():
                for save in sorted(saves.iterdir()):
                    checked(save)
                    if save.is_dir():
                        candidates.append((save / 'info.sii', 'dependencies'))
            for path, field in candidates:
                checked(path)
                if not path.is_file():
                    continue
                original = hashlib.sha256(path.read_bytes()).hexdigest()
                text = read_sii(path)
                updated = rename_references(text, game, field)
                if hashlib.sha256(path.read_bytes()).hexdigest() != original:
                    raise ValueError('A profile changed while preparing the pack upgrade')
                if updated != text:
                    files.append(dict(relative=path.relative_to(home).as_posix(), original=original, text=updated))
    return {'files': files}
