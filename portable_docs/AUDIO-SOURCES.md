# Where the sound comes from (P2)

A map of *what is reconstructed and what is our own choice*, so that a later
session does not look for "the original mixer" in a place where it never was.
Written before the code, updated with it.

## The four sources, in order of authority

1. **`../src` (the byte-exact reconstruction)** — the game's own audio module,
   `SC3.EXE` `0x64C50`-`0x66A5B`: `sound.c`, `sndslot.c`, `sndail.c`, `sndvol.c`,
   `sndfxvol.c`, `sndmus.c`, `sndvoice.c`, `sndfeed.c`, `sfxplay.c`,
   `musstart.c`, `vstream.c`.  Ported here nearly verbatim (see "deviations").
2. **`sc3analysis/decomp/sc3_decompiled.c`** — needed for the 12 functions that
   `../src` does **not** have (`0x78920`-`0x79340`): the `.VOC` bank directory,
   the RIFF reader and the two ADPCM decoders.  These are the only place they
   exist, so the decompilation *is* the source of truth for them.
3. **The player's own data**, read by address through `sc3_data`: the ADPCM step
   table, 256 bytes at `0xDD8A8` (verified with `tools/dump_va.py`), and the
   sound bank itself (`STAR001.VOC`, 3879 records).
4. **Independent references** used to check 2 and 3: `Tools/vox_extractor2/
   sc3devoc.py` (the archive reader and its decompressor), `Tools/sc3_formats/
   voice_extract.py`, `Tools/sc3_formats/voice_map.py`, and
   `src_portable/tools/audio_ref.py` (this port's own dump, which the self test
   compares against).  Two independent implementations agreeing is the test.

## What is *not* in `SC3.EXE` and therefore not reconstructed

The Miles AIL 3.03 runtime is linked into the image (`0x70A7B`-`0x78900`) but its
`AIL_*` entry points are **tracing wrappers**: increment a trace counter, print
the usage string, call `FUN_00080xxx`.  The sample engine itself — mixing,
volume and pan curves, resampling, the EOS timing — is not there at all: it
lives in the driver modules the game loads at run time, `AIL3DIG`
(`SBLASTER.DIG` 3 142 B, `IWAV.DIG`, …) and `AIL3MDI` (`OPL3.MDI`,
`ADLIB.MDI`, …).

The music is split differently (checked 2026-12-05): the **XMIDI sequencer is
in `SC3.EXE`** - the internals behind the wrappers, `0x81230`-`0x843D3`
(the 120 Hz service `0x82280`, the channel-message handler `0x81910`, the MDI
install `0x82B60`, `AIL_init/start/stop_sequence` `0x83520`/`0x838E0`/`0x83920`,
the volume calls `0x83B30`/`0x83C00`, the channel lock `0x840D0`/`0x84270`) - and
only the OPL register programming is in the `.MDI` file.  So the port now
*translates* the sequencer and *runs* the driver; see "the music" below.

Consequence, and the rule for this module:

| thing | status |
|---|---|
| the game's use of AIL (which call, with which arguments, which status bit) | **reconstructed** — from `../src` and the wrapper shapes |
| `status & 4` = "playing", `AIL_sample_buffer_ready` = `-1`/`0`/`1`, sample type 0/1/2/3 = 8/16-bit × mono/stereo, `loop_count 0` = endless | **reconstructed** — the game depends on exactly these |
| the mixing arithmetic (sum, clamp), the resampling (nearest neighbour), the volume and pan law (linear 0..127, centre = 64) | **ours**, a deliberate choice, not a reconstruction |

The port's contract is behaviour, not sample equality with a 1994 Sound Blaster
(`PORTING.md`, "the contract"), and P2 is done when the game's own calls do the
right thing — not when the waveform is bit-identical to DOS.

## Per-function map

`decomp` = has a body in `sc3analysis/decomp/sc3_decompiled.c`; `../src` = ported
from the reconstruction; `own` = written for the port.

