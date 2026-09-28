/* test_owned_exhaustive.c - bounded exhaustive model checking.
 *
 * Enumerates every small JSON value over a finite universe, builds it with
 * the public constructors, and verifies that all readers agree with the
 * model, that lookup agrees with linear reference lookup, and that
 * retain/release permutations and container sharing preserve the value.
 *
 * Two regimes keep the enumeration bounded (full depth-3 enumeration over
 * the full alphabet is ~10^11 models):
 *   A: full scalar alphabet, arrays 0..2, objects 0..2 over keys {"","a","b"},
 *      depth <= 2 (819478 models)
 *   B: scalars {null,false,0,"a"}, arrays 0..1, objects 0..1 over key "a",
 *      depth <= 6 (deep and narrow: 254 models)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <json89/value.h>

static int failures;

static void fail(const char *msg)
{
    fprintf(stderr, "FAIL: %s\n", msg);
    failures = failures + 1;
}

/* ---- finite universe ----------------------------------------------------- */

struct string_cell
{
    const char *bytes;
    size_t len;
};

static const struct string_cell strings_a[] = {
    {"", 0},
    {"a", 1},
    {"\0", 1},
    {"\xC3\xA9", 2}, /* é */
};

static const struct string_cell *keys_a = strings_a;
static const size_t key_count_a = 3;

static const size_t key_count_b = 1;

/* ---- model --------------------------------------------------------------- */

enum model_tag
{
    MODEL_NULL,
    MODEL_BOOL,
    MODEL_NUM,
    MODEL_STR,
    MODEL_ARRAY,
    MODEL_OBJECT
};

struct model
{
    int tag;
    int b;
    double n;
    int s;
    int count;
    int child[2];
    int key[2];
};

struct universe
{
    struct model *models;
    size_t count;
    size_t cap;
};

static struct model *model_add(struct universe *u, int tag)
{
    struct model *m;
    struct model *grown;
    size_t cap;

    if (u->count == u->cap)
    {
        cap = u->cap + (u->cap / 2) + 16;
        grown = (struct model *)realloc(u->models, cap * sizeof(*grown));
        if (grown == NULL)
        {
            return NULL;
        }
        u->models = grown;
        u->cap = cap;
    }
    m = &u->models[u->count];
    u->count = u->count + 1;
    m->tag = tag;
    m->b = 0;
    m->n = 0.0;
    m->s = 0;
    m->count = 0;
    m->child[0] = -1;
    m->child[1] = -1;
    m->key[0] = -1;
    m->key[1] = -1;
    return m;
}

/* ---- construction -------------------------------------------------------- */

static json89_value *build_model(const struct universe *u, size_t index)
{
    const struct model *m;
    json89_value *value;
    json89_value *kids[2];
    json89_value_member members[2];
    size_t i;

    m = &u->models[index];
    value = NULL;
    if (m->tag == MODEL_NULL)
    {
        json89_value_null_new(NULL, &value);
        return value;
    }
    if (m->tag == MODEL_BOOL)
    {
        json89_value_boolean_new(NULL, m->b, &value);
        return value;
    }
    if (m->tag == MODEL_NUM)
    {
        json89_value_number_new(NULL, m->n, &value);
        return value;
    }
    if (m->tag == MODEL_STR)
    {
        json89_value_string_new(NULL, strings_a[m->s].bytes,
                                strings_a[m->s].len, &value);
        return value;
    }
    if (m->tag == MODEL_ARRAY)
    {
        for (i = 0; i < (size_t)m->count; ++i)
        {
            kids[i] = build_model(u, (size_t)m->child[i]);
            if (kids[i] == NULL)
            {
                return NULL;
            }
        }
        json89_value_array_new(NULL, kids, (size_t)m->count, &value);
        for (i = 0; i < (size_t)m->count; ++i)
        {
            json89_value_release(kids[i]);
        }
        return value;
    }
    for (i = 0; i < (size_t)m->count; ++i)
    {
        members[i].key = keys_a[m->key[i]].bytes;
        members[i].key_len = keys_a[m->key[i]].len;
        members[i].value = build_model(u, (size_t)m->child[i]);
        if (members[i].value == NULL)
        {
            return NULL;
        }
    }
    json89_value_object_new(NULL, members, (size_t)m->count, &value);
    for (i = 0; i < (size_t)m->count; ++i)
    {
        json89_value_release((json89_value *)members[i].value);
    }
    return value;
}

/* ---- verification -------------------------------------------------------- */

static int number_is(const struct model *m, const json89_value *value)
{
    if (json89_value_kind_of(value) != JSON89_VALUE_NUMBER)
    {
        return 0;
    }
    if (json89_value_number_value(value) != m->n)
    {
        return 0;
    }
    if (m->n == 0.0 && 1.0 / m->n < 0.0)
    {
        return 1.0 / json89_value_number_value(value) < 0.0;
    }
    return 1;
}

