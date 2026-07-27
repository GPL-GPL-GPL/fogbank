# The Boxworks Guide

*A manual and a sound-design lesson in one. Read it top to bottom once, then keep
it open while you turn knobs.*

**Boxworks is one plugin containing two instruments.** The tabs in the header
switch engines: **FOGBANK** (pads and foghorns — Part I of this guide) and
**UNDERTOW** (bass — Part II). Each engine keeps its own settings and its own
preset list; switching never disturbs the other engine's state. Part III
covers the drawable LFOs both engines share.

---

# Part I — FOGBANK

---

## 1. The big picture — what happens to your note

When you press a key, the signal travels this road:

```
  OSC A ─┐
  OSC B ─┤  mix ──► AMP ENVELOPE ──► drive ──► COMB 1 ─┐
  OSC C ─┤                                             ├──► LOWPASS FILTER ──► voice out
  NOISE ─┘                                    COMB 2 ──┘
                                                                  │
             all voices summed ──► SATURATION ──► CHORUS ──► WIDTH ──► REVERB ──► OUT
```

Two things make Fogbank different from a generic subtractive synth:

1. **The amp envelope shapes the *excitation*, not the output.** The envelope
   controls how hard the oscillators feed the combs. When you release a key,
   the oscillators fade — but whatever is still ringing inside the combs decays
   on its own, like a piano string after you damp the hammer, not the string.
2. **The combs are the resonators.** In most synths the filter's resonance is
   where "character" comes from. Here, two tuned comb filters ring along with
   every note. The filter afterward is just a tone control.

### What is a comb filter, actually?

A comb filter is a very short delay (a few milliseconds) that feeds its output
back into its input. Feed a sound into it, and any frequency whose wavelength
"fits" the delay gets reinforced every time around the loop — it *rings*.
Physically, this is exactly what a string or a pipe is: a wave bouncing back
and forth in a fixed length. That's why comb feedback sounds *acoustic* in a
way ordinary filters don't.

The polarity of the feedback decides the character:

- **Positive feedback** reinforces the **entire harmonic series** (1x, 2x, 3x,
  4x...). Sounds like: a sympathetic string, an organ pipe (open), shimmer.
- **Negative feedback** reinforces **only odd harmonics** (1x, 3x, 5x...).
  This is the spectrum of a *closed* pipe — clarinets, bottles, and yes,
  **foghorns**. It sounds hollow, woody, dark. **Negative feedback is the
  entire foghorn trick in this synth.**

Fogbank's combs are *key-tracked*: their delay time retunes for every note, so
the resonance follows the music. Turn tracking off and they become fixed
formants instead — the same "mouth shape" for every key, which reads as choral.

---

## 2. The macro row — play here first

The six big amber knobs are the instrument's whole personality compressed into
one row. They *push* the detailed parameters toward musical targets without
overwriting them, so they work on every preset.

| Macro | What it actually does | When to reach for it |
|---|---|---|
| **HOLLOW** | Raises comb mix toward 75%, drags both comb feedbacks toward **−85%** (negative = closed-pipe), darkens comb damping toward 1.5 kHz | Any patch → foghorn body. The signature knob. |
| **BLOOM** | Multiplies envelope times: attack ×1→40, release ×1→6, filter-env attack ×1→20 | Same patch works as a stab (0) or a slow pad (1) |
| **SPREAD** | +30 cents unison detune, spreads copies to full stereo, +35% chorus | Mono-ish → enormous |
| **DRIFT** | Deepens the per-voice random pitch wander (+15 ct) and speeds it slightly | Too-perfect digital → living analog |
| **AIR** | Adds noise (which the combs tune into breath), opens comb damping and filter (+0.7 oct), +15% reverb | Dark → breathy, expensive-sounding top end |
| **SAG** | Pitch envelope toward **−4 semitones / 700 ms**: notes start flat and rise into pitch | The horn "speak". Essential for foghorns & brass |

**Exercise:** Load **Init (Pure Sine)**. Play a low C and hold it. Now slowly
raise HOLLOW — you'll hear the sine grow a hollow woody body around it. That
sound *is* negative comb feedback. Add SAG and it becomes a creature.

---

## 3. Section by section

### OSC A / OSC B / OSC C + NOISE

Each bank is one oscillator "voice" in the stack.

