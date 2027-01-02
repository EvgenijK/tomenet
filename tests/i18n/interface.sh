#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
python3 -B tests/i18n/interface.py
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
"${CC:-cc}" -std=c99 -O1 -D_DEFAULT_SOURCE -DMEXP=19937 -DACC32 -fsigned-char \
    -DCLIENT_SIDE -DUSE_GCU -Isrc -ffunction-sections -fdata-sections -Wl,--gc-sections \
    tests/i18n/interface.c src/client/c-cmd.c src/client/c-xtra1.c src/client/variable.c \
    src/common/i18n.c src/common/md5.c src/common/common.c src/common/sockbuf.c \
    src/common/net-unix.c src/common/z-form.c src/common/z-virt.c -o "$work/interface"
"$work/interface" "$work"
