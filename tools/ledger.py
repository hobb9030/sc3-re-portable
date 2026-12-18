"""The ledger: one row per file of `../src`, so a file is processed once.

    py tools/ledger.py [--md FILE] [--check] [--slice W1] [--verbose]

`PORTING-BACKLOG.md` (`tools/audit.py`) answers *which functions* are work.
This answers the question a session actually works from: **which files are done,
which are in progress, and what exactly is left in each** - so the same file is
never walked twice and a slice can be cut per file instead of per function.

Per file it measures (never guesses):

  * `fns`    - function definitions in the file (`../src/<file>`);
  * `same`   - of those, the port has a definition with the same name;
  * `rename` - the audit found the body under another name (curated or a strong
               call-graph match) - a candidate, listed in the backlog's B table;
  * `host`   - replaced by the host layer by design (backlog C);
  * `left`   - bodies still to port: the backlog's A + D rows for this file;
  * `tests`  - how many of the ported names this file owns appear in
               `game_selftest.c` (a *behavioural* check, not a name check);
  * `state`  - measured: `complete` (nothing left), `partial`, `untouched`.

On top of that sits the hand half, `tools/ledger_notes.tsv` - a TSV a human
edits (`file<TAB>state<TAB>date<TAB>note`), the only part a regeneration cannot
recreate: `reviewed` (the renames were checked and what remains is host layer),
`in-progress`, `blocked`, `skip` (out of scope by design).  Regenerating keeps
it; `--check` fails when a note and the tree disagree (a file marked `reviewed`
that still has bodies to port), which is what keeps the ledger honest.

Exit codes: 0 fine, 1 the ledger and the tree disagree, 2 unreadable.
"""
import io
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import audit

ROOT = audit.ROOT
NOTES = os.path.join(ROOT, 'tools', 'ledger_notes.tsv')
SELFTEST = os.path.join(ROOT, 'src', 'game', 'game_selftest.c')
RANGE = re.compile(r'SC3\.EXE\s+0x([0-9A-Fa-f]+)-(0x[0-9A-Fa-f]+)')
STATES = ('reviewed', 'in-progress', 'blocked', 'skip')


def module_range(path):
    """`0x010010-0x012D3F` from the module's first comment line, or ''."""
    try:
        head = io.open(path, encoding='utf-8', errors='replace').read(400)
    except OSError:
        return ''
    m = RANGE.search(head)
    return '0x%s-0x%s' % (m.group(1), m.group(2).lstrip('0x')) if m else ''


def read_notes(path=None):
    """The hand half: file -> (state, date, note)."""
    path = path or NOTES
    if not os.path.isfile(path):
        return {}
    notes = {}
    # utf-8-sig: a note saved by an editor (or PowerShell) may carry a BOM, and a
    # BOM on the first module name would look like a file that does not exist
    for line in io.open(path, encoding='utf-8-sig').read().splitlines():
        if not line.strip() or line.lstrip().startswith('#'):
            continue
        cells = [c.strip() for c in line.split('\t')]
        while len(cells) < 4:
            cells.append('')
        notes[cells[0]] = (cells[1].lower(), cells[2], cells[3])
    return notes


def identifiers():
    """Every identifier that appears in the self test."""
    try:
        text = io.open(SELFTEST, encoding='utf-8', errors='replace').read()
    except OSError:
        return set()
    return set(re.findall(r'[A-Za-z_][A-Za-z0-9_]*', text))


def build(notes_path=None):
    src, port = audit.collect()
    cls = audit.classify(src, port)
    notes = read_notes(notes_path)
    tested = identifiers()

    # per-module totals
    rows = {}
    for name, (module, line, nlines, _calls) in src.items():
        r = rows.setdefault(module, {'fns': 0, 'lines': 0, 'same': 0,
                                     'rename': 0, 'host': 0, 'left': 0,
                                     'left_lines': 0, 'left_names': [],
                                     'rename_targets': [], 'tests': 0})
        r['fns'] += 1
        r['lines'] += nlines
        if name in port:
            r['same'] += 1
            if name in tested:
                r['tests'] += 1

    for name, module, target, _score in cls['renamed']:
        r = rows[module]
        r['rename'] += 1
        r['rename_targets'].append('%s -> %s' % (name, target))
        if target in tested:
            r['tests'] += 1
    for name, module, _host in cls['replaced']:
        rows[module]['host'] += 1
    for name, module, _line, nlines, _ncalls in cls['to_port']:
        r = rows[module]
        r['left'] += 1
        r['left_lines'] += nlines
        r['left_names'].append(name)
    for name, module, _line, nlines, _hint in cls['unclear']:
        r = rows[module]
        r['left'] += 1
        r['left_lines'] += nlines
        r['left_names'].append(name)

    # a module's path, for the address range
    paths = {}
    for base in (audit.SRC, audit.WIP):
        if os.path.isdir(base):
            for f in os.listdir(base):
                if f.endswith('.c'):
                    paths.setdefault(f, os.path.join(base, f))

    for module, r in rows.items():
        r['range'] = module_range(paths.get(module, ''))
        if r['left']:
            r['state'] = 'untouched' if r['same'] == 0 and r['rename'] == 0 \
                else 'partial'
        else:
            r['state'] = 'complete'
        note = notes.get(module)
        r['note'] = note
        if note and note[0] in STATES:
            r['state'] = note[0]
    return cls, rows, notes


