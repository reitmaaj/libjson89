/* value.c - arena and node-tree storage for libjson89. */
#include <stdlib.h>
#include <string.h>

#include "json89_priv.h"
#include "unicode89.h"

/* Record msg in the arena, truncated to the error buffer. */
void json89_priv_set_error(json89_arena *a, const char *msg)
{
    size_t cap;
    size_t n;
    cap = JSON89_ERR_LEN - 1;
    n = strlen(msg);
    if (n > cap)
    {
        n = cap;
    }
    memcpy(a->err, msg, n);
    a->err[n] = '\0';
}

/* Record msg, mark the arena failed, and return JSON89_BAD. */
static json89_len json89_bad_utf8(json89_arena *a, const char *msg)
{
    json89_priv_set_error(a, msg);
    json89_priv_mark_failed(a, JSON89_EINVAL);
    return JSON89_BAD;
}

int json89_priv_is_bad(json89_len x)
{
    json89_len s;
    int r;
    s = (json89_len)-1;
    r = (x == s);
    return r;
}

static json89_len json89_next_cap(json89_len cur, json89_len need)
{
    json89_len nc;
    nc = cur;
    if (nc == 0)
    {
        nc = 256;
    }
    for (; nc < need; nc = nc * 2)
    {
    }
    return nc;
}

/* Initialize the string-registry head. */
static void json89_init_head(json89_arena *a)
{
    a->strhead = JSON89_BAD;
}

static int json89_grow(json89_arena *a, json89_len need)
{
    json89_len cur;
    json89_len nc;
    void *m;
    void *np;
    int nnull;
    cur = a->cap;
    nc = json89_next_cap(cur, need);
    m = a->mem;
    np = realloc(m, nc);
    nnull = !np;
    if (nnull)
    {
        json89_priv_mark_failed(a, JSON89_ENOMEM);
        return 0;
    }
    a->mem = np;
    a->cap = nc;
    return 1;
}

void json89_arena_init(json89_arena *a)
{
    void *z;
    z = NULL;
    a->mem = z;
    a->cap = 0;
    a->off = 0;
    a->err[0] = '\0';
    a->failed = 0;
    a->status = JSON89_OK;
    json89_init_head(a);
}

void json89_arena_destroy(json89_arena *a)
{
    void *m;
    void *z;
    json89_priv_str_release_all(a);
    m = a->mem;
    free(m);
    z = NULL;
    a->mem = z;
    a->cap = 0;
    a->off = 0;
    json89_init_head(a);
}

const char *json89_error(json89_arena *a)
{
    const char *e;
    e = a->err;
    return e;
}

int json89_failed(json89_arena *a)
{
    int f;
    f = a->failed;
    return f;
}

static json89_len json89_priv_align_up(json89_len off)
{
    json89_len r;
    json89_len adj;
    r = off % JSON89_PRIV_ALIGN;
    adj = JSON89_PRIV_ALIGN - r;
    adj = adj % JSON89_PRIV_ALIGN;
    off = off + adj;
    return off;
}

json89_len json89_priv_alloc(json89_arena *a, json89_len size)
{
    json89_len o;
    json89_len need;
    json89_len off;
    json89_len cap;
    int g;
    off = a->off;
    o = json89_priv_align_up(off);
    need = o + size;
    cap = a->cap;
    if (need > cap)
    {
        g = json89_grow(a, need);
        if (!g)
        {
            return JSON89_BAD;
        }
    }
    a->off = need;
    return o;
}

void *json89_priv_ptr(json89_arena *a, json89_len off)
{
    void *m;
    char *q;
    char *r;
    m = a->mem;
    q = (char *)m;
    r = q + off;
    return (void *)r;
}

/* Registry node: an owned string89 linked into the arena block. */
struct json89_strnode
{
    json89_len next;
    string89 s;
};

json89_len json89_priv_str_register(json89_arena *a, const string89 *s)
{
    json89_len off;
    json89_len head;
    void *vp;
    struct json89_strnode *node;
    int bad;
    off = json89_priv_alloc(a, sizeof(struct json89_strnode));
    bad = json89_priv_is_bad(off);
    if (bad)
    {
        return JSON89_BAD;
    }
    head = a->strhead;
    vp = json89_priv_ptr(a, off);
    node = (struct json89_strnode *)vp;
    node->next = head;
    node->s = *s;
    a->strhead = off;
    return off;
}

const string89 *json89_priv_str_at(json89_arena *a, json89_len off)
{
    void *vp;
    struct json89_strnode *node;
    vp = json89_priv_ptr(a, off);
    node = (struct json89_strnode *)vp;
    return &node->s;
}

