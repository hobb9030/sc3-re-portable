"""Generate the port's weapons module from ../src.

The weapons module of HyperMelee is 70 files of `../src` (w4*.c, w5*.c, the
chmmr*/projimp* helpers and their wip drafts).  Its bodies are plain C over the
battle's object model, so the port translates them mechanically:

  * `struct mobj` -> `struct melee_obj`, `struct mship` -> `struct melee_ship`,
    `struct mvec` -> `struct melee_vec`, `struct hitpt` -> `melee_hitpt`,
    `struct laser`/`struct missile` -> `struct melee_laser`/`melee_missile`,
    `struct ai`/`struct aitgt` -> `struct melee_aitgt`, `struct sprite_set` ->
    `struct melee_sprset`, `struct player_input` -> `struct melee_player_input`;
  * every global the file declared becomes a macro over the image's own bytes
    (`MB`/`MW`/`MD`) or over the port's own array (`melee_ship_defs`, ...);
  * the function bodies themselves are kept verbatim (modulo the renames), and
    the prototypes go into `game_melee_w_api.h`.

Nothing else is changed: a difference from `../src` is a bug of this script, not
a porting decision.
"""
import os
import re

# Two directories, set on the command line:
#   py genweapons.py <the reconstruction's src/> <this repository's src/game/>
# The defaults are the development tree's layout, where the reconstruction sits
# one level above the port.
_here = os.path.dirname(os.path.abspath(__file__))
_repo = os.path.dirname(os.path.dirname(_here))          # the port's root
ROOT = os.path.join(os.path.dirname(_repo), "src")       # ../src: the reconstruction
OUT = os.path.join(_repo, "src", "game")
if len(__import__("sys").argv) > 2:
    ROOT, OUT = __import__("sys").argv[1], __import__("sys").argv[2]

RENAME = [
    (r"\bstruct mobj\b", "struct melee_obj"),
    (r"\bstruct mship\b", "struct melee_ship"),
    (r"\bstruct mvec\b", "struct melee_vec"),
    (r"\bstruct hitpt\b", "melee_hitpt"),
    (r"\bstruct laser\b", "struct melee_laser"),
    (r"\bstruct missile\b", "struct melee_missile"),
    (r"\bstruct aitgt\b", "struct melee_aitgt"),
    (r"\bstruct ai\b", "struct melee_ai"),
    (r"\bstruct sprite_set\b", "struct melee_sprset"),
    (r"\bstruct player_input\b", "struct melee_player_input"),
    (r"\bstruct offs\b", "struct melee_offs"),
    (r"\bstruct kbits\b", "struct melee_kbits"),
    (r"->f4c\b", "->set"),
    (r"->f4b\b", "->cls"),
    (r"->pad21\b", "->f21"),
]

# named globals of the image: name -> (address, kind)
IMAGE_GLOBALS = {
    "melee_state": (0x0C120A, "u16"),
    "melee_abort": (0x0C1204, "s8"),
    "melee_device": (0x0C1284, "short[]"),
    "melee_player": (0x0C1288, "short[][0x1C]"),
    "melee_names": (0x0C162C, "short[][25]"),
    "melee_score": (0x0C1694, "u16[]"),
    "melee_classes": (0x0C16B6, "class[]"),
    "link_kind": (0x0C2874, "s8"),
    "link_active": (0x0C2876, "short"),
    "net_pending": (0x0C2D54, "s8"),
    "explosion_sprites": (0x0C2DA8, "u8[]"),
    "tractor_offsets": (0x0C2E66, "short[]"),
    "player_input": (0x0C2824, "input[]"),
    "melee_rosters": (0x0E5E50, "roster"),
    "melee_ships": (0x0F95B0, "ship[]"),
    "melee_ship_defs": (0x0C1218, "defs"),
    "star_x": (0x0FA018, "short[]"),
    "star_y": (0x0F9FA0, "short[]"),
}

