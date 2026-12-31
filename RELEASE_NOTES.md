Your 1% lows back.

## Nabbed no longer costs you fps

Older versions grabbed your whole screen, and that alone made Windows pass every game frame through the desktop first. In games with a frame cap, that cost a lot: in Call of Duty capped at 144 fps, the 1% lows dropped from 117 to 70 with Nabbed running.

Nabbed now records the game's own window, the way Windows built for recording apps. Measured in the same matches:

- No Nabbed: 1% lows of 117 fps
- Nabbed 0.16: 70 fps
- **Nabbed 0.17: 125 fps**, the same as with no Nabbed at all

Still no hooks, and nothing is read from the game, so it stays safe with anti-cheat. Recordings come out at a steady 60 fps. If a very old game in true exclusive fullscreen only gives a black picture this way, Nabbed notices and switches back to the old way for that game by itself.

## Also

- On PCs with two graphics chips, Nabbed uses the video encoder on the one your screen is plugged into
- The log names your graphics card and driver, which helps with reports
- If you move the SDR brightness slider while HDR is on, clips follow it

**Windows will probably warn you** the first time, because the app isn't signed yet. Click **More info**, then **Run anyway**.
