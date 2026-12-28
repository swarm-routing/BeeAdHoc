#!/usr/bin/env python3
# Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
# SPDX-License-Identifier: MIT OR GPL-2.0-only
"""docs/configuration.md against the code.

The table under `## Parameters` has one row for each attribute of
`ns3::beeadhoc::RoutingProtocol`, and each field of `core::Config` has one
attribute. This check compares every row's name, field, Type, Default, Unit (of
a time), Range and Set by with core/beeadhoc-config.h and the TypeId in
ns3/model/beeadhoc-routing-protocol.cc. The Unit of the other rows and the
Source are the reviewer's; they only may not be empty.

    python3 -I tools/check_configuration.py
    python3 -I tools/check_configuration.py --self-test

The last line is the verdict (`configuration: ok` or `configuration: FAIL`);
the exit status is 0 or 1. Standard library only.
"""

import os
import re
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CONFIG = "core/beeadhoc-config.h"
ADAPTER = "ns3/model/beeadhoc-routing-protocol.cc"
LIMITS = "ns3/model/beeadhoc-header.h"
PAGE = "docs/configuration.md"
HEADER = ["Name", "Type", "Default", "Unit", "Range", "Source", "Set by"]
FIELD = re.compile(r"([\w:]+) (\w+) = ([^;]+)")
TYPE_ID = re.compile(r'\bTypeId\("([\w:]+)"\)')
CONSTANT = re.compile(r"constexpr [\w:]+ (k\w+) = std::numeric_limits<(\w+)>::max\(\);")
ATTRIBUTE = re.compile(
    r'"(\w+)",.*?\w+Value\((?:ToNs3Time\()?kDefaults\.(\w+)\)+, '
    r"Access<\w+, &core::Config::(\w+)>\(\), "
    r"Make(\w+)Checker(?:<(\w+)>)?\((.*?)\)\) ?$"
)
INT_MAX = "std::numeric_limits<int>::max()"
TYPE_MAX = {"uint8_t": 255, "uint16_t": 65535}
SECONDS = {"s": 1.0, "ms": 1e-3, "us": 1e-6}


def number(text):
    """A number as the page writes it: 1.0 is 1; no digit is lost."""
    if text in ("true", "false"):
        return text
    value = float(text)
    return str(int(value)) if value.is_integer() else repr(value)


def config_fields(header):
    """{field: default} of core::Config, and the problems found."""
    body = re.search(r"struct Config \{\n(.*?)\n\};", header, re.S)
    if not body:
        return {}, [f"{CONFIG}: no struct Config"]
    fields, problems = {}, []
    code = re.sub(r"//[^\n]*", "", body[1])
    for statement in filter(None, (" ".join(s.split()) for s in code.split(";"))):
        if m := FIELD.fullmatch(statement):
            fields[m[2]] = number(m[3])
        else:
            problems.append(f"{CONFIG}: cannot read (write it `type name = value;`): {statement}")
    return fields, problems


def allowed(checker, kind, args, constants):
    """The type and the range the page gives for an attribute's checker."""
    if checker == "Boolean":
        return "bool", "`true`, `false`"
    if checker == "Time":
        return "Time", {"Time(0)": ">= 0 s"}.get(args, args)
    low, _, high = (a.strip() for a in args.partition(","))
    low, high = number(low or "0"), str(constants.get(high, high))
    if high == INT_MAX:
        high = "2147483647"
    high = high or str(TYPE_MAX.get(kind, ""))  # a uint32_t's own limit is below the table
    return kind, f"{low} to {number(high)}" if high else f">= {low}"


def attributes(source, header, limits):
    """{attribute: (field, type, default, range)} from the code, and the problems found."""
    fields, problems = config_fields(header)
    constants = {name: TYPE_MAX[kind] for name, kind in CONSTANT.findall(limits)}
    rows = {}
    for chunk in source.split(".AddAttribute(")[1:]:
        text = " ".join(chunk.partition(".AddTraceSource(")[0].split())
        name = text.partition(",")[0].strip('"')
        m = ATTRIBUTE.match(text)
        if not m or m[2] != m[3] or m[2] not in fields:
            problems.append(f"{ADAPTER}: cannot read the attribute {name}")
            continue
        kind, values = allowed(m[4], m[5], m[6], constants)
        rows[m[1]] = (m[2], kind, fields[m[2]], values)
    bound = {row[0] for row in rows.values()}
    problems += [f"{f}: a Config field without an attribute" for f in sorted(fields.keys() - bound)]
    return rows, problems


