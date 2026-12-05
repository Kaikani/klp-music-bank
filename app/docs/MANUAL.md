# KLP Music Bank

A generative music box for the M-VAVE FM-1. Press one button and it writes a four-part arrangement — melody,
chords, bassline and beat — then plays the whole thing on its own synth.

![The KLP Music Bank splash: MUSIC BANK on candy stripes](img/screen-splash.png "KLP Music Bank")

Everything you hear is made on the chip. There are no samples: the wavetables are built at boot from harmonic
recipes, and each drum is synthesised voice by voice.

---

## The main screen

![The sequence window: four coloured lanes over the style name and four knob readouts](img/screen-playing.png "KLP Music Bank playing")

The window across the middle is the bar you are hearing, sixteen steps wide, one lane per part — melody in
magenta, chords in cyan, bass in lime, drums in yellow. The playhead runs left to right. Underneath are the four
things you reach for most: tempo, style, key and seed.

**SEL generates everything.** A new seed, and with it a new beat, a new bassline, a new chord progression and a
new melody. **ENV** writes a new melody over the backing you already have, so you can keep a groove and hunt for
a line.

**The seed is the whole arrangement in one number.** The PRESET knob walks it. Turn it back the same number of
clicks and exactly the arrangement you had comes back. Roughly every fourth click also moves the chord
progression, so small nudges explore parts over the same harmony and a longer turn changes the ground underneath.

**REC keeps the one you are on.** Walking the seed turns up arrangements you will want again, and the number alone
is easy to lose. A tap on REC keeps the one playing; a second tap on the same one drops it. Eight fit. The row of
squares under the SEED knob is the shortlist: lit for a kept slot, white for the one you are hearing.

To go back through them, hold REC and turn PRESET. That walks the kept ones instead of the seed, and lands on each
in turn. Holding REC this way keeps nothing, so you can browse without adding to the list.

A slot keeps the style and the key as well as the seed, because the same number under another style is a different
piece. Recalling one that was found under another style brings that style's voices with it, exactly as turning K2
there would, and leaves the tempo where you have set it. SAVE writes the shortlist to flash with the rest of the
settings.

## Styles

Eight of them on K2, each with its own scale, tempo, drum kit, chord progressions and voices:

Phonk · Heavy Metal · Goth · Vaporwave · Dream Pop · Hyper Pop · Schranz · Reggae

Each style carries four progressions and the seed picks between them. The melody and the bassline are written
against whichever one is playing, which is why a fresh generate still fits.

Changing style loads that style's own sound, so it is also the way back if you have edited a patch and want the
original.

## Playing along

**ARP hands the lead to you.** The generated melody stops, its lane goes to a faint outline so you can still see
what it would have played, and the keys are yours over the backing. Press it again to take it back. The screen
says LEAD YOURS or LEAD AUTO.

**SEQ sets the phrase.** Normally the melody runs A A A B, with a fill out of the fourth bar. SEQ holds it on A,
or on B, or lets it rotate.

## The mix

![The MIX page: four rings for drums, bass, chords and lead](img/screen-mix.png "Levels")

GLO opens it. From the main screen, SELECT, ALGO and K4 reach bass, drums and lead directly; chords live here.

## The sound

![The patch editor on the tone page](img/screen-edit.png "The patch editor")

EDIT opens the patch editor for the lead, or for the bass with SELECT. Seven pages on the PRESET knob:
tone, mix, filter, filter envelope, amp envelope, modulation, and touch. ALGO loads one of the factory
patches as a starting point.

TONE holds the two waveforms and CRUSH, which takes bit depth and sample rate down together: from clean to about
four bits at five kilohertz. It is dry, so a heavy reverb will soften it — pull the send back to hear it bite.

TOUCH holds VEL AMP, which sets how much your playing controls the level: at 0 every note is full, at 100 it
follows the keys.

![The FX page: sends, delay time, feedback, reverb size and damping](img/screen-fx.png "Delay and reverb")

FX is a tempo-synced delay and a reverb, with sends for the lead and the drums.

HOME leaves whichever page is open. SAVE keeps everything in flash.

## To a computer

One USB cable carries both.

**MIDI** on four channels — lead 1, bass 2, chords 3, drums 10 with a General MIDI drum map. With the lead handed
to you, channel 1 carries what you play.

**Audio** as four dry stems — drums, bass, chords, lead — taken before the delay and the reverb, so the effects
are yours to add. The computer picks 16- or 24-bit. The MASTER knob is left out of them on purpose, so changing
your monitoring level never moves the recording.

## Every control

| Control | Does |
|---|---|
| SEL | Generate everything from a new seed |
| ENV | A new melody over the same backing |
| ARP | Hand the lead to you, or take it back |
| SEQ | Phrase: rotate, hold A, hold B |
| PLAY | Start and stop |
| Keys 1–27 | Play the lead, six notes at a time |
| K1 / K2 / K3 | Tempo, style, key |
| K4 / SELECT / ALGO | Lead, bass, drum levels |
| PRESET | Walk the seed |
| REC | Keep this arrangement, or drop it. Held, PRESET walks the kept ones |
| GLO | The mix |
| FX | Delay and reverb |
| EDIT | The patch editor |
| HOME | Leave a page |
| OCT− / OCT+ | Move the keys an octave |
| SAVE | Keep the settings |

LFO does nothing yet.
