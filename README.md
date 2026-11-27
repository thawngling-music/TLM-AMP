# TLM AMP  (v0.3)

Vintage amp-head guitar plugin (VST3, AU on macOS, Standalone) built with JUCE 8.
**Archetype Thawng** - R&B / neo-soul tone.

## What's inside
- **6 amp heads** (rotary AMP HEAD selector, each with its own faceplate colours): Clean Glass, Warm Velvet, Smooth Crunch,
  **Pearl Clean**, **Plexi Drive**, **Crimson Gain**. Other controls: Input, Gain, Bass, Mid, Treble, Presence, Output, Power switch + pilot lamp.
- **6 pedals**, each with footswitch + LED: Noise Gate, Overdrive, Compressor, Chorus, Delay, Reverb.
- **Tuner** (TUNER button): chromatic, A4 adjustable, output is muted while it is on.
- **STEREO / MONO** button. Mono: one channel all the way, sent to both outputs. Stereo: the guitar is mono up to the effects,
  then true-stereo chorus, a stereo delay (L = T, R = 3/4 T) and stereo reverb create the width.
- **Presets**: 14 "Thawng ..." R&B / neo-soul presets + the 3 original voicings. Change knobs, then SAVE (overwrite) or SAVE AS (new name);
  DELETE moves a user preset to the Trash. User presets live in `~/Library/Application Support/TLM AMP/Presets` (`.tlmpreset` files).
- **NAM**: LOAD NAM (or drag a `.nam` file onto the window). A loaded model replaces the built-in preamp/cab; tone stack, pedals and Output still apply.
  X clears it. The model path is saved in presets and DAW sessions.

## Signal chain
Input -> (L+R summed to mono) -> Gate -> Drive -> Compressor -> Amp head (NAM model, or built-in tube preamp + cab filter)
-> Tone stack -> Chorus -> Delay -> Reverb -> Output (mono or stereo)

## Build (macOS)
Needs Xcode command-line tools and CMake (`brew install cmake`).

    ./build_mac.sh

JUCE and the Neural Amp Modeler core are downloaded automatically on first configure (a few hundred MB, needs internet).

Plugin name, manufacturer code and parameter IDs are unchanged from v0.1, so existing DAW projects keep working.
Note: NAM models should be played at the sample rate they were trained at (usually 48 kHz); there is no resampler yet.
