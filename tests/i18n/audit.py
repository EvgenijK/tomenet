#!/usr/bin/env python3
"""Inventory direct English literals in C and Lua display calls."""
import argparse
import collections
import hashlib
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
BASELINE = pathlib.Path(__file__).with_name("audit-baseline.tsv")
# Only the message/format argument. Never scan runtime chat, names or inscriptions.
ARG = {
    **dict.fromkeys("c_msg_print c_msg_format msg_admin prt put_str get_check2 get_check".split(), 0),
    **dict.fromkeys(("msg_print msg_format msg_broadcast msg_broadcast_format msg_admins "
                     "msg_print_near msg_format_near msg_print_near_monster msg_print_near2 msg_format_verynear msg_print_verynear "
                     "party_msg party_msg_format guild_msg guild_msg_format c_prt "
                     "msg_broadcast2").split(), 1),
    "c_put_str": 1, "Term_putstr": 4, "Term_addstr": 2, "Send_special_line": 4,
    "msg_print_near_monvar": 2, "floor_msg_format": 2,
    "msg_print_near_site": 5, "msg_format_near_site": 5, "Send_message": 1,
    **dict.fromkeys("Send_request_key Send_request_amt Send_request_num Send_request_str Send_request_cfr".split(), 2),
}
TOKEN = re.compile(r'''//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|[A-Za-z_]\w*|[(),]''', re.S)
ESCAPE = re.compile(r'\\(?:37[0-7][A-Za-z]?|[0-7]{1,3}|x[0-9a-fA-F]+|[nrt])|%[-+ #0^*\d.lh]*[a-zA-Z%]')
LOCAL = {"tr", "locale_event", "locale_monster", "locale_server_text", "spell_display", "strbyte", "request_prompt"}

LUA_TOKEN = re.compile(r'''--\[\[.*?\]\]|--[^\n]*|\[\[.*?\]\]|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|[A-Za-z_]\w*|[(),]''', re.S)
DIRECTIVE = re.compile(r"^\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b(.*)")

def active_source(source):
    """Keep unknown build options, skip only provably inactive branches."""
    # Mask comments without affecting line numbers or quoted comment markers.
    source = TOKEN.sub(lambda m: " " + "\n" * m[0].count("\n")
                       if m[0].startswith("/") else m[0], source)
    stack = []
    active = True
    for line in source.splitlines(keepends=True):
        match = DIRECTIVE.match(line)
        if not match:
            yield line if active else "\n"
            continue
        op, expr = match.groups()
        expr = expr.strip()
        if op in ("if", "ifdef", "ifndef"):
            stack.append((active, False))
        if op == "endif" and stack:
            active, _ = stack.pop()
        elif stack:
            parent, taken = stack[-1]
            active = parent and not taken and expr not in ("0", "(0)")
            stack[-1] = parent, taken or expr in ("1", "(1)")
        yield "\n"

def scan(source, lua=False):
    """Match balanced argument lists without treating quoted punctuation as code."""
    if not lua:
        source = "".join(active_source(source))
    stack = []
    prev = ""
    pos = 0
    line = 1
    for match in (LUA_TOKEN if lua else TOKEN).finditer(source):
        line += source.count("\n", pos, match.start())
        pos = match.start()
        t = match.group()
        if t.startswith(("/", "--")) or (not lua and t.startswith("'")):
            continue
        if t == "(":
            stack.append([prev, line, 0, []])
        elif t == "," and stack:
            stack[-1][2] += 1
        elif t == ")" and stack:
            name, start, _, literals = stack.pop()
            if literals:
                text = " ".join("".join(literals).split())
                if re.search("[A-Za-z]{2}", ESCAPE.sub("", text)):
                    yield start, name, text
        elif t.startswith(('"', "'", "[[")):
            for fn, _, index, literals in reversed(stack):
                if fn in LOCAL or (fn == "macro_example" and index == 3):
                    break
                if fn in ARG:
                    if index == ARG[fn]:
                        literals.append(t[2:-2] if t.startswith("[[") else t[1:-1])
                    break
        prev = t

