#!/usr/bin/env python
"""The start-up save against the retail `RESTART.DAT` - the S2 channel of
`portable_docs/ORACLE.md`, as a gate step.

The DOS build writes `RESTART.DAT` itself on every start (its `main` ends
`init_game_subsystems -> save_game("RESTART.DAT") -> shutdown -> menu`), the file
is deterministic, and the shipped copy is the reference: sha256
C1842734A038874855CDFC0EF2EBC078A9DB2C1E59B1151743314C71D4089FDD, 22 390 bytes.
`--state-save-startup` is the port's half of exactly that moment, so the two
files must be byte-identical - chunk by chunk, GOLB ... FLEE ... stamp.

    py tools\\oracle\\save_oracle.py [--exe PATH] [--data DIR] [--reference FILE]

Exit codes: 0 identical (or nothing to compare with), 1 differ, 2 the run
itself failed.  The reference defaults to `..\\sc3_game\\RESTART.DAT`; when it is
missing the sha256 is compared with the known one instead, and when the game
data is missing the step is skipped (a machine without the game still builds).

The comparison is `tools/oracle/compare_save.py` itself, so a difference is
named the same way a human would read it: which chunk, at which offset.
"""
import hashlib
import os
import struct
import subprocess
import sys
import tempfile

KNOWN_SHA256 = "c1842734a038874855cdfc0ef2ebc078a9db2c1e59b1151743314c71d4089fdd"
KNOWN_SIZE = 22390

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))          # src_portable


def find_exe(argv):
    for i, a in enumerate(argv):
        if a == "--exe" and i + 1 < len(argv):
            return argv[i + 1]
    for cfg in ("Release", "Debug"):
        p = os.path.join(ROOT, "build", "win32", "bin", cfg, "sc3_portable.exe")
        if os.path.isfile(p):
            return p
    return None


def find_data(argv):
    for i, a in enumerate(argv):
        if a == "--data" and i + 1 < len(argv):
            return argv[i + 1]
    p = os.path.join(os.path.dirname(ROOT), "sc3_game")
    return p if os.path.isdir(p) else None


def find_reference(argv, data):
    for i, a in enumerate(argv):
        if a == "--reference" and i + 1 < len(argv):
            return argv[i + 1]
    if data:
        p = os.path.join(data, "RESTART.DAT")
        if os.path.isfile(p):
            return p
    return None


def first_diff(a, b):
    for i in range(min(len(a), len(b))):
        if a[i] != b[i]:
            return i
    if len(a) != len(b):
        return min(len(a), len(b))
    return -1


def main(argv):
    exe = find_exe(argv)
    data = find_data(argv)
    if exe is None or data is None:
        print("save oracle: skipped (no %s)" % ("exe" if exe is None else "game data"))
        return 0
    ref = find_reference(argv, data)
    out = os.path.join(tempfile.gettempdir(), "sc3-startup-save.sav")
    cmd = [exe, "--backend", "null", "--play", "--menu-choice", "1",
           "--state-save", out, "--state-save-startup", "--frames", "1",
           "--data", data]
    print("save oracle: %s" % " ".join(cmd))
    try:
        r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=300)
    except (OSError, subprocess.SubprocessError) as e:
        print("save oracle: the run failed: %s" % e)
        return 2
    if r.returncode != 0 or not os.path.isfile(out):
        print("save oracle: exit %d, no save written" % r.returncode)
        print(r.stdout[-2000:])
        return 2
    got = open(out, "rb").read()
    digest = hashlib.sha256(got).hexdigest()
    print("save oracle: the port wrote %d bytes, sha256 %s" % (len(got), digest))
    if ref is not None:
        want = open(ref, "rb").read()
        print("save oracle: reference %s, %d bytes, sha256 %s"
              % (ref, len(want), hashlib.sha256(want).hexdigest()))
    else:
        print("save oracle: no reference file; comparing with the known hash")
        if digest == KNOWN_SHA256 and len(got) == KNOWN_SIZE:
            print("save oracle: the start-up save matches the retail RESTART.DAT")
            return 0
        print("save oracle: the start-up save DIFFERS (known %s, %d bytes)"
              % (KNOWN_SHA256, KNOWN_SIZE))
        return 1
    if got == want:
        print("save oracle: the start-up save matches the retail RESTART.DAT byte for byte")
        return 0
    # the chunk-by-chunk walk, so the failure names its chunk
    walk = os.path.join(HERE, "compare_save.py")
    try:
        subprocess.run([sys.executable, walk, ref, out], timeout=120)
    except (OSError, subprocess.SubprocessError):
        pass
    d = first_diff(got, want)
    print("save oracle: DIFFERS at +0x%X (%d vs %d bytes)" % (d, len(got), len(want)))
    return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
