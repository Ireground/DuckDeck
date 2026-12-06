# DuckDeck

Sidechain-style volume ducking with a shape you move by dragging, in the spirit of Kickstart 2. It changes only the volume: when it isn't ducking, the sound passes through bit-for-bit untouched.

## The graph
- **Drag the highlighted zone** left or right to move the part where the level comes back up. The flat parts before and after stretch to fit.
- **Drag a zone edge** to stretch or squeeze it, so the comeback gets softer or steeper.
- Hold **Shift** while dragging for fine moves. **Double-click** the zone, or click the **reset** button (bottom right), to put it back to the shape's default.
- The solid blue line is the shape. With Mix under 100 %, a dashed line shows the real level.
- Behind the curve you see the last cycle of this track's sound (blue) and, in Audio mode, of the sidechain (gold). Use it to line the zone up with your kick.

## Shapes
16 built-in shapes, plus **4 of your own** (gold, on the right):
- Select one of your slots, click **DRAW**, then click and drag on the graph to draw. **SMOOTH** rounds it off, **RESET** starts over. Click **DRAW** again when you're done.
- **Right-click** one of your slots → *Copy the current curve here* to start from any shape, zone moves included.
- Your shapes are saved with the project and in preset files.

## Triggers
| Mode | What starts a duck |
|---|---|
| **SYNC** | REAPER's playback. Repeats on the division (1/16 to 1/1, straight, dotted or triplet). Nothing happens while playback is stopped. |
| **MIDI** | Every MIDI note on this track. |
| **AUDIO** | The sidechain, on this track's channels 3/4. **THRESHOLD** sets how loud it must get. The light flashes on every trigger. |

In MIDI and Audio modes, **LENGTH** follows the division (**TEMPO**) or a fixed time (**MS**, 10 to 2000 ms).

### Audio mode in REAPER
1. On the bass (or pad) track, click **Route** and set *Track channels: 4*.
2. On the kick track, click **Route** → add a send to the bass track with *Audio: 1/2 → 3/4*.
3. On DuckDeck, choose **AUDIO**.

## Left side
- **MIX**: how deep the duck goes (100 % = full silence at the bottom of the curve). *MAX DUCK* shows it in dB. The meter shows how much it's ducking right now.
- **BAND**: only duck below the **DUCK BELOW** frequency, for example to duck a bass's sub but keep its top. It uses a gentle 12 dB/octave split and adds no latency. At rest the sound stays exactly the same.
- **LISTEN**: hear only what is being taken away. Handy for setting DUCK BELOW.

**SAVE / LOAD** at the top save and open `.duckdeck` preset files anywhere you like.

## Build
GitHub Actions builds the Windows VST3 on every push: **Actions → latest run → DuckDeck-VST3-Windows**. Copy `DuckDeck.vst3` to `C:\Program Files\Common Files\VST3`.
