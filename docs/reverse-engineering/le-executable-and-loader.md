# The LE executable and its loader: layout, tables, fixups and the string pool

This document consolidates the byte-level work on the executable format of Star Control 3: the four nested layers of `SC3.EXE` (DOS/4GW launcher → `BWP` overlay → nested MZ → Watcom LE image), the LE header tables, the VA ↔ file mapping rules that were proven against the relocations, the fixup records without which nothing in the image is readable as an address space, the text pool inside LE object 2, the loader-side text limits and why in-place edits of that pool are fragile, and finally the recipe for loading the whole thing into Ghidra — a recipe that the external `retrokit` project now automates. It is about **the format and the method** only: no game assets, no built executables and no patched binaries are published in this repository, and every offset below refers to a copy of the English `SC3.EXE` that the reader supplies. Markers: **[V]** — verified (by a script, a disassembly or a hash), **[G]** — a guess; a number derived by arithmetic from a verified rule is marked **[V]** as well, with the arithmetic shown.

## 1. The argument

1. `SC3.EXE` is **not** an MZ program with a trailing overlay in any useful sense: the first `0xF474` bytes are a DOS/4GW Professional launcher, and the playable 32-bit game is a complete Watcom **LE** (Linear Executable) image embedded inside the launcher's own resource wrapper. Everything that matters — code, data, strings — lives in the LE image. **[V]**
2. The LE image is **bound to the nested MZ header at `0x352A4`**, not to the start of the file and not to the LE header. This single fact is the difference between a working map and a plausible-looking wrong one. **[V]**
3. The image has exactly **two objects**: object 1 is code (`0x81935` B at VA `0x10000`, 130 pages), object 2 is data (`0x7DAB0` B at VA `0xA0000`, 64 file-backed pages) whose **virtual** tail is uninitialized data (BSS) up to VA `0x11DAB0`. The text pool sits at the very **start** of object 2. **[V]**
4. Nothing in the image can be read as an address space before the **19 225 fixup records** are applied: a reference to a string or a data table is a *relocated object-relative operand*, not a file offset and not a VA. Reading the tables first and relocating later produces noise. **[V]**
5. The text pool is reached in **two different ways** — through relocated operands in code, and through pointer dwords stored inside object 2 that code loads and dereferences — so there is no single table of file offsets that could be rewritten. A whole-file scan for little-endian dwords that land on a NUL-boundary string start yields only **19** sites with **18** unique targets, and the sampled ones were re-classified as instruction false positives. **[V]**
6. The famous `ERROR: No space for text %d + %d >= %d` string is **alive** and belongs to the *text database* path (`load_text_db`, `text_get`), where the limit is a **runtime heap limit** (`DAT_000e0564 = 0xC00`), not the size of any file region. **[V]**
7. The conclusions of the earlier analysis stages that contradict points 2–6 are all exactly one constant — `0x352A4` — away from the correct values, because the page data was being read from `0x2BA00` instead of `0x60CA4`. They are kept below as the record of that error, because recognising the signature of the mistake is the fastest way to avoid repeating it. **[V]**
8. Consequently, work on the texts is bounded by the **LE object model** — relocations, inline fixed-length copies, the object's virtual size — not by free space in the file. That is the loader-side reason why in-place editing of the pool is fragile (§6). **[V]**

## 2. Layout of `SC3.EXE`: four nested layers

| Layer | File range | Size | What it is |
|-------|------------|------|------------|
| DOS MZ launcher | `0x0`–`0xF474` | 62 580 B | DOS/4GW Professional launcher; `INT 21h` at 51 sites **[V]** |
| `BWP` wrapper | `@0xF474` | header from `0xF474` | `BWP\0` magic, `VMM.EXP` blob at `0xF4E4` (i.e. `BWP+0x70`) **[V]** |
| Nested MZ | `@0x352A4` | stub + header | `e_lfanew = 0x2998`, so the LE header is at `0x352A4 + 0x2998 = 0x37C3C` **[V]** |
| Watcom LE image | `@0x37C3C` (header), pages `@0x60CA4` | pages `0xC1929` | the real game: 194 pages of `0x1000`, the last one `0x929` **[V]** |

Identification and sanity data **[V]**:

