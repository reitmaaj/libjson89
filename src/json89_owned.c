/* json89_owned.c - immutable owned JSON values (json89/value.h). */

#include <float.h>
#include <stdlib.h>
#include <string.h>

#include "string89.h"

#include "../include/json89.h"
#include "../include/json89/value.h"

/* ---- Layout -------------------------------------------------------------- */

typedef union json89_owned_align
{
    long l;
    double d;
    void *p;
} json89_owned_align;

#define JSON89_OWNED_ALIGN (sizeof(json89_owned_align))

struct json89_owned_member
{
    char *key;
    size_t key_len;
    json89_value *value;
};

struct json89_value
{
    unsigned long refs;
    void (*free_fn)(void *ctx, void *ptr);
    void *free_ctx;
    json89_value_kind kind;
    json89_value *next; /* destruction worklist link (private) */
    union
    {
        int boolean;
        double number;
        struct
        {
            char *bytes;
            size_t len;
        } string;
        struct
        {
            json89_value **items;
            size_t count;
        } array;
        struct
        {
            struct json89_owned_member *members;
            size_t count;
        } object;
    } u;
};

/* ---- Allocator dispatch -------------------------------------------------- */

static void owned_free_libc(void *ctx, void *ptr)
{
    (void)ctx;
    free(ptr);
}

static void *owned_malloc_default(size_t size)
{
    void *ptr;

    ptr = malloc(size);
    return ptr;
}

static void *owned_malloc(const json89_value_alloc *al, size_t size)
{
    void *ptr;

    if (al == NULL)
    {
        ptr = owned_malloc_default(size);
        return ptr;
    }
    if (al->alloc == NULL)
    {
        ptr = owned_malloc_default(size);
        return ptr;
    }
    ptr = al->alloc(al->ctx, size);
    return ptr;
}

static void owned_free_default(void *ptr)
{
    free(ptr);
}

static void owned_free_mem(const json89_value_alloc *al, void *ptr)
{
    if (ptr == NULL)
    {
        return;
    }
    if (al == NULL)
    {
        owned_free_default(ptr);
        return;
    }
    if (al->free == NULL)
    {
        owned_free_default(ptr);
        return;
    }
    al->free(al->ctx, ptr);
}

static void owned_set_libc_provenance(json89_value *node)
{
    node->free_fn = owned_free_libc;
    node->free_ctx = NULL;
}

static void owned_node_set_provenance(json89_value *node,
                                      const json89_value_alloc *al)
{
    if (al == NULL)
    {
        owned_set_libc_provenance(node);
        return;
    }
    if (al->free == NULL)
    {
        owned_set_libc_provenance(node);
        return;
    }
    node->free_fn = al->free;
    node->free_ctx = al->ctx;
}

void json89_value_alloc_init(json89_value_alloc *alloc)
{
    alloc->alloc = NULL;
    alloc->realloc = NULL;
    alloc->free = NULL;
    alloc->ctx = NULL;
}

/* ---- Block sizing -------------------------------------------------------- */

static size_t owned_align_up(size_t x)
{
    size_t mask;

    mask = JSON89_OWNED_ALIGN - 1;
    return (x + mask) & ~mask;
}

/* 0 signals overflow: the true size does not fit in size_t. */
static size_t owned_block_size(size_t base, size_t extra)
{
    size_t mask;
    size_t aligned;

    mask = JSON89_OWNED_ALIGN - 1;
    if (base > (size_t)-1 - mask)
    {
        return 0;
    }
    aligned = (base + mask) & ~mask;
    if (extra > (size_t)-1 - aligned)
    {
        return 0;
    }
    return aligned + extra;
}

static void *owned_payload(json89_value *node)
{
    char *base;
    size_t off;

    off = owned_align_up(sizeof(*node));
    base = (char *)node;
    return base + off;
}

/* ---- Node construction --------------------------------------------------- */

