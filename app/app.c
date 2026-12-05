/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Kai Laigo Productions */
/* KLP EBM. Seven beats on the seven keys F3..B3; the keys from middle C up play a lead over them. Each beat runs
 * up to four drum lanes and a 16th-note bassline, whose root either follows the lowest lead key held or sits where
 * the player put it. The drum voices are KLP Space Cowboy's, re-derived to synthesise in real time instead of
 * rendering into buffers, which there is no room for here.
 * Part of the unity build (device/unity.c, host/plat_host.c), after the platform: gfx.c and announce.c are in scope. */
#include <stddef.h>
#include "fastmath.h"

#define LIM_C 8300000.0f                 /* full scale */
#define LIM_T 7000000.0f                 /* under this the sound is passed through untouched */
#define LIM_R (LIM_C - LIM_T)            /* how hard the knee bends above it */
#define SR 44100.0f
#define DT (1.0f / SR)
#define NLEAD 6u                         /* lead voices: a six-note chord */
#define LEAD_NOTE0 60                    /* middle C with octave 0 (key 0 is F3 = 53) */
#define NDVOICE 6                        /* drum voices sounding at once */
#define REST (-128)

#define NWAVE 19
enum { WV_SINE, WV_TRI, WV_SAW, WV_SQUARE, WV_PULSE25, WV_PULSE12, WV_SUBGROWL, WV_REZ,
       WV_BUZZ, WV_BRASS, WV_HOLLOW, WV_ORGAN, WV_STRINGS, WV_VOX, WV_GLASS, WV_BELL,
       WV_METAL, WV_SYNCSAW, WV_FOLD };
static const char *const WAVE_NAME[NWAVE] = {
    "SINE", "TRI", "SAW", "SQUARE", "PULSE25", "PULSE12", "SUBGROWL", "REZ",
    "BUZZ", "BRASS", "HOLLOW", "ORGAN", "STRINGS", "VOX", "GLASS", "BELL",
    "METAL", "SYNCSAW", "FOLD"};

/* --------------------------------------------------------------- presets --- */
/* A reduced parameter set: two layers, one filter, two envelopes, one LFO. Space Cowboy's unison, sixteen filter
 * types, arpeggiator and FX sends are left out -- they do not fit the CPU here, and EBM leads do not need them. */
typedef struct {
    uint8_t wa, wb;                      /* layer waves */
    int8_t semi_b, fine_b;               /* layer B transpose, detune in cents */
    uint8_t lvl_a, lvl_b;                /* 0..100 */
    uint8_t ftype, cutoff, reso;         /* 0 LP, 1 BP, 2 HP; 0..100 */
    int8_t fenv;                         /* -100..100 */
    uint8_t fa, fd, fs, fr;              /* filter envelope */
    uint8_t aa, ad, asus, ar;            /* amp envelope */
    uint8_t lfo_dest, lfo_rate, lfo_depth;   /* 0 off 1 pitch 2 filter 3 amp */
    uint8_t glide, drive, noise, vel_amp;
    uint8_t crush;                       /* bit depth and sample rate together, 0 clean */
} patch_t;
typedef struct { const char *name; patch_t p; } preset_t;

#define NPRESET 21
static const preset_t PRESET[NPRESET] = {
/*  name          wa          wb          sb fb  la  lb  ft  cut rez fenv fa fd fs fr  aa ad as ar  ld lr ldp gl dr nz va */
{"BODY LEAD", {WV_SAW,      WV_SAW,      0, 12, 90, 70, 0,  55, 30,  45, 0,18, 20,15,  0,40,90,12,  0, 0,  0,  0,35, 0, 60, 0}},
{"RIVETHEAD", {WV_SQUARE,   WV_PULSE25,  0,  9, 85, 75, 0,  45, 45,  60, 0,12, 10,12,  0,30,85,10,  0, 0,  0,  0,55, 0, 65, 0}},
{"STAB 242", {WV_BRASS,    WV_SAW,      0,  7, 95, 55, 0,  60, 25,  55, 0, 9,  0,10,  0,16, 0,10,  0, 0,  0,  0,45, 0, 75, 0}},
{"HOOVER", {WV_BUZZ,     WV_SAW,    -12, 14, 85, 70, 0,  65, 35,  35, 2,30, 40,20,  3,25,80,18,  1,30, 14,  0,50, 0, 55, 0}},
{"ACID SNEER", {WV_REZ,      WV_SAW,      0,  5, 95, 35, 0,  38, 72,  70, 0, 8,  5, 8,  0,24,70, 8,  0, 0,  0, 14,40, 0, 70, 0}},
{"PULSE LEAD", {WV_PULSE12,  WV_PULSE25,  0, 11, 85, 60, 0,  58, 38,  40, 0,14, 25,14,  0,34,88,12,  2,52, 20,  0,30, 0, 60, 0}},
{"SYNC EDGE", {WV_SYNCSAW,  WV_SQUARE,   0,  8, 85, 55, 0,  42, 45,  55, 0,10, 12,12,  0,26,78,10,  0, 0,  0,  0,48, 0, 66, 0}},
{"COLD LEAD", {WV_TRI,      WV_SINE,    12,  6, 85, 45, 0,  48, 20,  30, 4,34, 45,25,  6,40,85,30,  1,24, 10, 10,15, 0, 55, 0}},
{"SUB GROWL", {WV_SUBGROWL, WV_SINE,   -12,  0, 95, 45, 0,  30, 15,  35, 0,14, 10,10,  0,30,80,10,  0, 0,  0,  8,30, 0, 60, 0}},
{"RUBBER BASS", {WV_SAW,      WV_SQUARE, -12,  4, 90, 50, 0,  34, 55,  65, 0,10,  0,10,  0,22,60, 8,  0, 0,  0,  6,38, 0, 70, 0}},
{"ACID BASS", {WV_REZ,      WV_SINE,   -12,  0, 95, 40, 0,  26, 80,  78, 0, 7,  0, 8,  0,20,55, 8,  0, 0,  0, 20,45, 0, 72, 0}},
{"SAW BASS", {WV_SAW,      WV_SUBGROWL,-12, 3, 85, 60, 0,  32, 25,  50, 0,12,  5,10,  0,26,70, 9,  0, 0,  0,  0,32, 0, 66, 0}},
{"COLD PAD", {WV_STRINGS,  WV_SAW,      0, 13, 80, 55, 0,  42, 18,  28, 30,55,60,50, 35,60,90,55,  2,16, 16,  0,10, 0, 40, 0}},
{"GLASS PAD", {WV_GLASS,    WV_SINE,    12,  9, 70, 55, 0,  52, 15,  25, 26,50,55,48, 30,55,88,50,  2,20, 18,  0, 8, 0, 42, 0}},
{"CHOIR VOX", {WV_VOX,      WV_STRINGS,  0, 10, 80, 50, 0,  46, 20,  22, 34,58,62,52, 38,62,92,58,  2,14, 14,  0, 6, 0, 40, 0}},
{"NIGHT STR", {WV_STRINGS,  WV_VOX,    -12,  7, 85, 45, 0,  38, 22,  30, 28,52,58,46, 32,58,90,54,  1,12, 10,  0,10, 0, 42, 0}},
{"ORGAN DUSK", {WV_ORGAN,    WV_SINE,    12,  4, 85, 40, 0,  56, 18,  12, 2,20, 85,25,  2,24,92,22,  2,18, 12,  0,14, 0, 48, 0}},
{"BELL TOLL", {WV_BELL,     WV_METAL,    0,  4, 80, 55, 0,  34, 25,  30, 0,55, 12,60,  0,70, 6,66,  0, 0,  0,  0,20, 0, 55, 0}},
{"METAL STAB", {WV_METAL,    WV_SYNCSAW,  0,  6, 90, 65, 0,  52, 42,  60, 0, 8,  0, 9,  0,15, 0, 9,  0, 0,  0,  0,60, 0, 75, 0}},
{"NOISE SWELL", {WV_SAW,      WV_SAW,      0, 20, 50, 50, 1,  50, 45,  55, 40,60,50,55, 45,70,85,60,  2,10, 24,  0,12,60, 35, 0}},
{"FOLDER", {WV_FOLD,     WV_SUBGROWL,-12, 4, 85, 60, 0,  36, 50,  62, 0,10,  5,10,  0,24,62, 9,  0, 0,  0,  0,52, 0, 70, 0}},
};




/* --------------------------------------------------------------- drums --- */
enum { DR_KICK8, DR_KICK9, DR_KICKHARD, DR_SNARE9, DR_CLAP, DR_SNAP,
       DR_HATC, DR_HATO, DR_RIM, DR_ZAP, DR_IMPACT, DR_CRASH, DR_NUM };
enum { DT_KICK, DT_SNARE, DT_CLAP, DT_HAT, DT_RIM, DT_ZAP, DT_CYM, DT_SNAP, DT_IMPACT };

typedef struct {
    uint8_t type;
    const char *tag;                     /* four characters for the screen */
    float a, b, c, d, e, f;              /* meaning depends on the type */
    float trim;                          /* stands in for the renderer's peak normalisation */
} ddef_t;

/* The numbers are Space Cowboy's. Its renderer normalised each drum to peak 1, which cannot be done a sample at a
 * time, so trim stands in for it, set by ear: the balance may want a nudge. */
static const ddef_t DRUM[DR_NUM] = {
    /* KICK: f0, f1, drop secs, amp decay secs, drive, click */
    {DT_KICK,   "KICK", 160.0f,  46.0f, 0.035f, 0.30f, 1.4f, 0.10f, 0.95f},
    {DT_KICK,   "KICK", 300.0f,  52.0f, 0.020f, 0.16f, 3.2f, 0.35f, 0.95f},
    {DT_KICK,   "KICK", 420.0f,  48.0f, 0.012f, 0.11f, 6.0f, 0.55f, 0.95f},
    /* SNARE: f1, f2, tone decay, noise decay, noise mix */
    {DT_SNARE,  "SNR ", 220.0f, 390.0f, 0.05f,  0.20f, 0.75f, 0.0f, 0.70f},
    {DT_CLAP,   "CLAP", 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.55f},
    {DT_SNAP,   "SNAP", 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.60f},
    /* HAT: decay secs */
    {DT_HAT,    "HAT ", 0.030f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.55f},
    {DT_HAT,    "HATO", 0.190f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.50f},
    {DT_RIM,    "RIM ", 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.60f},
    {DT_ZAP,    "ZAP ", 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.55f},
    {DT_IMPACT, "IMP ", 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.70f},
    /* CYM: decay secs, noise amount */
    {DT_CYM,    "CRSH", 0.9f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.45f},
};

static float K_HAT, K_CYM, K_IMP;        /* one-pole coefficients, fixed: worked out once at boot */
static const float HAT_F[6] = {2637.0f, 3830.0f, 4370.0f, 5310.0f, 6420.0f, 8100.0f};
static const float CYM_F[8] = {1930.0f, 2450.0f, 3170.0f, 3990.0f, 5230.0f, 6710.0f, 8420.0f, 10370.0f};

typedef struct {
    uint8_t busy, id;
    float t;                             /* seconds since the hit, for the staged shapes */
    float env, env2, f, fk, lvl, norm;
    float k1, k2;                        /* the decay per sample: exp() belongs at the hit, not in the loop */
    float ph[8];
    float lp, hp, bp1, bp2;
    float cb, ct;                        /* CLAP: its bursts and its tail, each decaying on its own */
    uint8_t cn, ctail;
} dvoice_t;
static dvoice_t dv[NDVOICE];

#define MB_KEEP 8                        /* how many arrangements the shortlist holds */
#define SET_MAGIC 0x4D424B36u            /* "MBK6": bump whenever settings_t changes shape */
typedef struct {
    uint32_t magic;
    uint8_t tempo;                       /* 60..200 BPM */
    uint8_t drum_lvl, bass_lvl, lead_lvl;    /* 0..16 */
    uint8_t preset;                      /* lead patch */
    uint8_t bass_preset;                 /* bassline patch, same bank */
    patch_t wc_lead, wc_bass;            /* the working copies the editor changes */
    uint8_t fx_ld, fx_lr, fx_dr;         /* lead->delay, lead->reverb, drums->reverb, 0..100 */
    uint8_t fx_div, fx_fb, fx_size, fx_damp;
    int8_t octave;
    uint8_t ble_off;
    uint8_t chord_lvl;                   /* the chords have a level of their own */
    uint8_t mel_off;                     /* 1: the line is yours to play, not generated */
    uint16_t seed;                       /* the phrase it is on */
    uint8_t style, keyc;
    /* the shortlist: arrangements worth coming back to. A seed only returns what you heard under the
       style and key it was found in, so each slot keeps all three. */
    uint16_t keep[MB_KEEP];
    uint8_t keep_style[MB_KEEP], keep_key[MB_KEEP];
    uint8_t nkeep;
} settings_t;
static settings_t set;
static uint8_t set_dirty;

/* ------------------------------------------------------------ wavetables --- */
/* Space Cowboy's harmonic recipes, which are formulas rather than data, so they cross over exactly. What cannot
 * cross is its table size: ten full-length mips per wave is 80 KB each. Here each mip halves, so a wave is 4 KB. */
#define WT_MIPS 8
#define WT_TOTAL 1020u
static const uint16_t WT_LEN[WT_MIPS] = {512u, 256u, 128u, 64u, 32u, 16u, 8u, 4u};
static const uint16_t WT_OFF[WT_MIPS] = {0u, 512u, 768u, 896u, 960u, 992u, 1008u, 1016u};
static float wt_data[NWAVE][WT_TOTAL] PLAT_POOL;



/* SyncSaw and Fold are time-domain shapes in Space Cowboy, not harmonic recipes, so their spectra are
 * precomputed here rather than transformed on the device. */
typedef struct { uint16_t h; float a, b; } wcoef_t;
static const wcoef_t WC_SYNCSAW[] = {
    {1u,-0.01814f,0.21023f}, {2u,-0.07966f,0.39219f}, {3u,0.17277f,-0.37292f}, {4u,0.08204f,-0.03524f},
    {5u,0.26130f,0.16430f}, {6u,-0.05366f,-0.02871f}, {7u,-0.04548f,0.02486f}, {8u,0.16358f,-0.10213f},
    {9u,0.03624f,0.01658f}, {10u,0.05163f,0.11205f}, {11u,-0.01454f,-0.07128f}, {12u,-0.00115f,-0.01708f},
    {13u,0.12732f,0.00044f}, {14u,-0.00161f,0.01540f}, {15u,-0.01058f,0.05231f}, {16u,0.03252f,-0.06981f},
    {17u,0.01941f,-0.00781f}, {18u,0.07246f,0.04589f}, {19u,-0.01714f,-0.00897f}, {20u,-0.01574f,0.00879f},
    {21u,0.06242f,-0.03870f}, {22u,0.01474f,0.00716f}, {23u,0.02236f,0.04880f}, {24u,-0.00669f,-0.03266f},
    {25u,-0.00038f,-0.00798f}, {26u,0.06366f,0.00044f}, {27u,-0.00100f,0.00818f}, {28u,-0.00565f,0.02804f},
    {29u,0.01801f,-0.03846f}, {30u,0.01106f,-0.00415f}, {31u,0.04201f,0.02679f}, {32u,-0.01029f,-0.00527f},
    {33u,-0.00943f,0.00538f}, {34u,0.03861f,-0.02377f}, {35u,0.00921f,0.00473f}, {36u,0.01423f,0.03123f},
    {37u,-0.00436f,-0.02118f}, {38u,-0.00014f,-0.00511f}, {39u,0.04244f,0.00044f}, {40u,-0.00079f,0.00565f},
    {41u,-0.00384f,0.01916f}, {42u,0.01248f,-0.02651f}, {43u,0.00776f,-0.00270f}, {44u,0.02955f,0.01898f},
    {45u,-0.00740f,-0.00371f}, {46u,-0.00669f,0.00390f}, {47u,0.02798f,-0.01710f}, {48u,0.00667f,0.00362f},
    {49u,0.01041f,0.02298f}, {50u,-0.00324f,-0.01567f}, {52u,0.03183f,0.00044f}, {53u,-0.00068f,0.00437f},
    {54u,-0.00291f,0.01455f}, {55u,0.00957f,-0.02022f}, {56u,0.00599f,-0.00193f}, {57u,0.02277f,0.01473f},
    {58u,-0.00581f,-0.00285f}, {59u,-0.00515f,0.00307f}, {60u,0.02195f,-0.01332f}, {61u,0.00521f,0.00299f},
    {62u,0.00820f,0.01819f}, {63u,-0.00258f,-0.01243f}, {65u,0.02546f,0.00044f}, {67u,-0.00234f,0.01173f},
    {68u,0.00777f,-0.01633f}, {69u,0.00489f,-0.00144f}, {70u,0.01851f,0.01206f}, {71u,-0.00480f,-0.00230f},
    {72u,-0.00418f,0.00254f}, {73u,0.01807f,-0.01089f}, {74u,0.00427f,0.00257f}, {75u,0.00675f,0.01506f},
    {76u,-0.00215f,-0.01030f}, {78u,0.02122f,0.00044f}, {80u,-0.00195f,0.00983f}, {81u,0.00654f,-0.01369f},
    {82u,0.00413f,-0.00111f}, {83u,0.01558f,0.01022f}, {84u,-0.00410f,-0.00193f}, {86u,0.01536f,-0.00919f},
    {88u,0.00573f,0.01286f}, {89u,-0.00185f,-0.00879f}, {91u,0.01819f,0.00044f}, {93u,-0.00167f,0.00846f},
    {94u,0.00566f,-0.01178f}, {96u,0.01345f,0.00888f}, {99u,0.01337f,-0.00794f}, {101u,0.00497f,0.01122f},
    {102u,-0.00162f,-0.00767f}, {104u,0.01591f,0.00044f}, {106u,-0.00146f,0.00743f}, {107u,0.00499f,-0.01033f},
    {109u,0.01183f,0.00787f}, {112u,0.01183f,-0.00698f}, {114u,0.00438f,0.00996f}, {115u,-0.00144f,-0.00680f},
    {117u,0.01415f,0.00044f}, {119u,-0.00130f,0.00662f}, {120u,0.00446f,-0.00920f}, {122u,0.01055f,0.00707f},
    {125u,0.01062f,-0.00622f}, {127u,0.00392f,0.00895f}, {128u,-0.00130f,-0.00611f}, {130u,0.01273f,0.00044f},
    {132u,-0.00117f,0.00597f}, {133u,0.00404f,-0.00829f}, {135u,0.00952f,0.00642f}, {138u,0.00963f,-0.00560f},
    {140u,0.00354f,0.00814f}, {141u,-0.00119f,-0.00555f}, {143u,0.01157f,0.00044f}, {145u,-0.00106f,0.00544f},
    {146u,0.00369f,-0.00754f}, {148u,0.00867f,0.00589f}, {151u,0.00882f,-0.00509f}, {153u,0.00322f,0.00746f},
    {154u,-0.00110f,-0.00508f}, {156u,0.01061f,0.00044f}, {158u,-0.00097f,0.00500f}, {159u,0.00340f,-0.00691f},
    {161u,0.00795f,0.00544f}, {164u,0.00813f,-0.00466f}, {166u,0.00296f,0.00689f}, {167u,-0.00102f,-0.00468f},
    {169u,0.00979f,0.00044f}, {171u,-0.00090f,0.00462f}, {172u,0.00316f,-0.00638f}, {174u,0.00734f,0.00506f},
    {177u,0.00755f,-0.00429f}, {179u,0.00273f,0.00640f}, {180u,-0.00095f,-0.00434f}, {182u,0.00909f,0.00044f},
    {184u,-0.00083f,0.00430f}, {185u,0.00294f,-0.00592f}, {187u,0.00682f,0.00473f}, {190u,0.00704f,-0.00398f},
    {192u,0.00253f,0.00597f}, {193u,-0.00089f,-0.00405f}, {195u,0.00849f,0.00044f}, {197u,-0.00078f,0.00402f},
    {198u,0.00276f,-0.00553f}, {200u,0.00637f,0.00445f}, {203u,0.00660f,-0.00370f}, {205u,0.00236f,0.00561f},
    {208u,0.00795f,0.00044f}, {211u,0.00260f,-0.00518f}, {213u,0.00597f,0.00420f}, {216u,0.00621f,-0.00346f},
    {218u,0.00221f,0.00528f}, {221u,0.00749f,0.00044f}, {224u,0.00245f,-0.00487f}, {226u,0.00561f,0.00398f},
    {229u,0.00587f,-0.00324f}, {231u,0.00208f,0.00499f}, {234u,0.00707f,0.00044f}, {237u,0.00233f,-0.00460f},
    {239u,0.00530f,0.00378f}, {242u,0.00556f,-0.00305f}, {244u,0.00196f,0.00473f}, {247u,0.00670f,0.00044f},
    {250u,0.00221f,-0.00435f}, {252u,0.00502f,0.00360f}, {255u,0.00529f,-0.00288f},
};
#define NWC_SYNCSAW 163
static const wcoef_t WC_FOLD[] = {
    {1u,0.35845f,0.00000f}, {3u,0.74678f,0.00000f}, {5u,0.14357f,0.00000f}, {7u,0.01126f,0.00000f},
};
#define NWC_FOLD 4

