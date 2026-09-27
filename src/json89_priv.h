#ifndef JSON89_PRIV_H
#define JSON89_PRIV_H

#include "../include/json89.h"
#include "string89.h"

/* Internal node and member layouts. Nodes and member slots are stored as
 * byte offsets into the single arena block, so a node index doubles as a
 * byte offset.
 *
 * String bytes and object keys are owned string89 values. A string node and an
 * object member store a registry offset; the registry node (allocated in the
 * arena block) holds the string89. Offset 0 of the block is the registry head;
 * JSON89_BAD means the registry is empty. The arena owns every registered string89
 * and releases them in json89_arena_destroy. */

typedef struct json89_priv_node {
    json89_kind kind;
    json89_len n;      /* string bytes / array len / object member count */
    json89_len base;   /* string byte offset / first child slot / first member */
    json89_int iv;     /* integer value when kind == JSON89_INTEGER */
    double dv;      /* double value when kind == JSON89_FLOAT */
} json89_priv_node;

typedef struct json89_priv_member {
    json89_len ko;     /* key string byte offset */
    json89_len kl;     /* key string byte length */
    json89_len value;  /* value node index */
} json89_priv_member;

typedef union json89_priv_align {
    long l;
    size_t s;
    void *p;
} json89_priv_align;

#define JSON89_PRIV_ALIGN (sizeof(json89_priv_align))

/* arena */
json89_len json89_priv_alloc(json89_arena *a, json89_len size);
void *json89_priv_ptr(json89_arena *a, json89_len off);
int json89_priv_is_bad(json89_len x);
void json89_priv_set_error(json89_arena *a, const char *msg);
void json89_priv_set_status(json89_arena *a, json89_status status);
void json89_priv_mark_failed(json89_arena *a, json89_status status);

/* node field accessors */
json89_kind json89_priv_node_kind(json89_arena *a, json89_len node);
json89_len json89_priv_node_n(json89_arena *a, json89_len node);
json89_len json89_priv_node_base(json89_arena *a, json89_len node);
json89_int json89_priv_node_iv(json89_arena *a, json89_len node);
double json89_priv_node_dv(json89_arena *a, json89_len node);
void json89_priv_node_set_kind(json89_arena *a, json89_len node, json89_kind kind);
void json89_priv_node_set_n(json89_arena *a, json89_len node, json89_len n);
void json89_priv_node_set_base(json89_arena *a, json89_len node, json89_len base);
void json89_priv_node_set_iv(json89_arena *a, json89_len node, json89_int iv);
void json89_priv_node_set_dv(json89_arena *a, json89_len node, double dv);

/* construction */
json89_len json89_priv_new_node(json89_arena *a);
json89_len json89_priv_add_string(json89_arena *a, const char *s, json89_len len);
json89_len json89_priv_string_node(json89_arena *a, const string89 *owned);
json89_len json89_priv_add_int(json89_arena *a, json89_int v);
json89_len json89_priv_add_double(json89_arena *a, double v);
json89_len json89_priv_make_array(json89_arena *a, json89_len count);
json89_len json89_priv_make_object(json89_arena *a, json89_len count);
void json89_priv_array_set_child(json89_arena *a, json89_len arr, json89_len i, json89_len child);
void json89_priv_object_set_member(json89_arena *a, json89_len obj, json89_len i,
                           json89_len ko, json89_len kl, json89_len value);

/* owned-string registry */
json89_len json89_priv_str_register(json89_arena *a, const string89 *s);
const string89 *json89_priv_str_at(json89_arena *a, json89_len off);
const char *json89_priv_str_bytes(json89_arena *a, json89_len off);
json89_len json89_priv_str_len(json89_arena *a, json89_len off);
void json89_priv_str_release_all(json89_arena *a);

/* array / object member reads */
json89_len json89_priv_child_id(json89_arena *a, json89_len base, json89_len i);
json89_len json89_priv_member_ko(json89_arena *a, json89_len base, json89_len i);
json89_len json89_priv_member_kl(json89_arena *a, json89_len base, json89_len i);
json89_len json89_priv_member_value(json89_arena *a, json89_len base, json89_len i);

/* parse entry */
json89_len json89_priv_parse_bytes(const char *buf, json89_len len, json89_arena *a);

#endif