| function (address) | where the truth comes from | in the port |
|---|---|---|
| `init_audio` 0x64C50, `shutdown_audio` 0x65390, `shutdown_music/sound`, `music_enable` 0x65440, `sound_enable` 0x65480, `voice_enable` 0x654C0 | `../src/sound.c` | `game_audio.c`, adapted: the INI keys have no port (`ini_get_fallback` is a stub), so the driver names come from the port's own defaults |
| `audio_slot_*` 0x65510-0x65930, `purge_*` | `../src/sndslot.c` | `game_audio.c` verbatim, minus the memory manager's purge hooks |
| `play_sfx` 0x66370, `music_play_with_trigger` 0x65A50, `music_start` 0x65B90, `music_stop` 0x65C90, `sfx_*` 0x66460-0x66700 | `../src` | `game_audio.c`; the sequences go to the music engine (below) |
| `voice_play` 0x65E60, `voice_stop` 0x660B0, `voice_play_blocking` 0x66130, `voice_stream_open/refill/feed` | `../src` | `game_audio.c`; the one busy-wait is adapted (see deviations) |
| `voice_is_enabled` (`../src/dlgeng.c`'s voice flag, image byte `0x0DA042`) | the image | `game_dialog.c` (`dialog_voice_enabled`), so the dialogue's voice branch is the byte's answer |
| AIL's XMIDI sequencer 0x81230-0x843D3 (MDI install, sequence API, the 120 Hz service, AIL's controllers 107-119, CC7 scaling, the note queue) | `SC3.EXE`'s own code (disassembly; the decomp as a reading aid) | `game_music_seq.c`, translated; checked by running the original (`tools/music_ref.py`) |
| `AIL_call_driver` 0x71003 / FUN_0007e037 (the driver ABI), `AIL_install_driver` FUN_0007e7e9, the MDI.INI parser FUN_0007e508 | `SC3.EXE` | `game_music_mdi.c` |
| the `.MDI` driver itself (OPL programming, timbre bank `SAMPLE.OPL`) | the user's game directory, **run**, not reconstructed | the real-mode interpreter `src/core/sc3_x86rm.c` (**ours**) |
| the OPL3 chip | — | Nuked-OPL3 (vendored, LGPL-2.1+, `src/third_party/nuked_opl3`) |
| the service clock, the register-write timing, the 49 716 Hz -> mixer-rate filter, the mono downmix, the pull voice | — | `game_music.c` (**ours**) |
| `music_bank_count/open/size/load_sequence/close` 0x78920-0x78B20 | decomp only | `game_audio_bank.c` |
| `adpcm_decoder_new/free` 0x78B40/0x78B9C, `adpcm_decode_stream` 0x78BE0, `adpcm_decode_block` 0x78F80 | decomp only + `sc3devoc.py` | `src/format/sc3_adpcm.c` |
| `riff_find_chunks` 0x791D0, `riff_setup_sample` 0x79250, `riff_duration_ms` 0x79340 | decomp only | `game_audio_bank.c` |
| the ADPCM step table, `0xDD8A8` (256 B) | the image, checked against `sc3devoc.TAB` | bound from `sc3_data`, `game_audio.c` |
| the `AIL_*` surface the game calls (30 entry points) | the wrapper shapes (arity, status bits) | `game_audio_ail.c` over `sc3_mixer` |
| the mixer, 8 voices, 8/16-bit, rate/pan/volume/loop/EOS | — | `src/core/sc3_mixer.c` (**ours**) |
| the platform's audio device (SDL3 / Win32 `waveOut` / null) | — | `src/platform/*` (**ours**) |

## Deviations from the original, and why

1. **The mixing math is ours.**  See above: AIL's engine is in the driver
   binaries.  Our mixer is loud enough, silent when it should be, and its
   numbers are pinned by the self test.