static float wave_harm(uint32_t w, uint32_t h)   /* amplitude of harmonic h, h >= 1 */
{
    float fh = (float)h, g;
    switch (w) {
    case WV_SINE:     return h == 1u ? 1.0f : 0.0f;
    case WV_TRI:      if (h & 1u) { g = 1.0f / (fh * fh); return (((h - 1u) / 2u) & 1u) ? -g : g; } return 0.0f;
    case WV_SAW:      return 1.0f / fh;
    case WV_SQUARE:   return (h & 1u) ? 1.0f / fh : 0.0f;
    case WV_PULSE25:  return fm_sin_turns(0.25f * fh * 0.5f) / fh;     /* sin(pi*h*d)/h, d = 0.25 */
    case WV_PULSE12:  return fm_sin_turns(0.125f * fh * 0.5f) / fh;
    case WV_SUBGROWL: return h == 1u ? 1.0f : h == 2u ? 0.28f : h == 3u ? 0.14f : h == 5u ? 0.05f : 0.0f;
    case WV_REZ:      { float d = (fh - 16.0f) * 0.5f; return 1.0f / fh + 0.9f * fm_expf(-d * d); }
    case WV_BUZZ:     g = 1.0f / fh; if (h >= 7u && h <= 24u) g *= 1.9f; return g;
    case WV_BRASS:    { float d = (fh - 9.0f) / 2.5f; g = 1.0f / fh; if (h >= 2u && h <= 6u) g *= 1.75f;
                        return g + 0.25f * fm_expf(-d * d); }
    case WV_HOLLOW:   if (h & 1u) { g = 1.0f / fh; if (h >= 5u && h <= 11u) g *= 0.25f; return g; } return 0.0f;
    case WV_ORGAN:    switch (h) { case 1u: return 0.9f; case 2u: return 1.0f; case 3u: return 0.45f;
                                   case 4u: return 0.55f; case 6u: return 0.3f; case 8u: return 0.25f;
                                   case 12u: return 0.12f; default: return 0.0f; }
    case WV_STRINGS:  g = (1.0f / fh) * fm_expf(-fh / 22.0f); if (h % 7u == 0u) g *= 0.4f; return g;
    case WV_VOX:      { float d1 = (fh - 1.0f) / 1.2f, d2 = (fh - 7.0f) / 1.6f, d3 = (fh - 15.0f) / 2.2f;
                        return (1.0f / fh) * 0.2f + fm_expf(-d1 * d1) + 0.9f * fm_expf(-d2 * d2)
                               + 0.55f * fm_expf(-d3 * d3); }
    case WV_GLASS:    switch (h) { case 1u: return 0.5f; case 4u: return 1.0f; case 7u: return 0.7f;
                                   case 11u: return 0.5f; case 18u: return 0.35f; case 27u: return 0.22f;
                                   case 36u: return 0.12f; default: return 0.0f; }
    case WV_BELL:     switch (h) { case 1u: return 1.0f; case 3u: return 0.6f; case 5u: return 0.42f;
                                   case 8u: return 0.3f; case 13u: return 0.18f; case 19u: return 0.1f;
                                   default: return 0.0f; }
    case WV_METAL:    switch (h) { case 1u: return 0.7f; case 6u: return 1.0f; case 10u: return 0.75f;
                                   case 17u: return 0.55f; case 23u: return 0.4f; case 31u: return 0.3f;
                                   case 41u: return 0.2f; default: return 0.0f; }
    default:          return 0.0f;
    }
}

static void wavetables_build(void)       /* additive, band-limited per mip; a fraction of a second at boot */
{
    uint32_t w, m, i, h, nwc;
    const wcoef_t *wc;
    for (w = 0; w < NWAVE; w++) {
        wc = w == WV_SYNCSAW ? WC_SYNCSAW : (w == WV_FOLD ? WC_FOLD : 0);
        nwc = w == WV_SYNCSAW ? NWC_SYNCSAW : (w == WV_FOLD ? NWC_FOLD : 0u);
        for (m = 0; m < WT_MIPS; m++) {
            float *t = &wt_data[w][WT_OFF[m]];
            uint32_t len = WT_LEN[m], nh = len / 2u - 1u;
            float peak = 0.0f, inv;
            for (i = 0; i < len; i++)
                t[i] = 0.0f;
            if (wc) {
                for (h = 0; h < nwc; h++) {
                    uint32_t hh = wc[h].h;
                    if (hh > nh)
                        break;
                    for (i = 0; i < len; i++) {
                        float ph = (float)(hh * i & (len - 1u)) / (float)len, c = ph + 0.25f;
                        if (c >= 1.0f)
                            c -= 1.0f;
                        t[i] += wc[h].a * fm_sin_turns(ph) + wc[h].b * fm_sin_turns(c);
                    }
                }
            } else {
                for (h = 1u; h <= nh; h++) {
                    float a = wave_harm(w, h);
                    if (a > -0.0005f && a < 0.0005f)
                        continue;
                    for (i = 0; i < len; i++)
                        t[i] += a * fm_sin_turns((float)(h * i & (len - 1u)) / (float)len);
                }
            }
            for (i = 0; i < len; i++) {
                float v = fm_fabsf(t[i]);
                if (v > peak)
                    peak = v;
            }
            inv = peak > 0.0001f ? 1.0f / peak : 0.0f;
            for (i = 0; i < len; i++)
                t[i] *= inv;
        }
    }
}

static float wt_read(uint32_t w, uint32_t m, float ph)   /* ph in turns, 0..1 */
{
    const float *t = &wt_data[w][WT_OFF[m]];
    uint32_t len = WT_LEN[m];
    float x = ph * (float)len;
    uint32_t i = (uint32_t)x;
    float fr = x - (float)i;
    uint32_t j = (i + 1u) & (len - 1u);
    i &= len - 1u;
    return t[i] + (t[j] - t[i]) * fr;
}

static uint32_t wt_mip(float inc)        /* the largest table that will not alias at this increment */
{
    uint32_t m;
    for (m = 0; m < WT_MIPS - 1u; m++)
        if ((float)WT_LEN[m] * inc <= 1.0f)
            return m;
    return WT_MIPS - 1u;
}

/* ---------------------------------------------------------------- voices --- */
static volatile int32_t lead_note = -1;
static volatile float lead_vel = 1.0f;
static volatile uint8_t tr_play;
static volatile uint32_t tr_step;

static float step_acc;
static float gain_now;

/* Bit depth and rate at once: the level is rounded to a coarser step and held for a few
   samples. At 0 the sample passes through untouched and this costs one compare. */
typedef struct { float hold, q, iq; uint16_t cnt, step; uint8_t amt; } crush_t;
static crush_t cr_lead, cr_bass;

static float crush_run(crush_t *c, float x, uint8_t amt)
{
    if (!amt)
        return x;
    if (amt != c->amt) {                 /* only when the knob moves: no divide per sample */
        c->amt = amt;
        c->step = (uint16_t)(1u + (uint32_t)amt / 12u);
        c->iq = 1.0f + (float)amt * 0.6f;
        c->q = 1.0f / c->iq;
    }
    if (++c->cnt >= c->step) {
        c->cnt = 0u;
        c->hold = c->q * fm_floorf(x * c->iq + 0.5f);
    }
    return c->hold;
}
#ifdef APP_USB_CAPTURE
#define STEM_SCALE 2800000.0f            /* the drums alone reach +5.4 dBFS at the master's scale: the stems sit below it; one scale for all four keeps the balance */
#define STEM_CEIL 8388607.0f             /* 24-bit full scale, a net only */
static int32_t stem[4 * APP_BLOCK];      /* drums, bass, chords, lead: dry, side by side */
static uint8_t stem_on;
static int32_t stem_put(float v)
{
    v *= STEM_SCALE;
    return (int32_t)(v > STEM_CEIL ? STEM_CEIL : (v < -STEM_CEIL ? -STEM_CEIL : v));
}
#endif
static float bass_step_len = 8000.0f;
static int32_t bass_gate;
static uint32_t klp_rng = 0x4B4C5021u;
static void mb_generate(void);
static void lead_patch_apply(void);

static float klp_noise(void)
{
    klp_rng ^= klp_rng << 13;
    klp_rng ^= klp_rng >> 17;
    klp_rng ^= klp_rng << 5;
    return (float)(int32_t)klp_rng * (1.0f / 2147483648.0f);
}

static float decay_k(float secs)         /* one sample of exp(-t/secs), as a multiplier */
{
    return fm_expf(-DT / (secs > 0.0001f ? secs : 0.0001f));
}

static float note_inc(int32_t note)      /* turns per sample */
{
    return 440.0f * fm_exp2f((float)(note - 69) / 12.0f) * DT;
}

static void drum_hit(uint32_t id, float lvl)
{
    const ddef_t *d;
    dvoice_t *v = 0;
    uint32_t i;
    float oldest = -1.0f;
    if (id >= (uint32_t)DR_NUM)
        return;
    for (i = 0; i < NDVOICE; i++)        /* a free voice, else the one running longest */
        if (!dv[i].busy) {
            v = &dv[i];
            break;
        } else if (dv[i].t > oldest) {
            oldest = dv[i].t;
            v = &dv[i];
        }
    d = &DRUM[id];
    for (i = 0; i < 8u; i++)
        v->ph[i] = 0.0f;
    v->busy = 1;
    v->id = (uint8_t)id;
    v->t = 0.0f;
    v->env = 1.0f;
    v->env2 = 1.0f;
    v->lp = v->hp = v->bp1 = v->bp2 = 0.0f;
    v->lvl = lvl * d->trim;
    v->norm = 1.0f;
    v->cb = v->ct = 0.0f;
    v->cn = v->ctail = 0u;
    v->k1 = v->k2 = 1.0f;
    v->f = 0.0f;
    v->fk = 0.0f;
    switch (d->type) {
    case DT_KICK:
        v->f = d->a;                     /* starts high, falls to d->b */
        v->fk = 1.0f - decay_k(d->c);
        v->k1 = decay_k(d->d);
        v->k2 = decay_k(0.004f);
        v->norm = 1.0f / fm_tanhf(d->e);
        break;
    case DT_SNARE:
        v->k1 = decay_k(d->c);
        v->k2 = decay_k(d->d);
        break;
    case DT_CLAP:
        v->k1 = decay_k(0.006f);
        v->k2 = decay_k(0.09f);
        break;
    case DT_HAT:
    case DT_CYM:
        v->k1 = decay_k(d->a);
        break;
    case DT_RIM:
        v->k1 = decay_k(0.012f);
        v->k2 = decay_k(0.002f);
        break;
    case DT_ZAP:
        v->f = 3860.0f;
        v->fk = 1.0f - decay_k(0.03f);
        v->k1 = decay_k(0.12f);
        break;
    case DT_SNAP:
        v->k1 = decay_k(0.035f);
        v->k2 = decay_k(0.014f);
        break;
    case DT_IMPACT:
        v->f = 298.0f;
        v->fk = 1.0f - decay_k(0.02f);
        v->k1 = decay_k(0.5f);
        v->k2 = decay_k(0.06f);
        break;
    default:
        break;
    }
}

static float drum_run(dvoice_t *v)       /* one sample of one drum voice */
{
    const ddef_t *d = &DRUM[v->id];
    float s = 0.0f, n, a, e;
    uint32_t k;
    v->t += DT;
    switch (d->type) {
    case DT_KICK:
        v->f += (d->b - v->f) * v->fk;
        v->ph[0] += v->f * DT;
        if (v->ph[0] >= 1.0f)
            v->ph[0] -= 1.0f;
        v->env *= v->k1;
        v->env2 *= v->k2;
        s = fm_tanhf(d->e * (fm_sin_turns(v->ph[0]) * v->env + klp_noise() * d->f * v->env2)) * v->norm;
        if (v->env < 0.0006f)
            v->busy = 0;
        break;
    case DT_SNARE:
        v->ph[0] += d->a * DT;
        v->ph[1] += d->b * DT;
        if (v->ph[0] >= 1.0f) v->ph[0] -= 1.0f;
        if (v->ph[1] >= 1.0f) v->ph[1] -= 1.0f;
        v->env *= v->k1;
        v->env2 *= v->k2;
        s = (0.6f * fm_sin_turns(v->ph[0]) + 0.4f * fm_sin_turns(v->ph[1])) * v->env;
        n = klp_noise();
        a = 6.2831853f * 1900.0f * DT;
        v->bp1 += a * (n - v->bp1);
        v->bp2 += a * (v->bp1 - v->bp2);
        s = fm_tanhf(s * (1.0f - d->e) + (v->bp1 - v->bp2) * 4.0f * v->env2 * d->e);
        if (v->env2 < 0.0006f)
            v->busy = 0;
        break;
    case DT_CLAP:                        /* three retriggered bursts, then a tail */
        while (v->cn < 3u && v->t >= (float)v->cn * 0.011f) {
            v->cb += 1.0f;               /* each burst joins the sum as it is struck */
            v->cn++;
        }
        v->cb *= v->k1;
        if (v->t >= 0.033f) {
            if (!v->ctail) {
                v->ctail = 1u;
                v->ct = 1.1f;
            }
            v->ct *= v->k2;
        }
        e = v->cb + v->ct;
        n = klp_noise();
        a = 6.2831853f * 1200.0f * DT;
        v->bp1 += a * (n - v->bp1);
        v->bp2 += a * (v->bp1 - v->bp2);
        s = fm_tanhf((v->bp1 - v->bp2) * 6.0f * e);
        if (v->t > 0.55f)
            v->busy = 0;
        break;
    case DT_HAT:
        for (k = 0; k < 6u; k++) {
            v->ph[k] += HAT_F[k] * DT;
            if (v->ph[k] >= 1.0f)
                v->ph[k] -= fm_floorf(v->ph[k]);
            s += v->ph[k] < 0.5f ? 1.0f : -1.0f;
        }
        s *= (1.0f / 6.0f);
        v->hp = K_HAT * v->hp + (1.0f - K_HAT) * s;
        v->env *= v->k1;
        s = fm_tanhf((s - v->hp) * 2.2f * v->env);
        if (v->env < 0.0006f)
            v->busy = 0;
        break;
    case DT_RIM:
        v->ph[0] += 1750.0f * DT;
        if (v->ph[0] >= 1.0f)
            v->ph[0] -= fm_floorf(v->ph[0]);
        v->env *= v->k1;
        v->env2 *= v->k2;
        s = fm_tanhf(1.8f * (fm_sin_turns(v->ph[0]) * v->env + 0.5f * klp_noise() * v->env2));
        if (v->t > 0.12f)
            v->busy = 0;
        break;
    case DT_ZAP:
        v->f += (60.0f - v->f) * v->fk;
        v->ph[0] += v->f * DT;
        if (v->ph[0] >= 1.0f)
            v->ph[0] -= fm_floorf(v->ph[0]);
        v->env *= v->k1;
        s = fm_tanhf(2.2f * fm_sin_turns(v->ph[0]) * v->env);
        if (v->env < 0.0006f)
            v->busy = 0;
        break;
    case DT_CYM:
        for (k = 0; k < 8u; k++) {
            v->ph[k] += CYM_F[k] * DT;
            if (v->ph[k] >= 1.0f)
                v->ph[k] -= fm_floorf(v->ph[k]);
            s += v->ph[k] < 0.5f ? 1.0f : -1.0f;
        }
        s = s * (1.0f / 8.0f) + d->b * klp_noise();
        v->hp = K_CYM * v->hp + (1.0f - K_CYM) * s;
        v->env *= v->k1;
        s = fm_tanhf((s - v->hp) * 2.4f * v->env);
        if (v->env < 0.0004f)
            v->busy = 0;
        break;
    case DT_SNAP:
        n = klp_noise();
        a = 6.2831853f * 1600.0f * DT;
        v->bp1 += a * (n - v->bp1);
        v->bp2 += a * (v->bp1 - v->bp2);
        v->ph[0] += 820.0f * DT;
        if (v->ph[0] >= 1.0f)
            v->ph[0] -= 1.0f;
        v->env *= v->k1;
        v->env2 *= v->k2;
        s = fm_tanhf((v->bp1 - v->bp2) * 5.0f * v->env + fm_sin_turns(v->ph[0]) * v->env2 * 0.6f);
        if (v->env < 0.0006f)
            v->busy = 0;
        break;
    case DT_IMPACT:
        v->f += (38.0f - v->f) * v->fk;
        v->ph[0] += v->f * DT;
        if (v->ph[0] >= 1.0f)
            v->ph[0] -= 1.0f;
        v->env *= v->k1;
        v->env2 *= v->k2;
        v->lp = K_IMP * v->lp + (1.0f - K_IMP) * klp_noise();
        s = fm_tanhf(1.8f * (fm_sin_turns(v->ph[0]) * v->env + v->lp * 2.0f * v->env2));
        if (v->env < 0.0004f)
            v->busy = 0;
        break;
    default:
        v->busy = 0;
        break;
    }
    return s * v->lvl;
}

