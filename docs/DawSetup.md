# ArpeTechDrumsVST Pro: DAW Setup

## Installation

The installer puts the plug-in in `C:\Program Files\Common Files\VST3`. If your DAW does not list it, rescan the VST3 folder. Load it on an instrument track.

## Multiple outputs

The plug-in offers a stereo **Main** output and eight stereo outputs, **Aux 1** to **Aux 8**.

1. Enable the extra outputs of the plug-in in your DAW. Depending on the DAW this is called activating outputs, multi-out or routing.
2. Create one mixer or audio track for each output you enabled.
3. In the plug-in, select a pad, open the **Sends** tab and set **Output** to the aux you want.

A pad routed to a disabled output plays on Main. The delay, reverb, rumble and master processing are on the Main output.

## MIDI out

1. In the plug-in, click **MIDI** in the pattern bar and tick **Send sequencer notes to MIDI out**.
2. In your DAW, set the input of another instrument or MIDI track to the MIDI output of ArpeTechDrumsVST Pro.

Notes are sent on channel 1: 36 for pad 1 up to 51 for pad 16. Some DAWs do not route MIDI coming from a VST3 instrument. In that case use **Drag MIDI** to drop the pattern as a clip on a track.

## Host sync

**Sync** in the header is on by default. The sequencer then starts, stops and follows the position and tempo of the DAW, including loops and jumps.

Turn **Sync** off to use the plug-in's own **Play**, **Stop** and **BPM**.

## Playing from MIDI clips

Notes 36 to 51 play the pads and notes 60 to 75 select patterns A to P. To play only from your own clips, turn **Sync** off and leave the sequencer stopped.

## Automation

All pad and global settings are exposed as parameters. The second sample layer, the patterns and the song are saved with the project but are not automatable.

---

VST is a registered trademark of Steinberg Media Technologies GmbH.

Copyright (c) 2026 Patrick JAILLET - MetaGLSL