def table(page):
    """{attribute: cells} of the table under `## Parameters`, and the problems found."""
    rows, problems, lines = {}, [], page.partition("\n## Parameters\n")[2].partition("\n## ")[0]
    cells = [
        [c.strip() for c in line.strip().strip("|").split("|")]
        for line in lines.splitlines()
        if line.startswith("|")
    ]
    if not cells or cells[0] != HEADER:
        return rows, [f"no table with the columns {', '.join(HEADER)} under ## Parameters"]
    for row in cells[2:]:
        name = re.match(r"`(\w+)` \([^)]*\)?[^)]*, `(\w+)`\): ", row[0])
        if len(row) != len(HEADER) or not name:
            problems.append(f"not a row of {len(HEADER)} cells with a name: {' | '.join(row)[:80]}")
        elif name[1] in rows:
            problems.append(f"{name[1]}: two rows")
        else:
            rows[name[1]] = dict(zip(HEADER, row), Field=name[2])
            problems += [f"{name[1]}: empty {h}" for h, c in zip(HEADER, row) if not c]
    return rows, problems


def same_default(cells, kind, default):
    """Whether the row's Default, and for a time its Unit, say `default`."""
    if kind != "Time":
        return cells["Default"] == f"`{default}`"
    m = re.fullmatch(r"`([\d.]+) (\w+)`", cells["Default"])
    if not m or m[2] != cells["Unit"] or m[2] not in SECONDS:
        return False
    return abs(float(m[1]) * SECONDS[m[2]] - float(default)) < 1e-12


def compare(source, header, limits, page):
    """Every difference between the page's table and the code, as text."""
    want, unread = attributes(source, header, limits)
    if not want:
        return [f"{ADAPTER} has no attribute this check can read", *unread]
    type_ids = TYPE_ID.findall(source)
    if len(type_ids) != 1:
        return [f"{ADAPTER}: {len(type_ids)} registered TypeIds, this check reads one", *unread]
    rows, problems = table(page)
    problems += unread
    problems += [f"{n}: in the code, no row" for n in sorted(want.keys() - rows.keys())]
    problems += [f"{n}: a row, not in the code" for n in sorted(rows.keys() - want.keys())]
    for name in sorted(want.keys() & rows.keys()):
        field, kind, default, values = want[name]
        cells = rows[name]
        if not same_default(cells, kind, default):
            unit = " s (write it in the row's Unit)" if kind == "Time" else ""
            problems.append(f"{name}: Default is {cells['Default']}, the code has {default}{unit}")
        # a remark, `(...)` or after a `;`, is the reader's
        cells["Range"] = re.sub(r" \([^)]*\)|;.*", "", cells["Range"])
        checks = {
            "Field": field,
            "Type": f"`{kind}`",
            "Range": values,
            "Set by": f"`{type_ids[0]}::{name}`",
        }
        problems += [
            f"{name}: {column} is {cells[column]}, the code has {value}"
            for column, value in checks.items()
            if cells[column] != value
        ]
    return problems


def verdict(problems):
    for p in problems:
        print(f"  {p}")
    print("configuration: FAIL" if problems else "configuration: ok")
    return 1 if problems else 0


