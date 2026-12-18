"""What of ../src (the reconstruction) is still not in the port - by function name.

    py tools/unported.py [--md FILE]

`tools/coverage.py` counts a module as ported when its *file name* appears in a
comment, which is a rough proxy.  This one is stricter in the useful direction:
it takes every function definition of `../src/*.c` and `../src/wip/*.c`, then
looks for a definition with the same name anywhere in `src_portable/src`.

Limits, stated so the numbers are not over-read:

  * a ported body that was **renamed** (a stand-in taking a subsystem's place,
    a hook with the port's own name - `q_movie_open` -> `game_movie_open`) counts
    as *missing* here, so the per-module lists are a checklist, not a verdict;
  * `../src/wip` drafts are included, because `PORTING.md` allows them once
    `Tools/rebuild/equiv.py` says equivalent - a draft that is not ported yet is
    still work that is not done;
  * the count is of *definitions in the reconstruction*, not of image
    functions: `../src` is not one-to-one with `build/SC3.EXE`'s 2134.
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, '..', 'src')
WIP = os.path.join(SRC, 'wip')
PORT = os.path.join(ROOT, 'src')

DEF = re.compile(r'(?m)^[ \t]*[A-Za-z_][A-Za-z0-9_ \t\*]*?\**\s*\**'
                 r'([A-Za-z_][A-Za-z0-9_]*)\s*\([^;{}]*?\)\s*\{', re.S)
NOTNAMES = {'if', 'for', 'while', 'switch', 'return', 'sizeof', 'case', 'do', 'else'}
BLOCK_COMMENT = re.compile(r'/\*.*?\*/', re.S)
LINE_COMMENT = re.compile(r'//[^\n]*')


def defs_of(path):
    """Function names defined in a C file - multi-line signatures included.

    A signature spread over several lines (`int f(int a,
    struct s *b)`) is the port's own style, so the scan strips comments first and
    then looks for `name(...)` immediately followed by `{`, across newlines.
    """
    text = open(path, encoding='utf-8', errors='replace').read()
    text = BLOCK_COMMENT.sub(' ', text)
    text = '\n'.join(l for l in text.split('\n') if not l.lstrip().startswith('#'))
    text = LINE_COMMENT.sub(' ', text)
    return [m.group(1) for m in DEF.finditer(text) if m.group(1) not in NOTNAMES]


def ported_names():
    names = set()
    for root, _dirs, files in os.walk(PORT):
        for name in files:
            if name.endswith(('.c', '.h')):
                names.update(defs_of(os.path.join(root, name)))
    return names


DLG = re.compile(r'^dlg(\d\d)\.c$')
SUB = re.compile(r'^sub_05[0-9a-f]{4}$')
CHOICES = re.compile(r'^dialog_slot(\d\d)_choices$')


def alias_name(module, fn):
    """The port's name for a reconstruction name, when it renamed it.

    Two renames are verified against the code (dlg07 -> game_dialog_slots.c):
    `sub_0598c0` -> `slot07_sub8c0` and `dialog_slot09_choices` ->
    `dialog_slot09_run`.  A rule that finds no such definition simply leaves the
    name in the missing list, so a wrong guess cannot hide work.
    """
    m = DLG.match(module)
    if not m:
        return None
    if SUB.match(fn):
        return 'slot%s_sub%s' % (m.group(1), fn[-3:])
    m2 = CHOICES.match(fn)
    if m2:
        return 'dialog_slot%s_run' % m2.group(1)
    return None


GROUPS = [
    ('netplay / serial', ('ipx', 'modem', 'serial', 'netlink', 'netmsg', 'netready',
                          'netwip', 'netfcnt', 'netfleet', 'net.c', 'netready')),
    ('mouse / cursor', ('mouse', 'curcache', 'mcurwip', 'mrescale', 'mscale')),
    ('widgets (ui base)', ('widget', 'wset', 'widg', 'uibtnwip', 'upanel', 'uiwip',
                           'uishawip', 'uishade', 'guigrp', 'guiwip', 'tctxbcl')),
    ('memory / file / image helpers', ('memhnd', 'memwip', 'mempurge', 'mempurg',
                                       'memfind', 'misowip', 'misowp2', 'misocam',
                                       'mbounds', 'filebuf', 'filesio', 'files',
                                       'cpyskip', 'pcx', 'pit', 'cd', 'cdfind',
                                       'vidpres', 'gwfile', 'gwfilwip')),
    ('galaxy map leftovers', ('galmap', 'galmawip', 'galevwip', 'galinwip', 'galicwip',
                              'galdrwip', 'galdraw', 'galinfo', 'galic', 'galfuel',
                              'galload', 'galmawip')),
    ('system view leftovers', ('svpicwip', 'svdraw', 'svwip', 'svradwip', 'svlabwip',
                               'sysviwip', 'svdrawip')),
    ('dialogue slots (dlgNN.c)', ('dlg',)),
    ('start-up / graphics / sound base', ('gfx', 'video', 'vidwip', 'vidsurf',
                                          'sprite', 'sprset', 'sprload', 'sound',
                                          'sndail', 'sndmus', 'sndwip', 'musstart',
                                          'kbd', 'msgshow', 'system', 'system2',
                                          'mainpath', 'ifkeys', 'uievent', 'uiframe',
                                          'tctxout', 'tinline', 'setupdrw', 'setupwip',
                                          'inputwip')),
    ('video clips / melee base', ('qmovie', 'mobject', 'mship', 'mpix', 'mcamera',
                                  'mscene', 'mstarfld', 'mupdate', 'mcoll', 'mmodm',
                                  'vecwip', 'planwip', 'uivolwip', 'savegame')),
]


def group_of(module):
    base = module.lower()
    for title, prefixes in GROUPS:
        if base.startswith(tuple(prefixes)):
            return title
    return 'other'


def main(argv):
    md_path = None
    if '--md' in argv:
        i = argv.index('--md')
        md_path = argv[i + 1]

    modules = {}
    for base in (SRC, WIP):
        if not os.path.isdir(base):
            continue
        for name in sorted(os.listdir(base)):
            if name.endswith('.c'):
                n = defs_of(os.path.join(base, name))
                if n:
                    modules[name] = n

    ported = ported_names()
    per_module = {}
    for module, fns in modules.items():
        gone = [f for f in dict.fromkeys(fns)
                if f not in ported and alias_name(module, f) not in ported]
        per_module[module] = (len(fns), len(fns) - len(gone), gone)

    total = sum(t for t, _m, _g in per_module.values())
    total_unique = len({f for fns in modules.values() for f in fns})
    gone_total = len({f for _t, _m, g in per_module.values() for f in g})
    by_group = {}
    for module, (t, m, g) in per_module.items():
        if g:
            by_group.setdefault(group_of(module), []).append((module, t, m, g))
    for g in by_group:
        by_group[g].sort(key=lambda e: -len(e[3]))
    # the groups with nothing ported at all are the reliable part of the list
    untouched = {m: e for m, e in per_module.items() if e[1] == 0}

    lines = []
    lines.append('# What is not ported from `../src` yet')
    lines.append('')
    lines.append('Generated by `py tools/unported.py --md <this file>`; regenerate rather '
                 'than edit.')
    lines.append('')
    lines.append('The question it answers: *which functions of the reconstruction '
                 '(`../src/`) has the port got no body for?*')
    lines.append('')
    lines.append('Method: every function definition in `../src/*.c` and `../src/wip/*.c` '
                 'is looked up by name among the definitions of `src_portable/src`. '
                 'Two limits matter: a body the port **renamed** shows up as missing '
                 '(`q_movie_open` -> `game_movie_open`), so the per-module lists are a '
                 'checklist to walk, not a verdict; and `../src` is not one-to-one with '
                 'the image\'s 2 134 functions.')
    lines.append('')
    lines.append('## Numbers')
    lines.append('')
    lines.append('| | |')
    lines.append('|---|---|')
    lines.append('| definitions in `../src` (+`wip`) | %d (**%d** distinct names, `wip` '
                 'drafts repeat `src` ones) |'
                 % (total, total_unique))
    lines.append('| distinct names with a port of the same name | **%d (%.1f %%)** |'
                 % (total_unique - gone_total,
                    100.0 * (total_unique - gone_total) / total_unique))
    lines.append('| distinct names without one | **%d** |' % gone_total)
    lines.append('| modules counted | %d |' % len(per_module))
    lines.append('| modules with something missing | %d |'
                 % len([m for m in per_module if per_module[m][2]]))
    lines.append('| modules with **nothing** ported | **%d** |' % len(untouched))
    lines.append('')
    lines.append('## By group')
    lines.append('')
    lines.append('| group | in `../src` | ported | missing |')
    lines.append('|---|---|---|---|')
    order = sorted(by_group, key=lambda k: -sum(len(e[3]) for e in by_group[k]))
    for g in order:
        t = sum(e[1] for e in by_group[g])
        m = sum(e[2] for e in by_group[g])
        lines.append('| %s | %d | %d | **%d** |' % (g, t, m, t - m))
    lines.append('')
    lines.append('## Modules with nothing ported at all')
    lines.append('')
    lines.append('The reliable part: no name of these modules appears as a ported '
                 'definition.  (`tools/coverage.py` finds 109 such files; the '
                 'difference is modules whose *file name* is cited in a comment but '
                 'whose functions live under a different name.)')
    lines.append('')
    lines.append('| module | functions | names |')
    lines.append('|---|---|---|')
    for module in sorted(untouched, key=lambda m: -untouched[m][0]):
        t, _m, g = untouched[module]
        lines.append('| `%s` | %d | %s |' % (module, t, ' '.join(g)))
    lines.append('')
    lines.append('## Modules with a partial match')
    lines.append('')
    lines.append('Some names are ported, these are not - walk them with `disasm.py` '
                 'before trusting the "missing" column: a rename shows up here as missing.')
    lines.append('')
    for g in order:
        if not by_group[g]:
            continue
        lines.append('### %s' % g)
        lines.append('')
        for module, t, m, gone in by_group[g]:
            lines.append('* `%s` - %d of %d ported, %d left: %s'
                         % (module, m, t, len(gone),
                            ', '.join('`%s`' % f for f in gone[:14])
                            + (' ...' if len(gone) > 14 else '')))
        lines.append('')
    lines.append('## Not a function, but still missing (from `PORTING.md`/`STATUS.md`)')
    lines.append('')
    lines.append('* the DOS `main` start-up chain (0x12D40): splash 0x8B, the three '
                 'start-up messages, `music_play_with_trigger(0x19)`, '
                 '`save_game("RESTART.DAT")` and only then the menu - the port\'s '
                 'driver jumps to `main_menu_loop`; that is why there is no intro and '
                 'no start-up music yet.  Its helpers are in this list: `system_init`, '
                 '`init_game_paths`, `detect_performance_mode`, `fade_in_palette`, '
                 '`restore_text_mode`;')
    lines.append('* netplay and the serial/IPX/modem link;')
    lines.append('* the isometric 3D battle view;')
    lines.append('* the joystick (a stand-in), LEGEND.INI writes (`ini_set`/`ini_delete`), '
                 'the player configs, the volume screen, the status bar;')
    lines.append('* 8 counted stand-ins in `game_hooks.c` (the authoritative list is '
                 '`game_hooks.c` itself, `STATUS.md` says what each one covers).')
    lines.append('')
    text = '\n'.join(lines)
    if md_path:
        with open(md_path, 'w', encoding='utf-8', newline='\n') as fh:
            fh.write(text + '\n')
        print('wrote %s (%d lines)' % (md_path, len(lines)))
    else:
        print(text)


if __name__ == '__main__':
    main(sys.argv[1:])