const char *json89_priv_str_bytes(json89_arena *a, json89_len off)
{
    const string89 *s;
    s = json89_priv_str_at(a, off);
    return (const char *)s->data;
}

json89_len json89_priv_str_len(json89_arena *a, json89_len off)
{
    const string89 *s;
    s = json89_priv_str_at(a, off);
    return s->len;
}

/* Release the string89 held by one registry node and return the next node. */
static json89_len json89_release_one(json89_arena *a, json89_len cur)
{
    void *vp;
    struct json89_strnode *node;
    json89_len next;
    vp = json89_priv_ptr(a, cur);
    node = (struct json89_strnode *)vp;
    next = node->next;
    string89_free(&node->s, NULL);
    return next;
}

void json89_priv_str_release_all(json89_arena *a)
{
    json89_len cur;
    cur = a->strhead;
    while (cur != JSON89_BAD)
    {
        cur = json89_release_one(a, cur);
    }
    a->strhead = JSON89_BAD;
}

static struct json89_priv_node *json89_priv_node_ptr(json89_arena *a,
                                                     json89_len node)
{
    void *p;
    struct json89_priv_node *n;
    p = json89_priv_ptr(a, node);
    n = (struct json89_priv_node *)p;
    return n;
}

json89_kind json89_priv_node_kind(json89_arena *a, json89_len node)
{
    struct json89_priv_node *n;
    json89_kind k;
    n = json89_priv_node_ptr(a, node);
    k = n->kind;
    return k;
}

json89_len json89_priv_node_n(json89_arena *a, json89_len node)
{
    struct json89_priv_node *n;
    json89_len v;
    n = json89_priv_node_ptr(a, node);
    v = n->n;
    return v;
}

json89_len json89_priv_node_base(json89_arena *a, json89_len node)
{
    struct json89_priv_node *n;
    json89_len v;
    n = json89_priv_node_ptr(a, node);
    v = n->base;
    return v;
}

json89_int json89_priv_node_iv(json89_arena *a, json89_len node)
{
    struct json89_priv_node *n;
    json89_int v;
    n = json89_priv_node_ptr(a, node);
    v = n->iv;
    return v;
}

double json89_priv_node_dv(json89_arena *a, json89_len node)
{
    struct json89_priv_node *n;
    double v;
    n = json89_priv_node_ptr(a, node);
    v = n->dv;
    return v;
}

void json89_priv_node_set_kind(json89_arena *a, json89_len node,
                               json89_kind kind)
{
    struct json89_priv_node *n;
    n = json89_priv_node_ptr(a, node);
    n->kind = kind;
}

void json89_priv_node_set_n(json89_arena *a, json89_len node, json89_len n)
{
    struct json89_priv_node *p;
    p = json89_priv_node_ptr(a, node);
    p->n = n;
}

void json89_priv_node_set_base(json89_arena *a, json89_len node,
                               json89_len base)
{
    struct json89_priv_node *p;
    p = json89_priv_node_ptr(a, node);
    p->base = base;
}

void json89_priv_node_set_iv(json89_arena *a, json89_len node, json89_int iv)
{
    struct json89_priv_node *p;
    p = json89_priv_node_ptr(a, node);
    p->iv = iv;
}

void json89_priv_node_set_dv(json89_arena *a, json89_len node, double dv)
{
    struct json89_priv_node *p;
    p = json89_priv_node_ptr(a, node);
    p->dv = dv;
}

json89_len json89_priv_new_node(json89_arena *a)
{
    json89_len off;
    int bad;
    off = json89_priv_alloc(a, sizeof(struct json89_priv_node));
    bad = json89_priv_is_bad(off);
    if (bad)
    {
        return JSON89_BAD;
    }
    return off;
}

/* Build an owned, NUL-terminated string89 from already validated bytes. */
static int json89_build_owned(const char *s, json89_len len, string89 *owned)
{
    string89_buf b;
    string89_view v;
    int r;
    string89_buf_init(&b);
    if (len == JSON89_BAD)
    {
        return STRING89_ERANGE;
    }
    r = string89_buf_reserve(&b, NULL, len + 1);
    if (r != STRING89_OK)
    {
        string89_buf_free(&b, NULL);
        return r;
    }
    v.data = (const unsigned char *)s;
    v.len = len;
    r = string89_buf_append(&b, NULL, v);
    if (r != STRING89_OK)
    {
        string89_buf_free(&b, NULL);
        return r;
    }
    b.data[b.len] = '\0';
    string89_init(owned);
    r = string89_take(owned, &b);
    if (r != STRING89_OK)
    {
        string89_buf_free(&b, NULL);
        return r;
    }
    return STRING89_OK;
}

