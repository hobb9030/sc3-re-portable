"""Prepare the instrumented DOS build that the differential oracle compares with
the port - see `portable_docs/ORACLE.md`.

    py tools/oracle/prepare_dos.py            # write build/scratch/oracle_dos/src
    py tools/oracle/prepare_dos.py --build    # ... and build SC3.EXE from it

What it does:

1. copies `../src` (the byte-exact reconstruction) to
   `build/scratch/oracle_dos/src` - `../src` itself is never touched;
2. adds `oracle.c`: the trace writer (the port's own format), a *scripted entry*
   that does exactly what the main menu's New Game does
   (`ui_tooltip_free`, `init_game_subsystems`, `read_picture_header(2)`,
   `load_game("RESTART.DAT")`, `sub_010320`, `game_interface_loop`), and a
   frame-driven clock;
3. patches three files, each insertion marked `/* oracle: */`:
   * `gamemain.c` - `main` runs the scripted entry when argv[1] is `ORACLE`;
   * `iface.c`    - one trace line per frame of `game_interface_loop`, and the
     frame budget that ends the run (the original loops until the player quits);
   * `system.c`   - `get_ticks` answers from the oracle's clock, so the game's
     day/time advance 40 ms a frame instead of with DOSBox's real timer.  Without
     it the two traces could not be compared: the DOS loop runs as fast as the
     emulated CPU and the port's headless backend advances 40 ms a poll.

Why a scripted entry rather than keystrokes: `AUTOTYPE` in the installed
DOSBox-X does not fire from `[autoexec]` (tried: text + `-k enter`, three
variants, nothing typed), and a key script would also leave the frame count to
the emulator's speed.  A build that starts the scenario itself has neither
problem, and it is *not* the shipped game - it is the oracle's harness.

The scenario is the adventure, not a battle: it needs no fleet generation, and it
exercises the plot, the colonies, the fleets and the clock in a few hundred
frames.
"""

from __future__ import annotations

import glob
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PORT = os.path.dirname(os.path.dirname(HERE))          # src_portable
REPO = os.path.dirname(PORT)                           # the repository root
SRC = os.path.join(REPO, 'src')
OUT = os.path.join(PORT, 'build', 'scratch', 'oracle_dos')
BUILD_SRC = os.path.join(OUT, 'src')

ORACLE_C = r'''/* The oracle's harness - written by tools/oracle/prepare_dos.py.
 *
 * This file exists only in the instrumented build (build/scratch/oracle_dos): it
 * is not part of the reconstruction and never of the shipped game.  It gives the
 * DOS side of the differential oracle a scripted scenario and a trace in the same
 * format `sc3_portable.exe --trace` writes, so `tools/oracle/compare.py` can walk
 * the two side by side.
 *
 *   SC3.EXE ORACLE [frames] [tracefile]
 *
 * The scenario is the main menu's New Game, verbatim (mmenu.c's `case 1`):
 * init_game_subsystems, read_picture_header(2), load RESTART.DAT, the prologue
 * `sub_010320`, then the interface loop for `frames` frames.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the image's own variables (src/names.csv) */
extern char dat_0a8c94[];               /* a8c94: "RESTART.DAT"                  */
extern char dat_0dbcb4[];               /* dbcb4: the generator's state           */
extern char dat_0e5820[];               /* e5820: world_day                       */
extern char dat_0e5824[];               /* e5824: world_time                      */
extern char dat_0c10a0[];               /* c10a0: colony_count                    */
extern char dat_0aee99[];               /* aee99: interface_mode                  */

void ui_tooltip_free(void);
void init_game_subsystems(void);
int  read_picture_header(int id);
char load_game(char *name);
void sub_010320(void);
void game_interface_loop(void);
void shutdown_game_subsystems(void);

int oracle_frame_limit;                 /* read by game_interface_loop          */
int oracle_clock_on;                    /* read by get_ticks (system.c)         */
int oracle_clock_ms;

static int oracle_frames;
static FILE *oracle_fp;

int oracle_wanted(int argc, char **argv)
{
    if (argc < 2 || argv == 0 || argv[1] == 0)
        return 0;
    return strcmp(argv[1], "ORACLE") == 0;
}

void oracle_run(int argc, char **argv)
{
    int frames = 300;
    char *name = "ORACLE.TR";

    if (argc > 2 && argv[2] != 0)
        frames = atoi(argv[2]);
    if (argc > 3 && argv[3] != 0)
        name = argv[3];
    oracle_frame_limit = frames > 0 ? frames : 300;
    oracle_frames = 0;
    oracle_clock_ms = 0;
    oracle_clock_on = 1;
    oracle_fp = fopen(name, "wb");
    if (oracle_fp != 0)
        fputs("# sc3trace 1\n", oracle_fp);

    ui_tooltip_free();
    init_game_subsystems();
    read_picture_header(2);
    if (load_game(dat_0a8c94)) {
        sub_010320();
        game_interface_loop();
    }
    shutdown_game_subsystems();

    if (oracle_fp != 0) {
        fclose(oracle_fp);
        oracle_fp = 0;
    }
}

/* One line per frame of the interface loop, and "is the run over?". */
int oracle_frame_step(void)
{
    oracle_frames++;
    oracle_clock_ms += 40;
    if (oracle_fp != 0)
        fprintf(oracle_fp, "F %d mode=%d day=%d time=%d rng=%u colonies=%d\n",
                oracle_frames, (int)*(unsigned char *)dat_0aee99,
                *(int *)dat_0e5820, *(int *)dat_0e5824,
                *(unsigned *)dat_0dbcb4, *(int *)dat_0c10a0);
    return oracle_frame_limit > 0 && oracle_frames >= oracle_frame_limit;
}
'''