def self_test():
    header = (
        "struct Config {\n    /// how long; in seconds\n    Time wait = 0.5;\n"
        "    int hops = 10;\n    int dances = 8;\n    std::size_t cap = 64;\n    bool full = true;\n};\n"
    )
    limits = "inline constexpr uint32_t kLimit = std::numeric_limits<uint8_t>::max();\n"

    def attribute(name, value, field, checker, text='"Text, (#1)."'):
        default = f"ToNs3Time(kDefaults.{field})" if value == "Time" else f"kDefaults.{field}"
        return (
            f'.AddAttribute("{name}",\n   {text},\n   {value}Value({default}),\n'
            f"   Access<{value}Value, &core::Config::{field}>(),\n   {checker})\n"
        )

    type_id = "ns3::x::Protocol"
    source = (
        f'TypeId("{type_id}")\n'
        + attribute("Wait", "Time", "wait", "MakeTimeChecker(Time(0))")
        + attribute("Hops", "Uinteger", "hops", "MakeUintegerChecker<uint32_t>(1, kLimit)")
        + attribute("Dances", "Uinteger", "dances", f"MakeUintegerChecker<uint32_t>(0, {INT_MAX})")
        + attribute("Cap", "Uinteger", "cap", "MakeUintegerChecker<uint16_t>()")
        + attribute("Full", "Boolean", "full", "MakeBooleanChecker()")
        + '.AddTraceSource("Tx", "x")'
    )

    def row(name, field, *cells):
        return (
            f"| `{name}` (x, `{field}`): text | {' | '.join(cells)} | src | `{type_id}::{name}` |\n"
        )

    good = (
        f"# C\n\n## Parameters\n\n| {' | '.join(HEADER)} |\n|{'---|' * 7}\n"
        + row("Wait", "wait", "`Time`", "`500 ms`", "ms", ">= 0 s; 0 is off")
        + row("Hops", "hops", "`uint32_t`", "`10`", "hops", "1 to 255 (one byte)")
        + row("Dances", "dances", "`uint32_t`", "`8`", "dances", "0 to 2147483647")
        + row("Cap", "cap", "`uint16_t`", "`64`", "entries", "0 (none) to 65535")
        + row("Full", "full", "`bool`", "`true`", "none", "`true`, `false`")
        + "\n## Next\n"
    )
    pages = [
        ("the page as the code", good, 0),
        ("a changed default", good.replace("`10`", "`11`"), 1),
        ("a changed time", good.replace("`500 ms`", "`50 ms`"), 1),
        ("a time in another unit", good.replace("| ms |", "| s |"), 1),
        ("a changed range", good.replace("1 to 255", "0 to 255"), 1),
        ("a changed upper bound", good.replace("2147483647", "2147483646"), 1),
        ("an upper bound left out", good.replace("0 to 2147483647", ">= 0"), 1),
        ("a changed type", good.replace("`uint16_t`", "`int`"), 1),
        ("a changed field", good.replace("`cap`", "`caps`"), 1),
        ("another attribute in Set by", good.replace("::Cap`", "::Hops`"), 1),
        ("a missing row", re.sub(r"\| `Cap`.*\n", "", good), 1),
        (
            "a row too many",
            good.replace("\n\n## Next", "\n" + row("Old", "old", *"abcd") + "\n## Next"),
            1,
        ),
        ("the same row twice", re.sub(r"(\| `Cap`.*\n)", r"\1\1", good), 1),
        ("an empty source", good.replace("| src |", "|  |", 1), 1),
        ("no table", "# C\n", 1 + 5),
    ]
    failed = [n for n, page, count in pages if len(compare(source, header, limits, page)) != count]
    codes = [
        ("a changed default in the core", source, header.replace("cap = 64", "cap = 65")),
        (
            "a changed checker",
            source.replace("Checker<uint32_t>(1,", "Checker<uint32_t>(2,"),
            header,
        ),
        ("an upper bound removed", source.replace(f"(0, {INT_MAX})", "(0)"), header),
        ("a field without an attribute", source, header.replace("};", "    int extra = 1;\n};")),
        ("a field it cannot read", source, header.replace("};", "    bool extra{false};\n};")),
        ("an attribute of another field", source.replace("Config::cap", "Config::hops"), header),
        ("a renamed TypeId", source.replace(type_id, "ns3::x::Renamed"), header),
        ("no TypeId", source.replace("TypeId(", "Type("), header),
    ]
    # an attribute it cannot read is also a field without one and a row without code;
    # a renamed TypeId is wrong in each of the five rows
    failed += [
        n
        for (n, s, h), count in zip(codes, (1, 1, 1, 1, 1, 3, 5, 1))
        if len(compare(s, h, limits, good)) != count
    ]
    failed += ["no attribute"] if not compare("", header, limits, good) else []
    print(f"self-test: FAIL: {', '.join(failed)}" if failed else "self-test: ok")
    return 1 if failed else 0


def main(argv):
    if argv == ["--self-test"]:
        return self_test()
    if argv:
        print(__doc__)
        return 2
    text = []
    for path in (ADAPTER, CONFIG, LIMITS, PAGE):
        with open(os.path.join(REPO, path), encoding="utf-8") as f:
            text.append(f.read())
    return verdict(compare(*text))


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