/* ------------------------------------------------------------ lead voice --- */
typedef struct { uint8_t stage; float v, a, d, s, r; } adsr_t;

static float secs_from(uint8_t p) { return 0.002f * fm_expf((float)p * 0.0724f); }   /* 2 ms .. 2.7 s */
static float rate_from(uint8_t p) { return 1.0f - fm_expf(-DT / secs_from(p)); }

static void adsr_set(adsr_t *e, uint8_t a, uint8_t d, uint8_t su, uint8_t r)
{
    e->a = rate_from(a);
    e->d = rate_from(d);
    e->r = rate_from(r);
    e->s = (float)su / 100.0f;
}
static void adsr_gate(adsr_t *e, int on) { e->stage = on ? 1u : 4u; }
static float adsr_run(adsr_t *e)
{
    switch (e->stage) {
    case 1u: e->v += (1.08f - e->v) * e->a; if (e->v >= 1.0f) { e->v = 1.0f; e->stage = 2u; } break;
    case 2u: e->v += (e->s - e->v) * e->d; if (fm_fabsf(e->v - e->s) < 0.001f) { e->v = e->s; e->stage = 3u; } break;
    case 3u: e->v = e->s; break;
    case 4u: e->v += -e->v * e->r; if (e->v < 0.0004f) { e->v = 0.0f; e->stage = 0u; } break;
    default: e->v = 0.0f; break;
    }
    return e->v;
}

typedef struct {
    float pha, phb, inc_cur, inc_tgt, ratio_b, glide_k;
    uint32_t wa, wb, ma, mb;
    float lva, lvb, vel, drive, noise_amt;
    adsr_t amp, flt;
    float ic1, ic2, k_, a1, a2, a3;
    float lfo_ph, lfo_inc, lfo_depth, lfo_s;
    uint8_t lfo_dest, ftype;
    float cut_base, fenv_amt;
    uint32_t tick;
} voice_t;
static voice_t bv;                       /* the bassline: one note at a time, by design */
#define NCHORD 3u
static voice_t cvs[NCHORD];              /* the chord, held under everything */
static int16_t cvs_note[NCHORD] = {-1, -1, -1};
static uint8_t cvs_sent[NCHORD];         /* 1: the computer was told this chord note */
static int32_t chord_gate, mel_gate;
static int32_t mel_note = -1;
static voice_t lvs[NLEAD];               /* the lead: a voice per held note */
static int16_t lvs_note[NLEAD];          /* the note each one holds, -1 for none */
static uint32_t lvs_age[NLEAD], lv_age, lead_cap = NLEAD, lead_room;
static const float LEAD_SCALE[NLEAD + 1u] = {1.0f, 1.0f, 0.707f, 0.577f, 0.5f, 0.447f, 0.408f};
static float lead_scale = 1.0f, lead_scale_tgt = 1.0f;

static void voice_apply(voice_t *v, const patch_t *p)
{
    v->wa = p->wa;
    v->wb = p->wb;
    v->lva = (float)p->lvl_a / 100.0f;
    v->lvb = (float)p->lvl_b / 100.0f;
    v->ratio_b = fm_exp2f(((float)p->semi_b + (float)p->fine_b / 100.0f) / 12.0f);
    adsr_set(&v->amp, p->aa, p->ad, p->asus, p->ar);
    adsr_set(&v->flt, p->fa, p->fd, p->fs, p->fr);
    v->ftype = p->ftype;
    v->cut_base = (float)p->cutoff / 100.0f;
    v->fenv_amt = (float)p->fenv / 100.0f;
    v->k_ = 1.0f / (0.62f + (float)p->reso * 0.085f);
    v->drive = 1.0f + (float)p->drive * 0.09f;
    v->noise_amt = (float)p->noise / 100.0f * 0.25f;
    v->lfo_dest = p->lfo_dest;
    v->lfo_inc = (0.05f + (float)p->lfo_rate * 0.2f) * DT;
    v->lfo_depth = (float)p->lfo_depth / 100.0f;
    v->lfo_s = 0.0f;
    v->glide_k = p->glide ? (1.0f - fm_expf(-DT / (0.004f * (float)p->glide))) : 1.0f;
    v->tick = 0u;
}

static void osc_from(voice_t *v, const patch_t *p)   /* the layers, as the patch stands right now */
{
    v->wa = p->wa;
    v->wb = p->wb;
    v->lva = (float)p->lvl_a / 100.0f;
    v->lvb = (float)p->lvl_b / 100.0f;
    v->ratio_b = fm_exp2f(((float)p->semi_b + (float)p->fine_b / 100.0f) / 12.0f);
}

static void voice_note_on(voice_t *v, const patch_t *p, int32_t note, uint32_t vel)
{
    float ia = note_inc(note);
    v->inc_tgt = ia;
    if (v->amp.stage == 0u)
        v->inc_cur = ia;
    v->ma = wt_mip(ia);
    v->mb = wt_mip(ia * v->ratio_b);
    v->vel = 1.0f - (float)p->vel_amp / 100.0f + (float)p->vel_amp / 100.0f * ((float)vel / 127.0f);
    adsr_gate(&v->amp, 1);
    adsr_gate(&v->flt, 1);
}

static float voice_run(voice_t *v)       /* one sample, pre-level */
{
    float lfo = 0.0f, o, ae, fe, ia, ib;
    if (v->amp.stage == 0u)              /* silent: skip the whole voice, so a spare one is nearly free */
        return 0.0f;
    if (v->lfo_dest) {
        v->lfo_ph += v->lfo_inc;
        if (v->lfo_ph >= 1.0f)
            v->lfo_ph -= 1.0f;
        if (v->lfo_dest != 2u)
            v->lfo_s = fm_sin_turns(v->lfo_ph);
        else if ((v->tick & 15u) == 0u)
            v->lfo_s = fm_sin_turns(v->lfo_ph);   /* to the filter, which is only recomputed every 16 samples */
        lfo = v->lfo_s * v->lfo_depth;
    }
    v->inc_cur += (v->inc_tgt - v->inc_cur) * v->glide_k;
    ia = v->inc_cur;
    ib = ia * v->ratio_b;
    if (v->lfo_dest == 1u) {
        float m = fm_exp2f(lfo * 0.17f);
        ia *= m;
        ib *= m;
    }
    v->pha += ia;
    if (v->pha >= 1.0f)
        v->pha -= 1.0f;
    v->phb += ib;
    if (v->phb >= 1.0f)
        v->phb -= 1.0f;
    ae = adsr_run(&v->amp);
    fe = adsr_run(&v->flt);
    if (ae <= 0.0002f)
        return 0.0f;
    o = wt_read(v->wa, v->ma, v->pha) * v->lva + wt_read(v->wb, v->mb, v->phb) * v->lvb;
    if (v->noise_amt > 0.0f)
        o += klp_noise() * v->noise_amt;
    if ((v->tick++ & 15u) == 0u) {
        float oct = v->cut_base * 9.0f + v->fenv_amt * fe * 6.0f + (v->lfo_dest == 2u ? lfo * 4.0f : 0.0f);
        float g = fm_tanf(3.14159265f * 30.0f * fm_exp2f(fm_clampf(oct, 0.0f, 9.1f)) * DT);
        v->a1 = 1.0f / (1.0f + g * (g + v->k_));
        v->a2 = g * v->a1;
        v->a3 = g * v->a2;
    }
    {
        float v3 = o - v->ic2;
        float v1 = v->a1 * v->ic1 + v->a2 * v3;
        float v2 = v->ic2 + v->a2 * v->ic1 + v->a3 * v3;
        v->ic1 = 2.0f * v1 - v->ic1;
        v->ic2 = 2.0f * v2 - v->ic2;
        o = v->ftype == 0u ? v2 : (v->ftype == 1u ? v1 : (o - v->k_ * v1 - v2));
    }
    o = fm_tanhf(o * v->drive);
    if (v->lfo_dest == 3u)
        ae *= 1.0f - v->lfo_depth * 0.5f * (1.0f - fm_sin_turns(v->lfo_ph));
    return o * ae * v->vel;
}

/* Which voice takes a note: the one already on that note, else a silent one, else the one that has been
 * releasing longest, else the oldest note of all. A patch with glide is a mono lead, so it keeps one voice
 * and the new note slides from the old one. */
static void lead_voice_on(int32_t note, uint32_t vel)
{
    const patch_t *p = &set.wc_lead;
    uint32_t k, pick = 0u, bestc = 9u, bestage = 0xFFFFFFFFu, live = 0u;
    if (note < 0 || note > 127)
        return;
    if (p->glide) {
        for (k = 1u; k < NLEAD; k++)
            if (lvs_note[k] >= 0) {
                lvs_note[k] = -1;
                adsr_gate(&lvs[k].amp, 0);
                adsr_gate(&lvs[k].flt, 0);
            }
        lvs_note[0] = (int16_t)note;
        lvs_age[0] = ++lv_age;
        osc_from(&lvs[0], p);
        voice_note_on(&lvs[0], p, note, vel);
        return;
    }
    for (k = 0; k < NLEAD; k++) {
        if (lvs[k].amp.stage)
            live++;
        if (lvs_note[k] == (int16_t)note) {
            pick = k;
            bestc = 0u;
            break;
        }
    }
    if (bestc) {
        for (k = 0; k < NLEAD; k++) {
            uint32_t c = lvs[k].amp.stage == 0u ? 0u : (lvs[k].amp.stage == 4u ? 1u : 2u);
            if (live >= lead_cap && c == 0u)   /* at the cap: reuse a sounding voice, do not add one */
                c = 3u;
            if (c < bestc || (c == bestc && lvs_age[k] < bestage)) {
                bestc = c;
                bestage = lvs_age[k];
                pick = k;
            }
        }
    }
    lvs_note[pick] = (int16_t)note;
    lvs_age[pick] = ++lv_age;
    osc_from(&lvs[pick], p);
    voice_note_on(&lvs[pick], p, note, vel);
}

static void lead_voice_off(int32_t note)
{
    uint32_t k;
    for (k = 0; k < NLEAD; k++)
        if (lvs_note[k] == (int16_t)note) {
            lvs_note[k] = -1;
            adsr_gate(&lvs[k].amp, 0);
            adsr_gate(&lvs[k].flt, 0);
        }
}

#define MB_STEPS 16
#define MB_PARTS 4

static int8_t mb_mel[MB_STEPS], mb_mel_raw[MB_STEPS], mb_bas[MB_STEPS];
static uint8_t mb_len[MB_STEPS], mb_chd[MB_STEPS], mb_drm[MB_STEPS], mb_drm_base[MB_STEPS];
static uint8_t mb_step, mb_style, mb_key = 9u, mb_bar, mb_phrase;
static uint8_t mb_hold;  /* 0 the phrase rotates, 1 stay on A, 2 stay on B */

/* The eight styles, as the musical facts that tell them apart: how fast, what scale, how busy the line is,
 * where the drums fall, and the colour the box wears while it is in that style. */
typedef struct {
    const char *name;
    uint8_t tempo;          /* where the style sits by default */
    uint8_t scale;          /* into MB_SCALES */
    uint8_t density;        /* 0..100, how often a step takes a note */
    uint8_t step;           /* the widest leap, in scale degrees */
    uint8_t octave;         /* the lead's octave over the key */
    uint16_t kick, snare, hat;
    uint8_t kick_id, snare_id, hat_id;      /* which drums the kit uses */
    uint8_t kick_add, snare_add, hat_den, bass_den;  /* how far the bed may wander, 0..100 */
    uint8_t swing;                          /* how late the off sixteenths fall, 0..40 */
    uint8_t note_len;                       /* how much of its step a melody note holds, percent */
    uint16_t chord_mask;                    /* which steps the chord speaks on */
    uint8_t chord_len;                      /* and for how many steps */
    uint8_t chord_maj;                      /* the chord's third */
    patch_t lead, bass, chord;              /* how the style sounds */
    uint16_t accent;
} style_t;

enum { W_SINE, W_TRI, W_SAW, W_SQR, W_P25, W_P12, W_SUB, W_REZ, W_BUZZ, W_BRASS,
       W_HOLLOW, W_ORGAN, W_STRINGS, W_VOX, W_GLASS, W_BELL, W_METAL, W_SYNCSAW, W_FOLD };
/*            wa wb  sem fin  la lb   ft cut rez fenv  fa fd fs fr   aa ad as ar   ld lr lD  gl dr no va */
#define B(n) (1u << (n))
#define FOUR  (B(0) | B(4) | B(8) | B(12))
#define EIGHT (FOUR | B(2) | B(6) | B(10) | B(14))
#define ALL16 0xFFFFu
#define BACKBEAT (B(4) | B(12))
#define OFFBEAT (B(2) | B(6) | B(10) | B(14))

