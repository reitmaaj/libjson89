CC := env_var_or_default("CC", "cc")
GREEN := env_var_or_default("GREEN", "../green/.agent/tmp/build/green")
UNICODE89 := env_var_or_default("UNICODE89", "../libunicode89")
UNICODE89LIB := UNICODE89 + "/build/libunicode89.a"
STRING89 := env_var_or_default("STRING89", "../libstring89")
STRING89INC := STRING89 + "/include"
STRING89LIB := STRING89 + "/build/libstring89.a"
UNICODE89LIB32 := UNICODE89 + "/build/32/libunicode89.a"
STRING89LIB32 := STRING89 + "/build/32/libstring89.a"
SSE32 := "-msse2 -mfpmath=sse"
STRICT := "-std=c89 -pedantic-errors -Wall -Wextra -Werror -Wconversion -Wsign-conversion -Wstrict-prototypes -Wmissing-prototypes -Wold-style-definition -Wundef -Wshadow -Wformat=2 -Wno-long-long"

default: build

# Build the sibling libstring89 dependency (validated UTF-8 storage). libstring89
# builds libunicode89 (Unicode facts) first.
deps:
	cd {{STRING89}} && just build

# Practical core archive consumed by downstream projects (libjsonrpc89 and
# friends) so they depend on the public header plus build/libjson89.a instead of
# individual source files.
LIB := "src/json89_parse.c src/json89_value.c src/json89_print.c src/json89_status.c src/json89_owned.c"

SRC := "src/json89_parse.c src/json89_value.c src/json89_print.c src/json89_status.c src/json89_owned.c src/json89_main.c"

# Compile the CLI (library sources + main).
build: deps
	mkdir -p build
	{{CC}} {{STRICT}} -Iinclude -Isrc -I{{UNICODE89}}/include -I{{STRING89INC}} -o build/json89 {{SRC}} {{STRING89LIB}} {{UNICODE89LIB}}