/* Create a string node whose base is the registry offset of owned. On failure
 * the caller still owns *owned; on success the arena owns it. */
json89_len json89_priv_string_node(json89_arena *a, const string89 *owned)
{
    json89_len node;
    json89_len off;
    int bad;
    node = json89_priv_new_node(a);
    bad = json89_priv_is_bad(node);
    if (bad)
    {
        return JSON89_BAD;
    }
    off = json89_priv_str_register(a, owned);
    bad = json89_priv_is_bad(off);
    if (bad)
    {
        return JSON89_BAD;
    }
    json89_priv_node_set_kind(a, node, JSON89_STRING);
    json89_priv_node_set_base(a, node, off);
    json89_priv_node_set_n(a, node, owned->len);
    return node;
}

/* Free a string the arena did not adopt, mark the arena failed, and return
 * the bad node sentinel. */
static json89_len json89_string_fail(json89_arena *a, string89 *owned)
{
    string89_free(owned, NULL);
    json89_priv_mark_failed(a, JSON89_ENOMEM);
    return JSON89_BAD;
}

json89_len json89_priv_add_string(json89_arena *a, const char *s,
                                  json89_len len)
{
    string89 owned;
    json89_len node;
    int bad;
    int r;
    r = json89_build_owned(s, len, &owned);
    if (r != STRING89_OK)
    {
        if (r == STRING89_ENOMEM)
        {
            json89_priv_mark_failed(a, JSON89_ENOMEM);
        }
        else
        {
            json89_priv_mark_failed(a, JSON89_EINVAL);
        }
        return JSON89_BAD;
    }
    node = json89_priv_string_node(a, &owned);
    bad = json89_priv_is_bad(node);
    if (bad)
    {
        node = json89_string_fail(a, &owned);
        return node;
    }
    return node;
}

json89_len json89_priv_add_int(json89_arena *a, json89_int v)
{
    json89_len node;
    int bad;
    node = json89_priv_new_node(a);
    bad = json89_priv_is_bad(node);
    if (bad)
    {
        return JSON89_BAD;
    }
    json89_priv_node_set_kind(a, node, JSON89_INTEGER);
    json89_priv_node_set_iv(a, node, v);
    return node;
}

json89_len json89_priv_add_double(json89_arena *a, double v)
{
    json89_len node;
    int bad;
    node = json89_priv_new_node(a);
    bad = json89_priv_is_bad(node);
    if (bad)
    {
        return JSON89_BAD;
    }
    json89_priv_node_set_kind(a, node, JSON89_FLOAT);
    json89_priv_node_set_dv(a, node, v);
    return node;
}

static json89_len json89_slot_offset(json89_arena *a, json89_len count,
                                     json89_len stride)
{
    json89_len slots;
    json89_len off;
    slots = count * stride;
    off = 0;
    if (count != 0)
    {
        off = json89_priv_alloc(a, slots);
    }
    return off;
}

json89_len json89_priv_make_array(json89_arena *a, json89_len count)
{
    json89_len off;
    json89_len node;
    int bad;
    off = json89_slot_offset(a, count, sizeof(json89_len));
    bad = json89_priv_is_bad(off);
    if (bad)
    {
        return JSON89_BAD;
    }
    node = json89_priv_new_node(a);
    bad = json89_priv_is_bad(node);
    if (bad)
    {
        return JSON89_BAD;
    }
    json89_priv_node_set_kind(a, node, JSON89_ARRAY);
    json89_priv_node_set_base(a, node, off);
    json89_priv_node_set_n(a, node, count);
    return node;
}

json89_len json89_priv_make_object(json89_arena *a, json89_len count)
{
    json89_len off;
    json89_len node;
    int bad;
    off = json89_slot_offset(a, count, sizeof(struct json89_priv_member));
    bad = json89_priv_is_bad(off);
    if (bad)
    {
        return JSON89_BAD;
    }
    node = json89_priv_new_node(a);
    bad = json89_priv_is_bad(node);
    if (bad)
    {
        return JSON89_BAD;
    }
    json89_priv_node_set_kind(a, node, JSON89_OBJECT);
    json89_priv_node_set_base(a, node, off);
    json89_priv_node_set_n(a, node, count);
    return node;
}

void json89_priv_array_set_child(json89_arena *a, json89_len arr, json89_len i,
                                 json89_len child)
{
    json89_len base;
    void *v;
    json89_len *p;
    json89_len *q;
    base = json89_priv_node_base(a, arr);
    v = json89_priv_ptr(a, base);
    p = (json89_len *)v;
    q = p + i;
    *q = child;
}

