# 0008 — owned-value scenarios (`json89/value.h`)

## SCENARIO J-OWNED-1 — scalar construction

GIVEN `json89_value_null_new`, `json89_value_boolean_new`, and
`json89_value_number_new`
WHEN they are called with a valid argument
THEN each returns `JSON89_OK` and `*out` holds exactly one owned value
AND the readers report the constructed kind and payload.

## SCENARIO J-OWNED-2 — non-finite rejection

GIVEN `json89_value_number_new`
WHEN it receives NaN or an infinity
THEN it returns `JSON89_EINVAL` and `*out` is unchanged.

## SCENARIO J-OWNED-3 — string UTF-8 validation

GIVEN `json89_value_string_new`
WHEN the bytes are malformed UTF-8
THEN it returns `JSON89_EINVAL`, `*out` is unchanged
AND no allocation is attempted
AND WHEN the bytes are valid with an embedded NUL
THEN construction succeeds and the NUL is preserved.

## SCENARIO J-OWNED-4 — array construction

GIVEN `json89_value_array_new`
WHEN given borrowed children
THEN the result retains every child, preserves order, and reports the
exact count
AND `count == 0` accepts `items == NULL`
AND indexed reads return NULL out of range.

## SCENARIO J-OWNED-5 — object construction

GIVEN `json89_value_object_new`
WHEN given borrowed (key, value) members
THEN the result retains every child, preserves member order, and reports
the exact count
AND duplicate keys (including embedded NULs) are rejected with
`JSON89_EINVAL`
AND `count == 0` accepts `members == NULL`
AND lookups compare complete key byte strings.

## SCENARIO J-OWNED-6 — ownership transfer

GIVEN `x` and an array built from `[x]`
WHEN the caller releases `x`
THEN the borrowed array element remains valid
AND releasing the array afterwards frees the subtree exactly once.

## SCENARIO J-OWNED-7 — shared subtrees

GIVEN `x` retained by several containers
WHEN the containers are released in any order
THEN `x` survives while any retaining container survives
AND is freed exactly when its final reference disappears.

## SCENARIO J-OWNED-8 — deep destruction

GIVEN a value chain nested to `JSON89_MAX_DEPTH`
WHEN the root is released under a deliberately small process stack
THEN the release completes without stack exhaustion and leaks nothing.

## SCENARIO J-OWNED-9 — failure atomicity

GIVEN any constructor or conversion with a fail-on-N allocator
WHEN allocation N fails
THEN the documented status is returned, `*out` is unchanged, input
references are unchanged
AND every temporary allocation is released (allocation count == free count).

## SCENARIO J-OWNED-10 — document conversion

GIVEN an arena tree produced by `json89_parse`
WHEN `json89_value_from_node` converts it
THEN kinds map per the documented table, bytes and order are identical
AND `json89_value_parse` accepts and rejects exactly the inputs
`json89_parse` accepts and rejects, with the same error class.