def stale(rows, notes):
    """The verdicts the tree contradicts."""
    bad = []
    for module, (state, date, note) in sorted(notes.items()):
        r = rows.get(module)
        if r is None:
            bad.append('%s: no such file in ../src' % module)
            continue
        if state not in STATES:
            bad.append('%s: unknown state %r (use %s)'
                       % (module, state, ', '.join(STATES)))
            continue
        if state == 'reviewed' and r['left']:
            bad.append('%s: reviewed, but %d body/bodies still to port (%s)'
                       % (module, r['left'], ' '.join(r['left_names'][:4])))
        if state == 'skip' and r['left'] and not note:
            bad.append('%s: skip without a reason in the note column' % module)
    return bad


def write_md(path, cls, rows, notes):
    order = [t for t, _p in audit.SLICES] + ['unassigned']
    by_slice = {}
    for module, r in rows.items():
        by_slice.setdefault(audit.slice_of(module), []).append((module, r))

    lines = []
    w = lines.append
    w('# The porting ledger - one row per file of `../src`')
    w('')
    w('Generated by `py tools/ledger.py --md portable_docs/PORTING-LEDGER.md`; '
      'regenerate rather than edit.  The hand half lives in '
      '`tools/ledger_notes.tsv` and survives regeneration.')
    w('')
    w('The rule this file exists for: **a file is processed once**.  A row is a '
      'file of the reconstruction; `left` is every body of it that is still work, '
      '`state` is measured unless `tools/ledger_notes.tsv` says otherwise.  Before '
      'a slice, `py tools/ledger.py --check` must pass: it fails when a file is '
      'marked `reviewed` and still has bodies to port, i.e. when the note and the '
      'tree disagree.')
    w('')
    w('Columns: `fns` definitions in the file, `same` a port with the same name, '
      '`rename` the body is in the port under another name (a *candidate* - see '
      "the backlog's B table), `host` replaced by the host layer by design "
      "(backlog C), `left` bodies still to port (backlog A + D), `tests` how many "
      'of its ported names the self test mentions (a behavioural check, not a name '
      'check - a lower bound, since a test may exercise a body without naming it).')
    w('')

    tot = {k: sum(r[k] for r in rows.values())
           for k in ('fns', 'lines', 'same', 'rename', 'host', 'left',
                     'left_lines', 'tests')}
    w('## Numbers')
    w('')
    w('| | |')
    w('|---|---|')
    w('| files of `../src` (+`wip`) | **%d** |' % len(rows))
    w('| function definitions | %d (%d lines) |' % (tot['fns'], tot['lines']))
    w('| ported under the same name | %d |' % tot['same'])
    w('| ported under another name (candidate) | %d |' % tot['rename'])
    w('| replaced by the host layer | %d |' % tot['host'])
    w('| **still to port** | **%d bodies, %d lines** |'
      % (tot['left'], tot['left_lines']))
    w('| ported names the self test mentions | %d |' % tot['tests'])
    w('| files with nothing left | **%d** |'
      % len([m for m, r in rows.items() if r['left'] == 0]))
    w('| files with nothing done | %d |'
      % len([m for m, r in rows.items()
             if r['left'] and r['same'] == 0 and r['rename'] == 0]))
    w('')

    w('## By slice')
    w('')
    w('| slice | files | left | lines left | files complete |')
    w('|---|---|---|---|---|')
    for title in order:
        entries = by_slice.get(title)
        if not entries:
            continue
        w('| %s | %d | %d | %d | %d |'
          % (title, len(entries), sum(r['left'] for _m, r in entries),
             sum(r['left_lines'] for _m, r in entries),
             len([1 for _m, r in entries if r['left'] == 0])))
    w('')

    # the ledger itself
    w('## The ledger')
    w('')
    w('| slice | file | range | fns | same | rename | host | left | lines left | tests | state | what is left |')
    w('|---|---|---|---|---|---|---|---|---|---|---|---|')
    for title in order:
        entries = by_slice.get(title)
        if not entries:
            continue
        for module, r in sorted(entries,
                                key=lambda e: (-e[1]['left'], e[0])):
            left = ', '.join('`%s`' % n for n in sorted(r['left_names'])[:4])
            if len(r['left_names']) > 4:
                left += ' …'
            note = r['note'][2] if r['note'] and r['note'][2] else ''
            state = r['state']
            if note:
                state = '%s (%s)' % (state, note)
            w('| %s | `%s` | %s | %d | %d | %d | %d | %d | %d | %d | %s | %s |'
              % (title.split()[0], module, ('`%s`' % r['range'])
                 if r['range'] else '', r['fns'], r['same'], r['rename'],
                 r['host'], r['left'], r['left_lines'], r['tests'], state, left))
    w('')

    # next up
    w('## Next, file by file')
    w('')
    w('The order a session can take: the smallest file that unblocks the most, '
      'inside the slice order of `SESSION-START.md` §4a.  A file with `left` 0 and '
      '`state` `complete` is done - do not walk it again.')
    w('')
    w('| next | slice | file | left | lines | why |')
    w('|---|---|---|---|---|---|')
    todo = [(m, r) for m, r in rows.items() if r['left']]
    todo.sort(key=lambda e: (order.index(audit.slice_of(e[0])), e[1]['left'],
                             -e[1]['lines']))
    why = {
        'msgshow.c': 'the message movies of the start-up chain',
        'mainpath.c': 'init_game_paths: the INI path keys into the asset layer',
        'system.c': 'system_init / game_quit / the date strings',
        'gfx.c': 'set_graphics_mode, restore_text_mode, fade_in_palette',
        'sprite.c': "graphics_startup/close and the picture-pack reset",
        'files2.c': 'set_ini_base / set_game_path / game_path_join',
        'upanel2.c': 'load_audio_options (the INI\'s sound block)',
        'video.c': "the drawing half (mark_dirty_rows_merge, video_init's use)",
        'gwfile.c': 'the text database open/close',
    }
    for module, r in todo[:24]:
        w('| %d | %s | `%s` | %d | %d | %s |'
          % (todo.index((module, r)) + 1, audit.slice_of(module).split()[0],
             module, r['left'], r['left_lines'], why.get(module, '')))
    w('')

    # the hand half
    w('## Verdicts (the hand half)')
    w('')
    w('`tools/ledger_notes.tsv` - `file<TAB>state<TAB>date<TAB>note`.  States: '
      '`reviewed` (the renames were checked; what remains is host layer), '
      '`in-progress`, `blocked`, `skip` (out of scope by design, with the reason '
      'in the note).  `--check` fails on a `reviewed` file that still has bodies to '
      'port - that is the whole point of keeping the two halves apart.')
    w('')
    if notes:
        w('| file | state | date | note |')
        w('|---|---|---|---|')
        for module in sorted(notes):
            state, date, note = notes[module]
            w('| `%s` | %s | %s | %s |' % (module, state, date, note))
    else:
        w('*(empty - nothing has been reviewed by hand yet; every row above is '
          'measured)*')
    w('')
    text = '\n'.join(lines)
    with io.open(path, 'w', encoding='utf-8', newline='\n') as fh:
        fh.write(text + '\n')
    return len(lines)


