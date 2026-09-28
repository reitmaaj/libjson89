# 0002-owned-value-stakeholders

## STAKEHOLDER JML evaluator author

AS the JML evaluator
I WANT an owned, reference-counted JSON value with allocator support and
direct indexed array/object traversal
SO THAT values can cross evaluator and capability boundaries without
borrowing a parse arena, and without folding into temporary vectors.

## STAKEHOLDER JML capability host

AS an embedding host writing a capability handler
I WANT request and response values that are independently owned and
releasable without re-supplying the allocator
SO THAT responses cross the host boundary safely.

## STAKEHOLDER libjson89 maintainer

AS the libjson89 maintainer
I WANT the owned-value extension to reuse the existing parser and string
validation, to reject malformed UTF-8 and non-finite numbers, and to keep
the existing `json89.h` API untouched
SO THAT conformance guarantees are inherited, not re-derived.

## STAKEHOLDER language implementor

AS a language implementor over JSON
I WANT the representation layer to stay policy-free
SO THAT unique-key records, canonical ordering, equality, and rendering
remain my own responsibility.