2. **No DPMI / no DOS memory.**  `ail_mem_alloc`, `dpmi_lock_region`,
   `ail_vmm_lock`, `ail_alloc_real`, `low_alloc`, `mem_set_purge` and the
   movable-memory handles of `../src/sndslot.c` existed to give AIL DMA-able
   low memory.  Nothing of that can be honest on Win32/SDL3, so samples are
   plain `malloc`ed blocks and `struct audio_slot.data` is a plain pointer.
3. **`init_audio` reads no INI.**  `../src` takes the MDI/DIG driver names, the
   I/O parameters and the `QUIET` flags from `LEGEND.INI` and installs a driver
   file with `AIL_install_*_driver_file`.  The port has no DIG driver to
   install; it opens the platform's device instead (the INI itself is ported now,
   `game_ini.c`, but the audio option keys are not applied to the device
   choice).  The *effects* of the INI keys are reproduced as constants (22050 Hz,
   mono, 8-bit preference, volumes 0x7F) and written down here.  The **MDI**
   driver is installed for real (2026-12-05): the path the shipped `LEGEND.INI`
   takes - no `MUSIC=` key, so `AIL_install_MDI_INI` - reads `MDI.INI` and runs
   the driver it names (game_music_mdi.c, "the music" below).
4. **`voice_stream_refill`'s busy-wait pumps instead of spinning.**
   `while (AIL_sample_buffer_ready(h) == -1);` in `../src` waits on the sound
   interrupt of a DOS driver.  In the port the buffers free when the mixer is
   rendered - by the backend's audio thread in a window, by `sc3_mixer_pump` in
   a headless run - so the wait sleeps (or pumps) once per turn.  Same behaviour,
   different clock.  With a device the turn fires the end-of-sample callbacks
   (`sc3_mixer_dispatch`) and sleeps 2 ms; it must not call the backend's
   `poll`, which would dispatch the window's mouse and key messages into an
   input nobody reads (it did until round 4: a click during a spoken line or a
   voiced movie was lost, KNOWN-ISSUES, round 4 bug 1).  Without a device the
   pump plays what the game clock moved since the last pump (at least 20 ms,
   at most 250 ms; `audio_pump_once`), so a spoken line lasts its own length on
   the clock - a fixed 20 ms per refill made
   the dialogue's head talk five times as long as the line.
5. **The dialogue's voice.**  The image's own voice flag (`0x0DA042` = 1) is
   read into `dialog_voice_enabled`, and a line is spoken when the race's
   dialog table gives it a voice hook (six of the races have one; the rest fall
   back to the answer node id) - the clips are sound-bank records, the same
   ones the game's own slot table names.  The original draws no text for a
   spoken line (the head speaks it); the port still draws the line unless
   `--voice` turns the voice on, so a headless run shows what it says.
6. **A voice line plays out instead of being cut.**  `voice_play_blocking`'s loop
   ends when the source runs dry, and the original then releases the sample
   handle at once - cutting the two buffers that are still queued (about 0.4 s of
   every line).  The port pumps the mixer until what is queued has played.  The
   line is the dialogue's own pause, so the only cost is that pause being the
   right length.
7. **The render runs on its own thread** (2026-12-05).  The Win32 backend feeds
   `waveOut` from a thread woken by the device's event (four buffers of 1024
   frames), the SDL3 one from the audio stream's callback.  Until then both were
   topped up from `poll`, and every wait of the game that did not poll starved
   the device (KNOWN-ISSUES A9).  `sc3_mixer_lock` serialises the render with the
   game's calls; the end-of-sample callbacks are queued by the render and fired
   on the game's thread (`sc3_mixer_dispatch`, from `poll`); a voice handle
   carries a generation, so a handle of an ended sound cannot touch the sound
   that reuses its slot.
