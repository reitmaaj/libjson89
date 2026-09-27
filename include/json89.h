#ifndef JSON89_H
#define JSON89_H

#include <stddef.h>

/* libjson89: a minimal, strict-C89 JSON parser and builder.
 *
 * Subset: object, array, string (escapes, \uXXXX, UTF-8), integer,
 * fractional/exponent number (FLOAT), true, false, null.
 *
 * String values and object keys stored in a json89_arena are always well-formed
 * UTF-8. This invariant covers both parsed input and values created through
 * the public builder API.
 *
 * Parsing validates raw UTF-8 and JSON \uXXXX escapes. A UTF-16 high
 * surrogate in a \u escape must be followed immediately by a second \u escape
 * containing a low surrogate; lone or malformed surrogates are rejected.
 *
 * The builder validates bytes supplied to json89_string_new() and object keys
 * supplied to json89_object_set(). Invalid UTF-8 is rejected before any bytes
 * are stored.
 *
 * JSON strings are not normalized, case-folded, or otherwise Unicode-
 * transformed. Valid UTF-8 byte sequences are preserved exactly as supplied,
 * except that JSON escape notation is decoded to the UTF-8 bytes it denotes.
 *
 * A single leading UTF-8 BOM in parser input is ignored. Duplicate object keys
 * are rejected by the parser.
 *
 * All numbers are held in IEEE-754 binary64 (`double`), exact for every
 * integer |n| <= 2^53. An integer token whose magnitude exceeds 2^53 is
 * rejected (rather than approximated), so every accepted integer is exact.
 * This range/precision limit is permitted by RFC 8259 section 6, which
 * expects implementations to provide no more precision than `double`.
 *
 * Numbers with a fraction or exponent are held in a `double` as well; a
 * number whose magnitude exceeds DBL_MAX is rejected (no infinity/NaN).
 *
 * Nesting of arrays/objects is limited to JSON89_MAX_DEPTH to protect the
 * recursive-descent parser from exhausting the call stack. Input nested
 * deeper is rejected with an error rather than terminating the process.
 */

#define JSON89_MAX_DEPTH 10000

typedef double
    json89_int; /* integer value; exact for |n| <= 2^53, else rejected */
typedef size_t json89_len; /* lengths and node indices */

typedef enum json89_kind
{
    JSON89_NULL = 0,
    JSON89_FALSE,
    JSON89_TRUE,
    JSON89_INTEGER,
    JSON89_FLOAT,
    JSON89_STRING,
    JSON89_ARRAY,
    JSON89_OBJECT
} json89_kind;

#define JSON89_BAD ((json89_len) - 1)

#define JSON89_ERR_LEN 128

/* Structured classification of the most recent arena failure
 * (CONVENTIONS.md section 14). JSON89_OK is zero; every failure is negative.
 * JSON89_BAD remains the node sentinel: it means "no node" and records the
 * classification in the arena. json89_failed/json89_error remain the diagnostic
 * text and allocation flag. */
typedef enum json89_status
{
    JSON89_OK = 0,
    JSON89_ENOMEM = -1,
    JSON89_EFORMAT = -2,
    JSON89_EINVAL = -3,
    JSON89_ESTATE = -4,
    JSON89_EINTERNAL = -5
} json89_status;

typedef struct json89_arena
{
    void *mem;          /* growable block */
    json89_len cap;     /* bytes allocated */
    json89_len off;     /* next free byte */
    json89_len strhead; /* owned-string registry head, JSON89_BAD if empty */
    char err[JSON89_ERR_LEN]; /* last error message, "" if none */
    int failed;               /* allocation failed */
    json89_status status; /* structured classification of the last failure */
} json89_arena;

void json89_arena_init(json89_arena *a);
void json89_arena_destroy(json89_arena *a);
const char *json89_error(json89_arena *a);
int json89_failed(json89_arena *a);

/* Structured classification of the last failure, or JSON89_OK when none. */
json89_status json89_arena_status(const json89_arena *a);

/* Stable ASCII token, e.g. "OK" or "ENOMEM"; "UNKNOWN" for any other value.
 * Immutable static storage; allocation free; total. */
const char *json89_status_name(json89_status status);

/* Human-readable static text; wording is not part of the contract.
 * Immutable static storage; allocation free; total. */
const char *json89_status_message(json89_status status);

