# Audio: music (AIL XMIDI + OPL3) and voice-over (VOC bank)

This document closes out the sound subsystem at the level needed for a **Windows port**: where
each race's music comes from, how it is built "down to the byte", which FM timbres to use, what
to do with voice-over and effects, and how the original AIL MDI driver itself is executed to get
authentic sound. Markers: `[V]` — verified (by code, file or command), `[G]` — inferred, `[U]` —
not established.

## 1. Music chain in the code [V]

Everything lives in one bank, `sc3_game\GM.XMI` (208 978 bytes). The game never calls AIL by
name — AIL 3.50B is statically linked into `SC3.EXE`.

```
race_dialog_table 0xDB780 (28 × 0x11)  +1: u16 music_id, 0xFFFF = no music
        │  (chosen when entering a race dialog)
        ▼
music_play_with_trigger(id, 0)   0x65A50   stores the id in DAT_000dc10c
        ▼
music_start()                    0x65B90   AIL_allocate_sequence_handle(DAT_000dc28c)
        │                                    AIL_init_sequence(handle, data, 0)
        │                                    AIL_set_sequence_loop_count(handle, 0)
        │                                    AIL_start_sequence(handle)   — loops
        ▼
audio_slot_prepare(1, id, 1)     0x65930
        ▼
music_sequence_load()            0x65730   id from +6 of the slot record
        ▼
music_bank_load_sequence()       0x78A90   AIL_load_sequence: XMIDI #id from the bank
```

Bank parsing: `music_bank_open` **0x78970** reads `GM.XMI` whole and builds the offset table
`DAT_000dd87c`; the sequence count comes from **`p+0x14`** (the `INFO` chunk holds `u16 32`). The
format check lives in `music_bank_count` **0x78920**: `"FORM"` + 8-byte ID + `u16` at `+0x14`.
Track length is the difference of neighbouring offsets (`music_bank_size` **0x78A50**).

Volume: `set_music_volume` (0x65A00, clamp 0x7F) → `AIL_set_XMIDI_master_volume`; a single track —
0x65AE0; the trigger callback — 0x65A50 (parameter 2).

**Initialization** runs from `init_audio` 0x64C50 → `load_audio_options` 0x16A20; INI sections
`MUSIC`/`SOUND`/`VOICE`; the MDI driver is installed through `AIL_install_MDI_INI` from `MDI.INI`,
DIG from `DIG.INI` (see §6).

## 2. Race → track [V]

Table at `0xDB780`, 28 records of 0x11 bytes: `+0` race symbol, `+1` `u16` XMIDI number, `+5`
theme function, `+9` scenario function, `+0xD` voice-over hook. Reverse lookup —
`dialog_race_slot` 0x57D00 (linear over the 28 records, `-1` if absent). A full dump lives in the
analysis notes (`race_music.csv`), the tracks themselves in `sc3_assets\music\`.

| slot | race | track | BPM | dur. | slot | race | track | BPM | dur. |
|-----:|:----:|-----:|----:|------:|-----:|:----:|-----:|----:|------:|
| 0 | `\x00` | 6  | 70   | 96   | 14 | `\x18` | 21 | 76   | 88 |
| 1 | `\x01` | 15 | 100  | 98   | 15 | `\x0e` | 12 | 54   | 93 |
| 2 | `\x02` | 3  | 80   | 96   | 16 | `\x0f` | 14 | 80   | 92 |
| 3 | `\x03` | —  |     |       | 17 | `\x10` | —  |     | |
| 4 | `\x04` | 1  | 125  | 86   | 18 | `\x11` | 19 | 110  | 85 |
| 5 | `\x07` | 13 | 80   | 93   | 19 | `\x12` | 10 | 80   | 90 |
| 6 | `\x05` | 0  | 90   | 128  | 20 | `\x13` | 8  | 110  | 92 |
| 7 | `\x06` | 18 | 90   | 123  | 21 | `\x14` | 2  | 110  | 90 |
| 8 | `\x08` | 22 | 72   | 97   | 22 | `\x16` | 16 | 96   | 100 |
| 9 | `\x09` | 5  | 116  | 89   | 23 | `\x17` | 7  | 100  | 86 |
| 10 | `\x0a` | 9  | 96   | 95   | 24 | `\x19` | 13 | 80   | 93 |
| 11 | `\x0b` | —  |     |       | 25 | `\x1a` | 20 | 86   | 95 |
| 12 | `\x0c` | 23 | 82   | 94   | 26 | `\x1b` | 17 | 96   | 80 |
| 13 | `\x0d` | 4  | 116  | 90   | 27 | `\x1c` | 11 | 116  | 89 |

- "dur." = ticks / 120 (an XMIDI tick is 1/120 s, see §4); in the prototype before 2026-08 it
  said /60, which is why the music played twice as slow.
- 25 slots have music, 3 do not (`0xFFFF`: slots 3, 11, 17). Slots 3 and 11 have no theme
  function either (null pointer in the race table); slot 17 has a theme but no music.
  **24 distinct tracks**: slots 5 and 16 share track 13 and even one theme function `0x5C990`.
- Race names by symbol come from the texts in `SC3STR.DAT`/the clips; the race table stores the
  races as the symbols `\x00..\x1c`, exactly as in the binary.

## 3. The `GM.XMI` bank format [V]

```
FORM XDIR
  INFO  (len 2: u16 32 = number of sequences, read at p+0x14)
  CAT  XMID
    FORM XMID  × 32:
       TIMB  — the sequence's program list (u16 count + count × 2 bytes)
       EVNT  — the XMIDI event stream (see §4)
