# Chirp

Custom firmware for the Erica Synths LXR-02 drum machine, built for playing live. It adds your own
samples, a randomiser, a melody generator, beat repeat and more to OpenElixir-02 v1.5.

> [!WARNING]
> **Use Chirp at your own risk.** It's unofficial, it comes with no warranty, and it has only been tried on
> one LXR-02. If something goes wrong with your machine, your projects or your SD card, that's on you. Back
> up your SD card before you install it.
>
> Chirp is not official Erica Synths firmware, and is not affiliated with or approved by Erica Synths. It is
> not an official OpenElixir-02 release either.

### ▶️ [Watch the video](https://youtu.be/rsSgYmEVxy0)

[![Chirp for the LXR-02: watch the video on YouTube](docs/video.jpg)](https://youtu.be/rsSgYmEVxy0)

A 13-minute run through the new features, with the button combos on screen. Melodies and slides came later,
so they aren't in it.

### 🐟 Built on [OpenElixir-02 by tunefish777](https://github.com/tunefish777/openelixir-02)

Chirp wouldn't exist without it. OpenElixir-02 is the firmware underneath, and most of what makes it good
is tunefish777's work. If you want the original, or its latest version,
**[get it here](https://github.com/tunefish777/openelixir-02)**.

### ⬇️ [Download Chirp 1.8](https://github.com/tuirseach-today/chirp/raw/main/Chirp-1.8.zip)

One small zip with the firmware, the manual as a PDF, install steps and an optional demo project. It's all
you need.

### 📖 [Read the Chirp manual](docs/MANUAL.md)

All the new features, step by step.

## What it adds

**Playing live**
- **Beat repeat:** hold a step button to loop the last 16 steps, down to half a step
- **Fast fills:** up to 128 hits a bar, with a sweep through every speed in between
- **Random hits:** every hit gets its own random sound while you hold the buttons
- **Live reverse:** play any part's sample backwards
- **Solo:** one part or several, and your mutes come back afterwards
- **Pattern pitch:** move the whole beat up or down by up to two octaves

**Samples**
- Up to 31 of your own one-shot WAVs, about 5.9 seconds in total, loaded from the SD card
- Start point on every part, length on drums 1 to 3, and reverse for single steps
- Different samples on the closed and open hats

**Randomiser**
- New sounds, new patterns or variations, for one part or all of them
- Undo and redo through the last 8 changes

**Melodies**
- New tunes for the hits you already have, in minor, major, 7, minor pentatonic, Phrygian dominant or Hirajoshi
- Choose the range, the direction and how much it jumps around
- Slides between notes (portamento), in time with the tempo

**Saving**
- Save a morph between two kits as a new kit
- A warning before you load another project over unsaved changes

Everything in OpenElixir-02 v1.5 is still there: see [its feature list](https://github.com/tunefish777/openelixir-02#features).

## Quick start

| To do this | Do this |
| --- | --- |
| Solo a part | SHIFT + part, on the PERF page |
| Play a fast fill | Hold a part and turn `rol`, on the PERF page |
| Repeat the beat | Hold step 9 to 16, on the PERF page |
| Play a sample backwards | Hold step 8 and press a part, on the PERF page |
| Randomise every hit | Hold PERF, then MORPH, and turn the encoder |
| Get a random sound | Hold SHIFT + KIT and press a part |
| Get a random pattern | Hold SHIFT + PATTERN and press a part |
| Vary the pattern | Hold SHIFT + MORPH and press a part |
| Write a melody | Hold SHIFT + OSC and press a part |
| Change the melody's scale | Hold SHIFT + OSC and turn the first knob |
| Do any of those to every part at once | Keep holding and press the encoder |
| Undo a random change | Keep holding and turn the encoder left |
| Play your own sample | On the OSC page, turn `wav` past the last waveform |
| Save a morph as a kit | SAVE + MORPH |

The [full guide](docs/GUIDE.md) also covers the OpenElixir-02 features underneath.

## Install

**You install Chirp at your own risk.**

1. Back up your SD card.
2. [Download the zip](https://github.com/tuirseach-today/chirp/raw/main/Chirp-1.8.zip) and open it.
3. Copy `LXR_OpenElixir-02_Chirp_1.8.img` to the top level of the card. Move any older `LXR` `.img` files
   into a folder, so there's only one at the top level.
4. Switch the LXR off, insert the card, then hold the encoder while switching on until `LXR Updater` appears.
5. Wait for `Update OK!`. The start-up screen should say `Chirp 1.8 (1.5)`.

To go back, install an official OpenElixir-02 or Erica Synths release the same way.

## Demo project (optional)

The zip also has JnglFowl, a chopped break with bird calls. It has the kits and the pattern, and lists the
samples you need to add. Chirp works without it, and you can delete it at any time.

## Source code

It's all in the [source](source) folder, for anyone who wants to look inside or build their own version. To
build it:

```sh
cd source
cmake --preset release      # add -DARM_TOOLCHAIN_DIR=<toolchain>/bin if arm-none-eabi-gcc isn't on PATH
cmake --build --preset release
```

More detail is in [README_LXR.md](source/README_LXR.md).

## Status

Chirp is a personal project, made with Claude's help and tried on one LXR-02.

## Credits

- **[OpenElixir-02](https://github.com/tunefish777/openelixir-02) by tunefish777**, which Chirp is built on
- [LXR firmware](https://github.com/erica-synths/lxr-desktop-app) by Erica Synths, which OpenElixir-02 is built on
- Sample playback adapted from [lxr-desktop-sample](https://github.com/shellbeat-jpg/lxr-desktop-sample) by shellbeat-jpg

Chirp was made by modifying OpenElixir-02 v1.5
([commit 9edb724](https://github.com/tunefish777/openelixir-02/commit/9edb724d780ddd4c8e7a7989716eb864d5222a06))
in December 2026 and January 2027. The full history up to that point is in
[the original project](https://github.com/tunefish777/openelixir-02/commits/main).

## Licence

GPL-3.0-only, with the additional terms in [NOTICE.md](NOTICE.md); see [LICENSE](LICENSE). "Erica
Synths", "LXR" and "LXR-02" are trademarks of Erica Synths, and the LXR hardware is their property.
