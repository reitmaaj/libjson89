# 0007-owned-value-design

Design for the `json89/value.h` owned-value extension.

## Files

```text
include/json89/value.h   public extension header
src/json89_owned.c       implementation (one node kind family)
test/unit/test_owned*.c  unit, failure, exhaustive, stress, conversion
```

`src/json89_owned.c` is a separate translation unit from the arena builder
`src/json89_value.c`.

## Representation (ABI-private)

One allocation per value; every payload lives inline:

```c
struct json89_value
{
    unsigned long refs;
    void *free_ctx;
    void (*free_fn)(void *ctx, void *ptr);
    json89_value_kind kind;
    union {
        int boolean;
        double number;
        struct { char *bytes; size_t len; } string;
        struct { json89_value **items; size_t count; } array;
        struct { struct json89_member *members; size_t count; } object;
    } u;
};
```

`struct json89_member` holds `{ char *key; size_t key_len; json89_value *value; }`.

Rationale: the node needs only its `free` callback and context at
destruction time (never `alloc`/`realloc`), so it stores exactly that
pair. Refcounts make arbitrary acyclic subtree sharing safe; cycles are
unconstructible because parents are built only from already-existing
children.

## Ownership rules

- Constructors borrow input children and retain them on success.
- `retain(NULL)` and `release(NULL)` do nothing.
- `release` on the last reference frees exactly one subtree once.
- Child pointers obtained from readers are borrowed.

## Iterative destruction

Release uses an explicit worklist: a small embedded buffer with a
heap-grown overflow chunk. Popping a node decrements each child's
refcount and pushes children that reach zero; the node is then freed.
No recursion, so releasing a depth-10000 chain cannot exhaust the C
stack; shared subtrees are destroyed exactly once via the refcount.

## Validation order

- Object construction scans members for duplicate keys by byte-exact
  comparison over `key_len` (embedded NULs participate).
- String and key bytes are validated as UTF-8 via a borrowed
  `string89_view` before any allocation; malformed input never allocates.
- Numbers are accepted only when finite (`value == value && |value| <= DBL_MAX`).

## Fallible API shape

Every constructor returns `json89_status` and writes exactly one owned
value through `*out` on `JSON89_OK`. On failure `*out` is unchanged, no
input reference changes, and every temporary allocation is released.
Failures: `JSON89_ENOMEM`, `JSON89_EINVAL`, `JSON89_EINTERNAL`.

## Document conversion

`json89_value_from_node(json89_arena *arena, json89_len node,
const json89_alloc *al, json89_value **out)` converts an arena node via
an iterative work stack — no recursion — so arena trees near
`JSON89_MAX_DEPTH` convert safely. It reads the arena but does not
modify it. `json89_value_parse` runs `json89_parse` and maps
`JSON89_BAD` through `json89_arena_status` to `JSON89_EFORMAT` or
`JSON89_ENOMEM`.

Kind mapping: NULL→VALUE_NULL, FALSE/TRUE→VALUE_BOOLEAN,
INTEGER/FLOAT→VALUE_NUMBER, STRING→VALUE_STRING, ARRAY→VALUE_ARRAY,
OBJECT→VALUE_OBJECT. Order and bytes (including embedded NULs) are
preserved exactly.

## Allocator

```c
typedef struct json89_value_alloc
{
    void *(*alloc)(void *ctx, size_t size);
    void *(*realloc)(void *ctx, void *ptr, size_t size);
    void (*free)(void *ctx, void *ptr);
    void *ctx;
} json89_value_alloc;
```

A NULL `al` selects malloc/realloc/free. There is no public `failed`
side channel; failures surface only as statuses. The implementation
stores enough allocator provenance (free callback + context) in each
value for `json89_value_release` to reclaim it without an allocator
argument.

## Non-goals

No persistent set/remove, no generic equality or ordering, no folds, no
rendering. Rendering stays out of phase 1; JML rendering carries language
policy (sorted keys, finite enforcement, binary64 formatting).