- size `1 189 325` B = `0x1225CD`, which is exactly where object 2's last page ends (§2.3);
- MD5 of the English executable: `33C3EED1C80033C75EDEBF759366A7C2`;
- entropy of the layers, as a quick "did I find the right thing" signal: MZ image `[0x0..0xF474)` 6.880, first 64 KB of the `BWP` overlay 6.771, `[0xE0000..0xE2E68)` 6.067, the string pool `[0xE2E68..0xEE894)` 4.939, `[0xEE894..0xFE894)` 4.205;
- the string `SC3.EXE` does **not** occur in the file (0 hits), i.e. the launcher does not re-open the EXE by name — the image is already inside it.

### 2.1. The `BWP` wrapper

The overlay starts with the documented 4-byte magic and a small header; the first dwords are `+0x0 0x00505742` (`"BWP\0"`), `+0x4 0x76`, `+0x8 0x10000`, `+0xC 0x900180`, `+0x10 0x9878D0`, `+0x14 0x8088B3`, `+0x18 0x08183FFF`, `+0x1C 0x1E0C4`, `+0x20 0xEC50`, `+0x24 0x98`, `+0x30 0x3010`, `+0x34 0x7`, `+0x38 0x80009F`, `+0x3C 0x9200`, and `"VMM.EXP"` at `+0x70`. **[V]**

- No known archiver or extender signature matched at or near the overlay start, so `BWP` is not a container format with an off-the-shelf reader; the only named blob found in the first 8 KB is `VMM.EXP`. **[V]**
- The meaning of the remaining header fields is **not** decoded: they are neither sizes nor offsets of anything the analysis needed, and the nested MZ is found by scanning, not by following a field. **[G]**
- Consequence for the method: the LE header must be located structurally (`'LE'` at the offset that an MZ `e_lfanew` points to), never by "first occurrence of `LE`" — see §7, step 2.

### 2.2. The nested MZ and the LE header

`'MZ'` occurs about 7 times and `'LE'` about 30 times in the file; almost all of them are instruction encodings (`MZu`, `LEu\x07\xC7F\xB0…`) and text (`LETESWAP`, `LEIO`, `LEHAND`) rather than headers. The genuine pair is `MZ @ 0x352A4` / `LE @ 0x37C3C`. **[V]**

Raw LE header (first 48 bytes at `0x37C3C`) **[V]**:

```
4C 45 00 00 00 00 00 00 02 00 01 00 00 00 00 00
00 02 00 00 C2 00 00 00 01 00 00 00 8C 6A 05 00
02 00 00 00 B0 DA 07 00 00 10 00 00 29 09 00 00
```

which reads as: `LE`, byte order 0, word order 0, format level 0, cpu `2` (i386), os `1` (DOS), version 0, flags `0x200`, `num_pages = 0xC2` (194), `eip_obj = 1`, `eip = 0x56A8C`, `esp_obj = 2`, `esp = 0x7DAB0`, `page_size = 0x1000`, `last_page_bytes = 0x929`.

Two cross-checks that fall straight out of the header **[V]**:

- **entry point.** `eip` is object-relative, so entry VA = `0x10000 + 0x56A8C = 0x66A8C`, and by the file rule of §2.3 entry sits at file `0x60CA4 + 0x56A8C = 0xB7730`. The Watcom runtime banner `WATCOM C/C++32 Run-Time …` is at file `0xB7732`, i.e. two bytes past the entry — the RTL string that the entry code walks past.
- **stack.** `ss_obj = 2` with `esp = 0x7DAB0` gives linear `0xA0000 + 0x7DAB0 = 0x11DAB0`, the exact top of object 2's virtual space. The stack therefore grows down into object 2's BSS, which is also why `esp` equals object 2's `vsize` to the byte.

### 2.3. Pages, objects and the VA ↔ file rules

Page data begins at **file `0x60CA4`** = `0x352A4 + 0x2BA00`, i.e. the header's page-data value `0x2BA00` is counted **from the nested MZ**, not from the LE header. **[V]**

| Object | VA base | `vsize` | File-backed pages | File range | VA range (file-backed) |
|--------|---------|---------|-------------------|------------|------------------------|
| 1 — code | `0x10000` | `0x81935` | 130 (`page_idx = 1`) | `0x60CA4`–`0xE2CA3` | `0x10000`–`0x91FFF` |
| 2 — data | `0xA0000` | `0x7DAB0` | 64, last one `0x929` (`page_idx = 131`) | `0xE2CA4`–`0x1225CD` | `0xA0000`–`0xDFFFF` file-backed (last page valid to `0xDF929`), virtual to `0x11DAB0` |
| — BSS of object 2 | — | — | — | — | `0xE0000`–`0x11DAB0` |

Arithmetic that confirms the whole chain **[V]**:

