#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
build() {
	"${CC:-cc}" -std=c99 -O1 -D_DEFAULT_SOURCE -DMEXP=19937 -DACC32 -fsigned-char \
		-Isrc -Isrc/server/lua -ffunction-sections -fdata-sections -Wl,--gc-sections \
		tests/i18n/monsters.c src/common/i18n.c src/common/md5.c "$@"
}
build src/server/monster-locale.c src/server/message-locale.c src/common/item-locale.c \
	src/common/z-form.c src/common/z-virt.c -o "$work/server"
"$work/server"
build -DCLIENT_SIDE -DUSE_GCU src/client/c-init.c -o "$work/client"
"$work/client"
