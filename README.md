# FruitChat

A Twitch channel's chat on the GTA VI phone, for a jailbroken PS5 with [FruitBasket](https://github.com/hadobedo/FruitBasket) 0.2.9 or later. Type a channel, read its chat, and get a toast in the game when somebody subscribes, cheers, raids or says your name. Version 0.1. It is not made by Twitch, and it shows no video.

## What it does

- Shows names in their own colors, emotes as still pictures, emoji, and small badges for the broadcaster, moderators, VIPs, subscribers and verified channels.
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

GPL-3.0 (LICENSE). [BearSSL](https://bearssl.org) and [stb_image](https://github.com/nothings/stb) are in `vendor/` under their own licenses. Letters are drawn at build time from DejaVu Sans and emoji from Noto Color Emoji (SIL Open Font License).