# the port's own objects, by name
PORT_GLOBALS = {
    "melee_ship_defs": "melee_ship_defs",
    "melee_ships": "melee_ships",
    "melee_rosters": "melee_rosters",
    "melee_classes": "melee_classes",
    "player_input": "melee_player_inputs",
    "dat_0c1994": "melee_sets",
    "dat_0e6070": "melee_pixel_scratch",
    "star_sprite": "melee_star_sprite",
    "star_x": "melee_star_x",
    "star_y": "melee_star_y",
}

TYPES = {
    # declared type (normalised) -> formatter taking the address expression
    "char[]": lambda a: "((char *)%s)" % a,
    "char": lambda a: "(*(signed char *)%s)" % a,
    "signed char": lambda a: "(*(signed char *)%s)" % a,
    "unsigned char": lambda a: "(*(unsigned char *)%s)" % a,
    "unsigned char[]": lambda a: "((unsigned char *)%s)" % a,
    "short": lambda a: "(*(short *)%s)" % a,
    "unsigned short": lambda a: "(*(unsigned short *)%s)" % a,
    "short[]": lambda a: "((short *)%s)" % a,
    "unsigned short[]": lambda a: "((unsigned short *)%s)" % a,
    "int": lambda a: "(*(int *)%s)" % a,
    "unsigned": lambda a: "(*(unsigned *)%s)" % a,
    "int[]": lambda a: "((int *)%s)" % a,
    "mobj*": lambda a: "(*(struct melee_obj **)%s)" % a,
    "func": lambda a: a,   # a function prototype, dropped
}

STRUCT_TYPES = {
    "struct offs": ("struct melee_offs", None),
    "struct srect": ("struct srect", None),
    "struct player_input": ("struct melee_player_input", None),
}


def addr_of(text):
    m = re.search(r"0x([0-9A-Fa-f]{5,6})-0x([0-9A-Fa-f]{5,6})", text[:1500])
    return (int(m.group(1), 16), int(m.group(2), 16)) if m else (None, None)


FUNC_START = re.compile(
    r"^(?:unsigned char|unsigned short|signed char|char|void|short|int|unsigned|"
    r"struct melee_obj \*|struct melee_ship \*|struct surface \*|melee_hitpt)\s*\**\s*\w+\s*\(",
)


def is_func_start(line):
    if not line or line[0] in " \t}":
        return False
    if ";" in line:
        return False
    if not line.endswith(")") and not line.endswith("("):
        return False
    return bool(re.match(
        r"^(?:unsigned char|unsigned short|signed char|char|void|short|int|unsigned|"
        r"struct mobj \*|struct mship \*|struct surface \*|struct hitpt|struct offs \*|"
        r"struct sprite \*)\s*\**\s*\w+\s*\(", line))


def parse_decl(lines):
    """`extern` declarations of a preamble -> [(name, type)] and function prototypes."""
    out = []
    for line in lines:
        s = line.strip()
        if not s.startswith("extern "):
            continue
        s = s[len("extern "):].rstrip(";")
        # drop trailing comments
        s = re.sub(r"/\*.*?\*/", "", s).strip()
        m = re.match(r"(.*?)(\b[A-Za-z_]\w*)\s*(\[[^\]]*\])?\s*$", s)
        if not m:
            continue
        base = s
        # split a comma list: "char a[], b[]"
        parts = [p.strip() for p in base.split(",")]
        first = parts[0]
        mm = re.match(r"(.*?)\b([A-Za-z_]\w*)", first)
        if not mm:
            continue
        tdecl = mm.group(1).strip()
        out.append((mm.group(2), tdecl, "[" in first))
        for extra in parts[1:]:
            em = re.match(r"\**\s*([A-Za-z_]\w*)\s*(\[[^\]]*\])?", extra)
            if em:
                out.append((em.group(1), tdecl, em.group(2) is not None))
    return out


