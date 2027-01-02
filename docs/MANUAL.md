# Chirp manual

This covers only what Chirp adds to the LXR-02. For everything else, including the OpenElixir-02
features underneath, see the [full guide](GUIDE.md).

Chirp is built on **[OpenElixir-02 by tunefish777](https://github.com/tunefish777/openelixir-02)**.

> **Use Chirp at your own risk.** It's unofficial and comes with no warranty. Back up your SD card first.

**Contents**

- [Before you start](#before-you-start)
- Playing live: [solo](#solo) · [fast fills](#fast-fills) · [beat repeat](#beat-repeat) ·
  [live reverse](#live-reverse) · [random hits](#random-hits) · [pattern pitch](#pattern-pitch)
- Making new material: [randomiser](#randomiser) · [melodies](#melodies) · [slides](#slides)
- Your own sounds: [load samples](#load-your-samples) · [play them](#play-a-sample) ·
  [reverse one step](#reverse-one-step) · [two different hats](#two-different-hats)
- Saving: [save a morph](#save-a-morph-as-a-kit) · [unsaved changes](#unsaved-changes)
- [If something isn't right](#if-something-isnt-right)

## Before you start

The 16 step buttons do two jobs. Steps 1 to 7 are also the seven **parts**, and the others double as
function buttons. These are the ones you need here:

| Step | Also called |
| --- | --- |
| 1 to 7 | the parts: drums 1 to 3, snare, cymbal, closed hat, open hat |
| 8 | KIT |
| 9 | MORPH |
| 11 | PROJECT |
| 16 | PATTERN |

"SHIFT + KIT" means hold SHIFT, then press KIT. Names like `rol` are what you see on the display.

---

# Playing live

Everything in this section happens on the **PERF page**. Press PERF to open it, and press it again to
switch between its two screens of knobs.

## Solo

Hear one part on its own, or a few together.

| To | Do this |
| --- | --- |
| Solo a part | SHIFT + part |
| Solo several | keep holding SHIFT and press more parts |
| Bring parts back one at a time | press them without SHIFT |
| End the solo | SHIFT + a soloed part |

Your mutes go back to how they were when the solo ends.

## Fast fills

Fills now go up to 128 hits a bar. The original stops at 16.

1. While the beat plays, hold a part (steps 1 to 7).
2. Turn `rol` to set the speed.
3. To glide through every speed, keep the step held, then hold SHIFT and turn `rol`.

Press the step before SHIFT. The other way round solos the part.

## Beat repeat

Loops the last few steps of the whole beat for as long as you hold a button.

| Hold step | Loops the last |
| --- | --- |
| 9 | 16 steps |
| 10 | 8 steps |
| 11 | 6 steps |
| 12 | 4 steps |
| 13 | 3 steps |
| 14 | 2 steps |
| 15 | 1 step |
| 16 | half a step |

Let go, and the beat carries on from where it would have been.

**Try this:** hold 12, then 14, then 16 for a quick build-up.

## Live reverse

Plays a part's sample backwards while you hold the buttons.

1. Hold step 8.
2. Press a part. Press more to add them, or the same one again to take it out.
3. Let go of step 8 to go back to normal.

It only works on parts that are playing a [sample](#play-a-sample). The display tells you if a part isn't.

## Random hits

Gives every hit its own random sound.

1. Hold PERF, then hold MORPH (step 9). You can let go of PERF now.
2. Turn the encoder to set how wild it gets, from 5% to 100%.
3. To randomise only some parts, press them while you hold.
4. Let go, and your kit comes back.

Nothing is saved or changed, so you can't lose your sounds.

## Pattern pitch

Moves the whole beat up or down, by up to two octaves.

1. Go to the second PERF screen.
2. Turn `pit`. It moves in semitones.
3. Hold SHIFT while turning to jump an octave at a time. It always stops at 0 on the way.

The tempo stays the same. `pit` isn't saved, and goes back to 0 when you switch on.

---

# Making new material

## Randomiser

Makes new sounds and patterns, from any page.

1. Hold SHIFT, then hold one of these buttons. You can let go of SHIFT now.

   | Button | What you get |
   | --- | --- |
   | KIT (step 8) | a new random sound |
   | PATTERN (step 16) | a new random pattern |
   | MORPH (step 9) | a variation of the pattern you have |

2. Press a part to change just that one. Press again for another go.
3. **To change every part at once, press the encoder.** With KIT you get a whole new kit, with PATTERN a
   new pattern for every part, and with MORPH a variation of them all.
4. Went too far? Keep holding and turn the encoder left to undo, or right to redo. It remembers the
   last 8 changes.

If you like the result, **save the kit or pattern**. Loading another one discards it.

If you let go without pressing anything, that button's own menu opens. For KIT that's the engine chooser.
Press VOICE or PERF to leave it.

**Fine-tuning:** press and release SHIFT + MORPH to set how patterns are made, each from 0 to 100.

| Knob | What it sets |
| --- | --- |
| `var` | how much a variation changes |
| `vel` | how much the velocity varies |
| `flm` | how many steps get a flam or arp |
| `prb` | how many steps only play some of the time |

## Melodies

Gives a part's hits new notes. Your rhythm stays as it is.

1. Hold SHIFT, then hold OSC. You can let go of SHIFT now.
2. Press a part to give it a melody. Press again for another.
3. **To write one for every part, press the encoder.**
4. Turn the encoder left to undo, or right to redo.

The part needs some hits first. Tuned sounds work best, and C plays your sound at its own pitch.

While you hold OSC, the knobs change what you get:

| Knob | What it sets |
| --- | --- |
| 1 | scale: minor, major, 7, minor pentatonic, Phrygian dominant or Hirajoshi |
| 2 | range: half an octave, or 1 to 3 octaves |
| 3 | direction: up from C, down from C, or both |
| 4 | jumps: low moves in small steps, high leaps around |

Press and release SHIFT + OSC to open these on a page of their own. The scale starts off, and your first
melody sets it to minor.

**Save the pattern** to keep a melody. The knob settings go back to normal when you switch off.

**Writing your own:** with a scale on, a step's note setting `nte` skips the notes that aren't in it.

## Slides

A slide starts a note at the pitch of the one before and glides to its own. It's also called portamento.

**In your melodies:**

1. Press and release SHIFT + OSC, then press OSC again.
2. Turn `sld` to set how many notes slide, and `len` to set how long a slide takes.
3. Write a new melody. The notes you already have don't change.

**On one step:**

1. Press VOICE again for step mode, then press a step.
2. Turn the encoder past `dst` and `val` to `sld`, and turn the first knob. It goes from a quarter of a step
   to 16 steps.

A new melody replaces the slides on that part. Samples playing backwards don't slide.

---

# Your own sounds

## Load your samples

Chirp holds up to 31 short samples, with about **5.9 seconds** in total.

1. Save your sounds as 16-bit WAV files. 44.1 kHz uses the space best.
2. Name them with a number first, and no more than 8 characters, such as `01KICK1.WAV`. The number sets
   the order.
3. Put them in a folder called `SAMPLES` at the top level of the SD card.
4. Put the card in and switch on. The LXR loads them and shows how much space they use.

It only loads them again when the files change, or after a firmware update.

Kits remember the sample's **number**, not its name. If you swap the samples, your kits will play
whatever is in that slot now.

## Play a sample

1. Select a part and open its OSC page.
2. Turn `wav` past the last normal waveform, to `s01`, `s02` and so on.
3. Click the encoder to see the sample's name.

| Knob | What it does |
| --- | --- |
| `coa` | pitch, where 0 is the original |
| `sta` | where the sample starts |
| `len` | how much of it plays, where 0 is all of it (drums 1 to 3 only, on the second screen) |

Envelopes, filter, drive and effects all work on samples. The Modal engine can't play them.

## Reverse one step

1. With a part that's playing a sample, press VOICE again for step mode.
2. Press a step, then turn the encoder to `rev` and turn it on.

The sound swells up into that part's next hit.

## Two different hats

The closed and open hats normally share one sound. With samples, each can have its own.

1. Select the closed hat (CL HH) and choose its sample with `wav`.
2. Select the open hat (OP HH) and open its OSC page.
3. Turn `coa`, `fin`, `wav` or `sta`. The open hat now has its own settings.

---

# Saving

## Save a morph as a kit

Found a good spot between two kits? Keep it.

1. Press LOAD + MORPH, turn to the kit you want to morph towards and click. A `*` marks it in the list.
2. On the PERF page, turn `mrp` until you like what you hear.
3. Press SAVE + MORPH. It suggests a free slot, so click to accept, or turn to choose another.
4. Click again to accept the name.

You're now on the new kit, and the two you started from haven't changed. Save the project to keep it
for good.

## Unsaved changes

If you load another project before saving, Chirp asks what to do. Turn the encoder to choose, then click.

| Answer | What happens |
| --- | --- |
| `Save first` | saves this project, then loads the other |
| `Don't save` | loads the other and drops your changes |
| `Cancel` | stays where you are |

To save everything yourself, press SAVE + PROJECT.

---

# If something isn't right

| Problem | Try this |
| --- | --- |
| Some parts are silent | look for a solo or mutes on the PERF page |
| Everything is out of tune | set `pit` to 0 on the second PERF screen |
| A kit sounds different | set `mrp` to 0 on the PERF page |
| Samples are missing | check the folder is called `SAMPLES` and the files are 16-bit WAV |
| `No room, skip` appears | your samples add up to more than 5.9 seconds |
| A kit plays the wrong sample | the samples have changed since it was saved |
| A random change went too far | hold the same button and turn the encoder left |
| `nte` skips notes | hold SHIFT + OSC and turn the first knob down to `off` |

To install Chirp or go back to another firmware, see the [front page](../README.md#install).
