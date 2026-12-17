#!/usr/bin/env python3
"""FruitChat: a Twitch channel's chat on the phone, with alerts.
Pages: 0 Channels, 1 Chat (the live page: twelve textures app.c repaints and one for the video, the controller read directly), 2 Alerts (the
app's list, phone_list_row), 3 Settings, 4 Trending (the same list). The texts and ints mean different things on different pages (app.c: show()):
  Channels TEXT 0 status, 1 2 4 5 6 7 the channels opened lately, 8 the open channel, 9 how many alerts;
           INT 0 how many of those channels, 1 a channel is open
  Chat     INT 2 the video has a picture
  Settings TEXT 0 status, 1 subs, 2 bits, 4 raids, 5 mentions, 6 video, 7 your name, 8 the text's size, 9 ads"""
import os, pathlib, sys
# FruitBasket's layout tools: from the clone the Makefile names (FRUITBASKET), by default next to this folder
sys.path.insert(0, os.path.join(os.environ.get('FRUITBASKET') or os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'FruitBasket'), 'sdk', 'layout'))
from phonekit.portrait import portrait_hd
from phonekit import App, look
from phonekit.look import pt
from phonekit.ui import *
from phonekit.game import drop, named, set_bool

HERE = os.path.dirname(os.path.abspath(__file__))
app = App(name='FruitChat', slug='fruitchat', glyph='APP_ICON_AI_ASSISTANT_SMALL', icon=os.path.join(HERE, 'icon.png'), version='0.5.1', author='rigid94',
          description='Watch Twitch and read its chat on the phone, with alerts for subs, bits, raids and mentions', header=False, keep_circle=(1,), **look.app_args())

def title(text_):
    """The page's name on top (the app has no header: the Chat page is the whole screen)."""
    return panel('PAN_Title_' + text_, [rect('RECT_Title', color=look.CELL, lp=FILL()),
        label('TXT_Title', text_, 'WIDGET_HEADER_TEXT', CENTER(), color=look.INK, size=44), look.hair('RECT_TitleLine', LP(h=3, va='VALIGN_BOTTOM'))], LP(h=pt(44)))
def status():
    return label('TXT_Status', ' ', 'WIDGET_SUBHEADER_TEXT', LP(m=(pt(15), pt(14), pt(15), pt(4))), color=look.GRAY, size=pt(15), binding=bind_text(TEXT(0)), wrap=True)
def note(name, text_):
    return label(name, text_, 'WIDGET_SUBHEADER_TEXT', LP(m=(pt(15), pt(10), pt(15), 0)), color=look.GRAY, size=pt(13), wrap=True)

def first_row_stays(rows):
    """A list whose first row always shows (app.c: list_show() never has none). On entering a page the selector goes to
    its first button that cannot be hidden; list_view's rows all can, so on a page that is only a list it went nowhere."""
    r = named([rows], 'LIST_Rows_R0'); drop(r, 'BindingSet'); set_bool(r, 'Visible', True)
    return rows

RECENT = (1, 2, 4, 5, 6, 7)   # (text 3 is the home screen card's)
def recent(i):
    """A channel opened lately: the row is there only while INT(0) counts it."""
    kids = [rect('RECT_Cell', color=look.CELL, lp=FILL()), rect('RECT_Hilite', color=look.HILITE, lp=FILL(), binding=focus_binding()),
            label('TXT_Cell', ' ', 'WIDGET_SUBHEADER_TEXT', LP(ha='HALIGN_LEFT', va='VALIGN_CENTER', m=(pt(15), 0, 0, 0)), color=look.INK, size=pt(17), binding=bind_text(TEXT(RECENT[i]))),
            look.hair('RECT_Sep', LP(h=3, va='VALIGN_BOTTOM', m=(pt(15), 0, 0, 0)))]
    return panel('ROW_Recent%d' % i, kids, LP(h=pt(44)), [focusable(), selectable(event('CHAT_RECENT%d' % i))], binding=bind_if('Visible', INT(0), i, op='GREATER'))

@app.screen
def channels():
    top = look.group('Open', [
        look.cell('ROW_Open', 'Open a Channel', text_color=look.LINK, ev='CHAT_OPEN'),
        look.cell('ROW_Trending', 'Trending', ev='CHAT_TRENDING'),
        look.cell('ROW_Back', 'Back to the Chat', value_binding=bind_text(TEXT(8)), ev='CHAT_SHOW', enabled=INT(1)),
        look.cell('ROW_Off', 'Disconnect', ev='CHAT_OFF', enabled=INT(1), sep=False)])
    lately = look.group('Recent', [recent(i) for i in range(len(RECENT))])
    more = look.group('More', [
        look.cell('ROW_Alerts', 'Alerts', value_binding=bind_text(TEXT(9)), ev='CHAT_ALERTS'),
        look.cell('ROW_Settings', 'Settings', ev='CHAT_SETTINGS', sep=False)])
    return stack('STACK_Channels', [title('FruitChat'), status(), top, panel('PAN_Gap', [], LP(h=pt(18))), more,
                                    look.section('SEC_Recent', 'Recent channels'), lately], LP()   # (last: a hidden row keeps its room)
                 , padding=0)