8. **A dialogue line queues four buffers, not two** (2026-12-05,
   `ail_set_stream_depth`).  The refill (once per frame of the talking head)
   fills every free buffer.  The movies keep two: their picture is paced by the
   feed.

## The music: the original's chain, run in real time (2026-12-05)

`../src/musstart.c` hands the sequence to AIL and AIL plays it through the MDI
driver.  The port now does the same, with nothing rendered offline:

```
music_start (game_audio.c, ../src)  ->  AIL_*_sequence (game_audio_ail.c)
  -> game_music.c: the engine (a pull voice of sc3_mixer, under its lock)
       -> game_music_seq.c: SC3.EXE's AIL XMIDI sequencer, translated
            -> 0x502 "MIDI messages", CX = their count (the driver's buffer, DST+0x100)
       -> game_music_mdi.c: the .MDI of MDI.INI, run by src/core/sc3_x86rm.c
            -> OUT to the OPL ports -> Nuked-OPL3 (49 716 Hz)
       -> windowed-sinc filter (256 taps, cut-off 0.47 of the output rate) -> mono, mixer rate
```

**What comes from where.**
* The sequencer is a translation of `SC3.EXE` `0x81230`-`0x843D3` (the address
  of every function is in `game_music_seq.h`), with the MSS structure layouts
  (`MDI_DRIVER` 0x1D4 bytes, `SEQUENCE` 0x718) kept as named fields and the
  preferences SC3 runs with (`ail_preferences_defaults_reset` 0x7EB2B plus
  init_audio's `AIL_set_preference(0xD, 0x7F)`): a **120 Hz** service, 8
  sequences, default volume 127, bend range **2**.  It covers what the task
  list of AIL asks for: the note queue (32 notes, durations counted in
  services, note-offs as `0x8n` *before* the events of a service), loop count 0
  = for ever, `FF 2F` restarts after one idle service, `FF 51`/`FF 58` beat and
  bar, CC 107 mute, 108 callback prefix, 109 branch (RBRN), 110/111/112 channel
  lock/protect/voice protect, 114 bank, 115 indirect, 116/117 FOR/NEXT, 118
  clear beat/bar, 119 trigger, CC6 preceded by RPN 0, CC7 scaled by
  `sequence volume * master / 127^2` (0x81910), `AIL_set_sequence_volume`'s ramp
  (one step per `ms*1000/|delta|` microseconds, CC7 re-sent every eighth
  service - so a ramp that ends between two of them stays one step short, as in
  the original), `AIL_stop_sequence` undoing sustain/protect/lock, and the
  initial controllers of the install (`B0 72 00, C0 00, E0 00 40, B0 70 00,
  B0 01 00, B0 07 7F, B0 0A 40, B0 0B 7F, B0 40 00, B0 5B 28, B0 5D 00, B0 64 00,
  B0 65 00, B0 26 00, B0 06 02` per channel, one 0x502 per channel; 0x82B60).
* The driver is the user's own file, named by `MDI.INI` (`DRIVER`, `IO_ADDR`,
  `IRQ`, `DMA_*`, parsed as FUN_0007e508 does; `OPL3.MDI`, then `SBLASTER.MDI`
  when there is none).  The install is AIL's: `0x300`, `0x301` (DDT/DST),
  `"SAMPLE" + the driver's suffix` into DST+0x80, the I/O parameters into
  image+0x16 with the driver's defaults where MDI.INI says -1 (0x82A30),
  `0x304` (detect: the OPL timer test), `0x305`, `0x501` (the driver opens
  `SAMPLE.OPL` through INT 21h and keeps it open); each `AIL_init_sequence` copies
  the TIMB chunk (0x200 bytes) to DST+0x100 and calls `0x503`; the uninstall is
  `0x306`.  A driver that asks for its own timer (image+0x2E >= 1 after `0x300`)
  gets `0x302` at that rate on the same clock, before the sequencer's service
  (AIL's FUN_0007e418) - none of the game's FM drivers asks (SBLASTER.MDI writes
  -1 there), so that path is not compared with anything.
* Ours: the interpreter (`sc3_x86rm.c`: the 8086/80186 integer set, IN/OUT/INT
  to the host, an unknown opcode or a runaway stops the music with a message,
  never the game); the INT 21h file services; the OPL status port (a started,
  unmasked timer has expired by the next read); the port map (`base+8/+9`,
  `base+0..3`, `0x388..0x38B`, the high pair = OPL3 bank 1); the clock (the
  service runs every 49716/120 chip samples *of the mixer's sample clock*, not
  of the wall clock); the register writes reach the chip 2 samples apart
  (Nuked's `OPL3_WriteRegBuffered`, ~40 µs, close to the driver's own 6 + 42
  status reads per write) - which also makes a key-off/key-on pair of one
  service restart the attack, as on the chip; the filter and the mono downmix;
  and the pull voice, which ends one second after the last sequence stopped and
  the chip fell silent.

**How it is checked.**  `tools/music_ref.py` runs the *retail code* in unicorn:
`SC3.EXE`'s own AIL functions (32-bit, loaded with its fixups, with stubs only
for memory, timers, `AIL_delay` and the CRT `memmove`) joined at
`AIL_call_driver` to the retail `.MDI` (16-bit).  It writes the driver calls,
the MIDI messages of every 0x502 call and every OUT; `sc3_portable --music-regs
SEQ FILE` writes the same log from the port; `music_ref.py check` diffs them.
Results (2026-12-05, `build/port386/mus`):

