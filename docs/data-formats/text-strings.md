# Text and container formats: SC3STR.DAT, Q archives, VOC voice bank

The utilities in `Tools\` know the game's data formats better than the notes do: this is where
the working specifications of `SC3STR.DAT`, the Q containers and the VOC voice-over live, together
with the Java `Qtool` suite and the Python extractors built around them. Markers: `[V]` — verified,
`[G]` — inferred.

## 1. `SC3STR.DAT` — the compressed text bank [V]

The script text of the game sits in one bank. The English release ships it compressed; per the
decompiled loader the format is (from `SC3STR.loadText` in `Qtool`):

```
u16 segments (≤256)
  per segment: u16 count, i32 size
u16 lengths[count]  (compressed length of each string, ≤3072)
u16 mtab_size; u16 mtab[]        — decoding tree (Huffman-like)
u16 otab_size; u16 otab[]        — dictionary offsets
u16 strtab_size; byte strtab[]   — string dictionary (shared substrings)
string data: compressed streams, segment after segment
```

- One segment holds **6 249** strings.
- `mtab.length > 1` — the compressed variant (ENG: `mtab` = 510, dictionary 1 883 B);
  `mtab.length == 1` — the **uncompressed** variant — strings are read as
  CP866 + `NUL`.
- Code `26` in the stream means "copy a string from the dictionary" (`otab` + `strtab`).
- `saveText` writes the uncompressed variant (one segment, 6 249 strings, `mtab` = 1, empty
  dictionary).
- Tools: `Tools\sc3_formats\sc3str.py` (unpack/dump), `SC3STRUnpacker` (§2) → `*_unpacked.dat`.

### Text pool limits in the EXE [V]

A text edit that is done inside the executable is bounded by the string pool; the constants of the
`SC3STR.DAT` structure that the tools validate against:

| constant | value |
|---|---|
| validator range | `0x0008–0x30D9` |
| start of the text pool | `0x30E5` |
| end of the original (English) pool | `0x839E6` |
| end of the English build's text block | `0x8E78C` |

If an edit needs more room than the pool in the EXE gives, the alternative is `SC3STR.DAT` — its
segments and dictionary allow a full rebuild.

## 2. `Tools\Qtool\Sc3_Qtool` — the Java (Maven) utility [V]

A `pom.xml` project with sources in `src\main\java\ru\yarm\sample\…`; it has been built (a
`target\classes` directory exists). In the root of the directory there is also a second source file,
`QToolGUI.java` (24 670 B, an early version). Run properties: `qtool.properties`,
`sc3str_unpacker.properties`, `settings.cfg` (they hold only the user's last folders).

| module | package | purpose |
|--------|---------|---------|
| `SC3STRUnpacker` | `ru.yarm.sample.strings` | Unpacks `SC3STR.DAT` → `*_unpacked.dat`; it also contains the **full format specification** (class `SC3STR`: `loadText`/`saveText`, the `unpack` decoder, the `mtab`/`otab`/`strtab` tables), encoding CP866 |
| `QToolGUI` (`QToolGUIThird.java`) | `ru.yarm.sample.quarchive` | Work with **Q containers** (video + audio): `Export WAV from Q` and `Import WAV to Q` |

Qtool's text modules also hold the `SC3STR.DAT` structure constants (validators
`0x0008–0x30D9`, text start `0x30E5`, end of the original `0x839E6`, end of the English text
`0x8E78C`) and the byte → character encoding table (CP866, `0xF0` = U+0401).

Build and run:

```powershell
cd Tools\Qtool\Sc3_Qtool
mvn -q package           # if Maven is available; target\classes already exists
java -cp target\classes ru.yarm.sample.strings.SC3STRUnpacker
java -cp target\classes ru.yarm.sample.quarchive.QToolGUI
```

`mvn` was never verified in this environment (G). The properties/settings files are saved next to
the working directory (`qtool.properties`, `sc3str_unpacker.properties`, `settings.cfg`).

## 3. The Q container [V]

Decoded from `exportWAV`/`importWAV` in `QToolGUI`:

```
u16 0x6839 (magic "Q")
u8 major, u8 minor
u16 width, u16 height, u8 scale_x, u8 scale_y, u16 u0
i32 vidpos
u8 fps, u8 u1, u16 size, u16 u2, u16 sndlen, u16 u3
--- segment stream:
  op = 8   -> 44-byte RIFF/WAV header
  op = 0   -> audio data
  op = 1/2/5/9/11 (video/other, skipped), op = 10 -> align to 0x8000
  op = -1  -> end
