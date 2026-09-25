# 0007 — status scenarios (CONVENTIONS.md section 14)

## SCENARIO J-STATUS-1 — structured classification

GIVEN a libj89 arena
WHEN an operation succeeds THEN `j89_arena_status` returns `J89_OK`
AND WHEN parsing fails THEN it returns `J89_EFORMAT`
AND WHEN a builder rejects invalid UTF-8 THEN it returns `J89_EINVAL`
AND WHEN allocation fails THEN it returns `J89_ENOMEM`.

## SCENARIO J-STATUS-2 — the sentinel and the channel agree

GIVEN `J89_BAD` as the node sentinel
WHEN an operation returns `J89_BAD`
THEN the arena records the structured classification
AND `j89_failed`/`j89_error` remain the diagnostic text and allocation flag.

## SCENARIO J-STATUS-3 — explicit stable values

GIVEN the public `j89_status` enum
WHEN it is inspected
THEN every enumerator carries an explicit numeric value
AND `J89_OK` is zero and every failure is negative.

## SCENARIO J-STATUS-4 — inspection functions are total

GIVEN `j89_status_name` and `j89_status_message`
WHEN they receive a known or unknown value
THEN each returns a non-NULL pointer to immutable static storage
AND `j89_status_name` returns the stable token for known values and
    `"UNKNOWN"` otherwise.

## SCENARIO J-STATUS-5 — portable profile

GIVEN libj89 declares the portable status profile
WHEN any operation runs
THEN the library neither reads nor writes `errno`.