| run | services | result |
|---|---|---|
| all 32 tracks of GM.XMI, SBLASTER.MDI (MDI.INI's), 260 s each - past every loop point | 31 200 each | **identical**, 4 160 … 241 684 OPL writes a track (track 22: 85 920) |
| track 22 with OPL3.MDI, ADLIB.MDI, SBPRO2.MDI, SBPRO1.MDI, 120 s | 14 400 | **identical** |
| track 22, `AIL_set_sequence_volume(0, 2000)` at 5 s | 2 400 | identical |
| track 0, master volume 40 then 127, then a 500 ms fade to 50 | 2 400 | identical |
| track 6, volume 0 then `AIL_stop_sequence` | 1 440 | identical |
| `music_ref.py synth`: AIL controllers 107-119, FOR/NEXT, channel lock, sysex, RBRN branch, time signature, looping; the 33rd note (queue overflow); loop count 2 | 360 … 2 400 | identical |

The self test (`test_music`) pins the first 240 services of track 22 on
SBLASTER.MDI (1 383 log lines, FNV-1a `0x2040A230`, the value of the retail
run), checks that the chip makes sound of it, the interpreter's basics, the
trigger and the end of a sequence of loop count 1.

**What the old harness got wrong** (`Tools/opl3/driver_render.py`, the WAV path
this replaces), found by the comparison: it passed the *byte* count in CX where
the driver's 0x502 loop (0x395A) and AIL (0x811E0) use the *message* count - each
call made the driver parse stale bytes as further messages, and the "bundled"
mode it abandoned for causing a "cacophony" was this, not the bundling (AIL does
send a whole service in one call); its initial controllers had the bend range
12 instead of 2 and no `B0 72 00` first; its `prepare` called `0x306` (the
driver's shut-down) after loading the timbres and never applied the register
writes of the initial controllers to the chip; and it ended notes with `9n xx 00`
in event order instead of `8n xx 00` from the queue before the service's events.

**What is not verified.**  The *sound*: the register stream is the retail
chain's, but the chip (Nuked), the write timing, the filter and the mixer are
not compared with a recording of the DOS build (DOSBox's OPL is another
emulation; a real card is the reference).  The level is Nuked's own, halved by
the mixer's centre pan like every other voice.  The service clock is exactly
120 Hz of samples (the PIT gave 120.0016).  `AIL_delay(3)` after a stop and
during the install only waits in DOS.  No DOS environment: the driver's
environment variable (DDT+0) and `AIL_get_IO_environment` (BLASTER) are not
consulted - the FM drivers name none, MDI.INI gives the port.  Drivers that do
not work: ADLIBG.MDI and ESFM.MDI fail their detection (they need their own
hardware, not an OPL3 status port), PAS/PASPLUS.MDI call INT 2Fh (MVSOUND.SYS);
the MIDI drivers (MPU-401, MT-32, AWE32) have no OPL at all - with any of these
the engine does not open and the game runs without music, as the original does
without a driver.  SBPRO1.MDI's two OPL2s are mapped onto the OPL3's two banks.
Triggers (CC 119) are delivered by `music_poll` on the game's thread (every
sequence call runs it) instead of in the timer interrupt; SC3 registers none and
GM.XMI has none.  CC 115 with no indirect array reads 0 where the original read
low memory; a status byte the sequencer cannot step over ends the sequence
where the original hangs.  GM.XMI itself uses only CC 1, 7, 10, 91, 93, 121, 123,
program, pitch bend and the metas 00/06/2F/51/58/59 - the rest of AIL's
controllers is checked on `music_ref.py synth`'s sequences only.

**Cost.**  Native (Apple M-series, `-O2`): 60 s of music in 0.74 s of CPU,
**1.2 % of one core**, nearly all of it Nuked at 49 716 Hz; the sequencer and the
driver alone 0.03 %.  A run without a device (headless, or a virtual mixer)
installs the driver and sequences the music when the mixer is pumped, but never
runs the chip; a headless `--play` does not pump the mixer at all.  Measured
under qemu: `--play --menu-choice 1` costs 1.49 s for 100 frames and 3.17-3.25 s
for 1 200 with the driver, 1.35 s and 3.00-3.06 s without any `.MDI` - a constant
~0.13 s (loading and installing the driver, the first track's timbres), nothing
per frame.
Under the i386 Docker image (qemu) the same 60 s cost 8.3 s.

**Tools.**
```
py tools/music_ref.py ref 22 ref.txt --seconds 60          # the retail chain's log
sc3_portable --music-regs 22 port.txt --seconds 60 --game-dir <game>
py tools/music_ref.py check 22 --port <sc3_portable> --port-args "--game-dir <game>"
py tools/music_ref.py synth <dir>; ... ref 0 out.txt --xmi <dir>/controllers.xmi
py tools/music_ref.py opcodes                              # the instructions the drivers use
sc3_portable --audio --music 22 --seconds 20 --wav out.wav --backend null ...
```

> **Provenance.**  Until this date the music was a WAV rendered by
> `Tools/opl3/driver_render.py`, an earlier research harness (KNOWN-ISSUES A3.3).  None of
> it is used now: the sequencer comes from `SC3.EXE`, the driver is the user's
> file, and `tools/music_ref.py` checks the port against both *run*, not against
> the old Python.  `Tools/opl3/` stays as a cross-check only.

## What the ADPCM decoder cost, and where it differs from the reference

The decompiled `adpcm_decode_block` keeps `t1` (the previous table value, used
by the catch-up rule that nudges the previous output by half a step) **local to
each frame**: `t0 = 0; t1 = 0;` sit before its sample loop.  Carrying `t1` over
from the frame before changes 14 samples of record 929, 486 of record 1 and 87
of 3698 - which is exactly how the difference from `sc3devoc.py` was found, and
why the self test pins the FNV-1a hash of four decoded records instead of a
length.  Two other facts worth keeping: the record's first word is *both* the
format (0 = PCM, 32 = ADPCM) and the frame length, and opcode `0x00..0x0F`
(kind 0) has no bit width at all - the original's path there is undefined
(Ghidra drops it as unreachable) and the reference rejects the stream, so the
port stops decoding instead of inventing a width.
