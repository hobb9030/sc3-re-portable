"""Which of the names `unported.py` calls missing are actually work?

    py tools/audit.py [--md FILE] [--verbose]

`tools/unported.py` answers "no definition of this name in the port".  That set is
a mixture of three different things, and only the first is work:

  * **to port**   - `../src` has the body, the port has none, and nothing in the
                    port stands in for it;
  * **renamed**   - the body *is* in the port under another name (`q_movie_open`
                    ->   `game_movie_open_asset`); the tool proposes the match by
                    comparing the *set of functions each body calls* (a ported body
                    keeps its call graph, so this survives a rename and does not
                    survive a rewrite), and the proposal is a candidate to check;
  * **replaced**  - the module is host-layer by design (`memhnd.c`, `kbd.c`,
                    `mouse*`, `cd*`, `sndail.c`'s DPMI half): the port does that
                    job through `game_mem.c`, `game_input.c`, the platform, ...

It also lists what is *called* by `../src` but defined nowhere in it - the region
`../src` does not cover (0x6E6B0 .. 0x9xxxx: the AIL library, VESA, the CRT).  Those
are the places a ported module has to stop and say "replaced by ..." rather than
quietly invent a body.

The output is `portable_docs/PORTING-BACKLOG.md`: the work list the porting slices
are cut from.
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
CALL = re.compile(r'(?<![.>])\b([A-Za-z_][A-Za-z0-9_]*)\s*\(')
TYPES = {'void', 'char', 'int', 'short', 'long', 'float', 'double', 'unsigned',
         'signed', 'struct', 'union', 'const', 'static', 'extern'}
NOTNAMES = {'if', 'for', 'while', 'switch', 'return', 'sizeof', 'case', 'do', 'else',
            'defined', 'va_arg', 'va_start', 'va_end'}
BLOCK_COMMENT = re.compile(r'/\*.*?\*/', re.S)
LINE_COMMENT = re.compile(r'//[^\n]*')

# names that are not the game's own code: the C library, the AIL surface, the
# DOS/BIOS calls and the compiler's helpers.  A call to one of these from a ported
# body is the porting tax (PORTING.md), not a missing function.
LIBC = set('''
printf fprintf sprintf snprintf vsprintf strcpy strncpy strcat strncat strcmp strncmp
stricmp strnicmp strlen strchr strrchr strstr strtok strupr strlwr memcpy memmove
memset memcmp memchr malloc calloc realloc free abs atoi atol atof exit atexit time
localtime rand srand qsort bsearch toupper tolower isalpha isdigit isspace getenv
fopen fclose fread fwrite fseek ftell fgetc fputc fgets fputs fflush remove rename
system getchar putchar puts scanf sscanf fopen_s sprintf_s strncpy_s memcpy_s
_open _close _read _write _lseek _seek lseek open close read write seek
_lseek _creat _dos_open _dos_close _dos_read _dos_write _dos_getvect _dos_setvect
_dos_allocmem _dos_freemem _dos_findfirst _dos_findnext _dos_getdate _dos_gettime
int86 int386 int386x _int86 _int386 farcalloc farfree segread
outp outpw inp inpw enable disable geninterrupt _enable _disable
itoa utoa ltoa strlwr strupr strcmpi strnicmp memicmp
sqrt atan2 sin cos fabs atof floor ceil
_nmalloc _nfree _nmalloc_s _expand _heapchk
AIL_startup AIL_shutdown AIL_delay AIL_register_timer AIL_set_timer_frequency
AIL_start_timer AIL_stop_timer AIL_release_timer_handle
'''.split())

MACRO = re.compile(r'^[A-Z_][A-Z0-9_]*$')

HOST = [
    (('memhnd', 'memwip', 'mempurge', 'mempurg', 'memfind', 'memxor', 'cpyskip', 'mem.c'),
     'game_mem.c: host heap (malloc/free), no DOS memory blocks'),
    (('filesio', 'filebuf', 'files.c'), 'game_files.c: memory-backed handles'),
    (('cd.c', 'cdfind'), 'no CD: the data directory game_files.c was given'),
    (('pcx', 'pit'), 'not ported on purpose (screenshots, the PIT clock)'),
    (('vidpres',), "the platform backend's present()"),
    (('mouse', 'mousecch', 'mouseshp', 'mousetmr', 'mousedrw', 'mcurwip', 'curcache',
      'mbounds'), "the host's own cursor and mouse"),
    (('kbd',), "game_input.c + the platform's key events"),
    (('sndail',), 'game_audio_ail.c: the AIL surface over sc3_mixer/libc'),
    (('serial', 'ipx', 'modem', 'netlink', 'netmsg', 'netready', 'netwip', 'netfcnt',
      'netfleet', 'net.c', 'ipxlist'), 'out of scope: single player only'),
    (('misowip', 'misowp2', 'misocam'), 'out of scope: the isometric battle view'),
]

# per-name host replacements: modules that are *mostly* the game's own code but
# hold a few functions the port does through the platform (the software cursor
# inside video.c, the AIL timer inside system.c, the CD probe inside sound.c).
REPLACED_NAMES = {
    'crit_error_handler': 'DOS int 24h: an I/O error the host cannot resume',
    'crit_handler_install': 'DOS int 24h',
    'crit_handler_restore': 'DOS int 24h',
    'q_set_background': 'the port renders the whole frame: no background surface to '
                        'lock (mem_lock is host-layer)',
    'sound_shutdown': 'audio_shutdown (game_audio.c)',
    'timer_init': 'sc3_clock: the platform clock',
    'timer_shutdown': 'sc3_clock: the platform clock',
    'timer_tick': 'sc3_clock: the platform clock',
    'video_init': 'game_video_init (the surface is host memory)',
    'video_shutdown_hook': 'game_video_shutdown',
    'set_video_mode': 'the platform backend (one fixed 640x480 surface)',
    'set_video_bank': 'VESA bank switching: no host equivalent',
    'cursor_add': 'the host cursor (no software cursor)',
    'cursor_hide': 'the host cursor (no software cursor)',
    'cursor_show': 'the host cursor (no software cursor)',
    'cursor_set': 'the host cursor (no software cursor)',
    'cursor_remove': 'the host cursor (no software cursor)',
    'cursor_hits_rect': 'the host cursor (no software cursor)',
    'cursor_hide_and_save': 'the host cursor (no software cursor)',
    'init_mouse': 'the platform mouse',
    'install_mouse_hooks': 'the platform mouse',
    'mouse_shutdown': 'the platform mouse',
    'set_mouse_bounds': 'the platform mouse',
    'set_mouse_track': 'the platform mouse',
    'set_mouse_cursor': 'the platform mouse',
    'mouse_bounds_fullscreen': 'the platform mouse',
    'mouse_get_state': 'the platform mouse',
    'mouse_wait_release': 'the platform mouse',
    'present_screen': 'the platform present()',
    'present_screen_cursor': 'the platform present()',
    'present_with_cursor': 'the platform present()',
    'expand_page_to_24bit': 'the platform palette (24-bit colours)',
    'cd_check_drive': 'no CD device: the data directory',
    'cd_drive_get': 'no CD device',
    'cd_drive_set': 'no CD device',
    'cd_wait': 'no CD device',
    'cd_spin_up': 'no CD device',
    'joy_read': 'no joystick in the port (the device dialogs say so)',
    'joy_buttons': 'no joystick in the port',
    'pc_speaker_beep': 'no PC speaker',
    'write_pcx_file': 'screenshots are not written',
    'pcx_write_rle_pair': 'screenshots are not written',
    'pit_read_us': 'sc3_clock: the platform clock',
    'kbd_init': 'game_input.c + the platform key events',
    'kbd_isr': 'game_input.c + the platform key events',
    'kbd_hook': 'game_input.c + the platform key events',
    'kbd_unhook': 'game_input.c + the platform key events',
    'kbd_restore': 'game_input.c + the platform key events',
    'kbd_break_handler': 'game_input.c + the platform key events',
    'key_get_upper': 'game_input.c + the platform key events',
    # files2.c's thin wrappers over the DOS handle functions: the port has the
    # same calls over its own handles, so these are not work.  What is *not*
    # replaced in files2.c is the path layer (set_ini_base/set_game_path/
    # game_path_join/build_asset_path), which the port genuinely lacks.
    'file_length': 'handle_length (game_files.c)',
    'file_read_items': 'read_handle (game_files.c)',
    'file_gets': 'read_handle (game_files.c)',
    'file_putc': 'write_handle (game_files.c)',
    'file_write_word': 'write_handle (game_files.c)',
    'file_write': 'write_handle (game_files.c)',
    'file_write_items': 'write_handle (game_files.c)',
    'seek_asset': 'seek_handle (game_files.c)',
    'dos_access': 'sc3_file_exists (sc3_path.c)',
    # ../src/uievent.c's two orphans: nothing in the reconstructed game calls
    # them (they are the replay source's install and a delayed event post)
    'sub_015ba0': 'nothing in ../src calls it: the replay/demo event source',
    'sub_015ce0': 'nothing in ../src calls it: a +1000 tick event post',
    # ../src/uiframe.c: the empty function after ui_widget_draw_frame - its
    # `ret` is that function's shared aligned ret, there is no body
    'sub_030350': 'an empty function: the shared aligned ret of ui_widget_draw_frame',
    # ../src/gwfile.c's two wrappers over the DOS handle functions
    'gw_fread': 'read_handle (game_files.c)',
    'gw_fwrite': 'write_handle (game_files.c)',
}

# what a host-layer module is replaced *by*, for the modules named in HOST above
CURATED_RENAMES = {
    'q_movie_init': 'game_movie_set_viewport',
    'q_movie_open': 'game_movie_open_asset',
    'q_movie_close': 'game_movie_close',
    'q_movie_shutdown': 'game_movie_shutdown',
    'q_movie_render_frame': 'game_movie_render_frame',
    'q_frame_commit': 'game_movie_show_frame',
    'q_movie_sync_frame': 'game_movie_sync',
    'q_movie_wait_ticks': 'game_movie_wait',
    'q_cell_table_build': 'game_movie_bind_image',
    'q_movie_blank_palette': 'game_movie_blank_palette',
    'q_movie_restore_palette': 'game_movie_restore_palette',
    'init_audio': 'audio_start',
    'shutdown_audio': 'audio_shutdown',
    'video_init': 'game_video_init',
    'video_shutdown_hook': 'game_video_shutdown',
    'load_text_db': 'text_database_open',
    'text_db_close': 'text_database_close',
    'enable_drawing': 'the host cursor (no software cursor: ../src/wip/mcurwip.c)',
    'disable_drawing': 'the host cursor (no software cursor: ../src/mousetmr.c)',
    # verified by grep: the port defines these under the game_ prefix
    'melee_starfield_init': 'game_melee_starfield_init',
    'melee_starfield_free': 'game_melee_starfield_free',
    'melee_object_new': 'game_melee_object_new',
    'melee_object_append': 'game_melee_object_append',
    'melee_object_first': 'game_melee_object_first',
    'melee_object_free': 'game_melee_object_free',
    # the rest of mobject.c: the pool, the ordered insert, the tail and the
    # owner sweep - all four in game_melee.c under the game_ prefix
    'melee_object_pool_init': 'game_melee_pool_init',
    'melee_object_insert_before': 'game_melee_object_insert_before',
    'melee_object_last': 'game_melee_object_last',
    'melee_object_clear_owner': 'game_melee_object_clear_owner',
    # ../src/wip/halfswip.c: the credits' one-colour black (game_credits.c)
    'sub_013fb0': 'palette_set_black',
    # ../src/mstarfld.c: the battle's parallax starfield (game_melee.c)
    'melee_draw_starfield': 'game_melee_draw_starfield',
    'melee_camera_center_on_ships': 'game_melee_camera_center_on_ships',
    'melee_world_to_screen_x': 'game_melee_world_to_screen_x',
    'melee_world_to_screen_y': 'game_melee_world_to_screen_y',
    'system_display_name': 'galaxy_display_name',
    'planet_richest_side': 'planet_richest_owner',
    'sub_014b00': 'interface_key_handler',
    'sub_013ff0': 'credits_screen',
    'sub_058000': 'dialog_slot00_build',
    # ../src/wip/gwfilwip.c: the text decompressor; the port's decoder is
    # sc3_lzhuff.c, verified against Tools/sc3_formats/lzhuff.py
    'text_decompress': 'sc3_lzhuff_decompress',
    # ../src/uievent.c: the port merged the queue helpers into game_input.c
    # (`event_insert` is the original's sub_015bc0 + sub_015c10 in one body)
    'sub_015bc0': 'event_insert',
    'sub_015c10': 'event_insert',
    'sub_015ca0': 'event_post_at',
    'sub_015d20': 'ui_queue_is_empty',
    'sub_015d30': 'event_duplicate',
}


def clean(text):
    text = BLOCK_COMMENT.sub(' ', text)
    text = '\n'.join(l for l in text.split('\n') if not l.lstrip().startswith('#'))
    return LINE_COMMENT.sub(' ', text)


def scan(path):
    """Every function definition in a file: name -> (line, lines-of-body, calls)."""
    text = clean(open(path, encoding='utf-8', errors='replace').read())
    out = {}
    for m in DEF.finditer(text):
        name = m.group(1)
        if name in NOTNAMES:
            continue
        # walk the body's braces to find its end
        i = text.index('{', m.end() - 1)
        depth = 0
        j = i
        while j < len(text):
            if text[j] == '{':
                depth += 1
            elif text[j] == '}':
                depth -= 1
                if depth == 0:
                    break
            j += 1
        body = text[i:j + 1]
        calls = {c for c in CALL.findall(body)
                 if c not in NOTNAMES and c != name and c not in TYPES}
        line = text.count('\n', 0, m.start()) + 1
        if name not in out:
            out[name] = (line, body.count('\n') + 1, calls)
    return out


def collect():
    src = {}            # name -> (module, line, lines, calls)
    for base in (SRC, WIP):
        if not os.path.isdir(base):
            continue
        for f in sorted(os.listdir(base)):
            if not f.endswith('.c'):
                continue
            for name, (line, n, calls) in scan(os.path.join(base, f)).items():
                src.setdefault(name, (f, line, n, calls))
    port = {}           # name -> (module, lines, calls)
    for root, _d, files in os.walk(PORT):
        for f in sorted(files):
            if not f.endswith(('.c', '.h')):
                continue
            rel = os.path.relpath(os.path.join(root, f), PORT)
            for name, (line, n, calls) in scan(os.path.join(root, f)).items():
                port.setdefault(name, (rel, n, calls))
    return src, port


DLG = re.compile(r'^dlg(\d\d)\.c$')
SLOT_ROW = re.compile(r'\{\s*0x([0-9A-Fa-f]{5,6})u\s*,\s*\d\s*,\s*\(void \*\)')
SUBFN = re.compile(r'^sub_([0-9a-f]{5,6})$')


def port_slot_addresses():
    """The original addresses the port's dialogue slots bind.

    A slot's handlers live in `struct slot_callback` tables
    (`{ 0x05eb70u, 1, (void *)slot14_sub70 }`), and one ported body can serve
    several addresses when the original compiled identical functions - so the
    *address* is what says "this body is in the port", not the name."""
    path = os.path.join(PORT, 'game', 'game_dialog_slots.c')
    try:
        text = open(path, encoding='utf-8', errors='replace').read()
    except OSError:
        return set()
    return {int(a, 16) for a in SLOT_ROW.findall(text)}
MARK = re.compile(r'/\*\s*sub_([0-9A-Fa-f]{5,6})\b')


def port_marked_addresses():
    """The originals a port body carries a `/* sub_05AD10 */` marker for.

    A body the generator wrote keeps the original's name in a comment above it
    (`/* sub_05ad10 */ static unsigned short hint01_node(void)`), which is how a
    renamed body that neither alias rule nor a call graph can recover still says
    "this is ported".  Case-insensitive: both spellings are in the tree, and a
    marker is a claim about a body, so a file that has none contributes none."""
    found = set()
    for root, _dirs, files in os.walk(PORT):
        for f in files:
            if not f.endswith(('.c', '.h')):
                continue
            try:
                text = open(os.path.join(root, f), encoding='utf-8',
                            errors='replace').read()
            except OSError:
                continue
            found.update(int(a, 16) for a in MARK.findall(text))
    return found
SUB = re.compile(r'^sub_05[0-9a-f]{4}$')
CHOICES = re.compile(r'^dialog_slot(\d\d)_choices$')


def alias_names(module, fn):
    """The port's possible names for a renamed dialogue slot body.

    Two spellings are in the tree: `sub_05fb80` -> `slot26_subb80` (the last
    three hex digits) and `-> slot26_sub80` (the last two), so both are tried and
    the one the port actually defines wins.  A rule that finds nothing leaves the
    name in the missing list, so a wrong guess cannot hide work."""
    m = DLG.match(module)
    if not m:
        return []
    out = []
    if SUB.match(fn):
        out.append('slot%s_sub%s' % (m.group(1), fn[-3:]))
        out.append('slot%s_sub%s' % (m.group(1), fn[-2:]))
    m2 = CHOICES.match(fn)
    if m2:
        out.append('dialog_slot%s_run' % m2.group(1))
    return out


# a call-graph match that is known to be *wrong*: moved to D with its suggestion
# visible, so a reader sees the candidate but does not cross the name off.
KNOWN_FALSE = {
    'ui_draw_panel_title',      # the dialog title bar is not the interface panel's
    'colony_draw_object_counts',  # the resource counters are a different drawer
}


def host_replacement(module):
    base = module.lower()
    for prefixes, what in HOST:
        if base.startswith(prefixes):
            return what
    return None


SLICES = [
    ('W1 start-up chain', ('system', 'mainpath', 'msgshow', 'gfx', 'sprite', 'video',
                           'files2', 'upanel2', 'gwfile', 'gwfilwip', 'gamemain',
                           'uievent', 'uiframe')),
    ('W2 widget base', ('wset', 'widget', 'widg', 'upanel', 'uishade', 'uishawip',
                        'guigrp', 'uibtn')),
    ('W3 sound / volume / configs', ('sound.c', 'snd', 'uivolwip', 'plcfg', 'musstart')),
    ('W4 screens', ('svdraw', 'galmap', 'galload', 'galfuel', 'galicwip', 'galmawip',
                    'coleff', 'colvwip', 'mstarfld', 'mship4', 'mcamera', 'mscene',
                    'sprset', 'savegame', 'racedlg', 'sysmisc', 'planwip', 'vecwip',
                    'orbicon', 'artverb', 'svpick', 'tctxout', 'tctxbcl', 'tinline',
                    'mscale', 'mrescale')),
    ('W5 dialogue slots', ('dlg',)),
]


def slice_of(module):
    base = module.lower()
    for title, prefixes in SLICES:
        if base.startswith(tuple(prefixes)):
            return title
    return 'unassigned'


def similarity(a, b):
    if not a or not b:
        return 0.0
    inter = len(a & b)
    return inter / float(len(a | b))


def best_match(calls, port, taken):
    """The port function whose call set is the most like this one's."""
    if len(calls) < 3:
        return None, 0.0
    best, score = None, 0.0
    for name, (_mod, _n, pcalls) in port.items():
        if name in taken or len(pcalls) < 3:
            continue
        s = similarity(calls, pcalls)
        if s > score:
            best, score = name, s
    return best, score


