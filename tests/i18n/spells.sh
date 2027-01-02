#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
# Use the same Lua 4 interpreter as the game.
"${CC:-cc}" -std=c99 -D_DEFAULT_SOURCE -Isrc/common -Isrc/server/lua \
	tests/i18n/spells.c src/common/i18n.c src/common/md5.c \
	$(find src/server/lua -maxdepth 1 -name 'l*.c' ! -name liolib.c ! -name lua.c ! -name luac.c) \
	-lm -o "$work/spells"
"$work/spells"
