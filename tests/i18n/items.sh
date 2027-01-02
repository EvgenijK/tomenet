#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
"${CC:-cc}" -std=c99 -D_DEFAULT_SOURCE -Wall -Wextra -Isrc/common \
	tests/i18n/items.c src/common/item-locale.c src/common/i18n.c src/common/md5.c -o "$work/items"
"$work/items"