static const style_t MB_STYLE[8] = {
  {"PHONK", 70u, 1u, 55u, 3u, 1u, B(0) | B(6) | B(10), BACKBEAT, OFFBEAT,
   DR_KICK9, DR_SNARE9, DR_HATC, 10u, 8u, 85u, 25u, 22u, 88u, B(0) | B(8), 7u, 0u,
   {W_SQR, W_METAL,  0,  4, 78u, 34u, 0u, 72u, 26u,  18, 0u, 30u, 10u, 30u, 0u, 34u, 20u, 34u, 0u, 0u, 0u,  0u, 28u, 0u, 72u, 0},
   {W_SINE, W_SUB,   0,  0, 92u, 48u, 0u, 26u, 14u,  10, 0u, 40u, 60u, 44u, 2u, 70u, 86u, 56u, 0u, 0u, 0u, 26u, 34u, 0u, 70u, 0},
   {W_HOLLOW, W_VOX, 0,  7, 56u, 40u, 0u, 40u, 16u,  12, 30u, 60u, 60u, 56u, 46u, 60u, 80u, 62u, 2u, 10u, 12u, 0u, 8u, 0u, 50u, 0},
   RGB(176, 92, 255)},

  {"HEAVY METAL", 168u, 1u, 85u, 2u, 0u, 0x5555u, BACKBEAT, ALL16,
   DR_KICKHARD, DR_SNARE9, DR_HATC, 20u, 10u, 95u, 60u, 0u, 32u, FOUR, 3u, 0u,
   {W_SYNCSAW, W_SAW, 0, -6, 84u, 62u, 0u, 58u, 24u,  30, 0u, 18u, 14u, 16u, 0u, 16u, 18u, 14u, 0u, 0u, 0u,  0u, 66u, 0u, 84u, 0},
   {W_SAW, W_SQR,    -12,  5, 88u, 54u, 0u, 34u, 18u,  16, 0u, 30u, 50u, 30u, 0u, 36u, 80u, 30u, 0u, 0u, 0u,  0u, 66u, 0u, 72u, 0},
   {W_SQR, W_SAW,     0,  3, 70u, 52u, 0u, 50u, 14u,  14, 0u, 40u, 56u, 44u, 2u, 40u, 76u, 40u, 0u, 0u, 0u,  0u, 48u, 0u, 60u, 0},
   RGB(255, 48, 48)},

  {"GOTH", 124u, 0u, 45u, 2u, 0u, B(0) | B(8), BACKBEAT, EIGHT,
   DR_KICK8, DR_SNARE9, DR_HATC, 12u, 6u, 80u, 55u, 0u, 92u, B(0), 15u, 0u,
   {W_STRINGS, W_VOX, 0,  9, 74u, 52u, 0u, 48u, 20u,  20, 10u, 50u, 54u, 52u, 20u, 54u, 84u, 58u, 1u, 16u, 10u, 0u, 14u, 0u, 60u, 0},
   {W_SAW, W_SQR,     0,  4, 86u, 40u, 0u, 30u, 22u,  18, 0u, 34u, 56u, 36u, 0u, 40u, 82u, 38u, 0u, 0u, 0u,  6u, 30u, 0u, 68u, 0},
   {W_ORGAN, W_STRINGS, 0, 6, 60u, 46u, 0u, 42u, 12u,  10, 30u, 60u, 62u, 58u, 44u, 62u, 86u, 64u, 2u, 12u, 14u, 0u, 10u, 0u, 50u, 0},
   RGB(168, 140, 255)},

  {"VAPORWAVE", 68u, 2u, 35u, 4u, 1u, B(0) | B(8), BACKBEAT, FOUR,
   DR_KICK8, DR_SNAP, DR_HATC, 6u, 4u, 70u, 15u, 16u, 96u, B(0), 15u, 1u,
   {W_GLASS, W_BELL,  0, 10, 70u, 46u, 0u, 56u, 10u,  14, 20u, 58u, 50u, 60u, 30u, 60u, 76u, 66u, 1u, 10u, 14u, 0u, 6u, 0u, 54u, 0},
   {W_SINE, W_TRI,    0,  3, 90u, 40u, 0u, 24u, 10u,   8, 0u, 40u, 60u, 46u, 4u, 60u, 84u, 56u, 0u, 0u, 0u, 14u, 10u, 0u, 60u, 0},
   {W_STRINGS, W_VOX, 0, 12, 62u, 54u, 0u, 38u, 10u,  10, 40u, 62u, 66u, 62u, 56u, 64u, 88u, 70u, 2u, 8u, 18u, 0u, 6u, 0u, 46u, 0},
   RGB(255, 128, 214)},

  {"DREAM POP", 104u, 2u, 40u, 3u, 1u, B(0) | B(6) | B(8), BACKBEAT, EIGHT,
   DR_KICK8, DR_SNAP, DR_HATC, 10u, 6u, 75u, 20u, 8u, 96u, B(0), 15u, 1u,
   {W_GLASS, W_STRINGS, 0, 7, 72u, 50u, 0u, 54u, 12u,  16, 18u, 56u, 54u, 58u, 32u, 58u, 82u, 62u, 2u, 12u, 10u, 0u, 8u, 0u, 56u, 0},
   {W_SINE, W_TRI,    0,  2, 88u, 38u, 0u, 26u, 10u,   8, 0u, 40u, 58u, 44u, 2u, 56u, 84u, 54u, 0u, 0u, 0u, 10u, 8u, 0u, 58u, 0},
   {W_VOX, W_STRINGS, 0,  9, 60u, 52u, 0u, 40u, 10u,  10, 38u, 62u, 64u, 60u, 52u, 62u, 88u, 68u, 2u, 10u, 14u, 0u, 6u, 0u, 46u, 0},
   RGB(126, 214, 255)},

  {"HYPER POP", 158u, 3u, 90u, 5u, 1u, B(0) | B(3) | B(8) | B(11), BACKBEAT, ALL16,
   DR_KICKHARD, DR_CLAP, DR_HATC, 25u, 15u, 90u, 35u, 0u, 70u, B(0) | B(8), 7u, 1u,
   {W_SYNCSAW, W_SAW, 0, 14, 82u, 66u, 0u, 78u, 28u,  22, 0u, 30u, 46u, 32u, 0u, 28u, 72u, 30u, 0u, 0u, 0u,  0u, 40u, 0u, 74u, 0},
   {W_SQR, W_SUB,     0,  6, 88u, 46u, 0u, 32u, 16u,  14, 0u, 28u, 52u, 30u, 0u, 32u, 78u, 30u, 0u, 0u, 0u,  0u, 44u, 0u, 70u, 0},
   {W_SAW, W_SYNCSAW, 0, 11, 66u, 58u, 0u, 60u, 14u,  12, 10u, 44u, 58u, 46u, 8u, 44u, 80u, 44u, 0u, 0u, 0u,  0u, 26u, 0u, 56u, 0},
   RGB(255, 45, 149)},

  {"SCHRANZ", 138u, 1u, 70u, 1u, 0u, FOUR, B(4) | B(12), OFFBEAT,
   DR_KICKHARD, DR_CLAP, DR_HATO, 0u, 12u, 95u, 45u, 0u, 45u, OFFBEAT, 1u, 0u,
   {W_REZ, W_BUZZ,    0,  3, 84u, 60u, 0u, 58u, 40u,  30, 0u, 26u, 30u, 26u, 0u, 24u, 60u, 24u, 2u, 30u, 18u, 0u, 76u, 0u, 80u, 0},
   {W_SQR, W_SAW,     0,  2, 90u, 50u, 0u, 28u, 20u,  16, 0u, 24u, 44u, 24u, 0u, 26u, 70u, 24u, 0u, 0u, 0u,  0u, 70u, 0u, 74u, 0},
   {W_BUZZ, W_REZ,    0,  4, 64u, 56u, 0u, 54u, 22u,  18, 0u, 30u, 36u, 30u, 0u, 30u, 54u, 30u, 0u, 0u, 0u,  0u, 60u, 0u, 62u, 0},
   RGB(255, 212, 0)},

  {"REGGAE", 78u, 6u, 18u, 2u, 1u, B(8), B(8), OFFBEAT,
   DR_KICK8, DR_RIM, DR_HATC, 8u, 10u, 85u, 65u, 26u, 90u, OFFBEAT, 1u, 1u,
   {W_ORGAN, W_SQR,   0,  4, 76u, 42u, 0u, 50u, 14u,  12, 0u, 36u, 48u, 36u, 0u, 32u, 70u, 34u, 0u, 0u, 0u,  0u, 12u, 0u, 60u, 0},
   {W_SINE, W_TRI,    0,  0, 94u, 44u, 0u, 22u, 10u,   8, 0u, 38u, 62u, 42u, 2u, 50u, 88u, 48u, 0u, 0u, 0u,  8u, 14u, 0u, 64u, 0},
   {W_ORGAN, W_HOLLOW, 0, 5, 62u, 48u, 0u, 44u, 10u,  10, 0u, 40u, 40u, 38u, 0u, 26u, 60u, 28u, 0u, 0u, 0u,  0u, 8u, 0u, 52u, 0},
   RGB(0, 229, 140)},
};

/* aeolian, phrygian, major, lydian, major pentatonic, minor ninth, minor pentatonic.
 * A style's scale has to agree in quality with the chords it is written over, or the line sits a
 * semitone off the harmony all the way through: a major third over a minor chord, a flat seventh
 * under a major seventh. */
static const int8_t MB_SCALES[7][7] = {
    {0, 2, 3, 5, 7, 8, 10},
    {0, 1, 3, 5, 7, 8, 10},
    {0, 2, 4, 5, 7, 9, 11},
    {0, 2, 4, 6, 7, 9, 11},
    {0, 2, 4, 7, 9, 0, 0},
    {0, 2, 3, 5, 7, 10, 0},
    {0, 3, 5, 7, 10, 0, 0},
};
static const uint8_t MB_SCALE_N[7] = {7u, 7u, 7u, 7u, 5u, 6u, 5u};

static const char *const MB_KEYNAME[12] = {
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};
/* A chord is a root over the key and a quality. The voices play three notes: for a seventh the fifth is
 * dropped, as a player would, so the third and the seventh still name the chord. */
enum { Q_MIN, Q_MAJ, Q_MIN7, Q_MAJ7, Q_DOM7, Q_NUM };
static const int8_t MB_QUAL[Q_NUM][3] = {
    {0, 3, 7}, {0, 4, 7}, {0, 3, 10}, {0, 4, 11}, {0, 4, 10}
};
static const char *const MB_QUAL_SUF[Q_NUM] = {"M", "", "M7", "MAJ7", "7"};

typedef struct { uint8_t root, qual; } chord_t;

/* four bars a style, as offsets over the key */
/* four progressions a style, every one written for the genre. The seed picks which, so a
   GENERATE moves the harmony too and the dial walks back to it. Each is four bars. */
static const chord_t MB_PROG[8][4][4] = {
  { /* PHONK */
    {{0u, Q_MIN}, {8u, Q_MAJ}, {3u, Q_MAJ}, {10u, Q_MAJ}},       /* i VI III VII */
    {{0u, Q_MIN}, {10u, Q_MAJ}, {8u, Q_MAJ}, {10u, Q_MAJ}},      /* i VII VI VII */
    {{0u, Q_MIN}, {5u, Q_MIN}, {8u, Q_MAJ}, {7u, Q_MAJ}},        /* i iv VI V */
    {{0u, Q_MIN}, {3u, Q_MAJ}, {10u, Q_MAJ}, {8u, Q_MAJ}},       /* i III VII VI */
  },
  { /* HEAVY METAL, phrygian throughout */
    {{0u, Q_MIN}, {1u, Q_MAJ}, {0u, Q_MIN}, {10u, Q_MAJ}},       /* i bII i bVII */
    {{0u, Q_MIN}, {8u, Q_MAJ}, {10u, Q_MAJ}, {0u, Q_MIN}},       /* i bVI bVII i */
    {{0u, Q_MIN}, {0u, Q_MIN}, {1u, Q_MAJ}, {10u, Q_MAJ}},       /* i i bII bVII */
    {{0u, Q_MIN}, {10u, Q_MAJ}, {8u, Q_MAJ}, {1u, Q_MAJ}},       /* the phrygian descent */
  },
  { /* GOTH */
    {{0u, Q_MIN}, {8u, Q_MAJ}, {5u, Q_MIN}, {7u, Q_MAJ}},        /* i VI iv V */
    {{0u, Q_MIN}, {5u, Q_MIN}, {10u, Q_MAJ}, {3u, Q_MAJ}},       /* i iv VII III */
    {{0u, Q_MIN}, {8u, Q_MAJ}, {3u, Q_MAJ}, {10u, Q_MAJ}},       /* i VI III VII */
    {{0u, Q_MIN}, {7u, Q_MIN}, {8u, Q_MAJ}, {5u, Q_MIN}},        /* i v VI iv */
  },
  { /* VAPORWAVE */
    {{0u, Q_MAJ7}, {9u, Q_MIN7}, {2u, Q_MIN7}, {7u, Q_DOM7}},    /* Imaj7 vi7 ii7 V7 */
    {{0u, Q_MAJ7}, {5u, Q_MAJ7}, {4u, Q_MIN7}, {9u, Q_MIN7}},    /* Imaj7 IVmaj7 iii7 vi7 */
    {{2u, Q_MIN7}, {7u, Q_DOM7}, {0u, Q_MAJ7}, {9u, Q_MIN7}},    /* ii7 V7 Imaj7 vi7 */
    {{0u, Q_MAJ7}, {9u, Q_MIN7}, {5u, Q_MAJ7}, {7u, Q_DOM7}},    /* Imaj7 vi7 IVmaj7 V7 */
  },
  { /* DREAM POP */
    {{0u, Q_MAJ7}, {5u, Q_MAJ7}, {9u, Q_MIN7}, {7u, Q_MAJ}},     /* Imaj7 IVmaj7 vi7 V */
    {{9u, Q_MIN7}, {5u, Q_MAJ7}, {0u, Q_MAJ7}, {7u, Q_MAJ}},     /* vi7 IVmaj7 Imaj7 V */
    {{0u, Q_MAJ7}, {4u, Q_MIN7}, {5u, Q_MAJ7}, {5u, Q_MAJ7}},    /* Imaj7 iii7 IVmaj7 IVmaj7 */
    {{5u, Q_MAJ7}, {7u, Q_MAJ}, {9u, Q_MIN7}, {0u, Q_MAJ7}},     /* IVmaj7 V vi7 Imaj7 */
  },
  { /* HYPER POP */
    {{0u, Q_MIN}, {5u, Q_MAJ}, {7u, Q_MAJ}, {8u, Q_MAJ}},        /* i IV V VI */
    {{8u, Q_MAJ}, {10u, Q_MAJ}, {0u, Q_MIN}, {0u, Q_MIN}},       /* VI VII i i */
    {{0u, Q_MIN}, {8u, Q_MAJ}, {10u, Q_MAJ}, {7u, Q_MAJ}},       /* i VI VII V */
    {{5u, Q_MAJ}, {8u, Q_MAJ}, {0u, Q_MIN}, {10u, Q_MAJ}},       /* IV VI i VII */
  },
  { /* SCHRANZ: it is meant to sit still */
    {{0u, Q_MIN}, {0u, Q_MIN}, {0u, Q_MIN}, {1u, Q_MAJ}},        /* one chord, and a shove */
    {{0u, Q_MIN}, {0u, Q_MIN}, {0u, Q_MIN}, {10u, Q_MAJ}},       /* the shove goes the other way */
    {{0u, Q_MIN}, {0u, Q_MIN}, {8u, Q_MAJ}, {10u, Q_MAJ}},       /* a lift at the end */
    {{0u, Q_MIN}, {0u, Q_MIN}, {0u, Q_MIN}, {0u, Q_MIN}},        /* no shove at all */
  },
  { /* REGGAE. A major V would put a leading tone over a minor tonic: a classical cadence, and wrong
       here. Minor key reggae turns on v, bVII and bVI instead, which also keeps the flat seventh the
       melody is built from. */
    {{0u, Q_MIN}, {5u, Q_MIN}, {0u, Q_MIN}, {7u, Q_MIN}},        /* i iv i v */
    {{0u, Q_MIN}, {0u, Q_MIN}, {5u, Q_MIN}, {10u, Q_MAJ}},       /* i i iv VII */
    {{0u, Q_MIN}, {8u, Q_MAJ}, {5u, Q_MIN}, {10u, Q_MAJ}},       /* i VI iv VII */
    {{0u, Q_MIN}, {7u, Q_MIN}, {5u, Q_MIN}, {0u, Q_MIN}},        /* i v iv i */
  },
};
static uint8_t mb_prog;                  /* which of the four, taken from the seed */
static const char *const MB_PARTNAME[MB_PARTS] = {"MEL", "CHD", "BAS", "DRM"};

static uint16_t mb_seed = 0x2A57u;       /* the whole phrase comes from this one number */
static uint32_t mb_st = 1u;

static uint32_t mb_rand(void)
{
    mb_st ^= mb_st << 13;
    mb_st ^= mb_st >> 17;
    mb_st ^= mb_st << 5;
    return mb_st;
}

static void mb_reseed(uint32_t v)
{
    mb_st = 0x9E3779B9u ^ (v * 2654435761u);
    if (!mb_st)
        mb_st = 1u;
    (void)mb_rand();                     /* let it mix before anything is drawn from it */
    (void)mb_rand();
}

/* The line: the scale, a contour that wanders by step, and rests where it should breathe. Drawn from the
 * low half of the seed, so the melody can be re-rolled without touching the bed under it. */
/* The nearest note of the chord to where the contour wanted to go, so the line keeps its shape but lands
 * on something that belongs. */
static int32_t mb_snap(int32_t want, const chord_t *ch)
{
    int32_t best = want, bd = 99, o, k;
    for (o = -12; o <= 24; o += 12)
        for (k = 0; k < 3; k++) {
            int32_t c = (int32_t)ch->root + MB_QUAL[ch->qual][k] + o;
            int32_t d = c > want ? c - want : want - c;
            if (d < bd) {
                bd = d;
                best = c;
            }
        }
    return best;
}

/* The line is one bar that repeats over a four bar progression, so the chord under it changes while the
 * shape stays. Fitting is therefore done per bar, not once: the contour is kept in mb_mel_raw and the
 * notes that carry the harmony - the ones on the beat and anything held - are pulled onto the chord that
 * is actually sounding. Snapping them to a fixed bar's chord, as this once did, left the line on the
 * wrong harmony for three bars out of four. */
static void mb_mel_fit(void)
{
    const chord_t *ch = &MB_PROG[mb_style & 7u][mb_prog][mb_bar & 3u];
    uint32_t i;
    for (i = 0; i < MB_STEPS; i++) {
        if (mb_mel_raw[i] == REST) {
            mb_mel[i] = REST;
            continue;
        }
        mb_mel[i] = ((i & 3u) == 0u || mb_len[i] > 1u)
                        ? (int8_t)mb_snap((int32_t)mb_mel_raw[i], ch)
                        : mb_mel_raw[i];      /* between them the scale may pass */
    }
}

static void mb_melody(void)
{
    const style_t *st = &MB_STYLE[mb_style & 7u];
    const int8_t *sc = MB_SCALES[st->scale];
    uint32_t n = MB_SCALE_N[st->scale], i;
    int32_t deg = (int32_t)n;
    mb_reseed(0xBEEF0000u | (uint32_t)mb_seed | ((uint32_t)mb_phrase << 24));
    for (i = 0; i < MB_STEPS; i++) {
        uint32_t r = mb_rand();
        int32_t pitch;
        if ((r % 100u) >= st->density && i != 0u) {
            mb_mel_raw[i] = REST;
            mb_mel[i] = REST;
            mb_len[i] = 1u;
            continue;
        }
        deg += (int32_t)((r >> 7) % (st->step * 2u + 1u)) - (int32_t)st->step;
        deg = deg < 0 ? 0 : (deg > (int32_t)n * 2 ? (int32_t)n * 2 : deg);
        pitch = sc[deg % n] + 12 * (deg / (int32_t)n) + (int32_t)st->octave * 12;
        mb_len[i] = ((r >> 17) & 3u) == 0u ? 2u : 1u;
        if (i + mb_len[i] > MB_STEPS)
            mb_len[i] = 1u;
        mb_mel_raw[i] = (int8_t)pitch;
    }
    mb_mel_fit();
}

/* The bed: drums and bass, from the high half of the seed. The style's own hits always land; the rest is
 * what the style allows on top, so a Schranz kick stays four to the floor and a reggae bass walks. */
