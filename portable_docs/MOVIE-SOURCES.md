# Where the movies come from (P3)

The `.Q` films of Star Control 3: the story's message beats, the talking heads of
the dialogue, the intro playlists.  Short version of what is reconstructed and
what is the port's own choice, next to `AUDIO-SOURCES.md` for the sound.

## The four sources

1. **`Tools/sc3_formats/q_decode.py`** - the frame decoder *is* this port's model.
   It is a port of the game's own `q_frame_decode` (0x75E60, 2 846 bytes of
   unrolled FSM) checked byte for byte against that code running under the Ghidra
   emulator (`SC3_analysis/ghidra_scripts/QOracle.java`): 129 frames of five
   files.  `src/format/sc3_qvideo.c` is a port of *that* Python, which is why it
   can be trusted at all.
2. **`sc3analysis/notes/video.md`** - the format analysis: the 26-byte header,
   the chunk opcodes, the 4x4 cells, the cell counter, the pattern table.
3. **`../src/qmovie.c`** - the player: `q_movie_open`, `q_movie_render_frame`
   (the chunk stream and where a frame is shown), `q_frame_commit`, the timing,
   the viewport.  `src/game/game_movie.c` is its port.
4. **`../src/msgshow.c`** - `sub_013ba0` (play a movie to the end with a sound),
   `show_message_by_id` (the 24-entry message table), the two fades
   (`sub_013cb0`/`sub_013cf0`); and `../src/dlgclip.c`'s `dialog_clip_*`.

## Deviations, and why

1. **The whole file lives in memory.**  The original reads through a 32 KB block
   buffer and has a separate "in memory" mode for the intros; the port reads the
   file once (at most 10 MB) and walks the chunks in the buffer.  The chunk
   stream *is* the format, so the behaviour is the same and `op 10` (the 32 KB
   block marker) is simply skipped.
2. **No lag estimation in the pacing.**  `q_movie_sync_frame` measures its own
   lateness and sleeps the difference; the port asks the platform (`ticks_ms` /
   `sleep_ms`) for the same pace, with a bounded loop so a backend whose sleep
   does not move the clock (the null one) cannot spin.
3. **The palette fade-in is the driver's.**  The original presents the frame
   twice (blank, then the palette) to fade in; the port writes the palette into
   `palette_lut` and the backend presents once per frame.
4. **`detect_performance_mode` answers "not a slow machine".**  It reads a
   LEGEND.INI key (the INI is ported now, but the movie module still takes the
   fallback) and otherwise times ten frames of a movie; a modern PC is never
   "slow", and the flag only chooses between the movie's own voice-over and the
   bank's 8-bit one.
5. **The dialogue's clips are off by default.**  `dialog_clip_enabled` starts 0
   so a headless walk does not decode a movie per line; `--play` turns them on
   (`dialog_set_clips(1)`), as a real game session would.
6. **The `.Q` assets are found in a `Q` subdirectory.**  The CD puts them in
   `Q\` (LEGEND.INI's `QDATA`); the port reads the INI but does not apply its
   path keys, so the asset layer looks for a kind-4 file both in the data
   directory and in its `Q` subdirectory.

## What is *not* here

* **The soundtrack plays only when the voice is on.**  A `.Q` movie carries its
  own RIFF/WAVE (`op 8` + 4 410-byte PCM chunks, `op 0`); the port feeds those
  into the same streaming sample the voice-over uses (`game_audio.c`), so a movie
  is silent when `voice_enabled()` is 0 - which is also what the original does
  when the voice is off.
* **The intro playlists are not driven by the port's own start-up.**  `main`
  0x12D40 (923 -> 924 -> 925) and `FUN_00010320`'s six movies (905, 901, 903,
  906, 902, 904) are the original's; the port plays any of them on request
  (`--movie N`) and the story's messages through `show_message_by_id`, which is
  the part the plot needed.
* **`op 3`/`op 4`** (a frame with a sub-rectangle) never occur in the CD's 519
  files (checked by `q_decode.py scan`), so the port decodes them as plain frames
  and says so.
