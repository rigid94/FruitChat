# FruitChat

<img src="icon.png" width="128" alt="FruitChat icon">

Twitch on the GTA VI phone: a channel's live video with its chat under it, and a toast in the game when somebody subscribes, cheers, raids or says your name. No Twitch account is needed. For a jailbroken PS5 with [FruitBasket](https://github.com/hadobedo/FruitBasket) 0.3.0 or later. It is not made by or connected to Twitch.

## On the phone

<img src="screenshot.jpg" alt="FruitChat on the phone in GTA VI: Tfue's live stream with the chat under it">

Clip from Tfue's stream: ["FruitChat shoutout"](https://www.twitch.tv/tfue/clip/AmazonianAltruisticHareSSSsss-jOffMu5S2Gs1o0Rm)

<a href="https://www.twitch.tv/tfue/clip/AmazonianAltruisticHareSSSsss-jOffMu5S2Gs1o0Rm"><img src="https://static-cdn.jtvnw.net/twitch-video-assets/twitch-vap-video-assets-prod-us-west-2/abadbd17-e01e-43f7-bcb7-029945763e3b/landscape/thumb/thumb-0000000000-1280x720.jpg" width="480" alt="Watch the clip on Twitch"></a>

## What it does

- Shows names in their own colors, emotes as still pictures, emoji, and small badges for the broadcaster, moderators, VIPs, subscribers and verified channels.
- Plays the live video above the chat at 360p, with sound on the TV. Triangle switches it on and off, Left and Right set its volume.
- Trending lists the 20 streams with the most viewers; Cross opens one.
- Keeps the last 300 messages. Up and Down scroll and pause, Cross goes back to live, Circle goes back to the channel list.
- Stays connected with the phone put away. Toasts show only while the chat is not on screen.
- Lists the last 20 alerts of the open channel.
- Lets you choose which alerts make a toast, the smallest bits that do, your name and the text's size.

## What it can't do

It reads chat without a Twitch account, so there is no sending, and no follows, hype trains or channel points: Twitch gives those only to a signed-in app. Emotes from BTTV, FFZ and 7TV stay words. Chinese, Japanese and Korean letters show as boxes.

**Twitch documents none of this access.** Chat is read with an anonymous connection. The video and the Trending list are asked for the way Twitch's own web player does it, signed out (`twitch/stream.c`). Twitch's developer agreement limits apps to documented access, and any of it could stop working at any time. Nothing of yours is signed in.

## Privacy

Messages and emotes are kept in memory only. What a moderator removes goes from the screen and from the waiting toasts at once. The log never holds a name or a message. Settings (your name, the last six channels) stay on the console, in the app's folder.

## Build

In WSL or Linux, with the [PS5 payload SDK](https://github.com/ps5-payload-dev/sdk), FruitBasket v0.3.3's source next to this folder, and `python3-pil python3-numpy fonts-noto-color-emoji unicode-data fonts-dejavu-core nasm ffmpeg` (`ffmpeg` only makes the tests' video):

```
sh tools/ffmpeg-libs.sh ps5 # once: the small part of FFmpeg the app needs (with PS5_PAYLOAD_SDK set); pc for the tests
sh wsl-build.sh release     # build/install-fruitchat.elf
sh wsl-build.sh test        # the parser, the connection, the drawing (no network, no console)
sh wsl-build.sh ui-test     # the app on FruitBasket's desktop phone; pictures in build/shots
sh wsl-build.sh live        # the real Twitch's chat, read only; prints counts
LIVE="channel 60" sh wsl-build.sh live-video   # a channel's video for a minute, thrown away; prints counts
```

Install with GTA VI closed.

## Licenses

GPL-3.0 (LICENSE). [BearSSL](https://bearssl.org) and [stb_image](https://github.com/nothings/stb) are in `vendor/` under their own licenses. The video uses [FFmpeg](https://ffmpeg.org) 7.1.1 (LGPL 2.1 or later), built once by `tools/ffmpeg-libs.sh ps5` (and `pc` for the tests); its player is from [FruitTube](https://github.com/rigid94/FruitTube). If you pass a build on, pass on that script with it, so the same libraries can be rebuilt and relinked. Letters are drawn at build time from DejaVu Sans and emoji from Noto Color Emoji (SIL Open Font License).
