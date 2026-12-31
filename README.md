# Omnivave for the M-VAVE FM-1

Omnivave by Kevin Henkel — <https://github.com/KevinHenkel/Omnivave> Turns your M-VAVE FM-1 into a chord harp similar to the Suzuki Omnichord. I've added many more chords and notes per chord for jazz soul and gospel type harmonies. This firmware is built to expand the features of Charles Vestal's FoMni <https://github.com/charlesvestal/fm1-fomni> Check out his work for something more true to the original Omnichord. 

The 16 white keys are the strum plate, run a finger across them and they ring out the chord. I recommend scotch tape over the keys to reduce friction. The 11 black keys are the chord buttons. Under the strings, an organ-like chord and a bass hold the harmony, and the Omnivave's ten rhythms can play them in time (auto bass sync).

1 default pattern and 98 user patterns for building songs. 


- **Try it in your browser** (no FM-1 needed): <https://KevinHenkel.github.io/Omnivave/emu/>
- **Install it** (Chrome or Edge, with the FM-1 plugged in): <https://KevinHenkel.github.io/Omnivave/install/>
- **Download the firmware file**: [releases](https://github.com/KevinHenkel/Omnivave/releases)

Install at your own risk, though it's hard to get stuck. The web installer can always put M-VAVE's
firmware back, and an FM-1 that keeps crashing starts in a safe mode.

## Playing

| | |
|---|---|
| White keys | The strum plate. Each key plucks one string of the chord. As on the Omnichord, each group of three keys is root, third and fifth, five groups up, folded into an F#–F window, with one more root on top. Strings that are still ringing keep their notes when you change chords. To have them move to the new chord's notes, as on the Omnichord, set Strings to Follow on the Setup page. |
| Black keys | The chord buttons, F C G, Dm Am, Em G7 E7, D7 Bb and A7 at first; each plays its saved chord. |
| LFO / ENV | The LFO and Envelope pages. |
| PLAY | Starts and stops the rhythm. |
| REC | Turns on SYNC START, so the rhythm waits for your first chord. |
| ARP | Turns on CHORD HOLD, so the chord keeps playing after you let go. Press the same chord button again to stop it. |
| OCT− / OCT+ | Move the strum plate down or up an octave. |
| SELECT | Sets the tempo. |
| ALGORITHM | Picks the rhythm. |
| PRESETS | Transposes, from −6 to +6. |
| KNOB 1–4 | Set the four values on the screen. The pages below list them. |
| SAVE | Saves your chords and settings. Until you save, a dot at the top of the screen shows there are changes, and switching off goes back to what you saved last. |

### The pages

Each page puts four values on KNOB 1–4. Press EDIT to step through the pages.

- The Play page (**HOME**) has Voice 1, Voice 2, Sustain and Chord level.
- The Rhythm page (**SEQ**) has Rhythm, Tempo, Drums level and Auto bass. With Auto bass on, the bass and chord
  play in time with the rhythm.
- The Sound page (**FX**) has Mix, how much of the echo blends in; Time, the delay time; Repeats, how many echoes
  come back, each one darker through a lowpass so they fade; and Width, the stereo spread. The drums stay dry.
- On the Chords page (**SEL**), you can change the chord on any black key. Press the key, then turn Root (KNOB 1)
  and Type (KNOB 2). KNOB 3 and 4 set Transpose and Octave.
- The Setup page (**GLO**) has Tune, MIDI out, Lights and Strings. With Lights on, the keys light up and the unlit
  buttons glow dimly so you can find them. With Keys, only the keys light. Off turns the lights off. Strings sets
  what ringing strings do when you change chords. With Ring, they keep their notes. With Follow, they move to the
  new chord's notes and keep ringing, as on the Omnichord.
- The LFO page (**LFO**) wobbles the sound with a low-frequency oscillator: Shape (KNOB 1) sine, triangle or
  square, Rate (KNOB 2) its speed, Tremolo (KNOB 3) the level wobble and Vibrato (KNOB 4) the pitch wobble of the
  strings. The tremolo comes before the echo, so the echoes wobble with it.
- The Envelope page (**ENV**) shapes the strings' attack: Attack (KNOB 1) swells the sound in (0 is instant, as
  before), Sustain (KNOB 2) is the harp's sustain, and Reverse (KNOB 3) ends each string with a hard cut instead
  of a fade.

**Voice 1** is the Omnichord's shimmering harp, and **Voice 2** is its plain one. Mix them, and
set how long the strings ring with **Sustain**.

### MIDI

MIDI comes in over USB and the TRS jack, and goes out over USB. The FM-1's jack is input only.

- Notes coming in on channel 1 pluck the nearest string.
- Play a chord on a keyboard on channel 2, and it becomes the chord, as if you'd pressed a black key.
- Notes on channel 3 work like the FM-1's own keys, from F3 to G5: a white key's note plucks its string, and a black
  key's note holds its chord button until the note ends. A foot controller can change the chords this way.
- When MIDI clock comes in, the rhythm follows it, along with start and stop. The screen shows EXT for the tempo.
- MIDI out is on by default, and you can turn it off on the Setup page. The strings go out on channel 1, the
  chord on 2, the bass on 3 and the drums on 10. When the rhythm runs on its own tempo, Omnivave also sends clock,
  start and stop.

The drums on channel 10:

| Sound | Note |
|---|---|
| Bass drum | 36 |
| Snare | 38 |
| Closed hat | 42 |
| Ride | 51 |
| Claves | 75 |

### Screen reader

Omnivave tells [FM-1 Screen Reader](https://charlesvestal.github.io/fm1-reader/) what its screen shows, over
USB. You'll hear the page and its knobs, a knob's value as you turn it, the chord you play, play and stop, and
what each button did. Open the page in Chrome with the FM-1 plugged in. It speaks with its own voice, or hands
the text to your computer's screen reader.

## Building and testing

The toolchain is the same as X0X's (see [BUILDING.md](BUILDING.md)):

```
tests/run_tests.sh      # the instrument, the platform pieces, the app in a simulator
./build.sh              # build/omni.fwsc
python3 tools/fm1_install.py build/omni.fwsc     # install it over USB
```

`build/host/omni_host SCRIPT OUTDIR` runs the whole app on a computer from a script
(`tests/scenarios/*.omni`), with audio and screenshots coming out. `web/emu/build.sh` builds the
same code for the browser.

## AI assistance

Omnivave's firmware, browser emulator, and web tools are built with AI
pair-programming — the Qwen4 model, working as the Strata coding agent. Kevin
Henkel designs, directs, and tests the work; the AI writes and refactors the
code under that direction, and every change is tested and released by Kevin.

## Credits

Omnivave is by Kevin Henkel — <https://github.com/KevinHenkel/Omnivave>. It is built off of the FoMni firmware by Charles Vestal
<https://github.com/charlesvestal/fm1-fomni> The rhythms, waves, drum sounds and
envelope shapes come from [Chordian](https://github.com/Jan125/pb.chordian), Jan125's OM-84 emulator (CC0). The
platform (hardware layer, USB, update loader, storage, installer) is [Felucca](https://github.com/hugelton/Felucca)'s
by Leo Kuroshita (Hügelton Instruments), by way of [X0X](https://github.com/charlesvestal/fm1-x0x). GPL-3.0-only;
see [LICENSING.md](LICENSING.md).

Omnichord is a trademark of Suzuki. Omnivave isn't affiliated with or endorsed by Suzuki, M-VAVE or
Hügelton Instruments.
