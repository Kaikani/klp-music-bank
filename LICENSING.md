# Licensing

**KLP Music Bank is MPL-2.0** (full text in `LICENSE`). Its own code is `app/app.c` and `app/app.h`,
written by Kai Laigo Productions.

It is built on two projects, both MPL-2.0, both included as git submodules rather than copied in:

| Part | Origin | Licence |
| --- | --- | --- |
| `base/` | [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal | MPL-2.0 |
| `base/bsp/` | [felucca-bsp](https://github.com/hugelton/felucca-bsp) by Leo Kuroshita | MPL-2.0 |

`base/LICENSING.md` lists where each part of fm1-base and felucca-bsp comes from, including the
third-party code they carry and the licences it is under. Nothing in this repository changes those
files, so their terms apply to them unaltered.

## Sounds

The firmware carries no samples, sample banks, sound banks, ROMs or recordings. Every sound it makes
is synthesised on the chip at run time: the wavetables are built at boot from harmonic recipes, and
the drums are synthesised voice by voice. This is what the `"sounds": "none"` line in `fmhub.json`
states.

## Getting the full source

    git clone --recurse-submodules https://github.com/Kaikani/klp-music-bank

An existing clone picks the submodules up with:

    git submodule update --init --recursive
