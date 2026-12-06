# KLP Music Bank

**A band in a box — not a groovebox you have to program.**

Most firmwares hand you a sequencer and wish you luck. This one writes the song. One button and you get a
melody, a chord progression, a bassline and a beat, arranged together in one of eight styles, playing on
the FM-1's own synth. Press it again and you get another. It never runs out.

It is built to back you up rather than to be fiddled with.

**If you rap**, it is a never-ending mixtape in a box. Beats and changes all night, a different one every
press, nothing to load and no laptop open. Find one you like, keep it, and it comes back exactly.

**If you play**, hand the lead back to yourself and jam over the rest. One button takes the generated
melody out of the way and gives the keys to you, with the band still going underneath. Guitar, horn,
voice, whatever you have in your hands — it does not care, it just keeps playing.

**And when you want it in the DAW**, it sends four channels of MIDI and four dry stems over USB, so the
take you liked on the couch opens as separate tracks in Reaper.

Eight styles: Phonk, Heavy Metal, Goth, Vaporwave, Dream Pop, Hyper Pop, Schranz and Reggae. No samples,
no sound packs, nothing to install. Free and open source.

---

## What it actually is

A generative music box for the M-VAVE FM-1.

Press GENERATE and it writes a four-part arrangement — a melody, a chord progression, a bassline and a beat — then
plays the whole thing on its own synth. Eight styles, each with its own scale, tempo, drum kit, chord progressions
and voices: Phonk, Heavy Metal, Goth, Vaporwave, Dream Pop, Hyper Pop, Schranz and Reggae.

Everything you hear is synthesised on the chip. There are no samples in the firmware: the wavetables are built at
boot from harmonic recipes, and the drums are synthesised voice by voice.

Every arrangement comes from a single 16-bit seed, so any one of them can be dialled back to exactly.

## The controls

One page with everything on it: [cheat sheet (PDF)](app/docs/cheatsheet.pdf).

No FM-1 to hand? [Play it in your browser](https://kaikani.github.io/klp-music-bank/emu/) - the same firmware, compiled to WebAssembly.

| Control | Does |
|---|---|
| SEL | GENERATE — a new seed, and with it a new beat, bassline, progression and melody |
| ENV | A new melody over the same backing |
| ARP | Hand the lead to you, or take it back. The screen says LEAD YOURS or LEAD AUTO |
| SEQ | Phrase: ROTATE (A A A B), or hold A, or hold B |
| PLAY | Start and stop |
| Keys 1–27 | Play the lead, six notes at a time |
| K1 / K2 / K3 | Tempo, style, key |
| K4 / SELECT / ALGO | Lead, bass and drum levels |
| PRESET | Walk the seed. Dial back and the same arrangement returns |
| REC | Keep the arrangement you are on, or drop it again. Hold REC and turn PRESET to walk the kept ones |
| GLO | MIX: the four part levels, chords included |
| FX | Delay and reverb: sends, time, feedback, size, damping |
| EDIT | The patch editor for the lead or the bass, seven pages. SELECT swaps which, ALGO loads a preset, PRESET turns the page |
| HOME | Leave whichever page is open |
| OCT− / OCT+ | Move the keys an octave |
| SAVE | Keep the settings in flash |

## To a computer

Over one USB cable the FM-1 is both a MIDI device and a four-input audio interface.

**MIDI** — the four parts play out on channels of their own: lead on 1, bass on 2, chords on 3, drums on 10 with a
General MIDI drum map. With the lead handed to you, channel 1 carries what you play.

**Audio** — four dry stems, drums, bass, chords and lead, taken before the delay and the reverb. Both 16- and
24-bit are offered and the computer picks. The MASTER knob is deliberately left out of them, so monitoring level
never moves the recording.

## Install

Download the `.fwsc` from [Releases](https://github.com/Kaikani/klp-music-bank/releases) and flash it with
[M-Flasher](https://github.com/jvitkauskas/m-flasher), or install it from The Firmware Hub.

The firmware identity is `FM-1_558` plus the version.

## Build

The firmware is built with [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal, which this
repository carries in `base/`, with `felucca-bsp` in `base/bsp/`:

    git clone https://github.com/charlesvestal/fm1-base.git base
    ./build.sh                       # build/klpmusicbank.fwsc
    ./build.sh --host                # the host simulator
    app/build/host/klpmusicbank_host app/tests/basic.txt

The JieLi pi32v2 toolchain and the AC79 SDK are needed for a device build; see fm1-base's README for both.

## Licence

MPL-2.0. Built on fm1-base and felucca-bsp, both MPL-2.0.