```

- Extraction: collect the RIFF header (op 8) + the audio data (op 0) → `*.wav`.
- Reverse insertion is possible only if the new WAV is not longer than the original ("audio stream
  too long to fit into Q file"); all other segments are copied as they are.
- The Q containers and the voice banks are CD data (`VOCDATA`/`QDATA` in `LEGEND.INI`) that is not
  present in `sc3_game` — the files must come from a CD/ISO image.

## 4. `Tools\voc_extractor` — voice-over (VOC) [V]

| file | role |
|------|------|
| `readme.txt` | usage notes (RU): unpack `STAR001.VOC` ↔ WAV |
| `unvoc.py` | VOC container unpacker: `python unvoc.py STAR0001.VOC unpacked_voc_dir` (≈3 592 files) |
| `devoc.exe` + `decompress.asm` + `decompress_win32.obj` | decoder for compressed VOC blocks (assembly) → WAV |
| `Unpack.bat` / `Decomp.bat` | batch runs (the `.bat` files are large — they are command lists) |
| `FileStructure.xlsx` | **description of the** VOC/voice file structure (see the sheet) |

## 5. `Tools\vox_extractor2\sc3devoc.py` — (un)packer for the voice bank [V]

A Python port of the **DeaDDooMER** utility (project `deaddoomer/flexpack`, MIT, version `1.0.0`
in the file header). From `readme.txt`:

```
python3 sc3devoc.py extract STAR001.VOC STAR001.INI   # -> INI + a pile of STAR001.*.wav (slow)
python3 sc3devoc.py create  STAR001.INI STAR001.VOC   # -> VOC without compression (not verified in game)
```

Handy for voice-over work: replacing/adding WAVs in the VOC archive.

**Important format clarification (V, from the decompilation — see
[function-map.md](../reverse-engineering/function-map.md)):** inside the voice bank there are
**RIFF WAVE** records, not classic Creative VOC blocks. The game runtime opens the bank through
`build_asset_path(kind=3)` (VOCDATA), reads the record catalogue as **50-byte** records, and inside
them the `fmt `/`data` chunks (`riff_find_chunks` 0x791D0, `riff_setup_sample` 0x79250,
`riff_duration_ms` 0x79340); compressed records are **IMA ADPCM** (`adpcm_decode_block` 0x78F80,
streamed by `voice_stream_refill` 0x65FC0 → decoder 0x78BE0). Voice-over is played as a stream with
double buffering (`VBUFSIZE`) rather than loaded whole into memory. Therefore the `.VOC`/`.WAV`
files produced by `unvoc.py`/`sc3devoc.py` are exactly the RIFF data the game loads.

## 6. `Tools\sc3_formats` — format scripts (game/data/audio) [V]

| script | what it does |
|--------|--------------|
| `pic.py`, `lzhuff.py`, `palettes.py`, `export_all.py` | `.PIC`/LZ+Huffman, palettes, bulk PNG export (see [images-and-palettes.md](images-and-palettes.md)) |
| `q_movie.py`, `q_frames_report.py`, `q_compose.py` | Q containers and the frames of the talking heads |
| `sc3str.py`, `dialog_map.py`, `topic_rules.py` | `SC3STR.DAT`, dialogue chains (`dialog_slotNN_topic`): **158 rules / 25 slots** (slots 3 and 11 have no theme, slots 5 and 16 share the function `dialog_slot05_16_topic`), dumping `notes\topic_rules.csv` with conditions and side effects |
| `voice_extract.py` | `STAR001.VOC` → WAV: `list` / `get 1 2 3` / `all` (all ≈3 592 records, ≈730 MB) |
| `voice_map.py` | voice-over hooks of 6 races → `notes\voice_map.csv` (voice-id): tables 0xDB980/0xDB9DC/0xDBA3C/0xDBA48/0xDBC04, Harika — formula 0xE72/0xE73; for races without a hook the voice-id equals the node id |
| `dialog_graph.py` | dialogue graph from the game tables: 3501 nodes, 1430 choice lists, 4238 options, texts via `SC3STR` → `notes\dialog_*.csv` |
| `xmi.py` | `GM.XMI`: bank parsing (big-endian IFF), `TIMB` (programs), the EVNT dialect of this AIL (delta byte after the group, note durations); exports `sc3_assets\music\xmi\seq_NN.xmi` + SMF `seq_NN.mid` + `music_sequences.csv` — division **120**, tick = **1/120 s** (an earlier version used division 60 / 1/60 s, which played the music twice as slow; see [audio.md](audio.md) §4) |
| `opl_bank.py` | `SAMPLE.OPL`: 128 GM patches (14 bytes: 11 OPL2 registers + tag) → `sc3_assets\music\opl_instruments.csv` for Nuked-OPL3 |

The full breakdown of the music side is in [audio.md](audio.md).

The dialogue simulator (GUI prototype) is a separate package `Tools\dialog_sim\` (`fnt.py`,
`data.py`, `flags.py`, `render.py`, `app.py`), described in [dialogs.md](../subsystems/dialogs.md).
The OPL3 music player is `Tools\opl3\` (`sc3opl.c` → `sc3opl.dll`, `opl_player.py`, built with
MSVC, see §14.8 of the dialogs document); the emulator sources are in `refs\Nuked-OPL3`
(LGPL-2.1).

## 7. How this connects to the rest [V]

- `SC3STR.DAT` in the game folder (ENG, compressed) is read by `SC3STRUnpacker`; the result is
  compatible with the `StarControlTextUtil` text utilities.
- Q containers and voice banks belong to the CD data (`VOCDATA`/`QDATA` in `LEGEND.INI`), which is
  absent from `sc3_game` — those files have to come from a CD/ISO.
- If a text edit requires more space than the pool in the EXE provides, the alternative is
  `SC3STR.DAT` (its segments and dictionary allow rebuilding).
