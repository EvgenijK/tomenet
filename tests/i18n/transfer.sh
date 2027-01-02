#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
"${CC:-cc}" -std=c99 -D_DEFAULT_SOURCE -DMEXP=19937 -DACC32 -fsigned-char \
	-Isrc/common -Isrc/server -Isrc/server/lua -ffunction-sections -fdata-sections -Wl,--gc-sections \
	tests/i18n/transfer.c src/common/files.c src/common/i18n.c src/common/md5.c -o "$work/transfer"
"$work/transfer"