@app.page(1)
def chat():
    from PIL import Image
    blank = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, 'build')) / 'blank.png'   # what shows until the first picture
    blank.parent.mkdir(exist_ok=True, parents=True)
    if not blank.exists(): Image.new('RGB', (256, 256), '#10131a').save(blank)
    # The page takes the focus as a whole: Up, Down, Cross and Circle are read from the controller (app.c: pad())
    drawn = portrait_hd(app, blank)                    # (first: its first texture is slot 0, the live page's)
    # the video: the spare 256 texture (radio_mudclub, the only other one, is the page's)
    video = image('IMG_Video', app.picture(str(blank.resolve()), 256, tex='audio_mix_haitian', slot='video'), LP(864, 487, ha='HALIGN_LEFT', m=(0, 110, 0, 0)), fill=True, binding=bind_alpha(INT(2), {1: 100}, default=0))
    page = panel('PAN_Chat', [drawn, video], LP(864, 1536, ha='HALIGN_CENTER'), [focusable(), selectable(event('CHAT_PAGE'))])
    return stack('NAV_Chat', [page], LP(), padding=0, behaviors=[nav(None)])

@app.page(2)
def alerts():
    def row(r):
        return [label('TXT_Alert', ' ', 'WIDGET_SUBHEADER_TEXT', LP(m=(28, 16, 28, 0)), color=look.INK, size=36, binding=bind_text(r.title), wrap=True),
                label('TXT_Ago', ' ', 'WIDGET_SUBHEADER_TEXT', LP(va='VALIGN_BOTTOM', m=(28, 0, 28, 14)), color=look.GRAY, size=28, binding=bind_text(r.subtitle), ellipsis=True)]
    rows = list_view('LIST_Rows', rows=20, focus_events=False, row_h=160, bg=look.CELL, focus_bg=look.HILITE, sub_color=look.GRAY, row=row)
    return stack('STACK_Alerts', [title('Alerts'), note('TXT_AlertsNote', 'The last 20 from the open channel.'), first_row_stays(rows)], LP(), padding=0)

@app.page(3)
def settings():
    toasts = look.group('Toasts', [
        look.cell('ROW_Subs', 'Subs and Gifts', value_binding=bind_text(TEXT(1)), ev='CHAT_T_SUBS', adjust=True),
        look.cell('ROW_Raids', 'Raids', value_binding=bind_text(TEXT(4)), ev='CHAT_T_RAIDS', adjust=True),
        look.cell('ROW_Mentions', 'Mentions of You', value_binding=bind_text(TEXT(5)), ev='CHAT_T_MENTIONS', adjust=True),
        look.cell('ROW_Bits', 'Bits', value_binding=bind_text(TEXT(2)), ev='CHAT_T_BITS', adjust=True, sep=False)])
    video = look.group('Video', [
        look.cell('ROW_Video', 'Live Video', value_binding=bind_text(TEXT(6)), ev='CHAT_VIDEO', adjust=True),
        look.cell('ROW_Ads', 'Block Ads', value_binding=bind_text(TEXT(9)), ev='CHAT_ADS', adjust=True, sep=False)])
    you = look.group('You', [
        look.cell('ROW_Name', 'Your Twitch Name', value_binding=bind_text(TEXT(7)), ev='CHAT_NAME'),
        look.cell('ROW_Size', 'Text Size', value_binding=bind_text(TEXT(8)), ev='CHAT_SIZE', adjust=True, sep=False)])
    return stack('STACK_Settings', [title('Settings'), status(), look.section('SEC_Video', 'Video'), video, look.section('SEC_Toasts', 'Toasts in the game'), toasts, look.section('SEC_You', 'Chat'), you,
        note('TXT_NameNote', 'Your name is only used to spot mentions. It stays on this console.'),
        note('TXT_About', 'FruitChat 0.5.1 reads public chats without a Twitch account, so it cannot send messages or see follows. It is not made by Twitch.')], LP(), padding=0)

@app.page(4)
def trending():
    def row(r):
        return [label('TXT_Name', ' ', 'WIDGET_SUBHEADER_TEXT', LP(m=(28, 16, 28, 0)), color=look.INK, size=38, binding=bind_text(r.title), ellipsis=True),
                label('TXT_What', ' ', 'WIDGET_SUBHEADER_TEXT', LP(va='VALIGN_BOTTOM', m=(28, 0, 28, 14)), color=look.GRAY, size=28, binding=bind_text(r.subtitle), ellipsis=True)]
    rows = list_view('LIST_Rows', rows=20, focus_events=False, row_h=118, bg=look.CELL, focus_bg=look.HILITE, sub_color=look.GRAY, row=row)   # (one list per app: page 2's rows)
    return stack('STACK_Trending', [title('Trending'), status(), first_row_stays(rows)], LP(), padding=0)

# Sample values for the PC preview (sdk/tools/render.py --state channels|settings, with --int PhoneNav._widgetHeaderText=<page>)
PREVIEW_STATES = {
    'channels': {'texts': {TEXT(0): 'Connected to pixel_harbor.', TEXT(1): 'pixel_harbor', TEXT(2): 'lumen_fox', TEXT(4): 'saltmarsh', TEXT(8): 'pixel_harbor', TEXT(9): '4'}, 'ints': {INT(0): 3, INT(1): 1}},
    'settings': {'texts': {TEXT(0): 'A toast shows while the chat is not on screen.', TEXT(1): 'On', TEXT(2): '100 or More', TEXT(4): 'On', TEXT(5): 'On', TEXT(6): 'On', TEXT(9): 'On', TEXT(7): 'NightOwl', TEXT(8): 'Medium'}},
}

if __name__ == '__main__': app.main()
