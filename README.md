# DABKE

An Arabic wedding keyboard for the M-VAVE FM-1. Free, open source, public beta.

![DABKE's home screen: the singer at his keyboard over the eight tracks](docs/card.png)

DABKE plays maqam scales with quarter tones on any note over dabke and shaabi rhythms: maqsum, baladi, saidi, dabke,
khaliji, chobi and more. Its voices are mijwiz, zurna, keyboard lead, violin, ney, accordion, strings, organ, buzuq,
oud, qanun, brass and square, with a drone, trills, glides and automatic ornaments. Lean on a key and the note bends. It
has eight tracks, each with its own sound: SEQ records a loop on the picked track, REC freezes its notes so they sound
on, and a step sequencer writes and locks steps. Every track but the drone's has its own arpeggio. The home page shows
the eight tracks as a list under the singer. Bass and backing come from the left hand, with delay, reverb, a wedding PA
and a master EQ. SAVE keeps whole jams in four places. An Akai MIDImix plugged into the FM-1's USB port works as its
mixer, a strip for each track.

ANSWER, on the EDIT page after the MIXER, answers what you play on the picked track with up to three more voices, each
one of DABKE's lead sounds or OFF. It is OFF as DABKE starts. On ON the voices answer each note you play there with that
note, as the maqam tunes it. On ARP each voice plays the notes you hold there as an arpeggio of its own, on the rhythm's
clock. Notes REC holds count as held. CHANCE sets how often the voices answer, DELAY how long after your note they come,
and ATTACK how slowly. They only take voices your own notes do not need, so your notes are never cut for them.

REC with ANSWER on ARP locks the answer to that track, whichever came first. The voices go on playing what REC holds
there whatever track you pick, and through PLAY's stop and return. PLAY's stop locks an answer that spells the picked
track's REC hold, so PLAY's return brings it back whatever track is picked then. After a jam load the answer locks to
the track picked in the jam, when REC holds notes there. With two locks the newest leads, and the older one leads again
once the newer one is let go. A lock ends when you let its notes go on its own track: REC there again, each of its lit
keys, or a short press of its REC ARM on the MIDImix. A drum sound put on the track ends it too, and a lock let go
never comes back. Clearing the track's loop keeps it: SEQ held a second, or REC ARM held a second on the MIDImix,
leaves the notes REC holds sounding, and the answer goes on with them.

Since 0.40 the rhythm's drums are made on the FM-1's second core, one block (0.73 ms) after the notes they play with.
The first core keeps the effects and the notes, and hands notes to the second core when the first is the busier of the
two. With the drums off the first core, far fewer notes stop early while the rhythm runs. When the second core is not
running, DABKE makes the drums on the first core, as earlier versions did.

Since 0.41 the keys' pressure is read as RAGA MEOW reads it: a press counts from a lighter touch, reaches all of
PRESSURE before the hardest press, and comes in and goes out smoothly. PRESSURE SENS (the ORNAMENTS page, row 4, K2)
sets how much press that takes, and a LEAN bar on the ORNAMENTS page shows how hard you press.

Since 0.42 a new loop is whole beats of the rhythm, from the beat nearest the SEQ press that starts it to the beat
nearest the one that closes it, and it plays as soon as it is closed. EDIT held with SEQ records a layer on top of a
loop (held a second: the last layer off), and LOOP SPEED (the EDIT page, SCENE row, K3) plays the picked track's loop at
HALF, NORMAL or DOUBLE speed against the same drums.

Since 0.43 POLY GLIDE (the SOUND page, row 7, K2) slides each new note of a POLY track in from the nearest one sounding.
Since 0.44 the arpeggio has a MAQAM order: the picked maqam's notes, up and down from the lowest key held. 0.45 fixes
faults in the arpeggio, the left hand and jam loading. 0.46 shows the battery on the home page. The manual's What changed
in 0.46 lists them all.

0.47 keeps the tempo when you change jams, gives the voice of a frozen plucked note back once it has faded out, and gets
stuck less often when it is installed through a USB hub.

Made by [STUDIOMORPHIK](https://studiomorphik.com).

## Install

The easiest way is the installer page, [studiomorphik.com/dabke/install](https://studiomorphik.com/dabke/install/):
open it in Chrome or Edge on a computer, with the FM-1 on USB. You can also download `dabke-X.Y.fwsc` from
[the releases](https://github.com/wissamsader/dabke/releases) and install it with any FM-1 installer that takes a
`.fwsc` package. To try it without an FM-1, [play it in your browser](https://studiomorphik.com/dabke/emu/).

The manual is at [studiomorphik.com/dabke/manual](https://studiomorphik.com/dabke/manual/) and in
[docs/MANUAL.md](docs/MANUAL.md).

To go back to another firmware, install it the same way. DABKE keeps its saves where 0.22 and older do not read
them: saves from 0.22 load whole in 0.47, but 0.22 does not see what 0.47 saves.

## Beta

This is a beta. It was tested on one FM-1, a unit with the newer flash chip (B36014). The package also accepts the
older chip (856014), which has not been tried yet.

Some other FM-1 firmwares keep their saves in the same part of the flash. After you install one of them, DABKE can
start fresh when you come back to it.

If something goes wrong, please open an [issue](https://github.com/wissamsader/dabke/issues): what you did, what
happened, and which DABKE version you installed.

## Build from source

DABKE is an app on [fm1-base](https://github.com/charlesvestal/fm1-base). The `base/` folder is a git submodule: fm1-base
at `f66ac4a` with a few additions, on the `dabke` branch of
[wissamsader/fm1-base](https://github.com/wissamsader/fm1-base/tree/dabke). Among them are `APP_UPDATE_SAVE` (the app
saves its unsaved work when an update starts), the emulator on a phone, `plat_lights_breath` and its own `bsp/`
submodule: felucca-bsp on the `dabke` branch of [wissamsader/felucca-bsp](https://github.com/wissamsader/felucca-bsp/tree/dabke),
with a few inline helpers and changes to its USB code and its update loader. With them `--release 0.47` builds the released package byte for byte.

    git clone --recursive https://github.com/wissamsader/dabke
    cd dabke
    python3 base/tools/build.py app --host            # the host simulator
    ./run_tests.sh                                    # its tests: every one must say ok
    python3 base/tools/build.py app --web             # the browser version (needs Emscripten): app/build/emu/
    python3 base/tools/build.py app --release 0.47    # the FM-1 package: app/build/dabke-0.47.fwsc

The FM-1 package needs JieLi's toolchain and AC79 SDK in a container; fm1-base's README explains the setup. The
simulator and its tests need only a C compiler and Python 3.

| Path | What |
| --- | --- |
| `app/app.c`, `app/app.h` | The panel: pages, knobs, tracks, recording, the step sequencer, saving, the MIDImix |
| `app/dabke.c`, `app/dabke.h` | The sound engine: voices, maqams, ornaments, the rhythm box, ANSWER, effects |
| `app/dabke_out.h` | The mix out, from the tracks through the effects to the output |
| `app/store_move.h` | The move of the saves into one pool at 0.25's first start |
| `app/dabke_rhythms.h` | The rhythms |
| `app/dabke_maqamat.h` | The maqamat, as their notes |
| `app/panel.c`, `app/scene.c` | The home screen and the singer's scenes |
| `app/words.tsv` | The screen reader's words |
| `app/tests/` | The simulator's tests |
| `app/fm1.toml` | Build settings, package identity (`FM-1_65`) and the text for firmware hubs |
| `docs/` | The manual and its pictures |
| `fmhub.json`, `firmware.json` | What firmware hubs show |

### Adding a maqam

The maqamat are in `app/dabke_maqamat.h`, one line each, written as their notes from the tonic:

    {"Rast", "C D Eh F G A Bh"},

The notes are the letters A to G, each with `b` for a flat, `#` for a sharp or `h` for a half flat (a quarter tone
flat), with one space between them. The first note is the tonic, where the MAQAM page puts the maqam. DABKE turns the
notes into its tuning when it starts. Put a new maqam at the end of the list, and never move or remove one above it:
saved songs keep their maqam by its place in the list. Then build the simulator and run the tests: `app/tests/maqam.txt`
fails on a note it cannot read or on two notes that fall on one key.

## Licence

DABKE is MPL-2.0 ([LICENSE](LICENSE)). Copyright (C) 2026 STUDIOMORPHIK. `app/app.c` and `app/app.h` began as fm1-base's
template, Copyright (C) 2026 Charles Vestal, MPL-2.0.

The FM-1 package also carries:

- fm1-base by Charles Vestal and felucca-bsp, from Felucca by Leo Kuroshita (Hügelton Instruments), MPL-2.0. See
  fm1-base's [LICENSING.md](https://github.com/charlesvestal/fm1-base/blob/main/LICENSING.md).
- Files from JieLi's AC79 SDK that every FM-1 package needs, Copyright (c) Zhuhai Jieli Technology Co., Ltd., Apache
  License 2.0 ([LICENSES/Apache-2.0.txt](LICENSES/Apache-2.0.txt)).
- Barlow Semi Condensed, drawn into the screen's text, Copyright The Barlow Project Authors, SIL Open Font License 1.1
  ([LICENSES/OFL-1.1-Barlow.txt](LICENSES/OFL-1.1-Barlow.txt)).

All of DABKE's sounds are made by its own code. It carries no samples.
