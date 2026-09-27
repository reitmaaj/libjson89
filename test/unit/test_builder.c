/* test_builder.c - unit tests for the libjson89 public builder API. */
#include <stdio.h>
#include <string.h>

#include "json89.h"

static int failures;

static void fail(const char *msg)
{
    fprintf(stderr, "FAIL: %s\n", msg);
    failures = failures + 1;
}

static void expect_render(const char *label, json89_arena *out,
                          const char *expected)
{
    json89_len got;
    const char *s;
    got = out->off;
    s = (const char *)out->mem;
    if (got != (json89_len)strlen(expected))
    {
        fail(label);
        fprintf(stderr, "  expected <%s>, got length %lu\n", expected,
                (unsigned long)got);
        return;
    }
    if (strncmp(s, expected, (size_t)got) != 0)
    {
        fail(label);
        fprintf(stderr, "  expected <%s>, got <%.*s>\n", expected, (int)got, s);
    }
}

static void test_build_minimal_object(void)
{
    json89_arena a;
    json89_arena out;
    json89_len root;
    json89_len val;
    json89_arena_init(&a);
    json89_arena_init(&out);
    root = json89_object_new(&a, 1);
    val = json89_string_new(&a, "x", 1);
    json89_object_set(&a, root, 0, "a", 1, val);
    if (json89_render(&a, root, 1, &out) != 0)
    {
        fail("minimal object render");
    }
    else
    {
        expect_render("minimal object", &out, "{\"a\":\"x\"}");
    }
    json89_arena_destroy(&out);
    json89_arena_destroy(&a);
}

static void test_build_nested(void)
{
    json89_arena a;
    json89_arena out;
    json89_len root;
    json89_len arr;
    json89_len obj;
    json89_len i1;
    json89_len i2;
    json89_arena_init(&a);
    json89_arena_init(&out);
    arr = json89_array_new(&a, 2);
    i1 = json89_integer_new(&a, 1);
    i2 = json89_integer_new(&a, 2);
    json89_array_set(&a, arr, 0, i1);
    json89_array_set(&a, arr, 1, i2);
    obj = json89_object_new(&a, 1);
    json89_object_set(&a, obj, 0, "b", 1, arr);
    root = json89_object_new(&a, 1);
    json89_object_set(&a, root, 0, "a", 1, obj);
    if (json89_render(&a, root, 1, &out) != 0)
    {
        fail("nested render");
    }
    else
    {
        expect_render("nested", &out, "{\"a\":{\"b\":[1,2]}}");
    }
    json89_arena_destroy(&out);
    json89_arena_destroy(&a);
}

static void test_build_escaping(void)
{
    json89_arena a;
    json89_arena out;
    json89_len root;
    json89_len val;
    static const char tricky[] = "a\"b\\c\nd\te\007";
    json89_arena_init(&a);
    json89_arena_init(&out);
    root = json89_object_new(&a, 1);
    val = json89_string_new(&a, tricky, (json89_len)(sizeof(tricky) - 1));
    json89_object_set(&a, root, 0, "k", 1, val);
    if (json89_render(&a, root, 1, &out) != 0)
    {
        fail("escaping render");
    }
    else
    {
        expect_render("escaping", &out,
                      "{\"k\":\"a\\\"b\\\\c\\nd\\te\\u0007\"}");
    }
    json89_arena_destroy(&out);
    json89_arena_destroy(&a);
}

static void test_build_numbers(void)
{
    json89_arena a;
    json89_arena out;
    json89_len root;
    json89_len iv;
    json89_len dv;
    json89_arena_init(&a);
    json89_arena_init(&out);
    root = json89_object_new(&a, 2);
    iv = json89_integer_new(&a, 42);
    dv = json89_double_new(&a, 0.5);
    json89_object_set(&a, root, 0, "i", 1, iv);
    json89_object_set(&a, root, 1, "d", 1, dv);
    if (json89_render(&a, root, 1, &out) != 0)
    {
        fail("numbers render");
    }
    else
    {
        expect_render("numbers", &out, "{\"i\":42,\"d\":0.5}");
    }
    json89_arena_destroy(&out);
    json89_arena_destroy(&a);
}

