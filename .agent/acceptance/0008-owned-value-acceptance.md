# 0008 — owned-value acceptance (`json89/value.h`)

Run `just test`, `just sanitize`, `just valgrind`, and `just green` in
`libjson89`.

## Must exhibit

- A1. Every scalar constructor returns `JSON89_OK` with one owned value.
- A2. `json89_value_number_new` returns `JSON89_EINVAL` for NaN and
      infinities and `JSON89_OK` for ±0 and DBL_MAX/DBL_MIN magnitudes.
- A3. `json89_value_string_new` preserves embedded NUL bytes and rejects
      malformed UTF-8 with `JSON89_EINVAL` before allocating.
- A4. `json89_value_array_new` preserves order, retains children, and
      accepts `count == 0` with `items == NULL`; out-of-range reads return
      NULL.
- A5. `json89_value_object_new` preserves member order, rejects duplicate
      keys (byte-exact, embedded-NUL-aware) with `JSON89_EINVAL`, and
      accepts `count == 0` with `members == NULL`.
- A6. `json89_value_retain`/`json89_value_release` are NULL-safe; children
      survive the caller's release; shared subtrees are freed exactly once.
- A7. Releasing a depth-10000 chain succeeds under a small stack.
- A8. The fail-on-N campaign covers every allocation site of every
      constructor and both conversion entry points: documented status,
      unchanged `*out`, unchanged input references, allocation count ==
      free count.
- A9. The bounded exhaustive generator (scalars {null,false,true,0,-0,1,
      "","a","\u0000","é"}, arrays 0-2, objects 0-2 over keys {"","a","b"},
      depth 0-3) reproduces its reference model through construct, inspect,
      share, and release permutations.
- A10. Every accepted corpus document converts to an owned tree identical
      to the arena tree (kind, bytes, order), and the accept/reject verdict
      of `json89_value_parse` agrees with `json89_parse` across the whole
      corpus.

## Must reject (unacceptable behavior)

- B1. A constructor succeeding with a non-finite number.
- B2. A constructor accepting malformed UTF-8 in a string or key.
- B3. An object constructed with duplicate keys (any byte content).
- B4. A failed constructor leaving a partial value reachable or changing
      input reference counts.
- B5. A double free or leak under the failure campaign, ASan, or Valgrind.
- B6. Recursive destruction that can exhaust the C stack on a valid deep
      value.
- B7. Any fold, map, equality, ordering, dictionary, or rendering API in
      `json89/value.h`.