GAMEMAIN_ANCHOR = '    detect_performance_mode();\n'
GAMEMAIN_INSERT = (
    '    detect_performance_mode();\n'
    '    /* oracle: the scripted entry the differential harness runs */\n'
    '    if (oracle_wanted(argc, argv)) {\n'
    '        oracle_run(argc, argv);\n'
    '        restore_text_mode();\n'
    '        exit_game(0);\n'
    '    }\n'
)
GAMEMAIN_PROTO = (
    'int  oracle_wanted(int argc, char **argv);\n'
    'void oracle_run(int argc, char **argv);\n'
)

IFACE_ANCHOR = '        gui_draw_tooltip(*(struct point *)&e.x);\n        draw_end();\n'
IFACE_INSERT = (
    '        gui_draw_tooltip(*(struct point *)&e.x);\n'
    '        draw_end();\n'
    '        /* oracle: the trace line and the frame budget */\n'
    '        if (oracle_frame_step())\n'
    '            break;\n'
)
IFACE_PROTO = 'int oracle_frame_step(void);\n'

SYSTEM_ANCHOR = 'int get_ticks(void)\n{\n    return timer_ticks;\n}\n'
SYSTEM_INSERT = (
    '/* oracle: the harness drives the clock, 40 ms a frame */\n'
    'extern int oracle_clock_on;\n'
    'extern int oracle_clock_ms;\n'
    '\n'
    'int get_ticks(void)\n'
    '{\n'
    '    if (oracle_clock_on)\n'
    '        return oracle_clock_ms;\n'
    '    return timer_ticks;\n'
    '}\n'
)


def patch(path, anchor, replacement, proto_anchor, proto):
    text = open(path, encoding='latin-1').read()
    if '/* oracle:' in text:
        raise SystemExit('%s: already patched' % path)
    if anchor not in text:
        raise SystemExit('%s: anchor not found' % path)
    text = text.replace(anchor, replacement, 1)
    if proto_anchor and proto_anchor in text:
        text = text.replace(proto_anchor, proto_anchor + proto, 1)
    else:
        text = proto + text
    open(path, 'w', encoding='latin-1', newline='').write(text)
    print('patched %s' % os.path.basename(path))


def main(argv):
    if not os.path.isdir(SRC):
        sys.exit('prepare_dos: %s not found' % SRC)
    if os.path.isdir(BUILD_SRC):
        shutil.rmtree(BUILD_SRC)
    os.makedirs(BUILD_SRC)
    files = sorted(glob.glob(os.path.join(SRC, '*.c')) + glob.glob(os.path.join(SRC, '*.h')))
    for path in files:
        shutil.copy2(path, os.path.join(BUILD_SRC, os.path.basename(path)))
    print('copied %d file(s) to %s' % (len(files), BUILD_SRC))

    with open(os.path.join(BUILD_SRC, 'oracle.c'), 'w', encoding='latin-1', newline='') as fh:
        fh.write(ORACLE_C)

    patch(os.path.join(BUILD_SRC, 'gamemain.c'), GAMEMAIN_ANCHOR, GAMEMAIN_INSERT,
          'void exit_game(int code);\n', GAMEMAIN_PROTO)
    patch(os.path.join(BUILD_SRC, 'iface.c'), IFACE_ANCHOR, IFACE_INSERT,
          'int get_ticks(void);\n', IFACE_PROTO)
    patch(os.path.join(BUILD_SRC, 'system.c'), SYSTEM_ANCHOR, SYSTEM_INSERT, '', '')

    if '--build' not in argv:
        print('now:  py Tools/rebuild/build.py   (with SRC=%s)' % BUILD_SRC)
        return 0

    tools = os.path.join(REPO, 'Tools', 'rebuild')
    sys.path.insert(0, tools)
    import build as B                                    # noqa: E402

    out_dir = os.path.join(OUT, 'image')
    if os.path.isdir(out_dir):
        shutil.rmtree(out_dir)
    os.makedirs(out_dir)
    B.SRC = BUILD_SRC
    B.BUILD = out_dir
    argv_backup = list(sys.argv)
    sys.argv = ['build.py'] + [a for a in argv if a == '-v']
    try:
        B.main()
    finally:
        sys.argv = argv_backup
    exe = os.path.join(out_dir, 'SC3.EXE')
    print('instrumented image: %s (%s)'
          % (exe, 'present' if os.path.exists(exe) else 'MISSING'))
    return 0 if os.path.exists(exe) else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