- object 1 occupies its 130 pages *in full* in the file (`0x82000` B), even though `vsize = 0x81935` leaves `0x6CB` unused bytes in its last page — the "short last page" rule applies only to the last page of the image;
- `0x60CA4 + 0x82000 = 0xE2CA4` — object 2 starts exactly there;
- `0xE2CA4 + 63×0x1000 + 0x929 = 0x1225CD` = EOF, so object 2 runs to the end of the file with its last page truncated;
- total page bytes: 194 pages = `0xC2000`, minus `0x1000 − 0x929 = 0x6D7` = `0xC1929`, and `0x60CA4 + 0xC1929 = 0x1225CD` again;
- object 2's file pages cover only `0x40000` of its `0x7DAB0` bytes, so `0x3DAB0` of the object exists only as **virtual** space (`0xE0000`–`0x11DAB0`). The text loader's variables live there: `DAT_000e0562` ("used") and `DAT_000e0564` ("limit"), see §6.

The mapping rules, in the two directions **[V]**:

```
obj1:  file = 0x60CA4 + (VA − 0x10000)      VA = 0x10000 + (file − 0x60CA4)
obj2:  file = 0xE2CA4 + (VA − 0xA0000)      VA = 0xA0000 + (file − 0xE2CA4)
obj1 file range  0x60CA4 … 0xE2CA3
obj2 file range  0xE2CA4 … 0x1225CD (EOF)
```

Worked examples used later in this document **[V]**:

| String | File offset | Object-relative offset | VA |
|--------|-------------|------------------------|-----|
| `ERROR: No space for text %d + %d >= %d` | `0xE2E40` | obj2 `0x19C` | `0xA019C` |
| `No space for text` (inside it) | `0xE2E47` | obj2 `0x1A3` | `0xA01A3` |
| `PRELOAD\0LEGEND ENTERTAINMENT COMPANY` | `0xE2E68` | obj2 `0x1C4` | `0xA01C4` |
| `gw_fread: disk read error` | `0xE2DF0` | obj2 `0x14C` | `0xA014C` |
| `Can't open file %s` | `0xE2E2C` | obj2 `0x188` | `0xA0188` |
| `Game Time` | `0xE3D0C` | obj2 `0x1068` | `0xA1068` |
| `MAIN MENU HELP` | `0xE40A4` | obj2 `0x1400` | `0xA1400` |
| `It's a deal.` | `0xED32C` | obj2 `0xA688` | `0xAA688` |
| `WATCOM C/C++32` | `0xB7732` | obj1 `0x56A8E` | `0x66A8E` |

### 2.4. The wrong base, and how to recognise it

For the record, and because several older notes quote it: reading the page data from **file `0x2BA00`** (the header value taken as a file offset) puts the image `0x352A4` bytes too early. Every number produced that way is a constant `0x352A4` away from the truth, which makes the mistake easy to detect after the fact **[V]**:

| Wrong (base `0x2BA00`) | Correct | Check |
|------------------------|---------|-------|
| page data at `0x2BA00` | `0x60CA4` | `0x2BA00 + 0x352A4` |
| "LE image end" `0xED329` | `0x1225CD` (EOF) | `0xED329 + 0x352A4` |
| `No space for text` at VA `0xD5447` | `0xA01A3` | `0xD5447 − 0x352A4` |
| `PRELOAD` at VA `0xD5468` | `0xA01C4` | `0xD5468 − 0x352A4` |
| `cmp eax, 0xC000` at VA `0x8B033` | `0x55D8F` (file `0xA6A33`) | `0x8B033 − 0x352A4` |
| "0 fixups in the `PRELOAD` page" | void — the pool is ordinary object-2 data | wrong-base slice |
| "BSS/overlay after `0xED329`" | the middle of object 2 | same |
| object 2 assumed to start at `0xADA00` | `0xE2CA4` | `0x2BA00 + 0x82000 + 0x352A4` |

## 3. The LE tables

Header field values, with the dword offset inside the header (`0x37C3C`) where each one was read back **[V]** (decimal in brackets where the old notes quoted it):

