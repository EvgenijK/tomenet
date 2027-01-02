#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
python3 -B tests/i18n/test_audit.py
python3 -B tests/i18n/audit.py --check
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cp -R lib/locale "$work/"
for name in ui events server items monsters quests spells; do
	for lang in en ru; do
		LC_ALL=C cut -f1 "lib/locale/$lang/$name.tsv" | LC_ALL=C sort > "$work/$lang"
	done
	diff -u "$work/en" "$work/ru"
done
printf '\ntest.marker\tОбновление\n' >> "$work/locale/ru/events.tsv"
"${CC:-cc}" -std=c99 -D_DEFAULT_SOURCE -Wall -Wextra -Isrc/common \
	tests/i18n/catalog.c src/common/i18n.c src/common/md5.c -o "$work/catalog"
# Invalid test catalogs deliberately trigger diagnostics.
if ! "$work/catalog" "$work/" 2>"$work/diagnostics"; then
	cat "$work/diagnostics" >&2
	exit 1
fi
for test in term grammar items monsters spells quests messages input chat transfer pvp admin effects world interface; do
	tests/i18n/"$test".sh
done