- **Wave** — one knob morphs Sine → Triangle → Saw → Pulse. Left half = pure
  and hollow (good for subs, glass, choirs). Right half = bright and buzzy
  (good for pads, brass). The value popup names the blend.
- **Ratio** (dropdown) — multiplies the pitch, Operator-style. `1` plays the
  note, `2` an octave up, `0.5` an octave down, `1.5` a fifth up. Stacking
  banks at `1 / 1.5 / 0.5` gives you a built-in power chord; `1 / 2 / 4`
  gives organ; odd ones like `3.5` go metallic/inharmonic.
- **Fine** — detune in cents (100 cents = 1 semitone). ±5–10 ct between A and
  B is the classic "two oscillators" warmth.
- **Level** — bank volume. **Osc C is special**: always a single, centered
  voice (no unison), so your low end stays solid. Use it as the sub.
- **Noise** — white noise fed *through the combs*, which tune it into pitched
  breath. Small amounts (5–15%) = air on pads, attack chuff on horns.

### UNISON

Applies to banks A and B only.

- **Voices** — 1/3/5/7 detuned copies of each oscillator. This is the "how
  many violinists in the section" knob.
- **Detune** — how far apart the copies drift, in cents. 8–15 = tight and
  expensive; 25–40 = wide trance supersaw territory.
- **Spread** — pans the copies across the stereo field. With Detune up and
  Spread at 100%, a single held note becomes a curtain.
- **Glide** — portamento between notes. The combs glide too (their tuning
  follows the same pitch signal), which sounds wonderfully vocal on foghorns.

### COMB — THE SIGNATURE

- **Fb 1 / Fb 2** — feedback per comb, **−100% to +100%**. The most important
  knobs in the synth. Positive = full harmonic ring (strings, organ). Negative
  = odd-harmonic hollow (pipes, foghorns). Near zero = off. Extreme = long
  metallic sustain that outlives the note.
- **Ratio 1 / Ratio 2** (dropdowns) — where each comb rings relative to the
  note. `1` + `1.5` = root and fifth (the horn chord). `1` + `2` = octave
  shine. `0.5` = a resonance an octave *below* the note — huge on drones.
- **Damp** — a lowpass *inside* the feedback loop. Every pass around the loop
  loses highs, so this controls both tone and how the ring dies: low (~1 kHz)
  = dark thump that decays fast on top, high (10 kHz+) = long glassy ring.
- **Track** — 100%: resonance follows the keyboard (an instrument). 0%: fixed
  ~220 Hz-based formant (a *mouth* — same color every key, choir/vowel vibe).
- **Mix** — dry/wet for the whole section. 20–35% = seasoning. 50%+ = the
  combs *are* the sound.
- **Route** — **Parallel**: two independent resonators, open and airy.
  **Series**: comb 1 feeds comb 2, resonances multiply — formant-like, more
  vowel, more aggressive (feedback is automatically reduced for stability).

### FILTER

A gentle 12 dB lowpass, *after* the combs.

- **Cutoff** — master brightness. Foghorns live around 500–1200 Hz; pads
  around 2–6 kHz.
- **Reso** — a modest peak at the cutoff. Deliberately tame: the combs are the
  real resonators, this just adds focus.
- **Track** — cutoff follows the keyboard so high notes don't disappear.
- **Env** — how much the MOD envelope sweeps the cutoff (±5 octaves). This is
  the "wah"/swell dimension: positive amounts open the filter as a note
  develops — the classic brass bloom.

### ENVELOPES

Three rows, all exponential (they curve like real amplifiers, not like faders):

- **AMP row (A/D/S/R)** — loudness contour of the *excitation*. Attack 5–40 ms
  = stab; 0.5–4 s = pad. Release up to 20 seconds — and remember, comb rings
  continue naturally after the release ends.
- **MOD row (A/D/S/R)** — a second envelope hard-wired to the filter cutoff
  (depth set by FILTER > Env). Slow attack here + positive Env = sound that
  brightens as it swells. Fast decay + high sustain = plucky front.
- **PITCH (Amt/Time)** — each note *starts* offset by Amt semitones and slides
  to true pitch over Time. Negative = the horn scoop (SAG drives this same
  pair). Try +12 st / 30 ms for percussive attack transients.

### MOTION

