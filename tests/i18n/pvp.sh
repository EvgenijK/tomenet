#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
build() {
	"${CC:-cc}" -std=c99 -O1 -D_DEFAULT_SOURCE -DMEXP=19937 -DACC32 -DAUCTION_SYSTEM -fsigned-char \
		-Isrc -Isrc/server/lua -ffunction-sections -fdata-sections -Wl,--gc-sections \
		tests/i18n/pvp.c src/common/i18n.c src/common/md5.c \
		src/common/common.c src/common/sockbuf.c src/common/net-unix.c "$@"
}
build src/common/z-form.c src/common/z-virt.c src/server/nserver.c src/server/message-locale.c src/server/monster-locale.c src/server/party.c src/server/auction.c -o "$work/server"
"$work/server"