static json89_status owned_node_new(const json89_value_alloc *al,
                                    json89_value_kind kind, size_t size,
                                    json89_value **out)
{
    json89_value *node;

    node = (json89_value *)owned_malloc(al, size);
    if (node == NULL)
    {
        return JSON89_ENOMEM;
    }
    node->refs = 1;
    node->kind = kind;
    node->next = NULL;
    owned_node_set_provenance(node, al);
    *out = node;
    return JSON89_OK;
}

static json89_status owned_array_blank(const json89_value_alloc *al,
                                       size_t count, json89_value **out)
{
    json89_value *node;
    json89_status status;
    size_t size;

    if (count > (size_t)-1 / sizeof(json89_value *))
    {
        return JSON89_EINVAL;
    }
    size = owned_block_size(sizeof(*node), count * sizeof(json89_value *));
    if (size == 0)
    {
        return JSON89_EINVAL;
    }
    status = owned_node_new(al, JSON89_VALUE_ARRAY, size, &node);
    if (status != JSON89_OK)
    {
        return status;
    }
    node->u.array.items = (json89_value **)owned_payload(node);
    node->u.array.count = count;
    memset(node->u.array.items, 0, count * sizeof(json89_value *));
    *out = node;
    return JSON89_OK;
}

static json89_status owned_object_blank(const json89_value_alloc *al,
                                        size_t count, size_t key_bytes,
                                        json89_value **out)
{
    json89_value *node;
    json89_status status;
    size_t extra;
    size_t size;

    if (count > ((size_t)-1 - key_bytes) / sizeof(struct json89_owned_member))
    {
        return JSON89_EINVAL;
    }
    extra = count * sizeof(struct json89_owned_member) + key_bytes;
    size = owned_block_size(sizeof(*node), extra);
    if (size == 0)
    {
        return JSON89_EINVAL;
    }
    status = owned_node_new(al, JSON89_VALUE_OBJECT, size, &node);
    if (status != JSON89_OK)
    {
        return status;
    }
    node->u.object.members = (struct json89_owned_member *)owned_payload(node);
    node->u.object.count = count;
    memset(node->u.object.members, 0,
           count * sizeof(struct json89_owned_member));
    *out = node;
    return JSON89_OK;
}

static char *owned_object_pool(json89_value *node)
{
    char *members;

    members = (char *)node->u.object.members;
    return members + node->u.object.count * sizeof(struct json89_owned_member);
}

/* ---- Validation ---------------------------------------------------------- */

static int owned_number_finite(double value)
{
    if (value != value)
    {
        return 0;
    }
    if (value > DBL_MAX)
    {
        return 0;
    }
    if (value < -DBL_MAX)
    {
        return 0;
    }
    return 1;
}

static json89_status owned_string_check(const char *bytes, size_t len)
{
    string89_view view;
    int valid;

    if (bytes == NULL)
    {
        if (len != 0)
        {
            return JSON89_EINVAL;
        }
    }
    valid = string89_view_init(&view, (const unsigned char *)bytes, len);
    if (valid != STRING89_OK)
    {
        return JSON89_EINVAL;
    }
    return JSON89_OK;
}

static int owned_key_equal(const json89_value_member *left,
                           const json89_value_member *right)
{
    int cmp;

    if (left->key_len != right->key_len)
    {
        return 0;
    }
    if (left->key_len == 0)
    {
        return 1;
    }
    cmp = memcmp(left->key, right->key, left->key_len);
    if (cmp == 0)
    {
        return 1;
    }
    return 0;
}

static json89_status owned_member_unique(const json89_value_member *members,
                                         size_t i)
{
    size_t j;
    int equal;

    for (j = 0; j < i; ++j)
    {
        equal = owned_key_equal(&members[j], &members[i]);
        if (equal != 0)
        {
            return JSON89_EINVAL;
        }
    }
    return JSON89_OK;
}

static json89_status owned_member_check(const json89_value_member *member,
                                        size_t *total)
{
    json89_status status;

    if (member->value == NULL)
    {
        return JSON89_EINVAL;
    }
    status = owned_string_check(member->key, member->key_len);
    if (status != JSON89_OK)
    {
        return status;
    }
    if (member->key_len > (size_t)-1 - *total)
    {
        return JSON89_EINVAL;
    }
    *total = *total + member->key_len;
    return JSON89_OK;
}