| Field | At | Value |
|-------|----|-------|
| `cpu` / `os` | `+0x8` (one dword: `0x00010002`) | `0x2` (i386) / `0x1` (DOS) |
| `flags` | `+0x10` | `0x200` (512) |
| `num_pages` | `+0x14` | `0xC2` (194) |
| `eip_obj` / `eip` | `+0x18` / `+0x1C` | `0x1` / `0x56A8C` (354 956) |
| `esp_obj` / `esp` | `+0x20` / `+0x24` | `0x2` / `0x7DAB0` (514 736) |
| `page_size` | `+0x28` | `0x1000` (4096) |
| `last_page_bytes` | `+0x2C` | `0x929` (2345) |
| `fixup_size` | `+0x30` | `0x28BC4` (166 852) |
| `loader_size` | `+0x38` | `0x28F05` (167 685) |
| `obj_table_off` / `obj_count` | `+0x40` / `+0x44` | `0xC4` / `0x2` |
| `obj_page_map_off` | `+0x48` | `0xF4` (244) |
| `iter_map_off` (object iterator) | `+0x4C` | `0x0` |
| `res_table_off` / `res_count` | `+0x50` / `+0x54` | `0x3FC` / `0x0` |
| `resident_names_off` | `+0x58` | `0x3FC` |
| `entry_table_off` | `+0x5C` | `0x404` |
| `mod_dir_off` / `mod_refs` | `+0x60` / `+0x64` | `0x0` / `0x0` |
| `imp_names_off` | `+0x68` | `0x405` |
| `fixup_page_off` | `+0x6C` | `0x711` |
| `fixup_rec_off` | `+0x70` (`+0x78` repeats it) | `0x28FC8` (167 880) |
| page-data value | `+0x80` | `0x2BA00` (178 688) |
| `imp_proc_off`, `preload_pages`, `nonres_names_off` | not pinned | `0x0` |

Table anchors that were verified in the file **[V]**:

- **object table** at `0x37D00` = `0x37C3C + 0xC4` (the value of the field, counted from the **LE header**), 2 records of 24 bytes:
  - obj 1 — `vsize 0x81935`, `base 0x10000`, `flags 0x2045`, `page_idx 1`, `pages 0x82` (130);
  - obj 2 — `vsize 0x7DAB0`, `base 0xA0000`, `flags 0x2043`, `page_idx 0x83` (131), `pages 0x40` (64).
- Control experiment for that anchor: `0x352A4 + 0xC4 = 0x35368` holds code bytes (`D3 E8 A0 FF 89 46 78 …`), so the object table is **not** counted from the nested MZ. **[V]**
- **object page map** at `0x37D30` = `0x37C3C + 0xF4`, 194 entries whose value is `page_index << 16`: the first eight are `0x10000, 0x20000, 0x30000, 0x40000, 0x50000, 0x60000, 0x70000, 0x80000` and the last is `0xC20000` (page 194). That is an **identity page map** — page *n* lives once, in order, at file `0x60CA4 + (n−1)×0x1000` — which is why the plain arithmetic of §2.3 works at all **[V]**.
- Note that the two objects' `flags` differ in one bit (`0x2045` vs `0x2043`): object 1 is executable/readable, object 2 is readable/writable. A Ghidra project must mirror that, otherwise the decompiler folds object-2 data into constants instead of loading it through pointers **[V]**.
- The fixup block sits between the header tables and the page data: the page data starts at `0x60CA4` and there is a **160-byte zero gap at `0x60C04`–`0x60CA4`** at the tail of the fixup area — the room the header tables would grow into if an extra object were ever declared **[V]**.

**A verified inconsistency the reader must respect:** the table offsets in this header are counted from the **LE header**, while the page-data value is counted from the **nested MZ** (both tests above are clean, so it is not a mis-parse). A reader that anchors *all* fields the same way ends up at `0x6363C` or at `0x35368` and finds nothing. The formal reason for the split is not known **[G]**; the practical rule is the one used throughout this document: *tables → LE header, page data → nested MZ*. The `fixup_page_off` / `fixup_rec_off` / `fixup_size` triplet was recorded but never used to cut anything (§8).

## 4. Fixups: what moves, and why nothing is readable before they are applied

Counts, which differ between tools and are worth keeping apart **[V]**:

| Measurement | Count |
|-------------|-------|
| fixup records the loader counted in the header's fixup block | **19 225** |
| records applied (`off32` / `sel16`) | **19 224** / **1** |
| records written out by the fixup dumper of the current pass (`fixups.txt`) | **19 219** |
| 32-bit sources whose operand already held its target offset | **19 223 of 19 223** |