void json89_priv_object_set_member(json89_arena *a, json89_len obj,
                                   json89_len i, json89_len ko, json89_len kl,
                                   json89_len value)
{
    json89_len base;
    void *v;
    struct json89_priv_member *m;
    struct json89_priv_member *d;
    base = json89_priv_node_base(a, obj);
    v = json89_priv_ptr(a, base);
    m = (struct json89_priv_member *)v;
    d = m + i;
    d->ko = ko;
    d->kl = kl;
    d->value = value;
}

json89_len json89_priv_child_id(json89_arena *a, json89_len base, json89_len i)
{
    void *m;
    json89_len *p;
    json89_len *q;
    json89_len v;
    m = json89_priv_ptr(a, base);
    p = (json89_len *)m;
    q = p + i;
    v = *q;
    return v;
}

json89_len json89_priv_member_ko(json89_arena *a, json89_len base, json89_len i)
{
    void *p;
    struct json89_priv_member *m;
    struct json89_priv_member *d;
    json89_len v;
    p = json89_priv_ptr(a, base);
    m = (struct json89_priv_member *)p;
    d = m + i;
    v = d->ko;
    return v;
}

json89_len json89_priv_member_kl(json89_arena *a, json89_len base, json89_len i)
{
    void *p;
    struct json89_priv_member *m;
    struct json89_priv_member *d;
    json89_len v;
    p = json89_priv_ptr(a, base);
    m = (struct json89_priv_member *)p;
    d = m + i;
    v = d->kl;
    return v;
}

json89_len json89_priv_member_value(json89_arena *a, json89_len base,
                                    json89_len i)
{
    void *p;
    struct json89_priv_member *m;
    struct json89_priv_member *d;
    json89_len v;
    p = json89_priv_ptr(a, base);
    m = (struct json89_priv_member *)p;
    d = m + i;
    v = d->value;
    return v;
}

/* --- public node accessors --- */

json89_kind json89_kind_of(json89_arena *a, json89_len node)
{
    json89_kind k;
    k = json89_priv_node_kind(a, node);
    return k;
}

json89_int json89_int_value(json89_arena *a, json89_len node)
{
    json89_int v;
    v = json89_priv_node_iv(a, node);
    return v;
}

double json89_double_value(json89_arena *a, json89_len node)
{
    double v;
    v = json89_priv_node_dv(a, node);
    return v;
}

const char *json89_string_value(json89_arena *a, json89_len node)
{
    json89_len base;
    const char *s;
    base = json89_priv_node_base(a, node);
    s = json89_priv_str_bytes(a, base);
    return s;
}

json89_len json89_string_length(json89_arena *a, json89_len node)
{
    json89_len base;
    json89_len v;
    base = json89_priv_node_base(a, node);
    v = json89_priv_str_len(a, base);
    return v;
}

json89_len json89_array_length(json89_arena *a, json89_len node)
{
    json89_len v;
    v = json89_priv_node_n(a, node);
    return v;
}

json89_len json89_array_get(json89_arena *a, json89_len node, json89_len i)
{
    json89_len base;
    json89_len v;
    base = json89_priv_node_base(a, node);
    v = json89_priv_child_id(a, base, i);
    return v;
}

json89_len json89_object_length(json89_arena *a, json89_len node)
{
    json89_len v;
    v = json89_priv_node_n(a, node);
    return v;
}

const char *json89_object_key(json89_arena *a, json89_len node, json89_len i)
{
    json89_len base;
    json89_len ko;
    const char *s;
    base = json89_priv_node_base(a, node);
    ko = json89_priv_member_ko(a, base, i);
    s = json89_priv_str_bytes(a, ko);
    return s;
}

json89_len json89_object_key_length(json89_arena *a, json89_len node,
                                    json89_len i)
{
    json89_len base;
    json89_len ko;
    json89_len v;
    base = json89_priv_node_base(a, node);
    ko = json89_priv_member_ko(a, base, i);
    v = json89_priv_str_len(a, ko);
    return v;
}

json89_len json89_object_value(json89_arena *a, json89_len node, json89_len i)
{
    json89_len base;
    json89_len v;
    base = json89_priv_node_base(a, node);
    v = json89_priv_member_value(a, base, i);
    return v;
}

static int json89_str_eq(json89_arena *a, json89_len ko, json89_len kl,
                         const char *b)
{
    const char *ks;
    size_t blen;
    int eq;
    ks = json89_priv_str_bytes(a, ko);
    blen = strlen(b);
    if (blen != kl)
    {
        return 0;
    }
    if (kl == 0)
    {
        return 1;
    }
    eq = memcmp(ks, b, kl);
    if (eq == 0)
    {
        return 1;
    }
    return 0;
}

