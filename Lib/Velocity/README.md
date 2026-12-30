# Velocity estimation

The transcription models say *what* was played: when each note starts and ends, its pitch, its
instrument. They do not say *how loud*. The code in this folder goes back to the audio with the
finished transcription in hand and measures that.

Because the notes are already known, nothing has to be detected. For each note we know where to look,
at which frequencies, and which other notes are in the way.

**What you get** is a relative dynamic: how loud a note is compared with the rest of the same
instrument's part in the same recording. For drums, each drum of the kit is compared with itself.
**What you don't get** is the velocity the performer's keyboard would have sent, or the balance
between instruments: each one is centred on its own.

Some transcription models already say how hard drums were struck, so the caller chooses whether hits
are measured or keep the amplitude they came with.

The entry point is `VelocityEstimator::estimate()`. It keeps no state between calls, gives the same
result for the same input, and can run on any thread.

## Pitched notes

```
audio + notes
    │
    │  for each pitched note, in onset order
    ▼
 1. two spectra: just before the onset, and from the onset on
 2. read the power at the note's harmonics
 3. subtract "before" from "after"
 4. split the harmonics other notes share     ──►  one level in dB per note
    │
    │  for each instrument
    ▼
 5. steady the levels with the notes around
 6. map to velocity around the median         ──►  one velocity per note
```

### 1. Before and after

A note's loudness is best read where it starts, so we compare a window that ends just before the
onset with one that starts on it. The first stops 10 ms early, because onsets sit on a 10 ms grid and
the attack must not leak into it.

Low notes need a long window to separate their closely spaced harmonics; high notes don't, and gain
from a shorter one that mixes in less of what follows. So the window is 256 ms below middle C (MIDI
60) and 128 ms from there up. A note shorter than its window gets a shorter one, down to 64 ms, as
long as its harmonics can still be told apart.

Bowed and blown notes take time to speak. Later windows, up to 200 ms after the onset, are tried too
and the strongest wins. The search stops at the end of the note, or when a new note that shares
harmonics comes in.

### 2. Harmonics

We add up the power in a narrow band around each of the first eight harmonics below the Nyquist
frequency. Each band is wide enough for the peak the window produces, plus 40 cents for tuning,
vibrato and the slightly stretched harmonics of strings.

High notes have fewer harmonics below the Nyquist frequency, which must not make them quieter. The
power found is therefore divided by the power those same harmonics are *expected* to hold, assuming a
typical 9 dB per octave roll-off.

### 3. What was already there

Subtracting the "before" power removes ringing notes and steady noise. Two precautions:

- Older sounds fade, so "before" overstates what remains of them. The subtraction never takes a
  harmonic down by more than 10 dB.
- When the same instrument plays the same key again, the new note replaces the old one instead of
  adding to it. Nothing is subtracted then, or repeated notes would come out far too quiet.

### 4. Shared harmonics

Two notes an octave or a fifth apart put energy at the same frequencies. The transcription tells us
which notes sound together, on any instrument, so we know which harmonics are contested.

The power of a contested harmonic is split between its claimants as if they were equally loud, using
the same expected roll-off. A fundamental that meets another note's fifth harmonic keeps nearly all
of it; two instruments in unison get half each. Notes that were well under way before the onset take no
share: the subtraction has already dealt with them. For a repeated key, where nothing is subtracted,
they do.

### 5. Notes around

The level of a single note carries a few dB of measurement error, while dynamics mostly move by
phrases. So each level is pulled towards the average of its instrument's notes around it: 70% its own,
30% that average. The average is weighted by a Gaussian over onset time with a standard deviation of
half a second, cut off at three of them. Accents get a little softer in exchange for steadier phrases.

### 6. Velocity

The median of these levels becomes velocity 100, the one every note has when nothing is measured, and each dB above or below it is worth 2.5
velocity steps, clamped to 1-127. That slope is fixed: an evenly played part comes out nearly even
instead of being stretched to fill the range. With only a few notes the median means little, so
velocities stay closer to 100. More than about 11 dB above the median, notes reach 127 and stay there.

How loud a velocity sounds is up to whatever plays it. NeuralNote's synth, as General MIDI expects of
one, makes the gain follow the square of the velocity (`InstrumentSynth`), so a note measured
10 dB below the median gets velocity 75 and is played 5 dB below, and one 20 dB below gets 50 and is
played 12 dB below. The differences are smaller than in the recording, though in the same order.

## Drum hits

A drum has no harmonics to follow, but each has its place in the spectrum, and all of them start
abruptly. The idea is the same, with wide bands instead of harmonics and a much shorter window.

```
audio + hits
    │
    │  for each hit, in onset order
    ▼
 1. pick the bands where this drum is heard, away from the others struck with it
 2. subtract "before" from "after"            ──►  the power added in each band
    │
    │  for each drum of the kit
    ▼
 3. compare with its usual power in those bands
 4. map to velocity around the median         ──►  one velocity per hit
```

### 1. Bands

The spectrum is cut into six bands. The General MIDI key tells which ones to read:

| Drums | Read in |
|---|---|
| Kicks | 30-150 Hz |
| Floor and low toms | 30-1000 Hz |
| High toms, congas, bongos, timbales | 150-1000 Hz |
| Snares, side stick, claps | 150-5000 Hz |
| Cowbell, agogos, claves, wood blocks | 400-5000 Hz |
| Hats, tambourine, shakers, triangles | 2.5-16 kHz |
| Cymbals | 1-16 kHz |
| Anything else | 30 Hz-16 kHz |

A kick and a hat on the same beat hardly meet. When drums do overlap, a hit is read only in the bands
that the other drums leave free: a snare struck with a hat is read below 1 kHz. If no band is free, it
is read in all of its own, and marked as shared. Two drums of one row don't avoid each other: both
read the same power.

### 2. Before and after

The windows last 32 ms. "Before" ends 20 ms ahead of the onset, because a window that catches even the
start of an attack would subtract most of the hit from itself. "After" slides from being centred on the
onset to starting 24 ms after it, in steps of 8 ms, and each band keeps its strongest moment. That
leaves room for onsets that are a little early or late.

As for pitched notes, the subtraction never takes a band down by more than 10 dB.

### 3. Compared with itself

The same snare is read in more bands alone than under a hat, so total power would make it louder when
it is alone. Instead, the power found is divided by the median power of that drum's hits in the same
bands.

A shared reading also contains the other drum, so it only says how loud the hit was *at most*. If it
comes out above the drum's usual level, it is brought back to that level: a hat under a loud snare
doesn't become an accent.

### 4. Velocity

Same curve as for pitched notes: 100 at the median, 2.5 steps per dB, more cautious with few hits. Each
drum has its own median, since a kick and a hat share no scale.

There is no smoothing over time. The notes of a phrase swell and fade together, but drum accents
alternate from one hit to the next, and averaging with the hits around would flatten exactly that.

## Why an FFT and not a CQT

A constant-Q transform is great for *finding* pitches, since its bins follow the musical scale. Here
the pitches are known, and all we need is the power around a handful of frequencies. An FFT gives
that directly, a few window lengths cover the low/high trade-off well enough, and JUCE already has one.

## Files

| File | Job |
|---|---|
| `VelocityEstimator` | The public function. Chains the steps, does no maths of its own |
| `NoteTimeline` | Walks the notes, or the drum hits, in onset order and gives each its neighbours in time |
| `NoteLevelMeter` | Pitched steps 1-4: the level of one note, in dB |
| `DrumLevelMeter` | Drum steps 1-2: the power one hit adds in each band |
| `DrumBands` | Which bands each drum is read in, and which it covers. A table, no audio |
| `DrumLevels` | Drum step 3: compares the hits of one drum, in dB. No audio |
| `Harmonics` | Where harmonics lie, how strong they should be, how colliding ones are split. No audio |
| `SpectrumAnalyser` | Power spectra, with a small cache. The only place that uses `juce::dsp::FFT` |
| `OnsetRise` | The subtraction of "before" from "after" both meters use |
| `PhraseSmoothing` | Pitched step 5: steadies the levels of one instrument. No audio |
| `VelocityCurve` | The last step for both: levels to velocities. No audio |
| `Median` | The median, for `VelocityCurve` and `DrumLevels` |

Constants sit at the top of the file that uses them, with their unit and the reason for their value.

## Known limits

- **Quiet notes next to loud ones.** Contested harmonics are split as if the notes were equally loud,
  so a quiet note struck with a loud one an octave, a fifth or a semitone away takes in some of its
  power and reads too loud. An octave above a loud note that is still ringing, the subtraction can
  also take too much, and the quiet note reads too quiet.
- **One roll-off for all timbres.** An instrument far from it gets its contested harmonics split less
  fairly.
- **Lone accents.** A note much louder or quieter than those around it is pulled part of the way
  towards them.
- **Registers.** If an instrument or its recording favours some pitches, those notes read louder. This
  is not corrected, since it can't be told apart from playing them louder.
- **Slow attacks on very short notes.** They end before reaching their full level, and read quiet.
- **Drums under pitched notes.** Drum hits are not taken into account when measuring pitched notes, so
  a loud hit on the same beat can raise a note's level.
- **Pitched notes under drums.** The reverse holds too: a bass note on a kick, or a bright chord on a
  hat, adds to the bands of the drum.
- **Drums that cover each other.** An accent in a shared reading is lost, and a soft hit there can read
  at the usual level. Hats on a backbeat and cymbals struck with a hat are the common cases.
- **Flams and fast rolls.** Hits of one drum closer than about 50 ms fall in the same windows, so
  their levels blur together.
- **The top of the spectrum.** Audio at 16 kHz holds nothing above 8 kHz, where hats and cymbals have
  much of their sound. They are measured on what is below.
- **Notes that can't be measured** (silence, outside the audio, above the Nyquist frequency). Pitched
  ones get velocity 100, drum hits keep their amplitude.
