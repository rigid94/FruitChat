# FruitChat

A Twitch channel's chat on the GTA VI phone, for a jailbroken PS5 with [FruitBasket](https://github.com/hadobedo/FruitBasket) 0.2.9 or later. Type a channel, read its chat, and get a toast in the game when somebody subscribes, cheers, raids or says your name. Version 0.3. It is not made by Twitch.

## What it does

- Shows names in their own colors, emotes as still pictures, emoji, and small badges for the broadcaster, moderators, VIPs, subscribers and verified channels.
- Has a place for the channel's live video above the chat, with sound on the TV. Triangle switches it on and off, Left and Right set its volume. Pieces of the stream marked as ads are never downloaded: the video waits with a note while the chat goes on. The stream is found the way Twitch's own web player finds it, signed out (`twitch/stream.c`). Twitch doesn't document that and it may stop working any day. Leaving out the ads likely goes against Twitch's terms; Settings has a switch for it.
- Trending lists the 20 streams with the most viewers; Cross opens one. It comes from the same undocumented interface as the video (`twitch/stream.c`).
- Keeps the last 300 messages. Up and Down scroll and pause, Cross goes back to live, Circle goes back to the channel list.
- Stays connected with the phone put away. Toasts show only while the chat is not on screen.
- Lists the last 20 alerts of the open channel.
- Lets you choose which alerts make a toast, the smallest bits that do, your name and the text's size.

## What it can't do

It reads chat without a Twitch account, so there is no sending, and no follows, hype trains, channel points or viewer counts: Twitch gives those only to a signed-in app. Emotes from BTTV, FFZ and 7TV stay words. Chinese, Japanese and Korean letters show as boxes.

**Reading without an account is not documented by Twitch.** Its developer agreement limits apps to documented access, and Twitch could switch it off at any time. Nothing of yours is signed in, so no account is at risk.

## Privacy

Messages and emotes are kept in memory only. What a moderator removes goes from the screen and from the waiting toasts at once. The log never holds a name or a message. Settings (your name, the last six channels) stay on the console, in the app's folder.

## Build

In WSL or Linux, with the [PS5 payload SDK](https://github.com/ps5-payload-dev/sdk), FruitBasket v0.3.0's source next to this folder, and `python3-pil python3-numpy fonts-noto-color-emoji unicode-data fonts-dejavu-core`:

```
sh wsl-build.sh release     # build/install-fruitchat.elf
sh wsl-build.sh test        # the parser, the connection, the drawing (no network, no console)
sh wsl-build.sh ui-test     # the app on FruitBasket's desktop phone; pictures in build/shots
sh wsl-build.sh live        # the real Twitch, read only; prints counts
```

Install with GTA VI closed.

## Licenses

GPL-3.0 (LICENSE). [BearSSL](https://bearssl.org) and [stb_image](https://github.com/nothings/stb) are in `vendor/` under their own licenses. The video uses [FFmpeg](https://ffmpeg.org) 7.1.1 (LGPL 2.1 or later), built once by `tools/ffmpeg-libs.sh ps5` (and `pc` for the tests); its player is from FruitTube. Letters are drawn at build time from DejaVu Sans and emoji from Noto Color Emoji (SIL Open Font License).