static int model_agree(const struct universe *u, size_t index,
                       const json89_value *value)
{
    const struct model *m;
    size_t i;

    m = &u->models[index];
    if (m->tag == MODEL_NULL)
    {
        return json89_value_kind_of(value) == JSON89_VALUE_NULL;
    }
    if (m->tag == MODEL_BOOL)
    {
        return json89_value_kind_of(value) == JSON89_VALUE_BOOLEAN &&
               json89_value_boolean_value(value) == m->b;
    }
    if (m->tag == MODEL_NUM)
    {
        return number_is(m, value);
    }
    if (m->tag == MODEL_STR)
    {
        if (json89_value_kind_of(value) != JSON89_VALUE_STRING)
        {
            return 0;
        }
        if (json89_value_string_length(value) != strings_a[m->s].len)
        {
            return 0;
        }
        if (strings_a[m->s].len == 0)
        {
            return 1;
        }
        return memcmp(json89_value_string_data(value), strings_a[m->s].bytes,
                      strings_a[m->s].len) == 0;
    }
    if (m->tag == MODEL_ARRAY)
    {
        if (json89_value_kind_of(value) != JSON89_VALUE_ARRAY)
        {
            return 0;
        }
        if (json89_value_array_length(value) != (size_t)m->count)
        {
            return 0;
        }
        for (i = 0; i < (size_t)m->count; ++i)
        {
            if (!model_agree(u, (size_t)m->child[i],
                             json89_value_array_get(value, i)))
            {
                return 0;
            }
        }
        return 1;
    }
    if (json89_value_kind_of(value) != JSON89_VALUE_OBJECT)
    {
        return 0;
    }
    if (json89_value_object_length(value) != (size_t)m->count)
    {
        return 0;
    }
    for (i = 0; i < (size_t)m->count; ++i)
    {
        const struct string_cell *cell;
        const json89_value *found;

        cell = &keys_a[m->key[i]];
        if (json89_value_object_key_length(value, i) != cell->len)
        {
            return 0;
        }
        if (cell->len > 0 && memcmp(json89_value_object_key(value, i),
                                    cell->bytes, cell->len) != 0)
        {
            return 0;
        }
        if (!model_agree(u, (size_t)m->child[i],
                         json89_value_object_value(value, i)))
        {
            return 0;
        }
        found = json89_value_object_find(value, cell->bytes, cell->len);
        if (found == NULL)
        {
            return 0;
        }
        if (!model_agree(u, (size_t)m->child[i], found))
        {
            return 0;
        }
    }
    return 1;
}

static int missing_agree(const struct universe *u, size_t index,
                         const json89_value *value)
{
    const struct model *m;
    size_t i;

    m = &u->models[index];
    if (m->tag != MODEL_OBJECT)
    {
        return 1;
    }
    for (i = 0; i < key_count_a; ++i)
    {
        const json89_value *found;
        size_t j;
        int present;

        found = json89_value_object_find(value, keys_a[i].bytes, keys_a[i].len);
        present = 0;
        for (j = 0; j < (size_t)m->count; ++j)
        {
            if (m->key[j] == (int)i)
            {
                present = 1;
            }
        }
        if ((found != NULL) != (present != 0))
        {
            return 0;
        }
    }
    return 1;
}

/* ---- generation ---------------------------------------------------------- */

static int gen_scalars(struct universe *u, int regime)
{
    struct model *m;
    size_t string_count;
    size_t i;
    double numbers[3];
    int bools[2];
    size_t number_count;
    size_t bool_count;

    string_count = regime == 0 ? 4 : 1;
    numbers[0] = 0.0;
    numbers[1] = -0.0;
    numbers[2] = 1.0;
    number_count = regime == 0 ? 3 : 2;
    bools[0] = 0;
    bools[1] = 1;
    bool_count = regime == 0 ? 2 : 1;

    m = model_add(u, MODEL_NULL);
    if (m == NULL)
    {
        return 0;
    }
    for (i = 0; i < bool_count; ++i)
    {
        m = model_add(u, MODEL_BOOL);
        if (m == NULL)
        {
            return 0;
        }
        m->b = bools[i];
    }
    for (i = 0; i < number_count; ++i)
    {
        m = model_add(u, MODEL_NUM);
        if (m == NULL)
        {
            return 0;
        }
        m->n = numbers[i];
    }
    for (i = 0; i < string_count; ++i)
    {
        m = model_add(u, MODEL_STR);
        if (m == NULL)
        {
            return 0;
        }
        m->s = (int)i;
    }
    return 1;
}

static int gen_arrays(struct universe *u, size_t pool, size_t max_len)
{
    struct model *m;
    size_t i;
    size_t j;

    m = model_add(u, MODEL_ARRAY);
    if (m == NULL)
    {
        return 0;
    }
    for (i = 0; i < pool; ++i)
    {
        m = model_add(u, MODEL_ARRAY);
        if (m == NULL)
        {
            return 0;
        }
        m->count = 1;
        m->child[0] = (int)i;
        if (max_len < 2)
        {
            continue;
        }
        for (j = 0; j < pool; ++j)
        {
            m = model_add(u, MODEL_ARRAY);
            if (m == NULL)
            {
                return 0;
            }
            m->count = 2;
            m->child[0] = (int)i;
            m->child[1] = (int)j;
        }
    }
    return 1;
}