- **Proof of the base.** With the page data at `0x60CA4`, **19 223 of 19 223** 32-bit fixup sources already contained their target offset: Watcom writes the object-relative target into the operand, and the LE fixup then says "add the object's base". With the page data at `0x2BA00` the same test returned noise. That single measurement is what settles every mapping question in §2. **[V]**
- **Why the fixups come first.** A reference to a table or a string is an operand that holds an object-relative offset, and the relocation is what supplies the object base. Read the raw bytes without applying them and a table of pointers looks like a table of small integers — the classic symptom is a "dense" table whose entries all fall in the same page or two. Only after relocation do the operands become VAs (`0xA0000 + offset` for object 2) and can be followed. **[V]**
- The residual discrepancies are kept as open questions rather than smoothed away: 19 225 counted vs 19 224 applied (one record is a 16-bit `sel16`), and 19 224 applied vs 19 219 dumped (the dumper filters five records) — see §8. **[V]**
- **Reference shapes.** Classifying the 1 279 strings that the earlier pass actually relocated gives the vocabulary of every pointer in the image: `data_ptr` 1 039 (a dword inside object 2 that code loads and dereferences), `mov reg, offset` 140, `push offset` 66, `mov [mem], offset` 23, `movs` copies 8, `mov esi, edi` copies 5, other 1. So roughly 20 % of the references are direct operands in code and 80 % go through pointer dwords in the data object. **[V]**
- A second, independent note on shape: pointer strings often have **1–3 bytes of compiler padding** immediately in front of the target, so a "string offset" that looks misaligned by one to three bytes is normal and not a mapping error. **[V]**

## 5. The string pool inside object 2

The pool is a contiguous run of packed C strings at the start of object 2, preceded by a dense cluster of service strings **[V]**:

| | |
|---|---|
| pool span | file `0xE2E68`–`0xEE894` |
| pool span in object 2 | `0x1C4`–`0xCBF0` |
| pool span as VAs | `0xA01C4`–`0xABBF0` |
| size | `0xBA2C` (47 660 B) |
| NUL-separated slots (ENG) | ≈1 687 |
| first record | `PRELOAD`, then `LEGEND ENTERTAINMENT COMPANY`, then the credits block |

