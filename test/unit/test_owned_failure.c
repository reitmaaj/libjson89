/* test_owned_failure.c - deterministic fail-on-N allocation injection for
 * json89/value.h constructors and conversion.
 *
 * For every operation: run once clean to count allocation attempts, then
 * re-run failing at each attempt. Each failure must report JSON89_ENOMEM,
 * leave *out unchanged, leave input references unchanged, and free every
 * temporary allocation (live block count returns to zero).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <json89.h>
#include <json89/value.h>

static int failures;

static void fail(const char *msg)
{
    fprintf(stderr, "FAIL: %s\n", msg);
    failures = failures + 1;
}

static void check(int condition, const char *msg)
{
    if (!condition)
    {
        fail(msg);
    }
}

/* ---- deterministic fail-on-N allocator ----------------------------------- */

typedef struct fail_alloc
{
    json89_value_alloc al;
    unsigned long count;
    unsigned long live;
    unsigned long fail_at;
    int injected;
    void *data;
} fail_alloc;

static void *fa_alloc(void *ctx, size_t n)
{
    fail_alloc *f;
    void *p;

    f = (fail_alloc *)ctx;
    f->count = f->count + 1;
    if (f->fail_at != 0 && f->count == f->fail_at)
    {
        f->injected = 1;
        return NULL;
    }
    p = malloc(n);
    if (p != NULL)
    {
        f->live = f->live + 1;
    }
    return p;
}

static void *fa_realloc(void *ctx, void *p, size_t n)
{
    fail_alloc *f;

    f = (fail_alloc *)ctx;
    if (p == NULL)
    {
        return fa_alloc(ctx, n);
    }
    f->count = f->count + 1;
    if (f->fail_at != 0 && f->count == f->fail_at)
    {
        f->injected = 1;
        return NULL;
    }
    return realloc(p, n);
}

static void fa_free(void *ctx, void *p)
{
    fail_alloc *f;

    f = (fail_alloc *)ctx;
    if (p != NULL)
    {
        f->live = f->live - 1;
        free(p);
    }
}

static void fa_init(fail_alloc *f)
{
    f->al.alloc = fa_alloc;
    f->al.realloc = fa_realloc;
    f->al.free = fa_free;
    f->al.ctx = f;
    f->count = 0;
    f->live = 0;
    f->fail_at = 0;
    f->injected = 0;
    f->data = NULL;
}

/* ---- campaign ------------------------------------------------------------ */

typedef json89_status (*owned_op)(fail_alloc *f, json89_value **out);

static int sentinel;

static void run_campaign(owned_op op, fail_alloc *f, const char *label)
{
    json89_value *out;
    unsigned long attempts;
    unsigned long base;
    unsigned long n;

    base = f->live;
    f->fail_at = 0;
    f->count = 0;
    out = (json89_value *)&sentinel;
    if (op(f, &out) != JSON89_OK)
    {
        fprintf(stderr, "FAIL: %s: clean run failed\n", label);
        failures = failures + 1;
        return;
    }
    check(out != (json89_value *)&sentinel, "clean run wrote out");
    json89_value_release(out);
    check(f->live == base, "clean run balanced");
    attempts = f->count;

    for (n = 1; n <= attempts; ++n)
    {
        f->fail_at = n;
        f->count = 0;
        f->injected = 0;
        out = (json89_value *)&sentinel;
        if (op(f, &out) != JSON89_ENOMEM)
        {
            fprintf(stderr, "FAIL: %s: fail_at=%lu expected ENOMEM\n", label,
                    n);
            failures = failures + 1;
            return;
        }
        check(out == (json89_value *)&sentinel, "out unchanged on failure");
        check(f->injected != 0, "failure was injected");
        check(f->live == base, "failure run balanced");
        if (out != (json89_value *)&sentinel || f->injected == 0 ||
            f->live != base)
        {
            fprintf(stderr, "  in op %s at fail_at=%lu\n", label, n);
            return;
        }
    }
}

/* ---- operations ---------------------------------------------------------- */

static json89_status op_null(fail_alloc *f, json89_value **out)
{
    return json89_value_null_new(&f->al, out);
}

static json89_status op_boolean(fail_alloc *f, json89_value **out)
{
    return json89_value_boolean_new(&f->al, 1, out);
}

static json89_status op_number(fail_alloc *f, json89_value **out)
{
    return json89_value_number_new(&f->al, 1.25, out);
}

static json89_status op_string(fail_alloc *f, json89_value **out)
{
    return json89_value_string_new(&f->al, "hello", 5, out);
}

struct array_inputs
{
    json89_value *items[3];
};

