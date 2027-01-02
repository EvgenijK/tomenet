#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
build() {
	"${CC:-cc}" -std=c99 -O1 -D_DEFAULT_SOURCE -DMEXP=19937 -DACC32 -fsigned-char \
		-Isrc -Isrc/server/lua -ffunction-sections -fdata-sections -Wl,--gc-sections \
		tests/i18n/messages.c src/common/i18n.c src/common/md5.c \
		src/common/common.c src/common/sockbuf.c src/common/net-unix.c "$@"
}
build src/common/z-form.c src/common/z-virt.c src/server/nserver.c src/server/message-locale.c src/server/monster-locale.c src/common/item-locale.c -o "$work/server"
"$work/server" > "$work/packets"
build -DCLIENT_SIDE -DUSE_GCU src/common/item-locale.c -o "$work/client"
"$work/client" < "$work/packets"