/* Parse `len` bytes of `buf`. Returns the root node index, or JSON89_BAD on
 * a syntax error (message recorded via json89_error). */
json89_len json89_parse(const char *buf, json89_len len, json89_arena *a);

/* Node accessors. */
json89_kind json89_kind_of(json89_arena *a, json89_len node);
json89_int json89_int_value(json89_arena *a, json89_len node);
double json89_double_value(json89_arena *a, json89_len node);
/* Returned string bytes and object keys contain well-formed UTF-8 and are
 * NUL-terminated immediately after their reported byte length.
 *
 * A string or key may contain embedded NUL bytes; callers must use
 * json89_string_length / json89_object_key_length rather than strlen(). */
const char *json89_string_value(json89_arena *a, json89_len node);
json89_len json89_string_length(json89_arena *a, json89_len node);
json89_len json89_array_length(json89_arena *a, json89_len node);
json89_len json89_array_get(json89_arena *a, json89_len node, json89_len i);
json89_len json89_object_length(json89_arena *a, json89_len node);
const char *json89_object_key(json89_arena *a, json89_len node, json89_len i);
json89_len json89_object_key_length(json89_arena *a, json89_len node,
                                    json89_len i);
json89_len json89_object_value(json89_arena *a, json89_len node, json89_len i);
json89_len json89_object_find(json89_arena *a, json89_len node,
                              const char *key);

/* Render node (or just value) as JSON text into the growable `out`
 * arena. `compact` selects minimal output. Returns 0 on success.
 * Rendering a tree nested beyond JSON89_MAX_DEPTH fails cleanly with a
 * nonzero return (no stack overflow) and a message via json89_error. */
int json89_render(json89_arena *a, json89_len node, int compact,
                  json89_arena *out);

/* ------------------------------------------------------------------ */
/* Builder API (construction).                                         */
/*                                                                     */
/* Build a JSON tree in a single arena `a`, then emit it with          */
/* json89_render into a separate output arena. `count` is the fixed       */
/* number of members (object) or elements (array); each slot MUST be   */
/* assigned exactly once via json89_object_set / json89_array_set before     */
/* rendering. All allocations share the arena and are released by      */
/* json89_arena_destroy.                                                  */
/*                                                                     */
/* String values and object keys supplied through this API must        */
/* contain well-formed UTF-8; the builder validates them and never     */
/* stores malformed UTF-8. Validation happens before allocation, so    */
/* rejected input does not consume arena storage.                      */
/*                                                                     */
/* On allocation or validation failure the arena is marked failed and  */
/* a message is recorded via json89_error. Once failed, callers must not  */
/* treat later builder results as valid.                               */

json89_len json89_object_new(json89_arena *a, json89_len count);
json89_len json89_array_new(json89_arena *a, json89_len count);

/* Create a JSON string from bytes[0..len).
 *
 * The byte sequence may contain embedded NUL bytes but must contain
 * well-formed UTF-8.
 *
 * On success, returns a string node. The stored byte sequence has exactly len
 * data bytes followed internally by an additional NUL terminator.
 *
 * On malformed UTF-8 or allocation failure, returns JSON89_BAD, marks the arena
 * failed, and records a message via json89_error. UTF-8 validation happens
 * before allocation, so malformed input does not consume arena storage. */
json89_len json89_string_new(json89_arena *a, const char *bytes,
                             json89_len len);

json89_len json89_integer_new(json89_arena *a, json89_int v);
json89_len json89_double_new(json89_arena *a, double v);
json89_len json89_bool_new(json89_arena *a, int v);

/* Create a JSON null node. On allocation failure returns JSON89_BAD and marks
 * the arena failed. */
json89_len json89_null_new(json89_arena *a);

/* Assign child to one array slot. */
void json89_array_set(json89_arena *a, json89_len array, json89_len index,
                      json89_len child);

/* Assign one object member.
 *
 * key[0..keylen) may contain embedded NUL bytes but must contain well-formed
 * UTF-8.
 *
 * The key is validated before allocation or modification of the object slot.
 * On malformed UTF-8 or allocation failure, the arena is marked failed and the
 * target slot is left unchanged.
 *
 * The value node is borrowed from the same arena; ownership remains with the
 * arena. */
void json89_object_set(json89_arena *a, json89_len object, json89_len index,
                       const char *key, json89_len keylen, json89_len value);

#endif