```

- All chunks are **big-endian** (IFF), lengths `u32`. Parsed by `Tools\sc3_formats\xmi.py`.
- Sequences 0..23 are race music; 24..31 are the rest (menu/credits/combat), played through the
  same `music_play_with_trigger` from their own screens.
- `TIMB` (verified): the first records are melodic GM programs (30, 48, 33, 52, 99 … matching the
  program change `0xCn` in the stream), and records whose high byte is `0x7F` are drum-bank
  programs: for example `0x7F2A` = bank 127, program 42. For the port TIMB is handy as "the list
  of patches needed up front", but playback is fully determined by EVNT itself.

## 4. The SC3 XMIDI dialect [V]

Verified against the decompiled sequencer tick `FUN_00082280` (0x82280) and the converter
`xmi.py` (**all 32 sequences parse exactly to the end**):

- **A delta is a single byte `0x00..0x7F` and it sits AFTER the group of events** it applies to
  (the first group has no delta). At the end of the file there may be a trailing delta after
  `FF 2F` — that is allowed. In SMF this is equivalent to "delta before the next group".
- **`0x9n note vel` + a VLQ note duration**. The game itself kills the note when the duration
  expires (the note queue at `seq[0x156..]`); there are almost no separate note-offs in the
  stream. `xmi.py` turns the duration into an SMF note-off.
- `0x8n/0xAn/0xBn/0xEn` — 3 bytes; `0xCn/0xDn` — 2 bytes.
- `F0`/`F7` — sysex: `VLQ length` + data (AIL pushes it to the driver through
  `AIL_call_driver 0x502`).
- `FF xx` — meta, `VLQ length` + data:
  - `FF 2F` end/loop: the game restarts the sequence (loop count 0); a trailing `<0x80` is allowed;
  - `FF 51` tempo: 3 bytes BE, **microseconds per quarter** (= 60 000 000 / BPM);
  - `FF 58` time signature: 4 bytes, as in SMF (`04 02 18 08` = 4/4, 24, 8);
  - `FF 54` AIL service meta (bank), does not carry over into SMF;
  - `FF 00` sequence number, `FF 59`/`FF 06` occur as usual.
- **TIMING (V, corrected 2026-08): 1 tick = 1/120 s for ALL sequences.**
  The AIL timer is set to 120 Hz: in the AIL defaults (`ail_preferences_defaults_reset` 0x7EB2B)
  there is `AIL_set_preference(0x0b, 0x78)` = 120; `ail_seq_init_internal` 0x82B60 computes
  `µs per tick = 1 000 000 / [0x0b] = 8333` and calls `AIL_set_timer_frequency(timer, 120)`. The
  sequencer tick (`ail_xmidi_timer_tick` 0x82280) decrements **the delta counter by 1 per
  interrupt** (`[0xc]--`; the delta share per interrupt `[0x12] = 100` is set in
  `ail_seq_start_internal` 0x83520). So one delta byte = 1/120 s.
  This agrees with the musical grid: track 22 (tempo `FF 51` = 833333 µs = 72 BPM) — a sixteenth
  is 0.2083 s = **25** deltas, an eighth **50**; track 15 (100 BPM) — 18 and 36; track 0
  (90 BPM) — 20 and 40; track 6 (70 BPM) — 25/26 and 50. The `FF 51` meta sets only the musical
  tempo (beats, positions); the speed of the tape is set by the timer frequency. **Earlier this
  document and `xmi.py` said 1/60 s — the music played twice as slow as the original**;
  `FF 58` (k = byte−2) changes only the bar accounting.
- 32/32 sequences: `EVNT` fully read, notes balanced; exporting to SMF with division **120** and
  tempo 1 000 000 µs gives **tick = 1/120 s** and `note-on == note-off` in all 32 files.

## 5. Music files and tools [V]

```
sc3_assets\music\xmi\seq_00.xmi … seq_31.xmi   — the sequences as they are (for the port)
sc3_assets\music\mid\seq_00.mid … seq_31.mid   — SMF equivalents (checks/audition)
sc3_assets\music\music_sequences.csv           — length, notes, BPM, seconds, errors
sc3_assets\music\opl_instruments.csv           — the 128 GM patches of SAMPLE.OPL
sc3_assets\voice\STAR001.NNNN.wav              — voice-over by id (see §7)
```

Rebuilding them (all renders are produced locally from your own game copy; they are not
distributed with this repository):

```powershell
py Tools\sc3_formats\xmi.py --export        # .xmi + .mid + music_sequences.csv
py Tools\sc3_formats\opl_bank.py --export   # opl_instruments.csv
py Tools\sc3_formats\topic_rules.py         # notes\topic_rules.csv (theme chains)
py Tools\sc3_formats\voice_extract.py all   # voice-over (slow, ~730 MB)
```

## 6. FM timbres for OPL3 [V/G] and the port path

- `sc3_game\ADLIB.MDI` / `OPL3.MDI` are AIL3 drivers (header `AIL3MDI`) holding the driver header,
  code and data. In `SC3.EXE` (FUN_00082b60) the **extension string** for the instrument file is
  taken from the driver, and the game loads **`SAMPLE.<ext>`** — in our set that is `SAMPLE.OPL`.
- `sc3_game\SAMPLE.OPL` (3 622 bytes, `[V]`): a catalogue `(u16 index, u32 offset)`, then **128
  records of 14 bytes**: `[0x0E][hi][lo]` + 11 bytes of OPL registers (MULT/KSL-TL/AR-DR/SL-RR/WS
  for operators 1 and 2 + FB/CNT). This is the GM set "The Fat Man(TM)" (the copyright string in
  `SC3.EXE` reads: "General MIDI timbres for Yamaha OPL-2- and OPL-3-based sound cards were
  produced by The Fat Man(TM) and developed by K. Weston Phelan and George Alistair Sanger.
  Copyright 1993"). Parsing and CSV — `Tools\sc3_formats\opl_bank.py`.
- Configuration: `MDI.INI` (currently `SBLASTER.MDI`), `DIG.INI` (`SBPRO.DIG`); `LEGEND.INI`
  holds the data directories. The other `.MDI`/`.DIG` files (ADLIB, OPL3, MT32, ULTRASOUND,
  SBAWE32 …) are alternative drivers of the same AIL.

**Plan for the Windows port (Nuked-OPL3):**

1. Read `GM.XMI` (IFF big-endian) and `SAMPLE.OPL` (128 patches) — both formats are described
   and parsed above; ready-made parsers are `xmi.py`, `opl_bank.py`.
2. Keep the events from EVNT as they are (ticks) and use a 120 Hz scheduler:
   `time = tick / 120` (§4: that is how the AIL timer is set up).
3. `0xCn` → patch `SAMPLE.OPL[n]` → 11 bytes of OPL2/OPL3 registers (0x20/0x40/0x60/0x80/0xE0/0xC0
   for the operators and FB/CNT; recompute into OPL3 bytes accounting for bank 0/1 per channel).
4. note-on → F-Number/Block from the note, key-on; note-off by duration, as in the game.
   Channels 0..9 (0x9x) are the melody, channel 9 is drums (they need OPL3 percussion mode or
   separate drum patches; the GM bank holds 128 melodic patches).
5. `0xBn` controllers: 7 = channel volume, 0x5B/0x5D, 0x6C–0x77 are AIL service controls
   (branches/locks) and can be ignored for plain playback; `0x7B` = all-notes-off (it occurs
   before `FF 2F`).
6. `F0` sysex is handed to the driver by AIL as bulk data — the port can skip it.

Status: **V (implemented in the prototype)** — the recipe was verified and built:
`Tools\opl3\sc3opl.c` (a wrapper over Nuked-OPL3, LGPL-2.1) + `Tools\opl3\opl_player.py`. The
player uses 9 OPL2 channels, patches from `SAMPLE.OPL`, a **tick of 1/120 s** (367.5 samples per
tick at 44100, fractional layout without drift — see §4), `fnum = f·2^(20−block)/49716`. Track 22
renders in 8.4 s into **96.7 s** of audio, a 16.3 MB WAV (before the tempo fix it was 193.3 s).
Drums (channel 9) are still skipped — the drum set has not been decoded. Details — see
[dialogs.md](../subsystems/dialogs.md) §14.8.

## 7. Voice-over and sound effects [V]

- The bank is `sc3_data\STAR001.VOC` (276 078 592 bytes): `u16 count` + `count-1` × `u32 offset`;
  a record = `u16 frame` + `u32 csize` + a **44-byte RIFF/WAVE** header + either raw samples
  (`frame == 0` — **no compression, a plain WAV**) or `csize` bytes of IMA ADPCM.
- 3 592 records in total (ids 1..3878): 3 442 compressed (IMA ADPCM) and **150 uncompressed**
  (mostly the final block, ids 3703..3878) — every one of the 150 verified raw records has a valid
  RIFF/WAVE header and a `data size` in the header equal to the unpacked size (`fmt` = 1 PCM or
  0x11 IMA). 729.7 MB of samples in total; 22050 Hz, mono, 8 bit.
- Full unpack: `py Tools\sc3_formats\voice_extract.py all` →
  `sc3_assets\voice\STAR001.NNNN.wav`; **done**: 3 592 files, 729.8 MB, every RIFF/WAVE header
  verified (0 broken). By address — `voice_extract.py get 1 2 3`.
- The same bank holds more than lines of dialogue: the "other sounds" are `play_sfx` (0x66370, 79
  call sites) addressing records by number. One bank = speech + effects.
- Tie-in with dialogues: the voice-over id comes either from the hooks in `dialog_voice_id`
  (0x57C90, `+0xD` of the race table) or from the choice node; the "line → record" mapping is
  described in [images-and-palettes.md](images-and-palettes.md) §11.9 and in the analysis notes
  on diplomacy.

## 8. What is left [U]

- **An authentic FM driver (task M7a)**: the sound of our OPL player differs from the original
  because we implement "GM patch → registers" ourselves while the game has the AIL driver doing
  it. Per `MDI.INI` the game installs **`SBLASTER.MDI`** (Miles Sound System V3.50B); inside the
  driver there are patch translation tables, the volume/velocity curve, voice allocation, drums,
  pitch bend. Decoding the driver (the `AIL3MDI` format: header, code, data) yields the exact
  registers for every event. Evidence: `AIL_call_driver(…, 0x502, …)` — data handed to the driver
  from the sequencer (sysex); `ail_seq_init_internal` sends the start controllers 0..9.
- The exact semantic meaning of the "0x7F ␣" TIMB records (drum bank) — the working hypothesis is
  bank 127 = percussion; it is being checked by listening on the port.
- Channel 9 drums in OPL3: which patch/noise set the driver used (`SBLASTER.MDI` / `ADLIB.MDI` /
  `OPL3.MDI`) — not decoded.
- The meaning of the dword at offset 0x2E in the 50-byte bank record (`voice_record_field`
  0x65790) — open.

## 9. How to check the sound against the original (recipe)

Keep a `DOSBox-X\` install next to your game copy — the original can be recorded and compared
with our render (it is ground truth both for tempo and for timbre):

1. `DOSBox-X\dosbox-x.exe -conf dosbox-x.conf`, with `[sblaster]` = sb16/opl3 and `[dosbox] mix` =
   `opl3` (or `sb16` with OPL emulation).
2. In the game, reach a race dialogue (the track from the table in §2 plays) and capture audio into
   `DOSBox-X\capture\` (Ctrl+F6, or `capture` in the DOSBox-X console).
3. Compare: duration first (ours is 96.7 s for track 22), then spectrum/instruments with
   `py Tools\opl3\opl_player.py --seq 22 --out …\seq_22_opl.wav`.
4. Timbre discrepancies → task M7a: find out in the driver how the registers are computed
   (TL/AR/DR, volume curve) and repeat until it matches by ear.

## 10. What is publicly available on AIL drivers [V, search 2026-08]

There is no ready decompilation of `SBLASTER.MDI` (MSS 3.50B) and no published reverse of SC3, but
the scaffolding for M7a exists — two viable paths:

- **AIL2** — [`Tronix286/AIL2`](https://github.com/Tronix286/AIL2) (sources of the IBM Audio
  Interface Library, John Miles / Miles Design) and
  [`Wohlstand/ail2-sandbox`](https://github.com/Wohlstand/ail2-sandbox);
- **driver format** — [`michidk/redguard-preservation`](https://github.com/michidk/redguard-preservation)
  (`formats/MILES-DRIVER.html`) and
  [fileformats.archiveteam.org: AIL real mode driver](http://fileformats.archiveteam.org/wiki/AIL_real_mode_driver);
- **precedent** — [`michidk/cyrus`](https://github.com/michidk/cyrus): a reimplementation of
  Redguard (1998, the same AIL) that already plays music;
- **interface constants** — [`jratcliff63367/digpak`](https://github.com/jratcliff63367/digpak)
  (John W. Ratcliff, DIGPAK/MIDPAK), which contains `AIL.H`;
- **sequencer** — ScummVM and [Exult XMIDI](https://www.resurrected-entertainment.com/docs/exult1.2/html/classXMIDI.html)
  as independent implementations (a cross-check for our 1/120 s conclusion).

Locally in `sc3_game\` there are 16 `.MDI` files of the same generation (`AIL3MDI`); all FM
drivers are 15–16 KB, i.e. one FM engine with different hardware adapters: comparing them with
each other is cheaper than decoding one.

## 11. Authentic sound: executing the real driver [V, M7a]

The prototype no longer "invents" FM logic: it executes the original `SBLASTER.MDI`. Tools:
`Tools\opl3\mdi_inspect.py` (image parsing/disassembler) and `Tools\opl3\driver_emu.py` (unicorn
emulation + DOS file services); the sound is assembled by `Tools\opl3\driver_render.py`.

What AIL does and what we replicate:

1. `0x300` init; the port base in `[0x16]` (for `SBLASTER.MDI` it is taken from the `BLASTER`
   environment variable, handler `0x303`), `0x305` — chip reset (490 register writes);
2. timbre bank: the file name in the image via `0x301`, the TIMB blob via `0x381`, `0x501` (the
   driver opens and reads `SAMPLE.OPL` itself through DOS `INT 21h`), `0x503` (patches into tables
   `0x1190/0x1250/0x1310`, heap at `0x181B`), `0x306` (close);
3. channel initialization: `0x72=0, prog 0, pitch 0x40, 0x70=0, 0x01=0, 0x07=0x7F, 0x0A=0x40,
   0x0B=0x7F, 0x40=0, 0x5B=0x28, 0x5D=0, 0x64=0, 0x65=0, 0x26=0`;
   **without CC0x0B the driver mutes the carrier operator** (TL=0x3F);
4. `0x502` — MIDI bytes via `0x381`, length in CX; the driver writes OPL registers to
   `base+8`/`base+9` and we feed them to Nuked-OPL3; tick 1/120 s.

Renders: **all 32 tracks** into `sc3_assets\music\opl\driver\seq_NN_driver.wav` (`render_all.py`);
after loading the bank from TIMB, track 22 is 98.2 s with **43 688** register writes (the old file
in the root `opl\` — made before this fix, 29 283 writes, 87 s: outdated), track 0 is 129.5 s with
46 110. The register stream is `seq_22_regs.tsv` (`tick<TAB>reg<TAB>val`). Command:

```powershell
py Tools\opl3\driver_render.py --seq 22 --out sc3_assets\music\opl\driver\seq_22_driver.wav --dump-regs sc3_assets\music\opl\seq_22_regs.tsv
```

Cross-checking against an original recording from `DOSBox-X` was done in rounds 2 and 3 (below).

### Corrections after cross-checking with the original (round 2)

- the driver init registers (490 writes, including `0x01=0x20`) must be applied to the chip at
  once — `DE.prepare(..., chip=chip)`; otherwise the sound fades out.
- load the bank from the **track's TIMB chunk** (it holds id `0x7F2A` and other drums) rather than
  from all 128 melodic patches;
- render at the native **49 716 Hz** (like `oplrate` in DOSBox-X), otherwise Nuked-OPL3 resampling
  makes the timbre "dull": the mean spectrum difference against the game recording drops from 9.5
  to 2.8 dB;
- comparison: `Tools\opl3\compare_music.py` (chroma by windows), `ab_spectrum.py` (alignment +
  spectrum); game recordings are `DOSBox-X\capture\*_fixed.wav` (captured automatically via
  `DX-CAPTURE /A` and `SendKeys`).

### Substituting the bank for comparison (round 2)

`Tools\sc3_formats\xmi_build.py` builds `GM.XMI` from a chosen track (`--mode fill` fills all
indices, `--mode repeat` gives N copies, `--mode only` just one). Backup and rollback:
`--backup` / `--restore` (sha1 of the original `5d93e6c3be15`). The sequence counter is a `u16`
**LE** at 0x14. Comparing the game recording with a bank holding track 22: spectrum difference
**1.1 dB** (bands 317 Hz…5 kHz within ±2 dB), level −1.9 dB. The intro after the title is a
separate movie; for the middle of the track a trimmed EVNT is needed.

### Key-on retrigger (curing the "melody fading", round 2)

Nuked-OPL3 restarts an attack only from the release state, and the driver writes key-off/key-on
within one tick — without an intermediate sample the attack never restarted and the melody faded
(RMS 209 → 5 over 10 s). The fix in `driver_render.OplSink`: before key-on write the register
without bit 5 and advance 1 sample. After the fix RMS holds (277…765); against the game recording
it is 1.7 dB by bands, −1.5 dB by level.

### Cause of the "cacophony": messages glued into one 0x502 call [V, round 3]

The real cause of "instruments cascade-starting themselves" was **on our side of the ABI**: in
`driver_render.render` all bytes of a tick were glued into a single `0x502` call, whereas AIL calls
the driver **one MIDI message at a time**. On a glued buffer the driver re-parses the tail and
restarts voices that are already sounding.

Measurement (track 22, 11 600 ticks, **1145 notes** in the sequence):

| feed style | `0x502` calls | key-on | register writes |
|---|---:|---:|---:|
| glued tick (as it was) | 484 | **3113** (2.7× the notes) | 43 688 |
| per message (like AIL, now the default) | 2305 | **1145 = exactly the notes** | 16 030 |

The mechanics in the dump, tick 249: `92 2E 00` (note-off) + `92 3F 6B` (note-on) were sent → the
driver does a key-off on channel 2, **two** full patch loads and a key-on on ch3 (311 Hz — our note
`0x3F`, correct) **and** on ch4 (117 Hz — the very note `0x2E` that had just been released). In
dense ticks a single FM channel received up to 8 key-ons in a row (`tick 2699: 4 notes → 10
key-ons, channels [1, 3,3,3,3,3,3,3,3,3]`). That is where the "branching" and the disintegrating
sound came from; after the fix the maximum key-ons per tick is 6, matching the maximum of
simultaneous notes (6).

Spectrum after the fix (game recording `fill22_fixed.wav`, window 5..20 s, bands 100 Hz…16 kHz).
The DOSBox recording level is not directly comparable (its own mixer scale plus the voice in the
recording), so we compare **shape**: band differences minus the median level shift.

| render | level shift | mean / max \|shape deviation\| |
|---|---:|---:|
| glued (before) | +4.2 dB | 5.00 / 11.95 dB |
| per message (after) | −3.6 dB | **0.31 / 2.10 dB** |

So after the fix the timbre matches the game recording almost perfectly, and what remains is a
constant level shift (the DOSBox mixer). The residual roll-off at 16–25 kHz belongs to **the
recording**: it was captured at 44.1/48 kHz, so above ~22 kHz it simply has no content.

Side conclusion: the retrigger fix (`OplSink`) became almost useless after the change —
`--no-retrigger` gives the same shape (0.42 dB) and the same RMS, because every note is now
honestly released by the driver before the next one. It is kept as a safety net for the
key-off/key-on-in-one-tick case.

### What the simulator plays (A/B, round 3, V)

Until this session the simulator substituted the **old approximation** `opl_player.py`
(`opl\seq_NN_opl.wav`) while the authentic driver renders sat next to it unused. Against the game
recording (mean \|ΔdB\| over 1/3-octave bands, window 5..20 s):

| what played | file | \|ΔdB\| |
|---|---|---:|
| driver render (after the feed fix) | `opl\driver\seq_NN_driver.wav` | 4.4 (shape 0.31) |
| approximation (`opl_player.py`) | `opl\seq_NN_opl.wav` | 22.7 |

Attack density (RMS detector: 5 ms frames, rise >6 dB above the 100 ms minimum, no more often
than every 30 ms), window 2..12 s of track 22: driver render **158** (15.8/s), game recording
**151** (15.1/s), approximation **91** (9.1/s).

**Fixed:** `Tools\dialog_sim\app.py: opl3_path()` takes the driver render first (building it in
place with `driver_render.py` if missing); the `opl_player.py` approximation is the fallback; the
log shows which source is playing.

### What is not in the driver stream [V — excluded hypotheses]

- **OPL2 rhythm mode is not used:** not a single write to `0xBD`, `0x01` or `0x08`; the stream
  touches 117 distinct registers, the highest being `0xB8`. So the "drums" are ordinary FM notes on
  channel 9 with `0x7Fxx` patches from TIMB, not OPL percussion.
- **OPL3 extensions are not used:** the driver writes only bank 0 (`0x228`/`0x229`), bit `0x105`
  is never set → Nuked-OPL3 runs in OPL2 mode (`newm=0`). A separate OPL2 emulator would change
  nothing.
- **No sysex and no XMIDI branches in the corpus:** meta is only `0x00/0x06/0x2F/0x51/0x58/0x59`,
  there are no `0x2C/0x2D/0x2E/0x60..0x63` events, sysex count is 0.
- **No voice stealing:** the maximum of simultaneous notes on track 22 is 6 (3..7 on the others)
  against 9 OPL2 voices.

### DRO: the register stream of the original (structure decoded, encoding not)

In `DOSBox-X\capture\` there are five non-empty DRO files (`DX-CAPTURE /O` works in `_sc3.conf`):
`sc3_001..005.dro`, 49.8 / 69.6 / 124.3 / 155.2 / 206.9 s; only `sc3_000.dro` is empty (an
interrupted run). Parsed by `Tools\opl3\dro_read.py` (`info`/`pairs`/`scan`).

This matches (V): `'DBRAWOPL'`, version 2, a 24-byte header, then a **124-byte table**
(`7B 7A 01 04 05 08 BD`, then blocks of 5: `0x20+k, 0x40+k, 0x60+k, 0x80+k, 0xE0+k` for k = 0..5,
8..0x0D, 0x10..0x15, then `A0..A8`, `B0..B8`, `C0..C8`), then exactly `code_bytes` pairs of 2 bytes:
`0x94 + 2·code_bytes = file size` — true for all five.

This does not match (U): reading a pair as (table index, value). Under that reading the stream is
not musical: frequencies from the `0xA0/0xB0` pairs land on the semitone grid only in 23..41 % of
cases (our own stream: 100 %), 16 % of writes fall in the `0xC0` group against 7 % for us, and
there are 7.4× more `0xB0` writes than key-ons (ours is exactly 2:1). There are no delay records in
the stream at all (codes 0/1 occur once per 18 664), i.e. time is not encoded in the file. The next
step is the DOSBox-X source (`capture.cpp`, the DRO writer).

## 12. State of the sound and how to touch the "last 5%" [V]

**Rollback point — the recorded reference baseline snapshot.** The state of the sound: authentic
render by executing the driver, the "cacophony" is gone (see §11), and the residual accuracy is
estimated by the user at **~95 %**: rare artifacts — **individual notes are sometimes off**
(wrong timbre/pitch on single notes).

### Invariants that must not be broken (each measured with one command)

| invariant | value | command |
|---|---|---|
| key-on == number of notes in the track | track 22: 1145 = 1145; also verified for 0, 12, 25, 27 | `driver_render.py --seq N --dump-regs _tmp.tsv` + counting transitions of bit 5 in `0xB0..0xB8` |
| register writes per note | exactly **14** (`A0, C0, 10 bytes of patch, B0 on, B0 off`); more on tracks with program changes | same |
| spectrum shape against the reference | ≤ 1 dB mean (currently 0.31 dB, max 2.10) | `ab_spectrum.py` + removal of the median level shift |
| attack density (window 2..12 s) | 158 ours / 151 in the recording — within ±5 % | RMS detector (5 ms frames, rise >6 dB per 100 ms, no more often than 30 ms) |

If a change breaks any of these invariants it is not "tuning" but a regression: roll back to the
baseline snapshot.

### Work order for the last 5 %

1. **A clean reference.** The current game recording (`DOSBox-X\capture\fill22_fixed.wav`) is
   polluted by speech/the intro (envelope correlation with the render 0.13), so it is only good for
   estimating spectrum shape. What is needed is a **music-only** recording: `_sc3.conf` with
   `oplemu=nuked`, `oplrate=49716`, `[mixer] rate=49716`, the title screen with a substituted bank
   (`xmi_build.py --track N --mode fill`), a 30–60 s window without voice.
2. **Localizing the "off" notes.** Compare our register stream with the game's (`--dump-regs`
   against DRO, once the DRO encoding is decoded), and until then frame by frame over the
   spectrum: 2–3 s windows, looking for fragments where Δ is higher than in the neighbours.
3. **Hypotheses (in descending probability):**
   - **the order of note-off/note-on within a tick** — AIL processes its own note queue in its own
     order; if our note-off arrives after a new note on the same channel, the driver reuses the
     voice with the previous fnum → an "off" note;
   - **missing AIL messages** — we send the start controllers (`0x72/0x70/0x01/0x07/0x0A/0x0B/
     0x40/0x5B/0x5D/0x64/0x65/0x26/0x06`), but it has not been verified byte for byte that the
     values and order match `ail_seq_init_internal`;
   - the **velocity → TL curve** and the master volume (`AIL_set_XMIDI_master_volume`);
   - the **retrigger fix** (`OplSink`, an extra sample inserted) — it barely matters now, but it is
     exactly what shifts the attack phase by 1 sample;
   - the **chip**: the recording was made with the `oplemu=default` provider (compat/dbopl) while
     we compute Nuked — part of the residue may be the difference of emulators, not our code.
4. **Acceptance of a change:** the invariants above hold and the "off" notes are gone by ear; in
   any doubt, the baseline snapshot is the rollback reference.

### Tuning journal (after the baseline)

Every sound change is recorded here in one line: what was changed, what happened to the invariants
and what conclusion was reached. A negative result is a record too (so it is not repeated).

| date | change | key-on / notes | spectrum shape | attacks | conclusion |
|---|---|---|---|---|---|
| — | **baseline snapshot**: one message — one `0x502` | 1145 / 1145 | 0.31 dB (max 2.10) | 158 (recording 151) | accepted by the user as ~95 %, the rollback point |

## 13. Screen music: menu, ambient, dialogue, credits [V]

EXE tables (verified by decompilation and the data in `obj2_full.bin`):

| event | function | track(s) |
|---|---|---|
| main menu (start) | `main` 0x12D40 | **25** |
| flight: map/system/orbit/colony | `melee_play_menu_music` 0x30020 (from `interface_redraw` 0x147A0 on event 0x80) | `0xC15FC = {25,25,27,31}`; `rand & 3` → 25 (50 %), 27 (25 %), 31 (25 %) |
| race dialogue | `race_dialog_start` 0x56460 | `music_stop(-2)` + `0xDB780 + slot·0x11 + 1` (slot 10 = Human → **9**; `0xFFFF` — silence) |
| leaving a dialogue | `interface_pop` 0x146C0 → event 0x80 → 0x30020 | a random ambient again |
| credits | `FUN_00013ff0` 0x13FF0 | 2 s fade + 2 s of silence → **6** (Arilou, slot 0); ambient again at the end |
| combat (not implementable) | `melee_play_battle_music` 0x30060 | `0xC1604 = {29,30}`; network → 29; modem → stop |

- **Two "ambient melodies"**: 25 (76 notes, 56 BPM, programs 95/90/46) and 27 (80 BPM, 95/48); 31
  is the same piece as 27 (same program set, notes 31 ⊂ 27, longer notes), so by ear there are
  exactly two melodies. `rand & 3` yields 25 in 50 % of cases.
- Tracks **24, 26, 28** are never started in this build (all `music_play_with_trigger` call sites
  are accounted for — there are 5 of them); 26 is a cut melody; 1 is the theme of race slot 4; the
  battle table of this build is only `{29,30}`.
- Playback uses the authentic driver renders (`opl\driver\seq_NN_driver.wav`, 49 716 Hz, stereo,
  `loop count 0` — looping). Simulator: `Tools\game_sim\music.py`
  (`Music.menu/ensure_ambient/dialog/credits_begin/credits_play/end_credits`), sound through
  `winsound`, silent in `--shot`/`--selftest` (with the decisions logged).
- Check: `py Tools\game_sim\app.py --selftest` — menu 25 → ambient 25 (no restart) → dialogue of
  slot 10 → 9 → ambient 27 → credits 6 → ambient 31 after that; race tracks 0x00/0x0A/0x03 =
  (6, 9, ∅).
- Implemented in the simulator: `Tools\game_sim\music.py` + `dialog.py` — `music.dialog(race)` at
  the start of a conversation (slot 10 → **9**), `end_dialog()` → random ambient; check —
  `py Tools\game_sim\app.py --selftest` (27 of 27).
- **Voice-over of lines (N16).** `voice_map.csv` (slot hooks: 2/4/6/7/8/27; the rest — voice id =
  node id) → `voice_path` (a WAV from `STAR001.VOC`, `sc3_assets\voice` — 3592 files);
  `DialogSession._play_voice`: `winsound.PlaySound(SND_ASYNC)`, the music is **paused** for the
  duration of the line (`voice_seconds` from the RIFF header) and resumes in `tick()`. In
  `--shot`/`--selftest` it is silent (`voice_enabled = interactive`); the `--selftest` check is
  "line → WAV found" (for example Human node 1108 → `STAR001.1109.wav`).