- **DRIFT Rate/Depth** — every voice slowly and *independently* wanders in
  pitch, like oscillators in a vintage poly that hasn't warmed up. Depth in
  cents. This is the single cheapest way to sound analog.
- **VIBRATO Rate/Depth** — one shared LFO, fades in over 300 ms so held notes
  bloom into vibrato. Your **mod wheel** adds up to 25 ct on top at any time.

### FX

Row 1 — bus: **Drive** (2×-oversampled tanh saturation before the chorus:
glue at 4–8 dB, growl at 15+), **Width** (mid/side: 0% mono-check, 150% extra
wide), **Out** (master; a soft limiter at +6 dBFS is the final safety).
Row 2 — **CHORUS**: a 3-tap Solina-style ensemble (the "string machine" halo).
Rate slow = tape sway; Mix is the amount. Row 3 — **REVERB**: Size/Damp/Mix;
big + damped = the harbor at night.

### Header

Preset browser (the `<` `>` step through), **Save/Load** writes `.fogbank`
files, **Voices** caps polyphony (12 is a good default; long-release pads eat
voices fast — stealing prefers the quietest released note, so it degrades
gracefully).

---

## 4. Recipes

**A pad from Init, by hand:**
1. Init (Pure Sine) → Osc A Wave to Saw, Level 80%.
2. Unison Voices 5, Detune 15 ct, Spread 80% — instant width.
3. Osc C: Sine, Ratio 0.5, Level 50% — the floor.
4. Amp A 800 ms, R 4 s.
5. Comb Mix 30%, Fb1 +55, Fb2 +40, ratios 1 & 1.5 — the sheen.
6. Chorus Mix 30%, Reverb Mix 25%. Done — you rebuilt First Light.

**A foghorn from Init, by hand:**
1. Init → Osc A Wave to Pulse. Osc B: Triangle, Ratio 0.5, Level 75%.
2. Amp: A 10 ms, D 700 ms, S 55%, R 1.8 s.
3. Comb: Fb1 −85, Fb2 −70, Damp 1.2 kHz, Mix 55% — *there it is.*
4. Filter Cutoff 900 Hz. Pitch env: Amt −2 st, Time 600 ms.
5. Drive 10 dB, Noise 10%. Play C1–G1, short-ish notes.

**Choir trick:** Comb Track to 0%, Route Series, negative feedbacks around
−50, triangle waves, slow attack. The fixed formants read as a vowel.

**Karplus pluck:** Amp A 1 ms / D 300 ms / S 0 — the note is a click, but
Fb1 +90 makes the comb ring the pitch. The comb *is* the note (Signal Lamp).

---

## 5. Concepts glossary

- **Cent** — 1/100 of a semitone. Detunes under ~20 ct read as "thick" rather
  than "out of tune".
- **Unison** — playing multiple detuned copies of the same oscillator at once.
- **Key tracking** — a parameter following which key you play (filter opens on
  high notes; combs retune per note).
- **Formant** — a resonance at a *fixed* frequency regardless of the note —
  what makes a vowel a vowel.
- **Feedback polarity** — whether the delayed signal is added (+, all
  harmonics) or subtracted (−, odd harmonics = hollow).
- **Saturation** — soft overload that adds harmonics; "warmth" at low
  amounts, "growl" at high.
- **M/S width** — mid/side processing: scaling the *difference* between left
  and right to widen or narrow the image.

---

---

# Part II — UNDERTOW

*The bass engine: concentrated low end with spacey, wide, crunchy, airy mids
and highs.*

## 1. The idea: two lanes

Every note renders through **two independent signal lanes** that only meet at
the very end:

```
SUB lane:  pure sine (+ harmonics knob) → warm drive → its own envelope
           → ALWAYS MONO, low-passed at the Split — the concentrated low end
TOP lane:  morphing wavetable × unison → high-passed at the Split → filter
           → crunch drive → chorus → ping-pong delay → width → air → reverb
           — everything characterful, wide, and crunchy lives here
```

The **Split** knob (80–250 Hz) is the border. Nothing stereo, detuned, or
distorted ever touches the frequencies below it — that structural discipline
is why the low end stays solid on any speaker. The sub starts every fresh note
at phase zero, so every hit lands identically.

## 2. Section by section

- **SUB** — `Level`, `Harmonics` (2nd/3rd harmonic blend: helps small
  speakers *imply* the fundamental), `Drive` (warm, even-harmonic, never
  harsh), and its own ADSR — tight by default while the top can bloom.
