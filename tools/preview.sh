#!/bin/sh
# sh tools/preview.sh: build/preview/<page>.html (+ .png with a headless Chromium): the pages the game draws itself, as
# FruitBasket's preview sees them. The Chat page's pictures come from "make ui-test" (build/shots).
cd "$(dirname "$0")/.." || exit 1
export FRUITBASKET="${FRUITBASKET:-$(cd .. && pwd)/fruitbasket-v0.3.4-official}"
make layout >/dev/null || exit 1
mkdir -p build/preview
R="$FRUITBASKET/sdk/tools/render.py"
P() { python3 "$R" . --int PhoneNav._widgetHeaderText="$1" --int PhoneNav._widgetSubheaderText="$1" --out "build/preview/$2.html" $3 || exit 1; }
P 0 channels "--state channels"; P 2 alerts "--rows 4"; P 3 settings "--state settings"; P 4 trending "--rows 6"
