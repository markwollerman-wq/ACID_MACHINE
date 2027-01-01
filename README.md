# WOLLER // ACID MID (VST3 / AU)

Acid riff generator as a plugin. Pick a key, a groove and a length; it makes **10 riffs**, arranges them (flat, sparse to full, the 4-2-2 riser), plays them on a built-in **303**, and you drag the MIDI straight onto a track in Ableton.

Built from the `acid_mid.py` script: the same four grooves, the step-sequencer riser and the one-shot (`_OS`) teasers.

## Build (GitHub, same as Ground Shake)

1. Upload `Source`, `Tools`, `CMakeLists.txt`, `README.md`, `screenshot.png` and `.github/workflows/build.yml` to a new GitHub repo.
2. Actions → the **Build plugin** job runs on every push. Download the artifact **AcidMid-macOS**.
3. Unzip `AcidMid-VST3-mac.zip`, put **Acid Mid.vst3** in `~/Library/Audio/Plug-Ins/VST3/`, then in Terminal:

       xattr -cr ~/Library/Audio/Plug-Ins/VST3/"Acid Mid.vst3"

   (AU: `AcidMid-AU-mac.zip` → `~/Library/Audio/Plug-Ins/Components/`, same `xattr` command on `"Acid Mid.component"`.)
4. Ableton: Settings → Plug-Ins → hold Option, **Rescan**. It's an instrument: **WOLLER → Acid Mid**. Put it on a MIDI track.

## Use it

| Part | What it does |
|---|---|
| **KEY** | Root plus MINOR / MAJOR. Changing it moves the 10 riffs you have into the new key. BPM follows Ableton. |
| **LENGTH** | 4 to 256 bars. With RISE on, the riser is the last 8 bars; at 8 bars the whole thing is the riser. |
| **GROOVE** | 1/8 rock'n'roll acid, 1/16 pluck chords, 1/16 acid line (KI/KI style), 1/16 loops (root hammered, odd notes, gallop or octave jumps). |
| **FROM SCRATCH / CLONE** | Clone keeps a MIDI file's rhythm and puts it in your key. Drop a .mid anywhere on the plugin or press LOAD MIDI. Card 1 is always the exact copy; **VARIATION** sets how far cards 2-10 drift (up to 50%: notes only; above: rhythm too). |
| **GENERATE** | 10 new riffs. LOCKed cards stay. |
| **SHAPE** | FLAT = full acid all the way. BUILD = sparse, then half, then full. INTRO = one stab every 4 bars, then every 2, then every bar, filling the length you set. |
| **DENSITY** (BUILD) | How much of the build is sparse vs full. All the way up = full from bar 1. |
| **PATTERN** (INTRO) | The same knob: low = longer on stabs every 4 bars, middle = about equal stab counts (4x5 - 2x5 - 1x5 at 35 bars), high = every-bar stabs sooner. It always fills LENGTH (minus the riser). The readout shows the counts. |
| **Arrangement strip** | The sections in colour (blue sparse, yellow half, red full, purple stabs, green riser). Drag the white borders: in BUILD they set where each section starts (drag the half section to nothing to go straight from sparse to full); in INTRO they change how many stabs each stage gets (whole 4-bar and 2-bar steps). |
| **RISE + LIFT** | Last 8 bars = 4 home, 2 up, 2 up again, the last bar rolls. LIFT: KI/KI (+2 +5), ROCK (+5 +7), HALF (+1 +2), OCTAVE. The riser plays at the density of the section before it (on its own, DENSITY decides: low = a sparse riser with a pickup roll in bar 8). |
| **ACCENTS** | 0 = every note the same velocity, 50% = like the script, 100% = extra squelch. |
| **PEDAL** | Rock'n'roll pedal point: the riff keeps snapping back to the root. Also gives the SS-PEDAL bass file (home note on the offbeat 8ths): PLAY PEDAL / DRAG PEDAL. |
| **Cards** | PLAY / PLAY OS (the teaser), LOCK, DRAG MIDI / DRAG OS (drag onto a track), SAVE (writes the riff and its _OS teaser, same ID, to Music/WOLLER Acid Mid). |
| **PAST FILES** | Everything in Music/WOLLER Acid Mid. PLAY, CLONE (use as the clone source), DRAG. Drop old .mid files (like the script's) on this panel to add them. |
| **303 PREVIEW** | Cutoff, resonance, env mod, decay, drive, volume, saw or SQUARE. Slides (overlapping notes) glide. |

Preview: with Ableton stopped it loops on its own clock at the project tempo; with Ableton playing it locks to the song's bars. The plugin also sends the notes as MIDI out.

## Recipes

- **Like RY GLYPH 003** (root hammered, gallop drops, an odd note every other bar): G# minor, 1/16 loops, 8 bars, FLAT, RISE off, ACCENTS 0.
- **Like the SS-08 _OS teaser** (one chord burst per bar, stepping up, pickup in bar 8): G minor, 1/16 pluck chords, 8 bars, BUILD, DENSITY all the way down, RISE on, KI/KI.
- **8 bars of teaser, then the loop:** 16 bars, BUILD, drag the borders to sparse 1-8, full 9-16.
- **Stab intro 4x5 - 2x5 - 1x5:** 35 bars, SHAPE INTRO, PATTERN in the middle. Add RISE (43 bars) to end on a sparse riser.

## Files

`Source/AcidEngine.*` the riff engine (port of the script + arranging, pedal, clone) · `Source/Synth303.h` the preview synth · `Source/PluginProcessor.*` playback, files, state · `Source/PluginEditor.*` the interface · `Tools/` test tools (`-DAM_BUILD_TESTS=ON`).
