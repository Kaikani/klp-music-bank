# Licensing

**KLP Music Bank is MPL-2.0** (full text in `LICENSE`). The firmware's own code is `app/app.c` and
`app/app.h`, written by Kai Laigo Productions.

## What is in `base/`

`base/` is the engine this firmware is built on: a copy of
[fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal at commit `0a31f39`, with
[felucca-bsp](https://github.com/hugelton/felucca-bsp) by Leo Kuroshita at commit `7a9d4da` in
`base/bsp/`. Both are MPL-2.0.

It is a copy in this repository rather than a submodule, so that the complete source of this firmware
can be read and built from this repository alone, at the tag of any release, without fetching anything
else. Nothing in it has been modified. What was left out is only material that does not build this
firmware: fm1-base's other example apps, its own tests, docs and build output.

`base/LICENSE`, `base/LICENSES/`, `base/NOTICE`, `base/CREDITS.md` and `base/LICENSING.md` came with
that copy and are unaltered. `base/LICENSING.md` lists where each part of fm1-base and felucca-bsp
comes from, including the third-party code they carry and the licences it is under. Those terms apply
to that code here exactly as they do upstream.

## Sounds

The firmware carries no samples, sample banks, sound banks, ROMs or recordings. Every sound it makes is
synthesised on the chip at run time: the wavetables are built at boot from harmonic recipes, and the
drums are synthesised voice by voice. This is what the `"sounds": "none"` line in `fmhub.json` states.

## Building it

    git clone https://github.com/Kaikani/klp-music-bank
    cd klp-music-bank
    ./build.sh --release 1.2
