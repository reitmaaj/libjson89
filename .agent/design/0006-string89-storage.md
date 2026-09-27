# 0006 — JSON strings and keys owned by libstring89

## Representation

Every `JSON89_STRING` node and every object key in a `json89_arena` is now an owned
`string89` value rather than a byte range in the arena block.

- A string node stores a **registry offset** in `base`; `n` remains the byte
  length.
- An object member stores a registry offset in `ko`; `kl` remains the key byte
  length.
- The registry is an intrusive singly linked list of

  ```c
  struct json89_strnode { json89_len next; string89 s; };
  ```

  allocated inside the arena block. Its head is the new `json89_arena.strhead`
  field (`JSON89_BAD` when empty). `json89_arena_destroy` walks the registry,
  `string89_free`s each value, then frees the block.

`json89_arena` is a public struct, so adding `strhead` changes `sizeof` but no
existing field offset or public symbol. Consumers recompile; no API or
semantic break.

## NUL termination

`json89.h` promises that string bytes and keys are NUL-terminated immediately
after their reported length (and `llm89` relies on it). `string89` itself makes no
terminator guarantee, so the arena adds the terminator itself:

1. reserve `len + 1` through `string89_buf`;
2. append the validated bytes;
3. write `data[len] = '\0'` (within the reserved capacity);
4. `string89_take` transfers the block into an owned `string89`;
5. register the `string89` in the arena.

The parser follows the same pattern directly from its builder, so a parsed
string needs no second copy.

## Parser and builder

- `json89_parse_string` builds into a `string89_buf`; ordinary bytes are appended
  with `string89_buf_append`, `\uXXXX` scalars with `string89_buf_append_cp`. The
  buffer is taken and registered on success; any failure frees the buffer (and
  the taken string) and records the error.
- `json89_string_new` and `json89_object_set` validate through `string89_view_init`
  (replacing `unicode89_utf8_valid`) before allocating. `json89_priv_add_string` builds and
  registers the owned value.
- Accessors (`json89_string_value`, `json89_string_length`, `json89_object_key`,
  `json89_object_key_length`) resolve the registry entry and return the `string89`
  data pointer and length, preserving the embedded-NUL and terminator
  contracts.

## Dependency

```text
libunicode89  (Unicode facts)
   ^
libstring89 (validated UTF-8 storage)
   ^
libjson89  (JSON syntax and representation)
   ^
libjsonrpc89 / llm89
```

`json89.h` does not include `string89.h`; the dependency is internal. `libjalg89`
remains an uninterpreted byte-string carrier and has no `string89` or `unicode89`
dependency.

## Failure behavior

Allocation failure at any step marks the arena failed and returns `JSON89_BAD`;
any string already registered stays owned by the arena and is released by
`json89_arena_destroy`. A string whose registration failed is freed by the
caller. The `json89_failed()` / `json89_error()` contract is unchanged.
