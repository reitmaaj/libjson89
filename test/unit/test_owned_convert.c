/* test_owned_convert.c - document conversion and parser differential.
 *
 * Walks the vendored corpus in test/json:
 *   n_*.json, i_* pinned rejected  -> json89_parse and json89_value_parse
 *                                      must both reject (EFORMAT)
 *   y_* (minus duplicate-key pins), i_* pinned accepted
 *                                   -> both must accept, and the arena tree
 *                                      and the owned tree must agree
 *                                      recursively (kind, bytes, order)
 */
#include <dirent.h>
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

/* ---- file loading -------------------------------------------------------- */

static char *read_file(const char *path, size_t *len)
{
    FILE *fp;
    long size;
    char *bytes;

    fp = fopen(path, "rb");
    if (fp == NULL)
    {
        return NULL;
    }
    if (fseek(fp, 0, SEEK_END) != 0)
    {
        fclose(fp);
        return NULL;
    }
    size = ftell(fp);
    if (size < 0 || fseek(fp, 0, SEEK_SET) != 0)
    {
        fclose(fp);
        return NULL;
    }
    bytes = (char *)malloc((size_t)size + 1);
    if (bytes == NULL)
    {
        fclose(fp);
        return NULL;
    }
    if (fread(bytes, 1, (size_t)size, fp) != (size_t)size)
    {
        free(bytes);
        fclose(fp);
        return NULL;
    }
    fclose(fp);
    bytes[size] = '\0';
    *len = (size_t)size;
    return bytes;
}

/* ---- classification ------------------------------------------------------ */

static int y_reject(const char *name)
{
    if (strcmp(name, "y_object_duplicated_key.json") == 0)
    {
        return 1;
    }
    if (strcmp(name, "y_object_duplicated_key_and_value.json") == 0)
    {
        return 1;
    }
    return 0;
}

static int i_accept(const char *name)
{
    if (strcmp(name, "i_structure_500_nested_arrays.json") == 0)
    {
        return 1;
    }
    if (strcmp(name, "i_structure_UTF-8_BOM_empty_object.json") == 0)
    {
        return 1;
    }
    return 0;
}

/* ---- recursive agreement check ------------------------------------------- */

static int tree_agree(json89_arena *arena, json89_len node,
                      const json89_value *value);

static int number_agree(json89_arena *arena, json89_len node,
                        const json89_value *value)
{
    double arena_number;
    double owned_number;

    if (json89_kind_of(arena, node) == JSON89_INTEGER)
    {
        arena_number = json89_int_value(arena, node);
    }
    else
    {
        arena_number = json89_double_value(arena, node);
    }
    if (json89_value_kind_of(value) != JSON89_VALUE_NUMBER)
    {
        return 0;
    }
    owned_number = json89_value_number_value(value);
    return arena_number == owned_number;
}

static int member_agree(json89_arena *arena, json89_len node, size_t i,
                        const json89_value *object)
{
    const char *arena_key;
    const char *owned_key;
    json89_len arena_key_len;
    size_t owned_key_len;

    arena_key = json89_object_key(arena, node, i);
    arena_key_len = json89_object_key_length(arena, node, i);
    owned_key = json89_value_object_key(object, i);
    owned_key_len = json89_value_object_key_length(object, i);
    if ((size_t)arena_key_len != owned_key_len)
    {
        return 0;
    }
    if (arena_key_len > 0 &&
        memcmp(arena_key, owned_key, (size_t)arena_key_len) != 0)
    {
        return 0;
    }
    return tree_agree(arena, json89_object_value(arena, node, i),
                      json89_value_object_value(object, i));
}