static json89_status owned_object_check(const json89_value_member *members,
                                        size_t count, size_t *key_bytes)
{
    size_t i;
    size_t total;
    json89_status status;

    if (count != 0)
    {
        if (members == NULL)
        {
            return JSON89_EINVAL;
        }
    }
    total = 0;
    for (i = 0; i < count; ++i)
    {
        status = owned_member_check(&members[i], &total);
        if (status != JSON89_OK)
        {
            return status;
        }
        status = owned_member_unique(members, i);
        if (status != JSON89_OK)
        {
            return status;
        }
    }
    *key_bytes = total;
    return JSON89_OK;
}

/* ---- Ownership ----------------------------------------------------------- */

static void owned_retain_one(json89_value *value)
{
    value->refs = value->refs + 1;
}

void json89_value_retain(json89_value *value)
{
    if (value != NULL)
    {
        owned_retain_one(value);
    }
}

static void owned_chain_push(json89_value **stack, json89_value *child)
{
    child->next = *stack;
    *stack = child;
}

static void owned_push_zero(json89_value **stack, json89_value *child)
{
    if (child == NULL)
    {
        return;
    }
    child->refs = child->refs - 1;
    if (child->refs == 0)
    {
        owned_chain_push(stack, child);
    }
}

static void owned_release_children(json89_value *node, json89_value **stack)
{
    size_t i;

    if (node->kind == JSON89_VALUE_ARRAY)
    {
        for (i = 0; i < node->u.array.count; ++i)
        {
            owned_push_zero(stack, node->u.array.items[i]);
        }
        return;
    }
    if (node->kind == JSON89_VALUE_OBJECT)
    {
        for (i = 0; i < node->u.object.count; ++i)
        {
            owned_push_zero(stack, node->u.object.members[i].value);
        }
    }
}

static void owned_free_node(json89_value *node)
{
    node->free_fn(node->free_ctx, node);
}

static json89_value *owned_destroy_step(json89_value *cur, json89_value *stack)
{
    owned_release_children(cur, &stack);
    owned_free_node(cur);
    return stack;
}

static json89_value *owned_stack_pop(json89_value **stack)
{
    json89_value *node;

    node = *stack;
    *stack = node->next;
    return node;
}

static void owned_destroy(json89_value *value)
{
    json89_value *stack;

    stack = NULL;
    for (;;)
    {
        stack = owned_destroy_step(value, stack);
        if (stack == NULL)
        {
            break;
        }
        value = owned_stack_pop(&stack);
    }
}

void json89_value_release(json89_value *value)
{
    if (value == NULL)
    {
        return;
    }
    value->refs = value->refs - 1;
    if (value->refs != 0)
    {
        return;
    }
    owned_destroy(value);
}

/* ---- Constructors -------------------------------------------------------- */

json89_status json89_value_null_new(const json89_value_alloc *al,
                                    json89_value **out)
{
    json89_status status;

    status = owned_node_new(al, JSON89_VALUE_NULL, sizeof(json89_value), out);
    return status;
}

json89_status json89_value_boolean_new(const json89_value_alloc *al, int value,
                                       json89_value **out)
{
    json89_value *node;
    json89_status status;

    status = owned_node_new(al, JSON89_VALUE_BOOLEAN, sizeof(*node), &node);
    if (status != JSON89_OK)
    {
        return status;
    }
    node->u.boolean = (value != 0);
    *out = node;
    return JSON89_OK;
}

json89_status json89_value_number_new(const json89_value_alloc *al,
                                      double value, json89_value **out)
{
    json89_value *node;
    json89_status status;
    int finite;

    finite = owned_number_finite(value);
    if (finite == 0)
    {
        return JSON89_EINVAL;
    }
    status = owned_node_new(al, JSON89_VALUE_NUMBER, sizeof(*node), &node);
    if (status != JSON89_OK)
    {
        return status;
    }
    node->u.number = value;
    *out = node;
    return JSON89_OK;
}