static void mb_bed(void)
{
    const style_t *st = &MB_STYLE[mb_style & 7u];
    uint32_t i;
    mb_prog = (uint8_t)((mb_seed >> 10) & 3u);   /* a few dial clicks apart, so near seeds share a harmony */
    mb_reseed(0xC0DE0000u | (uint32_t)(mb_seed >> 8));
    for (i = 0; i < MB_STEPS; i++) {
        uint32_t r = mb_rand();
        uint32_t kick = (st->kick >> i) & 1u;
        uint32_t snare = (st->snare >> i) & 1u;
        uint32_t hat = (st->hat >> i) & 1u;
        if (!kick && (r % 100u) < st->kick_add)
            kick = 1u;
        if (!snare && ((r >> 7) % 100u) < st->snare_add && (i & 1u))
            snare = 1u;                  /* ghosts fall off the beat */
        if (hat && ((r >> 14) % 100u) >= st->hat_den)
            hat = 0u;
        mb_drm_base[i] = (uint8_t)(kick | (snare << 1) | (hat << 2));
        mb_drm[i] = mb_drm_base[i];
        mb_chd[i] = (st->chord_mask >> i) & 1u;
        if (kick || ((r >> 21) % 100u) < st->bass_den) {
            const chord_t *ch = &MB_PROG[mb_style & 7u][mb_prog][(i / 4u) & 3u];
            int32_t root = (int32_t)ch->root;
            if (!kick && ((r >> 27) & 1u))
                root += MB_QUAL[ch->qual][1u + ((r >> 28) & 1u)];   /* its third or its seventh */
            mb_bas[i] = (int8_t)(root % 24);
        } else {
            mb_bas[i] = REST;
        }
    }
}

/* new music: a fresh bed and a fresh line. The sound and the tempo are left as the
   player has them, so an edited patch and a dialled tempo survive a generate. */
static void mb_generate(void)
{
    mb_bed();
    mb_melody();
}

/* the style's own sound and tempo, then its music. This is what a style change does,
   and so it is also the way back to a style's sound after editing a patch. */
static void mb_style_load(void)
{
    const style_t *st = &MB_STYLE[mb_style & 7u];
    uint32_t i;
    set.tempo = st->tempo;
    set.wc_lead = st->lead;
    set.wc_bass = st->bass;
    set.preset = set.bass_preset = 0xFFu;    /* these patches are the style's, not a preset's */
    lead_patch_apply();
    voice_apply(&bv, &set.wc_bass);
    for (i = 0; i < NCHORD; i++)
        voice_apply(&cvs[i], &st->chord);
    mb_generate();
}


/* a block with a dark edge under it and a lit top, so it reads as lit rather than flat */
/* the four parts go out on channels of their own, so a DAW gets them on separate tracks:
   lead 1, bass 2, chords 3, drums 10 (where a GM drum map lives) */
#define MCH_LEAD 0u
#define MCH_BASS 1u
#define MCH_CHORD 2u
#define MCH_DRUM 9u
static const uint8_t DR_GM[DR_NUM] = {      /* each kit piece at its General MIDI note */
    36u, 36u, 36u,                          /* KICK8, KICK9, KICKHARD */
    38u,                                    /* SNARE9 */
    39u, 39u,                               /* CLAP, SNAP */
    42u, 46u,                               /* HATC, HATO */
    37u,                                    /* RIM */
    53u, 41u, 49u                           /* ZAP, IMPACT, CRASH */
};
static int16_t bas_note = -1, drm_pend[3] = {-1, -1, -1};

static void midi_on(uint32_t ch, int32_t note, uint32_t vel)
{
    plat_midi_send(0x09u | (0x90u | ch) << 8 | (uint32_t)note << 16 | vel << 24, TO_USB | TO_BLE);
}
static void midi_off(uint32_t ch, int32_t note)
{
    plat_midi_send(0x08u | (0x80u | ch) << 8 | (uint32_t)note << 16, TO_USB | TO_BLE);
}
/* the platform's rule for a sequencer: never fill the queue with note-ons and leave an off unsent */
static int midi_room(void) { return plat_midi_out_room(TO_USB | TO_BLE) >= 20u; }

static void step_fire(void)
{
    const style_t *st = &MB_STYLE[mb_style & 7u];
    uint32_t s = tr_step, i;
    int32_t root;

    mb_step = (uint8_t)s;
    if (s == 0u) {                               /* a four bar phrase: A A B A, with a fill out of it */
        uint8_t nph;
        mb_bar = (uint8_t)((mb_bar + 1u) & 3u);
        nph = mb_hold ? (uint8_t)(mb_hold - 1u)      /* held: it stays where you put it */
                      : (mb_bar == 0u ? 1u : 0u);   /* else the fourth bar is the one that differs */
        if (nph != mb_phrase) {
            mb_phrase = nph;
            mb_melody();                         /* a new line, already fitted to this bar */
        } else {
            mb_mel_fit();                        /* the same line, over this bar's chord */
        }
        for (i = 0; i < MB_STEPS; i++)
            mb_drm[i] = (uint8_t)(mb_drm_base[i]
                                  | ((mb_bar == 0u && i >= 12u && (i & 1u)) ? 2u : 0u));
    }

    for (i = 0; i < 3u; i++)                     /* last step's drum notes end here */
        if (drm_pend[i] >= 0) {
            midi_off(MCH_DRUM, drm_pend[i]);
            drm_pend[i] = -1;
        }
    if (mb_drm[s] & 1u) {
        drum_hit(st->kick_id, 1.0f);
        if (midi_room())
            midi_on(MCH_DRUM, drm_pend[0] = (int16_t)DR_GM[st->kick_id], 118u);
    }
    if (mb_drm[s] & 2u) {
        drum_hit(st->snare_id, 0.86f);
        if (midi_room())
            midi_on(MCH_DRUM, drm_pend[1] = (int16_t)DR_GM[st->snare_id], 102u);
    }
    if (mb_drm[s] & 4u) {
        drum_hit(st->hat_id, 0.42f);
        if (midi_room())
            midi_on(MCH_DRUM, drm_pend[2] = (int16_t)DR_GM[st->hat_id], 64u);
    }

    if (mb_bas[s] != REST) {
        int32_t bn = clamp(36 + (int32_t)mb_key + mb_bas[s], 12, 72);
        if (bas_note >= 0)
            midi_off(MCH_BASS, bas_note);
        voice_note_on(&bv, &set.wc_bass, bn, 112u);
        if (midi_room())
            midi_on(MCH_BASS, bn, 112u), bas_note = (int16_t)bn;
        else
            bas_note = -1;
        bass_gate = (int32_t)(bass_step_len * 0.9f);
    }

    if (mb_chd[s]) {                             /* the chord held across the bar */
        const chord_t *ch = &MB_PROG[mb_style & 7u][mb_prog][mb_bar & 3u];
        const int8_t *iv = MB_QUAL[ch->qual];
        root = 48 + (int32_t)mb_key + (int32_t)ch->root;
        for (i = 0; i < NCHORD; i++) {
            if (cvs_note[i] >= 0) {
                adsr_gate(&cvs[i].amp, 0);
                adsr_gate(&cvs[i].flt, 0);
                if (cvs_sent[i]) midi_off(MCH_CHORD, cvs_note[i]);
            }
            cvs_note[i] = (int16_t)clamp(root + iv[i], 24, 96);
            voice_note_on(&cvs[i], &st->chord, cvs_note[i], 88u);
            if (midi_room())
                midi_on(MCH_CHORD, cvs_note[i], 88u), cvs_sent[i] = 1u;
            else
                cvs_sent[i] = 0u;            /* no on went out, so no off is owed */
        }
        chord_gate = (int32_t)(bass_step_len * (float)st->chord_len);
    }

    if (!set.mel_off && mb_mel[s] != REST) {     /* the line, unless the player has taken it */
        int32_t n = clamp(48 + (int32_t)mb_key + mb_mel[s], 24, 108);
        if (mel_note >= 0) {
            lead_voice_off(mel_note);
            plat_midi_send(0x08u | 0x80u << 8 | (uint32_t)mel_note << 16, TO_USB | TO_BLE);
        }
        lead_voice_on(n, 104u);
        plat_midi_send(0x09u | 0x90u << 8 | (uint32_t)n << 16 | 104u << 24, TO_USB | TO_BLE);
        mel_note = n;
        mel_gate = (int32_t)(bass_step_len * (float)mb_len[s] * (float)st->note_len * 0.01f);
    }
}

static void transport_advance(void)
{
    tr_step = (tr_step + 1u) & 15u;
    step_fire();
}

#define LEV_N 32u
static volatile uint32_t lev_w, lev_r;
static volatile uint32_t lev[LEV_N];     /* note | vel << 8 | on << 16 */

static void lead_patch_apply(void)
{
    uint32_t k;
    for (k = 0; k < NLEAD; k++)
        voice_apply(&lvs[k], &set.wc_lead);
}

static void lead_push(int32_t note, uint32_t vel, uint32_t on)
{
    uint32_t w = lev_w;
    if ((uint32_t)(w - lev_r) >= LEV_N)   /* full: the render thread is behind, drop the event */
        return;
    lev[w & (LEV_N - 1u)] = (uint32_t)note | vel << 8 | on << 16;
    lev_w = w + 1u;
}
static void lead_on(int32_t note, uint32_t vel)
{
    lead_vel = (float)vel / 127.0f;
    lead_note = note;
    lead_push(note, vel, 1u);
}
static void lead_off(int32_t note)
{
    if (lead_note == note)
        lead_note = -1;
    lead_push(note, 0u, 0u);
}


/* -------------------------------------------------------------------- FX --- */
/* A tempo-synced delay and a small Schroeder reverb on a send bus. The delay line is 16-bit to halve its pool
 * cost; the reverb stays float because its buffers are short. The bass is always dry: reverb on it only muddies. */
#define DLY_LEN 44100u
static int16_t dly_buf[DLY_LEN] PLAT_POOL;
static uint32_t dly_w, dly_n = 11025u;
static float rv_c[4][1620] PLAT_POOL;
static float rv_a[2][560] PLAT_POOL;
static uint32_t rv_ci[4], rv_ai[2];
static float rv_lp[4];
static const uint16_t RV_CN[4] = {1557u, 1617u, 1491u, 1422u};
static const uint16_t RV_AN[2] = {556u, 441u};
static const float DLY_BEATS[6] = {0.25f, 0.3333f, 0.5f, 0.6667f, 1.0f, 1.5f};
static const char *const DLY_NAME[6] = {"1/16", "1/8T", "1/8", "1/4T", "1/4", "1/4.."};

static float fx_delay(float in, float fb)
{
    uint32_t r = dly_w + DLY_LEN - dly_n;   /* no %: one subtract, the sum cannot reach twice the length */
    if (r >= DLY_LEN)
        r -= DLY_LEN;
    float out = (float)dly_buf[r] * (1.0f / 32768.0f);
    float v = in + out * fb;
    if (v > 0.999f)
        v = 0.999f;
    else if (v < -0.999f)
        v = -0.999f;
    dly_buf[dly_w] = (int16_t)(v * 32767.0f);
    if (++dly_w >= DLY_LEN)
        dly_w = 0u;
    return out;
}

static float fx_reverb(float in, float room, float damp)
{
    float acc = 0.0f, o;
    uint32_t k;
    for (k = 0; k < 4u; k++) {
        o = rv_c[k][rv_ci[k]];
        acc += o;
        rv_lp[k] = fm_flush(o * (1.0f - damp) + rv_lp[k] * damp);
        rv_c[k][rv_ci[k]] = fm_flush(in + rv_lp[k] * room);
        if (++rv_ci[k] >= RV_CN[k])
            rv_ci[k] = 0u;
    }
    acc *= 0.25f;
    for (k = 0; k < 2u; k++) {
        o = rv_a[k][rv_ai[k]];
        rv_a[k][rv_ai[k]] = fm_flush(acc + o * 0.5f);
        acc = o - acc;
        if (++rv_ai[k] >= RV_AN[k])
            rv_ai[k] = 0u;
    }
    return fm_flush(acc);
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t i, k, pkt;
    int port;
    float step_len = SR * 15.0f / (float)(set.tempo ? set.tempo : 120u);
    float gain = (float)master_q12 / 4096.0f * 7600000.0f;
    float dl = (float)set.drum_lvl / 16.0f, bl = (float)set.bass_lvl / 16.0f, ll = (float)set.lead_lvl / 16.0f;
    float cl = (float)set.chord_lvl / 16.0f;
    float s_ld = (float)set.fx_ld / 100.0f, s_lr = (float)set.fx_lr / 100.0f, s_dr = (float)set.fx_dr / 100.0f;
    float fb = (float)set.fx_fb / 100.0f, room = 0.70f + (float)set.fx_size * 0.0028f;
    float damp = (float)set.fx_damp / 100.0f * 0.6f;
    uint32_t dn = (uint32_t)(60.0f / (float)(set.tempo ? set.tempo : 120u) * DLY_BEATS[set.fx_div] * SR);
    dly_n = dn < 64u ? 64u : (dn >= DLY_LEN ? DLY_LEN - 1u : dn);
    bass_step_len = step_len;
#ifdef APP_USB_CAPTURE
    stem_on = (uint8_t)plat_usb_audio_rec();
#endif

    if (lead_cap < NLEAD && plat_cpu_pct() < 70u && ++lead_room > 120u) {
        lead_room = 0u;                  /* quiet for a good while: take a voice back */
        lead_cap++;
    }
    while (lev_r != lev_w) {
        uint32_t e = lev[lev_r & (LEV_N - 1u)];
        lev_r++;
        if (e & 1u << 16)
            lead_voice_on((int32_t)(e & 0x7Fu), (e >> 8) & 0x7Fu);
        else
            lead_voice_off((int32_t)(e & 0x7Fu));
    }

    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = pkt >> 24;
        if ((st & 0xF0u) == 0x90u && d2) {          /* the render thread owns the voices: no ring needed here */
            lead_note = (int32_t)d1;
            lead_vel = (float)d2 / 127.0f;
            lead_voice_on((int32_t)d1, d2);
        } else if ((st & 0xF0u) == 0x80u || (st & 0xF0u) == 0x90u) {
            if (lead_note == (int32_t)d1)
                lead_note = -1;
            lead_voice_off((int32_t)d1);
        }
    }
    {   /* a chord sums equal-power, so one note keeps its level and six do not clip the master */
        uint32_t live = 0u;
        for (k = 0; k < NLEAD; k++)
            live += lvs[k].amp.stage ? 1u : 0u;
        lead_scale_tgt = LEAD_SCALE[live];
    }

    for (i = 0; i < n; i++) {
        float mix, dmix = 0.0f, bmix, lmix;
        if (tr_play) {
            float sw = (float)MB_STYLE[mb_style & 7u].swing * 0.006f;
            float sl = step_len * ((tr_step & 1u) ? (1.0f - sw) : (1.0f + sw));
            step_acc += 1.0f;
            if (step_acc >= sl) {
                step_acc -= sl;
                transport_advance();
            }
        }
        for (k = 0; k < NDVOICE; k++)
            if (dv[k].busy)
                dmix += drum_run(&dv[k]) * dl;
        if (mel_gate > 0 && --mel_gate == 0 && mel_note >= 0) {
            lead_voice_off(mel_note);
            plat_midi_send(0x08u | 0x80u << 8 | (uint32_t)mel_note << 16, TO_USB | TO_BLE);
            mel_note = -1;
        }
        if (chord_gate > 0 && --chord_gate == 0)
            for (k = 0; k < NCHORD; k++)
                if (cvs_note[k] >= 0) {
                    adsr_gate(&cvs[k].amp, 0);
                    adsr_gate(&cvs[k].flt, 0);
                    if (cvs_sent[k]) midi_off(MCH_CHORD, cvs_note[k]);
                    cvs_note[k] = -1;
                }
        if (bass_gate > 0 && --bass_gate == 0) {
            adsr_gate(&bv.amp, 0), adsr_gate(&bv.flt, 0);
            if (bas_note >= 0) {
                midi_off(MCH_BASS, bas_note);
                bas_note = -1;
            }
        }
        bmix = crush_run(&cr_bass, voice_run(&bv), set.wc_bass.crush) * bl;
#ifdef APP_USB_CAPTURE
        {
            float bsx = bmix, cmx = 0.0f;    /* the same adds in the same order: the master is untouched */
            for (k = 0; k < NCHORD; k++) {
                float c = voice_run(&cvs[k]) * cl * 0.75f;
                bmix += c;
                cmx += c;
            }
            if (stem_on) {
                stem[4u * i + 1u] = stem_put(bsx);
                stem[4u * i + 2u] = stem_put(cmx);
            }
        }
#else
        for (k = 0; k < NCHORD; k++)
            bmix += voice_run(&cvs[k]) * cl * 0.75f;
#endif
        lmix = 0.0f;
        for (k = 0; k < NLEAD; k++)
            lmix += voice_run(&lvs[k]);
        lead_scale += (lead_scale_tgt - lead_scale) * 0.0015f;
        lmix = crush_run(&cr_lead, lmix, set.wc_lead.crush) * (ll * lead_scale);
#ifdef APP_USB_CAPTURE
        if (stem_on) {                       /* dry: taken before the delay and the reverb below */
            stem[4u * i] = stem_put(dmix);
            stem[4u * i + 3u] = stem_put(lmix);
        }
#endif
        mix = dmix + bmix + lmix
            + fx_delay(lmix * s_ld, fb) * 0.9f
            + fx_reverb(lmix * s_lr + dmix * s_dr, room, damp) * 0.75f;
        gain_now += (gain - gain_now) * 0.004f;
        mix *= gain_now;
        if (mix > LIM_T)                   /* a soft knee in the top 1.5 dB: it bends to the */
            mix = LIM_C - LIM_R * fm_expf((LIM_T - mix) * (1.0f / LIM_R));   /* ceiling and never past it */
        else if (mix < -LIM_T)
            mix = LIM_R * fm_expf((LIM_T + mix) * (1.0f / LIM_R)) - LIM_C;
        lr[2 * i] = (int32_t)mix;
        lr[2 * i + 1] = (int32_t)mix;
    }
}

#ifdef APP_USB_CAPTURE
const int32_t *app_usb_capture(const int32_t *lr, uint32_t n)
{
    (void)lr, (void)n;
    return stem_on ? stem : 0;           /* 0: silence, the render did not fill them */
}
#endif

/* every note this firmware still owes the computer an off for */
static void midi_all_off(void)
{
    uint32_t k;
    if (mel_note >= 0)
        midi_off(MCH_LEAD, mel_note), mel_note = -1;
    if (bas_note >= 0)
        midi_off(MCH_BASS, bas_note), bas_note = -1;
    for (k = 0; k < NCHORD; k++)
        if (cvs_note[k] >= 0) {
            if (cvs_sent[k]) if (cvs_sent[k]) midi_off(MCH_CHORD, cvs_note[k]);
            cvs_note[k] = -1;
        }
    for (k = 0; k < 3u; k++)
        if (drm_pend[k] >= 0)
            midi_off(MCH_DRUM, drm_pend[k]), drm_pend[k] = -1;
}