def classify(src, port):
    """Split every missing name into the four buckets - one implementation, so
    `audit.py` and `ledger.py` can never disagree."""
    missing = sorted(n for n in src if n not in port)
    bound = port_slot_addresses()
    marked = port_marked_addresses()
    to_port, renamed, replaced, unclear = [], [], [], []
    taken = set()
    for name in missing:
        module, line, nlines, calls = src[name]
        alias = CURATED_RENAMES.get(name)
        if alias is None:
            alias = next((c for c in alias_names(module, name) if c in port), None)
        if alias is None and module.startswith('dlg') and SUBFN.match(name):
            addr = int(SUBFN.match(name).group(1), 16)
            if addr in bound:
                alias = 'a slot_callback row of 0x%X' % addr
            elif addr in marked:
                alias = 'the /* sub_%s */ marker' % SUBFN.match(name).group(1).upper()
        if alias and (alias in port or alias.startswith(('a ', 'the '))):
            renamed.append((name, module, alias, 'curated'))
            continue
        host = REPLACED_NAMES.get(name) or host_replacement(module)
        if host is not None:
            replaced.append((name, module, host))
            continue
        # Inside dlgNN.c every node calls the same three or four dialogue
        # helpers, so a call-graph match there is noise: the alias rule above is
        # the only thing that tells a rename from a hole.
        cand, score = (None, 0.0) if module.startswith('dlg') else \
            best_match(calls, port, taken)
        if cand is not None and score >= 0.85 and len(calls) >= 5 \
                and name not in KNOWN_FALSE:
            taken.add(cand)
            renamed.append((name, module, cand, '%.2f' % score))
            continue
        if len(calls) < 3 or (cand is not None and score >= 0.55):
            # too few calls to compare, or a plausible but unverified match: a
            # human has to look - and the suggestion travels with the row
            unclear.append((name, module, line, nlines,
                            '%s %.2f' % (cand, score) if cand is not None else ''))
            continue
        to_port.append((name, module, line, nlines, len(calls)))

    # what ../src calls but defines nowhere: the region it does not cover
    defined = set(src)
    called = {}
    for name, (_m, _l, _n, calls) in src.items():
        for c in calls:
            if c in defined or c in port or c in LIBC or MACRO.match(c):
                continue
            called.setdefault(c, set()).add(name)
    return {
        'missing': missing,
        'to_port': to_port,
        'renamed': renamed,
        'replaced': replaced,
        'unclear': unclear,
        'called': called,
    }