static json89_len json89_match_value(json89_arena *a, json89_len base,
                                     json89_len i, const char *key,
                                     int *ismatch)
{
    json89_len ko;
    json89_len kl;
    int eq;
    json89_len val;
    val = JSON89_BAD;
    ko = json89_priv_member_ko(a, base, i);
    kl = json89_priv_member_kl(a, base, i);
    eq = json89_str_eq(a, ko, kl, key);
    *ismatch = eq;
    if (eq)
    {
        val = json89_priv_member_value(a, base, i);
    }
    return val;
}

json89_len json89_object_find(json89_arena *a, json89_len node, const char *key)
{
    json89_len base;
    json89_len count;
    json89_len i;
    base = json89_priv_node_base(a, node);
    count = json89_priv_node_n(a, node);
    for (i = 0; i < count; i = i + 1)
    {
        int m;
        json89_len v;
        v = json89_match_value(a, base, i, key, &m);
        if (m)
        {
            return v;
        }
    }
    return JSON89_BAD;
}

/* --- public builder API --- */

json89_len json89_object_new(json89_arena *a, json89_len count)
{
    json89_len node;
    node = json89_priv_make_object(a, count);
    return node;
}

json89_len json89_array_new(json89_arena *a, json89_len count)
{
    json89_len node;
    node = json89_priv_make_array(a, count);
    return node;
}

json89_len json89_string_new(json89_arena *a, const char *bytes, json89_len len)
{
    json89_len node;
    string89_view v;
    int ok;
    ok = string89_view_init(&v, (const unsigned char *)bytes, len);
    if (ok != STRING89_OK)
    {
        node = json89_bad_utf8(a, "invalid UTF-8 in string");
        return node;
    }
    node = json89_priv_add_string(a, bytes, len);
    return node;
}

json89_len json89_integer_new(json89_arena *a, json89_int v)
{
    json89_len node;
    node = json89_priv_add_int(a, v);
    return node;
}

json89_len json89_double_new(json89_arena *a, double v)
{
    json89_len node;
    node = json89_priv_add_double(a, v);
    return node;
}

json89_len json89_bool_new(json89_arena *a, int v)
{
    json89_len node;
    json89_kind k;
    if (v)
    {
        k = JSON89_TRUE;
    }
    else
    {
        k = JSON89_FALSE;
    }
    node = json89_priv_new_node(a);
    json89_priv_node_set_kind(a, node, k);
    return node;
}

json89_len json89_null_new(json89_arena *a)
{
    json89_len node;
    int bad;
    node = json89_priv_new_node(a);
    bad = json89_priv_is_bad(node);
    if (bad)
    {
        return JSON89_BAD;
    }
    json89_priv_node_set_kind(a, node, JSON89_NULL);
    return node;
}

void json89_array_set(json89_arena *a, json89_len array, json89_len index,
                      json89_len child)
{
    int badarray;
    int badchild;
    badarray = json89_priv_is_bad(array);
    badchild = json89_priv_is_bad(child);
    if (badarray)
    {
        json89_priv_mark_failed(a, JSON89_ESTATE);
        return;
    }
    if (badchild)
    {
        json89_priv_mark_failed(a, JSON89_ESTATE);
        return;
    }
    json89_priv_array_set_child(a, array, index, child);
}

void json89_object_set(json89_arena *a, json89_len object, json89_len index,
                       const char *key, json89_len keylen, json89_len value)
{
    json89_len ko;
    json89_len keynode;
    string89_view kv;
    int ok;
    int badobj;
    int badval;
    int badkeynode;
    badobj = json89_priv_is_bad(object);
    badval = json89_priv_is_bad(value);
    if (badobj)
    {
        json89_priv_mark_failed(a, JSON89_ESTATE);
        return;
    }
    if (badval)
    {
        json89_priv_mark_failed(a, JSON89_ESTATE);
        return;
    }
    ok = string89_view_init(&kv, (const unsigned char *)key, keylen);
    if (ok != STRING89_OK)
    {
        json89_bad_utf8(a, "invalid UTF-8 in object key");
        return;
    }
    keynode = json89_priv_add_string(a, key, keylen);
    badkeynode = json89_priv_is_bad(keynode);
    if (badkeynode)
    {
        a->failed = 1;
        return;
    }
    ko = json89_priv_node_base(a, keynode);
    json89_priv_object_set_member(a, object, index, ko, keylen, value);
}
