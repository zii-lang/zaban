# ZLang parser conformance

This file tracks every known difference between the
[grammar](https://zii-lang.github.io/design/docs/language/grammar) (the spec, kept in the
[design repository](https://github.com/zii-lang/design) under `docs/language/`) and the
lexer and parser in `lib/Z/Zaban/Langs/ZLang/`. An item is deleted when the code
is fixed or the grammar changes.

As of 2026-12-22 every production of the grammar is implemented, including
signature files (`ZParser::parse_signature()`). `tests/Zaban/Langs/ZLang/Parser.cpp`
covers each section.

## Known differences

| # | Where | Difference |
|---|-------|------------|
| K1 | `Lexer_merge_impl.cpp` | When a source is lexed in several buffers, a word or number that is cut at the seam is joined only when both halves are identifiers, or both are numbers. `let` + `ter`, `x` + `if`, `0` + `xff` and `1` + `e5` stay two tokens. A single buffer is not affected. |
| K2 | `Lexer_scan_continue_impl.cpp` | A number that runs into a letter is one malformed token (`0b102`, `1else`). By longest match alone, `1else` would be `1` and `else`. |
| K3 | `Parser.cpp` | Constructs nested more than `ZParser::MAX_NESTING` levels deep are rejected, because the parser recurses. |

## Left to the checker

The parser accepts these, because the grammar calls them static checks or says
nothing about them:

- `pub` inside a block or in `main.z` (U11, U21), and statements at the top
  level of files other than `main.z` (U20).
- `self` outside the first parameter of a trait or enforce function (R8).
- `let const x;` without an initializer (M1).
- An assignment whose left side is not a place.
- A `char` literal whose character needs more than one byte (S2).
- An array size that is not a constant (K13).

## Interpretations

- **D-b.** The grammar says to re-parse `(a + 1) == 2` as an expression. The
  parser gets the same tree without a second pass: a group that held a plain
  expression becomes the first operand of the longer one. This also holds for
  nested groups, `((a + 1)) == 2`.
- **D-c.** `([1, 2] == x)` is allowed only when the `[` directly follows the
  `(`. In `(a and [1, 2] == x)` the `[` starts a function condition.
- **L3.** `?&`, `?|`, `?!` and `!!` are split where the grammar expects `?` or
  `!`. What is left is matched again with the next token, so `x?&&y` is
  `x? && y`. `x???y` still needs a space: `x? ?? y`.