def type_form(tdecl, is_array):
    t = re.sub(r"\s+", " ", tdecl).strip()
    if t.startswith("struct mobj"):
        return "mobj*"
    if t.startswith("struct "):
        return None
    if is_array or t.endswith("[]"):
        t = t.replace("[]", "").strip() + "[]"
    if t in ("char", "signed char"):
        return "char" if not t.endswith("[]") else "char[]"
    if t == "unsigned char":
        return "unsigned char[]" if is_array else "unsigned char"
    if t == "short":
        return "short[]" if is_array else "short"
    if t == "unsigned short":
        return "unsigned short[]" if is_array else "unsigned short"
    if t == "int":
        return "int[]" if is_array else "int"
    if t == "unsigned":
        return "unsigned"
    return None


def main():
    all_files = []
    for base, pre in ((ROOT, ""), (os.path.join(ROOT, "wip"), "wip/")):
        for name in sorted(os.listdir(base)):
            if not name.endswith(".c"):
                continue
            text = open(os.path.join(base, name), encoding="utf-8", errors="replace").read()
            all_files.append((pre + name, text))

    def defs_of(text):
        """[(name, addr, body_text)] of one file; addr from a sub_XXXXXX name."""
        out = []
        lines = text.split("\n")
        i = 0
        if lines and lines[0].startswith("/*"):
            while i < len(lines) and "*/" not in lines[i]:
                i += 1
            i += 1
        while i < len(lines):
            line = lines[i]
            if is_func_start(line):
                fn = [line]
                i += 1
                while i < len(lines):
                    fn.append(lines[i])
                    if lines[i] == "}":
                        i += 1
                        break
                    i += 1
                name = re.search(r"\b([A-Za-z_]\w*)\s*\(", line).group(1)
                m = re.match(r"sub_([0-9a-fA-F]{6})$", name)
                addr = int(m.group(1), 16) if m else None
                out.append((name, addr, "\n".join(fn)))
                continue
            i += 1
        return out

    # 1. the module's files: those that define a sub_XXXX function in its range,
    #    or whose header says the file lives there (a file with one named
    #    function only, like projimp4.c's projectile_impact)
    module_files = []
    for fname, text in all_files:
        hit = False
        for name, addr, body in defs_of(text):
            if addr is not None and 0x49AF0 <= addr <= 0x55D7F:
                hit = True
                break
        if not hit:
            a, b = addr_of(text)
            hit = a is not None and 0x49AF0 <= a <= 0x55D7F
        if hit:
            module_files.append((fname, text))
    module_names = set(f for f, t in module_files)
    print("module files:", len(module_names))

    # 2. every function those files define is the module's; src/ wins over wip/
    funcs = {}
    for fname, text in module_files:
        for name, addr, body in defs_of(text):
            if name not in funcs:
                funcs[name] = (fname, body, addr)
            elif fname.startswith("wip/") and not funcs[name][0].startswith("wip/"):
                continue
            elif not fname.startswith("wip/") and funcs[name][0].startswith("wip/"):
                funcs[name] = (fname, body, addr)

    out_funcs = []
    for name, (fname, text, a) in funcs.items():
        out_funcs.append((name, fname, a if a is not None else 0x100000, text))
    out_funcs.sort(key=lambda r: (r[2], r[0]))

    print("module functions:", len(out_funcs))
    by_file = {}
    for name, fname, a, line in out_funcs:
        by_file.setdefault(fname, []).append(name)
    for fname in sorted(by_file):
        print("  %-18s %d" % (fname, len(by_file[fname])))
    return out_funcs


def externs_of(text):
    """[(name, tdecl, is_array)] of the `extern` lines of a file's preamble."""
    out = []
    for line in text.split("\n"):
        s = line.strip()
        if not s.startswith("extern "):
            continue
        s = re.sub(r"/\*.*?\*/", "", s[len("extern "):]).strip().rstrip(";").strip()
        tdecl = ""
        for k, part in enumerate([p.strip() for p in s.split(",")]):
            m = re.match(r"^(?:(.*?)\b)?([A-Za-z_]\w*)\s*(\[[^\]]*\])?\s*$", part)
            if not m:
                continue
            if k == 0:
                tdecl = (m.group(1) or "").strip()
            out.append((m.group(2), tdecl, m.group(3) is not None))
    return out


