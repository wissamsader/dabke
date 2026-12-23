# DABKE

DABKE is a free firmware for the M-VAVE FM-1 that makes it an Arabic wedding keyboard. It has lead voices with quarter tones on any note, a drone, bass and backing from the left hand, and a rhythm box of darbuka, tabl, riq, daf, sagat, kick and claps. Eight tracks loop or freeze what you play, ANSWER adds up to three voices that answer you, SAVE keeps whole jams, and an Akai MIDImix can work as its mixer.

**Status.** This is version 1.0, free firmware from STUDIOMORPHIK. It has been tested on one FM-1.

**New in 1.0.** Changing jams keeps the tempo you are playing. A frozen oud, qanun or buzuq note gives its voice back once it has faded out, so your other notes are cut less often. Installing over USB gets stuck less often. See What changed in 1.0, below.

**New in 0.46.** Loops are whole beats and play as soon as you close them, with layers on top and a LOOP SPEED. POLY GLIDE slides the notes of a POLY track. The arpeggio can walk the maqam you picked. The home page shows the battery. Several faults are fixed, most of them in the arpeggio and in loading jams. See What changed in 0.46, below.

**New in 0.41.** A key's pressure counts from a lighter touch, gives all of PRESSURE before the hardest press, and comes in and goes out smoothly. PRESSURE SENS (the ORNAMENTS page, row 4, K2) sets how much press that takes, and the LEAN bar on the ORNAMENTS page shows how hard you press. See What changed in 0.41, below.

**New in 0.40.** The rhythm's drums are made on the FM-1's second core, so many more of your notes fit while the rhythm runs. A locked answer stays with its track in more cases: through PLAY when REC came before ARP, and through a cleared loop. After a jam load it locks to the track picked in the jam. See What changed in 0.40, below.

**New in 0.38.** The home page is the singer at a keyboard over a list of the eight tracks. ANSWER answers what you play with up to three voices. SAVE keeps whole jams in four places, and your jams can go to a file over USB. Each track has its own arpeggio, and the EFFECTS page starts with the picked track's SENDS, TONE and MOVE. If you played 0.22, read What changed in 0.38, below: SAVE, REC and the MIDImix's knobs work differently now.

