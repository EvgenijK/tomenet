#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

# USE_X11 enables the graphics code paths. No X11 headers or display are needed.
"${CC:-cc}" -std=c99 -O1 -Wall -fsigned-char -D_XOPEN_SOURCE -D_DEFAULT_SOURCE \
	-DCLIENT_SIDE -DUSE_X11 -DMEXP=19937 -DACC32 -Isrc \
	-ffunction-sections -fdata-sections -Wl,--gc-sections \
	tests/i18n/term.c src/common/i18n.c src/common/md5.c src/common/z-virt.c \
	-o "$work/term"
"$work/term"