json89_status json89_value_string_new(const json89_value_alloc *al,
                                      const char *bytes, size_t len,
                                      json89_value **out)
{
    json89_value *node;
    json89_status status;
    size_t size;
    char *dst;

    status = owned_string_check(bytes, len);
    if (status != JSON89_OK)
    {
        return status;
    }
    size = owned_block_size(sizeof(*node), len);
    if (size == 0)
    {
        return JSON89_EINVAL;
    }
    status = owned_node_new(al, JSON89_VALUE_STRING, size, &node);
    if (status != JSON89_OK)
    {
        return status;
    }
    dst = (char *)owned_payload(node);
    if (len > 0)
    {
        memcpy(dst, bytes, len);
    }
    node->u.string.bytes = dst;
    node->u.string.len = len;
    *out = node;
    return JSON89_OK;
}

static void owned_array_fill(json89_value *node, json89_value *const *items,
                             size_t i)
{
    json89_value_retain(items[i]);
    node->u.array.items[i] = items[i];
}

json89_status json89_value_array_new(const json89_value_alloc *al,
                                     json89_value *const *items, size_t count,
                                     json89_value **out)
{
    json89_value *node;
    json89_status status;
    size_t i;

    if (count != 0)
    {
        if (items == NULL)
        {
            return JSON89_EINVAL;
        }
    }
    for (i = 0; i < count; ++i)
    {
        if (items[i] == NULL)
        {
            return JSON89_EINVAL;
        }
    }
    status = owned_array_blank(al, count, &node);
    if (status != JSON89_OK)
    {
        return status;
    }
    for (i = 0; i < count; ++i)
    {
        owned_array_fill(node, items, i);
    }
    *out = node;
    return JSON89_OK;
}

static char *owned_object_fill(json89_value *node,
                               const json89_value_member *members, size_t i,
                               char *pool)
{
    json89_value_retain(members[i].value);
    node->u.object.members[i].key = pool;
    node->u.object.members[i].key_len = members[i].key_len;
    node->u.object.members[i].value = members[i].value;
    if (members[i].key_len > 0)
    {
        memcpy(pool, members[i].key, members[i].key_len);
    }
    return pool + members[i].key_len;
}

json89_status json89_value_object_new(const json89_value_alloc *al,
                                      const json89_value_member *members,
                                      size_t count, json89_value **out)
{
    json89_value *node;
    json89_status status;
    char *pool;
    size_t key_bytes;
    size_t i;

    status = owned_object_check(members, count, &key_bytes);
    if (status != JSON89_OK)
    {
        return status;
    }
    status = owned_object_blank(al, count, key_bytes, &node);
    if (status != JSON89_OK)
    {
        return status;
    }
    pool = owned_object_pool(node);
    for (i = 0; i < count; ++i)
    {
        pool = owned_object_fill(node, members, i, pool);
    }
    *out = node;
    return JSON89_OK;
}

/* ---- Readers ------------------------------------------------------------- */

json89_value_kind json89_value_kind_of(const json89_value *value)
{
    return value->kind;
}

int json89_value_boolean_value(const json89_value *value)
{
    return value->u.boolean;
}

double json89_value_number_value(const json89_value *value)
{
    return value->u.number;
}

const char *json89_value_string_data(const json89_value *value)
{
    return value->u.string.bytes;
}

size_t json89_value_string_length(const json89_value *value)
{
    return value->u.string.len;
}

size_t json89_value_array_length(const json89_value *value)
{
    return value->u.array.count;
}

const json89_value *json89_value_array_get(const json89_value *value,
                                           size_t index)
{
    if (index >= value->u.array.count)
    {
        return NULL;
    }
    return value->u.array.items[index];
}

size_t json89_value_object_length(const json89_value *value)
{
    return value->u.object.count;
}

const char *json89_value_object_key(const json89_value *value, size_t index)
{
    if (index >= value->u.object.count)
    {
        return NULL;
    }
    return value->u.object.members[index].key;
}

