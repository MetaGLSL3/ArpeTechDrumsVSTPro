# ArpeTechDrumsVST Pro: User Manual

ArpeTechDrumsVST Pro is a 16-pad drum machine for techno and trance, available as a VST3 instrument and as a standalone application for Windows x64.

![Main window](images/main_window.png)

Every control shows a short description when the pointer rests on it. The window can be resized from 75 % to 200 % by dragging its lower right corner.

## Header

| Control | Action |
|---|---|
| Left and right arrows | Load the previous or next preset |
| Preset name | Open the preset browser |
| Disk and folder buttons | Open the preset browser, to save or to load |
| Play | Start the sequencer |
| Stop | Stop the sequencer. Press it again while stopped to silence all sound |
| BPM | Tempo, 60 to 200 |
| Swing | Delays every second step, 50 % (straight) to 75 % |
| Sync | Follow the transport and tempo of the host. On by default in a DAW, off in the standalone application |
| Level meter and CPU | Output level and processor load |
| Information button | Version, license and notices |

## Pads

The 16 pads are laid out like a hardware drum machine, with pad 1 at the lower left: Kick, Rim, Snare, Clap, Sub, Low Tom, Closed Hat, High Tom, Perc 1, Perc 2, Open Hat, Perc 3, Ride, Crash, FX 1 and FX 2.

- Click a pad to play and select it. Clicking higher on the pad plays softer, clicking lower plays harder.
- Drop a WAV, AIFF or FLAC file (30 seconds at most) on a pad to load it.
- Right-click a pad: **Replace with a file**, **Random sound in category**, **Copy pad**, **Paste pad**, **Reset pad**.

The Closed Hat and Open Hat share choke group 1: one cuts the other.

## Sound selection

| Control | Action |
|---|---|
| Waveform | Shape of the sound on the selected pad |
| Category, family, sound | Choose one of the 1200 factory sounds: 12 categories of 10 families of 10 sounds |
| Search sounds | Type part of a name, then press Return to load the first match |
| Previous and next arrows | Step through the library |
| Play button | Audition the pad |
| Folder button | Load your own file. A preset or project stores its path, so keep the file where it is |
| Dice button | Pick a random sound in the pad's category |
| Lock | Keep this pad when Smart Kit changes the kit |
| Smart Kit | Choose new sounds for all unlocked pads within the current style, and tune the Sub to the Kick |

The complete list of factory sounds is in [SoundList.md](SoundList.md).

## Pad settings

The four tabs edit the selected pad.

### Sample

| Control | Range | Action |
|---|---|---|
| Tune | -24 to +24 semitones | Pitch |
| Fine | -100 to +100 cents | Fine pitch |
| Start | 0 to 90 % | Playback start point |
| Reverse | on or off | Play backwards |
| Velocity | 0 to 100 % | How much velocity changes the volume |
| Choke | 0 to 8 | Pads in the same group cut each other. 0 is no group |

### Envelope

| Control | Range | Action |
|---|---|---|
| Attack | 0 to 500 ms | Fade in |
| Hold | 0 to 2000 ms | Time at full level |
| Decay | 5 to 8000 ms | Fade out |
| Level | -60 to +6 dB | Pad volume |
| Pan | -100 to +100 | Stereo position |

### Filter

| Control | Range | Action |
|---|---|---|
| Type | Off, LP, HP, BP | Low pass, high pass or band pass |
| Cutoff | 20 Hz to 20 kHz | Filter frequency |
| Resonance | 0.5 to 12 | Emphasis at the cutoff |
| Drive | 0 to 100 % | Saturation |
| Crush | 0 to 100 % | Bit and sample rate reduction |

### Sends

| Control | Range | Action |
|---|---|---|
| Delay, Reverb, Rumble | 0 to 100 % | Amount sent to each effect |
| Duck | 0 to 100 % | How much the Kick pushes this pad down |
| Output | Main, Aux 1 to Aux 8 | Output of the pad. A disabled aux output falls back to Main |
| Mute, Solo | on or off | Silence the pad, or hear only soloed pads |

## Pattern bar

| Control | Action |
|---|---|
| Steps, Mixer, Effects, Song, Visual | Choose the lower view |
| Drag MIDI | Drag onto a DAW track to drop a MIDI clip, or click to save a MIDI file. It exports the current pattern, or the whole song when Song mode is on |
| Pattern | One of 16 patterns, A to P. While playing, the change happens at the next bar |
| Fill | Enables the steps whose condition is **Fill** |
| Humanize | Adds small random variations of timing and velocity |
| MIDI | **Send sequencer notes to MIDI out**, and **MIDI learn** |

### MIDI learn

1. Click **MIDI** and choose **MIDI learn**. The button reads **Move...**.
2. Move the control you want to map. The button reads **Send CC**.
3. Move a knob or fader on your controller. The mapping is saved with the project.