void app_panic(void)
{
    uint32_t k;
    tr_play = 0;
    lead_note = -1;
    for (k = 0; k < NLEAD; k++) {
        lvs_note[k] = -1;
        adsr_gate(&lvs[k].amp, 0);
        adsr_gate(&lvs[k].flt, 0);
    }
    lev_r = lev_w;
    adsr_gate(&bv.amp, 0);
    adsr_gate(&bv.flt, 0);
    bass_gate = 0;
    for (k = 0; k < NCHORD; k++) {           /* the chords kept sounding through a panic */
        adsr_gate(&cvs[k].amp, 0);
        adsr_gate(&cvs[k].flt, 0);
    }
    chord_gate = 0;
    for (k = 0; k < NDVOICE; k++)
        dv[k].busy = 0;
    midi_all_off();                          /* and every note was left hanging at the computer */
}

/* ----------------------------------------------------------- boot screen --- */
/* Letter-spaced capitals, a red ghost behind them and a slipped band through the middle, over a decaying
 * wave. Drawn once at boot, before anything else of the app is up, so it touches no state. */

void app_splash(void)
{
    /* candy stripes, a stacked sticker wordmark and sparkles: loud, bright, nothing like the dark boxes */
    static const uint16_t BOW[6] = {
        RGB(255, 45, 149), RGB(255, 140, 60), RGB(255, 228, 0),
        RGB(120, 255, 120), RGB(0, 229, 255), RGB(176, 92, 255)
    };
    static const uint8_t STAR[9][3] = {           /* x, y, radius */
        {18u, 128u, 5u}, {212u, 118u, 6u}, {36u, 196u, 4u}, {196u, 206u, 5u},
        {120u, 182u, 3u}, {66u, 150u, 3u}, {168u, 160u, 4u}, {96u, 214u, 3u}, {228u, 170u, 3u}
    };
    const char *top = "MUSIC", *bot = "BANK";
    int32_t i, x, y;

    cv_begin(240, 120, C_BLACK);                  /* the upper half: pink into violet */
    for (i = 0; i < 120; i++)
        cv_rect(0, i, 240, 1, RGB(255 - i / 2, 45 + i / 3, 149 + i / 2));
    for (i = 0; i < 6; i++)                       /* the stripe along the top */
        cv_rect(i * 40, 0, 40, 9, BOW[i]);
    x = (240 - text_w(&FONT_L, top)) / 2;
    cv_text(x + 4, 34 + 4, &FONT_L, top, RGB(120, 20, 90));      /* the sticker's shadow */
    cv_text(x, 34, &FONT_L, top, RGB(255, 255, 255));
    x = (240 - text_w(&FONT_L, bot)) / 2;
    cv_text(x + 4, 74 + 4, &FONT_L, bot, RGB(20, 90, 120));
    cv_text(x, 74, &FONT_L, bot, RGB(255, 236, 0));
    cv_blit(0, 0);

    cv_begin(240, 120, C_BLACK);                  /* the lower half: violet into cyan */
    for (i = 0; i < 120; i++)
        cv_rect(0, i, 240, 1, RGB(195 - i, 105 + i, 209 + i / 3));
    x = text_w(&FONT_B, "FM-1") + 26;             /* the chip, cut on the slant */
    for (i = 0; i < 24; i++)
        cv_rect((240 - x) / 2 + (12 - i) / 3, 8 + i, x, 1, RGB(16, 10, 36));
    cv_text((240 - text_w(&FONT_B, "FM-1")) / 2, 13, &FONT_B, "FM-1", RGB(255, 236, 0));
    for (i = 0; i < 9; i++) {                     /* sparkles */
        int32_t r = (int32_t)STAR[i][2];
        x = (int32_t)STAR[i][0];
        y = (int32_t)STAR[i][1] - 120;
        if (y - r < 0 || y + r > 119)
            continue;
        cv_rect(x - r, y, r * 2 + 1, 1, RGB(255, 255, 255));
        cv_rect(x, y - r, 1, r * 2 + 1, RGB(255, 255, 255));
        cv_rect(x - 1, y - 1, 3, 3, RGB(255, 255, 255));
    }
    for (i = 0; i < 6; i++)
        cv_rect(i * 40, 111, 40, 9, BOW[5 - i]);
    cv_blit(0, 120);
}

/* --------------------------------------------------------------- settings --- */
static void settings_defaults(void)
{
    set.magic = SET_MAGIC;
    set.tempo = MB_STYLE[0].tempo;
    set.drum_lvl = 12u;
    set.bass_lvl = 12u;
    set.lead_lvl = 10u;
    set.preset = 0u;                     /* BODY LEAD */
    set.bass_preset = 8u;                /* SUB GROWL */
    set.wc_lead = PRESET[set.preset].p;
    set.wc_bass = PRESET[set.bass_preset].p;
    set.fx_ld = 0u;                      /* the delay waits to be asked for; the reverb is always a little on */
    set.fx_lr = 30u;
    set.fx_dr = 10u;
    set.fx_div = 2u;
    set.fx_fb = 35u;
    set.fx_size = 70u;
    set.fx_damp = 40u;
    set.octave = 0;
    set.ble_off = 0u;
    set.chord_lvl = 9u;
    set.mel_off = 0u;
    set.seed = 0x2A57u;
    set.style = 0u;
    set.keyc = 9u;      /* A */
    {
        uint32_t i;
        for (i = 0; i < MB_KEEP; i++) {
            set.keep[i] = 0u;
            set.keep_style[i] = 0u;
            set.keep_key[i] = 0u;
        }
    }
    set.nkeep = 0u;
}

static uint8_t set_ready;                /* the live settings are in hand; do not reload over them */

static void settings_load(void)
{
    set_ready = 1u;
    if (plat_store_load(OBJ_SETTINGS, &set, sizeof set) != (int)sizeof set || set.magic != SET_MAGIC)
        settings_defaults();
}

int klpebm_ble_off(void)
{
    if (!set_ready)                      /* asked before app_init: read them; after, use what is live */
        settings_load();
    return set.ble_off ? 1 : 0;
}

/* The render ran over 90 % of its block. Drop a voice at once and let the oldest note go: a note fewer is
 * better than a block that misses its deadline. */
void app_overload(void)
{
    uint32_t k, pick = 0u, oldest = 0xFFFFFFFFu;
    if (lead_cap > 3u)
        lead_cap--;
    lead_room = 0u;
    for (k = 0; k < NLEAD; k++)          /* a tail already fading: stopping it frees a whole voice now */
        if (lvs[k].amp.stage == 4u && lvs_age[k] < oldest) {
            oldest = lvs_age[k];
            pick = k;
        }
    if (oldest != 0xFFFFFFFFu) {
        lvs_note[pick] = -1;
        lvs[pick].amp.stage = 0u;        /* a fade cut short: next to nothing to hear */
        lvs[pick].flt.stage = 0u;
        return;
    }
    for (k = 0; k < NLEAD; k++)          /* nothing fading, so the oldest held note has to go */
        if (lvs[k].amp.stage && lvs_age[k] < oldest) {
            oldest = lvs_age[k];
            pick = k;
        }
    if (oldest != 0xFFFFFFFFu) {
        lvs_note[pick] = -1;
        adsr_gate(&lvs[pick].amp, 0);
        adsr_gate(&lvs[pick].flt, 0);
    }
}

void app_init(void)
{
    uint32_t k;
    K_HAT = fm_expf(-6.2831853f * 7000.0f * DT);
    K_CYM = fm_expf(-6.2831853f * 5200.0f * DT);
    K_IMP = fm_expf(-6.2831853f * 900.0f * DT);
    wavetables_build();
    settings_load();
    lead_patch_apply();
    voice_apply(&bv, &set.wc_bass);
    for (k = 0; k < NLEAD; k++)
        lvs_note[k] = -1;
    mb_seed = set.seed;                  /* the phrase you left it on */
    mb_style = set.style & 7u;
    mb_key = set.keyc % 12u;
    {
        uint8_t keep = set.tempo;        /* the style's sound, at the tempo that was saved */
        mb_style_load();
        set.tempo = keep;
    }
}

/* --------------------------------------------------------------------- UI --- */
static struct {
    char msg[2][24];
    uint32_t msg_until;
    uint32_t keys, btn;
    int32_t held[NKEYS];
    uint8_t redraw;
    uint32_t last_step;
} ui;

static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}

static void int_text(int32_t v, char *b)
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
}

void app_say(const char *a, const char *b)
{
    uint32_t i;
    char t[48];
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
    ui.redraw = 1;
    if (ann_on()) {
        t[0] = 0;
        text_cat(t, ui.msg[0]);
        if (ui.msg[1][0]) {
            text_cat(t, " ");
            text_cat(t, ui.msg[1]);
        }
        ann_say(t, 0, ANN_NOW);
    }
}

static void speak(void)
{
    char t[96], n[12];
    if (ann_on() && ann_where()) {
        t[0] = 0;
        text_cat(t, APP_NAME ". STYLE ");
        text_cat(t, MB_STYLE[mb_style & 7u].name);
        text_cat(t, tr_play ? ". PLAYING. TEMPO " : ". STOPPED. TEMPO ");
        int_text((int32_t)set.tempo, n);
        text_cat(t, n);
        text_cat(t, ". KEY ");
        text_cat(t, MB_KEYNAME[mb_key % 12u]);
        ann_say(t, 0, ANN_NOW);
    }
    ann_tick(plat_ms());
}

static void transport_start(void)
{
    tr_step = 15u;
    step_acc = 0.0f;
    tr_play = 1;
    app_say("PLAY", MB_STYLE[mb_style & 7u].name);
}

static void transport_stop(void)
{
    uint32_t k;
    tr_play = 0;
    for (k = 0; k < NDVOICE; k++)
        dv[k].busy = 0;
    adsr_gate(&bv.amp, 0);
    adsr_gate(&bv.flt, 0);
    bass_gate = 0;
    if (bas_note >= 0)
        midi_off(MCH_BASS, bas_note), bas_note = -1;
    for (k = 0; k < NCHORD; k++)
        if (cvs_note[k] >= 0) {
            adsr_gate(&cvs[k].amp, 0);
            adsr_gate(&cvs[k].flt, 0);
            if (cvs_sent[k]) midi_off(MCH_CHORD, cvs_note[k]);
            cvs_note[k] = -1;
        }
    for (k = 0; k < 3u; k++)
        if (drm_pend[k] >= 0)
            midi_off(MCH_DRUM, drm_pend[k]), drm_pend[k] = -1;
    chord_gate = 0;
    app_say("STOP", "");
}

static void octave_step(int32_t d)
{
    int32_t o = clamp(set.octave + d, -2, 2);
    char t[4];
    if (o == set.octave)
        return;
    lead_note = -1;
    set.octave = (int8_t)o;
    set_dirty = 1;
    t[0] = set.octave < 0 ? '-' : '+';
    t[1] = (char)('0' + (set.octave < 0 ? -set.octave : set.octave));
    t[2] = 0;
    app_say("OCTAVE", t);
}

static void level_step(uint8_t *lvl, int32_t d, const char *name)
{
    int32_t v = clamp((int32_t)*lvl + d, 0, 16);
    char t[12];
    if (v == (int32_t)*lvl)
        return;
    *lvl = (uint8_t)v;
    set_dirty = 1;
    int_text(v, t);
    app_say(name, t);
}

/* ------------------------------------------------------------- shortlist --- */
/* REC keeps the arrangement you are on, so a good one can be found again. Held, it turns PRESET from a
   free walk of the seed into a walk of the kept ones. A seed alone is not enough to bring an arrangement
   back: the same number under another style or key is a different piece, so a slot keeps all three. */
static uint8_t keep_pos;                 /* where in the shortlist the last recall left us */
static uint8_t rec_used;                 /* REC was held and used as a shift, so its release keeps nothing */

/* the slot holding exactly what is playing, or -1 */
static int32_t keep_find(void)
{
    uint32_t i;
    for (i = 0; i < set.nkeep; i++)
        if (set.keep[i] == mb_seed && set.keep_style[i] == mb_style && set.keep_key[i] == mb_key)
            return (int32_t)i;
    return -1;
}

static void keep_say(const char *what, uint32_t n)
{
    char t[12], c[12];
    int_text((int32_t)n, t);
    c[0] = 0;
    text_cat(c, t);
    text_cat(c, " OF ");
    int_text((int32_t)set.nkeep, t);
    text_cat(c, t);
    app_say(what, c);
}

/* a tap on REC: keep this arrangement, or drop it if it is already kept */
static void keep_toggle(void)
{
    int32_t at = keep_find();
    uint32_t i;
    if (at >= 0) {                                   /* already kept: drop it, close the gap */
        for (i = (uint32_t)at; i + 1u < set.nkeep; i++) {
            set.keep[i] = set.keep[i + 1u];
            set.keep_style[i] = set.keep_style[i + 1u];
            set.keep_key[i] = set.keep_key[i + 1u];
        }
        set.nkeep--;
        if (keep_pos >= set.nkeep)
            keep_pos = 0u;
        set_dirty = 1;
        keep_say("DROPPED", (uint32_t)at + 1u);
        return;
    }
    if (set.nkeep >= MB_KEEP) {
        app_say("SHORTLIST", "FULL");
        return;
    }
    set.keep[set.nkeep] = mb_seed;
    set.keep_style[set.nkeep] = mb_style;
    set.keep_key[set.nkeep] = mb_key;
    keep_pos = set.nkeep;
    set.nkeep++;
    set_dirty = 1;
    keep_say("KEPT", (uint32_t)keep_pos + 1u);
}

/* REC held, PRESET turned: step through the kept ones and play the one we land on */
static void keep_walk(int32_t e)
{
    if (set.nkeep == 0u) {
        app_say("SHORTLIST", "EMPTY");
        return;
    }
    {
        int32_t at = keep_find();
        int32_t n = (int32_t)set.nkeep;
        if (at >= 0)
            keep_pos = (uint8_t)at;                  /* walk on from whatever is playing */
        keep_pos = (uint8_t)((((int32_t)keep_pos + e) % n + n) % n);
    }
    mb_key = set.keep_key[keep_pos] % 12u;
    set.keyc = mb_key;
    mb_seed = set.keep[keep_pos];
    set.seed = mb_seed;
    if (mb_style != (set.keep_style[keep_pos] & 7u)) {
        mb_style = set.keep_style[keep_pos] & 7u;    /* the style's own voices, as changing style always does */
        set.style = mb_style;
        {
            uint8_t t = set.tempo;                   /* but the tempo on the dial is the player's, not the style's */
            mb_style_load();
            set.tempo = t;
        }
    } else {
        mb_generate();
    }
    set_dirty = 1;
    keep_say("RECALL", (uint32_t)keep_pos + 1u);
}

/* ---------------------------------------------------------- patch editor --- */
#define PO(f) ((uint8_t)offsetof(patch_t, f))
enum { PK_U100, PK_WAVE, PK_FTYPE, PK_LFOD, PK_FENV, PK_FINE };
typedef struct { const char *name; uint8_t kind, off; } pparam_t;

#define NEPAGE 7
static const char *const EPAGE[NEPAGE] = {"TONE", "MIX", "FILTER", "FILT ENV", "AMP ENV", "MOD", "TOUCH"};
static const pparam_t EPARAM[NEPAGE][4] = {
    {{"WAVE A", PK_WAVE, PO(wa)}, {"WAVE B", PK_WAVE, PO(wb)},
     {"CRUSH", PK_U100, PO(crush)}, {0, 0, 0}},
    {{"LEVEL A", PK_U100, PO(lvl_a)}, {"LEVEL B", PK_U100, PO(lvl_b)},
     {"DRIVE", PK_U100, PO(drive)}, {"NOISE", PK_U100, PO(noise)}},
    {{"TYPE", PK_FTYPE, PO(ftype)}, {"CUTOFF", PK_U100, PO(cutoff)},
     {"RESO", PK_U100, PO(reso)}, {"ENV AMT", PK_FENV, PO(fenv)}},
    {{"ATTACK", PK_U100, PO(fa)}, {"DECAY", PK_U100, PO(fd)},
     {"SUSTAIN", PK_U100, PO(fs)}, {"RELEASE", PK_U100, PO(fr)}},
    {{"ATTACK", PK_U100, PO(aa)}, {"DECAY", PK_U100, PO(ad)},
     {"SUSTAIN", PK_U100, PO(asus)}, {"RELEASE", PK_U100, PO(ar)}},
    {{"LFO DEST", PK_LFOD, PO(lfo_dest)}, {"LFO RATE", PK_U100, PO(lfo_rate)},
     {"LFO DEPTH", PK_U100, PO(lfo_depth)}, {"GLIDE", PK_U100, PO(glide)}},
    {{"VEL AMP", PK_U100, PO(vel_amp)}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}},
};
static const char *const FTYPE_NAME[3] = {"LOWPASS", "BANDPASS", "HIGHPASS"};
static const char *const LFOD_NAME[4] = {"OFF", "PITCH", "FILTER", "AMP"};

static uint8_t ed_on, ed_page, ed_target;    /* target: 0 lead, 1 bass */

static patch_t *ed_patch(void) { return ed_target ? &set.wc_bass : &set.wc_lead; }

static int32_t pp_get(const patch_t *p, const pparam_t *d)
{
    const uint8_t *b = (const uint8_t *)p + d->off;
    if (d->kind == PK_FENV || d->kind == PK_FINE)
        return (int32_t)*(const int8_t *)b;
    return (int32_t)*b;
}

static void pp_set(patch_t *p, const pparam_t *d, int32_t v)
{
    uint8_t *b = (uint8_t *)p + d->off;
    switch (d->kind) {
    case PK_WAVE:  *b = (uint8_t)(((v % NWAVE) + NWAVE) % NWAVE); break;
    case PK_FTYPE: *b = (uint8_t)(((v % 3) + 3) % 3); break;
    case PK_LFOD:  *b = (uint8_t)(((v % 4) + 4) % 4); break;
    case PK_FENV:  *(int8_t *)b = (int8_t)clamp(v, -100, 100); break;
    case PK_FINE:  *(int8_t *)b = (int8_t)clamp(v, -50, 50); break;
    default:       *b = (uint8_t)clamp(v, 0, 100); break;
    }
}