size_t json89_value_object_key_length(const json89_value *value, size_t index)
{
    if (index >= value->u.object.count)
    {
        return 0;
    }
    return value->u.object.members[index].key_len;
}

const json89_value *json89_value_object_value(const json89_value *value,
                                              size_t index)
{
    if (index >= value->u.object.count)
    {
        return NULL;
    }
    return value->u.object.members[index].value;
}

static const struct json89_owned_member *
owned_member_at(const json89_value *value, size_t index)
{
    return &value->u.object.members[index];
}

static const json89_value *
owned_member_match(const struct json89_owned_member *member, const char *key,
                   size_t key_len)
{
    int cmp;

    if (member->key_len != key_len)
    {
        return NULL;
    }
    if (key_len == 0)
    {
        return member->value;
    }
    cmp = memcmp(member->key, key, key_len);
    if (cmp == 0)
    {
        return member->value;
    }
    return NULL;
}

static const json89_value *owned_object_find_at(const json89_value *value,
                                                const char *key, size_t key_len,
                                                size_t i)
{
    const struct json89_owned_member *member;
    const json89_value *found;

    member = owned_member_at(value, i);
    found = owned_member_match(member, key, key_len);
    return found;
}

const json89_value *json89_value_object_find(const json89_value *value,
                                             const char *key, size_t key_len)
{
    const json89_value *found;
    size_t i;

    if (key == NULL)
    {
        return NULL;
    }
    for (i = 0; i < value->u.object.count; ++i)
    {
        found = owned_object_find_at(value, key, key_len, i);
        if (found != NULL)
        {
            return found;
        }
    }
    return NULL;
}

/* ---- Document conversion ------------------------------------------------- */

struct owned_frame
{
    json89_len node;
    json89_value **slot;
    const char *key;
    size_t key_len;
    char *key_dst;
};

struct owned_work
{
    const json89_value_alloc *al;
    json89_arena *arena;
    struct owned_frame *frames;
    size_t len;
    size_t cap;
    json89_value *root;
};

static size_t owned_next_cap(size_t cap)
{
    size_t next;

    next = cap + (cap / 2) + 8;
    if (next < cap)
    {
        return 0;
    }
    if (next > (size_t)-1 / sizeof(struct owned_frame))
    {
        return 0;
    }
    return next;
}

static struct owned_frame *owned_frames_alloc(const json89_value_alloc *al,
                                              size_t cap)
{
    struct owned_frame *frames;

    frames = (struct owned_frame *)owned_malloc(
        al, cap * sizeof(struct owned_frame));
    return frames;
}

static void owned_frames_move(struct owned_work *work,
                              struct owned_frame *grown)
{
    if (work->len > 0)
    {
        memcpy(grown, work->frames, work->len * sizeof(struct owned_frame));
    }
    owned_free_mem(work->al, work->frames);
    work->frames = grown;
}

static json89_status owned_push_reserve(struct owned_work *work)
{
    struct owned_frame *grown;
    size_t cap;

    if (work->len != work->cap)
    {
        return JSON89_OK;
    }
    cap = owned_next_cap(work->cap);
    if (cap == 0)
    {
        return JSON89_ENOMEM;
    }
    grown = owned_frames_alloc(work->al, cap);
    if (grown == NULL)
    {
        return JSON89_ENOMEM;
    }
    owned_frames_move(work, grown);
    work->cap = cap;
    return JSON89_OK;
}

static json89_status owned_push(struct owned_work *work,
                                const struct owned_frame *frame)
{
    json89_status status;

    status = owned_push_reserve(work);
    if (status != JSON89_OK)
    {
        return status;
    }
    work->frames[work->len] = *frame;
    work->len = work->len + 1;
    return JSON89_OK;
}

static json89_status owned_array_step(struct owned_work *work,
                                      const struct owned_frame *frame,
                                      json89_value *node, size_t index)
{
    struct owned_frame child;
    json89_len child_node;
    json89_status status;

    child_node = json89_array_get(work->arena, frame->node, index);
    child.node = child_node;
    child.slot = &node->u.array.items[index];
    child.key = NULL;
    child.key_len = 0;
    child.key_dst = NULL;
    status = owned_push(work, &child);
    return status;
}

