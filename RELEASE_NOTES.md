Nabbed no longer costs you frames.

## Lighter on your games

Nabbed used to ask Windows to put its recording ahead of your game on the graphics card. That kept every recorded frame on time, but it slowed the game down to do it.

Measured in Call of Duty on an RTX 4090 at 240 fps:

| | FPS | 1% lows |
|---|---|---|
| Nabbed off | 240 | 213 |
| Nabbed 0.13.0 | 196 | 112 |
| **Nabbed 0.13.1** | **240** | **213** |

- **No measurable FPS cost** while recording at 1440p, 72 fps, AV1, with kill feed reading on
- **Clips stay smooth** even when the game keeps the graphics card at 100%. In Cyberpunk 2077 with the graphics card at 99%, a 15 second clip had 3 repeated frames out of 1,113
- Nothing to change. It's on as soon as you update

If your FPS drops while Nabbed is running, please [report it](https://github.com/JAYHUD7/Nabbed/issues/new?template=problem.yml) with your graphics card and **Settings > Copy log**.

**Windows will probably warn you** the first time, because the app isn't signed yet. Click **More info**, then **Run anyway**.
