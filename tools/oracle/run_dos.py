"""Run the instrumented DOS build under DOSBox-X and bring the trace back.

    py tools/oracle/run_dos.py [--frames N] [--exe PATH] [--timeout S]

It sets up `build/scratch/oracle_dos/run/` as the game's directory (a *copy* of
what the game needs out of `sc3_game` - the retail directory itself is never
written to, which matters because the game saves LEGEND.INI when it exits),
mounts the CD data as D:, runs

    SC3.EXE ORACLE <frames> ORACLE.TR

and reads `ORACLE.TR` back.  The DOS build's clock is frame-driven in oracle mode
(see prepare_dos.py), so the run does not depend on how fast DOSBox emulates -
`cycles=fixed` is set anyway, so two runs are the same run.

Prints the trace's first lines and where it is.
"""

from __future__ import annotations

import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
PORT = os.path.dirname(os.path.dirname(HERE))
REPO = os.path.dirname(PORT)
GAME_SRC = os.path.join(REPO, 'sc3_game')
DATA_SRC = os.path.join(REPO, 'sc3_data')
DOSBOX = os.environ.get('DOSBOX') or os.path.join(REPO, 'DOSBox-X', 'dosbox-x.exe')
ORACLE_DIR = os.path.join(PORT, 'build', 'scratch', 'oracle_dos')
RUN_DIR = os.path.join(ORACLE_DIR, 'run')
IMAGE = os.path.join(ORACLE_DIR, 'image', 'SC3ORC.EXE')

# The game's own directory needs its small files; the CD (D:) carries the art.
GAME_FILES = ['RESTART.DAT', 'SC3STR.DAT', 'LEGEND.INI', 'GM.XMI', 'DIG.INI',
              'ADLIB.MDI', 'ADLIBG.MDI', 'ADRV688.DIG', 'ESFM.MDI', 'MT32.MDI',
              'AUTORUN.LOC', 'ENGLISH.LRM']

CONFIG = '''[sdl]
fullscreen=false
windowresolution=640x480
[dosbox]
memsize=16
startbanner=false
[cpu]
core=normal
cycles=fixed 20000
[autoexec]
mount c "{run}"
mount d "{data}" -t cdrom
c:
SC3.EXE ORACLE {frames} ORACLE.TR
exit
'''


def prepare(frames):
    if not os.path.exists(IMAGE):
        sys.exit('run_dos: %s is missing - run `py tools/oracle/patch_image.py`'
                 % IMAGE)
    os.makedirs(RUN_DIR, exist_ok=True)
    copied = 0
    for name in GAME_FILES:
        src = os.path.join(GAME_SRC, name)
        if os.path.exists(src):
            shutil.copy2(src, os.path.join(RUN_DIR, name))
            copied += 1
    for pattern in ('*.FNT', '*.PIC'):
        pass                          # the pictures come from the CD (PICDATA=D:\)
    for name in sorted(os.listdir(GAME_SRC)):
        if name.upper().endswith('.FNT'):
            shutil.copy2(os.path.join(GAME_SRC, name), os.path.join(RUN_DIR, name))
            copied += 1
    # `SAVEDATA=.\\` is resolved against the current directory, and the game's own
    # start-up changes that to the CD (`PICDATA=D:\\`): its saves would land on the
    # read-only CD and fail silently.  This is a *copy* of the shipped LEGEND.INI
    # (sc3_game/ is never touched), so the harness points it at C: instead.
    ini = os.path.join(RUN_DIR, 'LEGEND.INI')
    if os.path.exists(ini):
        text = open(ini, encoding='latin-1').read()
        lines = []
        for line in text.splitlines():
            if line.upper().startswith('SAVEDATA'):
                line = 'SAVEDATA=C:\\'
            lines.append(line)
        if not any(l.upper().startswith('SAVEDATA') for l in lines):
            lines.append('SAVEDATA=C:\\')
        open(ini, 'w', encoding='latin-1', newline='\r\n').write('\r\n'.join(lines) + '\r\n')
        print('run_dos: SAVEDATA -> C:\\ in the copy of LEGEND.INI')
    shutil.copy2(IMAGE, os.path.join(RUN_DIR, 'SC3.EXE'))
    trace = os.path.join(RUN_DIR, 'ORACLE.TR')
    if os.path.exists(trace):
        os.remove(trace)
    conf = os.path.join(RUN_DIR, 'run.conf')
    with open(conf, 'w', encoding='ascii', newline='\r\n') as fh:
        fh.write(CONFIG.format(run=RUN_DIR, data=DATA_SRC, frames=frames))
    print('run_dos: %d file(s) in %s' % (copied + 1, RUN_DIR))
    return conf, trace


def main(argv):
    frames = 300
    timeout = 180
    exe = DOSBOX
    for i, arg in enumerate(argv):
        if arg == '--frames' and i + 1 < len(argv):
            frames = int(argv[i + 1])
        elif arg == '--timeout' and i + 1 < len(argv):
            timeout = int(argv[i + 1])
        elif arg == '--exe' and i + 1 < len(argv):
            exe = argv[i + 1]
    conf, trace = prepare(frames)
    if not os.path.exists(exe):
        sys.exit('run_dos: DOSBox-X not found at %s (set DOSBOX)' % exe)
    started = time.time()
    proc = subprocess.Popen([exe, '-conf', conf, '-nopromptfolder'],
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        proc.wait(timeout=timeout)
    except subprocess.TimeoutExpired:
        proc.kill()
        proc.wait()
        print('run_dos: DOSBox did not exit in %d s (killed)' % timeout)
    print('run_dos: %.1f s' % (time.time() - started))
    if not os.path.exists(trace):
        print('run_dos: NO TRACE (%s)' % trace)
        return 1
    lines = open(trace, encoding='latin-1').read().splitlines()
    print('run_dos: %d line(s) -> %s' % (len(lines), trace))
    for line in lines[:4]:
        print('  ' + line)
    if len(lines) > 4:
        print('  ...')
        for line in lines[-2:]:
            print('  ' + line)
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