static json89_status op_array(fail_alloc *f, json89_value **out)
{
    struct array_inputs *in;
    in = (struct array_inputs *)f->data;
    return json89_value_array_new(&f->al, in->items, 3, out);
}

struct object_inputs
{
    json89_value_member members[2];
    json89_value *values[2];
};

static json89_status op_object(fail_alloc *f, json89_value **out)
{
    struct object_inputs *in;

    in = (struct object_inputs *)f->data;
    return json89_value_object_new(&f->al, in->members, 2, out);
}

struct doc_inputs
{
    json89_arena arena;
    json89_len root;
};

static json89_status op_from_node(fail_alloc *f, json89_value **out)
{
    struct doc_inputs *in;

    in = (struct doc_inputs *)f->data;
    return json89_value_from_node(&in->arena, in->root, &f->al, out);
}

struct text_inputs
{
    const char *bytes;
    size_t len;
};

static json89_status op_parse(fail_alloc *f, json89_value **out)
{
    struct text_inputs *in;

    in = (struct text_inputs *)f->data;
    return json89_value_parse(in->bytes, in->len, &f->al, out);
}

/* ---- cases --------------------------------------------------------------- */

static void test_scalar_campaigns(void)
{
    fail_alloc f;

    fa_init(&f);
    run_campaign(op_null, &f, "null");
    check(f.live == 0, "null final balanced");
    run_campaign(op_boolean, &f, "boolean");
    run_campaign(op_number, &f, "number");
    run_campaign(op_string, &f, "string");
}

static void test_array_campaign(void)
{
    fail_alloc f;
    struct array_inputs in;
    size_t i;

    fa_init(&f);
    f.fail_at = 0;
    for (i = 0; i < 3; ++i)
    {
        if (json89_value_number_new(&f.al, (double)i, &in.items[i]) !=
            JSON89_OK)
        {
            fail("array input setup");
            return;
        }
    }
    f.data = &in;
    run_campaign(op_array, &f, "array");
    for (i = 0; i < 3; ++i)
    {
        check(json89_value_number_value(in.items[i]) == (double)i,
              "array input survived");
        json89_value_release(in.items[i]);
    }
    check(f.live == 0, "array final balanced");
}

static void test_object_campaign(void)
{
    fail_alloc f;
    struct object_inputs in;

    fa_init(&f);
    if (json89_value_number_new(&f.al, 1.0, &in.values[0]) != JSON89_OK ||
        json89_value_number_new(&f.al, 2.0, &in.values[1]) != JSON89_OK)
    {
        fail("object input setup");
        return;
    }
    in.members[0].key = "a";
    in.members[0].key_len = 1;
    in.members[0].value = in.values[0];
    in.members[1].key = "b";
    in.members[1].key_len = 1;
    in.members[1].value = in.values[1];
    f.data = &in;
    run_campaign(op_object, &f, "object");
    check(json89_value_number_value(in.values[0]) == 1.0, "object input 0");
    check(json89_value_number_value(in.values[1]) == 2.0, "object input 1");
    json89_value_release(in.values[0]);
    json89_value_release(in.values[1]);
    check(f.live == 0, "object final balanced");
}

static void test_from_node_campaign(void)
{
    fail_alloc f;
    struct doc_inputs in;
    const char *doc;

    doc = "{\"a\":[[1,2,3],[4,5,6]],\"b\":\"text\",\"c\":null}";
    json89_arena_init(&in.arena);
    in.root = json89_parse(doc, (json89_len)strlen(doc), &in.arena);
    if (in.root == JSON89_BAD)
    {
        fail("from_node doc parse");
        return;
    }
    fa_init(&f);
    f.data = &in;
    run_campaign(op_from_node, &f, "from_node");
    json89_arena_destroy(&in.arena);
    check(f.live == 0, "from_node final balanced");
}

static void test_parse_campaign(void)
{
    fail_alloc f;
    struct text_inputs in;
    const char *doc;

    doc = "{\"a\":[[1,2,3],[4,5,6]],\"b\":\"text\",\"c\":null}";
    in.bytes = doc;
    in.len = strlen(doc);
    fa_init(&f);
    f.data = &in;
    run_campaign(op_parse, &f, "parse");
    check(f.live == 0, "parse final balanced");
}

int main(void)
{
    test_scalar_campaigns();
    test_array_campaign();
    test_object_campaign();
    test_from_node_campaign();
    test_parse_campaign();
    if (failures != 0)
    {
        fprintf(stderr, "test_owned_failure: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_owned_failure: OK\n");
    return 0;
}