def main(argv):
    md = os.path.join(ROOT, 'portable_docs', 'PORTING-LEDGER.md')
    if '--md' in argv:
        md = argv[argv.index('--md') + 1]
    notes_path = None
    if '--notes' in argv:
        notes_path = argv[argv.index('--notes') + 1]
    cls, rows, notes = build(notes_path)
    bad = stale(rows, notes)
    if '--check' in argv:
        for b in bad:
            print('LEDGER: %s' % b)
        todo = sum(r['left'] for r in rows.values())
        print('ledger: %d files, %d bodies left%s'
              % (len(rows), todo, '' if not bad else ' - %d stale verdict(s)' % len(bad)))
        return 1 if bad else 0
    n = write_md(md, cls, rows, notes)
    print('wrote %s (%d lines)' % (md, n))
    if '--slice' in argv:
        want = argv[argv.index('--slice') + 1]
        for module, r in sorted(rows.items(), key=lambda e: -e[1]['left']):
            if audit.slice_of(module).startswith(want) and r['left']:
                print('  %-16s %3d left  %4d lines  %s'
                      % (module, r['left'], r['left_lines'],
                         ' '.join(r['left_names'][:6])))
    if '--verbose' in argv:
        for module, r in sorted(rows.items(), key=lambda e: (-e[1]['left'], e[0])):
            print('  %-16s fns %3d same %3d rename %3d host %3d left %3d tests %3d %s'
                  % (module, r['fns'], r['same'], r['rename'], r['host'],
                     r['left'], r['tests'], r['state']))
    if bad:
        for b in bad:
            print('LEDGER: %s' % b)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