- The pool begins with the resource/index block `PRELOAD` (`0xA01C4`, addressed as DATA from `FUN_00013af0`) followed by the credits header (`LEGEND ENTERTAINMENT COMPANY`, roles and names) and then the dialogue and UI lines. **[V]**
- Immediately **before** the pool, filling the head of object 2's file-backed data (`0xA0004`–`0xA01A3`), sits the service cluster: `$PICDATA` (`0xA0067`), `$VOCDATA` (`0xA0077`), `SAVEDATA` (`0xA0080`), `RESTART.DAT` (`0xA0054`), `gw_fread: disk read error` (`0xA014C`), `digw_fwrite: disk write error` (`0xA0166`), `Can't open file %s` (`0xA0188`) and `ERROR: No space for text %d + %d >= %d` (`0xA019C`) — the file offsets behind these VAs are in the table of §2.3. **[V]**
- Shape of the data: strings are NUL-terminated, but **binary metadata is interleaved between records** (a walk of the first records after `PRELOAD` shows text and non-text bytes alternating), and a string's first byte is often a markup/engine tag rather than printable text. A naive `strings` dump of the pool therefore loses both the boundaries and the tags. **[V]**
- **Pinned strings.** 14 of the 1 279 relocated targets are not reached by an ordinary pointer at all: the length is fixed and the bytes are copied inline (`movs` / `mov esi, edi` sequences). Their sites are `0xA8C40`–`0xAA9C0`, and the strings are `Thrust`, `Load a game`, `Credits`, `Fight`, `Setup Player1 Fleet`, `Number`, `Rotation`, `Baud rate`, `Comm Port number`, `Setup Mouse`, `Setup Modem`, `Load a fleet`, `Owa Warhead`, `re kidding.` (a fragment of a longer ENG line). Their byte count is part of the code, so their length is not a free parameter. **[V]**

### 5.1. What actually loads text at runtime

Two mechanisms exist and they must not be confused **[V]**:

1. **The pool itself** is image data. Nothing reads it by file offset: `PRELOAD` (`0xA01C4`) is referenced as DATA from `FUN_00013af0`, and the lines inside the pool are either direct relocated operands or dereferenced through pointer dwords in object 2. There is no file-offset table and no dense aligned pointer table (≥8 entries) anywhere in the file; a whole-file scan for dwords that land on a NUL-boundary string start found 19 sites / 18 targets, and the sampled ones turned out to be instruction bytes. **[V]**
2. **The text database** is a separate file, `SC3STR.DAT`, decoded into a heap buffer by the loader functions below. This is where the `No space for text` message is printed from — the string is not dead, it simply lives on the other path. **[V]**

| Function | VA | Role |
|----------|----|------|
| `gw_fread` | `0x13050` | file read wrapper (prints `gw_fread: disk read error`) |
| `load_text_db` | `0x130B0` | opens `SC3STR.DAT`, reads the segment table into `DAT_000dfe40`, computes the longest string, sets the limit, allocates the buffers (`No memory for text data`) |
| `text_decompress` | `0x13560` | decodes one record of the dictionary/Huffman scheme |
| `text_get` | `0x136C0` | fetches a record by id (`0xFxxx…` ids) and checks capacity: `used + need >= limit` → prints `ERROR: No space for text %d + %d >= %d` |
| `FUN_00013af0` | `0x13AF0` | holds/uses `PRELOAD` (`0xA01C4`) as DATA |

The limit variables are in object 2's BSS: `DAT_000e0562` = "used", `DAT_000e0564` = "limit". The initial limit is **`0xC00`** (3 072 B), and when memory is short `load_text_db` degrades it in steps of **`0x100`** (256 B) rather than failing. Because both are runtime variables, no constant of that shape exists in the image at all, and no single immediate in the file can be "the" text limit. **[V]**

For the structure of `SC3STR.DAT` itself (`segments`, `mtab`, `otab`, `strtab`, 6 249 strings, 510-entry Huffman table, 1 883-byte dictionary) see `docs/data-formats/text-strings.md`; the loader half is what belongs here.

## 6. Limits: what the loader enforces, and why in-place edits are fragile

### 6.1. What the constant hunt proved

- The pool size `0xBA2C` occurs **0** times as an immediate in the image; `0xBB80` and `0xC350` also occur 0 times. **[V]**
- Plausible limit constants were enumerated and all of them drowned in noise: `0x8000` 222 file hits (15 initialized data dwords), `0xC000` 17 hits (1 data dword), `0x10000` 426 hits (15), `0xA000` 34 hits, `0xBA00` 18 hits, `0xB800` 57 hits, `0xBC00` 12 hits, `0xE000` 20 hits, `0xF000` 7 hits. None of them references the pool. **[V]**
- The capacity-check shape ("`add` then a comparison against a memory limit") was searched for explicitly: 40 candidate sites were found, but none of them prints the text error; `push imm32` into the pool page: **0**; `mov reg, imm32` into the pool page: **0**; relocated dwords pointing at the error cluster: **0**. The absence of direct operands is exactly what a `0xC00` *runtime* limit predicts. **[V]**
- `cmp eax, 0xC000` is a red herring. At file `0xA6A33` (VA `0x55D8F` by §2.3) the code is a **three-way range classifier** used by the UI code, not an allocator: `and eax, 0xFFFF`, then `cmp 0x8000` → return 0, `cmp 0xC000` → return 1, else return 2. **[V]**
- Conclusion: for the pool inside the image the binding constraints are the LE object model, not a capacity constant; for the text database the binding constraint is `DAT_000e0564 = 0xC00`, computed at run time.

### 6.2. Why in-place editing of the pool is fragile

These are properties of the format, and each of them independently breaks a "replace bytes in place" approach **[V]**:

1. **Every reference is a relocation.** A string's address appears as a relocated operand (or as a pointer dword in object 2 that a relocation or an instruction fills in). Inserting or deleting bytes moves every later offset in the object; every affected fixup record target would have to be retargeted, and pointer dwords inside object 2 would have to be rewritten with them.
2. **Some strings are not pointed at at all.** The 14 pinned targets are copied inline with a fixed length; their byte count is encoded in the instruction stream. Any change of their length changes how much is copied, not just what is displayed.
3. **Slot slack is thin.** Of the slots changed in an in-place edit, **69 became longer, 345 became shorter and 227 stayed the same length** — the practical direction was abbreviation, not expansion, and what remains as slack is what those abbreviations freed.
4. **The text limit is a runtime heap limit.** Growing strings never fails at edit time; it fails at run time, inside `text_get`, with `used + need >= limit` against a `0xC00` buffer that the program may already have degraded. An edit can therefore be byte-perfect and still not work.
5. **The image has a hard structural ceiling.** 194 pages, `vsize 0x7DAB0` for object 2, and fixup target fields of limited width (a new object is capped at ≤16 pages by 16-bit target fields). Length changes that need more pages need header tables to grow — the 160-byte zero gap at `0x60C04`–`0x60CA4` is all the slack the tables have.
6. **A wrong base is silent.** With the page data read from `0x2BA00` the tools produced plausible tables and plausible strings, and the damage only appeared at run time (`JMP illegal descriptor` from a rewritten selector). Any tool built on the map must verify itself with the 19 223-of-19 223 fixup test before it writes anything.

None of this is a recipe for patching the executable — it is the list of facts any text work has to respect. The format-level alternative (a text bank outside the executable plus its own loader) is documented in `docs/data-formats/text-strings.md`.

## 7. Re-analysis recipe

Every step can be re-run from a copy of the English `SC3.EXE`; the expected value is given so that a mismatch is visible immediately.

**Step 1 — identify the file.** Size `1 189 325` B, MD5 `33C3EED1C80033C75EDEBF759366A7C2`:

```powershell
Get-FileHash ..\sc3_game\SC3.EXE -Algorithm MD5    # 33C3EED1C80033C75EDEBF759366A7C2
```

**Step 2 — find the layers structurally, not by first match.** Scan for `MZ` at `0x0` (the launcher), for `BWP\0` at `0xF474`, for `VMM.EXP` at `0xF4E4`, and for the nested `MZ` whose `e_lfanew` points at a `LE` signature: `0x352A4` → `+0x2998` → `0x37C3C`. Reject other `MZ`/`LE` hits (about 7 and 30 of them) — they are instruction bytes and strings. **[V]**

**Step 3 — parse the header and the tables.** Read `num_pages`, `eip`, `esp`, `page_size`, `last_page_bytes` (all confirmed against the raw hex in §2.2), then the object table at `LE + 0xC4` = `0x37D00` and the page map at `LE + 0xF4` = `0x37D30` — *these two field values are counted from the LE header* (§3).

**Step 4 — establish the page base and verify it before using anything.** Page data at nested-MZ `+0x2BA00` = **`0x60CA4`**; objects at `0x60CA4` (130 pages) and `0xE2CA4` (64 pages, last one `0x929`) ending at EOF `0x1225CD`.

**Step 5 — apply the fixups and run the self-test.** Parse the fixup records (19 225), apply them (`off32` 19 224, `sel16` 1), and check that all 19 223 32-bit sources land on their declared targets. If the test fails, the page base is wrong — do not proceed.

**Step 6 — read the strings and the tables.** Only now do the relocated operands resolve: the pool at `0xA01C4`–`0xABBF0`, the pointer dwords inside object 2, and the data tables the code reaches through them.

A compact, dependency-free check of steps 1–5:

```python
import hashlib, struct
d = open(r'..\sc3_game\SC3.EXE', 'rb').read()
print(hex(len(d)), hashlib.md5(d).hexdigest())          # 0x1225cd 33c3eed1c80033c75edebf759366a7c2

