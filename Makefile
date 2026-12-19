# make            build/fruitchat.elf (needs FruitBasket running on the console)
# make release    build/install-fruitchat.elf, the installer
# make send PS5=<console ip>
# make test       the PC tests (no network, no console): a fake Twitch on 127.0.0.1
# make ui-test    the app on the desktop phone of FruitBasket; build/shots/*.png: what the Chat page shows
# make live       the real Twitch, read only: connects, counts messages, prints no message (LIVE="30 somechannel")
# make ta         net/trust_anchors.h again, from this machine's root certificates
# On Windows: sh wsl-build.sh <targets> in WSL. Needs FruitBasket's source for its SDK (see FRUITBASKET below).
APP := fruitchat
NET_SRCS := net/conn.c net/http.c net/rng.c
TW_SRCS  := twitch/irc.c twitch/conn_tw.c twitch/emotes.c twitch/stream.c
DRAW_SRCS := chat.c draw/text.c draw/page.c draw/emoji.c draw/bc7.c
VID_SRCS := video/hls.c video/vid.c video/player.c video/ffstub.c
APP_SRCS := $(NET_SRCS) $(TW_SRCS) $(DRAW_SRCS) $(VID_SRCS)
# FFmpeg's H.264 and AAC decoders, static, LGPL; once: sh tools/ffmpeg-libs.sh ps5 (and pc, for the tests)
FF := build/ffmpeg/ps5
FF_LIBS := -lavformat -lavcodec -lswscale -lswresample -lavutil
# page 1, the chat, is the live page: twelve textures, and one for the video repainted as messages come, and the controller is read there
APP_CFLAGS := -DPHONE_LIVE_PAGE=1 -DPHONE_LIVE_PAD=1 -DPHONE_LIVE_TILES=1 -I. -Inet -Itwitch -Idraw -Ivideo -I$(FF)/include -Ivendor/bearssl/inc
APP_LIBS := build/libbearssl.a -L$(FF)/lib $(FF_LIBS) -lSceNet -lSceRandom
# FruitBasket's source (its SDK builds the app): a clone next to this folder, or FRUITBASKET=/path/to/FruitBasket
FRUITBASKET ?= ../FruitBasket
ifeq ($(wildcard $(FRUITBASKET)/sdk/app.mk),)
$(error FruitBasket not found at $(FRUITBASKET): git clone --branch v0.3.4 https://github.com/hadobedo/FruitBasket next to this folder, or set FRUITBASKET=)
endif
export FRUITBASKET
APP_TEST := pc-test
include $(FRUITBASKET)/sdk/app.mk

GEN := $(B)/emoji_data.h $(B)/font_data.h
HDRS := chat.h net/net.h net/trust_anchors.h $(wildcard twitch/*.h draw/*.h video/*.h)
$(B)/$(APP).elf: $(B)/libbearssl.a $(HDRS) $(GEN)
# the emoji's pictures and the letters, drawn at build time from the fonts on this machine (Debian / Ubuntu:
# fonts-noto-color-emoji, unicode-data, fonts-dejavu-core)
$(B)/emoji_data.h: tools/emoji.py
	@mkdir -p $(B)
	python3 tools/emoji.py $@
$(B)/font_data.h: tools/font.py
	@mkdir -p $(B)
	python3 tools/font.py $@

# ---- BearSSL (vendor/bearssl, MIT): one static library for the console, one for the PC
BR_SRCS := $(wildcard vendor/bearssl/src/*.c vendor/bearssl/src/*/*.c)
BR_FLAGS := -O2 -w -Ivendor/bearssl/inc -Ivendor/bearssl/src
vpath %.c $(sort $(dir $(BR_SRCS)))
BR_OBJS := $(patsubst %.c,$(B)/br/%.o,$(notdir $(BR_SRCS)))
$(B)/br/%.o: %.c
	@mkdir -p $(B)/br
	@$(CC) -target x86_64-sie-ps5 $(BR_FLAGS) -c -o $@ $<
$(B)/libbearssl.a: $(BR_OBJS)
	@rm -f $@
	@ar rcs $@ $(BR_OBJS)
HB := $(B)/host
HOSTCC ?= cc
HBR_OBJS := $(patsubst %.c,$(HB)/br/%.o,$(notdir $(BR_SRCS)))
$(HB)/br/%.o: %.c
	@mkdir -p $(HB)/br
	@$(HOSTCC) $(BR_FLAGS) -c -o $@ $<
$(HB)/libbearssl.a: $(HBR_OBJS)
	@rm -f $@
	@ar rcs $@ $(HBR_OBJS)

# ---- PC builds
SAN ?= -fsanitize=address,undefined -fno-omit-frame-pointer
HOST_CFLAGS := -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -Wno-format-truncation -D_GNU_SOURCE $(filter-out -I$(FF)/include,$(APP_CFLAGS)) -I$(B) -Itests -Ibuild/ffmpeg/pc/include
$(HB)/live: tests/live.c $(TW_SRCS) $(NET_SRCS) $(HDRS) $(HB)/libbearssl.a
	$(HOSTCC) $(HOST_CFLAGS) -o $@ $(filter %.c,$^) $(HB)/libbearssl.a -lpthread
LIVE ?= 30
live: $(HB)/live
	$(HB)/live $(LIVE)

TESTS := test_irc test_conn test_chat test_video
FF_PC := build/ffmpeg/pc
MEDIA := build/testmedia/live0.ts
$(MEDIA): tools/testmedia.sh
	sh tools/testmedia.sh
# the real Twitch's video, signed out, read only: LIVE="somechannel 60"
$(HB)/live_video: tests/live_video.c $(VID_SRCS) twitch/irc.c twitch/stream.c $(NET_SRCS) draw/bc7.c $(HDRS) $(HB)/libbearssl.a
	$(HOSTCC) $(HOST_CFLAGS) -o $@ $(filter %.c,$^) $(HB)/libbearssl.a -L$(FF_PC)/lib $(FF_LIBS) -lpthread -lm
live-video: $(HB)/live_video
	$(HB)/live_video $(LIVE)
$(HB)/test_video: tests/test_video.c tests/fake_twitch.c twitch/irc.c twitch/stream.c $(VID_SRCS) $(NET_SRCS) draw/bc7.c $(HB)/libbearssl.a
pc-test: $(MEDIA)
$(HB)/test_irc: tests/test_irc.c twitch/irc.c
$(HB)/test_conn: tests/test_conn.c tests/fake_twitch.c $(TW_SRCS) $(NET_SRCS) $(HB)/libbearssl.a
$(HB)/test_chat: tests/test_chat.c $(DRAW_SRCS) tests/no_emotes.c twitch/irc.c $(GEN)
$(HB)/test_%: $(HDRS) $(wildcard tests/*.h)
	@mkdir -p $(HB)
	$(HOSTCC) $(HOST_CFLAGS) $(SAN) -o $@ $(filter %.c,$^) $(filter %.a,$^) -L$(FF_PC)/lib $(FF_LIBS) -lpthread -lm
pc-test: $(addprefix $(HB)/,$(TESTS))
	@mkdir -p $(B)/shots; for t in $(TESTS); do echo "== $$t"; $(HB)/$$t $(B)/shots || exit 1; done; echo "all tests passed"
$(HB)/app_test: tests/test_app.c tests/fake_twitch.c app.c $(APP_SRCS) $(HDRS) $(GEN) $(LAYOUT_OUTPUTS) $(HB)/libbearssl.a $(wildcard tests/*.h)
	@mkdir -p $(HB)
	$(HOSTCC) $(HOST_CFLAGS) $(SAN) -I$(RT) -I$(DESKTOP) -o $@ tests/test_app.c tests/fake_twitch.c $(APP_SRCS) $(DESKTOP)/phone.c $(HB)/libbearssl.a -L$(FF_PC)/lib $(FF_LIBS) -lpthread -lm
ui-test: $(MEDIA) $(HB)/app_test
	@mkdir -p $(B)/shots && rm -f $(B)/shots/app_* $(B)/shots/video_*
	$(HB)/app_test $(B)/shots
	python3 tools/shots.py $(B)/shots
ta:
	sh tools/mkta.sh
.PHONY: pc-test ui-test live live-video ta
# the pages the game draws itself, as FruitBasket's preview sees them: build/preview
shots-native:
	sh tools/preview.sh
.PHONY: shots-native
