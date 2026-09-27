#!/bin/sh -eu
# unicode-audit.sh - no UTF-8/UTF-16 algorithm may remain in the practical
# json89 sources. Unicode facts are delegated to libunicode89.
#
# The negative requirement of the delegation migration: lead-length
# classification, continuation checks, scalar encoders, surrogate predicates,
# and surrogate arithmetic must not reappear here.

ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
PATTERN='json89_utf8_encode|json89_lead_len|json89_cont_byte_ok|json89_is_high|json89_is_low|0xD800|0xDBFF|0xDC00|0xDFFF'

if grep -REn "$PATTERN" "$ROOT/src"; then
    echo "unicode-audit: UTF-8/UTF-16 algorithm found in json89 sources" >&2
    exit 1
fi
echo "unicode-audit: clean"