MZ, LE = 0x352A4, 0x37C3C
assert d[MZ:MZ+2] == b'MZ' and d[LE:LE+2] == b'LE' and struct.unpack_from('<I', d, MZ+0x3C)[0] == LE - MZ
u32 = lambda off: struct.unpack_from('<I', d, off)[0]
print('pages', u32(LE+0x14), 'eip', hex(u32(LE+0x1C)), 'esp', hex(u32(LE+0x24)))   # 194 0x56a8c 0x7dab0

PAGES = MZ + u32(LE+0x80)                                # 0x60ca4 — from the NESTED MZ, not from LE
obj = LE + u32(LE+0x40)                                  # 0x37d00 — the table offset IS from LE
for i in range(u32(LE+0x44)):                            # 2 objects, 24 bytes each
    vsize, base, flags, page_idx, pages = struct.unpack_from('<IIIII', d, obj + 24*i)
    print(f'obj{i+1} vsize={vsize:#x} base={base:#x} flags={flags:#x} page_idx={page_idx} pages={pages}')
# obj1 vsize=0x81935 base=0x10000 flags=0x2045 page_idx=1 pages=130
# obj2 vsize=0x7dab0 base=0xa0000 flags=0x2043 page_idx=131 pages=64

to_va = lambda f: (0x10000 + f - PAGES) if f < 0xE2CA4 else (0xA0000 + f - 0xE2CA4)
print(hex(to_va(d.index(b'PRELOAD\x00LEGEND'))))          # 0xa01c4
print(hex(to_va(d.index(b'No space for text'))))         # 0xa01a3
print(hex(to_va(d.index(b"It's a deal."))), hex(to_va(d.index(b'WATCOM C/C++32'))))   # 0xaa688 0x66a8e
```

**Step 7 — load the image into Ghidra.** There are two routes; the second is the recommended one.

*Route A — `retrokit` (recommended; external, not vendored).* The **retro-kit** project (Apache-2.0, `v0.2.0-2-g57470fd` at the time of writing) ships its own LE/LX loader for Ghidra plus Watcom calling-convention cspecs, and automates exactly steps 3–6: it applies the 19 224 fixups, sets the object permissions, seeds functions from the fixup targets, recovers strings and prototypes, and exports a flat `.c` together with `functions.csv`, `fixups.txt` (19 219 records), `strings.txt` and `calls.txt`. This repository only *references* it — no part of it is copied here; install and command reference (upstream links, `doctor`, `install-loader`, `info`, `analyze`, `mcp`) are in `docs/toolchain.md`. The workspace of the current pass is `SC3_analysis\`, produced by:

```powershell
cd retrokit
$env:GHIDRA_INSTALL_DIR = '<Ghidra installation>'
py -m retrokit info ..\sc3_game\SC3.EXE
py -m retrokit analyze ..\sc3_game\SC3.EXE -o ..\SC3_analysis
```

The loader reports `2 objects, 194 pages, 19225 fixups`, applied `sel16 1, off32 19224`, language `x86:LE:32:default:watcomreg` — and `_entry` comes out at `0x66A8C`, `__CMain` at `0x793B4`, matching §2.3. **[V]**

*Route B — a flat image with the fixups pre-applied.* Cut the two objects into one flat binary with every fixup already resolved to an absolute VA, then import it as a raw binary. The address plan — the one to reuse if you build your own — is: blocks `obj1_code 0x10000–0x91FFF`, `obj2_data 0xA0000–0xDFFFF`, `obj2_bss 0xE0000–0x11DAAF`; entry `0x66A8C`; disassembly seeded from the 1 878 object-1 fixup targets; `BinaryLoader`, base address `0x10000`, processor `x86:LE:32:default`. Note that this route must not use `-cspec gcc` (a stack calling convention, which silently drops register-passed arguments in Watcom code) — the `watcomreg` cspec is the right one. **[V]**

**Step 8 — cross-check.** The two independent views (loader-based and flat-image) must agree on the entry (`0x66A8C`), the object bases (`0x10000`, `0xA0000`), the page base (`0x60CA4`) and the pool (`0xA01C4`). If they do not, the page base is the first suspect.

## 8. Open questions

1. **Why the header mixes two bases.** The table fields are counted from the LE header and the page-data field from the nested MZ — both anchors were confirmed by control experiments (§3), so the split is real, but its reason is unknown, and it is the single most expensive trap in this format. Related and still open: `fixup_size`, `loader_size`, `fixup_page_off`, `fixup_rec_off` were recorded but never used to cut anything, so their anchor and their internal consistency (the record area appears to start at `LE + 0x711` counted as a table offset, and the 160-byte zero gap at `0x60C04`–`0x60CA4` is where the records stop) remain to be verified against a full fixup walk. **[G]**
2. **The five-record delta in the fixup counts.** 19 225 counted, 19 224 applied, 19 223 verified (one `sel16`), 19 219 dumped. Which records the dumper drops, and which single 32-bit source fails the offset test, is not established. **[V]**
3. **Which fixups target the pool.** The old "0 fixups in the `PRELOAD` page — the pool is index/runtime-loaded" conclusion came from the wrong base and is void; the corrected distribution must be re-derived from `fixups.txt`. The reliable half is already known: ≈1 039 of 1 279 string targets are reached through pointer dwords in object 2, not through direct operands. **[V]/[G]**
4. **The metadata between pool records.** The pool interleaves binary tags with text, and the string walk shows them, but their field layout (and the "1–3 bytes of padding before a target") has not been specified. **[G]**
5. **The 14 pinned strings.** The fixed copy lengths are visible in the instruction stream, but why those particular 14 strings were inlined, and what their exact copy lengths are, has not been documented. **[G]**
6. **The `BWP` header.** Only `BWP\0` and the `VMM.EXP` name at `+0x70` are identified; the rest of the first 8 KB of the overlay is undecoded. Since the nested MZ is found by scanning, nothing depends on it — but a full reader for the wrapper would need it. **[G]**
7. **The `0xC00` text buffer.** Is `0xC00` an upper bound for any single string or for the whole segment buffer, and what exactly happens after the `0x100` degradation? `SC3STR.DAT` gives the string lengths, so this is answerable from the loader code in the workspace. **[G]**

Sources for this document: the LE map and constant notes, the loader verdict, the string-pool and pointer-table analyses, the Ghidra import notes and the capacity-check hunts, plus the primary `retrokit`-based analysis of the executable (`docs/toolchain.md`, `docs/game-and-binaries.md`).
