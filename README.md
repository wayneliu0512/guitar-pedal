<p align="center">
  <img src="assets/icon.png" width="160" alt="Omni Drive app icon: a knob above a glowing waveform">
</p>

<h1 align="center">Omni Drive</h1>

<p align="center">A real-time overdrive and reverb pedal for macOS that goes in front of a real guitar amp.</p>

<p align="center">
  <img src="docs/preview.png" width="900" alt="Omni Drive: a teal dual pedal with Drive, Tone, Level, Mix and Length knobs, two footswitches and a power toggle">
</p>

Omni Drive runs on a MacBook with an audio interface. It was built for an Audient iD4 MK2 into a Vox AC4.

Signal: guitar → iD4 D.I. → MacBook (Omni Drive) → iD4 Line Out 1 → guitar input of the AC4.
It does overdrive and reverb only. There is no amp or cabinet simulation, because the real AC4 does that part.

## Build (Mac)
Needs the Command Line Tools and cmake. Run `./build_mac.command`. The first run downloads JUCE 9.0.7. The app ends up in `dist/Omni Drive.app`. Allow microphone access when macOS asks, because that is how the app receives the guitar.

## Wiring
- Cable: iD4 rear Line Out 1 (left) → AC4 INPUT. A passive re-amp box in between is recommended. It has an isolation transformer, turns the balanced line signal into the level and high impedance of a guitar, and breaks the ground loop that causes hum. Audient also recommends one for re-amping.
- To try it first, a plain TS cable works. The iD4 reaches 12 dBu at full scale (about 4.4 V peak), which is more than a guitar, but the app limits its output to 2.5 V by default. The main risk is a sudden loud sound, not a damaged amp.
- Connect to the INPUT of the AC4 only. Never connect the AC4 speaker output to the iD4, and never switch the AC4 on without a speaker connected.
- If your AC4 has a power attenuator (the AC4TV, for example), the low setting makes tube breakup easier to reach at home.
- If it hums, first unplug the MacBook charger and run on battery. If the hum goes away it is a ground loop, which a re-amp box fixes.
- System sounds also go through the iD4 into the AC4. Set the output to the MacBook speakers in System Settings > Sound.

## First use
1. Turn the AC4 volume to 0. Set the iD4 D.I. gain to minimum and the monitor mix to the computer (DAW) side.
2. Leave the guitar and the AC4 unplugged. Plug one end of a cable into Line Out 1 on the back of the iD4 and the other end into the D.I. jack on the front, and turn the big volume knob to maximum. Press H to open the control tray, then press "Calibrate + latency" in Settings. The app measures the real round-trip latency and sets the level so that, with the drive off, it matches a guitar plugged straight in. Do not use this with a re-amp box. Use the knob on the re-amp box instead, and set it so that the sound with the drive off is as loud as plugging straight in.
3. Unplug the cable from the D.I. jack first (otherwise it feeds back when the sound comes on). Reconnect the AC4 and the guitar, flip the POWER toggle on the pedal up, then slowly raise the AC4 volume.

The default is 96 kHz with a 32-sample buffer. If you hear crackles, raise the buffer to 64.

## Overdrive: SL Drive
The Xotic SL Drive, built part by part from the Aion FX traced schematic v1.1 (2023-11-27). The selector on the left gives the four factory-recommended settings of the DIP switches inside the original: Super Bass, Lead / Bass, Super Lead and Super Lead+. The op-amp marking on the original is sanded off, so this uses a JRC4558 (the guess made by Aion FX). The output JFET follower is treated as unity gain.

The volume rises clearly as DRIVE goes from 0 to 2. That is how the original circuit behaves, so set DRIVE first, then the volume with LEVEL. LEVEL 5 is about as loud as the dry guitar, and it can add up to 20 dB more to push the AC4 into breakup.

The drive footswitch (Space) turns off only the drive. The reverb keeps working.

## Reverb
Spring, Plate and Hall, in `dsp/Reverb.h`. The reverb comes after the drive and is mixed in parallel, so the dry signal is not delayed. The AC4 is mono, so left and right are summed. Mix and length are remembered per type.

The reverb sits in front of the AC4. When the AC4 itself is breaking up, it compresses and distorts the reverb tail too, which makes it muddy. For a clear reverb, keep the AC4 clean and let the SL Drive do the distortion.

## Interface
- Normally only the pedal is visible. The control tray at the bottom (Presets, meters, Settings, Full screen) opens with H, or with the small arrow that appears when the mouse moves. Messages that need your attention appear briefly at the bottom.
- POWER toggle: up for sound, down for mute. The app always starts muted.
- Keys: Space drive, R reverb, M power, H control tray, F full screen, Esc close or leave.
- `app/PedalArt.h` draws the table, enclosure, knobs and footswitches with per-pixel lighting and no image files. The layout uses a 960×664 coordinate system that `Stage` scales, and the table fills the window.
- `app/Lettering.h` holds the outlines of the panel lettering (Racing Sans One and Barlow Semi Condensed; the OFL licenses are in `assets/`).
- `assets/icon.png` is the app icon, made by `tools/icon.cpp` (configure with `-DBUILD_ICON_TOOL=ON` and build `make_icon`).

## Checks
- `tests/drive_test.cpp`: stability, aliasing, reverb, loudness, latency and the output voltage limit. The processing itself adds 0.05 ms at 96 kHz.
- `tests/drive_spice.py`: runs the same circuit in ngspice. The waveform error is below −75 dB in all 16 cases. This shows that the solver is right, not that it matches any particular real pedal.
- `tests/drive_demo.cpp`: renders demos with the AC30 model standing in for the AC4.
- Not done yet: the measured latency through the iD4, and how it sounds into a real AC4.

## License
Omni Drive uses JUCE (AGPLv3 / commercial dual license). Personal use is fine. To distribute the app, you must publish the source under AGPLv3 or get a JUCE license. The pedal lettering comes from OFL fonts; their licenses are in `assets/`. Brands and model names are trademarks of their owners, and this app is not affiliated with them.