def main(argv):
    md = None
    verbose = '--verbose' in argv
    if '--md' in argv:
        md = argv[argv.index('--md') + 1]
    src, port = collect()
    cls = classify(src, port)
    missing = cls['missing']
    to_port = cls['to_port']
    renamed = cls['renamed']
    replaced = cls['replaced']
    unclear = cls['unclear']
    called = cls['called']

    lines = []
    w = lines.append
    w('# The porting backlog')
    w('')
    w('Generated by `py tools/audit.py --md portable_docs/PORTING-BACKLOG.md`; '
      'regenerate rather than edit.')
    w('')
    w('`UNPORTED.md` answers *"has the port a definition with this name?"*.  This '
      'file answers the next question: *of the names it calls missing, which are '
      'actually work?*  The answer splits them in four, and only the first is a '
      'porting task:')
    w('')
    w('* **A. to port** - `../src` has the body, the port has none and nothing '
      'stands in for it;')
    w('* **B. renamed** - the body *is* in the port under another name; the match '
      'is proposed from the *call graph* (a ported body keeps the functions it '
      'calls, so a rename survives and a rewrite does not) and must be checked by '
      'eye before the name is crossed off;')
    w('* **C. replaced** - the module or the single function is host-layer by '
      'design: the port does that job through `game_mem.c`, `game_input.c`, '
      '`game_files.c`, the platform;')
    w('* **D. to port after a glance** - fewer than three calls, or a candidate the '
      'tool is not sure about: the row carries the suggestion, a human decides in a '
      'minute.  **A + D is the work.**')
    w('')
    w('The counts differ from `UNPORTED.md` on purpose: that tool applies a name '
      'rule to the dialogue slots (`sub_05xxxx` -> `slotNN_subxxx`) and reports '
      '431; the raw name comparison is 745.  Both are right about their own '
      'question.')
    w('')
    w('Inside `dlgNN.c` every node calls the same three or four dialogue helpers, so '
      'a call-graph match there is noise; for those modules the slot-name rule is '
      'the only classifier, and the rest of the slots are work.')
    w('')
    w('| | names | ~lines |')
    w('|---|---|---|')
    w('| missing from the port (`unported.py`) | **%d** | |' % len(missing))
    w('| A. to port (a hole, nothing stands in for it) | **%d** | %d |'
      % (len(to_port), sum(e[3] for e in to_port)))
    w('| D. to port after a glance (few calls / weak candidate) | **%d** | %d |'
      % (len(unclear), sum(e[3] for e in unclear)))
    w('| **A + D: the work** | **%d** | **%d** |'
      % (len(to_port) + len(unclear),
         sum(e[3] for e in to_port) + sum(e[3] for e in unclear)))
    w('| B. renamed (candidate) | **%d** | |' % len(renamed))
    w('| C. replaced by the host layer | **%d** | |' % len(replaced))
    w('')
    w('So "finish the port" is ~%d bodies, ~%d lines of `../src` - not 431 names.'
      % (len(to_port) + len(unclear),
         sum(e[3] for e in to_port) + sum(e[3] for e in unclear)))
    w('')

    # A: by slice, then by module
    w('## A. Bodies to port')
    w('')
    w('| slice | functions | lines |')
    w('|---|---|---|')
    by_slice = {}
    for name, module, line, nlines, ncalls in to_port:
        by_slice.setdefault(slice_of(module), []).append((name, module, line, nlines))
    for title in [t for t, _p in SLICES] + ['unassigned']:
        fns = by_slice.get(title)
        if not fns:
            continue
        w('| %s | %d | %d |' % (title, len(fns), sum(e[3] for e in fns)))
    w('')
    w('| slice | module | functions | lines | names (biggest first) |')
    w('|---|---|---|---|---|')
    for title in [t for t, _p in SLICES] + ['unassigned']:
        fns = by_slice.get(title)
        if not fns:
            continue
        by_module = {}
        for name, module, line, nlines in fns:
            by_module.setdefault(module, []).append((name, nlines))
        for module in sorted(by_module, key=lambda m: -sum(n for _f, n in by_module[m])):
            entries = by_module[module]
            names = ', '.join('`%s`' % f for f, _n in
                              sorted(entries, key=lambda e: -e[1])[:6])
            w('| %s | `%s` | %d | %d | %s%s |'
              % (title.split()[0], module, len(entries), sum(n for _f, n in entries),
                 names, ' …' if len(entries) > 6 else ''))
    w('')

    # B
    w('## B. Renamed: the body is in the port under another name')
    w('')
    w('`score` is the call-graph similarity (1.00 = the same functions called); a '
      'curated row is one already checked in the tree.  A row here is a *candidate*: '
      'open both bodies and compare before crossing the name off `UNPORTED.md`.')
    w('')
    w('| `../src` name | module | port name | score |')
    w('|---|---|---|---|')
    for name, module, cand, score in sorted(renamed, key=lambda e: e[1]):
        w('| `%s` | `%s` | `%s` | %s |' % (name, module, cand, score))
    w('')

    # C
    w('## C. Replaced by the host layer, not missing')
    w('')
    by_host = {}
    for name, module, host in replaced:
        by_host.setdefault(host, []).append((module, name))
    w('| replaced by | names | modules | the names |')
    w('|---|---|---|---|')
    for host in sorted(by_host, key=lambda h: -len(by_host[h])):
        mods = sorted({m for m, _n in by_host[host]})
        names = sorted({n for _m, n in by_host[host]})
        w('| %s | %d | %s | %s%s |'
          % (host, len(by_host[host]),
             ', '.join('`%s`' % m for m in mods[:5]) + (' …' if len(mods) > 5 else ''),
             ', '.join('`%s`' % n for n in names[:8]),
             ' …' if len(names) > 8 else ''))
    w('')
    w('These are not work.  `UNPORTED.md` must be read with this table next to it: '
      'a name listed under one of those modules is *replaced*, and the port owes a '
      'line in the module that replaced it, not a body copied from `../src`.')
    w('')

    # D
    w('## D. To port after a glance')
    w('')
    w('Two reasons a name lands here: its body has fewer than three calls (no call '
      'graph to compare), or the best candidate is below the bar.  The last column '
      'is the tool\'s guess - check it, then move the row into A (work) or B '
      '(rename).  Together with A this is the backlog.')
    w('')
    w('| slice | `../src` name | module | line | lines | the tool suggests |')
    w('|---|---|---|---|---|---|')
    for name, module, line, nlines, hint in sorted(
            unclear, key=lambda e: (slice_of(e[1]), e[1], e[2])):
        w('| %s | `%s` | `%s` | %d | %d | %s |'
          % (slice_of(module).split()[0], name, module, line, nlines,
             ('`%s`' % hint.split()[0]) if hint else ''))
    w('')

    # E
    w('## E. Called by `../src`, defined nowhere in it')
    w('')
    w('`../src` covers `0x010010`-`0x06E6B0`; the image goes on to `0x09xxxx` with '
      'the AIL 3.5 library, the VESA driver and the CRT, which nobody reconstructed. '
      'A ported module that reaches into that region must stop and name the '
      'replacement - never invent a body.  `sub_09009a` (called by '
      '`init_game_paths`, at `0x9009A`, the records it writes at '
      '`0x117AAE`..`0x117AB4`) is the one on the start-up chain.')
    w('')
    w('Each row is a hint, not a verdict: the list still carries calls through the '
      'game\'s own function-pointer globals (`fleet_hook_c`, `on_meet`, `weapon` - '
      'variables in `../src`, not functions) and the odd CRT name.  What it is for '
      'is the *real* members: `copy_page_to_screen_*`, `sub_079a70`/`sub_079cc0`/'
      '`sub_07b420`, `sub_06e406`, `sub_0707fa`, `dpmi_real_call`, the `adpcm_*` '
      'decoder the port wrote itself (`sc3_adpcm.c`).')
    w('')
    w('| name | called by (`../src`) |')
    w('|---|---|')
    for name in sorted(called, key=lambda n: (-len(called[n]), n)):
        callers = sorted(called[name])
        w('| `%s` | %s%s |' % (name, ', '.join('`%s`' % c for c in callers[:4]),
                               ' …' if len(callers) > 4 else ''))
    w('')

    # F
    w('## F. What this means for the slices')
    w('')
    w('| slice | what it takes from A | why then |')
    w('|---|---|---|')
    w('| W1 the start-up chain | `system.c`, `mainpath.c`, `msgshow.c`, `gfx.c`, '
      '`sprite.c`\'s graphics half, `video.c`\'s mode half, `files2.c`\'s path half, '
      '`upanel2.c`, `gwfile.c`\'s text db | it is the difference between "a driver '
      'at the menu" and "the game": splash, the three start-up messages, the music '
      'trigger, the save before the menu |')
    w('| W2 the widget base | `wset3*`, `wset4*`, `wset5/6`, `widget52`, `guigrp3`, '
      '`upanel`, `uishade2`, `uishawip`, `tctxbcl` | cheap, mechanical, and it is '
      'what the screens\' leftover drawers are written on top of |')
    w('| W3 sound, volume, player configs | `sound.c`\'s lifecycle, `sndwip.c`, '
      '`sndvol.c`/`sndfxvol.c`/`uivolwip.c`, `plcfg*` | closes P7 |')
    w('| W4 the screens\' leftovers | `svdraw*`, `galmap*`, `galload`, `galfuel`, '
      '`galicwip`, `coleff`, `colvwip`, `mstarfld`, `mship4`, `mcamera`, `savegame.c` | '
      'what a player sees on the four screens |')
    w('| W5 the dialogue slots | `dlg11`, `dlg16`, `dlg14`, `dlg27`, `dlg26`, `dlg17` '
      'and the singles | the most content per line of code |')
    w('')
    text = '\n'.join(lines)
    if md:
        with open(md, 'w', encoding='utf-8', newline='\n') as fh:
            fh.write(text + '\n')
        print('wrote %s (%d lines)' % (md, len(lines)))
    if verbose or not md:
        print('missing %d: to port %d, renamed %d, replaced %d, unclear %d'
              % (len(missing), len(to_port), len(renamed), len(replaced), len(unclear)))
        for name, module, line, nlines, ncalls in to_port:
            print('  PORT %-28s %-14s line %-4d %3d lines' % (name, module, line, nlines))


if __name__ == '__main__':
    main(sys.argv[1:])