# Build the static archive of the practical core.
lib: deps
	mkdir -p build/lib
	@for f in {{LIB}}; do \
	    o=build/lib/$(basename "$f" .c).o; \
	    {{CC}} {{STRICT}} -Iinclude -Isrc -I{{UNICODE89}}/include -I{{STRING89INC}} -c "$f" -o "$o" || exit 1; \
	done
	ar rcs build/libjson89.a build/lib/*.o

# Unit tests, each linked with the non-main library sources.
test: build
	@for t in test/unit/test_*.c; do \
	    [ -e "$t" ] || continue; \
	    name=$(basename "$t" .c); \
	    {{CC}} {{STRICT}} -Iinclude -I{{UNICODE89}}/include -I{{STRING89INC}} -Itest/unit -o build/$name "$t" src/json89_parse.c src/json89_value.c src/json89_print.c src/json89_status.c src/json89_owned.c {{STRING89LIB}} {{UNICODE89LIB}} || exit 1; \
	    ./build/$name || exit 1; \
	done
	@for s in test/e2e/*.sh; do \
	    [ -e "$s" ] || continue; \
	    sh "$s" ./build/json89 || exit 1; \
	done
# Build the sibling libstring89 dependency for ILP32 (which builds libunicode89).
deps32:
	cd {{STRING89}} && just build32

# Best-effort 32-bit static archive of the practical core. The SSE2 math
# flags give i386 the same binary64 semantics as x86-64 (plain x87 keeps
# excess precision in double comparisons).
lib32: deps32
	@mkdir -p build/32; \
	if ! printf '#include <stdio.h>\nint main(void){return 0;}\n' | {{CC}} -m32 {{SSE32}} -x c - -o build/32/probe 2>/dev/null; then \
	    echo "lib32: SKIPPED: no 32-bit SSE2 toolchain (install gcc multilib)"; \
	    exit 0; \
	fi; \
	mkdir -p build/32/lib; \
	for f in {{LIB}}; do \
	    o=build/32/lib/$(basename "$f" .c).o; \
	    {{CC}} {{STRICT}} -m32 {{SSE32}} -Iinclude -Isrc -I{{UNICODE89}}/include -I{{STRING89INC}} -c "$f" -o "$o" || exit 1; \
	done; \
	ar rcs build/32/libjson89.a build/32/lib/*.o; \
	echo "lib32: ok"

# Compile the 32-bit CLI (library sources + main).
build32: lib32
	@if [ ! -f build/32/libjson89.a ]; then exit 0; fi; \
	{{CC}} {{STRICT}} -m32 {{SSE32}} -Iinclude -Isrc -I{{UNICODE89}}/include -I{{STRING89INC}} -o build/32/json89 {{SRC}} {{STRING89LIB32}} {{UNICODE89LIB32}}

# Unit tests and e2e scripts on ILP32.
test32: build32
	@if [ ! -f build/32/json89 ]; then exit 0; fi; \
	for t in test/unit/test_*.c; do \
	    [ -e "$t" ] || continue; \
	    name=$(basename "$t" .c); \
	    {{CC}} {{STRICT}} -m32 {{SSE32}} -Iinclude -I{{UNICODE89}}/include -I{{STRING89INC}} -Itest/unit -o "build/32/$name" "$t" src/json89_parse.c src/json89_value.c src/json89_print.c src/json89_status.c src/json89_owned.c {{STRING89LIB32}} {{UNICODE89LIB32}} || exit 1; \
	    ./build/32/$name || exit 1; \
	done; \
	for s in test/e2e/*.sh; do \
	    [ -e "$s" ] || continue; \
	    sh "$s" ./build/32/json89 || exit 1; \
	done

# Stress suite: JSONTestSuite corpus, adversarial inputs, RFC conformance.
corpus: build
	sh test/e2e/corpus.sh ./build/json89
# ASan + UBSan build of the practical library and unit tests (clang runtime).
# The stack limit is raised: the corpus differential parses depth-bomb files
# whose arena-parser recursion (bounded by JSON89_MAX_DEPTH) needs more
# headroom under ASan's inflated frames.
sanitize: deps
	mkdir -p build/asan
	@for t in test/unit/test_*.c; do \
	    [ -e "$t" ] || continue; \
	    name=$(basename "$t" .c); \
	    clang -std=c99 -fsanitize=address,undefined -fno-omit-frame-pointer -g \
	        -Iinclude -I{{UNICODE89}}/include -I{{STRING89INC}} -Itest/unit \
	        -o "build/asan/$name" "$t" src/json89_parse.c src/json89_value.c src/json89_print.c src/json89_status.c src/json89_owned.c \
	        {{STRING89LIB}} {{UNICODE89LIB}} || exit 1; \
	    (ulimit -s 65536; ASAN_OPTIONS=detect_leaks=1 "build/asan/$name") || exit 1; \
	done

# Valgrind leak/error pass over the owned-value suites.
valgrind: build
	@if ! command -v valgrind >/dev/null 2>&1; then \
	    echo "valgrind: SKIPPED (valgrind not installed)"; \
	    exit 0; \
	fi; \
	for t in test/unit/test_owned*.c; do \
	    [ -e "$t" ] || continue; \
	    name=vg_$(basename "$t" .c); \
	    {{CC}} -g -std=c99 -Iinclude -I{{UNICODE89}}/include -I{{STRING89INC}} -Itest/unit \
	        -o "build/$name" "$t" src/json89_parse.c src/json89_value.c src/json89_print.c src/json89_status.c src/json89_owned.c \
	        {{STRING89LIB}} {{UNICODE89LIB}} || exit 1; \
	    valgrind --leak-check=full --error-exitcode=1 -q "./build/$name" || exit 1; \
	done; \
	echo "valgrind: ok"

fuzz: build
	sh test/e2e/fuzz.sh ./build/json89

rfc8259: build
	sh test/e2e/rfc8259.sh ./build/json89

# Unicode delegation tripwire: no UTF-8/UTF-16 algorithm may return to src/.
unicode-audit:
	sh scripts/unicode-audit.sh

# green-compliance gate: the seven-cell matrix (C89/C23 x gcc/clang),
# clang-tidy semantic suite, canonical format, and the Unicode tripwire.
check: unicode-audit green

# Generate gcc + clang compile databases for the green toolchain.
green-db:
	sh scripts/gen-green-db.sh {{SRC}}

# green: strict C89∩C23 profile matrix, semantic tidy, and canonical format.
green: green-db
	{{GREEN}} check

lint:
	@for f in test/*.sh test/*/*.sh scripts/*.sh; do \
	    [ -e "$f" ] || continue; \
	    shellcheck -s sh "$f" || exit 1; \
	    shellcheck -s bash "$f" || exit 1; \
	done
	@for f in src/*.c include/*.h test/*/*.c; do \
	    clang-format --dry-run --Werror "$f" || { echo "needs formatting: $f"; exit 1; }; \
	done
	@sh scripts/unicode-audit.sh

format:
	@for f in src/*.c include/*.h test/*/*.c; do clang-format -i "$f"; done

clean:
	rm -rf build

# Family API convention check: source rules plus this archive's
# exported-symbol classification.
api-convention: lib
	sh scripts/check-api-convention.sh --symbols --lib .

# CONVENTIONS.md section 14 error-surface check.
error-convention:
	sh scripts/check-error-convention.sh --lib .
