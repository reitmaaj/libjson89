# 0002-owned-value-concept

`json89/value.h` adds an owned, immutable JSON value representation to
libjson89, alongside the existing arena document model in `json89.h`.

## Purpose

The arena model serves parse/build/render workloads where one document
lifetime suffices. JML and other consumers need values that outlive the
document they were parsed from and that cross evaluator and capability
boundaries independently. The owned-value extension provides exactly that:
a value is a `json89_value` with its own reference count and its own
allocator provenance, shareable across owners, immutably constructed
bottom-up.

## Domain

```text
Value =
      Null
    | Boolean
    | Number(double)
    | String(UTF-8 bytes)
    | Array(Value*)
    | Object((UTF-8 key, Value)*)
```

The public `json89_value_kind` deliberately differs from `json89_kind`:
the document parser distinguishes integer syntax from floating syntax,
while the owned domain carries one binary64 number carrier. Parsing `1`
and `1.0` therefore produces the same owned semantic number.

## Layering

```text
libjson89
    json89.h      RFC 8259 parse/render, arena document model
    json89/value.h owned immutable values, refcounted, conversion from
                  parsed documents, convenience parse-to-value
```

Policy (unique-key records, canonical ordering, structural equality,
numeric policy, rendering conventions) is explicitly not here; it belongs
to the language layer (JML) built on top.

## Explicitly out of scope

No folds, maps, catamorphisms, result carriers, generic equality or
ordering, dictionary semantics, path/query APIs, or Unicode scalar
indexing. These are either unneeded or language policy.