static json89_status owned_convert_array(struct owned_work *work,
                                         const struct owned_frame *frame)
{
    json89_value *node;
    json89_status status;
    json89_len count;
    size_t i;

    count = json89_array_length(work->arena, frame->node);
    status = owned_array_blank(work->al, count, &node);
    if (status != JSON89_OK)
    {
        return status;
    }
    *frame->slot = node;
    for (i = node->u.array.count; i > 0; --i)
    {
        status = owned_array_step(work, frame, node, i - 1);
        if (status != JSON89_OK)
        {
            return status;
        }
    }
    return JSON89_OK;
}

static size_t owned_object_total_step(struct owned_work *work, json89_len node,
                                      size_t sum, size_t index)
{
    json89_len key_len;

    key_len = json89_object_key_length(work->arena, node, index);
    return sum + key_len;
}

static json89_status owned_object_total(struct owned_work *work,
                                        json89_len node, size_t *total)
{
    json89_len count;
    size_t i;
    size_t sum;

    count = json89_object_length(work->arena, node);
    sum = 0;
    for (i = 0; i < count; ++i)
    {
        sum = owned_object_total_step(work, node, sum, i);
    }
    *total = sum;
    return JSON89_OK;
}

static json89_status owned_object_step(struct owned_work *work,
                                       const struct owned_frame *frame,
                                       json89_value *node, size_t index,
                                       size_t *off)
{
    struct owned_frame child;
    json89_len key_len;
    json89_len value_node;
    const char *key;
    char *pool;
    json89_status status;

    key_len = json89_object_key_length(work->arena, frame->node, index);
    *off = *off - key_len;
    child.key_len = key_len;
    value_node = json89_object_value(work->arena, frame->node, index);
    child.node = value_node;
    child.slot = &node->u.object.members[index].value;
    key = json89_object_key(work->arena, frame->node, index);
    child.key = key;
    pool = owned_object_pool(node);
    child.key_dst = pool + *off;
    node->u.object.members[index].key = child.key_dst;
    node->u.object.members[index].key_len = child.key_len;
    status = owned_push(work, &child);
    return status;
}

static json89_status owned_convert_object(struct owned_work *work,
                                          const struct owned_frame *frame)
{
    json89_value *node;
    json89_status status;
    json89_len count;
    size_t total;
    size_t off;
    size_t i;

    status = owned_object_total(work, frame->node, &total);
    if (status != JSON89_OK)
    {
        return status;
    }
    count = json89_object_length(work->arena, frame->node);
    status = owned_object_blank(work->al, count, total, &node);
    if (status != JSON89_OK)
    {
        return status;
    }
    *frame->slot = node;
    off = total;
    for (i = node->u.object.count; i > 0; --i)
    {
        status = owned_object_step(work, frame, node, i - 1, &off);
        if (status != JSON89_OK)
        {
            return status;
        }
    }
    return JSON89_OK;
}

static void owned_convert_key(const struct owned_frame *frame)
{
    if (frame->key_len > 0)
    {
        memcpy(frame->key_dst, frame->key, frame->key_len);
    }
}

static json89_status owned_convert_string(struct owned_work *work,
                                          const struct owned_frame *frame)
{
    const char *bytes;
    json89_len len;
    json89_status status;

    bytes = json89_string_value(work->arena, frame->node);
    len = json89_string_length(work->arena, frame->node);
    status = json89_value_string_new(work->al, bytes, len, frame->slot);
    return status;
}

static json89_status owned_convert_integer(struct owned_work *work,
                                           const struct owned_frame *frame)
{
    json89_status status;
    json89_int ival;

    ival = json89_int_value(work->arena, frame->node);
    status = json89_value_number_new(work->al, ival, frame->slot);
    return status;
}

static json89_status owned_convert_double(struct owned_work *work,
                                          const struct owned_frame *frame)
{
    json89_status status;
    double dval;

    dval = json89_double_value(work->arena, frame->node);
    status = json89_value_number_new(work->al, dval, frame->slot);
    return status;
}