static void pp_text(const patch_t *p, const pparam_t *d, char *out)
{
    int32_t v = pp_get(p, d);
    out[0] = 0;
    if (d->kind == PK_WAVE)
        text_cat(out, WAVE_NAME[v]);
    else if (d->kind == PK_FTYPE)
        text_cat(out, FTYPE_NAME[v]);
    else if (d->kind == PK_LFOD)
        text_cat(out, LFOD_NAME[v]);
    else
        int_text(v, out);
}

static void ed_reapply(void)             /* push the edited patch at its voice */
{
    if (ed_target)
        voice_apply(&bv, &set.wc_bass);
    else
        lead_patch_apply();
    set_dirty = 1;
}

static void ed_draw(void)
{
    char t[40], v[24];
    uint32_t i;
    const patch_t *pa = ed_patch();

    cv_begin(240, 32, C_BLACK);
    cv_text(10, 6, &FONT_B, "EDIT", C_HI);
    cv_text(86, 10, &FONT_XS, ed_target ? "BASS" : "LEAD", C_WHITE);
    {
        uint8_t pn = ed_target ? set.bass_preset : set.preset;     /* 0xFF: it came from the style */
        cv_text(140, 10, &FONT_XS, pn == 0xFFu ? MB_STYLE[mb_style & 7u].name
                                               : PRESET[pn].name, C_GRAY);
    }
    cv_blit(0, 0);

    cv_begin(240, 26, C_BLACK);
    t[0] = 0;
    text_cat(t, EPAGE[ed_page]);
    cv_text(10, 2, &FONT_S, t, C_WHITE);
    int_text((int32_t)ed_page + 1, v);
    text_cat(v, "/");
    {
        char np[8];
        int_text(NEPAGE, np);
        text_cat(v, np);
    }
    cv_text(200, 6, &FONT_XS, v, C_DIM);
    cv_blit(0, 34);

    for (i = 0; i < 4u; i++) {
        const pparam_t *d = &EPARAM[ed_page][i];
        int32_t raw, w;
        if (!d->name) {                              /* a slot with nothing on it */
            cv_begin(240, 40, C_BLACK);
            cv_blit(0, 62 + (int32_t)i * 40);
            continue;
        }
        raw = pp_get(pa, d);
        cv_begin(240, 40, C_BLACK);
        t[0] = 0;
        text_cat(t, "K");
        int_text((int32_t)i + 1, v);
        text_cat(t, v);
        cv_text(8, 8, &FONT_XS, t, C_DIM);
        cv_text(30, 8, &FONT_XS, d->name, C_GRAY);
        pp_text(pa, d, v);
        cv_text(126, 4, &FONT_S, v, C_HI);
        w = d->kind == PK_WAVE ? raw * 100 / (NWAVE - 1)
          : (d->kind == PK_FTYPE ? raw * 50 : (d->kind == PK_LFOD ? raw * 33
          : (d->kind == PK_U100 ? raw : (raw + 100) / 2)));
        cv_rect(30, 28, 180, 4, C_LINE);
        if (w > 0)
            cv_rect(30, 28, clamp(w, 0, 100) * 180 / 100, 4, C_HI);
        cv_blit(0, 62 + (int32_t)i * 40);
    }

    cv_begin(240, 18, C_BLACK);
    cv_text(8, 1, &FONT_T, "PRESET=PAGE  SELECT=LEAD/BASS  ALGO=LOAD", C_DIM);
    cv_blit(0, 222);
}

static void ed_input(uint32_t btn)       /* the encoders while editing */
{
    uint32_t k;
    int32_t e;
    for (k = 0; k < NE; k++) {
        if ((e = plat_enc((int)k)) == 0)
            continue;
        ui.redraw = 1;
        if (k <= EN_K4 && k >= EN_K1) {
            const pparam_t *d = &EPARAM[ed_page][k - EN_K1];
            char v[24];
            if (!d->name)
                continue;
            pp_set(ed_patch(), d, pp_get(ed_patch(), d) + e);
            ed_reapply();
            pp_text(ed_patch(), d, v);
            app_say(d->name, v);
        } else if (k == EN_PRESET) {
            ed_page = (uint8_t)(((int32_t)ed_page + e + NEPAGE * 8) % NEPAGE);
            app_say("PAGE", EPAGE[ed_page]);
        } else if (k == EN_SELECT) {
            ed_target = (uint8_t)!ed_target;
            app_say("EDIT", ed_target ? "BASS" : "LEAD");
        } else if (k == EN_ALGO) {       /* load another patch as a starting point */
            if (ed_target) {
                set.bass_preset = (uint8_t)(((int32_t)set.bass_preset + e + NPRESET * 8) % NPRESET);
                set.wc_bass = PRESET[set.bass_preset].p;
                voice_apply(&bv, &set.wc_bass);
                app_say("LOAD", PRESET[set.bass_preset].name);
            } else {
                set.preset = (uint8_t)(((int32_t)set.preset + e + NPRESET * 8) % NPRESET);
                set.wc_lead = PRESET[set.preset].p;
                lead_patch_apply();
                app_say("LOAD", PRESET[set.preset].name);
            }
            set_dirty = 1;
        }
    }
    (void)btn;
}

/* the FX page */
static uint8_t fx_on;

static void fx_input(void)
{
    uint32_t k;
    int32_t e;
    char v[24];
    for (k = 0; k < NE; k++) {
        if ((e = plat_enc((int)k)) == 0)
            continue;
        ui.redraw = 1;
        set_dirty = 1;
        if (k == EN_K1) {
            set.fx_ld = (uint8_t)clamp((int32_t)set.fx_ld + e * 2, 0, 100);
            int_text((int32_t)set.fx_ld, v);
            app_say("LEAD DLY", v);
        } else if (k == EN_K2) {
            set.fx_lr = (uint8_t)clamp((int32_t)set.fx_lr + e * 2, 0, 100);
            int_text((int32_t)set.fx_lr, v);
            app_say("LEAD REV", v);
        } else if (k == EN_K3) {
            set.fx_dr = (uint8_t)clamp((int32_t)set.fx_dr + e * 2, 0, 100);
            int_text((int32_t)set.fx_dr, v);
            app_say("DRUM REV", v);
        } else if (k == EN_K4) {
            set.fx_div = (uint8_t)(((int32_t)set.fx_div + e + 48) % 6);
            app_say("DLY TIME", DLY_NAME[set.fx_div]);
        } else if (k == EN_PRESET) {
            set.fx_fb = (uint8_t)clamp((int32_t)set.fx_fb + e * 2, 0, 92);
            int_text((int32_t)set.fx_fb, v);
            app_say("FEEDBACK", v);
        } else if (k == EN_SELECT) {
            set.fx_size = (uint8_t)clamp((int32_t)set.fx_size + e * 2, 0, 100);
            int_text((int32_t)set.fx_size, v);
            app_say("REV SIZE", v);
        } else if (k == EN_ALGO) {
            set.fx_damp = (uint8_t)clamp((int32_t)set.fx_damp + e * 2, 0, 100);
            int_text((int32_t)set.fx_damp, v);
            app_say("REV DAMP", v);
        }
    }
}

static void fx_row(int32_t y, const char *k, const char *name, const char *val, uint32_t pct)
{
    cv_begin(240, 30, C_BLACK);
    cv_text(8, 2, &FONT_XS, k, C_DIM);
    cv_text(30, 2, &FONT_XS, name, C_GRAY);
    cv_text(150, 0, &FONT_S, val, C_HI);
    cv_rect(30, 20, 180, 4, C_LINE);
    if (pct)
        cv_rect(30, 20, (int32_t)clamp((int32_t)pct, 0, 100) * 180 / 100, 4, C_HI);
    cv_blit(0, y);
}

static void fx_draw(void)
{
    char v[24];
    cv_begin(240, 32, C_BLACK);
    cv_text(10, 6, &FONT_B, "FX", C_HI);
    cv_text(70, 10, &FONT_XS, "DELAY + REVERB", C_GRAY);
    cv_blit(0, 0);

    int_text((int32_t)set.fx_ld, v);
    fx_row(34, "K1", "LEAD > DELAY", v, set.fx_ld);
    int_text((int32_t)set.fx_lr, v);
    fx_row(66, "K2", "LEAD > REVERB", v, set.fx_lr);
    int_text((int32_t)set.fx_dr, v);
    fx_row(98, "K3", "DRUMS > REVERB", v, set.fx_dr);
    fx_row(130, "K4", "DELAY TIME", DLY_NAME[set.fx_div], (uint32_t)set.fx_div * 20u);
    int_text((int32_t)set.fx_fb, v);
    fx_row(162, "PRE", "FEEDBACK", v, set.fx_fb);
    int_text((int32_t)set.fx_size, v);
    fx_row(194, "SEL", "REVERB SIZE", v, set.fx_size);

    cv_begin(240, 12, C_BLACK);
    int_text((int32_t)set.fx_damp, v);
    cv_text(8, 0, &FONT_T, "ALGO  REVERB DAMP", C_DIM);
    cv_text(150, 0, &FONT_T, v, C_GRAY);
    cv_blit(0, 228);
}


/* the screen's palette: one colour a part, loud on purpose */
#define MB_INK     RGB(255, 255, 255)
#define MB_DIM     RGB(150, 128, 186)
#define MB_MAGENTA RGB(255, 45, 149)
#define MB_CYAN    RGB(0, 229, 255)
#define MB_LIME    RGB(182, 255, 0)
#define MB_YELLOW  RGB(255, 212, 0)
#define MB_PANEL   RGB(16, 6, 30)
#define MB_GRID    RGB(58, 28, 92)

static void mb_block(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c, uint16_t glow, uint16_t hi)
{
    cv_rect(x - 1, y - 1, w + 2, h + 2, glow);
    cv_rect(x, y, w, h, c);
    cv_rect(x, y, w, 1, hi);
}

static void mb_knob(int32_t cx, int32_t cy, uint32_t pct, uint16_t c, const char *label, const char *val)
{
    int32_t i;
    for (i = 0; i <= 100; i++) {
        float t = 0.375f + (float)i * 0.0075f;
        int32_t x = cx + (int32_t)(fm_sin_turns(t) * 16.0f);
        int32_t y = cy - (int32_t)(fm_cosf(t * 6.2831853f) * 16.0f);
        cv_rect(x, y, 3, 3, (uint32_t)i <= pct ? c : MB_GRID);
    }
    cv_text(cx - text_w(&FONT_T, label) / 2, cy + 20, &FONT_T, label, MB_DIM);
    cv_text(cx - text_w(&FONT_S, val) / 2, cy - 7, &FONT_S, val, MB_INK);
}

/* white on a dark colour, near-black on a bright one, so a title on it always reads */
static uint16_t mb_on(uint16_t c)
{
    uint32_t r = ((uint32_t)c >> 11) & 31u, g = ((uint32_t)c >> 5) & 63u, b = (uint32_t)c & 31u;
    return (r * 28u + g * 46u + b * 10u > 2400u) ? RGB(24, 8, 36) : RGB(255, 255, 255);
}

/* the slanted head: the style's colour, striped, the title left clear of the stripes.
   Opens the canvas and leaves it open for the caller to add to, and returns the ink it used. */
static uint16_t mb_head_begin(uint16_t accent, const char *title, const char *sub)
{
    uint16_t ink = mb_on(accent);
    int32_t i, nw = text_w(&FONT_B, title), sx, sw;

    cv_begin(240, 46, MB_PANEL);
    for (i = 0; i < 40; i++)
        cv_rect(0, i, 240 - i * 2, 1, i < 3 ? MB_INK : accent);
    for (i = 0; i < 40; i += 6) {
        sx = (i >= 4 && i <= 24) ? 10 + nw + 7 : 0;      /* around the title, not through it */
        sw = 240 - i * 2 - sx;
        if (sw > 0)
            cv_rect(sx, i, sw, 1, RGB(255, 255, 255));
    }
    cv_text(10, 7, &FONT_B, title, ink);
    cv_text(10, 25, &FONT_T, sub, RGB(20, 8, 32));
    return ink;
}

static void mb_draw(void)
{
    static const uint16_t LC[MB_PARTS] = {MB_MAGENTA, MB_CYAN, MB_LIME, MB_YELLOW};
    static const uint16_t LG[MB_PARTS] = {RGB(96, 10, 56), RGB(0, 74, 88), RGB(62, 92, 0), RGB(92, 74, 0)};
    static const uint16_t LH[MB_PARTS] = {RGB(255, 190, 224), RGB(196, 250, 255), RGB(236, 255, 176),
                                          RGB(255, 246, 190)};
    char v[24];
    int32_t i, k, x, y, ly;

    /* the head: the style's own colour, cut on the slant, with the key in chrome */
    {
        static const uint16_t CHROME[8] = {
            RGB(255, 255, 255), RGB(252, 248, 255), RGB(214, 230, 255), RGB(142, 178, 240),
            RGB(96, 140, 220),  RGB(188, 214, 255), RGB(246, 250, 255), RGB(255, 255, 255)
        };
        const style_t *st = &MB_STYLE[mb_style & 7u];
        uint16_t ink = mb_head_begin(st->accent, st->name, "MELODY STYLE");
        if (mb_hold) {
            cv_text(108, 25, &FONT_T, mb_hold == 1u ? "HOLD A" : "HOLD B", RGB(20, 8, 32));
        } else {
            for (i = 0; i < 4; i++) {                     /* which bar of the four is playing */
                int32_t bx = 108 + i * 10;                /* filled for now, outlined for the rest */
                if (i == (int32_t)(mb_bar & 3u)) {
                    cv_rect(bx, 25, 7, 7, ink);
                } else {
                    cv_rect(bx, 25, 7, 1, ink);
                    cv_rect(bx, 31, 7, 1, ink);
                    cv_rect(bx, 26, 1, 5, ink);
                    cv_rect(bx + 6, 26, 1, 5, ink);
                }
            }
        }
        x = 236 - text_w(&FONT_L, MB_KEYNAME[mb_key % 12u]) - 12;
        cv_text(x + 2, 6, &FONT_L, MB_KEYNAME[mb_key % 12u], RGB(28, 10, 44));   /* its shadow */
        for (i = 0; i < 32; i += 4) {                      /* the key letter, banded like chrome */
            cv_band(4 + i, 4);
            cv_text(x, -i, &FONT_L, MB_KEYNAME[mb_key % 12u], CHROME[(i / 4) & 7]);
        }
        cv_band(0, 46);
        cv_blit(0, 0);
    }

    /* the sequence window: one lane a part */
    cv_begin(240, 130, MB_PANEL);
    for (i = 0; i < 130; i++)                              /* a wash so it is not flat black */
        cv_rect(0, i, 240, 1, RGB(16 + i / 6, 6, 30 + i / 4));
    for (k = 0; k < MB_PARTS; k++) {
        ly = 2 + k * 32;
        cv_rect(26, ly, 208, 29, RGB(10, 3, 20));
        for (i = 0; i <= 4; i++)
            cv_rect(26 + i * 52, ly, 1, 29, MB_GRID);
        cv_text(4, ly + 10, &FONT_T, MB_PARTNAME[k], LC[k]);
        cv_rect(4, ly + 20, 18, 2, LC[k]);
    }
    for (i = 0; i < 3; i++) {                              /* the playhead, with a trail behind it */
        int32_t sx = 26 + (((int32_t)mb_step - i + MB_STEPS) % MB_STEPS) * 13;
        cv_rect(sx, 0, 13, 130, i == 0 ? RGB(74, 36, 118) : (i == 1 ? RGB(50, 23, 80) : RGB(34, 15, 54)));
    }
    for (i = 0; i < MB_STEPS; i++) {                       /* melody: pitch is height in its lane */
        if (mb_mel[i] == REST)
            continue;
        x = 27 + i * 13;
        y = 22 - (int32_t)mb_mel[i] * 18 / 22;
        y = y < 2 ? 2 : (y > 21 ? 21 : y);
        if (set.mel_off)                                   /* an outline: written, but not sounding */
            cv_rect(x, 3 + y, (int32_t)mb_len[i] * 13 - 4, 1, RGB(92, 40, 70));
        else
            mb_block(x, 3 + y, (int32_t)mb_len[i] * 13 - 4, 6, LC[0], LG[0], LH[0]);
    }
    {                                                  /* chords: where they speak, and how long for */
        const style_t *cst = &MB_STYLE[mb_style & 7u];
        const chord_t *cch = &MB_PROG[mb_style & 7u][mb_prog][mb_bar & 3u];
        int32_t ch = 6 + (int32_t)(cch->root % 12u);   /* a taller block for a higher chord */
        for (i = 0; i < MB_STEPS; i++) {
            int32_t w;
            if (!mb_chd[i])
                continue;
            w = (int32_t)cst->chord_len * 13 - 4;
            if (w < 9)
                w = 9;
            if (27 + i * 13 + w > 232)
                w = 232 - (27 + i * 13);
            mb_block(27 + i * 13, 34 + 25 - ch, w, ch, LC[1], LG[1], LH[1]);
        }
    }
    v[0] = 0;
    text_cat(v, MB_KEYNAME[(mb_key + MB_PROG[mb_style & 7u][mb_prog][mb_bar & 3u].root) % 12u]);
    text_cat(v, MB_QUAL_SUF[MB_PROG[mb_style & 7u][mb_prog][mb_bar & 3u].qual]);
    cv_text(30 + (int32_t)(mb_bar & 3u) * 52, 38, &FONT_T, v, RGB(8, 30, 36));
    for (i = 0; i < MB_STEPS; i++) {
        x = 27 + i * 13;
        if (mb_bas[i] != REST) {                           /* bass: long low blocks */
            y = 84 - (int32_t)mb_bas[i] / 2;
            y = y < 68 ? 68 : (y > 86 ? 86 : y);
            mb_block(x, y, 22, 7, LC[2], LG[2], LH[2]);
        }
        if (mb_drm[i] & 1u)                                /* kick */
            mb_block(x, 98 + 16, 10, 8, LC[3], LG[3], LH[3]);
        if (mb_drm[i] & 2u)                                /* snare */
            mb_block(x, 98 + 8, 10, 6, MB_INK, LG[3], LH[3]);
        if (mb_drm[i] & 4u)                                /* hat */
            mb_block(x + 2, 98 + 3, 6, 3, LH[3], LG[3], MB_INK);
    }
    cv_blit(0, 46);

    /* the knobs */
    cv_begin(240, 64, MB_PANEL);
    cv_rect(0, 0, 240, 2, MB_CYAN);
    v[0] = 0;
    int_text((int32_t)set.tempo, v);
    mb_knob(32, 24, (uint32_t)((set.tempo - 40u) * 100u / 160u), MB_MAGENTA, "TEMPO", v);
    v[0] = 0;
    int_text((int32_t)mb_style + 1, v);
    mb_knob(94, 24, (uint32_t)mb_style * 100u / 7u, MB_CYAN, "STYLE", v);
    mb_knob(156, 24, (uint32_t)mb_key * 100u / 11u, MB_LIME, "KEY", MB_KEYNAME[mb_key % 12u]);
    v[0] = 0;
    int_text((int32_t)mb_seed, v);
    mb_knob(214, 24, (uint32_t)mb_seed * 100u / 65535u, MB_YELLOW, "SEED", v);
    {   /* the shortlist, under the seed: a square per kept arrangement, white for the one playing */
        int32_t at = keep_find(), s;
        for (s = 0; s < MB_KEEP; s++)
            cv_rect(198 + s * 4, 56, 3, 3,
                    s == at ? MB_INK : (s < (int32_t)set.nkeep ? MB_YELLOW : MB_GRID));
    }
    cv_blit(0, 176);
}