![The home page with the rhythm running: the singer at his keyboard, the eight tracks listed under him, the rhythm's name at the bottom](img/screen-home.png "The home page, the rhythm running")

---

## What changed in 1.0

1.0 loads what 0.46 and 0.47 saved as it is. 0.47 came out the same day and is the same firmware under another number.

| Part | In 0.46 | In 1.0 |
| --- | --- | --- |
| Changing jams | A place, L or NEW came at its own tempo, so the rhythm jumped | It plays at the tempo you were playing. The place itself keeps its own tempo. Before any rhythm has played since the FM-1 was switched on, a jam still comes at its own |
| Frozen strings | An OUD, QANUN or BUZUQ note held by REC kept one of the 16 voices after it had faded out, and other notes were cut for it | It gives the voice back two seconds after it has gone silent. It stays frozen, and PLAY brings it back |
| Installing | When the FM-1 left for an install, a USB hub could get stuck and the install stayed at 0% | DABKE leaves the USB cleanly, and its update mode connects again by itself if the computer missed it. The step from 0.46 to 1.0 still leaves with 0.46's code |
| Keys, knobs | With KEY TOUCH on PLAIN and PRESSURE on NOTHING, they waited a little each time MASTER was read | They no longer wait for it |

---

## What changed in 0.46

0.42 to 0.45 were never released here, so this is everything since 0.41. 0.46 loads what 0.41 saved as it is. Your old loops play as they did, POLY GLIDE is OFF and every loop's speed is NORMAL until you change them.

| Part | In 0.41 | In 0.46 |
| --- | --- | --- |
| A new loop's length | Whole bars, and it waited for the next bar to play | Whole beats, from the beat nearest your first SEQ press to the beat nearest the second: 3, 5 or 7 beats work as well as whole bars. It plays as soon as you close it |
| Layers | A loop could not be recorded over with SEQ | EDIT held with SEQ records a layer on top. EDIT held and SEQ held a second takes the last layer off |
| LOOP SPEED | No such knob | The EDIT page, SCENE row, K3: HALF, NORMAL or DOUBLE for the picked track's loop. The drums keep their tempo |
| POLY GLIDE | Only a lead sound's notes slid on POLY | The SOUND page, row 7, K2: each new note of a POLY track slides in from the nearest one sounding, on any note sound |
| ARP ORDER | Nine orders | A tenth, MAQAM: the notes of the maqam you picked, up and down from the lowest key held |
| Battery | Not shown | On the home page, small and grey, beside the dots |
| The arpeggio | A note could hang when the rhythm stopped or started under it. A key you held over a frozen arpeggio was cut. ARP LENGTH on TIED cut a repeated note short | Fixed |
| Sounds and the left hand | After a sound change on a frozen track, keys could stay on. A left key held while LEFT KEYS turned to BASS never ended | Fixed |
| Loading a jam | A heavy jam loaded with the rhythm running could lose its rhythm's start. With the MIDImix's master fader down, a load jumped to full level. The jam in L could be lost if the FM-1 was switched off right after loading L | Fixed |

---

## What changed in 0.41

0.41 changes how a key's pressure is read, and adds PRESSURE SENS and the LEAN bar. Everything else is as in 0.40: with no press, or with PRESSURE on NOTHING, DABKE sounds as 0.40 did. 0.41 loads what 0.40 saved as it is, with PRESSURE SENS at +2, and PRESSURE stays as you set it.

| Part | In 0.40 | In 0.41 |
| --- | --- | --- |
| How hard to press | A press counted from a firmer touch, and all of PRESSURE came only with the hardest press | A press counts from a lighter touch, and all of PRESSURE comes before the hardest press |
| Starting and letting go | PRESSURE came in with a small jump, and was gone a few hundredths of a second after you eased off | It comes in from nothing and goes out smoothly, also when your press moves from one track to another (LEFT KEYS on SPLIT or BASS) |
| PRESSURE SENS | No such knob | The ORNAMENTS page, row 4, K2: -5 to +5, +2 as DABKE starts. Higher needs less press. A load or NEW leaves it as it is |
| LEAN bar | None | At the right of the ORNAMENTS page's pictures, on all four rows: it fills red from the bottom as you press |

---

## What changed in 0.40

The rhythm's drums are made on the FM-1's second core, and a locked answer stays with its track in more cases. 0.39 was not released on its own: its changes are part of 0.40. Everything else is as in 0.38, and so are the saves.

| Part | In 0.38 | In 0.40 |
| --- | --- | --- |
| Drums | Made on the first core, with the effects | Made on the second core, 0.73 ms after the notes. The first core has more room for your notes, so with the rhythm running far fewer of them stop early |
| ANSWER lock and PLAY | REC first and ARP after, then PLAY's stop and PLAY's return with another track picked: the answer went quiet | PLAY's stop locks the answer to the picked track whose REC hold it spells, and PLAY's return brings it back whatever track is picked then |
| A lock let go | A lock let go while ANSWER was not on ARP (each of its lit keys, or a drum sound on its track) could come back with the next REC there | It is gone for good |
| Jam load | The answer could lock to the track picked before the load | It locks to the track picked in the jam |
| Clearing a loop | SEQ held a second, or REC ARM held a second on the MIDImix, ended the lock | The lock stays, with the notes REC holds there. A short press of REC ARM still lets the notes go and ends it |
| ANSWER's arpeggio voice | With all 16 voices in use, your next note took it | Your own notes give way first, one you let go before one you hold, so the answer's arpeggio plays on |

---

## What changed in 0.38

The home page is the singer at a keyboard over a list of the eight tracks. ANSWER answers what you play, SAVE keeps whole jams, each track has its own arpeggio, and the EFFECTS page starts with the picked track's own rows. Everything else is as in 0.22. Everything 0.22 saved loads whole and sounds as it did, the reverb a little more present (see Saving).

| Part | In 0.22 | In 0.38 |
| --- | --- | --- |
| Home page | The scene over lanes of steps, one a track | The singer at a keyboard over a list of the eight tracks. Each line shows the track's sound and what it does, as LOOP, FROZEN, MUTED or RECORDING, and the picked track's line is on red. The steps are in the step view: hold EDIT a second |
| STAGE | The singer on a carpet, clapping, a mic on a stand | The singer plays a keyboard: its keys are the FM-1's, lit as you play them |
| ANSWER | None | On the EDIT page after the MIXER: up to three voices, each one of DABKE's lead sounds or OFF, answer the notes you play on the picked track (ON) or play arpeggios of the notes you hold (ARP), with CHANCE, DELAY and ATTACK. They never cut your notes |
| ANSWER lock | None | REC with ANSWER on ARP locks the answer to that track, whichever came first, REC or ARP. It plays on whatever track you pick, and through PLAY's stop and return. Of two locks the newest leads, and the older one leads again when it is let go. It ends when you let its notes go on its own track. PLAY's return takes over no lock: a lock forms there only when there is none at all |
| SAVE | It kept the picked track's sound as a MY SOUND, on KEEP THE SOUND | It keeps the whole jam in one of four places. L holds the jam you left at the last load or NEW, and NEW starts a clean one. KEEP THE SOUND is gone, and the MY SOUNDs you kept stay on every track's list |
| Backup | None | Your jams go to a file on a computer and back, over USB |
| Arpeggio | One arpeggio for the lead sounds, its settings shared | Each track has its own, with its own settings, on any note sound, and several can play at once. ARP SPEED changed while it plays keeps time |
| Freezing | A key on a frozen track moved its note there, or was frozen too | A key plays on top of what the track holds and ends with its key. Keys held when you press REC join the hold |
| PLAY | LEGATO, MONO and POLY on the lead sounds | On every note sound played from keys: the left hand, the bass line and a drone sound on another track too |
| ATTACK | BUZUQ, OUD and QANUN were plucked at once | They follow it: up to 30 ms the pluck stays sharp, from 100 ms it fades in fully |
| EFFECTS page | Row 1: the song's delay and reverb. The SENDS row had SPACE | Rows 1 to 3 are the picked track's: SENDS (DELAY SEND, REVERB SEND, CHORUS, DRIVE), TONE (LOW, MID, HIGH, CUTOFF) and MOVE (PAN, CHOP SPEED, CHOP DEPTH). The song's rows follow, their titles starting with ALL TRACKS. SPACE is gone |
| Names | FILTER and BASS | CUTOFF and LOW |
| Reverb | One hall | The ALL TRACKS REVERB row: ROOM, HALL or TEMPLE, with SIZE, DAMP and PRE |
| MIDImix | Knobs PITCH, FILTER and CHORUS. SOLO tapped: the EFFECTS layer. BANK: the picked track's sound | SOLO steps the knobs through four layers: SOUND, SENDS, MOVE and EQ. SOLO held with a MUTE solos that track. REC ARM held a second clears its track. BANK: the sound of the strip touched last |
| MIXER | FX took out the sends, BASS and CHORUS | FX takes out the sends, CHORUS, DRIVE, LOW, MID and HIGH |
| DRUM | The EDIT page's DRUM set the drum a tapped step gets | You hear each drum it lands on, and in step mode the white keys show that drum's steps: a tap adds or takes away that drum alone |
| Notes | Up to 16, the oldest stopping for the newest when the FM-1 was busy | Up to 16, played on both of the FM-1's cores. When it is busy, a note you let go fades out first, and the parts that play by themselves go last |
| Saves | 0.22 read what 0.21 and the versions before it saved | 0.38 reads what 0.22 saved, whole. 0.22 and the versions before it do not read what 0.38 saves |

---

## What changed in 0.22

Each track's delay is its own, a lead sound's loop and arpeggio follow its PLAY, and a track's sound never changes the song's effects. Everything else is as in 0.21. Everything 0.21 saved loads whole, with its own sends and mixes (see Saving).

| Part | In 0.21 | In 0.22 |
| --- | --- | --- |
| Loops | A lead sound's loop played as recorded, whatever its PLAY said | A lead sound's loop plays as its PLAY says. LEGATO: one note at a time, moving to the next with no new attack. MONO: one note at a time, each note struck. POLY: as recorded |
| Arpeggio | It played every sound as POLY: on LEGATO or MONO its notes rang into each other | It plays as its track's PLAY says: one note at a time on LEGATO and MONO, sliding from note to note on LEGATO. The CHORD order keeps its chords |
| Delay | The DELAY SENDs of tracks 1 to 3 started at 100, those of tracks 5 to 8 at 30, and the EFFECTS page's DELAY at 0, so DELAY turned all of them at once | Every track's DELAY SEND starts at 0, and the DELAY MIX at 30. A track's DELAY SEND turned up puts that track alone in the delay |
| Reverb | The REVERB SENDs of tracks 1 to 3 started at 100, those of tracks 5 to 8 at 30, and the REVERB at 25 | Tracks 1 to 3 start at 40, track 4 at 0, tracks 5 to 8 at 12, and the REVERB MIX at 60. Each track's REVERB SEND counts, and a new song's reverb is about as before |
| EFFECTS page | Row 1: DELAY, DELAY TIME, REPEATS, REVERB | Row 1: DELAY TIME, REPEATS, DELAY MIX, REVERB MIX, the whole song's delay and reverb |
| Sounds | A ready sound or a MY SOUND picked on track 1 brought its effects: WEDDING ZURNA its PA, CASSETTE MIJWIZ its tape, SHAABI LEAD its echo | A track's sound never changes the song's effects, on track 1 too |
| ARP | Held, it showed its panel, and let go with nothing turned, it switched the arpeggio on or off | A tap switches it on or off. Held 0.4 s, it shows its panel, and letting go changes nothing |
| ARP panel | Second row: PATTERN, REPEAT, SWING, LATCH | Second row: LATCH, PATTERN, REPEAT, SWING. The SOUND page's row 6 is as it was |
| Home page | Row 3, PLAYING, turned track 1's sound while a track with no lead sound was picked | There it shows `--`, and a knob turned says ONLY ON A LEAD SOUND and changes nothing |
| Freezing | A key on a frozen track that plays one note at a time moved the note there at once | On LEGATO it slides there with the sound's GLIDE, and back to a key still down when you let go of the newest |
| SAVE | HOME on KEEP THE SOUND left it, back to the page it was opened from | HOME on KEEP THE SOUND opens the home page |
| Saving | Saved a few seconds after a change in a quiet moment, and a minute after it even while frozen notes sounded | Your settings are saved only when nothing sounds (no note, no frozen track, no rhythm, the sound faded out), so a save never interrupts the sound. Changes made while frozen notes play are saved once they stop |

---

## Contents

1. Install
2. The panel
3. The home page
4. The eight tracks
5. Sounds
6. Maqam and quarter tones
7. Rhythms and tempo
8. The left hand, bass and backing
9. The drone
10. Velocity and key pressure
11. Loops (SEQ)
12. Steps and locks
13. Freezing (REC)
14. PLAY
15. The arpeggio
16. ANSWER
17. Saving
18. The SOUND page
19. The ORNAMENTS page
20. The EFFECTS page
21. The RHYTHM page
22. The EDIT page and the MIXER
23. The Akai MIDImix
24. MIDI and USB audio
25. Troubleshooting
26. Credits

---

## 1. Install

DABKE installs from the browser, with Chrome or Edge on a computer. Connect the FM-1 by USB, open the [DABKE installer](https://studiomorphik.com/dabke/install/) and follow its steps. The browser asks once to allow MIDI: allow it. Keep the cable in while it writes.

You can also install `dabke-1.0.fwsc` with any FM-1 installer that takes a `.fwsc` package. To try DABKE first, the site's Emulator page runs it in your browser.

To go back to another firmware, install that one the same way. When an installer starts writing over USB while DABKE runs, DABKE first saves anything it had not saved yet. When you install DABKE again, it goes on where you left it: its saves stay in the flash, unless the other firmware wrote over them (see below). To begin again from DABKE's first start instead, hold SAVE while you switch the FM-1 on (see Start fresh, in Saving). To keep your jams safe on a computer, back them up over USB first (see Back up over USB, in Saving).

DABKE 1.0 loads what 0.22 saved, whole, and what the versions before it saved, as 0.22 did (see From 0.22, in Saving). At its first start after one of them it moves its saves into a new form, and 0.22 and the versions before it do not read what 1.0 saves: put one of them back and it may start as on its first start.

> Some other FM-1 firmwares keep their saves in the same part of the flash as DABKE. After you install one of them, DABKE can start fresh when you come back to it, as on its first start.

---

## 2. The panel

| Control | What it does in DABKE |
| --- | --- |
| Keys | The 27 keys, F3 to G5, play the picked track (see The eight tracks). With track 1 picked, the twelve lowest play as LEFT KEYS sets them, outside step mode. In step mode the white keys are the steps. |
| HOME | The home page (in step mode, the step view). Again: its next row of four knobs. |
| SEL, tapped | The MAQAM page, from any page. On it, SEL again: its next row. |
| SEL, held | With one of the first eight white keys, F3 to F4: that track is picked, on any page. With the ninth, G4, or any above it: the background, for the EFFECTS page and the MIXER. The key plays nothing. |
| ENV | The SOUND page. Again: its next row. |
| LFO | The ORNAMENTS page. Again: its next row. |
| GLO | The RHYTHM page. Again: its next row. |
| FX, tapped | The EFFECTS page. On it, FX again: its next row, when you let go. |
| FX, held a second | On the EFFECTS page: the row shown goes back to its start values. |
| EDIT, tapped | The EDIT page: the steps' settings, the scene, the MIXER and ANSWER. Again: its next row. |
| EDIT, held a second | Step mode on or off: the white keys are the picked track's steps. |
| EDIT, with a key | Hold EDIT and press a key: that note a quarter tone flat, or back. In step mode, EDIT with a step held: that step's locks go. |
| REC | Freezes the picked track: its notes sound on without the keys. On a frozen track with keys of it down: they join the hold. Again, with no key down: everything is let go (see Freezing). |
| SEQ, tapped | The picked track's loop: it records, closes and plays, stops, plays again (see Loops). |
| SEQ, held a second | The picked track's loop cleared. |
| EDIT held, SEQ tapped | A layer recorded on top of the picked track's loop. SEQ held a second instead: the last layer off. |
| PLAY | Stops everything that sounds. Again: it all comes back. With nothing to bring back: the rhythm starts. While the rhythm runs, held 0.4 s: a fill-in (see PLAY). On KEEP THE JAM: loads the place picked. |
| ARP | Tap it: the picked track's arpeggio on or off. Hold it 0.4 s: the arpeggio's panel, and letting go changes nothing. |
| SAVE | KEEP THE JAM: keeps the whole jam in one of four places, or loads one (see Saving). |
| SELECT | On the home page: the picked track's sound. On the RHYTHM page: the rhythm. On the MAQAM page: the maqam, or on its TUNING row the note to tune. On KEEP THE JAM: the place. On any other page: the rows. |
| PRESET | The rhythm. |
| ALGO | The tempo, 2 beats a minute a click. |
| OCT- · OCT+ | The octave, from -3 to +3. In step mode: the page of steps before or after. |
| K1 to K4 | The four knobs of the row shown. |
| MASTER | The volume. |

The button of the page you are on is lit. PLAY is green while anything sounds. REC is lit while the picked track is frozen. SEQ is lit while the picked track's loop records, and at a second level while it plays. ARP is lit while the picked track's arpeggio is on. EDIT is lit while you hold it, and at a second level in step mode.

After most actions, a short message takes the place of the top line for a moment, for example TRACK 3: LEFT HAND STRINGS.

---

## 3. The home page

![A jam on the home page: track 1 with LOOP on its red line, track 3 FROZEN, track 7 MUTED, the rhythm running](img/home-jam.png "A jam: each track's line says what it does")

The home page shows the singer at his keyboard over a list of the eight tracks. Its four knobs work on the picked track, in three rows. K1 to K4 turn the row shown. HOME again shows the next row, and the screen says which, as in HOME: MIX.

| Row | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| 1 TRACK | PITCH | CUTOFF | CHORUS | LEVEL |
| 2 MIX | DELAY SEND | REVERB SEND | LOW | SOUND |
| 3 PLAYING | HOW OFTEN | VIB DEPTH | GLIDE | ORNAMENT |

PITCH, CUTOFF and LEVEL are also the top knob, the middle knob and the fader of the track's MIDImix strip, on its SOUND layer.

| Knob | What it does |
| --- | --- |
| PITCH | The track's pitch, an octave down to an octave up, drums too. PITCH STEPS says whether it moves by semitones or quarter tones. +1 1/4 means one and a quarter semitones up. Turned while the track's notes sound, they slide to the new pitch, slow at both ends: a semitone takes 0.13 s, a fourth 0.55 s and an octave 1.2 s. A note you play on the way starts where the slide is. A drum sound's pitch moves at once. So does a lock, and a turn made while the track records its loop is kept as a lock (see Loops). |
| CUTOFF | Left: DARK, a low-pass that closes down to 150 Hz. OPEN in the middle. Right: THIN, a high-pass that rises to 2.5 kHz. Up to 0.22 it was called FILTER. |
| CHORUS | The track's own chorus, 0 to 100, 0 as DABKE starts. It makes the sound wider, left and right. A drum sound has none: its glass shows `--`, and turning it says TRACK 5: CHORUS ONLY ON A NOTE SOUND. |
| LEVEL | The track's volume, 0 to 100. Track 2's is DRONE VOL. |
| DELAY SEND | How much of the track goes into the delay, 0 to 100, 0 as DABKE starts. It is the track's own: one track's DELAY SEND turned up puts that track alone in the delay. The DELAY MIX, on the EFFECTS page, sets how loud the delay is. |
| REVERB SEND | How much of the track goes into the reverb, 0 to 100. As DABKE starts: 40 on tracks 1 to 3, 0 on track 4, 12 on tracks 5 to 8. The REVERB MIX, on the EFFECTS page, sets how loud the reverb is. |
| LOW | LESS or MORE of the lows under 150 Hz, FLAT in the middle. Up to 0.22 it was called BASS. |
| SOUND | The track's sound, as SELECT on the home page turns it. |
| Row 3 | HOW OFTEN, VIB DEPTH, GLIDE and ORNAMENT of the picked track's sound: the same knobs as on the SOUND and ORNAMENTS pages (see The SOUND page). A knob the track's sound does not have shows `--`: turned, it says why, as in ONLY ON A LEAD SOUND, and changes nothing, and a step held gets no lock. GLIDE works on every note sound played from keys: it is the slide of its LEGATO. |

In step mode HOME shows the step view instead, with the row shown on K1 to K4 (see Steps and locks).

![Track 3 picked: 3 LEFT HAND STRINGS in the top line, its line on red](img/home-track3.png "Track 3 picked: its sound in the top line, its line on red")

| Part | What it shows |
| --- | --- |
| Top line | The picked track's number and sound, as in 3 LEFT HAND STRINGS, and ARP while its arpeggio is on. At the right, the maqam on its root, as in BAYATI ON D. A message takes its place for a moment, in red. |
| The picture | HOME SCENE on the ORNAMENTS page picks it. On the STAGE, as DABKE starts, the singer plays a keyboard: its 27 keys are the FM-1's, lit as you play them, with his hands on the lowest and the highest you play. With no key down, his hands keep the beat. The keyboard's eight buttons light as each track plays, and its screen shows the tracks' levels. The string lights flash on the kick and the dum. While the MIDImix's master fader is down, MIDIMIX MASTER and its value show in red on the picture's corner. |
| The list | The eight tracks, 1 to 4 on the left and 5 to 8 on the right, a line each: a bar for how loud the track plays now, its number, its sound, and a word at the right. The picked track's line is on red. A track that is muted, or left out by another track's SOLO, is faint. |
| Bottom line | The rhythm, and the one added to it, grey while the rhythm is stopped. Three dots for the home page's rows, the one shown in red. Beside them, small and grey, the battery (0.46): about how full it is, in tens, as in 80%, LOW in red when it is nearly empty, CHG while a computer or a phone powers the FM-1. At the right, the tempo, with a metronome that swings on the beats while the rhythm runs. |
| Glasses | K1 to K4: the row shown. Each knob is a glass, filled as far as it is turned, with its name and value under it. |

The word at the right of a line says what the track does now, the first of these that is true:

| Word | When |
| --- | --- |
| RECORDING | The track records its loop. In red. |
| MUTED | The track is muted. |
| FROZEN | REC holds its notes. |
| LATCHED | Its arpeggio plays on by itself, latched, with no key down. |
| ARP | Its arpeggio is on. |
| LOOP | It has a loop, and SEQ has not stopped it. |
| YOUR STEPS | A drum track plays steps of yours. |
| LEAD, DRONE, LEFT HAND, BASS LINE | None of the above: the job of tracks 1 to 4, in faint ink, while they have a note sound. A drum sound, and tracks 5 to 8, show no word. |

A sound's name is never cut. When the name and the word do not both fit, a job gives way to the name. A word for what the track does stays, and the name loses the family in front of it (LEFT HAND STRINGS shows as STRINGS beside FROZEN). A ready sound's or a MY SOUND's name has no family to lose, so there the word gives way. RECORDING is red, FROZEN and LATCHED are teal, and MUTED and the jobs are faint.

Up to 0.22 the home page showed the tracks as lanes of steps. The steps are in the step view now: hold EDIT a second (see Steps and locks).

HOME SCENE (the ORNAMENTS page, row 4, K1) has four pictures: PORTRAIT, STAGE (as DABKE starts), DANCERS and CASSETTE.

![The PORTRAIT scene](img/scene-portrait.png "PORTRAIT")
![The STAGE scene: the singer at his keyboard](img/scene-stage.png "STAGE")
![The DANCERS scene](img/scene-dancers.png "DANCERS")
![The CASSETTE scene](img/scene-cassette.png "CASSETTE")

---

## 4. The eight tracks

| Track | As DABKE starts |
| --- | --- |
| 1 | LEAD: the lead instrument, MIJWIZ. |
| 2 | DRONE: the drone. |
| 3 | LEFT HAND: the left hand's own sound and the backing chords, STRINGS. |
| 4 | BASS LINE: the bass. |
| 5 | KICK. |
| 6 | DARBUKA, TABL: dum, tek, ka, slap, tabl, stick and daf. |
| 7 | CLAPS: claps and snare. |
| 8 | RIQ, SAGAT: riq, sagat and shaker. |

### Picking a track

One of the eight tracks is always picked: DABKE starts on track 1. To pick another, hold SEL and press one of the first eight white keys, F3 for track 1 up to F4 for track 8. This works on any page, and the key plays nothing. While SEL is held those eight keys light up, the picked one brightest. The screen says the track and its sound, for example TRACK 4: ROUND. TRACK on the EDIT page (row 1, K1) picks a track too.

Tapped alone, SEL opens the MAQAM page (see Maqam and quarter tones).

### The background

Hold SEL and press the ninth white key, G4, or any white key above it: the background is picked (BACKGROUND PICKED: ON FX AND THE MIXER). The background is the rhythm's drums: every track with a drum sound. The EFFECTS page's SENDS, TONE and MOVE rows and the MIXER then work on it (see The EFFECTS page, and The EDIT page and the MIXER). The keys still play the picked track. Hold SEL and press a track's key to give the rows back to that track. While SEL is held the ninth key is lit too, brighter while the background is picked.

### What the keys play

The keys play the picked track over the whole keyboard, whether the rhythm runs or not. A note sound plays notes. A drum sound plays its drums in turn up the keys: the kick on every key, or on track 6 dum, tek, ka, slap, tabl, stick and daf, then dum again.

Track 1 plays the keys as LEFT KEYS sets them (the RHYTHM page, row 4, K1):

- SAME: the whole keyboard plays track 1, the lead.
- SPLIT: the twelve lowest keys, F3 to E4, play the left hand's own sound (track 3), the rest track 1.
- BASS: the twelve lowest keys give the bass and the backing their chord, the rest play track 1.

With SPLIT or BASS, those twelve keys are lit dim. In step mode LEFT KEYS does not split the keys: every key is the picked track's, track 1's too. Any other track picked: every key plays that track.

### Any sound on any track

Turn SELECT on the home page to change the picked track's sound. SOUND, K4 of the home page's MIX row, does the same, and so do BANK LEFT and BANK RIGHT on the MIDImix (see The Akai MIDImix). It goes through the track's own family first, then the others in this order: LEAD, DRONE, LEFT HAND, BASS, KICK, DARBUKA, CLAPS, RIQ. LEAD's sounds are the 22 ready sounds, then the MY SOUNDs you kept with an earlier DABKE (see Sounds). A sound never changes the song's effects, on track 1 too. A note sound makes the track a track of notes: its keys play notes and it records loops. A drum sound makes it a drum track: its keys play drums and it records steps.

Each track keeps its own sound. SAZ on track 2 and BUZUQ TREMOLO on track 3 play at the same time, each with its own settings. The screen names a lead sound by its own name, as in TRACK 2: SAZ. A sound of another family whose name is shared gets its family in front, as in TRACK 2: DRONE ORGAN.

![SELECT just turned on track 2: TRACK 2: SAZ in the top line, in red, track 2's line on red](img/home-track2-saz.png "SAZ picked on track 2")

### Yours and the rhythm's

The rhythm plays tracks 5 to 8, and with LEFT KEYS on BASS also the bass line (track 4) and the backing (track 3). Once you record, write or remove anything on one of those tracks, it is yours: the rhythm, its variations, its added voices and its fill-ins leave it alone. Cleared with SEQ held a second, it follows the rhythm again.

---

## 5. Sounds

The ready sounds are MIJWIZ, MIJWIZ BUZZ, ZURNA, KEY LEAD, FAST LEAD, WHISTLE LEAD, SQUARE LEAD, VIOLIN, STRINGS, NEY, ACCORDION, ORGAN, BUZUQ, BUZUQ TREMOLO, SAZ, OUD, QANUN, QANUN TREMOLO, BRASS, WEDDING ZURNA, CASSETTE MIJWIZ and SHAABI LEAD. After them come the MY SOUNDs you kept with DABKE 0.22 or before, MY SOUND 1 to MY SOUND 8. SELECT on the home page goes through them on the picked track: they are its LEAD sounds (see Any sound on any track). New MY SOUNDs can no longer be kept: SAVE keeps whole jams now (see Saving).

Each track keeps its own full sound: its instrument, the SOUND page's knobs (apart from VEL AMOUNT), the vibrato and the ornaments. A track's LEVEL, sends, CHORUS, DRIVE, CUTOFF, LOW, MID, HIGH, PITCH, MOVE, MUTE and arpeggio are its own too, and stay when its sound changes. The song's effects (the EFFECTS page's ALL TRACKS rows and the MASTER EQ), the tempo, the maqam, the rhythm, ANSWER, KEY TOUCH, PRESSURE and VEL AMOUNT are shared by all the tracks.

A ready sound or a MY SOUND sets the picked track's sound alone, on track 1 as on any other track. It never changes the effects, because they work on the whole song: WEDDING ZURNA, CASSETTE MIJWIZ and SHAABI LEAD bring no PA, tape or echo, and you set those on the EFFECTS page. Picking a sound never changes another track's sound. The drone, the levels, the rhythm, the arpeggio and the maqam stay as they are.

### The lead's instruments

INSTRUMENT on the SOUND page (row 1, K1) is the instrument of the sound the page shows (see The SOUND page). Each ready sound is built on one of them: BUZUQ TREMOLO and SAZ on BUZUQ, for example. There are thirteen:

| Instrument | What it is |
| --- | --- |
| MIJWIZ | Two reed pipes tuned a little apart, with their beating, a nasal body and a buzz. |
| ZURNA | A double reed through a narrow bell: loud and nasal. |
| KEY LEAD | The keyboard lead: two saw waves through a resonant filter. |
| VIOLIN | A bowed string. |
| NEY | A pure tone with breath tuned to the note. |
| ACCORDION | Reeds. |
| STRINGS | A string section, slow to start. |
| ORGAN | An organ. |
| BUZUQ, OUD, QANUN | Plucked strings. |
| BRASS | Brass, its filter opening as each note starts. |
| SQUARE | A square-wave lead. |

Each instrument brings its own TONE, BUZZ, PIPES APART, BREATH, BODY, ATTACK, RELEASE, GLIDE and PLAY. The SOUND page shapes one track's sound at a time (see The SOUND page). The left hand and the drone play their instruments with their own settings, and follow track 1's TRANSPOSE, TUNE and vibrato.

### Every family's sounds

| Family | Sounds |
| --- | --- |
| LEAD | The 22 ready sounds, then the MY SOUNDs you kept |
| LEFT HAND | MIJWIZ, ZURNA, KEY LEAD, VIOLIN, NEY, ACCORDION, STRINGS, ORGAN, BUZUQ, OUD, QANUN, BRASS, SQUARE |
| DRONE | MIJWIZ, ORGAN, STRINGS, ACCORDION, NEY, VIOLIN, BRASS |
| BASS | ROUND, SYNTH, BUZZ, WOODY, PICKED |
| KICK | MACHINE, BOOM, TIGHT, THUMP |
| DARBUKA | CLAY, DEEP, BRIGHT, METAL |
| CLAPS | HANDS, CROWD, SNAPS, ROOM |
| RIQ | BRASS, BRIGHT, DARK, LONG |

### How many notes

DABKE plays its notes on both of the FM-1's cores, up to 16 at once, the drone apart, and makes the rhythm's drums on the second one. When the FM-1 is busy it plays fewer. Then a note you have let go fades out first, then the oldest note of the track you play, then the other tracks' notes. The parts that play on by themselves go last: frozen notes, a latched arpeggio, the backing and the bass line. A frozen note that has faded out no longer counts (see Freezing). A note fades out in about 5 ms instead of stopping dead. When nothing but such parts sound and there is no room, a new key's note does not start, and they play on.

---

## 6. Maqam and quarter tones

![The MAQAM page: BAYATI on D, its E a quarter tone flat, the scale written out under the keys](img/maqam.png "The MAQAM page: BAYATI on D")

Tap SEL on any page to open the MAQAM page at its first row. SEL again shows its other row. The page shows the twelve notes of an octave, C to B, as a keyboard. Every note of the maqam is red, on the black keys as on the white ones, and every note outside it keeps its plain colour. The black keys are the short, narrow ones between the white keys. A retuned note is yellow, with its cents. A thicker frame marks the note the TUNING row tunes. Under the keys, the maqam's scale is written out, with a half-flat sign on each quarter-tone note.

| Row | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| 1 MAQAM | MAQAM | ROOT | DEPTH | PITCH STEPS |
| 2 TUNING | NOTE | ITS CENTS | KEY TOUCH | USB PORT |

| Control | What it does |
| --- | --- |
| SELECT | On the MAQAM row: the maqam. On the TUNING row: the note to tune, as NOTE. |
| MAQAM | The maqam. Each comes on its usual root, with its notes tuned. |
| ROOT | Moves the maqam to another root. |
| DEPTH | How flat a quarter tone flat is: 20 to 80 cents, 50 as DABKE starts. |
| PITCH STEPS | FULL or MICRO: how the tracks' PITCH knobs move (see The EDIT page and the MIXER). |
| NOTE | The note to tune, C to B: the key with the thicker frame. |
| ITS CENTS | That note's tuning, from -100 to +100 cents. |
| KEY TOUCH, USB PORT | The same as on the ORNAMENTS page, row 4. |

DABKE starts on BAYATI ON D. The maqamat, on their usual roots:

| Maqam | Root | Its notes |
| --- | --- | --- |
| PLAIN | C | C, D, E, F, G, A, B. No quarter tones. |
| RAST | C | C, D, E half flat, F, G, A, B half flat |
| BAYATI | D | D, E half flat, F, G, A, Bb, C |
| SABA | D | D, E half flat, F, F#, A, Bb, C |
| SIKAH | E half flat | E half flat, F, G, A, B half flat, C, D |
| HUZAM | E half flat | E half flat, F, G, Ab, B, C, D |
| IRAQ | B half flat | B half flat, C, D, E half flat, F, G, A |
| BAYATI SHURI | D | D, E half flat, F, G, Ab, B, C |
| HIJAZ | D | D, Eb, F#, G, A, Bb, C |
| HIJAZ KAR | C | C, C#, E, F, G, Ab, B |
| KURD | D | D, Eb, F, G, A, Bb, C |
| NAHAWAND | C | C, D, Eb, F, G, Ab, B |
| AJAM | Bb | Bb, C, D, Eb, F, G, A |
| NAKRIZ | C | C, D, Eb, F#, G, A, Bb |
| SABA ZAMZAM | D | D, Eb, F, F#, A, Bb, C |

### A quarter tone on any note

Hold EDIT and press a key: that note goes a quarter tone flat, in every octave. Press it again with EDIT held: it is back. This works on every page. While EDIT is held, the keys tuned flat are lit dim. In step mode the white keys are steps, so there EDIT and a white key removes that step's locks, and the black keys still tune. For any other amount, use NOTE and ITS CENTS on the MAQAM page's TUNING row.

Once a note is tuned by hand, the MAQAM page says CHANGED BY HAND. Choosing a maqam or a root again tunes the notes as the maqam has them.

The tuning goes to every track's notes, the drone, the arpeggios, ANSWER's voices and notes coming in over MIDI.

---

## 7. Rhythms and tempo

Turn PRESET to change the rhythm, or SELECT on the RHYTHM page. With the rhythm stopped, the tempo goes to the new rhythm's own. While it runs, the tempo stays. Turn ALGO for the tempo, from 40 to 240.

| Rhythm | Group | Its tempo |
| --- | --- | --- |
| DABKE SYRIA | Levant | 140 |
| DABKE LEBANON | Levant | 116 |
| DABKE 3-3-2 | Levant | 132 |
| TABL ZURNA | Levant | 120 |
| MAQSUM | Egypt | 100 |
| BALADI | Egypt | 96 |
| SAIDI | Egypt | 112 |
| WAHDA | Egypt | 84 |
| MALFUF | Egypt | 120 |
| AYOUB | Egypt | 116 |
| FALLAHI | Egypt | 132 |
| KARACHI | Egypt | 116 |
| ZAFFA | Egypt | 100 |
| SHAABI | Egypt | 112 |
| MAHRAGAN | Egypt | 128 |
| KHALIJI | Gulf | 88 |
| CHOBI | Iraq | 138 |
| CHAABI 6/8 | Maghreb | 104 |
| SAMAI 10/8 | Classic | 80 |
| LAZ 7/8 | Classic | 100 |
| MASMUDI 8/4 | Classic | 92 |

Each rhythm has its own bass line and backing pattern for the left hand.

PLAY starts the rhythm, and every track's loop and steps play with it. PLAY again stops everything, and the next PLAY brings it back (see PLAY). While the rhythm runs, hold PLAY for 0.4 s: a fill-in plays in the last two beats of the bar (FILL IN), and the rhythm goes on.

The RHYTHM page has the rest: swing, accents, variations, added claps, riq, sagat and kick, automatic fill-ins, a second rhythm on top, SYNC START and the drum kit (see The RHYTHM page).

![The RHYTHM page, row 3: AUTO FILL, FILL IS, ADD RHYTHM and SYNC START](img/rhythm-3.png "The RHYTHM page, row 3")

### Your own rhythm

Make a rhythm your own by writing or recording on the drum tracks, 5 to 8, in step mode or live with SEQ (see Loops, and Steps and locks). Each track you change is yours and the others go on following the rhythm. Change the rhythm with PRESET and your tracks stay as you made them, while the untouched ones follow the new rhythm.

---

## 8. The left hand, bass and backing

These work with track 1 picked, outside step mode, as LEFT KEYS sets the twelve lowest keys (F3 to E4).

![The RHYTHM page, row 4: LEFT KEYS, BASS PLAYS, BACKING and CHORD TYPE](img/rhythm-4.png "The RHYTHM page, row 4")

With LEFT KEYS on SPLIT, the left keys play track 3's sound (LEFT SOUND, the RHYTHM page, row 5, K1). They stay at their own pitch whatever the octave, and they play as track 3's PLAY says (the SOUND page with track 3 picked).

With LEFT KEYS on BASS, hold a left key: its note is the chord's root (with several held, the lowest). With the rhythm stopped, the bass and the chord sound while you hold it. With the rhythm running, the bass line (track 4) and the backing (track 3) play on that root, as BASS PLAYS and BACKING say, and go on with it after you let go, until you hold another left key.

| Knob | Choices |
| --- | --- |
| BASS PLAYS | PATTERN: the rhythm's bass line. ROOT: the root on the rhythm's bass hits. OCTAVES: the root and its octave in turn. WALKING: up and down the maqam, a note a beat. NONE. |
| BACKING | STABS: short chords on the rhythm's backing hits. HELD: the chord held. ARPEGGIO: the maqam's notes in turn, eighths. NONE. |
| CHORD TYPE | FIFTHS: root, fifth and octave. MAQAM: the root with the maqam's third and fifth. |

LEFT SOUND, BASS SOUND, BASS TONE and BASS DECAY are on row 5. The left hand's volume is track 3's LEVEL and the bass line's is track 4's: their MIDImix faders, or LEVEL with that track picked.

Record or write something on track 3 or 4 and it is yours: the automatic backing or bass line on that track goes silent until you clear it.

### SYNC START

With SYNC START on (the RHYTHM page, row 3, K4), the first left key starts the rhythm. It needs track 1 picked and LEFT KEYS on SPLIT or BASS.

---

## 9. The drone

![The ORNAMENTS page, row 3: DRONE, SOUND, DRONE VOL and DRONE PITCH](img/orn-3.png "The ORNAMENTS page, row 3: the drone")

The drone holds the maqam's tonic, tuned as the maqam has it. It sounds while you play the lead (and 0.6 s after), while the rhythm runs, while the left hand holds a chord, and while you play its own track, even with DRONE on OFF. Its controls are on the ORNAMENTS page, row 3, the same whichever track is picked:

| Knob | What it does |
| --- | --- |
| DRONE | OFF, TONIC (as DABKE starts), TONIC + 5TH, or LEFT KEY: the root of the left hand's chord while you hold one (LEFT KEYS on BASS), the tonic otherwise. |
| SOUND | MIJWIZ, ORGAN, STRINGS, ACCORDION, NEY, VIOLIN, BRASS. |
| DRONE VOL | 0 to 100. Turned up while the drone is OFF, it switches the drone on, on the tonic. |
| DRONE PITCH | LOW (C2 to B2) or MIDDLE (an octave up). |

DRONE VOL is also track 2's LEVEL: its MIDImix fader, or LEVEL with track 2 picked. A ready sound leaves the drone as it is. Track 1's TRANSPOSE, TUNE and vibrato move the drone too.

The drone is track 2. With it picked, a key moves the drone to that note, in the drone's own octave. It goes back to the tonic when the rhythm starts or stops. Record a loop on track 2 with SEQ and the drone moves with the loop. Starting a loop on track 2 with DRONE on OFF switches the drone on, on the tonic. With the drone's track picked, the SOUND page shows the drone's own sound: INSTRUMENT turns it through the drone sounds, and the knobs a drone does not have show `--` (see The SOUND page). Its keys move the drone, so the drone's track has no PLAY, GLIDE or arpeggio.

---

## 10. Velocity and key pressure

### Velocity

KEY TOUCH (the ORNAMENTS page, row 4, K4, or the MAQAM page's TUNING row, K3) has two choices. VELOCITY, as DABKE starts: each note lands as hard as you play it, on all 27 keys. PLAIN: every note lands the same, at 100. KEY TOUCH sets only how hard a note lands. VEL AMOUNT (the SOUND page, row 4, K2) sets how much that changes the loudness: at 0, every note is equally loud. Both are shared by all the tracks.

### Pressure

![The ORNAMENTS page, row 2: ORN SPEED, HOW OFTEN, TRILL TO and PRESSURE](img/orn-2.png "The ORNAMENTS page, row 2: PRESSURE on K4")

Press harder on a key you hold, and PRESSURE (the ORNAMENTS page, row 2, K4) says what happens. It works by itself, whatever KEY TOUCH says, and it is the same for every track.

| PRESSURE | What a harder press does |
| --- | --- |
| NOTHING | Nothing. |
| BEND UP | Bends the note up, by BEND RANGE at full pressure. As DABKE starts. |
| BEND DOWN | Bends the note down, by BEND RANGE at full pressure. |
| VIBRATO | A vibrato that deepens as you press, at VIB SPEED. |
| BRIGHTER | Opens the sound's tone. |

BEND RANGE is part of each track's sound, on the SOUND page, row 4, K3: 1/4 TONE, 1/2 TONE (as DABKE starts), 1 TONE or 1 1/2 TONE. A lead sound bends by its own BEND RANGE, the left hand and the bass line by track 1's.

Only the 20 lowest keys sense pressure: F3 to C5. The top seven keys, C#5 to G5, sense velocity but not pressure.

The pressure goes to the notes the keys are playing, on whichever track that is: the lead, the left hand, the bass line, any note sound. With track 1 picked and LEFT KEYS on SPLIT or BASS, each key's pressure goes to its own track. A light touch does nothing, so a resting finger does not bend. Drum keys have no pressure. The pressure does not move a loop's notes as they play back, and it is not recorded. It does not bend the drone. BRIGHTER changes every instrument but ORGAN, BUZUQ, OUD and QANUN, and it does not change the bass sounds.

The LEAN bar at the right of the ORNAMENTS page's pictures shows how hard you press, on all four rows: it fills red from the bottom, for the track you press hardest. A press starts to count just above a light touch and reaches all of PRESSURE before the hardest press. It comes in and goes out smoothly, so a note does not jump when you start to press and does not cut off when you ease off. PRESSURE SENS (the ORNAMENTS page, row 4, K2) sets how much press that takes: -5 to +5, +2 as DABKE starts. Higher needs less press.

With KEY TOUCH on PLAIN and PRESSURE on NOTHING, the keys work as plain switches.

---

## 11. Loops (SEQ)

SEQ is the picked track's loop. A track with a note sound records a loop of what you play on it. A drum track records hits on its steps.

1. Pick the track: hold SEL and press its white key.
2. Tap SEQ. If the rhythm runs, the track records at once (TRACK 1 LOOP RECORDING). If not, it waits for your first key, which starts the rhythm and the recording (TRACK 1 LOOP RECORDING: A KEY STARTS IT).
3. Play. SEQ is lit while the loop records, and the track's line on the home page says RECORDING.
4. Tap SEQ again. The recording closes on the nearest beat and the loop plays at once, round after round. The screen says how long it is, for example TRACK 1 LOOP PLAYING, 2 BARS, or 5 BEATS when it is not whole bars. With nothing played, there is no loop (TRACK 1: NOTHING PLAYED, NO LOOP).

![Waiting for the first key: TRACK 1 LOOP RECORDING: A KEY STARTS IT in the top line, in red, RECORDING on track 1's line](img/home-rec-wait.png "SEQ with the rhythm stopped: the loop waits for your first key")
![Recording: TRACK 1 LOOP RECORDING in the top line, in red, the rhythm running](img/home-recording.png "Recording track 1")

Tap SEQ while the loop plays: it stops, and is kept (TRACK 1 LOOP STOPPED). Tap it again: it plays again from the next bar (TRACK 1 LOOP PLAYING). With the rhythm stopped, the rhythm starts with it. SEQ is lit at a second level while the picked track's loop plays, and the track's line says LOOP.

Hold SEQ a second: the track's loop is cleared, every take of it and its locks with it (TRACK 1 LOOP CLEARED). On a track with nothing of yours, the screen says TRACK 1: NO LOOP HERE. A drum track cleared follows the rhythm again. If the press had started the rhythm to play a stopped loop again, the clear stops the rhythm again.

SEQ acts on the press, so a recording starts and ends on the beat nearest your tap. The screen speaks when you let go, so holding SEQ to clear never says RECORDING. A press shorter than a second is a tap, and a hold on a playing loop first stops it, then clears it.

SEQ alone never records over a loop: it stops it or plays it again. To add to it, record a layer (below). To record the track anew, clear it first. Your keys play over a loop that plays, and are not recorded.

Notes land on the nearest step of the rhythm, or of the arpeggio when it is on and faster. A recording keeps up to eight bars. At eight it closes by itself and plays, and the screen says so. One track records at a time: SEQ on another track's empty loop closes the recording that was going, which plays, and starts the new one. PLAY stopping the rhythm also closes a recording, and keeps it. A recording still waiting for its first key starts with the rhythm when PLAY starts it.

**Layers.** Hold EDIT and tap SEQ: what you play goes on top of the picked track's loop while it plays (TRACK 2 LOOP: RECORDING ON TOP). Its length stays as it is. Tap SEQ to keep the layer. Hold EDIT and hold SEQ a second: the last layer comes off (TRACK 2 LOOP: LAST LAYER OFF), and again for the one before. The first recording always stays. A loop that was stopped starts with the layer, and so does the rhythm.

**LOOP SPEED.** On the EDIT page, SCENE row, K3 plays the picked track's loop at HALF, NORMAL or DOUBLE speed against the same drums. It changes on the next beat. The jam keeps it. A new loop starts at NORMAL.

A drum track records the drums you play on the keys, each hit on the step it falls on. It is yours from the first hit. With the rhythm stopped, your first hit starts it. A drum track's loop is its own steps: SEQ stops them and plays them again as it does a loop, and SEQ held a second gives the track back to the rhythm.

A loop plays as its track's PLAY says (the SOUND page, row 1, K2), as its keys do, on every note sound played from keys. On LEGATO it plays one note at a time, the note sounding moving to the next with the sound's GLIDE and no new attack. On MONO it plays one note at a time, each note struck. On POLY it plays as you played it, chords and all. A plucked sound on LEGATO is struck afresh, as its keys are. The loop keeps what you played, so with PLAY changed it plays the new way.

While a track records, turning its PITCH, CUTOFF, DELAY SEND or REVERB SEND (on the home page, the EFFECTS page or its MIDImix knobs) is kept as locks on the steps the recording passes, so the move comes back with the loop. Its LEVEL, CHORUS, DRIVE, LOW, MID, HIGH and MOVE are not kept: they change the track as they do when nothing records.

The loops play whenever the rhythm runs, apart from those SEQ stopped. A track holds up to 128 notes, and all the tracks 512: past that, NO ROOM FOR MORE NOTES.

---

## 12. Steps and locks

Hold EDIT a second for step mode (STEP MODE: WHITE KEYS ARE STEPS). It starts nothing: the rhythm and the loops go on as they were. HOME shows the step view of the picked track, and EDIT is lit at a second level. SEL held and a white key still picks another track.

![The step view of the kick: its steps on 1, 5, 9 and 13, outlined: the rhythm's](img/step-kick.png "The step view: track 5, the rhythm's steps")
![A step held and K2 turned: STEP 3: CUTOFF DARK 20 at the top, the value in blue](img/step-lock-held.png "Step 3 held, its CUTOFF locked")
![The step view of the lead: its loop's notes by pitch, D5 at the top and G4 at the bottom](img/step-lead.png "The lead's loop in the step view")

| Part | What it shows |
| --- | --- |
| Top line | The picked track and its sound, as on the home page. With a step held, that step's locks instead, in red. |
| Title | STEPS, and three dots for the home page's rows. |
| Upper half | A drum track: its drums lane by lane. A note track: its notes by pitch, as long as they sound. |
| Row of steps | The steps as the white keys have them: filled where something of yours begins, outlined where the rhythm plays, dotted where empty. A blue padlock on a locked step, a line under the step playing, a frame round the step held. A track longer than a page has a small box a page at the left: the one shown dark, the one playing red. |
| Lines of words | The track and whose it is (YOURS, THE RHYTHM'S or EMPTY) and its length. What a tap adds, and the track's locks counted. The page shown, as PAGE 1 OF 2. |
| K1 to K4 | The home page's row shown: the picked track's PITCH, CUTOFF, CHORUS and LEVEL first. HOME again: the next row. |

### The white keys are steps

The 16 white keys are the steps of the page shown, from the left. A white key is lit where something begins, at a second level where a lock is, and dim on the step playing. On a drum track they show the steps of one drum, the one a tap adds. The black keys go on playing the track's sound.

A page is a bar: 16 steps, or as many whole bars of the rhythm as fit in 16 (12 in 6/8, 14 in 7/8, 10 in 10/8). OCT- and OCT+ show the page before and after. OCT+ on a track one bar long gives it a second bar, with the first bar copied in if the second is empty. LENGTH (the EDIT page, row 1, K2) sets one bar or two, and for a loop played live, also the length it was played.

- Tap an empty step. A drum track gets the drum shown after A TAP ADDS: the drum you played last on it, or the one DRUM picks (the EDIT page, row 1, K3). A note track gets the notes frozen on it, or else the note or chord you played last on it, or else the maqam's tonic, one step long.
- Tap a step with something on it: it goes, and its locks with it. On a drum track a tap adds or takes away the drum shown alone: the step's other drums and its locks stay, and only its last hit taken away takes its locks with it.
- Hold a step and press keys. On a note track, their notes become the step's in place of what was there, up to four. On a drum track, the black key's drum becomes the step's only drum.
- A key held longer than 0.4 s and let go with nothing done changes nothing.

### Locks

Hold a step and turn a knob: that knob is locked on that step. From that step to the track's next step with a note or a hit, the knob holds the lock's value, then goes back. The top line names the step's locks, for example STEP 3: CUTOFF DARK 20, and the knob's value shows in blue. A small padlock by a knob's name means the track has a lock of that knob somewhere.

Most knobs that turn through values can be locked: K1 to K4 of the step view, the knobs of the SOUND, ORNAMENTS, EFFECTS and RHYTHM pages, and the MIDImix's knobs and faders. On a knob page in step mode, the track's steps show under the knobs, so you can hold a step and lock that page's knob. A lock of one of a sound's knobs, such as TONE or VIB DEPTH, works on the sound the page shows and no other: VIB DEPTH locked on a step of track 2, with SAZ on it, changes track 2's vibrato, and the other tracks keep theirs. When a control cannot be locked, the screen says so, as in CHORUS CANNOT BE LOCKED TO A STEP: the tempo, the rhythm, choices such as ORNAMENT, each track's CHORUS, MOVE's PAN, CHOP SPEED and CHOP DEPTH, the MIXER's MUTE, FX and SOLO, the MASTER EQ, FADE and ANSWER's knobs are among them.

![The EDIT page in step mode: TRACK, LENGTH, DRUM and PITCH STEPS over the kick's steps, step 3 locked](img/fx-track.png "A knob page in step mode: the steps under the knobs")

- An empty step held while a knob turns gets a lock and nothing else. Tap it to remove the lock.
- On a drum track, hold a step and turn SELECT: that step's hits play another drum sound, the track's own family first, then the other drum families. Turn back to the track's own sound to remove it. Note sounds cannot be locked to a step.
- EDIT with a step held removes that step's locks. SEQ held a second removes all the track's locks, with its loop.
- There is room for 240 locks in all. Past that, NO ROOM FOR MORE LOCKS.

Hold EDIT a second again to leave step mode (STEP MODE OFF). The track stays picked and the keys play it.

---

## 13. Freezing (REC)

REC freezes the picked track: the notes of its keys down sound on after you let go (TRACK 1 FROZEN). With no key down, REC freezes the note or chord you played last on that track, or else the maqam's tonic. REC is lit while the picked track holds anything, the keys of its frozen notes are lit, and its line on the home page says FROZEN.

![A chord frozen on track 1: FROZEN at the right of its line](img/home-hold.png "Track 1 frozen")

On a frozen track:

- Any other key plays on top of what the track holds, as you play it, and ends when you let go of it. It does not move the frozen notes, and it is not frozen.
- Hold keys of the track and press REC: their notes join the hold (TRACK 1: ADDED TO THE HOLD).
- Press the lit key of a frozen note again and that note stops, while the others go on. When the last one stops, the screen says TRACK 1 LET GO and the track is no longer frozen.

A frozen OUD, QANUN or BUZUQ note fades out as its string does. Two seconds after it has gone silent it gives its voice back, so it is not in the way of your other notes. It stays frozen: its key stays lit, and PLAY brings it back, struck again. On a track with PICKING on TREMOLO or POLY GLIDE on, it keeps its voice.

REC again, with no key of the track down, lets everything on the track go (TRACK 1 LET GO). A drum sound holds no note: REC on a drum track says TRACK 5: A DRUM SOUND HOLDS NO NOTE.

Freeze several tracks and they sound together while the keys play another. REC ARM on the MIDImix freezes its strip's track, or lets it go, without picking it. Its light is lit while that track is frozen.

OCT- and OCT+ do not move frozen notes. The track's PITCH slides them to its new pitch. Its TRANSPOSE and TUNE, and a quarter tone set with EDIT, move them too. They stay there. A pitch wheel and the keys' pressure bend frozen notes only while you move them.

A new sound on a frozen track keeps its notes sounding, in the new sound. A drum sound holds no notes, so on a drum sound they stop (TRACK 3 LET GO).

With the track's arpeggio on, REC holds the notes it spells, and it goes on spelling them after you let go (see The arpeggio). On track 1 with LEFT KEYS on SPLIT or BASS, REC freezes the left keys too: a frozen left key keeps its chord for the bass and the backing. In step mode the white keys are steps, and the frozen notes are what a tap adds. With ANSWER on ARP, REC also locks the answer to the track (see ANSWER).

PLAY stops the frozen tracks with everything else, and brings them back (see PLAY).

---

## 14. PLAY

PLAY stops everything that sounds: the rhythm, the loops with it, the frozen tracks and every latched arpeggio playing on (ALL STOPPED). It remembers what it stopped. Press PLAY again and it all comes back (ALL BACK): the rhythm and the loops from the start of a bar, the frozen tracks on their notes, the arpeggios on their notes. An ANSWER lock comes back with its track, in its place. With nothing to bring back, PLAY starts the rhythm, and the screen says its name, as in DABKE SYRIA PLAYS. So PLAY always plays.

If something PLAY stopped is still waiting while something else sounds, for example a track you froze since, PLAY brings back what it stopped first. The next PLAY stops all of it.

While the rhythm runs, PLAY acts when you let go of it. Hold it for 0.4 s instead and a fill-in plays in the last two beats of the bar (FILL IN), and nothing stops.

A loop recording when PLAY stops the rhythm closes there, and is kept. A recording still waiting for its first key is not sounding yet: with nothing else sounding, PLAY starts the rhythm and the recording with it; when PLAY stops other things, the waiting recording is dropped. PLAY is green while anything sounds.

The tracks PLAY stopped while frozen are kept with the settings: after the FM-1 is switched off and on, PLAY brings them back. A jam loaded from KEEP THE JAM comes in the same way: PLAY brings in its rhythm, its frozen tracks and its latched arpeggios (see Saving).

---

## 15. The arpeggio

Each track has its own arpeggio, with its own settings. Tap ARP to switch the picked track's on or off (ARPEGGIO ON). It plays the keys you hold on that track, whatever note sound is on it: a lead sound, the left hand's, the bass line's, or a drone sound on another track. It plays a note at a time on its own grid, in the track's sound. It keeps time with the rhythm when it runs, and with the tempo when not. Its notes keep their quarter tones, and a loop recorded on its track keeps them.

A drum sound's keys hit its drums, and the drone's track's keys move the drone, so on those tracks ARP says why it plays nothing: ARPEGGIO ON: ONLY ON A NOTE SOUND, or NOT ON THE DRONE'S TRACK.

Several tracks' arpeggios can play at once. A latched one plays on when you pick another track, and the keys then play that track. On a frozen track the arpeggio goes on spelling what REC holds. Keys held when you press REC join the hold.

It plays as its track's PLAY says (the SOUND page, row 1, K2). On LEGATO and MONO each new note ends the last. On LEGATO the note still sounding moves to the next with the sound's GLIDE and no new attack, and a plucked sound is struck afresh. On POLY each note sounds for its whole ARP LENGTH, over the next ones when it is long. The CHORD order plays its chords whatever PLAY says.

Hold ARP 0.4 s for the picked track's arpeggio panel: eight controls in two rows, ORDER, SPEED, OVER and LENGTH, then LATCH, PATTERN, REPEAT and SWING. The row on K1 to K4 is dark, with its values in the glasses, and the other row is faint. SEL or SELECT moves to the other row. Let go of ARP and the arpeggio stays on or off as it was: only a tap switches it. The same eight are on the SOUND page, rows 5 and 6, where row 6 has LATCH on K4.

![The arpeggio's panel: ORDER, SPEED, OVER and LENGTH on K1 to K4, at UP, 16THS, 1 OCT and 60 %; LATCH, PATTERN, REPEAT and SWING faint below them](img/arp-panel.png "ARP held: the arpeggio's panel")

| Control | Choices |
| --- | --- |
| ARP ORDER | UP, DOWN, UP DOWN, DOWN UP, AS PLAYED, ANY, CHORD (all the notes together), IN OUT, THUMB (the lowest note between each of the others), MAQAM (the notes of the maqam on the MAQAM page, quarter tones and all, up from the lowest key you hold and back down). |
| ARP SPEED | QUARTERS, 8THS, TRIPLETS, 16THS (as DABKE starts), SEXTUPLETS, 32NDS. Changed while it plays, the next note falls on the new speed's next point, so it keeps time. |
| ARP OVER | 1 OCT, 2 UP, 3 UP, 4 UP, 2 DOWN, 3 DOWN, 2 BOTH WAYS: the octaves it walks over. |
| ARP LENGTH | How long each note sounds, from 10 % of its step up to TIED, each note running into the next. |
| ARP PATTERN | ALL, 3-3-2, MAQSUM, SAIDI, GALLOP, OFFBEATS, PAIRS, ACCENTS: a rhythm of eight steps, with rests and accents. |
| ARP REPEAT | ONCE, TWICE, 3 TIMES, 4 TIMES: each note that many times before the next. |
| ARP SWING | AS RHYTHM, NONE, LIGHT, MEDIUM, HEAVY, FULL. |
| ARP LATCH | OFF or ON. ON: it goes on after you let go of the keys, and the next keys you press start a new set. PLAY stops it and brings it back. |

---

## 16. ANSWER

![ANSWER on ARP with track 1 picked: its three voices, QANUN, OUD and ORGAN, lit red as they play](img/answer.png "EDIT: ANSWER, on ARP")

ANSWER answers what you play on the picked track with up to three more voices. Your own notes play as ever. The voices answer each note you play there, on the keys or over MIDI, never a loop's, an arpeggio's or the rhythm's. Each answer is your own note, tuned as the maqam has it, a little softer: voice 1 on the left, voice 2 a little right of the middle, voice 3 on the right. A bass sound is answered two octaves up. A drum sound's keys hit drums, so there is nothing to answer: the page says A DRUM SOUND, NO ANSWERS.

Its controls are the EDIT page's last three rows, after the MIXER: tap EDIT, then EDIT again until the screen says EDIT: ANSWER. They are the song's, the same whichever track is picked, and a jam keeps them. The page shows what ANSWER is set to and the picked track, with the three voices where they sound, from left to right, each lit red while it plays.

| Row | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| 4 ANSWER | ANSWER | ARP RATE | CHANCE | ATTACK |
| 5 ANSWER MIX | REVERB DECAY | REVERB AMT | CLOUD | MAIN |
| 6 ANSWER VOICES | VOICE 1 | VOICE 2 | VOICE 3 | DELAY |

| Knob | What it does |
| --- | --- |
| ANSWER | OFF, as DABKE starts: none of it plays. ON: the voices answer each note you play. ARP: while you hold keys on the picked track, each voice plays them as an arpeggio of its own on the rhythm's clock (the tempo's while the rhythm is stopped): voice 1 up, voice 2 down, voice 3 wandering. The notes REC holds there count as held, and so does the track's own arpeggio while it runs (keys down, LATCH or REC). |
| ARP RATE | How many notes a beat ARP plays: QUARTERS, 8THS (as DABKE starts), TRIPLETS, 16THS, SEXTUPLETS, 32NDS. |
| CHANCE | 0 to 100 %: how often each voice answers. At 100 %, as DABKE starts, every voice answers every note. |
| ATTACK | 5 MS to 2.0 S: how slowly each answer comes in. 5 MS as DABKE starts. |
| REVERB DECAY | The song's reverb SIZE, said as a time: the same knob as SIZE on the EFFECTS page's ALL TRACKS REVERB row. |
| REVERB AMT | 0 to 100 %: how much of the voices goes into the reverb. 30 % as DABKE starts. |
| CLOUD | 0 to 100: how loud the voices are. 70 as DABKE starts. |
| MAIN | The picked track's LEVEL, as on the home page and the MIXER. |
| VOICE 1, VOICE 2, VOICE 3 | Each voice's sound. Fully left: OFF, and that voice never plays. Then the thirteen instruments, then the ready sounds that have a sound of their own (MIJWIZ BUZZ, FAST LEAD, WHISTLE LEAD, SQUARE LEAD, BUZUQ TREMOLO, SAZ, QANUN TREMOLO, WEDDING ZURNA, CASSETTE MIJWIZ and SHAABI LEAD), then your MY SOUNDs. The knob stops at both ends. QANUN, OUD and ORGAN as DABKE starts. |
| DELAY | When the voices come after your note. TOGETHER, as DABKE starts: with it. SMALL, MEDIUM and WIDE: voice 1 first and voice 3 last, at WIDE a quarter, a half and three quarters of a beat after your note. |

![The ANSWER VOICES row: VOICE 1 QANUN, VOICE 2 OUD, VOICE 3 ORGAN, DELAY TOGETHER](img/answer-voices.png "EDIT: ANSWER VOICES")

### Your notes come first

ANSWER plays only on voices your own notes do not need, so it never cuts a note of yours. When the FM-1 is busy, an answer that finds no room is not played. While ARP spells your notes, it keeps the voice of its last note, so your chords, the rhythm and the other tracks do not cut its arpeggio. When all 16 voices are in use, a new note of yours takes the voice of one of your own notes before that one, a note you let go before one you hold. That voice also gives way when everything sounding together is more than the FM-1 can play.

### Locking the answer to a track

REC with ANSWER on ARP locks the answer to that track, whichever came first, REC or ARP. The voices go on spelling what REC holds there whatever track you pick and play next. Keys you play on another track change nothing in it. The lock stays through PLAY's stop and return, and through ANSWER turned to ON or OFF and back to ARP. A latched arpeggio alone does not lock it.

When REC came first and ARP after, the answer locks as you leave the track: pick another track while it spells what REC holds there, and it is locked there. PLAY's stop locks it too: press PLAY while it spells the picked track's hold, and PLAY's return brings it back whatever track you pick in between.

Lock a second track the same way and the newest lock leads. Let it go, and the older one leads again. PLAY's return brings each lock back in its place, whichever track is picked then. Locks are not kept when the FM-1 is switched off, or in a jam: after a power-on or a jam load, when the frozen tracks come back, the answer locks to the picked track if REC holds notes there and ANSWER is on ARP.

A lock ends when you let its notes go on its own track: REC there again, each of its lit keys, or a short press of that track's REC ARM on the MIDImix. A drum sound put on the track lets its notes go and ends the lock too. A lock you let go is gone for good, whatever ANSWER is set to. Clearing the track's loop does not end it: SEQ held a second, or REC ARM held a second on the MIDImix, keeps the notes REC holds there, and the answer goes on with them. With no lock, the answer follows the picked track: pick another and it answers that track's notes.

---

## 17. Saving

DABKE keeps the jam you are in by itself: every track's sound, every page's settings, the maqam, the rhythm and the tempo, each track's LEVEL, sends, CHORUS, DRIVE, CUTOFF, LOW, MID, HIGH, PITCH, MOVE, MUTE, FX and arpeggio, the background's MUTE and FX, the MASTER EQ, ANSWER, the loops, the steps and the locks. They come back when the FM-1 starts.

It writes them a few seconds after your last change, when nothing sounds: the rhythm stopped, nothing recording, no key down, no note sounding or frozen, and the sound faded out. Writing to the flash stops the sound for a moment, so it waits until nothing sounds, and a save never interrupts the sound. Changes made while frozen notes play are saved once they stop. So before you switch the FM-1 off, press PLAY to stop everything and wait a few seconds.

Some things are not kept: step mode, the SOLOs, which loops SEQ stopped, the MIDImix's master fader and its knobs' layer, and FADE's place. DABKE starts with step mode off, nothing soloed, every loop ready to play with the rhythm, the whole level full and FADE at 0. Nothing sounds when it starts. The tracks PLAY stopped while frozen are kept, and PLAY brings them back. A track still frozen and sounding when the FM-1 goes off is not kept, and neither is what you changed while it sounded.

### Keep the jam

![The KEEP THE JAM page: places 1 to 4, L and NEW, place 3 picked: PLACE 3: FREE](img/save.png "SAVE: KEEP THE JAM")

Press SAVE: the KEEP THE JAM page shows four places, then L and NEW, and opens on the first free place. Turn SELECT to pick one: the screen says what is in it, its rhythm and tempo, as in PLACE 1: DABKE SYRIA 140, or PLACE 3: FREE.

- SAVE on a place keeps the whole jam there, as it plays: every setting and every track's sound, the maqam, the rhythm and the tempo, the loops, the steps and the locks, MOVE and ANSWER, what REC holds, the latched arpeggios, and whether the rhythm runs. The screen says where, as in KEPT IN 1: DABKE SYRIA 140. On a place in use, the first SAVE asks (PLACE 1 IN USE: SAVE AGAIN REPLACES IT), and SAVE again replaces it.
- PLAY on a place loads its jam (LOADED). The jam you were in goes to L first, so a load never loses it. If the rhythm was running, or the jam was kept with its rhythm running, it plays at once: its rhythm, its loops, its frozen tracks and its latched arpeggios. If not, PLAY brings it all in.
- L holds the jam you left at the last load or NEW. PLAY on L loads it back, and the jam you were in takes its place in L. SAVE on L asks LOAD L?, and SAVE again loads it.
- NEW starts a clean jam, as DABKE's first start, and the jam you were in goes to L (NEW JAM: THE ONE BEFORE IS IN L). PLAY on NEW starts it. SAVE on NEW asks START A NEW JAM?, and SAVE again starts it.

The tempo stays when you change jams. A place, L or NEW plays at the tempo you were playing, and the screen names it, as in LOADED 3: FALLAHI 110. The place itself is not changed: turn SELECT to it and it still says its own tempo. A jam brings its own tempo only when no rhythm has played since you switched the FM-1 on.

A load or a new jam leaves the FM-1's own settings as they are: USB PORT, KEY TOUCH, PRESSURE, PRESSURE SENS, PITCH STEPS and HOME SCENE. MY SOUNDs are not part of a jam: they stay on every list.

HOME leaves KEEP THE JAM and opens the home page. Any other button leaves too, and does its own job. SAVE and PLAY there write to the flash at once, which stops the sound for a moment. A jam with very many notes and locks does not fit in a place: the screen says TOO MANY NOTES TO KEEP, CLEAR A LOOP OR LOCKS, and nothing changes.

### MY SOUNDs

Up to 0.22, SAVE kept a track's sound as a MY SOUND, on the KEEP THE SOUND page. That page is gone. The MY SOUNDs you kept stay: they come after the ready sounds on every track's list, and ANSWER's voices can play them. No new ones can be kept, and START FRESH removes them.

### From 0.22

DABKE 1.0 loads what 0.22 saved, whole: every track's sound, the settings, the loops, the steps, the locks and the MY SOUNDs. It writes nothing until you change something. A song from 0.22 sounds as it did. Each track's DRIVE, MID and HIGH start at 0, its MOVE at the centre with no chop, and ANSWER is OFF. Its reverb is the HALL at SIZE 35, DAMP 50 and PRE 20, a little more present than 0.22's. The arpeggio's settings go to every track's own arpeggio, and if it was on, it is on for the track that was picked. The four places and L start empty.

1.0 also loads what 0.21, 0.20, 0.19 and the versions before them saved, as 0.22 did. 0.22 and the versions before it do not read what 1.0 saves. What 0.38, 0.40 and 0.41 saved loads in 1.0 as it is: PRESSURE SENS at +2 after 0.38 and 0.40, POLY GLIDE OFF and every loop at NORMAL speed. So does what 0.46 and 0.47 saved.

### Back up over USB

Your jams can go to a file on a computer and come back. Open DABKE's [Backup page](https://studiomorphik.com/dabke/backup/) in Chrome or Edge, with the FM-1 on USB and running DABKE. The browser asks once to allow MIDI: allow it, and close other programs that use the FM-1's MIDI first.

- Back up saves a file with the jam you are in, L and the four places. Anything not saved yet is saved first.
- Restore sends a file back. Stop the rhythm first: while it runs, the FM-1 says STOP FIRST. Then it asks RESTORE FROM USB?: SEL for yes, HOME for no. A restore replaces every jam: the one you are in, L and the four places.

A backup does not hold the panel's calibration: it belongs to the FM-1. From a terminal, fm1-base's `tools/fm1_backup.py --magic DKBK` does the same.

### Start fresh

![The START FRESH page: what goes back to DABKE's first start, SAVE to start fresh, HOME to keep everything](img/start-fresh.png "SAVE held while the FM-1 starts: START FRESH")

To go back to how DABKE was on its first start, hold SAVE while you switch the FM-1 on, and keep holding it until the START FRESH page shows. It says what goes: every setting, every track's sound, the loops, the steps, the locks and the MY SOUNDs. Let go of SAVE and press it again to start fresh: the screen says STARTED FRESH and DABKE opens on the home page with its first ready sound, Dabke Syria at 140, no loops, no steps of yours, no locks and no MY SOUNDs. It stays that way when you switch the FM-1 off and on. The jams in the four places and in L stay.

To keep everything, press HOME, or any other button: the screen says EVERYTHING KEPT and the home page opens as on any start. The keys and the knobs do nothing on this page.

Starting fresh rewrites only DABKE's own saves, in the places DABKE always saves to. The panel's calibration and what other firmwares keep in the rest of the flash stay as they are.

---

## 18. The SOUND page

Press ENV. The SOUND page shapes the picked track's sound, whatever sound is on it, and holds the track's arpeggio. The line under the title says whose sound it is, as in TRACK 3 BUZUQ.

On a lead sound every knob is the sound's own. On any other note sound, INSTRUMENT turns the track's sound through its own family (the left hand's, the bass line's or the drone's sounds), PLAY and GLIDE are its own, and TRANSPOSE, TUNE, VIB SPEED, VIB DEPTH and BEND RANGE are track 1's: they count on track 1 whatever its sound, and elsewhere a turn says so, as in TRACK 1'S TUNE MOVES IT. The other knobs are a lead sound's alone: they show `--`, and a turn says ONLY ON A LEAD SOUND and changes nothing. On a drum sound they say ONLY ON A NOTE SOUND.

VEL AMOUNT is shared by all the tracks. The dots by the title show the row, the one shown in red. Each knob of the row has a picture, with the row's name under them. The home page's PLAYING row (HOW OFTEN, VIB DEPTH, GLIDE, ORNAMENT) changes the same sound.

![The SOUND page, row 1: INSTRUMENT MIJWIZ, PLAY LEGATO, TONE 70, BUZZ 45](img/sound-1.png "Track 1's sound")
![The SOUND page, row 1, with track 3 picked: TRACK 3 BUZUQ under the title, INSTRUMENT BUZUQ, PLAY POLY, TONE 75, BUZZ 35](img/sound-track3.png "Track 3 picked, playing BUZUQ TREMOLO")

| Row | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| 1 | INSTRUMENT | PLAY | TONE | BUZZ |
| 2 | PIPES APART | BREATH | BODY | DOUBLE |
| 3 | ATTACK | RELEASE | GLIDE | TRANSPOSE |
| 4 | TUNE | VEL AMOUNT | BEND RANGE | PICKING |
| 5 | ARP ORDER | ARP SPEED | ARP OVER | ARP LENGTH |
| 6 | ARP PATTERN | ARP REPEAT | ARP SWING | ARP LATCH |
| 7 | PLAY | POLY GLIDE | (none) | (none) |

| Knob | What it does |
| --- | --- |
| INSTRUMENT | The sound's instrument (see Sounds). Each comes with its own TONE, BUZZ, PIPES APART, BREATH, BODY, ATTACK, RELEASE, GLIDE and PLAY. |
| PLAY | LEGATO: one note at a time; a key pressed while another is held moves the note there without starting it again (the plucked instruments start again). MONO: one note at a time, each key starts it again. POLY: chords. It works on every note sound played from keys: the lead sounds, the left hand, the bass line and a drone sound on another track. The sounds other than the lead's start on POLY. The track's loop and its arpeggio play the same way (see Loops, and The arpeggio). The drone's track and a drum sound have none. |
| TONE | 0 to 100: darker to brighter. |
| BUZZ | 0 to 100: the reed's buzz. The sound stays as loud at any BUZZ. |
| PIPES APART | 0 to 40 cents: how far apart two pipes are tuned, for the beating of a mijwiz. |
| BREATH | 0 to 100: air in the sound. |
| BODY | 0 to 100: where the body's resonance sits, low to high. |
| DOUBLE | OFF, OCT DOWN, OCT UP: a second, softer note an octave down or up with each lead note. |
| ATTACK | 5 ms to 2.0 s. On the plucked instruments, BUZUQ, OUD and QANUN, up to 30 ms keeps the pluck sharp. Longer, the pluck fades in, fully from 100 ms. |
| RELEASE | 10 ms to 4.0 s. |
| GLIDE | 0 to 500 ms: how long each new note slides from the last one. On the sounds other than the lead's, it is the slide of LEGATO. |
| TRANSPOSE | -12 to +12 semitones, for this sound. Track 1's also moves the drone, the left hand and the bass line. The drums stay. |
| TUNE | -50 to +50 cents, for this sound. Track 1's also tunes the drone, the left hand and the bass line. |
| VEL AMOUNT | 0 to 100: how much the velocity changes the loudness. |
| BEND RANGE | 1/4 TONE, 1/2 TONE, 1 TONE, 1 1/2 TONE: how far key pressure and a MIDI pitch wheel bend this sound. Track 1's is also how far key pressure bends the left hand and the bass line. |
| PICKING | SINGLE or TREMOLO. With TREMOLO, a BUZUQ, OUD or QANUN sound is struck again and again while the key is held, at its ORN SPEED. |
| Rows 5 and 6 | The picked track's arpeggio (see The arpeggio). |
| POLY GLIDE | OFF or ON for the picked track, with PLAY on POLY. ON: each new note slides in from the track's nearest note still sounding, in about GLIDE's time, longer for a wide jump. Notes pressed together do not slide into each other. GLIDE at 0, or a jump of more than two octaves: no slide. With PLAY on LEGATO or MONO it shows "--". Each jam keeps its own. |

---

## 19. The ORNAMENTS page

Press LFO. The vibrato and the ornaments, the drone, and a few settings. Rows 1 and 2 edit the same track's sound as the SOUND page, and the line under the title says whose, as in TRACK 3 BUZUQ (see The SOUND page). PRESSURE, the drone and row 4 are shared by all the tracks. The LEAN bar at the right shows how hard you press a key (see Velocity and key pressure).

| Row | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| 1 | VIB SPEED | VIB DEPTH | VIB DELAY | ORNAMENT |
| 2 | ORN SPEED | HOW OFTEN | TRILL TO | PRESSURE |
| 3 | DRONE | SOUND | DRONE VOL | DRONE PITCH |
| 4 | HOME SCENE | PRESSURE SENS | USB PORT | KEY TOUCH |

| Knob | What it does |
| --- | --- |
| VIB SPEED | 2.0 to 9.0 Hz. |
| VIB DEPTH | 0 to 100. |
| VIB DELAY | 0 to 1.5 s: the sound's vibrato comes in after this long. The drone and the left hand get a lighter vibrato, from track 1's. |
| ORNAMENT | For lead sounds. OFF. MORDENT: a quick step up to the next note and back as each note starts. TURN: up, back, down, back. SCOOP: each note slides up into place. TRILL: the note and the next one in turn while the key is held. SHAKE: the pitch rocks up toward the next note and back while the key is held. AUTO, as DABKE starts: now and then, as HOW OFTEN says, a grace note, a scoop, a turn or two graces, and on some held notes a shake. |
| ORN SPEED | 4.0 to 24.0 Hz: how fast the ornaments move, and the TREMOLO picking. |
| HOW OFTEN | 0 to 100 %: how often AUTO ornaments a note. |
| TRILL TO | The neighbouring notes the ornaments go to: NEXT NOTE (the maqam's own neighbours, as tuned), 1/2 TONE or 1/4 TONE. |
| PRESSURE | NOTHING, BEND UP, BEND DOWN, VIBRATO, BRIGHTER (see Velocity and key pressure). |
| DRONE, SOUND, DRONE VOL, DRONE PITCH | The drone (see The drone). |
| HOME SCENE | PORTRAIT, STAGE, DANCERS, CASSETTE: the picture on the home page. |
| PRESSURE SENS | -5 to +5, +2 as DABKE starts: how much press gives all of PRESSURE. Higher needs less (see Velocity and key pressure). |
| USB PORT | COMPUTER, as DABKE starts, or AUTO (see The Akai MIDImix). Also on the MAQAM page's TUNING row. |
| KEY TOUCH | PLAIN or VELOCITY (see Velocity and key pressure). Also on the MAQAM page's TUNING row. |

---

## 20. The EFFECTS page

Press FX. FX again shows the next row, when you let go of it, and SELECT turns the rows too. Hold FX a second and the row shown goes back to its start values, as DABKE starts them: the screen says so, and the row stays shown. On one of the track's rows, it puts back that track's alone.

The first three rows are the picked track's own, and their title says whose, as in TRACK 3 SENDS. The rest work on the whole song and are the same whichever track is picked: their titles start with ALL TRACKS, and the MASTER EQ is last. A ready sound or a MY SOUND never changes them, on any track. As DABKE starts, the page opens on the track's SENDS.

![The EFFECTS page, row 1: track 1's SENDS, DELAY SEND 0, REVERB SEND 40, CHORUS 0, DRIVE OFF](img/fx-1.png "The EFFECTS page, row 1: TRACK 1 SENDS")

| Row | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| 1 SENDS | DELAY SEND | REVERB SEND | CHORUS | DRIVE |
| 2 TONE | LOW | MID | HIGH | CUTOFF |
| 3 MOVE | PAN | CHOP SPEED | CHOP DEPTH | (none) |
| 4 ALL TRACKS DELAY AND REVERB | DELAY TIME | REPEATS | DELAY MIX | REVERB MIX |
| 5 ALL TRACKS REVERB | REVERB | SIZE | DAMP | PRE |
| 6 ALL TRACKS WEDDING PA | DRIVE | CHORUS | WEDDING PA | BRIGHTNESS |
| 7 ALL TRACKS TAPE | WOBBLE | TAPE AGE | HISS | DELAY SYNC |
| 8 MASTER EQ | LOW | MID | HIGH | (none) |

| Knob | What it does |
| --- | --- |
| DELAY SEND, REVERB SEND | The picked track's sends, as on the home page's MIX row (see The home page). |
| CHORUS, row 1 | The picked track's own chorus, as on the home page. A drum sound has none. |
| DRIVE, row 1 | The picked track's own drive: OFF as DABKE starts, up to 100, the track pushed into a soft distortion and kept as loud as before. |
| LOW, row 2 | LESS or MORE of the track's lows under 150 Hz, FLAT in the middle, as on the home page. |
| MID, row 2 | LESS or MORE of the track's middle, a wide bell at 1 kHz. |
| HIGH, row 2 | LESS or MORE of the track's highs over 3 kHz. |
| CUTOFF | The track's filter, as on the home page. |
| PAN | Where the track sits, from LEFT 100 to RIGHT 100, CENTRE as DABKE starts. |
| CHOP SPEED | How fast CHOP DEPTH cuts the track in and out, in time with the tempo: 1/4, 1/8, 1/8T, 1/16 (as DABKE starts), 1/16T, 1/32. |
| CHOP DEPTH | OFF as DABKE starts, up to 100, where the track is silent between the pulses. |
| DELAY TIME | 60 to 700 ms, 300 ms as DABKE starts. Changing it bends what is already in the echo, as a tape echo does. With DELAY SYNC on 1/8, 3/16 or 1/4 it shows `--`, and turning it says DELAY SYNC SETS THE TIME. |
| REPEATS | 0 to 90. |
| DELAY MIX | 0 to 100, 30 as DABKE starts: how loud the delay is, for the whole song. Each track's DELAY SEND sets how much of that track goes into it. They start at 0, so turn a track's DELAY SEND up to hear its echo. |
| REVERB MIX | 0 to 100, 60 as DABKE starts: how loud the reverb is, for the whole song. Each track's REVERB SEND sets how much of that track goes into it. |
| REVERB | The reverb's kind. ROOM: close walls, short and bright, 0.25 to 1.1 s. HALL, as DABKE starts: 0.7 to 8 s. TEMPLE: stone walls that answer first, dark and long, 3 to 12 s. |
| SIZE | 0 to 100: how long the reverb rings, within its kind, said as SMALL, MEDIUM, LARGE or HUGE. 35 as DABKE starts. It is also ANSWER's REVERB DECAY. |
| DAMP | 0 to 100: how soon its highs die away. 50 as DABKE starts. |
| PRE | 0 to 90 ms: how long before the reverb comes in. 20 MS as DABKE starts. |
| DRIVE, row 6 | 0 to 100: the lead, the drone and the left hand pushed into distortion. The bass and the drums stay clean. |
| CHORUS, row 6 | 0 to 100: one chorus for the whole song, on the lead, the drone and the left hand. |
| WEDDING PA | 0 to 100: the whole sound through a wedding hall's PA, with no lows, a horn's honk, pushed hard, with the hall's slap-back. |
| BRIGHTNESS | 0 to 100: a filter on the whole sound. 100 is open. |
| WOBBLE | 0 to 100: the pitch wobbles, as on an old cassette. |
| TAPE AGE | 0 to 100: a worn tape, saturated, with fewer highs and lows. |
| HISS | 0 to 100: tape hiss. |
| DELAY SYNC | OWN TIME (DELAY TIME), or 1/8, 3/16, 1/4: the echo in time with the tempo. |
| LOW, row 8 | A shelf under 250 Hz. |
| MID, row 8 | A wide bell at 1 kHz. |
| HIGH, row 8 | A shelf over 3.5 kHz. |

![The EFFECTS page, row 3: track 1's MOVE, PAN LEFT 40, CHOP SPEED 1/8, CHOP DEPTH 60](img/fx-move.png "The EFFECTS page, row 3: TRACK 1 MOVE")

MOVE works on any sound and on everything the track plays, the rhythm's hits on it too. Its knobs cannot be locked to a step, and a recording does not keep their moves.

![The EFFECTS page, row 5: ALL TRACKS REVERB on TEMPLE, SIZE MEDIUM 35, DAMP 50, PRE 20 MS](img/fx-reverb.png "The EFFECTS page, row 5: ALL TRACKS REVERB")

The MASTER EQ is the last thing on the whole sound, after every effect. LOW, MID and HIGH each go from -24 dB, shown as OFF (that band about 40 dB down), to +12 dB. While all three are at 0 dB, the MASTER EQ is out of the sound.

### The background's rows

Hold SEL and press the ninth white key, G4: rows 1 to 3 become the background's, the rhythm's drums, which are every track with a drum sound. Each knob there moves all the drum tracks together and shows their middle. BACKGROUND SENDS has their DELAY SEND, REVERB SEND and DRIVE, and no CHORUS: it shows `--`. BACKGROUND TONE has their LOW, MID and HIGH, and KIT TONE, the drums' highs, as on the RHYTHM page. BACKGROUND MOVE has their PAN, CHOP SPEED and CHOP DEPTH. With no drum sound on any track, the knobs show `--`, and turning them says NO TRACK HAS A DRUM SOUND. Hold SEL and press a track's key to give the rows back to that track.

---

## 21. The RHYTHM page

Press GLO. GLO again shows the next row. SELECT turns the rhythm, as PRESET does. The page has the rhythm's feel, its added voices and fill-ins, the left hand, and the drum kit.

| Row | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| 1 | SWING | ACCENT | VARIATION | LOOSENESS |
| 2 | ADD CLAPS | ADD RIQ | ADD SAGAT | ADD KICK |
| 3 | AUTO FILL | FILL IS | ADD RHYTHM | SYNC START |
| 4 | LEFT KEYS | BASS PLAYS | BACKING | CHORD TYPE |
| 5 | LEFT SOUND | BASS SOUND | BASS TONE | BASS DECAY |
| 6 | DRUM | DRUM LEVEL | DRUM TUNE | DRUM DECAY |
| 7 | KIT TUNE | KIT LENGTH | KIT TONE | LOW / HIGH |
| 8 | KICK | DARBUKA | CLAPS | RIQ, SAGAT |

| Knob | What it does |
| --- | --- |
| SWING | 0 to 100: every second step a little late. CHAABI 6/8 does not swing. |
| ACCENT | 0 to 100: how much louder the accented hits are. |
| VARIATION | PLAIN. BUSY: the ka fills every gap, the riq on every second step. HEAVY: the tabl and the kick double the dums, the tabl's stick and the claps double the teks. BY ITSELF: busy every fourth bar, heavy in the sixth of every eight. |
| LOOSENESS | 0 to 100: each hit a little louder or softer, at random. |
| ADD CLAPS | Claps with the teks. |
| ADD RIQ | The riq on the eighths. |
| ADD SAGAT | The sagat on every beat, and in most rhythms on the half beats too. |
| ADD KICK | A kick on every beat. |
| AUTO FILL | NEVER, 2 BARS, 4 BARS, 8 BARS, 16 BARS: a fill-in every that many bars. |
| FILL IS | ROLL: tek and ka in turn, louder and louder, a dum on each beat. BREAK: silence, then tek, slap, clap and stick together on the last step. STOPS: the band hits each beat together. |
| ADD RHYTHM | NONE, or a second rhythm playing along with the first. The bottom line shows both. |
| SYNC START | OFF or ON (see The left hand, bass and backing). |
| LEFT KEYS, BASS PLAYS, BACKING, CHORD TYPE | See The left hand, bass and backing. |
| LEFT SOUND | Track 3's sound: the lead's thirteen instruments. STRINGS as DABKE starts. |
| BASS SOUND | ROUND, SYNTH, BUZZ, WOODY, PICKED. |
| BASS TONE | 60 to 2500 Hz: how bright the bass is. |
| BASS DECAY | 30 % to 300 %: how long the bass note's pluck lasts. |
| DRUM | One of the thirteen drums for the next three knobs: DUM, TEK, KA, SLAP, TABL, STICK, RIQ, DAF, SAGAT, KICK, CLAP, SNARE, SHAKER. |
| DRUM LEVEL | 0 to 100. |
| DRUM TUNE | 25 % to 400 %. |
| DRUM DECAY | 20 % to 500 %. |
| KIT TUNE | 50 % to 200 %: every drum. |
| KIT LENGTH | 40 % to 250 %: every drum's decay. |
| KIT TONE | 0 to 100: the drums' highs. 100 is open. |
| LOW / HIGH | -100 to +100: the balance between the low drums (dum, tabl, daf, kick) and the others. Above 0 the low drums go down, below 0 the others. |
| Row 8 | KICK, DARBUKA, CLAPS and RIQ, SAGAT: the volumes of tracks 5 to 8, the same as their LEVEL on the MIXER and their MIDImix faders. |

The rhythm's added voices, variations and fill-ins play only on the tracks that follow the rhythm, never on yours.

---

## 22. The EDIT page and the MIXER

Tap EDIT: the EDIT page. EDIT again shows its next row, and SELECT turns the rows too. Held a second, EDIT turns step mode on or off instead (see Steps and locks). Held while you press a key, it tunes that key (see A quarter tone on any note).

| Row | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- |
| 1 STEPS | TRACK | LENGTH | DRUM | PITCH STEPS |
| 2 SCENE | FADE | TOP SOUND | LOOP SPEED | (none) |
| 3 MIXER | LEVEL | FX | MUTE | SOLO |
| 4 ANSWER | ANSWER | ARP RATE | CHANCE | ATTACK |
| 5 ANSWER MIX | REVERB DECAY | REVERB AMT | CLOUD | MAIN |
| 6 ANSWER VOICES | VOICE 1 | VOICE 2 | VOICE 3 | DELAY |

| Knob | What it does |
| --- | --- |
| TRACK | The picked track, TRACK 1 to TRACK 8, as SEL held with a white key picks it. |
| LENGTH | The picked track one bar long or two, shown in steps (16 STEPS). A loop played live can also be as long as it was played (64 PLAYED). |
| DRUM | On a drum track: the drum a tapped step gets, the track's drums in turn. You hear each drum it lands on, and in step mode the white keys show that drum's steps alone: a tap adds or takes away that drum alone. On a note track it shows THE KEYS: a tap adds the keys' notes. |
| PITCH STEPS | FULL: the PITCH knobs and the MIDImix's top knobs move by semitones. MICRO: by quarter tones. The same knob as on the MAQAM page. |
| FADE | The scene fader, 0 to 100, TOP from 97 up (see The scene). |
| TOP SOUND | NONE, or TURN: CLEAR. Turn it to clear the top sound. |
| LOOP SPEED | HALF, NORMAL or DOUBLE: the picked track's loop against the same drums (see Loops). "--" on a track with no loop of a note sound. |
| LEVEL, FX, MUTE, SOLO | The MIXER (below). |
| Rows 4 to 6 | ANSWER (see ANSWER). |

### The MIXER

The MIXER is the EDIT page's third row: press EDIT until the screen says EDIT: TRACK 1 MIXER. Its knobs act on the picked track.

![The MIXER with track 1 picked: TRACK 1 MIJWIZ on top, the eight tracks and the background side by side, LEVEL 80, FX ON, MUTE OFF, SOLO OFF](img/fx-mix.png "The MIXER, track 1 picked, the rhythm running")

The page shows the eight tracks and the background, BG, side by side. Each has its LEVEL as a red fader, grey while it is silent (muted, or another track soloed), with how loud it plays now beside it. Under it, FX (faint while its effects are out, - while it has none set), then M on a dark box while it is muted and S on a red one while it is soloed. The picked track's number is red, and its name and sound are on top. While any track is soloed, SOLO ON shows above them in red.

| Knob | What it does |
| --- | --- |
| LEVEL | The track's volume, 0 to 100, as its MIDImix fader. |
| FX | Left: the track's effects out, its delay and reverb sends, its CHORUS, DRIVE, LOW, MID and HIGH, each kept as set (TRACK 3: EFFECTS OFF). Right: back in (TRACK 3: EFFECTS ON). It shows `-` while the track has none of them set. |
| MUTE | Right: the track muted (TRACK 3: MUTE ON). Left: on again (TRACK 3: MUTE OFF). |
| SOLO | Right: the track soloed (TRACK 2: SOLO ON), and only soloed tracks are heard. Left: off. With several soloed, all of them are heard. |

A muted track is silent from its next note's first sample, and its line on the home page says MUTED. MUTE and FX are kept with the settings. SOLO never is: after a power-off, nothing is soloed.

Hold SEL and press the ninth white key, G4, for the background's MIXER (BACKGROUND MIXER). LEVEL is then DRUMS, the volume of all the drums together, and FX, MUTE and SOLO act on every track with a drum sound, as in BACKGROUND MUTE ON. Hold SEL and press a track's key to give the row back to that track.

### The scene

FADE moves between two settings of the tracks: the sound as set, and a top sound. Each track's DELAY SEND, CUTOFF, PITCH and LEVEL can have a top value.

1. Turn FADE to its top, 97 and up. The screen says FADER UP: THIS IS THE TOP SOUND.
2. Move the controls you want to change, on the home page or on the MIDImix's strips: you set their top values.
3. Turn FADE down: the sound as set (FADER DOWN: THE SOUND AS SET). In between, those controls move from their set values toward their top values.

The other controls, CHORUS among them, have no top value: with FADE at its top they change the sound as set.

Turn TOP SOUND to clear the top sound (TOP SOUND CLEARED). The top sound is kept with the settings. FADE's place is not: DABKE starts with it at 0.

---

## 23. The Akai MIDImix

An Akai MIDImix on the FM-1's USB port works as DABKE's mixer: a strip for each track. Nothing on DABKE works only from the MIDImix. Every control has its place on the FM-1 too.

![The ORNAMENTS page, row 4: HOME SCENE, PRESSURE SENS, USB PORT and KEY TOUCH](img/orn-4.png "The ORNAMENTS page, row 4: USB PORT on K3")

To use it, set USB PORT (the ORNAMENTS page, row 4, K3) to AUTO and plug the MIDImix into the FM-1's USB port. With AUTO and no computer on the port, the port looks for a controller in turns, from 30 seconds after the FM-1 starts. The screen says CONTROLLER READY when it finds one, and CONTROLLER UNPLUGGED when it goes. With COMPUTER, as DABKE starts, the port stays a computer's. In AUTO the port also takes another USB MIDI controller, such as a keyboard.

DABKE reads the MIDImix as it comes from the factory, on channel 1.

| MIDImix | What it does | On the FM-1 |
| --- | --- | --- |
| Strips 1 to 8 | Tracks 1 to 8. Nothing on a strip picks its track. | The picked track: SEL held and a white key |
| Fader | The track's LEVEL. | K4 on the home page, or LEVEL on the MIXER |
| Knobs | The track's controls on the layer shown (below). | The home page and the EFFECTS page |
| SOLO, tapped | The knobs' next layer: SOUND, SENDS, MOVE, EQ, then SOUND again. The screen says which, as in KNOBS: SENDS, with the knobs' names. | |
| SOLO held, and a MUTE | That track alone is heard (TRACK 3: SOLO ON). The same again: every track back (TRACK 3: SOLO OFF, ALL BACK). One at a time, and never kept. | SOLO on the MIXER |
| MUTE | The track muted, or on again. Lit while it is muted, or left out by a SOLO. | MUTE on the MIXER |
| REC ARM | Freezes the track, or lets it go, as REC does. Lit while the track holds anything. Held a second: the track cleared, as SEQ held a second clears it. | REC, and SEQ held a second |
| BANK LEFT, BANK RIGHT | The sound before or after, on the track whose strip you touched last, or on the picked track if you picked it after that. The keys stay where they are. | SELECT on the home page |
| Master fader | The whole level, live. Never kept: full again when the FM-1 starts and when the MIDImix is unplugged. | MASTER |

| Layer | BANK lights | Top knob | Middle knob | Bottom knob |
| --- | --- | --- | --- | --- |
| SOUND, as it starts | None | PITCH | CUTOFF | DRIVE |
| SENDS | LEFT | DELAY SEND | REVERB SEND | CHORUS, on a note sound |
| MOVE | RIGHT | PAN | CHOP SPEED | CHOP DEPTH |
| EQ | Both | HIGH | MID | LOW |

Each knob is its own strip's track's: PITCH slides a note sounding to its new pitch (see The home page), and the rest are the knobs of the home page and the EFFECTS page's SENDS, TONE and MOVE rows. Up to 0.22 the bottom knob was CHORUS, and SOLO's one other layer, EFFECTS, had DELAY SEND, DELAY TIME and REVERB SEND. The song's DELAY MIX, DELAY TIME and REVERB MIX are on the EFFECTS page.

A fader or a knob moves its own strip's track and never picks it: the keys stay where they are while you ride another track. The screen says what moved, for example TRACK 6: LEVEL 70. The SEND ALL button sends every value at once: DABKE takes them all and says nothing. No light blinks: each one shows what its label says. The MIDImix lights SOLO only while it is held, so BANK LEFT and RIGHT show the layer instead.

REC ARM held a second clears its track only once DABKE has seen the MIDImix let go of a button since the FM-1 started. Until then, and on a MIDImix that sends no button releases, a REC ARM press is a tap however long you hold it.

In step mode, with a step held, a strip's knob or fader is locked on that step, but not CHORUS or MOVE's knobs: the screen says so, as in CHORUS CANNOT BE LOCKED TO A STEP. While a track records its loop, its PITCH, CUTOFF and sends are kept as locks on the steps the recording passes. Its fader and its other knobs are not.

---

## 24. MIDI and USB audio

On a computer, the FM-1 shows up as DABKE FM-1. DABKE has no Bluetooth.

MIDI comes in over USB and the FM-1's TRS MIDI jack. Notes on any channel play the picked track, as the keys would, and ANSWER answers them. With track 1 picked and LEFT KEYS on SPLIT or BASS, notes under C4 go to the left hand. Notes under E1 do not play: on channel 1 they are the MIDImix's buttons. A pitch wheel bends the lead sounds, each by its own BEND RANGE, and a mod wheel adds vibrato. Notes from MIDI get the maqam's quarter tones too.

The MIDImix's messages work from any MIDI input on channel 1, so a computer can send them: the strips' knobs and faders as control changes 16 to 31 and 46 to 61, the master fader as 62, and the buttons as notes 1 to 27.

MIDI goes out over USB: the keys' notes on channel 1, with the velocity they were played at and the octave. Drum keys and the steps in step mode send nothing, and the pressure is not sent. DABKE keeps its own tempo: it does not follow MIDI clock and does not send it.

Over the USB cable the FM-1 is also a sound card. Your computer can record DABKE from the input named DABKE FM-1. It records DABKE alone, at MASTER's volume, never what the computer plays. The computer can also play through the FM-1: choose DABKE FM-1 as its output, and you hear it from the FM-1's speaker and headphones, mixed with DABKE, at MASTER's volume.

---

## 25. Troubleshooting

**No sound.** Turn MASTER up, and the MIDImix's master fader if one is plugged in: while it is down, the home page says MIDIMIX MASTER and its value on the picture's corner. A track's LEVEL is K4 on the home page, or its MIDImix fader. A muted track's line says MUTED: switch it on with MUTE on the MIXER (the EDIT page's third row), or MUTE on the MIDImix. While any track is soloed, only the soloed ones are heard. The background's MUTE silences every track with a drum sound.

**No echo.** Each track's DELAY SEND starts at 0. Turn it up on the home page's MIX row (K1), or with the strip's top knob on the MIDImix's SENDS layer. The DELAY MIX, K3 of the EFFECTS page's ALL TRACKS DELAY AND REVERB row, sets how loud the echo is.

**A note goes on after I let go.** The track is frozen: REC is lit and its line says FROZEN. Press that note's lit key again, or REC, to let it go. PLAY stops every frozen track.

**A key on a frozen track does not move its note.** Since 0.38 a key plays on top of what the track holds. To add it to the hold, hold it and press REC.

**SEQ does not record.** The track has a loop already, and SEQ stops it or plays it again. Hold EDIT and tap SEQ to record on top of it, or hold SEQ a second to clear it, then tap SEQ to record.

**ANSWER plays nothing.** Check ANSWER is ON or ARP, that a VOICE is not OFF, and CHANCE and CLOUD (the EDIT page's ANSWER rows). On ARP it plays only while you hold keys, REC holds notes, or the track's arpeggio runs. A drum sound has no notes to answer. When the FM-1 is busy, an answer that finds no room is not played.

**The answer plays another track's notes.** It is locked to that track (see Locking the answer to a track). Pick that track and press REC, or each of its lit keys, to let it go. A short press of its REC ARM on the MIDImix lets it go too.

**I cannot keep a sound.** KEEP THE SOUND is gone: SAVE keeps whole jams now. The MY SOUNDs you kept before stay on every list.

**A key does not bend.** Only F3 to C5 sense pressure: the top seven keys, C#5 to G5, do not. Check that PRESSURE is not on NOTHING (the ORNAMENTS page, row 2, K4). Drum tracks have no pressure, a loop playing back does not bend, and the drone does not bend. BRIGHTER does not change ORGAN, BUZUQ, OUD, QANUN or the bass sounds.

**The drone is silent.** Check DRONE and DRONE VOL (the ORNAMENTS page, row 3). The drone sounds only while you play the lead, the rhythm runs, the left hand holds a chord, or you play its track.

**A left key does not start the rhythm.** SYNC START needs track 1 picked, LEFT KEYS on SPLIT or BASS, and step mode off.

**The MIDImix does nothing.** Set USB PORT to AUTO. With a computer on the port, the port stays the computer's. After the FM-1 starts, the port looks for a controller only after 30 seconds. Wait for CONTROLLER READY.

**My changes were not kept.** DABKE saves the jam you are in only when nothing sounds: the rhythm stopped, no note sounding or frozen, and the sound faded out. Press PLAY to stop everything and wait a few seconds before you switch the FM-1 off. To keep a jam for good, SAVE it in a place.

**DABKE started fresh.** Another firmware installed since may have written over DABKE's saves (see Install). So does putting 0.22 or an older DABKE back after 0.38 or later.

**TOO MANY NOTES TO KEEP.** The jam has too many notes and locks for one place. Clear a loop or some locks, then SAVE again.

**Notes stop early.** DABKE plays up to 16 notes at once besides the drone, and fewer when the FM-1 is busy. A note you let go stops first, the frozen notes, latched arpeggios, backing and bass line last (see How many notes, in Sounds).

**NO ROOM FOR MORE NOTES, NO ROOM FOR MORE LOCKS.** A track holds 128 notes, all the tracks 512, and all the locks 240. Clear a loop you no longer need (SEQ held a second on its track), or remove some steps or locks.

**CANNOT BE LOCKED TO A STEP.** That control cannot hold a value of its own on a step. The tempo, the rhythm, choices such as ORNAMENT, each track's CHORUS, MOVE's knobs, the MIXER's MUTE, FX and SOLO, the MASTER EQ, FADE and ANSWER's knobs are among them.

**The installer or the Backup page does not find the FM-1.** Use Chrome or Edge, and allow MIDI when the browser asks. Close other programs that use the FM-1's MIDI port.

**An install stays at 0%.** The computer, or a USB hub between it and the FM-1, has lost the FM-1. Pull the cable out (with a hub, the hub's own cable), plug it back in and press Install again. The FM-1 waits in its update mode until the install is finished.

**DABKE SAFE MODE on the screen.** DABKE failed twice while starting. There is no sound, but USB works: install DABKE again from the web installer. PLAY tries starting DABKE again. REC puts the FM-1 in the chip's own update mode.

---

## 26. Credits

DABKE is made by STUDIOMORPHIK and built on fm1-base by Charles Vestal and felucca-bsp, from Felucca by Leo Kuroshita (Hügelton Instruments). Licence MPL-2.0. Source at [github.com/wissamsader/dabke](https://github.com/wissamsader/dabke).
