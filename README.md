# TLM AMP  (v0.2)

Vintage amp-head guitar plugin (VST3, AU on macOS, Standalone) built with JUCE 8.
**Archetype Thawng** - R&B / neo-soul tone.

## What's inside
- Amp head: Input, Gain, Bass, Mid, Treble, Presence, Output, 3-way Voicing (Clean / Warm / Crunch), Power switch + pilot lamp
- Pedalboard: Overdrive (drive pedal), Sustain (comp), Chorus, Echo (delay), Reverb - each with its own footswitch + LED
- Presets: 7 factory presets + your own. Change knobs, then SAVE (overwrite) or SAVE AS (new name). DELETE moves a user preset to the Trash.
  User presets live in `~/Library/Application Support/TLM AMP/Presets` (macOS) as `.tlmpreset` files - copy them to share.
- NAM: LOAD NAM (or drag a `.nam` file onto the window). When a model is loaded it replaces the built-in preamp/cab;
  Bass/Mid/Treble/Presence, the pedals and the Output knob still apply. X clears it. The model path is saved in presets and DAW sessions.

## Signal chain
Input -> Drive pedal -> Comp pedal -> Amp (NAM model, or built-in tube preamp + cab filter) -> Tone stack
-> Chorus -> Delay -> Reverb -> Output

## Build (macOS)
Needs Xcode command-line tools and CMake (`brew install cmake`).

    ./build_mac.sh

JUCE and the Neural Amp Modeler core are downloaded automatically on first configure (a few hundred MB, needs internet).

Plugin name, manufacturer code and parameter IDs are unchanged from v0.1, so existing DAW projects keep working.
Note: NAM models should be played at the sample rate they were trained at (usually 48 kHz); there is no resampler yet.