static json89_status owned_convert_number(struct owned_work *work,
                                          const struct owned_frame *frame,
                                          json89_kind kind)
{
    json89_status status;

    if (kind == JSON89_INTEGER)
    {
        status = owned_convert_integer(work, frame);
        return status;
    }
    status = owned_convert_double(work, frame);
    return status;
}

static json89_status owned_convert_frame(struct owned_work *work,
                                         const struct owned_frame *frame)
{
    json89_kind kind;
    json89_status status;

    kind = json89_kind_of(work->arena, frame->node);
    if (kind == JSON89_NULL)
    {
        status = json89_value_null_new(work->al, frame->slot);
    }
    else if (kind == JSON89_FALSE)
    {
        status = json89_value_boolean_new(work->al, 0, frame->slot);
    }
    else if (kind == JSON89_TRUE)
    {
        status = json89_value_boolean_new(work->al, 1, frame->slot);
    }
    else if (kind == JSON89_INTEGER)
    {
        status = owned_convert_number(work, frame, kind);
    }
    else if (kind == JSON89_FLOAT)
    {
        status = owned_convert_number(work, frame, kind);
    }
    else if (kind == JSON89_STRING)
    {
        status = owned_convert_string(work, frame);
    }
    else if (kind == JSON89_ARRAY)
    {
        status = owned_convert_array(work, frame);
    }
    else
    {
        status = owned_convert_object(work, frame);
    }
    if (status == JSON89_OK)
    {
        if (frame->key_dst != NULL)
        {
            owned_convert_key(frame);
        }
    }
    return status;
}

static void owned_work_free(struct owned_work *work)
{
    owned_free_mem(work->al, work->frames);
    work->frames = NULL;
    work->len = 0;
    work->cap = 0;
}

static json89_status owned_convert_next(struct owned_work *work)
{
    struct owned_frame frame;
    json89_status status;

    work->len = work->len - 1;
    frame = work->frames[work->len];
    status = owned_convert_frame(work, &frame);
    return status;
}

static json89_status owned_convert(struct owned_work *work)
{
    json89_status status;

    status = JSON89_OK;
    while (work->len > 0)
    {
        status = owned_convert_next(work);
        if (status != JSON89_OK)
        {
            break;
        }
    }
    return status;
}

static void owned_work_init(struct owned_work *work, json89_arena *arena,
                            const json89_value_alloc *al)
{
    work->al = al;
    work->arena = arena;
    work->frames = NULL;
    work->len = 0;
    work->cap = 0;
    work->root = NULL;
}

json89_status json89_value_from_node(json89_arena *arena, json89_len node,
                                     const json89_value_alloc *al,
                                     json89_value **out)
{
    struct owned_work work;
    struct owned_frame frame;
    json89_status status;

    owned_work_init(&work, arena, al);
    frame.node = node;
    frame.slot = &work.root;
    frame.key = NULL;
    frame.key_len = 0;
    frame.key_dst = NULL;
    status = owned_push(&work, &frame);
    if (status != JSON89_OK)
    {
        owned_work_free(&work);
        return status;
    }
    status = owned_convert(&work);
    owned_work_free(&work);
    if (status != JSON89_OK)
    {
        json89_value_release(work.root);
        return status;
    }
    *out = work.root;
    return JSON89_OK;
}

static json89_status owned_convert_root(json89_arena *arena, json89_len root,
                                        const json89_value_alloc *al,
                                        json89_value **out)
{
    json89_status status;

    if (root == JSON89_BAD)
    {
        status = json89_arena_status(arena);
        return status;
    }
    status = json89_value_from_node(arena, root, al, out);
    return status;
}

json89_status json89_value_parse(const char *bytes, size_t len,
                                 const json89_value_alloc *al,
                                 json89_value **out)
{
    json89_arena arena;
    json89_len root;
    json89_status status;

    json89_arena_init(&arena);
    root = json89_parse(bytes, len, &arena);
    status = owned_convert_root(&arena, root, al, out);
    json89_arena_destroy(&arena);
    return status;
}
