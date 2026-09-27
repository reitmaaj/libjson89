# 0007 — status scenarios (CONVENTIONS.md section 14)

## SCENARIO J-STATUS-1 — structured classification

GIVEN a libjson89 arena
WHEN an operation succeeds THEN `json89_arena_status` returns `JSON89_OK`
AND WHEN parsing fails THEN it returns `JSON89_EFORMAT`
AND WHEN a builder rejects invalid UTF-8 THEN it returns `JSON89_EINVAL`
AND WHEN allocation fails THEN it returns `JSON89_ENOMEM`.

## SCENARIO J-STATUS-2 — the sentinel and the channel agree

GIVEN `JSON89_BAD` as the node sentinel
WHEN an operation returns `JSON89_BAD`
THEN the arena records the structured classification
AND `json89_failed`/`json89_error` remain the diagnostic text and allocation flag.

## SCENARIO J-STATUS-3 — explicit stable values

GIVEN the public `json89_status` enum
WHEN it is inspected
THEN every enumerator carries an explicit numeric value
AND `JSON89_OK` is zero and every failure is negative.

## SCENARIO J-STATUS-4 — inspection functions are total

GIVEN `json89_status_name` and `json89_status_message`
WHEN they receive a known or unknown value
THEN each returns a non-NULL pointer to immutable static storage
AND `json89_status_name` returns the stable token for known values and
    `"UNKNOWN"` otherwise.

## SCENARIO J-STATUS-5 — portable profile

GIVEN libjson89 declares the portable status profile
WHEN any operation runs
THEN the library neither reads nor writes `errno`.