def macro_for(name, tdecl, is_array):
    """The port's expression for one global, or None when it cannot be made."""
    at = "MELEE_AT(0x%06X)" % int(name[4:], 16) if re.match(r"dat_[0-9a-f]{6}$", name) else None
    if name in PORT_GLOBALS:
        return PORT_GLOBALS[name]
    if at is None and name in IMAGE_GLOBALS:
        va, kind = IMAGE_GLOBALS[name]
        at = "MELEE_AT(0x%06X)" % va
        if kind == "s8":
            return "(*(signed char *)%s)" % at
        if kind == "u16":
            return "(*(unsigned short *)%s)" % at
        if kind == "short":
            return "(*(short *)%s)" % at
        if kind in ("short[]", "short[][0x1C]", "short[][25]"):
            return "((short *)%s)" % at
        if kind == "u16[]":
            return "((unsigned short *)%s)" % at
        if kind == "u8[]":
            return "((unsigned char *)%s)" % at
        if kind == "input[]":
            return "((struct melee_player_input *)%s)" % at
        if kind == "class[]":
            return "((struct melee_ship_class *)%s)" % at
        return None
    if at is None:
        return None
    t = re.sub(r"\s+", " ", tdecl).strip()
    if t.startswith("struct mobj *"):
        return "(*(struct melee_obj **)%s)" % at
    if t.startswith("struct "):
        # a struct the battle has: offs, srect, sprite, ...
        t2 = re.sub(r"\bstruct (\w+)",
                    lambda m: "struct " + {"offs": "melee_offs"}.get(m.group(1), m.group(1)), t)
        return "((%s *)%s)" % (t2.strip(), at)
    if t.startswith("char *"):
        return "(*(char **)%s)" % at
    if is_array or t.endswith("[]"):
        base = t.replace("[]", "").strip()
        if base in ("char", "signed char"):
            return "((char *)%s)" % at
        if base in ("short", "unsigned short", "int", "unsigned"):
            return "((%s *)%s)" % (base, at)
        if base == "unsigned char":
            return "((unsigned char *)%s)" % at
        if base.startswith("struct "):
            return "((%s *)%s)" % (base, at)
        return None
    if t in ("char", "signed char"):
        return "(*(signed char *)%s)" % at
    if t == "unsigned char":
        return "(*(unsigned char *)%s)" % at
    if t == "short":
        return "(*(short *)%s)" % at
    if t == "unsigned short":
        return "(*(unsigned short *)%s)" % at
    if t == "int":
        return "(*(int *)%s)" % at
    if t == "unsigned":
        return "(*(unsigned *)%s)" % at
    return None


