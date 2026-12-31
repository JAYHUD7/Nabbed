<div align="center">

# Nabbed

**Your best plays, saved quietly and ready to post.**

A simple, light game clipper for Windows. It turns your clips into TikToks and Shorts.

[Download](../../releases/latest) · [Suggest something](../../issues/new?template=idea.yml) · [Report a problem](../../issues/new?template=problem.yml)

**The editors are a work in progress.** I need your feedback on what to change. Yes, Nabbed Studio is a lot like DaVinci Resolve, on purpose, but you can render on your graphics card for free.

![Home, with clips sorted by day and by game](docs/clips.png)

</div>

I wanted to make a game clipper that's simple but actually useful. Nabbed is a **work in progress**, and I'd love your suggestions and feedback. Good or bad, [tell me what you think](../../issues/new?template=idea.yml).

## What it does

- **Saves the last 15, 30 or 60 seconds** when you press a key (Alt + C).
- **Stays out of your game's way.** Nabbed records the game's own window the way Windows built for recording apps, and the video is made on your graphics card's own video chip. In Call of Duty capped at 144 fps, the 1% lows were 117 with no Nabbed and 125 with Nabbed recording, so no measurable difference, even while reading the kill feed.
- **Records whole matches** with Alt + V, and takes full resolution screenshots with Alt + B.
- **Saves big plays by itself.** There are triggers made for 20 competitive games, and you can add your own words for any other game.
- **Finds the good parts.** It listens to the sound, watches the motion and reads the words on screen to find the action, then cuts out the waiting around. In Counter-Strike 2 and Call of Duty it reads the kill feed, so it knows which kills are yours. After you play, your best moments are already cut and waiting, plus a highlights reel.
- **You pick how far it goes.** Tight is only clean cuts, Smooth slows the best moment a little, and Hype adds punch-ins, kill labels and a boom. You can change anything it does.
- **Has a quick editor.** Edit opens a simple screen right in Nabbed, no download. A timeline with your clip as pictures and a lane for text, stickers, sound effects and music: drag a clip's ends to trim, drag parts to reorder, drag text and stickers to change when they show, zoom in for exact cuts. One-click Slow-mo, Zoom punch, Big hit and Replay at the playhead. Speed, fades and volume per part. Vertical, square or wide framing. Ready-made title styles, auto captions, looks, effects, transitions and stickers. Music, sound effects and loudness evened out to -14 LUFS. Export asks where it's going: TikTok, Reels and Shorts, YouTube, Discord under 10 MB, or GIF. Open in Nabbed Studio takes the same edit to the full editor.
- **Nabbed Studio, the full editor.** A separate free app you get from inside Nabbed. A layout like the big editors: your clip library on the left, a source viewer to mark in and out, an inspector on the right and a multi-track timeline. Bring in several clips for a montage. Blade, slip and marker tools. Transitions on any cut, including cross dissolve, wipe, push and whip pan. Title templates with their own looks, fonts and animations. Layers, a facecam corner and sound tracks with keyframes. Color correction with a scope, a mixer where music dips when you talk, and export presets for TikTok, YouTube, Discord and GIF. A Fusion-style node page where each clip gets its own graph: Merge with blend modes, Transform, Background, Text+, rectangle and ellipse masks, every effect as a node, a point tracker, and keyframes with a spline editor.
- **Trims in seconds.** Cut a piece out of any clip without losing quality, or turn it into a GIF. It can also save a video under 10 MB for Discord.
- **Keeps clips tidy.** Search, favorites, renaming, and picking many at once to join or delete. Set a storage limit if you want, and the oldest clips go to the Recycle Bin. Favorites always stay.
- **Works with TikTok.** Finished videos are always H.264, even if you record in AV1.
- **Looks how you want.** Eight themes, including a light one.
- **Writes captions by itself** and lights up each word as it's spoken. It runs on your PC, as an optional 65 MB add-on.
- **Shares to Discord** in one click. It shrinks the clip to fit, copies it and opens Discord, so you just press Ctrl+V in any chat. No setup.
- **Sends videos to your phone.** Scan a QR code and save to your photos, over your own Wi-Fi.
- **Stays out of the way.** No pop-ups while you play, no account, no ads, no watermark.
- **Works with Stream Deck.** The plugin is built in, under Settings.

