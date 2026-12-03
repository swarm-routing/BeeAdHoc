#!/usr/bin/env python3
# Copyright (c) 2026 Daniel Joppi (https://github.com/swarm-routing)
# SPDX-License-Identifier: MIT OR GPL-2.0-only
"""Tests of tools/api_surface.py: the record sees every public declaration,
and moves exactly when the API does (#86; the review of #318 in #326).

    python3 -I tools/test_api_surface.py
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import api_surface


def decls(text: str) -> list[str]:
    """The declaration column of each record line of one header."""
    return [line.split(" | ", 2)[2] for line in api_surface.surface("x.h", text)]


def lines(text: str) -> list[str]:
    return api_surface.surface("x.h", text)


class DigitSeparators(unittest.TestCase):
    def test_declarations_after_a_digit_separator_stay(self) -> None:
        got = decls("namespace beeadhoc::core { inline constexpr int count = 1'000; void send(); }")
        self.assertEqual(got, ["inline constexpr int count = 1'000;", "void send();"])

    def test_hex_and_inline_bodies_with_separators(self) -> None:
        got = decls(
            "namespace n { constexpr unsigned m = 0xFF'FF; int f() { return 1'0; } int g(); }"
        )
        self.assertEqual(got, ["constexpr unsigned m = 0xFF'FF;", "int f();", "int g();"])

    def test_character_literals_still_read(self) -> None:
        got = decls(r"namespace n { char a = '\''; char b = u8'}'; char c = ';'; void h(); }")
        self.assertEqual(got, [r"char a = '\'';", "char b = u8'}';", "char c = ';';", "void h();"])

    def test_raw_strings_span_lines_and_hold_quotes(self) -> None:
        got = decls(
            'namespace n { inline const char* f() { return R"(a\nb)"; }\n'
            'const char* r = u8R"x(a)" \' b\\)x"; void g(); }'
        )
        self.assertEqual(
            got, ["inline const char* f();", 'const char* r = u8R"x(a)" \' b\\)x";', "void g();"]
        )
        with self.assertRaises(ValueError):
            decls('namespace n { const char* r = R"(a)"; void g(); R"x(b)"; }')

    def test_an_unterminated_quote_fails_loudly(self) -> None:
        with self.assertRaises(ValueError):
            decls("#error don't\nnamespace n { void f(); }")
        with self.assertRaises(ValueError):
            decls('namespace n { const char* s = "a;\nvoid f(); }')


class Comments(unittest.TestCase):
    def test_block_comment_keeps_a_token_separator(self) -> None:
        self.assertEqual(
            decls("namespace n { int/**/value; }"), decls("namespace n { int value; }")
        )

    def test_comment_inside_a_literal_is_kept(self) -> None:
        self.assertEqual(
            decls('namespace n { const char* s = "a/*b*/c"; }'),
            ['const char* s = "a/*b*/c";'],
        )


class Literals(unittest.TestCase):
    def test_whitespace_inside_a_string_literal_moves_the_record(self) -> None:
        one = decls('namespace n { constexpr const char* s = "a b"; }')
        two = decls('namespace n { constexpr const char* s = "a  b"; }')
        self.assertEqual(one, ['constexpr const char* s = "a b";'])
        self.assertEqual(two, ['constexpr const char* s = "a  b";'])

    def test_punctuation_inside_a_literal_is_kept(self) -> None:
        self.assertEqual(decls('namespace n { auto s = "( x ,y )"; }'), ['auto s = "( x ,y )";'])

    def test_whitespace_outside_literals_still_collapses(self) -> None:
        self.assertEqual(
            decls("namespace n { void f( int a ,int b ) ; }"), ["void f(int a, int b);"]
        )


class Access(unittest.TestCase):
    PUBLIC = "namespace n { class C { public: void f(); }; }"
    PROTECTED = "namespace n { class C { protected: void f(); }; }"

    def test_public_to_protected_moves_the_record(self) -> None:
        self.assertNotEqual(lines(self.PUBLIC), lines(self.PROTECTED))

    def test_protected_members_stay_in_the_record(self) -> None:
        self.assertEqual(
            lines(self.PROTECTED),
            ["x.h | n | class C {", "x.h | n::C (protected) | void f();"],
        )

    def test_public_members_read_as_before(self) -> None:
        self.assertEqual(lines(self.PUBLIC), ["x.h | n | class C {", "x.h | n::C | void f();"])

    def test_private_members_stay_out(self) -> None:
        self.assertEqual(decls("namespace n { class C { void f(); }; }"), ["class C {"])

    def test_protected_reaches_nested_records(self) -> None:
        got = lines("namespace n { class C { protected: struct S { int x; }; }; }")
        self.assertEqual(
            got,
            [
                "x.h | n | class C {",
                "x.h | n::C (protected) | struct S {",
                "x.h | n::C::S (protected) | int x;",
            ],
        )


class Record(unittest.TestCase):
    def test_the_committed_record_matches_core(self) -> None:
        self.assertEqual(api_surface.RECORD.read_text(encoding="utf-8"), api_surface.record())


if __name__ == "__main__":
    unittest.main()
