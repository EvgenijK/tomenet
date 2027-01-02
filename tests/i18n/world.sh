#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
"${CC:-cc}" -std=c99 -D_DEFAULT_SOURCE -Wall -Wextra -Isrc tests/i18n/world.c \
	src/common/i18n.c src/common/md5.c -o "$work/world"
"$work/world"
for scenario in temple forms; do
	"${CC:-cc}" -std=c99 -O1 -D_DEFAULT_SOURCE -DMEXP=19937 -DACC32 -fsigned-char \
		-Isrc -Isrc/server/lua -ffunction-sections -fdata-sections -Wl,--gc-sections \
		tests/i18n/world-$scenario.c src/common/i18n.c src/common/md5.c -o "$work/$scenario"
	"$work/$scenario"
done