static void test_build_bool(void)
{
    json89_arena a;
    json89_arena out;
    json89_len root;
    json89_arena_init(&a);
    json89_arena_init(&out);
    root = json89_object_new(&a, 2);
    json89_object_set(&a, root, 0, "t", 1, json89_bool_new(&a, 1));
    json89_object_set(&a, root, 1, "f", 1, json89_bool_new(&a, 0));
    if (json89_render(&a, root, 1, &out) != 0)
    {
        fail("bool render");
    }
    else
    {
        expect_render("bool", &out, "{\"t\":true,\"f\":false}");
    }
    json89_arena_destroy(&out);
    json89_arena_destroy(&a);
}

static void test_build_roundtrip(void)
{
    json89_arena a;
    json89_arena out;
    json89_arena back;
    json89_len root;
    json89_len parsed;
    json89_arena_init(&a);
    json89_arena_init(&out);
    json89_arena_init(&back);
    root = json89_object_new(&a, 2);
    json89_object_set(&a, root, 0, "i", 1, json89_integer_new(&a, 7));
    json89_object_set(&a, root, 1, "s", 1, json89_string_new(&a, "hi", 2));
    if (json89_render(&a, root, 1, &out) != 0)
    {
        fail("roundtrip render");
    }
    else
    {
        const char *s;
        s = (const char *)out.mem;
        parsed = json89_parse(s, out.off, &back);
        if (parsed == JSON89_BAD)
        {
            fail("roundtrip parse");
        }
        else if (json89_kind_of(&back, parsed) != JSON89_OBJECT)
        {
            fail("roundtrip kind");
        }
        else if (json89_object_length(&back, parsed) != 2)
        {
            fail("roundtrip length");
        }
    }
    json89_arena_destroy(&back);
    json89_arena_destroy(&out);
    json89_arena_destroy(&a);
}

static void test_build_utf8_string(void)
{
    json89_arena a;
    json89_arena out;
    json89_arena back;
    json89_len root;
    json89_len val;
    json89_len parsed;
    json89_len node;
    static const char u[] = "h\303\251llo"; /* "héllo" */
    json89_arena_init(&a);
    json89_arena_init(&out);
    json89_arena_init(&back);
    root = json89_object_new(&a, 1);
    val = json89_string_new(&a, u, (json89_len)(sizeof(u) - 1));
    json89_object_set(&a, root, 0, "s", 1, val);
    if (json89_render(&a, root, 1, &out) != 0)
    {
        fail("utf8 render");
    }
    else
    {
        const char *s;
        const char *rv;
        json89_len rl;
        s = (const char *)out.mem;
        parsed = json89_parse(s, out.off, &back);
        if (parsed == JSON89_BAD)
        {
            fail("utf8 parse");
        }
        else
        {
            node = json89_object_find(&back, parsed, "s");
            rv = json89_string_value(&back, node);
            rl = json89_string_length(&back, node);
            if (rl != (json89_len)(sizeof(u) - 1))
            {
                fail("utf8 length");
            }
            else if (memcmp(rv, u, (size_t)rl) != 0)
            {
                fail("utf8 bytes");
            }
        }
    }
    json89_arena_destroy(&back);
    json89_arena_destroy(&out);
    json89_arena_destroy(&a);
}

static void test_build_bad_inputs(void)
{
    json89_arena a;
    json89_len root;
    json89_arena_init(&a);
    root = json89_object_new(&a, 1);
    json89_object_set(&a, root, 0, "k", 1, JSON89_BAD);
    if (!json89_failed(&a))
    {
        fail("object_set bad value marks failed");
    }
    json89_arena_destroy(&a);

    json89_arena_init(&a);
    root = json89_object_new(&a, 1);
    json89_array_set(&a, JSON89_BAD, 0, json89_integer_new(&a, 1));
    if (!json89_failed(&a))
    {
        fail("array_set bad array marks failed");
    }
    json89_arena_destroy(&a);
}