def emit(out_funcs):
    # the globals each original file declared
    file_externs = {}
    for name, fname, a, line in out_funcs:
        if fname in file_externs:
            continue
        base = ROOT if not fname.startswith("wip/") else os.path.join(ROOT, "wip")
        text = open(os.path.join(base, os.path.basename(fname)),
                    encoding="utf-8", errors="replace").read()
        file_externs[fname] = externs_of(text)

    problems = []
    macros = {}
    for fname, decls in file_externs.items():
        for gname, tdecl, is_array in decls:
            if gname in macros:
                continue
            expr = macro_for(gname, tdecl, is_array)
            if expr is None:
                problems.append("%s: %s %s" % (fname, tdecl, gname))
                continue
            macros[gname] = expr

    with open(os.path.join(OUT, "game_melee_w_globals.h"), "w", encoding="utf-8", newline="\n") as f:
        f.write("/* The names the weapons module's bodies use, bound to the port's data.\n"
                " *\n"
                " * Generated by build/scratch/genweapons.py from the `extern` lines of the\n"
                " * original files: a `dat_0XXXXXX` is that address of the image, read and\n"
                " * written in place (`MB`/`MW`/`MD`), and the named globals are either the\n"
                " * image's own (`melee_state`, `melee_score`, `player_input`, ...) or the\n"
                " * port's arrays (`melee_ship_defs`, `melee_ships`, ...).  Nothing here is a\n"
                " * copy: a battle writes the game's own variable.\n"
                " */\n"
                "#ifndef SC3_GAME_MELEE_W_GLOBALS_H\n#define SC3_GAME_MELEE_W_GLOBALS_H\n\n")
        for gname in sorted(macros):
            f.write("#define %-22s %s\n" % (gname, macros[gname]))
        f.write("\n#endif /* SC3_GAME_MELEE_W_GLOBALS_H */\n")

    # --- the prototypes ------------------------------------------------------
    protos = []
    for name, fname, a, body in out_funcs:
        sig = body.split("\n")[0]
        protos.append("/* %s */\n%s;" % (fname, renamed(sig).rstrip()))
    with open(os.path.join(OUT, "game_melee_w_api.h"), "w", encoding="utf-8", newline="\n") as f:
        f.write("/* The weapons module's entry points - see game_melee_w*.c.\n"
                " *\n"
                " * Generated by build/scratch/genweapons.py: one line per function, in the\n"
                " * order of the original's addresses, so the header reads like the image's\n"
                " * own layout.  The pointer of each class's behaviour comes from\n"
                " * `melee_class_ops` (game_melee_classes.c), which names these functions.\n"
                " */\n"
                "#ifndef SC3_GAME_MELEE_W_API_H\n#define SC3_GAME_MELEE_W_API_H\n\n"
                "#include \"game_melee_battle.h\"\n\n")
        for p in protos:
            f.write(p + "\n\n")
        f.write("#endif /* SC3_GAME_MELEE_W_API_H */\n")

    # --- the bodies, by address band ----------------------------------------
    bands = {}
    for name, fname, a, line in out_funcs:
        band = (a >> 12) if a < 0x100000 else 0
        bands.setdefault(band, []).append((name, fname, a, line))
    written = []
    for band in sorted(bands):
        rows = bands[band]
        lo = min(r[2] for r in rows)
        hi = max(r[2] for r in rows)
        srcfiles = sorted(set(r[1] for r in rows))
        path = os.path.join(OUT, "game_melee_w_%03x.c" % band)
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write("/* The weapons module, 0x%05X-0x%05X: a mechanical translation of %s\n"
                    " * of ../src (whose bodies are the reconstruction's).  See\n"
                    " * game_melee_w_globals.h for the globals and game_melee_w_api.h for the\n"
                    " * prototypes; the port renamed the types and left the arithmetic alone.\n"
                    " */\n" % (lo, hi, ", ".join("`%s`" % s for s in srcfiles)))
            f.write("#include \"game_melee_w_api.h\"\n#include \"game_melee_w_globals.h\"\n\n")
            f.write(
                "/* The bodies below are translations of the reconstruction's own C, which\n"
                " * the original's compiler accepted as written: a whole number stored into a\n"
                " * byte, a signed value compared with an unsigned one, one pointer type where\n"
                " * another is expected.  The port keeps the arithmetic of the original and\n"
                " * leaves the types alone, so the warnings MSVC raises about exactly those\n"
                " * idioms are silenced here - in these files and nowhere else. */\n"
                "#if defined(_MSC_VER)\n"
                "#pragma warning(disable: 4018 4047 4100 4101 4113 4133 4244 4245 4701 4706)\n"
                "#endif\n\n")
            for name, fname, a, body in sorted(rows, key=lambda r: r[2]):
                if not body.endswith("\n"):
                    body += "\n"
                f.write(renamed(body))
                f.write("\n")
        written.append(os.path.basename(path))

    print()
    print("generated:", ", ".join(written))
    print()
    print("globals it could not bind (%d):" % len(problems))
    for p in sorted(set(problems)):
        print("  " + p)


def renamed(text):
    out = text
    for pat, rep in RENAME:
        out = re.sub(pat, rep, out)
    return out


if __name__ == "__main__":
    emit(main())