![The editor with a vertical video](docs/editor.png)

![Choosing a theme](docs/themes.png)

## Install

1. Download **Nabbed.exe** from the [latest release](../../releases/latest).
2. Open it and click **Install Nabbed**.
3. Pick how clips should look and which games you play.

You need 64-bit Windows 10 (version 2004 or newer) or Windows 11.

**Windows will probably warn you** that it doesn't recognize the app. That's because it isn't signed yet. Click **More info**, then **Run anyway**. If you'd rather not trust a download, you can read all the code here and [build it yourself](#build-it-yourself).

## Which games have their own triggers?

| How it knows | Games |
|---|---|
| **The game reports it** | Counter-Strike 2, Dota 2, League of Legends, Rocket League |
| **Reads words on screen** (English only) | Valorant, Fortnite, Call of Duty, Apex Legends, PUBG, Overwatch, Marvel Rivals, Rainbow Six Siege, Battlefield 6, Deadlock, The Finals, Delta Force, EA Sports FC, Street Fighter 6, Tekken 8, Halo Infinite |

Games change their on-screen words often, so some triggers will miss. If one does, [tell me the game and the exact words](../../issues/new?template=problem.yml). It's usually a quick fix.

For Counter-Strike 2, Dota 2 and Rocket League, restart the game once after turning triggers on. Dota 2 also needs `-gamestateintegration` in its Steam launch options.

![Choosing triggers for each game](docs/games.png)

## Is it safe with anti-cheat?

Nabbed is designed to stay away from anything anti-cheat looks for:

- It records the screen the way Windows offers to any app. It doesn't inject into games, read their memory, hook them or install drivers.
- When it spots anti-cheat, it draws nothing over the game and stops reading the keyboard directly.
- For Counter-Strike 2, Dota 2 and Rocket League, it adds or changes one settings file so the game shares live stats, which is the method those games provide. It only does this if you turn their triggers on.

No anti-cheat company has reviewed or approved it, so I can't promise anything on their behalf.

## Privacy

Your clips stay on your PC. There's no account and no tracking. By itself, Nabbed goes online for one thing: once a day it asks GitHub if there's a new version. You can turn that off in Settings, or check yourself with **Check now**.

The first time you make captions, Nabbed downloads the caption add-on from this page. Your sound stays on your PC.

**Share to Discord** copies the clip and opens Discord; nothing is sent until you paste it. If you choose to post straight to one channel in Settings, clips go there only when you click **Share to Discord**, and the link is stored encrypted on your PC.

Sending to your phone works over your own network. The QR code opens [a small page](web/index.html) on GitHub, because phones only let secure pages save to your photos. The video itself goes straight from your PC to your phone, encrypted, and never to GitHub. If that can't connect, the page offers a plain link to your PC instead, which isn't encrypted. The code is random, works only while it's on screen, and only gives access to that one video.

## Where Nabbed is headed

The goal is one app that gets all your clips, makes montages, edits them for you and posts them straight to your socials. A lot of that is already here. These are **plans**, not finished features:

- **Webcam capture.** Off unless you turn it on, from basic webcams up to 4K. The camera is saved separately from the gameplay, so you can change the layout after recording: in a corner, or stacked above the game for vertical video
- **Radeon testing.** Recording already uses whatever hardware encoder your graphics card has, but so far it's only been tested on NVIDIA. Next: proper testing of H.264 and AV1 on AMD Radeon cards
- **More HDR work.** HDR desktops already record correctly as SDR. Next: testing on more HDR screens, then real HDR recording as an option
- **Montages.** Pick some clips, a style and music, and get a finished vertical montage
- **Posting to socials.** Discord sharing works now. Next: TikTok, YouTube and Instagram, once their apps approve it

Each of these has to follow the same anti-cheat rules as above, and has to make no measurable difference to your fps.

## What still needs testing

This is early, and so far it has only really been used on one PC. These are the things I most want to hear about:

- How much it affects your FPS on your PC. It's been measured on one NVIDIA PC so far, where it made no measurable difference
- AMD and Intel graphics cards, and laptops with two graphics chips
- HDR screens. Since 0.16.1, clips with Windows HDR on are saved as normal SDR, without the washed-out look. So far that's only been checked on one LG OLED, with Call of Duty. Screenshots with HDR on haven't been checked yet
- Triggers for the games that read words on screen
- How well auto edit does on real matches. So far it has only been tried on a handful

When something goes wrong, **Settings > Copy log** gives you a short log to paste into your report.

### Got an AMD Radeon card?

I'm looking for Radeon testers, because I only have an NVIDIA card. If you can help, record a short clip and [open a report](../../issues/new?template=problem.yml) with:

- Your graphics card, for example RX 7800 XT or RX 9070 XT
- Your AMD driver version (AMD Software, under System)
- Your log: in Nabbed, **Settings > Copy log**, then paste it in
- Whether the clip looks and plays right, and anything odd you saw: a wrong size, a black screen, stutter or lower fps

## Build it yourself

Nabbed is written in C++ and builds on Linux with mingw-w64:

```bash
sudo apt install g++ mingw-w64 zip cmake ninja-build git
bash b.sh
g++ -std=c++17 tests/logic.cpp -o logic && ./logic
g++ -std=c++17 tests/scan.cpp -o scan && ./scan
```

The app ends up at `out/Nabbed.exe`. Every release here is built from this code by [GitHub Actions](.github/workflows/build.yml).

<details>
<summary>Where things are</summary>

| File | What it does |
|---|---|
| `engine.cpp`, `record.h` | Capture, triggers, saving clips, recordings and screenshots |
| `mux.h`, `trim.h` | Writing MP4 files, trimming and GIFs |
| `store.cpp`, `keep.h` | Favorites and the storage limit |
| `games.h`, `feeds.cpp`, `words.h` | Triggers for each game |
| `cut.h` | What an edit is, automatic edits, beat detection |
| `scan.h`, `feed.h`, `auto.h` | Finding the best parts of a clip and turning them into an edit |
| `sfx.h` | The sound effects, made from scratch |
| `compose.h`, `reel.h` | Drawing, previewing and saving edits |
| `library.cpp`, `shelf.h`, `pages.h`, `view.h`, `editor.h`, `edlayout.h`, `edtracks.h`, `ready.h`, `theme.h` | Everything you see |
| `talk.h`, `talk.cpp`, `caps/` | Captions, and the small program that listens, built from [whisper.cpp](https://github.com/ggml-org/whisper.cpp) |
| `phone.cpp`, `share.cpp`, `setup.cpp` | Phone transfer, Discord, installing, updates |
| `rtc/`, `web/` | The direct connection to a phone, built from [libdatachannel](https://github.com/paullouisageneau/libdatachannel), and the page the QR code opens |
| `deck/` | The Stream Deck plugin |
| `dev/` | Building and testing on Windows with Visual Studio |

</details>

## Helping out

Ideas, bug reports and code are all welcome. For anything big, open an issue first so we can talk it through.

Nabbed was built with a lot of help from Claude, Anthropic's AI.

## License

[GPL-3.0](LICENSE). You can use it, change it and share it. If you share your own version, its code has to be open too.

Icons are from [Lucide](THIRD_PARTY.md). The screenshots show made-up demo games. Nabbed isn't affiliated with any of the games or companies mentioned here.