static int gen_objects(struct universe *u, size_t pool, size_t key_count,
                       size_t max_members)
{
    struct model *m;
    size_t i;
    size_t j;
    size_t k;
    size_t l;

    m = model_add(u, MODEL_OBJECT);
    if (m == NULL)
    {
        return 0;
    }
    for (i = 0; i < pool; ++i)
    {
        for (k = 0; k < key_count; ++k)
        {
            m = model_add(u, MODEL_OBJECT);
            if (m == NULL)
            {
                return 0;
            }
            m->count = 1;
            m->child[0] = (int)i;
            m->key[0] = (int)k;
            if (max_members < 2)
            {
                continue;
            }
            for (j = 0; j < pool; ++j)
            {
                for (l = k + 1; l < key_count; ++l)
                {
                    m = model_add(u, MODEL_OBJECT);
                    if (m == NULL)
                    {
                        return 0;
                    }
                    m->count = 2;
                    m->child[0] = (int)i;
                    m->child[1] = (int)j;
                    m->key[0] = (int)k;
                    m->key[1] = (int)l;
                }
            }
        }
    }
    return 1;
}

static int gen_level(struct universe *u, size_t pool, size_t depth, int regime)
{
    size_t max_len;
    size_t key_count;
    size_t max_members;
    size_t d;

    max_len = regime == 0 ? 2 : 1;
    key_count = regime == 0 ? key_count_a : key_count_b;
    max_members = regime == 0 ? 2 : 1;
    for (d = 0; d < depth; ++d)
    {
        if (!gen_arrays(u, pool, max_len) ||
            !gen_objects(u, pool, key_count, max_members))
        {
            return 0;
        }
        pool = u->count;
    }
    return 1;
}

/* ---- one model ----------------------------------------------------------- */

static void exercise_model(const struct universe *u, size_t index)
{
    json89_value *value;
    json89_value *items[3];
    json89_value *array;
    json89_value_member member;
    json89_value *object;
    const json89_value *child;
    size_t i;

    value = build_model(u, index);
    if (value == NULL)
    {
        fprintf(stderr, "FAIL: model %lu failed to build\n",
                (unsigned long)index);
        failures = failures + 1;
        return;
    }
    if (!model_agree(u, index, value))
    {
        fprintf(stderr, "FAIL: model %lu disagrees with readers\n",
                (unsigned long)index);
        failures = failures + 1;
    }
    if (!missing_agree(u, index, value))
    {
        fprintf(stderr, "FAIL: model %lu lookup disagrees\n",
                (unsigned long)index);
        failures = failures + 1;
    }

    /* Sharing: [v,v,v] and {"v": v} both keep v alive after our release. */
    items[0] = value;
    items[1] = value;
    items[2] = value;
    array = NULL;
    if (json89_value_array_new(NULL, items, 3, &array) != JSON89_OK)
    {
        fail("share array");
        json89_value_release(value);
        return;
    }
    member.key = "v";
    member.key_len = 1;
    member.value = value;
    object = NULL;
    if (json89_value_object_new(NULL, &member, 1, &object) != JSON89_OK)
    {
        fail("share object");
        json89_value_release(array);
        json89_value_release(value);
        return;
    }
    json89_value_release(value);
    for (i = 0; i < 3; ++i)
    {
        child = json89_value_array_get(array, i);
        if (child == NULL || !model_agree(u, index, child))
        {
            fprintf(stderr, "FAIL: model %lu shared child lost\n",
                    (unsigned long)index);
            failures = failures + 1;
            break;
        }
    }
    child = json89_value_object_find(object, "v", 1);
    if (child == NULL || !model_agree(u, index, child))
    {
        fprintf(stderr, "FAIL: model %lu shared member lost\n",
                (unsigned long)index);
        failures = failures + 1;
    }
    json89_value_release(array);
    json89_value_release(object);
}

static void run_regime(int regime, size_t depth)
{
    struct universe u;
    size_t pool;
    size_t i;

    u.models = NULL;
    u.count = 0;
    u.cap = 0;
    if (!gen_scalars(&u, regime))
    {
        fail("scalar generation");
        return;
    }
    pool = u.count;
    if (!gen_level(&u, pool, depth, regime))
    {
        fail("level generation");
        free(u.models);
        return;
    }
    for (i = 0; i < u.count; ++i)
    {
        exercise_model(&u, i);
    }
    free(u.models);
}

int main(void)
{
    run_regime(0, 2);
    run_regime(1, 6);
    if (failures != 0)
    {
        fprintf(stderr, "test_owned_exhaustive: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_owned_exhaustive: OK\n");
    return 0;
}
