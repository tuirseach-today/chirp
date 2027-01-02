# Chirp user guide

Chirp 1.8 is unofficial firmware for the Erica Synths LXR-02, based on [OpenElixir-02 by tunefish777](https://github.com/tunefish777/openelixir-02) v1.5. This guide covers what both add to the stock machine. Features marked **T** (for tweaked) are only in Chirp.

Just want the new features? Read the shorter [Chirp manual](MANUAL.md).

## Cheat sheet

The 16 step buttons double as function buttons: 1–7 are the parts, 8 KIT, 9 MORPH, 10 SONG, 11 PROJECT, 12 CONFIG, 13 RELOAD, 14 LAST STEP, 15 FX and 16 PATTERN.

### Playing live, on the PERF page

| To do this | Do this |  |
| --- | --- | --- |
| Mute or unmute a part | Press the part |  |
| Solo a part | SHIFT + part; same again to end | T |
| Solo several parts | Hold SHIFT, press each part | T |
| Play a fill | Hold step 1–7; `rol` sets the speed |  |
| Sweep the fill speed hit by hit | Hold the step, then SHIFT + turn `rol` | T |
| Repeat the last few steps of everything | Hold step 9–16 | T |
| Play a part’s sample backwards | Hold step 8, press the part | T |
| Random sound on every hit | Hold PERF, then MORPH; encoder sets how much | T |
| Pitch everything up or down | Second screen, turn `pit` | T |
| Jump by octaves, or back to 0 | SHIFT + turn `pit` | T |
| Morph towards another kit | Turn `mrp` |  |
| DJ filter | Second screen: `dj` and `res` |  |

### Making sounds and patterns, from any page

| To do this | Do this |  |
| --- | --- | --- |
| Random sound | Hold SHIFT + KIT, press a part | T |
| Random pattern | Hold SHIFT + PATTERN, press a part | T |
| Vary the current pattern | Hold SHIFT + MORPH, press a part | T |
| Write a melody | Hold SHIFT + OSC, press a part | T |
| The same for all parts | Keep holding, click the encoder | T |
| Undo and redo | Keep holding, turn the encoder | T |
| Play a sample | OSC page, turn `wav` past the last waveform | T |
| Reverse a sample on one step | Step settings, turn on `rev` | T |
| Slide to a step’s note | Step settings, turn up `sld` | T |
| Change a part’s engine | Select the part, press and release SHIFT + KIT |  |
| Step settings | Press VOICE again, then a step |  |
| Euclid generator | SHIFT + PERF |  |
| Set the track length | SHIFT + LAST STEP; again for all parts |  |
| See a value in full | Click the encoder on it |  |

### Loading and saving

| To do this | Do this |  |
| --- | --- | --- |
| Choose the kit to morph to | LOAD + MORPH |  |
| Save a morph as a new kit | SAVE + MORPH | T |
| Load one part from another kit | LOAD + step 1–7 |  |
| Load or save a kit | LOAD or SAVE + KIT |  |
| Load or save a pattern | LOAD or SAVE + PATTERN |  |
| Save everything for good | SAVE + PROJECT |  |

## Playing live

Everything here is on the PERF page. Press PERF again to move between its two screens of four knobs.

| Screen | Knob 1 | Knob 2 | Knob 3 | Knob 4 |
| --- | --- | --- | --- | --- |
| 1 | `bpm` tempo | `rol` fill speed | `mrp` morph | `srt` sample rate |
| 2 | `shu` shuffle | `dj` filter | `res` resonance | `pit` pitch (T) |

### Mute and solo (T)

The lit part buttons are the ones you can hear.

- **Mute:** press a part. Press it again to bring it back.
- **Solo:** SHIFT + part.
- **Group solo:** keep SHIFT held and press more parts, such as kick and hats.
- **Move the solo:** SHIFT + a different part.
- **End it:** SHIFT + a soloed part. Your mutes return to how they were before the solo.
- **Build back up:** during a solo, press parts without SHIFT to bring them in one at a time.
- **Check it:** hold SHIFT during a solo and the display lists the parts you can hear.

On every other page, SHIFT + part mutes instead of soloing.

### Pattern pitch (T)

`pit` moves every part up or down together, by up to two octaves. It works at once, so sounds that are still ringing bend with it.

- Turning it moves in semitones. SHIFT + turning jumps to the next octave and always stops at 0.
- It covers every engine, your samples and the noise in snares and hats. Samples get longer as they go down, but the tempo stays the same.
- Attack clicks, effects and MIDI notes stay at their normal pitch.
- It stays put when you change pattern or kit, isn’t saved, and starts at 0 when you switch on.

### Fills

1. With the sequencer running, hold one of steps 1–7 to play a fill on that part. The display shows the part and the speed.
2. Turn `rol` to change the speed. The list runs from one hit up to 128 per bar. Everything above 16 is T.
3. To sweep hit by hit, keep the step held, then hold SHIFT and turn `rol`. It covers every number from 1 to 128 (T).

Hold the step before SHIFT, because SHIFT + step on its own opens other menus. Fills also play on muted parts. Long sounds turn into a buzz at high speeds, because each hit restarts the sound.

### Beat repeat (T)

Hold one of steps 9–16 while the pattern plays, and every part loops the steps you just heard. The button sets how many.

| Hold step | Repeats the last |
| --- | --- |
| 9 | 16 steps (4 beats) |
| 10 | 8 steps (2 beats) |
| 11 | 6 steps |
| 12 | 4 steps (1 beat) |
| 13 | 3 steps |
| 14 | 2 steps |
| 15 | 1 step |
| 16 | Half a step |

- It starts on the next step and loops for as long as you hold. The display shows the length.
- Press another of these buttons to change length while it loops. Moving from 12 to 16 makes a build-up. Let go of it and you’re back on the one you’re still holding.
- When you release them all, the pattern carries on from where it would have been.
- Mutes, solos, `pit` and the other knobs work during a repeat. Steps with a probability play the same way each time round.
- Just after pressing play, it waits until enough steps have played.
- REC doesn’t record the repeats.

### Live reverse (T)

Hold step 8 and press a part to play its sample backwards. It turns round at once, even in the middle of a hit, and new hits are reversed too.

Press more parts to add them, or the same part again to take it out. The display lists the reversed parts. Let go of step 8 and everything plays forwards again.

Parts that don’t play a sample can’t be reversed, and the display says so. A step that already has `rev` on plays forwards while you hold. CL HH and OP HH reverse together.

While you hold step 8, SHIFT + part still solos.

### Random hits (T)

Hold PERF, then hold MORPH (step 9). Every hit on every part now gets its own random sound, fills and beat repeats included. You can let go of PERF once MORPH is down.

Turn the encoder to set the amount from 5% to 100%, in steps of 5. The display shows it, as in `Random hits  50%`. Low settings make small changes to your own kit. Higher ones throw in completely new sounds more often, and at 100% every hit is one. The amount goes back to 50% when you switch off.

Press parts while you hold to randomise only those. The display lists them. Press one again to take it out.

Parts that play a sample can jump to other samples. Volume, pan, outputs, LFO settings and each part’s engine stay the same, and so does anything a step sets with `dst` and `val`.

Let go of MORPH and each part returns to your kit’s sound on its next hit. Nothing is saved or changed.

PERF changes screen when you let go of it, so holding it for this doesn’t flip the screen.

### DJ filter

`dj` filters the final mix. Left of centre is a low-pass that closes to 40 Hz, right of centre is a high-pass that opens to 8 kHz, and the centre is off. `res` adds a peak at the cutoff. Neither is saved.

### Bigger knob steps

Hold SHIFT while turning most knobs to move about 8 times faster. Two-sided values such as pan stop at their centre on the way.

## Randomiser (T)

Three step buttons make new material for one part or for all of them, from any page.

1. Hold SHIFT, then hold one of the step buttons below. You can let go of SHIFT now.
2. Press a part to change it, or click the encoder to change all of them. Press again for another result.
3. Keep holding and turn the encoder left to go back through the last 8 changes, or right to go forward. RELOAD also goes one step back.

| Hold SHIFT and | Each press gives you |
| --- | --- |
| KIT (step 8) | A new random sound, including the engine and sometimes one of your samples |
| PATTERN (step 16) | A new pattern in a style that suits the part, such as kicks on the beat |
| MORPH (step 9) | A variation of the pattern that is already there |

The display shows what changed and where you are in the history. `3/5` means the third of five changes.

### How random is it?

Press and release SHIFT + MORPH without doing anything else to open the Random page. Its four knobs go from 0 to 100.

| Knob | What it sets |
| --- | --- |
| `var` | How many steps a variation adds, removes or moves |
| `vel` | How much the velocity varies |
| `flm` | How many steps get a flam or arp |
| `prb` | How many steps only play some of the time |

### Pattern length

A random pattern keeps the length the part already has, and a fresh pattern has 16 steps. For a longer one, set the length first with SHIFT + LAST STEP. At 32 steps or more you get one bar that repeats with small changes.

### Good to know

- Save the kit or pattern if you like the result. Loading another one discards it.
- CL HH and OP HH share one sound, so a new sound for one changes both. Their patterns are separate.
- A new pattern clears that part’s step automation.

## Melodies and slides (T)

Hold SHIFT + OSC to give a part’s hits new notes. It works like the randomiser: press a part, or click the encoder for all of them, and turn the encoder to undo and redo. The rhythm, velocity and everything else about the steps stay the same.

C plays a sound or sample at its own pitch, and every scale starts there. The display shows the first notes of the new melody.

### Scale, range and jumps

Turn the knobs while you hold OSC, or press and release SHIFT + OSC to open the same settings as a page.

| Knob | What it sets |
| --- | --- |
| `scl` | `off`, `min` minor, `maj` major, `7` (C E G A#), `pen` minor pentatonic, `phr` Phrygian dominant, `hir` Hirajoshi |
| `rng` | How far it goes: half an octave, or 1, 2 or 3 octaves |
| `dir` | `up` from C, `dwn` from C, or `+/-` for half of the range each way |
| `jmp` | 0 moves in small steps, 100 leaps around. It also repeats fewer notes as you turn it up |

The scale starts off, and the first melody sets it to minor. With a scale on, the step setting `nte` skips the notes outside it. Turn `scl` back to `off` to use every note.

### Slides

A slide starts a note at the pitch the part has now and glides to its own.

Press OSC again on the melody page, or turn the encoder, for `sld` (how many notes of a new melody slide, in %) and `len` (how long a slide takes, in steps). To set one yourself, use `sld` in the [step settings](#step-settings).

Slide times follow the tempo. In a flam, the slide carries on through the repeats. In an arp, every note slides.

### Good to know

- Save the pattern to keep the notes and slides. The melody settings go back to normal when you switch off.
- A new melody replaces the slides on that part.
- Samples playing backwards don’t slide.
- CL HH and OP HH are one sound, so each slides from whichever played last.
- At 32 steps or more, later bars repeat the first ones with small changes.

## Samples (T)

The LXR can hold up to 31 of your own one-shot samples, with about 5.9 seconds in total. They sit after the normal waveforms, so any part can play one.

### Load your samples

1. Prepare 16-bit WAV files, mono or stereo. Stereo is mixed to mono. Any sample rate from 1 to 200 kHz works, but 44.1 kHz uses the space best.
2. Start each file name with a number, because that sets the order. Keep names to 8 characters, such as `01KICK1.WAV`.
3. Put them in a folder called `SAMPLES` at the top level of the SD card.
4. Put the card in the LXR and switch on. It loads new samples by itself, then shows how many there are and how much space they use.

It only reloads when the files change, or after a firmware update. Files that are the wrong format or don’t fit are skipped, and the display names the first one.

The LXR holds one set at a time. To swap sets, rename the folders on a computer so the one you want is called `SAMPLES`.

### Play a sample

Select a part, open its OSC page and turn `wav` past the last normal waveform to `s01`, `s02` and so on. Click the encoder to see the sample’s name.

| Setting | What it does | Parts |
| --- | --- | --- |
| `coa` | Pitch. 0 is the original pitch | All |
| `sta` | Where the sample starts. It replaces `pwm` when a sample is playing | All |
| `len` | How much plays. 0 plays to the end | Drums 1–3 only |

`len` is on the second screen of the OSC page, and only appears when the part is playing a sample.

### Play it backwards

For single steps, press VOICE again for step mode, press a step and turn on `rev`. It only appears when the part is playing a sample, or when that step chooses one with `dst` and `val`.

A reversed hit ends with its attack, so it swells. The LXR starts it far enough in for the swell to land on that part’s next hit. If the sample is shorter than the gap, it plays straight away and ends early.

`sta`, `len`, `coa` and `pit` all still work. The pitch envelope and the click’s pitch snap are left out, and the volume stays up until the sample has finished.

To reverse a part while you play, see Live reverse.

### Different samples on the two hats

CL HH and OP HH normally share one sound. When it’s a sample, OP HH gets its own `coa`, `fin`, `wav` and `sta`.

1. Select CL HH and choose its sample with `wav`.
2. Select OP HH and open its OSC page. It starts out the same as the closed hat.
3. Turn any of the four knobs. From then on the open hat has its own settings, and CL HH stays as it is.

Each hat also has its own decay on the amp envelope page: `d1` for closed, `d2` for open. Filter, drive, volume and the rest are still shared, and each hat still cuts the other off.

The settings are saved with the kit. If the hats go back to a normal waveform they share everything again, and the open hat’s sample settings return if you choose a sample later. A new random hat sound clears them.

### Good to know

- A new hit cuts off the last one on the same part, with a short fade to avoid a click.
- Envelopes, filter, drive and effects work on samples as they do on any other sound.
- An LFO or velocity aimed at the waveform does nothing while the part plays a sample.
- The Modal engine can’t play samples.
- Kits remember the slot number, not the sample. If you change the set, a kit plays whatever is now in that slot.

## Chopping a break (T)

There are two ways to chop: one hit per sample, or one whole bar with a different start point on each step.

### One hit per sample

Each part plays its own slice, so you can sequence, tune and mute them separately. The JnglFowl demo project, which comes in the Chirp zip, is set up this way.

### One bar, many start points

Each step can change up to two settings for that step only. Use one of them to move the start point.

1. Set the part’s `wav` to a whole bar, for example `13BAR1`.
2. Press VOICE again for step mode, then press the step you want.
3. Turn the encoder until you reach `dst val dst val`.
4. Set `dst` to the part’s start. Drum 1’s shows as `1st`. Click the encoder to read it in full.
5. Set `val` to the start point of the slice.

To find a start point, turn `sta` until the hit you want plays first, and note the number.

You don’t need `len`, because each slice plays until the next one cuts it off. On drums 1–3, set `len` if you want a gap: 32, 45 or 64 lasts 1, 2 or 4 steps.

Turn on `rev` for a step to play just that slice backwards, up to the next step that plays.

## Morphing and saving a morph

Morphing slides every setting from your current kit towards a second one. In Chirp, you can keep any point in between as a new kit.

### Morph

1. Load the kit you want to start from.
2. Press LOAD + MORPH (step 9), turn to the kit to morph towards and click. The display confirms it, and a \* marks that kit in the list (T).
3. On the PERF page, turn `mrp`. 0 is your kit, 255 is the other one.

Engines, outputs, and LFO and velocity targets stay those of the kit you started from. If a part uses a different engine in the second kit, the settings special to that engine don’t morph.

### Save what you hear (T)

1. Hold SAVE and press MORPH.
2. It offers the first free slot, one with no kit that no pattern uses. Turn the encoder for a different one, then click.
3. At `Edit Name?`, click to accept the suggested name, such as `Clickit2` for a kit made from Clickity. To type your own, turn left and click.
4. The display confirms the slot and name.

You’re now on the new kit, with the morph back at 0, and it sounds the same as before. Both original kits are untouched. If you pick a slot that already has a kit, the display says `Replace` and its name before you confirm.

The pattern still points to its old kit. To change that, load the new kit once with LOAD + KIT. Then save the project.

## Sound design

### Any engine on any part

Each of the six voices can run the drum, snare, cymbal, hi-hat or Modal engine.

1. Press the part, then press and release SHIFT + KIT. The display shows its engine, for example `[drum]`.
2. Turn the encoder to choose. A `?` means it isn’t applied yet.
3. Click to apply it.

Changing the engine resets that part’s whole sound, so save the kit first if you want to keep it. CL HH and OP HH share one voice, and each cuts the other off.

### Modal engine

Modal imitates something being struck, plucked or bowed. It suits tuned percussion, bells, skins and drones.

| Name | Page | What it does |
| --- | --- | --- |
| `dmp` | MOD | Ring time, from 30 ms to 9 s |
| `brt` | MOD | Brightness |
| `str` | MOD | Material, from string to bar to drum skin to bell |
| `pos` | FM | Where it’s struck, from edge to middle |
| `hrd` | FM | How hard the hit is |
| `exc` | FM | What hits it: `mlt` mallet, `nse` noise or `bow` |
| `prt` | FM | How many tones ring: 8, 12, 16 or 24. More uses more processor power |

The amp envelope acts as a gate on top. If a long `dmp` still sounds short, raise the amp decay.

| To start with | `exc` | `str` | `dmp` | Also |
| --- | --- | --- | --- | --- |
| Woodblock or marimba | `mlt` | About a third | Low to middle | `hrd` middle |
| Hand drum | `mlt` | About two thirds | Low | `brt` low, low pitch |
| Bell | `mlt` | Maximum | High | `prt` 24, long amp decay |
| Bowed drone | `bow` | Low | High | Slow attack, long amp decay |

### LFOs on the whole machine

Any part’s LFO can move the overall sample rate, the DJ filter or its resonance.

1. Open the part’s LFO page and press LFO again for the second screen.
2. Set `voi` to `Prf`, the setting after voice 6.
3. Set `dst` to the sample rate, DJ filter or resonance.
4. Go back to the first screen and set the amount and rate.

### Two switches in CONFIG

Press SHIFT + CONFIG (step 12), and press it again to change screen.

| Name | Screen | Normally | What it does |
| --- | --- | --- | --- |
| `lim` | 3 | On | Limits each output, so loud kits don’t clip harshly |
| `wtf` | 4 | Off | On gives brighter, fuller low notes from saw, square and triangle waves |

## Steps, patterns and songs

### Step settings

Press VOICE again for step mode, press a step, then turn the encoder through its settings.

| Name | What it does |
| --- | --- |
| `vel` | Velocity |
| `nte` | Note |
| `prb` | How often the step plays, in % |
| `rev` | Plays the sample backwards (T). Only shown with a sample |
| `flm` | Repeats the hit: x2, x3, x4, x6 or x8 |
| `shf` | Moves the hit earlier or later |
| `chd` | Turns a flam into an arp. `Rep` repeats one note; the rest are chords |
| `dir` | Arp up or down |
| `dst` and `val` | Changes one setting for this step only. There are two pairs |
| `sld` | Slides from the last note to this one: `off`, or from 1/4 to 16 steps (T) |

`dst` works for most sound settings, so you can use it for filter, pitch or decay as well as sample start points. `off` means the pair isn’t doing anything.

For an arp, set `flm` to the number of notes, then choose a chord. With `flm` off there is no arp.

### Track length

Each part can have its own length, up to 64 steps. Press SHIFT + LAST STEP (step 14) and turn the encoder. Press it again to set every part at once. Different lengths make parts drift against each other.

### Euclid generator

This spreads a number of hits evenly along a track. It replaces the part’s steps as soon as you change a value, so save the pattern first if you want to keep it.

1. Set the track length first, because the generator can’t go past it.
2. Select the part and press SHIFT + PERF.
3. Set `len` (length), `stp` (number of hits) and `rot` (shift along).

For example, `len` 8 with `stp` 3 gives `x..x..x.`

### Songs

1. Press SHIFT + SONG (step 10).
2. Press a step button to enter that pattern and move to the next slot. Or turn the encoder to a slot, click, choose an entry and click again.
3. Press SHIFT + PLAY to play the song from slot 1.

COPY inserts a row and SHIFT + COPY deletes one. After the patterns in the list come `END`, `LOOP` (back to slot 1) and `REP` (play the pattern before it that many more times).

## Kits, projects and saving safely

Saving a kit or pattern puts it in the LXR’s working copy, which survives switching off. **Only saving the project writes it into the project itself.** If you load another project first, anything you haven’t saved that way is lost.

To save a project, press SAVE + PROJECT (step 11), choose the slot and click through. The LXR writes a full new copy before it replaces the old one, so the card needs a little free space.

### The unsaved changes question (T)

If you load a project while kits, patterns or songs in the current one aren’t saved, the LXR asks first. Turn the encoder to choose, then click.

| Answer | What happens |
| --- | --- |
| `Save first` | Saves the current project, then loads the other one |
| `Don't save` | Loads it and drops your changes |
| `Cancel` | Goes back without loading |

Turning a sound knob counts as a change. Morphing, tempo and the PERF page filter and pitch don’t. Kits and patterns borrowed from another project aren’t saved by `Save first`, so save those into a slot yourself.

After you save a project into a different slot, you’re working in that new slot (T).

### Go back to the saved kit and pattern

Press SHIFT + RELOAD (step 13). It drops every change to the kit and pattern since you last saved them into their slots, and it can’t be undone.

### One part from another kit

1. Press LOAD + step 1–7.
2. Turn the encoder to choose a kit. The end of the line shows which engine that part uses there.
3. Click to load it. The menu stays open, so you can try several.

### Kits and patterns from other projects

- **Kits:** press LOAD or SAVE + KIT, turn down past kit 0 to `Change Project`, and click.
- **Patterns:** press LOAD or SAVE + PATTERN, turn up past slot 1 to `Change Project`, and click.

Anything you load this way is temporary until you save it into a slot. Saving a kit into another project overwrites that slot without asking.

### Patterns that load their own kit

Each pattern remembers a kit. With `kcm` set to `Aut` on the third CONFIG screen, changing pattern also loads its kit. Loading a kit with LOAD + KIT is what links it to the current pattern; saving one doesn’t.

## Installing, going back and fixing problems

### Install an update

1. Back up the SD card to a computer. This is unofficial firmware, used at your own risk.
2. Copy the new `.img` file to the top level of the card. Its name must start with `LXR`.
3. Move any older `LXR` `.img` files into the `OLD_FW` folder, so there’s only one at the top level.
4. Switch the LXR off and insert the card.
5. Hold the encoder button and switch on. Keep holding until `LXR Updater` appears.
6. Wait for `Update OK!`. The LXR restarts and loads your samples again, which takes a little longer.

The start-up screen should say `Chirp 1.8 (1.5)`. The number in brackets is the OpenElixir version underneath.

### Go back

Move the version you want from `OLD_FW` to the top level, move the current one out, and install it the same way. An official OpenElixir or Erica Synths release removes everything marked T.

Your projects still load on older firmware. Parts that use a sample, the Modal engine or a changed engine won’t sound right there.

Turn off any `rev` steps before you go back. Older versions read them as a wrong note. Versions before 1.8 ignore slides. Before 1.4, the open hat plays the closed hat’s sample.

### If something isn’t right

| Problem | Try this |
| --- | --- |
| The updater doesn’t start | Check the file name starts with `LXR`, and hold the encoder for longer |
| Samples are missing | Check the folder is called `SAMPLES`, and the files are 16-bit WAV |
| `No room, skip` appears | The set is longer than 5.9 seconds. Shorten or remove some files |
| A kit plays the wrong sample | A different set is loaded. Swap the folder back |
| Everything is out of tune | Check `pit` on the PERF page is at 0 |
| Parts are silent | Check for a solo or mutes on the PERF page |
| A kit sounds different from when you saved it | Check `mrp` is at 0 |
| A random change went too far | Hold the same button and turn the encoder left |
| The LXR froze while loading or saving | The card was probably pulled out. Switch off and on again |

### More detail

The firmware underneath is [OpenElixir-02](https://github.com/tunefish777/openelixir-02).