- **SPLIT + CLICK** — the crossover, plus the attack click: a tuned noise
  burst + pitched blip that makes bass read on laptop speakers. `Tone` and
  `Decay` shape it from soft thump to hard knock.
- **TOP · WAVETABLE** — `Table` picks a family: **Glass** (bell/metallic),
  **Talk** (vowel formants), **Reese** (the classic thick morph — default),
  **Fold** (pre-crunched). `Morph` scans through 64 frames — this is the knob
  the drawable LFOs love. `Octave` sits the top +7 to +24 semitones above the
  sub. Unison (≤5 voices) with detune/spread — all safely above the Split.
- **FILTER** — lowpass on the top lane with envelope (`Mod` rows) and
  keytracking.
- **PITCH** — `Drop` + `Drop Time` = the 808 pitch drop (whole voice drops
  together, up to 48 semitones). `Glide` + `Trigger` (Legato/Retrig) control
  the mono playing feel: Legato = overlapping notes slide without
  retriggering; Retrig = every note restarts envelopes (from their current
  level — never a click).
- **FX** — `Crunch` + `Character` (Soft = warm tanh, Clip = aggressive
  digital, Fold = metallic wavefolding — all oversampled), ensemble chorus,
  tempo-synced **ping-pong delay** (the "space" of the engine), reverb (its
  low end is filtered out so it never muddies the sub), `Air` shelf + shimmer
  noise, width (top lane only), output.

## 3. Macros

| Macro | What it does | Reach for it when |
|---|---|---|
| **WEIGHT** | Sub up, harmonics up, a short pitch-drop "knock", more click | The low end should hit harder |
| **MORPH** | Scans the wavetable position | The top should move |
| **CRUNCH** | Drive toward 18 dB+, slight brightening | Grit |
| **AIR** | Shelf + shimmer noise + brightness | The top should sparkle over the sub |
| **SPACE** | Delay + reverb + width + chorus | Dry stab → produced record |
| **SLIDE** | Glide + lazier drop | 303/lazy-808 playing feel |

## 4. Recipes

**An 808 from Init Deep Clean:** WEIGHT to 0.6 → `Drop` 24 st / 55 ms →
`Sub Decay` ~1.5 s, `Sustain` 0 → Trigger to Retrig → Click ~0.5. Play C1.

**A neuro growl:** Reese table → open LFO 1, draw a jagged ramp, Sync 1/4,
Retrig → depth on Morph ~70% and Cutoff ~60% → Crunch 16 dB Fold → play a
held low note and let the drawn shape do the talking.

**A garage stab:** Talk table, Octave 0, filter ~900 Hz with fast Mod
envelope, delay 1/8 dotted at ~25%, Amp sustain 0.

---

# Part III — The drawable LFOs

Both engines carry two **drawable LFO slots** (the LFO 1 / LFO 2 buttons).
Click one to open the editor:

- **Draw**: click empty space to add a point, drag to move, double-click to
  delete, drag a segment's middle vertically to bend it (exponential curves,
  like Serum). Right-click for starter shapes (sine, saws, square, random
  steps) and grid snap (4/8/16/32).
- **Rate/Sync**: free Hz, or synced to Live's tempo from 8 bars to 1/32 with
  dotted and triplet values. Synced free-running LFOs lock to the timeline —
  loop playback always lands the same.
- **Mode** is the big one:
  - **Free** — runs continuously; pad motion, slow evolution.
  - **Retrig** — restarts every note; rhythmic, per-note movement.
  - **One-Shot** — plays your shape once per note and holds its end value:
    **a drawable envelope**. Draw a swoop, route it to Morph or Cutoff, and
    every note performs that gesture.
- **Depths**: each slot has fixed destinations with bipolar depth knobs —
  Fogbank: Cutoff, Comb Mix, Comb Damp, Wave morph, Drift. Undertow LFO 1:
  Morph, Cutoff, Pitch; LFO 2: Drive, Width, Sub duck (draw your own
  sidechain pump!). Depths are automatable in Live; the drawn shape itself
  saves with your project and presets.

## Coming later (already scoped)

Organic core (drop a recording in as the exciter; per-note humanization; tape
wear), release-triggered pitch droop, wavetables for Fogbank, MPE, per-voice
LFO phase.
