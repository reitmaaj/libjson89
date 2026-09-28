/* test_owned_stress.c - deep, wide, long, and stormy stress for
 * json89/value.h.
 *
 * With no argument: runs every stress case. With the argument
 * "deep-release": builds a depth-10000 chain iteratively and releases the
 * root; intended to run under a deliberately small process stack.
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

static json89_value *build_chain(size_t depth)
{
    json89_value *root;
    json89_value *next;
    json89_value *item;
    size_t i;

    root = NULL;
    if (json89_value_null_new(NULL, &root) != JSON89_OK)
    {
        return NULL;
    }
    for (i = 0; i < depth; ++i)
    {
        item = root;
        next = NULL;
        if (json89_value_array_new(NULL, &item, 1, &next) != JSON89_OK)
        {
            json89_value_release(root);
            return NULL;
        }
        json89_value_release(root);
        root = next;
    }
    return root;
}

static void test_deep(void)
{
    json89_value *root;
    const json89_value *child;
    size_t i;

    root = build_chain(JSON89_MAX_DEPTH);
    check(root != NULL, "depth chain built");
    child = root;
    for (i = 0; i < JSON89_MAX_DEPTH; ++i)
    {
        if (child == NULL || json89_value_kind_of(child) != JSON89_VALUE_ARRAY)
        {
            fail("chain shape");
            return;
        }
        child = json89_value_array_get(child, 0);
    }
    check(child != NULL && json89_value_kind_of(child) == JSON89_VALUE_NULL,
          "chain ends in null");
    json89_value_release(root);
}

static void test_wide(void)
{
    json89_value *child;
    json89_value *array;
    size_t count;
    size_t i;
    json89_value *items[1];

    count = 100000;
    child = NULL;
    if (json89_value_number_new(NULL, 7.0, &child) != JSON89_OK)
    {
        fail("wide child");
        return;
    }
    items[0] = child;
    array = NULL;
    if (json89_value_array_new(NULL, items, 1, &array) != JSON89_OK)
    {
        fail("wide seed");
        json89_value_release(child);
        return;
    }
    json89_value_release(array);
    /* Rebuild one wide array whose children are all the same value. */
    array = NULL;
    {
        json89_value **items_wide;
        size_t j;

        items_wide = (json89_value **)malloc(count * sizeof(*items_wide));
        if (items_wide == NULL)
        {
            fail("wide items alloc");
            json89_value_release(child);
            return;
        }
        for (j = 0; j < count; ++j)
        {
            items_wide[j] = child;
        }
        if (json89_value_array_new(NULL, items_wide, count, &array) !=
            JSON89_OK)
        {
            fail("wide array build");
            free(items_wide);
            json89_value_release(child);
            return;
        }
        free(items_wide);
    }
    check(json89_value_array_length(array) == count, "wide length");
    for (i = 0; i < count; i = i + 9973)
    {
        check(json89_value_array_get(array, i) == child, "wide element");
    }
    json89_value_release(array);
    json89_value_release(child);
}

static void test_long_string(void)
{
    char *bytes;
    json89_value *string_value;
    size_t len;
    size_t i;

    len = 8 * 1024 * 1024;
    bytes = (char *)malloc(len);
    if (bytes == NULL)
    {
        fail("long string buffer");
        return;
    }
    memset(bytes, 'a', len);
    string_value = NULL;
    if (json89_value_string_new(NULL, bytes, len, &string_value) != JSON89_OK)
    {
        fail("long string build");
        free(bytes);
        return;
    }
    check(json89_value_string_length(string_value) == len, "long string len");
    for (i = 0; i < len; i = i + 524287)
    {
        check(json89_value_string_data(string_value)[i] == 'a',
              "long string byte");
    }
    json89_value_release(string_value);
    free(bytes);
}

static void test_storm(void)
{
    json89_value *child;
    unsigned long i;

    child = NULL;
    if (json89_value_string_new(NULL, "storm", 5, &child) != JSON89_OK)
    {
        fail("storm child");
        return;
    }
    for (i = 0; i < 100000; ++i)
    {
        json89_value_retain(child);
        json89_value_release(child);
    }
    check(json89_value_string_length(child) == 5, "storm survived");
    json89_value_release(child);
}

static void test_parse_deep(void)
{
    char *bytes;
    json89_value *value;
    size_t depth;
    size_t len;
    size_t i;
    json89_status status;

    depth = JSON89_MAX_DEPTH;
    len = 2 * depth + 1;
    bytes = (char *)malloc(len);
    if (bytes == NULL)
    {
        fail("parse deep buffer");
        return;
    }
    for (i = 0; i < depth; ++i)
    {
        bytes[i] = '[';
    }
    bytes[depth] = '0';
    for (i = 0; i < depth; ++i)
    {
        bytes[depth + 1 + i] = ']';
    }
    value = NULL;
    status = json89_value_parse(bytes, len, NULL, &value);
    check(status == JSON89_OK, "parse deep ok");
    if (status == JSON89_OK)
    {
        json89_value_release(value);
    }
    free(bytes);
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "deep-release") == 0)
    {
        test_deep();
    }
    else
    {
        test_deep();
        test_wide();
        test_long_string();
        test_storm();
        test_parse_deep();
    }
    if (failures != 0)
    {
        fprintf(stderr, "test_owned_stress: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_owned_stress: OK\n");
    return 0;
}
