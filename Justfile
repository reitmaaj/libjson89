CC := env_var_or_default("CC", "cc")
GREEN := env_var_or_default("GREEN", "../green/.agent/tmp/build/green")
U89 := env_var_or_default("U89", "../libu89")
U89LIB := U89 + "/build/libu89.a"
STR89 := env_var_or_default("STR89", "../libstr89")
STR89INC := STR89 + "/include"
STR89LIB := STR89 + "/build/libstr89.a"
U89LIB32 := U89 + "/build/32/libu89.a"
STR89LIB32 := STR89 + "/build/32/libstr89.a"
SSE32 := "-msse2 -mfpmath=sse"
STRICT := "-std=c89 -pedantic-errors -Wall -Wextra -Werror -Wconversion -Wsign-conversion -Wstrict-prototypes -Wmissing-prototypes -Wold-style-definition -Wundef -Wshadow -Wformat=2 -Wno-long-long"

default: build

# Build the sibling libstr89 dependency (validated UTF-8 storage). libstr89
# builds libu89 (Unicode facts) first.
deps:
	cd {{STR89}} && just build

# Practical core archive consumed by downstream projects (libjrpc89 and
# friends) so they depend on the public header plus build/libj89.a instead of
# individual source files.
LIB := "src/j89_parse.c src/j89_value.c src/j89_print.c src/j89_status.c"

SRC := "src/j89_parse.c src/j89_value.c src/j89_print.c src/j89_status.c src/j89_main.c"

# Compile the CLI (library sources + main).
build: deps
	mkdir -p build
	{{CC}} {{STRICT}} -Iinclude -Isrc -I{{U89}}/include -I{{STR89INC}} -o build/j89 {{SRC}} {{STR89LIB}} {{U89LIB}}

# Build the static archive of the practical core.
lib: deps
	mkdir -p build/lib
	@for f in {{LIB}}; do \
	    o=build/lib/$(basename "$f" .c).o; \
	    {{CC}} {{STRICT}} -Iinclude -Isrc -I{{U89}}/include -I{{STR89INC}} -c "$f" -o "$o" || exit 1; \
	done
	ar rcs build/libj89.a build/lib/*.o

# Unit tests, each linked with the non-main library sources.
test: build
	@for t in test/unit/test_*.c; do \
	    [ -e "$t" ] || continue; \
	    name=$(basename "$t" .c); \
	    {{CC}} {{STRICT}} -Iinclude -I{{U89}}/include -I{{STR89INC}} -Itest/unit -o build/$name "$t" src/j89_parse.c src/j89_value.c src/j89_print.c src/j89_status.c {{STR89LIB}} {{U89LIB}} || exit 1; \
	    ./build/$name || exit 1; \
	done
	@for s in test/e2e/*.sh; do \
	    [ -e "$s" ] || continue; \
	    sh "$s" ./build/j89 || exit 1; \
	done
# Build the sibling libstr89 dependency for ILP32 (which builds libu89).
deps32:
	cd {{STR89}} && just build32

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
	    {{CC}} {{STRICT}} -m32 {{SSE32}} -Iinclude -Isrc -I{{U89}}/include -I{{STR89INC}} -c "$f" -o "$o" || exit 1; \
	done; \
	ar rcs build/32/libj89.a build/32/lib/*.o; \
	echo "lib32: ok"

# Compile the 32-bit CLI (library sources + main).
build32: lib32
	@if [ ! -f build/32/libj89.a ]; then exit 0; fi; \
	{{CC}} {{STRICT}} -m32 {{SSE32}} -Iinclude -Isrc -I{{U89}}/include -I{{STR89INC}} -o build/32/j89 {{SRC}} {{STR89LIB32}} {{U89LIB32}}

# Unit tests and e2e scripts on ILP32.
test32: build32
	@if [ ! -f build/32/j89 ]; then exit 0; fi; \
	for t in test/unit/test_*.c; do \
	    [ -e "$t" ] || continue; \
	    name=$(basename "$t" .c); \
	    {{CC}} {{STRICT}} -m32 {{SSE32}} -Iinclude -I{{U89}}/include -I{{STR89INC}} -Itest/unit -o "build/32/$name" "$t" src/j89_parse.c src/j89_value.c src/j89_print.c {{STR89LIB32}} {{U89LIB32}} || exit 1; \
	    ./build/32/$name || exit 1; \
	done; \
	for s in test/e2e/*.sh; do \
	    [ -e "$s" ] || continue; \
	    sh "$s" ./build/32/j89 || exit 1; \
	done

# Stress suite: JSONTestSuite corpus, adversarial inputs, RFC conformance.
corpus: build
	sh test/e2e/corpus.sh ./build/j89

# ASan + UBSan build of the practical library and unit tests (clang runtime).
sanitize: deps
	mkdir -p build/asan
	@for t in test/unit/test_*.c; do \
	    [ -e "$t" ] || continue; \
	    name=$(basename "$t" .c); \
	    clang -std=c99 -fsanitize=address,undefined -fno-omit-frame-pointer -g \
	        -Iinclude -I{{U89}}/include -I{{STR89INC}} -Itest/unit \
	        -o "build/asan/$name" "$t" src/j89_parse.c src/j89_value.c src/j89_print.c \
	        {{STR89LIB}} {{U89LIB}} || exit 1; \
	    ASAN_OPTIONS=detect_leaks=1 "build/asan/$name" || exit 1; \
	done

fuzz: build
	sh test/e2e/fuzz.sh ./build/j89

rfc8259: build
	sh test/e2e/rfc8259.sh ./build/j89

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
