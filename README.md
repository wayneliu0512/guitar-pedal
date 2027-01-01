# Guitar pedal: Omni Drive and Brit 800

Two standalone macOS apps that process a guitar in real time through an audio interface.

- **Omni Drive**: an overdrive and reverb pedal that goes in front of a real guitar amp. See [pedal/README.md](pedal/README.md).
- **Brit 800**: a guitar amp simulator that models the whole amp circuit and the cabinet. Described below. Its interface is in Traditional Chinese; the button names are given in brackets.

## Build (Mac)
Needs the Command Line Tools and cmake. Run `./build_mac.command`. The first run downloads JUCE 9.0.7. Both apps end up in `dist/`.

# Brit 800: real-time guitar amp simulator

The guitar signal comes in from the audio interface, goes through a simulation of the amp circuit and cabinet, and goes back out through the interface.

| Name in the app | Based on | Character | Knobs |
|---|---|---|---|
| Brit 800 | Marshall JCM800 2203, 100 W, 4×EL34 | Classic British rock | Presence, Bass, Middle, Treble, Master, Pre-amp |
| Deluxe 22 | Fender Deluxe Reverb AB763 (Vibrato channel, without reverb and tremolo), 2×6V6 | Clean and round | Volume, Treble, Bass |
| Top Boost 30 | Vox AC30 Top Boost, 4×EL84 | Bright, chiming highs | Volume, Treble, Bass, Cut |
| Dual Recto | Mesa/Boogie Dual Rectifier, red channel, Modern, 4×6L6, silicon rectifier | Heavy high gain | Master, Presence, Bass, Mid, Treble, Gain |

The real Deluxe and AC30 have no master volume, so they break up as you turn the volume up. Set loudness with the output volume control (輸出音量). Each amp remembers its own knobs, output volume and cabinet.

## Reverb
| Type | Method | Length |
|---|---|---|
| Spring | Dispersive delay loops for three springs, mono, with a bouncy feel | 0.8–4.5 s |
| Plate | Dattorro (JAES 1997) reverb tank, stereo | 0.5–5 s |
| Hall | Early reflections plus a 16-line feedback delay network, stereo | 1–8 s |

All four amps can use the reverb, which sits after the cabinet. The dry signal is output directly and the reverb is added to it, so it adds no latency. Mix and length are remembered per type. These are algorithmic reverbs, not copies of specific units.

## Use
1. Plug the guitar into the D.I. jack of the iD4. Start with the gain at minimum (there, 12 dBu = 0 dBFS, and input trim (輸入微調) at 0 dB is closest to the input voltage of the real amp). If you raise the interface gain by X dB, set the input trim to −X dB.
2. Turn the iD4 monitor mix to the computer (DAW) side so that you do not also hear the unprocessed guitar.
3. Open `dist/Brit 800.app`, allow microphone access and press start (開始發聲).
4. The default is 48 kHz with a 32-sample buffer. If you hear crackles, raise the buffer to 64 in audio setup (音訊設定).
5. Measure latency (測量延遲): connect Line Out 1 back to the D.I. jack with a cable to measure the real round-trip latency.

## Code layout
| File | Contents |
|---|---|
| `dsp/Amps.h` | Component values and wiring of the four amps: preamp, tone stack, phase inverter, power tubes, output transformer, speaker load, negative feedback, supply sag |
| `dsp/Nodal.h` | Nonlinear circuit solver (trapezoidal integration + Newton) |
| `dsp/Tubes.h` | Tube equations for the 12AX7 (Dempwolf & Zölzer, DAFx-11) and for the power tubes and 12AT7 (Koren) |
| `dsp/Oversampler.h` / `Cabinet.h` | Low-latency oversampling / zero-latency cabinet convolution |
| `dsp/Reverb.h` | Spring, Plate and Hall reverb |
| `dsp/Engine.h` | Signal chain, noise gate, knob smoothing, protection |
| `app/Main.cpp` | Interface and audio device |
| `tests/` | Stability and performance tests, ngspice comparison, demo renderers |

## Accuracy
- Sources for the wiring and values: the 2203 follows the original Marshall schematic; the Deluxe Reverb follows the Fender AB763 schematic; the AC30 follows Vox schematics OS/065 and OS/010; the Dual Rectifier follows redrawn schematics in circulation and is less certain than the other three.
- `tests/spice_compare.py` (2203) and `tests/spice_amps.py` (the other three) run the same circuits from separately written ngspice netlists and compare them sample by sample in 15 cases. The error of the waveform at the speaker is below −36 dB in every case. This shows that the solver is right, not that the component models match a real amp exactly.
- `tests/op_check.cpp` compares the idle voltages with those marked on the schematics, and lists the power and processing load of each amp. Some Deluxe voltages are about 5 to 15% above the schematic. The AC30 puts out about 40 W (rated 30 W; this figure is after breakup).
- `tests/spec_check.cpp` compares with the 1981 Marshall spec sheet: about 165 W at 10% distortion (spec 170 W); about 6% distortion at 115 W (spec 4%); Middle 9.5 dB (9.5), Treble 31 dB (35), Bass 16 dB (15), Presence 7.2 dB (6); sensitivity with everything up 0.23 mV (0.15). The range of each knob depends on the other knobs and the spec sheet does not give the conditions, so the closest ones were used.
- Parts that the schematics do not specify (output transformer, speaker impedance, supply resistance, bias) use typical values. The cabinets are synthesized responses. Nothing has been compared with recordings of real amps yet.

# License
The apps use JUCE (AGPLv3 / commercial dual license). Personal use is fine. To distribute the apps, you must publish the source under AGPLv3 or get a JUCE license. The pedal lettering comes from OFL fonts; their licenses are in `assets/`. Brands and model names are trademarks of their owners, and these apps are not affiliated with them.
