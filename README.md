# ScratchDeck

A very simple vinyl scratch plugin. Put it on an audio track, play the track, and scratch it with the mouse on one big horizontal strip. Record the output to another track (or record the movement as automation).

## How it works
ScratchDeck keeps the last 30 seconds of the track in memory, like a record under your hand. The big strip shows that audio around the play head (the gold line), and the waveform moves with the record.

- **Left-drag** on the strip = your hand on the record. Drag left to pull it back, right to push it forward. Faster drags sound faster and higher. Holding still stops the sound.
- **Hold the right mouse button** = cut (the crossfader). It never interrupts the left-hand scratch, so you can chirp and transform while you drag.
- **Brake** (hold): the record slows down to a stop. **Spin Back** (hold): the record is thrown backwards and fades out.
- You can't push past "now" (the track hasn't played that part yet), so you pull back first, then push forward, just like on a turntable.

## Controls
| Control | What it does |
|---|---|
| Sweep Length | How much audio one full width of the strip covers: 1/16 beat to 1 bar, synced to the project tempo, or **Free** |
| Free Length | Used when Sweep Length is *Free*: any length from 20 ms to 4 s |
| When You Let Go | **Snap back to live**: stays in sync with your song. **Keep playing (vinyl)**: carries on from where you left it, so the audio ends up late, like a real turntable |
| Right Button | **Right-click mutes** (normal), or **Right-click opens**: silent while you scratch, sound only while you hold the right button (transformer style) |
| Smoothing | How much your mouse movement is smoothed. Lower = tighter and grittier, higher = rounder |
| Brake Time / Spin Time | How long the brake and spin-back take |
| Motor Start | How quickly the record gets back up to speed after you let go in vinyl mode or after a brake |
| Output | Output level |
| Resync | Jumps back in time with the track after "Keep playing" has left you behind (lit when you're behind) |

The top strip shows the last few seconds of the track. When you are behind the track, the shaded part shows by how much.

## Automation
Every control is automatable: *Scratch Position*, *Hand On Record*, *Cut*, *Brake* and *Spin Back*. Arm the track's automation (Write/Latch), scratch, and the whole performance is recorded as envelopes you can fix and replay.

## Build
GitHub Actions builds the Windows VST3 on every push: **Actions → latest run → ScratchDeck-VST3-Windows**. Copy `ScratchDeck.vst3` to `C:\Program Files\Common Files\VST3`. It is also published as the "latest" release for PluginUpdater.
