#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
"${CC:-cc}" -std=c99 -O1 -D_DEFAULT_SOURCE -DMEXP=19937 -DACC32 -fsigned-char \
    -Isrc -Isrc/server/lua -ffunction-sections -fdata-sections -Wl,--gc-sections \
    tests/i18n/effects.c src/server/skills.c src/server/util.c src/common/i18n.c src/common/md5.c \
    -o "$work/effects"
"$work/effects"
python3 -B tests/i18n/effects.py
"${CC:-cc}" -std=c99 -O1 -D_DEFAULT_SOURCE -DMEXP=19937 -DACC32 -fsigned-char \
    -Isrc -Isrc/server/lua -ffunction-sections -fdata-sections -Wl,--gc-sections \
    tests/i18n/effects-identify.c src/server/object1.c src/common/i18n.c src/common/md5.c \
    src/common/z-form.c src/common/z-virt.c -o "$work/identify"
"$work/identify"
