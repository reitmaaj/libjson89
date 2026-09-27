# 0005 — Unicode delegation to libunicode89

## Responsibility boundary

`libunicode89` owns Unicode scalar/encoding validity; `libjson89` owns JSON syntax and
representation. The practical parser no longer contains a UTF-8 codec.

| Concern | Owner |
|---|---|
| UTF-8 validity | `unicode89` |
| UTF-8 scalar decode/encode | `unicode89` |
| Unicode scalar validity | `unicode89` |
| UTF-16 surrogate classification / pair -> scalar | `unicode89` |
| JSON `\uXXXX` lexical syntax | `json89` |
| high surrogate must be followed immediately by a second `\uXXXX` | `json89` |
| JSON raw-control rule U+0000..U+001F | `json89` |
| JSON leading BOM policy | `json89` |
| JSON quoting/escaping | `json89` |
| strings stored as UTF-8 bytes | `json89` |
| normalization / case folding | not applied by `json89` |

`json89` does not call `unicode89_normalize_ex` or `unicode89_casefold`: JSON strings preserve
Unicode scalar sequences exactly. `json89` also does not use `unicode89_is_control`,
whose `Cc` set includes DEL and C1; the JSON lexical rule is specifically
U+0000..U+001F.

## Representation invariant

Every `JSON89_STRING` node and every object key in a `json89_arena` contains
well-formed UTF-8. This holds for both routes:

- parser: validates while decoding, then calls the private unvalidated
  `json89_priv_add_string()`;
- builder: `json89_string_new()` and `json89_object_set()` call `unicode89_utf8_valid()`
  at the public boundary before allocating.

Validation happens before allocation, so malformed builder input does not
consume arena storage.

## Dependency

    libunicode89
      ^
    libstring89
      ^
    libjson89
      ^
    libjsonrpc89 / llm89

`json89.h` does not include `unicode89.h` or `string89.h`; no `unicode89` or `string89` type enters
the public JSON89 ABI. This is an implementation/link dependency, not API
coupling. `libjalg89` has no `unicode89` dependency: `S` remains an uninterpreted
byte-string carrier. See `0006-string89-storage.md` for the owned-string storage
layer added on top of this delegation.

## JSON89 ABI compatibility

The migration changes no existing public symbol, struct layout, enum value,
calling convention, or documented semantic. Exactly one public symbol is
added:

```c
json89_len json89_object_key_length(json89_arena *a, json89_len node, json89_len i);
```

A json89 object member already stores its key length explicitly, and the builder
already permits embedded NUL bytes in keys. Without a length accessor those
keys could not be inspected faithfully, and the `libjalg89` json89 bridge
reconstructed key
length with `strlen()`, silently truncating at the first NUL. The accessor
makes the existing representation observable and lets the algebraic bridge
carry keys exactly.

- Source-compatible: existing callers compile unchanged.
- Link-compatible: existing symbols are unchanged; the new symbol is additive.
- Binary-compatible: no public struct/enum/typedef changes; `json89_arena` and
  node indices are untouched.
- Semantic tightening (documented invariant, not an ABI break): builder inputs
  that are not well-formed UTF-8 are now rejected before allocation. Callers
  that previously stored malformed bytes must handle `JSON89_BAD` and
  `json89_failed()`. Parsed documents are unaffected.

## Source-level deletion criterion

After the migration, `src/*.c` contains no UTF-8
encoding/decoding algorithm: no lead-length classification, continuation
checks, overlong checks, scalar encoder, surrogate predicates, or surrogate
arithmetic. The only Unicode operations are calls to `unicode89_utf8_decode`,
`unicode89_utf8_encode`, `unicode89_utf8_valid`, `unicode89_utf16_is_high_surrogate`,
`unicode89_utf16_is_low_surrogate`, and `unicode89_utf16_decode_pair`. The
`just unicode-audit` tripwire enforces this.