static int tree_agree(json89_arena *arena, json89_len node,
                      const json89_value *value)
{
    json89_kind kind;
    json89_len count;
    json89_len i;

    kind = json89_kind_of(arena, node);
    if (kind == JSON89_NULL)
    {
        return json89_value_kind_of(value) == JSON89_VALUE_NULL;
    }
    if (kind == JSON89_FALSE || kind == JSON89_TRUE)
    {
        if (json89_value_kind_of(value) != JSON89_VALUE_BOOLEAN)
        {
            return 0;
        }
        return json89_value_boolean_value(value) == (kind == JSON89_TRUE);
    }
    if (kind == JSON89_INTEGER || kind == JSON89_FLOAT)
    {
        return number_agree(arena, node, value);
    }
    if (kind == JSON89_STRING)
    {
        json89_len len;

        if (json89_value_kind_of(value) != JSON89_VALUE_STRING)
        {
            return 0;
        }
        len = json89_string_length(arena, node);
        if ((size_t)len != json89_value_string_length(value))
        {
            return 0;
        }
        if (len > 0 &&
            memcmp(json89_string_value(arena, node),
                   json89_value_string_data(value), (size_t)len) != 0)
        {
            return 0;
        }
        return 1;
    }
    if (kind == JSON89_ARRAY)
    {
        if (json89_value_kind_of(value) != JSON89_VALUE_ARRAY)
        {
            return 0;
        }
        count = json89_array_length(arena, node);
        if ((size_t)count != json89_value_array_length(value))
        {
            return 0;
        }
        for (i = 0; i < count; ++i)
        {
            if (!tree_agree(arena, json89_array_get(arena, node, i),
                            json89_value_array_get(value, (size_t)i)))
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
    count = json89_object_length(arena, node);
    if ((size_t)count != json89_value_object_length(value))
    {
        return 0;
    }
    for (i = 0; i < count; ++i)
    {
        if (!member_agree(arena, node, (size_t)i, value))
        {
            return 0;
        }
    }
    return 1;
}

/* ---- one file ------------------------------------------------------------ */

static void check_file(const char *name, int expect_accept)
{
    char path[1024];
    char *bytes;
    size_t len;
    json89_arena arena;
    json89_len root;
    json89_value *value;
    json89_status status;

    sprintf(path, "test/json/%s", name);
    bytes = read_file(path, &len);
    if (bytes == NULL)
    {
        fprintf(stderr, "FAIL: cannot read %s\n", path);
        failures = failures + 1;
        return;
    }
    json89_arena_init(&arena);
    root = json89_parse(bytes, (json89_len)len, &arena);
    value = NULL;
    status = json89_value_parse(bytes, len, NULL, &value);
    if (expect_accept)
    {
        if (root == JSON89_BAD)
        {
            fprintf(stderr, "FAIL: %s: arena rejected\n", name);
            failures = failures + 1;
        }
        else if (status != JSON89_OK)
        {
            fprintf(stderr, "FAIL: %s: value parse rejected (%d)\n", name,
                    (int)status);
            failures = failures + 1;
        }
        else
        {
            if (!tree_agree(&arena, root, value))
            {
                fprintf(stderr, "FAIL: %s: trees disagree\n", name);
                failures = failures + 1;
            }
        }
        json89_value_release(value);
    }
    else
    {
        if (root != JSON89_BAD)
        {
            fprintf(stderr, "FAIL: %s: arena accepted\n", name);
            failures = failures + 1;
        }
        else if (status != JSON89_EFORMAT)
        {
            fprintf(stderr, "FAIL: %s: value parse status %d, want EFORMAT\n",
                    name, (int)status);
            failures = failures + 1;
        }
        else if (value != NULL)
        {
            fprintf(stderr, "FAIL: %s: value written on rejection\n", name);
            failures = failures + 1;
        }
    }
    json89_arena_destroy(&arena);
    free(bytes);
}

/* ---- corpus walk --------------------------------------------------------- */

static int path_is_json(const char *name)
{
    size_t len;

    len = strlen(name);
    return len > 5 && strcmp(name + len - 5, ".json") == 0;
}

static void walk_corpus(void)
{
    DIR *dir;
    struct dirent *entry;

    dir = opendir("test/json");
    if (dir == NULL)
    {
        fail("cannot open test/json");
        return;
    }
    for (;;)
    {
        entry = readdir(dir);
        if (entry == NULL)
        {
            break;
        }
        if (!path_is_json(entry->d_name))
        {
            continue;
        }
        if (entry->d_name[0] == 'n')
        {
            check_file(entry->d_name, 0);
        }
        else if (entry->d_name[0] == 'y')
        {
            check_file(entry->d_name, y_reject(entry->d_name) ? 0 : 1);
        }
        else if (entry->d_name[0] == 'i')
        {
            check_file(entry->d_name, i_accept(entry->d_name) ? 1 : 0);
        }
    }
    closedir(dir);
}

/* ---- embedded-NUL and number folding spot checks --------------------------
 */

static void test_spot_checks(void)
{
    json89_value *value;
    json89_status status;
    static const char doc[] = "{\"a\\u0000b\":[1,1.0,1e0],\"c\":\"\\u0000\"}";
    size_t len;

    len = strlen(doc);
    value = NULL;
    status = json89_value_parse(doc, len, NULL, &value);
    check(status == JSON89_OK, "spot parse ok");
    if (status == JSON89_OK)
    {
        const json89_value *array;

        check(json89_value_object_length(value) == 2, "spot member count");
        check(json89_value_object_key_length(value, 0) == 3, "spot key len");
        check(memcmp(json89_value_object_key(value, 0), "a\0b", 3) == 0,
              "spot key bytes");
        array = json89_value_object_value(value, 0);
        check(json89_value_number_value(json89_value_array_get(array, 0)) ==
                  json89_value_number_value(json89_value_array_get(array, 1)),
              "int and float fold to one number");
        check(json89_value_number_value(json89_value_array_get(array, 1)) ==
                  json89_value_number_value(json89_value_array_get(array, 2)),
              "float forms fold to one number");
    }
    json89_value_release(value);
}

int main(void)
{
    walk_corpus();
    test_spot_checks();
    if (failures != 0)
    {
        fprintf(stderr, "test_owned_convert: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_owned_convert: OK\n");
    return 0;
}