static uint8_t mix_on;

static void mix_input(void)
{
    static uint8_t *const LV[4] = {&set.drum_lvl, &set.bass_lvl, &set.chord_lvl, &set.lead_lvl};
    static const char *const LN[4] = {"DRUMS", "BASS", "CHORDS", "LEAD"};
    uint32_t k;
    int32_t e;
    for (k = 0; k < 4u; k++)
        if ((e = plat_enc((int)(EN_K1 + k))) != 0) {
            level_step(LV[k], e, LN[k]);
            ui.redraw = 1;
        }
}

static void mix_draw(void)
{
    static const uint16_t LC[4] = {MB_YELLOW, MB_LIME, MB_CYAN, MB_MAGENTA};
    const uint8_t lv[4] = {set.drum_lvl, set.bass_lvl, set.chord_lvl, set.lead_lvl};
    static const char *const LN[4] = {"DRUMS", "BASS", "CHORDS", "LEAD"};
    const style_t *st = &MB_STYLE[mb_style & 7u];
    char v[16];
    int32_t i;

    (void)mb_head_begin(st->accent, "MIX", "LEVELS");
    cv_blit(0, 0);

    cv_begin(240, 120, MB_PANEL);
    for (i = 0; i < 120; i++)
        cv_rect(0, i, 240, 1, RGB(16 + i / 8, 6, 30 + i / 5));
    for (i = 0; i < 4; i++) {
        v[0] = 0;
        int_text((int32_t)lv[i] * 100 / 16, v);
        mb_knob(32 + i * 60, 40, (uint32_t)lv[i] * 100u / 16u, LC[i], LN[i], v);
    }
    cv_blit(0, 46);

    cv_begin(240, 74, MB_PANEL);
    for (i = 0; i < 74; i++)
        cv_rect(0, i, 240, 1, RGB(31 + i / 8, 6, 54 + i / 6));
    for (i = 0; i < 4; i++) {                  /* the same four, wide enough to read across the room */
        int32_t y = 4 + i * 14, w = (int32_t)lv[i] * 150 / 16;
        cv_text(8, y + 1, &FONT_T, LN[i], LC[i]);
        cv_rect(58, y + 2, 150, 7, RGB(44, 20, 70));
        if (w)
            cv_rect(58, y + 2, w, 7, LC[i]);
        cv_rect(58, y + 2, w ? w : 1, 1, MB_INK);
    }
    cv_text(8, 62, &FONT_T, "K1 K2 K3 K4 SET THEM   GLO RETURNS", MB_DIM);
    cv_blit(0, 166);
}

static void input(void)
{
    uint32_t keys, btn = plat_buttons(), k;
    int32_t e;
    char say[12];
    touch_poll();
    keys = touch_keys();
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k, v;
        int down = (keys & bit) && !(ui.keys & bit), up = !(keys & bit) && (ui.keys & bit);
        if (down) {
            int32_t note = LEAD_NOTE0 + (int32_t)k + 12 * set.octave;
            v = touch_vel(k);
            ui.held[k] = note;
            lead_on(note, v);
            plat_midi_send(0x09u | 0x90u << 8 | (uint32_t)note << 16 | v << 24, TO_USB | TO_BLE);
        } else if (up) {
            int32_t note = ui.held[k];
            ui.held[k] = -1;
            if (note >= 0) {
                lead_off(note);
                plat_midi_send(0x08u | 0x80u << 8 | (uint32_t)note << 16, TO_USB | TO_BLE);
            }
        }
    }
    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k;
        if (!(btn & bit) || (ui.btn & bit))
            continue;
        if (!ed_on && !fx_on && k == B_SEL) {
            mb_seed = (uint16_t)(klp_noise() * 32767.0f + 32768.0f);   /* a new number entirely */
            mb_generate();
            set.seed = mb_seed;
            set_dirty = 1;
            int_text((int32_t)mb_seed, say);
            app_say("SEED", say);
        } else if (!ed_on && !fx_on && k == B_ENV) {
            mb_seed = (uint16_t)((mb_seed & 0xFF00u)                   /* the line again, same bed */
                                 | ((uint16_t)(klp_noise() * 127.0f + 128.0f) & 0xFFu));
            mb_melody();
            set.seed = mb_seed;
            set_dirty = 1;
            int_text((int32_t)mb_seed, say);
            app_say("MELODY", say);
        } else if (k == B_FX) {
            fx_on = (uint8_t)!fx_on;
            if (fx_on)
                ed_on = mix_on = 0u;
            lcd_fill(0, 0, 240, 240, C_BLACK);
            ui.redraw = 1;
            app_say(fx_on ? "FX" : "PLAY", fx_on ? "DELAY + REVERB" : "MODE");
        } else if (k == B_SEQ) {
            mb_hold = (uint8_t)((mb_hold + 1u) % 3u);     /* rotate, stay on A, stay on B */
            if (mb_hold) {
                uint8_t nph = (uint8_t)(mb_hold - 1u);
                if (nph != mb_phrase) {
                    mb_phrase = nph;
                    mb_melody();
                }
            }
            ui.redraw = 1;
            app_say("PHRASE", mb_hold == 0u ? "ROTATE" : (mb_hold == 1u ? "HOLD A" : "HOLD B"));
        } else if (k == B_ARP) {
            set.mel_off = (uint8_t)!set.mel_off;         /* hand the line to the player, or take it back */
            set_dirty = 1;
            if (set.mel_off && mel_note >= 0) {          /* do not leave the last one hanging */
                lead_voice_off(mel_note);
                plat_midi_send(0x08u | 0x80u << 8 | (uint32_t)mel_note << 16, TO_USB | TO_BLE);
                mel_note = -1;
                mel_gate = 0;
            }
            ui.redraw = 1;
            app_say("LEAD", set.mel_off ? "YOURS" : "AUTO");
        } else if (k == B_EDIT) {
            ed_on = (uint8_t)!ed_on;
            if (ed_on)
                fx_on = mix_on = 0u;
            lcd_fill(0, 0, 240, 240, C_BLACK);
            ui.redraw = 1;
            app_say(ed_on ? "EDIT" : "PLAY", ed_on ? (ed_target ? "BASS" : "LEAD") : "MODE");
        } else if (k == B_PLAY) {
            if (tr_play)
                transport_stop();
            else
                transport_start();
        } else if (k == B_GLO) {
            mix_on = (uint8_t)!mix_on;
            if (mix_on)
                ed_on = fx_on = 0u;
            lcd_fill(0, 0, 240, 240, C_BLACK);
            ui.redraw = 1;
            app_say(mix_on ? "MIX" : "PLAY", mix_on ? "LEVELS" : "MODE");
        } else if (k == B_HOME) {
            if (ed_on || mix_on || fx_on) {              /* the label's own job: back to playing */
                ed_on = mix_on = fx_on = 0u;
                lcd_fill(0, 0, 240, 240, C_BLACK);
                ui.redraw = 1;
                app_say("PLAY", "MODE");
            }
        } else if (k == B_OCTDN) {
            octave_step(-1);
        } else if (k == B_OCTUP) {
            octave_step(1);
        } else if (k == B_SAVE) {
            if (plat_store_save(OBJ_SETTINGS, &set, sizeof set) == 0) {
                set_dirty = 0;
                app_say("SAVED", "");
            } else {
                app_say("SAVE", "FAILED");
            }
        }
    }
    /* REC acts on release, so holding it to shift PRESET does not also keep something */
    if ((ui.btn & (1u << B_REC)) && !(btn & (1u << B_REC))) {
        if (!rec_used && !ed_on && !fx_on && !mix_on) {
            keep_toggle();
            ui.redraw = 1;
        }
        rec_used = 0u;
    }
    if (ed_on) {
        ed_input(btn);
    } else if (fx_on) {
        fx_input();
    } else if (mix_on) {
        mix_input();
    } else
    for (k = 0; k < NE; k++) {
        char t[12];
        if ((e = plat_enc((int)k)) == 0)
            continue;
        ui.redraw = 1;
        if (k == EN_K1) {
            int32_t v = clamp((int32_t)set.tempo + e, 60, 200);
            set.tempo = (uint8_t)v;
            set_dirty = 1;
            int_text(v, t);
            app_say("TEMPO", t);
        } else if (k == EN_K2) {
            mb_style = (uint8_t)(((int32_t)mb_style + e + 64) & 7);
            set.style = mb_style;
            set_dirty = 1;
            mb_style_load();
            app_say("STYLE", MB_STYLE[mb_style & 7u].name);
        } else if (k == EN_K3) {
            mb_key = (uint8_t)(((int32_t)mb_key + e + 120) % 12);
            set.keyc = mb_key;
            set_dirty = 1;
            app_say("KEY", MB_KEYNAME[mb_key % 12u]);
        } else if (k == EN_K4) {
            level_step(&set.lead_lvl, e, "LEAD");
        } else if (k == EN_PRESET) {
            if (btn & (1u << B_REC)) {                        /* REC held: walk the kept ones instead */
                rec_used = 1u;
                keep_walk(e);
            } else {
                mb_seed = (uint16_t)((int32_t)mb_seed + e * 257);  /* both halves move; dial back and it returns */
                mb_generate();
                set.seed = mb_seed;
                set_dirty = 1;
                int_text((int32_t)mb_seed, t);
                app_say("SEED", t);
            }
        } else if (k == EN_SELECT) {
            level_step(&set.bass_lvl, e, "BASS");     /* the chords have their own level on the MIX page */
        } else if (k == EN_ALGO) {
            level_step(&set.drum_lvl, e, "DRUMS");
        }
    }
    if (keys != ui.keys || btn != ui.btn)
        ui.redraw = 1;
    ui.keys = keys;
    ui.btn = btn;
    plat_glow(1);
    plat_leds(btn | (set_dirty ? 1u << B_SAVE : 0u) | (tr_play ? 1u << B_PLAY : 0u), keys);
}

void app_input_only(void) { input(); }

static void draw(void)
{
    if (ed_on) {
        ed_draw();
        return;
    }
    if (fx_on) {
        fx_draw();
        return;
    }
    if (mix_on) {
        mix_draw();
        return;
    }
    mb_draw();
}

void app_ui_init(void)
{
    uint32_t k;
    for (k = 0; k < NKEYS; k++)
        ui.held[k] = -1;
    touch_on(1);
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.redraw = 1;
}

void app_frame(void)
{
    static uint32_t last_pct;
    uint32_t now = plat_ms(), pct = plat_master() * 100u / 4096u;
    input();
    speak();
    if (tr_play && tr_step != ui.last_step) {
        ui.last_step = tr_step;
        ui.redraw = 1;
    }
    if (pct != last_pct || (ui.msg_until && now >= ui.msg_until)) {
        last_pct = pct;
        if (now >= ui.msg_until)
            ui.msg_until = 0;
        ui.redraw = 1;
    }
    if (ui.redraw) {
        ui.redraw = 0;
        draw();
    }
}

/* ------------------------------------------------------------ companion --- */
int app_file_busy(void) { return tr_play ? 1 : 0; }

void app_file_changed(uint32_t obj)
{
    if (obj != OBJ_SETTINGS)
        return;
    settings_load();
    set_dirty = 0;
    ui.redraw = 1;
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    uint32_t k, busy = 0;
    for (k = 0; k < NDVOICE; k++)
        busy += dv[k].busy ? 1u : 0u;
    if (!strcmp(what, "prog"))               /* which of the style's four progressions */
        *got = (int)mb_prog;
    else if (!strcmp(what, "notesheld")) {        /* anything the sequencer still owes a note-off */
        uint32_t k; int h = bas_note >= 0 ? 1 : 0;
        for (k = 0; k < NCHORD; k++) if (cvs_note[k] >= 0) h++;
        for (k = 0; k < 3u; k++) if (drm_pend[k] >= 0) h++;
        if (mel_note >= 0) h++;
        *got = h;
    }
    else if (!strcmp(what, "tempo"))
        *got = set.tempo;
    else if (!strcmp(what, "playing"))
        *got = tr_play;
    else if (!strcmp(what, "note"))
        *got = lead_note;
    else if (!strcmp(what, "preset"))
        *got = set.preset;
    else if (!strcmp(what, "dirty"))
        *got = set_dirty;
    else if (!strcmp(what, "octave"))
        *got = set.octave;
    else if (!strcmp(what, "drumvoices"))
        *got = (int)busy;
    else if (!strcmp(what, "leadvoices")) {
        uint32_t n = 0;
        for (k = 0; k < NLEAD; k++)
            n += lvs[k].amp.stage ? 1u : 0u;
        *got = (int)n;
    } else if (!strcmp(what, "leadheld")) {
        uint32_t n = 0;
        for (k = 0; k < NLEAD; k++)
            n += lvs_note[k] >= 0 ? 1u : 0u;
        *got = (int)n;
    } else if (!strcmp(what, "leadcap"))
        *got = (int)lead_cap;
    else if (!strcmp(what, "onchord")) {
        int hit = 0, tot = 0;
        for (k = 0; k < MB_STEPS; k++) {
            const chord_t *ch;
            int j, pc;
            if ((k & 3u) != 0u || mb_mel[k] == REST)
                continue;
            ch = &MB_PROG[mb_style & 7u][mb_prog][(k / 4u) & 3u];
            pc = (((int)mb_mel[k] - (int)ch->root) % 12 + 12) % 12;
            tot++;
            for (j = 0; j < 3; j++)
                if (pc == ((MB_QUAL[ch->qual][j] % 12) + 12) % 12)
                    hit++;
        }
        *got = tot ? hit * 100 / tot : -1;
    } else if (!strcmp(what, "melsum")) {
        int n = 0;
        for (k = 0; k < MB_STEPS; k++)
            n += mb_mel[k] == REST ? 7 : (int)mb_mel[k] * (int)(k + 1u);
        *got = n;
    } else if (!strcmp(what, "drmsum")) {
        int n = 0;
        for (k = 0; k < MB_STEPS; k++)
            n += (int)mb_drm[k] * (int)(k + 1u);
        *got = n;
    } else if (!strcmp(what, "fxpage"))
        *got = fx_on;
    else if (!strcmp(what, "fxld"))
        *got = set.fx_ld;
    else if (!strcmp(what, "fxlr"))
        *got = set.fx_lr;
    else if (!strcmp(what, "fxdr"))
        *got = set.fx_dr;
    else if (!strcmp(what, "fxdiv"))
        *got = set.fx_div;
    else if (!strcmp(what, "fxfb"))
        *got = set.fx_fb;
    else if (!strcmp(what, "fxsize"))
        *got = set.fx_size;
    else if (!strcmp(what, "fxdamp"))
        *got = set.fx_damp;
    else if (!strcmp(what, "dlysamples"))
        *got = (int)dly_n;
    else if (!strcmp(what, "seed"))
        *got = (int)mb_seed;
    else if (!strcmp(what, "style"))
        *got = (int)mb_style;
    else if (!strcmp(what, "key"))
        *got = (int)mb_key;
    /* what share of the notes meant to carry the harmony - on the beat, or held - sit on the chord
       that is sounding right now. Anything below 100 means the line has drifted off the bar again. */
    else if (!strcmp(what, "melfit")) {
        const chord_t *ch = &MB_PROG[mb_style & 7u][mb_prog][mb_bar & 3u];
        uint32_t i, tot = 0u, hit = 0u;
        for (i = 0; i < MB_STEPS; i++) {
            int32_t p, k;
            if (mb_mel[i] == REST) continue;
            if (!((i & 3u) == 0u || mb_len[i] > 1u)) continue;   /* the ones meant to be chord tones */
            tot++;
            p = (((int32_t)mb_mel[i] % 12) + 12) % 12;
            for (k = 0; k < 3; k++)
                if (p == ((((int32_t)ch->root + MB_QUAL[ch->qual][k]) % 12) + 12) % 12) { hit++; break; }
        }
        *got = tot ? (int)(hit * 100u / tot) : -1;
    }
    else if (!strcmp(what, "nkeep"))         /* how many arrangements the shortlist holds */
        *got = (int)set.nkeep;
    else if (!strcmp(what, "keepslot"))      /* the slot playing right now, or -1 */
        *got = (int)keep_find();
    else
        return 0;
    return 1;
}
#endif
