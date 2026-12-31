A real editor, and a quick one.

> **Everything in this release is a work in progress.** It works, but I need your feedback on what to change. Tell me what's confusing, what's missing and what breaks: [Suggest something](https://github.com/JAYHUD7/Nabbed/issues/new?template=idea.yml) or [Report a problem](https://github.com/JAYHUD7/Nabbed/issues/new?template=problem.yml).

## Quick editor, right in Nabbed

Click **Edit** on any clip for a simple editor with nothing to download:

- A timeline with your clip as pictures and a lane for text, stickers, sound effects and music
- Drag a clip's ends to trim, drag parts to reorder, zoom in for exact cuts
- One click for **Slow-mo**, **Zoom punch**, **Big hit** (shake, flash and boom) and **Replay**
- Speed, fades and volume for each part
- Vertical, square or wide
- Title styles, auto captions, looks, effects, transitions and stickers
- Music and sound effects, and loudness evened out to -14 LUFS, the level YouTube and TikTok play at
- Export asks where it's going: TikTok, Reels and Shorts, YouTube, Discord under 10 MB, or GIF

## Nabbed Studio, the full editor

A separate free app. Get it from the **Open in Nabbed Studio** button in the quick editor.

Yes, I know it looks and works a lot like DaVinci Resolve. That's on purpose. The difference: **you can use your graphics card to render, for free.** Exports run decode, effects and encode on the graphics card. On an RTX 4090 a 1440p export went from 120 to 292 frames a second.

- Media, Cut, Edit, Fusion, Color and Deliver pages
- **Fusion:** a node graph for every clip. Merge with blend modes, Transform, Background, Text+, rectangle and ellipse masks, every effect as a node, a point tracker and keyframes with a spline editor. Not there yet: tracking backwards, paint, 3D and particles
- **Color:** wheels, curves, nodes, scopes, and copy and paste grades
- **Audio:** even out loudness to the level YouTube, TikTok and others play at
- Smoother playback and timeline pictures that keep up

## Fixed

- Game sound could restart every few seconds when voice chat was left out of clips and no voice chat app was running

**Windows will probably warn you** the first time, because the app isn't signed yet. Click **More info**, then **Run anyway**.