static void test_build_invalid_utf8_string(void)
{
    json89_arena a;
    json89_len node;
    json89_len off_before;
    static const char bad[] = "\xc3\x28"; /* truncated 2-byte sequence */
    json89_arena_init(&a);
    off_before = a.off;
    node = json89_string_new(&a, bad, (json89_len)(sizeof(bad) - 1));
    if (node != JSON89_BAD)
    {
        fail("invalid utf8 string is rejected");
    }
    if (!json89_failed(&a))
    {
        fail("invalid utf8 string marks arena failed");
    }
    if (a.off != off_before)
    {
        fail("invalid utf8 string consumes no arena storage");
    }
    if (strstr(json89_error(&a), "UTF-8") == NULL)
    {
        fail("invalid utf8 string error names UTF-8");
    }
    json89_arena_destroy(&a);
}

static void test_build_invalid_utf8_key(void)
{
    json89_arena a;
    json89_len root;
    json89_len val;
    json89_len off_before;
    const char *k;
    json89_len kl;
    static const char badkey[] = "\x80"; /* lone continuation byte */
    json89_arena_init(&a);
    root = json89_object_new(&a, 1);
    val = json89_integer_new(&a, 7);
    json89_object_set(&a, root, 0, "ok", 2, val);
    off_before = a.off;
    json89_object_set(&a, root, 0, badkey, 1, val);
    if (!json89_failed(&a))
    {
        fail("invalid utf8 key marks arena failed");
    }
    if (a.off != off_before)
    {
        fail("invalid utf8 key consumes no arena storage");
    }
    if (strstr(json89_error(&a), "UTF-8") == NULL)
    {
        fail("invalid utf8 key error names UTF-8");
    }
    k = json89_object_key(&a, root, 0);
    kl = json89_object_key_length(&a, root, 0);
    if (kl != 2 || k[0] != 'o' || k[1] != 'k')
    {
        fail("invalid utf8 key leaves the member slot unchanged");
    }
    if (json89_object_value(&a, root, 0) != val)
    {
        fail("invalid utf8 key leaves the member value unchanged");
    }
    json89_arena_destroy(&a);
}

static void test_build_embedded_nul_key(void)
{
    json89_arena a;
    json89_len root;
    json89_len val;
    const char *k;
    json89_len kl;
    static const char key[] = {'a', '\0', 'b'};
    json89_arena_init(&a);
    root = json89_object_new(&a, 1);
    val = json89_integer_new(&a, 1);
    json89_object_set(&a, root, 0, key, 3, val);
    if (json89_failed(&a))
    {
        fail("embedded nul key is accepted");
    }
    k = json89_object_key(&a, root, 0);
    kl = json89_object_key_length(&a, root, 0);
    if (kl != 3)
    {
        fail("embedded nul key length");
    }
    if (k[0] != 'a' || k[1] != '\0' || k[2] != 'b' || k[3] != '\0')
    {
        fail("embedded nul key bytes");
    }
    json89_arena_destroy(&a);
}

static void test_build_null(void)
{
    json89_arena a;
    json89_arena out;
    json89_len node;
    json89_kind k;
    json89_arena_init(&a);
    json89_arena_init(&out);
    node = json89_null_new(&a);
    if (node == JSON89_BAD)
    {
        fail("null node");
    }
    else
    {
        k = json89_kind_of(&a, node);
        if (k != JSON89_NULL)
        {
            fail("null kind");
        }
        else if (json89_render(&a, node, 1, &out) != 0)
        {
            fail("null render");
        }
        else
        {
            expect_render("null", &out, "null");
        }
    }
    json89_arena_destroy(&out);
    json89_arena_destroy(&a);
}

int main(void)
{
    failures = 0;
    test_build_minimal_object();
    test_build_nested();
    test_build_escaping();
    test_build_numbers();
    test_build_bool();
    test_build_null();
    test_build_roundtrip();
    test_build_utf8_string();
    test_build_bad_inputs();
    test_build_invalid_utf8_string();
    test_build_invalid_utf8_key();
    test_build_embedded_nul_key();
    if (failures != 0)
    {
        fprintf(stderr, "test_builder: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_builder: OK\n");
    return 0;
}
