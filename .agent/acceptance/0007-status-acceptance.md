# 0007 — status acceptance (CONVENTIONS.md section 14)

Run `just test` and `just green` in `libjson89`.

## Must exhibit

- A1. `JSON89_OK == 0` and every `json89_status` failure is negative.
- A2. Every `json89_status` enumerator carries an explicit numeric value.
- A3. `json89_arena_status()` returns `JSON89_OK` on a clean arena, `JSON89_EFORMAT`
      after a parse failure, and `JSON89_EINVAL` after a builder rejects
      invalid UTF-8.
- A4. `json89_status_name()` returns `"OK"`, a stable failure token, and
      `"UNKNOWN"` for an unknown value; it is total and allocation-free.
- A5. `json89_status_message()` returns non-NULL static text for every input.
- A6. `just check-error-convention --lib libjson89` reports
      `error-convention: ok`.

## Must reject (unacceptable behavior)

- B1. A `json89_status` failure with a positive value.
- B2. A `json89_status` enumerator without an explicit value.
- B3. A `JSON89_BAD` return whose arena records no classification.
- B4. `json89_status_name()` returning NULL for an unknown value.
- B5. Any `errno` read or write in the library.