Any parameter can be mapped. Learning again with the same controller replaces its mapping.

## Steps view

Each pad has its own track of up to 64 steps. Click a track name or a step to select the track.

| Control | Action |
|---|---|
| Grid | Click or drag to add and remove steps |
| 1, 2, 3, 4 | Show steps 1-16, 17-32, 33-48 or 49-64 |
| Lane selector and lower lane | Drag to set the velocity or the probability of each step |
| Length | Number of steps of the track. Tracks of different lengths create polyrhythms |
| Rate | 1/8, 1/16, 1/16T or 1/32 |
| Direction | Forward, Reverse, Ping-pong or Random |
| Mute, Solo | For this track in this pattern |
| Clear | Erase the track |
| < and > | Rotate the track left or right |
| x2 | Double the track |
| Random | Fill the track at random |
| Hits and Euclid | Spread the chosen number of hits evenly over the track |
| Undo and redo | Revert or reapply edits |

Settings of the selected step:

| Control | Action |
|---|---|
| Velocity | 1 to 127 |
| Probability | Chance that the step plays |
| Timing | Shift the step earlier or later |
| Ratchet | 1 to 8 repeats within the step |
| Condition | Always, 1 of 2, 2 of 2, 1 of 4, 4 of 4, Fill, Not fill |
| Accent | Play the step louder |
| Pitch, Decay, Cutoff, Pan, Start | Parameter locks: a value used by this step only |

## Mixer view

![Mixer view](images/mixer.png)

One strip per pad with **Pan**, **Level**, **Mute**, **Solo** and a meter, plus the **Master** volume and output meter.

## Effects view

![Effects view](images/effects.png)

| Section | Controls |
|---|---|
| Delay | Time (note value synced to the tempo), Feedback |
| Reverb | Size, Damping |
| Rumble | Amount, Tone, Duck release (recovery time after each Kick) |
| Master | EQ low, mid and high, Glue (compression), Saturation, Volume |

## Song view

![Song view](images/song.png)

A song is a list of up to 64 entries. **Add**, **Remove**, **Up** and **Down** edit the list; each entry has a pattern and 1 to 16 repeats. Turn **Song mode** on to play the list.

## Visual view

![Visual view](images/visual.png)

A tunnel that reacts to the music. It needs OpenGL 3.2; without it the view reads "Visual engine unavailable" and everything else keeps working.

## Preset browser

![Preset browser](images/browser.png)

| Control | Action |
|---|---|
| Search presets | Match words against names, styles and tags |
| Style filter | Show one of the 20 styles |
| Favourites | Show favourites only |
| Load scope | **Everything**, **Sound only** (keep your patterns) or **Patterns only** (keep your sounds) |
| Load, double-click or Return | Load the selected preset |
| Toggle favourite | Mark or unmark the preset |
| Preset name, Style, Tags, Save | Save your own preset to `Documents\ArpeTechDrumsVST Pro\Presets` |
| Init preset | Start from an empty preset |
| Close | Return to the instrument |

## Keyboard shortcuts

| Key | Action |
|---|---|
| 1 to 8, Q to I | Play pads 1 to 16 (QWERTY positions) |
| Space | Play or stop |
| Up, Down | Select the pad |
| Left, Right | Previous or next preset |
| Ctrl+Z, Ctrl+Y | Undo, redo |

In the step grid, the arrows move the cursor, Return toggles a step and Delete clears it.

## MIDI

- Notes 36 to 51 play pads 1 to 16.
- Notes 60 to 75 select patterns A to P.
- MIDI out sends sequencer notes on channel 1, using notes 36 to 51. It is off by default.

## Standalone application

![Standalone application](images/standalone.png)

| Control | Action |
|---|---|
| Tap tempo | Click on the beat to set the tempo |
| Audio and MIDI | Driver (ASIO, Windows Audio, DirectSound), device, sample rate, buffer size, output pairs, driver control panel, MIDI devices |
| Clock in | Follow the MIDI clock of an input (24 pulses per quarter note) |
| Clock out | Send MIDI clock to the MIDI output |
| Export audio | Render the pattern loop or the song to 24-bit WAV at 44.1, 48 or 96 kHz, as a full mix or as one file per output |

Choose an ASIO driver for the lowest latency. The main output and the eight aux outputs follow the stereo pairs you enable. The last session is restored at start, and loading a preset asks for confirmation if you have unsaved changes.

## Files

| Content | Location |
|---|---|
| Factory sounds and presets | `%PROGRAMDATA%\MetaGLSL\ArpeTechDrumsVST Pro` |
| Your presets | `Documents\ArpeTechDrumsVST Pro\Presets` |

---

ASIO is a trademark of Steinberg Media Technologies GmbH, registered in Europe and other countries.

VST is a registered trademark of Steinberg Media Technologies GmbH.

Copyright (c) 2026 Patrick JAILLET - MetaGLSL