def localized_actions(root):
    """These legacy dispatchers translate an exact action at delivery."""
    result = set()
    catalog = root / "lib/locale/en/monsters.tsv"
    if catalog.exists():
        for row in catalog.read_text(encoding="utf-8").splitlines():
            key, _, value = row.partition("\t")
            if key.startswith("monster.act.") and value.startswith("{name} "):
                result.add(("msg_print_near_monster", value[7:]))
            if key.startswith("monster.site."):
                result.add(("msg_print_near_site", value))
    return result

def inventory(root):
    actions = localized_actions(root)
    for group in ("server", "client"):
        for path in sorted((root / "src" / group).glob("*.c")):
            if path.name.startswith("w_"):  # generated tolua bindings
                continue
            for line, fn, text in scan(path.read_text(errors="replace")):
                if (fn, re.sub(r"^\\377.", "", text)) in actions:
                    continue
                yield str(path.relative_to(root)), line, fn, text
    advice = set()
    catalog = root / "lib/locale/en/quests.tsv"
    if catalog.exists():
        for row in catalog.read_text(encoding="utf-8").splitlines():
            key, _, value = row.partition("\t")
            if key.startswith("quest.advice."):
                advice.add(" ".join(value.replace("$$c", "").split()))
    spells = root / "lib/locale/en/spells.tsv"
    notices = {row.split("\t", 1)[1] for row in spells.read_text(encoding="utf-8").splitlines()
               if row.startswith("spell.notice.")} if spells.exists() else set()
    for path in sorted((root / "lib/scpt").glob("*.lua")):
        for line, fn, text in scan(path.read_text(errors="replace"), lua=True):
            if fn == "msg_print" and re.sub(r"^\\255.", "", text) in notices:
                continue
            marker = r"\252\255U"
            if (path.name == "quests.lua" and fn == "msg_print" and text.startswith(marker)
                    and text[len(marker):].strip() in advice):
                continue
            yield str(path.relative_to(root)), line, fn, text

def fingerprint(fn, text):
    # Keep a compact multiset, without copying thousands of original strings.
    return hashlib.sha256((fn + "\t" + text).encode()).hexdigest()[:24]

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=pathlib.Path, default=ROOT)
    parser.add_argument("--report", type=pathlib.Path, help="write file, line, function and literal")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--baseline", action="store_true", help="explicitly accept current debt after review")
    mode.add_argument("--check", action="store_true", help="fail on additions, ignoring moved lines")
    args = parser.parse_args()
    rows = list(inventory(args.root))
    if args.report:
        with args.report.open("w", encoding="utf-8") as out:
            print("file", "line", "call", "literal", sep="\t", file=out)
            for row in rows:
                print(*row, sep="\t", file=out)
    counts = collections.Counter((p, fingerprint(fn, text)) for p, _, fn, text in rows)
    for group in ("src/server", "src/client", "lib/scpt"):
        paths = [p for p, *_ in rows if p.startswith(group + "/")]
        print(group, "English candidates:", len(paths), "in", len(set(paths)), "files")
    if args.baseline:
        with BASELINE.open("w", encoding="utf-8") as out:
            for key, n in sorted(counts.items()):
                print(n, *key, sep="\t", file=out)
    if args.check:
        known = collections.Counter()
        for row in BASELINE.read_text(encoding="utf-8").splitlines():
            n, *key = row.split("\t")
            known[tuple(key)] = int(n)
        added = counts - known
        if added:
            for p, line, fn, text in rows:
                if added[p, fingerprint(fn, text)]:
                    print(f"{p}:{line}: {fn}: {text}", file=sys.stderr)
            return 1
    return 0

if __name__ == "__main__":
    sys.exit(main())
