# Lively Sound Bank (AU + VST3 instrument, Mac)

A MIDI instrument that plays your own raw audio files. Load a sound, play it from the piano roll, and shape it
(envelope, glide, sub layer, distortion, tone) without the sample deck re-processing the audio.
With ENVELOPE set to OFF the sound plays bit-for-bit as recorded.

* SOUNDS button: library with banks (Keys, Pads, Drums, Leads, 808s to start, make your own with + CREATE BANK).
  IMPORT copies files into the library (originals untouched). You can also drop audio files onto the window.
* START POINT strip: drag the pink marker to skip silence at the start of a file (AUTO finds the first hit).
* PLAYBACK previews the loaded sound at its root pitch. ROOT NOTE = the key that plays the original pitch.
* Library folder: ~/Library/Application Support/LivelySoundBank/Sounds

Build: push to GitHub, open Actions, run "Build Lively Sound Bank", download artifact LivelySoundBank-macOS.
Built with JUCE (AGPL / commercial licence).
