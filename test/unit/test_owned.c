/* test_owned.c - json89/value.h scalars, containers, and ownership. */
#include <float.h>
#include <stdio.h>
#include <string.h>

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

/* ---- Scalars ------------------------------------------------------------- */

static void test_scalars(void)
{
    json89_value *null_value;
    json89_value *boolean_value;
    json89_value *number_value;
    json89_value *string_value;
    json89_status status;

    status = json89_value_null_new(NULL, &null_value);
    check(status == JSON89_OK, "null ok");
    check(json89_value_kind_of(null_value) == JSON89_VALUE_NULL, "null kind");
    json89_value_release(null_value);

    status = json89_value_boolean_new(NULL, 0, &boolean_value);
    check(status == JSON89_OK, "boolean false ok");
    check(json89_value_kind_of(boolean_value) == JSON89_VALUE_BOOLEAN,
          "boolean kind");
    check(json89_value_boolean_value(boolean_value) == 0, "boolean false");
    json89_value_release(boolean_value);

    status = json89_value_boolean_new(NULL, 7, &boolean_value);
    check(status == JSON89_OK, "boolean true ok");
    check(json89_value_boolean_value(boolean_value) == 1, "boolean true");
    json89_value_release(boolean_value);

    status = json89_value_number_new(NULL, 1.5, &number_value);
    check(status == JSON89_OK, "number ok");
    check(json89_value_kind_of(number_value) == JSON89_VALUE_NUMBER,
          "number kind");
    check(json89_value_number_value(number_value) == 1.5, "number value");
    json89_value_release(number_value);

    status = json89_value_number_new(NULL, 0.0, &number_value);
    check(status == JSON89_OK, "zero ok");
    json89_value_release(number_value);

    status = json89_value_number_new(NULL, -0.0, &number_value);
    check(status == JSON89_OK, "negative zero ok");
    check(json89_value_number_value(number_value) == 0.0, "negative zero");
    check(1.0 / json89_value_number_value(number_value) < 0.0,
          "negative zero sign");
    json89_value_release(number_value);

    status = json89_value_number_new(NULL, DBL_MAX, &number_value);
    check(status == JSON89_OK, "dbl_max ok");
    json89_value_release(number_value);

    status = json89_value_string_new(NULL, "", 0, &string_value);
    check(status == JSON89_OK, "empty string ok");
    check(json89_value_string_length(string_value) == 0, "empty len");
    json89_value_release(string_value);

    status = json89_value_string_new(NULL, "hello", 5, &string_value);
    check(status == JSON89_OK, "string ok");
    check(json89_value_string_length(string_value) == 5, "string len");
    check(memcmp(json89_value_string_data(string_value), "hello", 5) == 0,
          "string bytes");
    json89_value_release(string_value);
}

static void test_rejections(void)
{
    json89_value *out;
    double nan;
    const char *nul_bytes;

    out = (json89_value *)&failures; /* sentinel: must stay unchanged */
    nan = 0.0 / 0.0;
    check(json89_value_number_new(NULL, nan, &out) == JSON89_EINVAL,
          "nan rejected");
    check(json89_value_number_new(NULL, DBL_MAX * 2.0, &out) == JSON89_EINVAL,
          "infinity rejected");
    check(json89_value_number_new(NULL, -DBL_MAX * 2.0, &out) == JSON89_EINVAL,
          "-infinity rejected");
    check(out == (json89_value *)&failures, "out unchanged on rejection");

    nul_bytes = "a\0b";
    check(json89_value_string_new(NULL, nul_bytes, 3, &out) == JSON89_OK,
          "embedded nul accepted");
    check(json89_value_string_length(out) == 3, "embedded nul len");
    check(memcmp(json89_value_string_data(out), nul_bytes, 3) == 0,
          "embedded nul bytes");
    json89_value_release(out);

    /* 0xC0 0x80 is an overlong encoding of NUL: malformed UTF-8. */
    check(json89_value_string_new(NULL, "\xC0\x80", 2, &out) == JSON89_EINVAL,
          "overlong rejected");
    check(json89_value_string_new(NULL, NULL, 1, &out) == JSON89_EINVAL,
          "null bytes rejected");
    check(json89_value_string_new(NULL, NULL, 0, &out) == JSON89_OK,
          "null empty accepted");
    json89_value_release(out);
}

/* ---- Arrays -------------------------------------------------------------- */

static void test_arrays(void)
{
    json89_value *items[2];
    json89_value *array;
    json89_status status;

    status = json89_value_array_new(NULL, NULL, 0, &array);
    check(status == JSON89_OK, "empty array ok");
    check(json89_value_array_length(array) == 0, "empty array len");
    check(json89_value_array_get(array, 0) == NULL, "empty array get");
    json89_value_release(array);

    items[0] = NULL;
    items[1] = NULL;
    status = json89_value_number_new(NULL, 1.0, &items[0]);
    check(status == JSON89_OK, "item 0");
    status = json89_value_number_new(NULL, 2.0, &items[1]);
    check(status == JSON89_OK, "item 1");

    status = json89_value_array_new(NULL, items, 2, &array);
    check(status == JSON89_OK, "array ok");
    check(json89_value_array_length(array) == 2, "array len");
    check(json89_value_array_get(array, 0) == items[0], "array[0]");
    check(json89_value_array_get(array, 1) == items[1], "array[1]");
    check(json89_value_array_get(array, 2) == NULL, "array[2] out of range");

    /* Parent retains children: releasing our references keeps them alive. */
    json89_value_release(items[0]);
    json89_value_release(items[1]);
    check(json89_value_number_value(json89_value_array_get(array, 0)) == 1.0,
          "array child survives caller release");
    check(json89_value_number_value(json89_value_array_get(array, 1)) == 2.0,
          "array child survives caller release 2");
    json89_value_release(array);

    check(json89_value_array_new(NULL, NULL, 1, &array) == JSON89_EINVAL,
          "null items rejected");
    items[0] = NULL;
    check(json89_value_array_new(NULL, items, 1, &array) == JSON89_EINVAL,
          "null item rejected");
}

/* ---- Objects ------------------------------------------------------------- */

static void test_objects(void)
{
    json89_value *value;
    json89_value *object;
    json89_value_member members[2];
    json89_status status;

    status = json89_value_object_new(NULL, NULL, 0, &object);
    check(status == JSON89_OK, "empty object ok");
    check(json89_value_object_length(object) == 0, "empty object len");
    check(json89_value_object_key(object, 0) == NULL, "empty object key");
    json89_value_release(object);

    status = json89_value_number_new(NULL, 3.0, &value);
    check(status == JSON89_OK, "member value");
    members[0].key = "a";
    members[0].key_len = 1;
    members[0].value = value;
    members[1].key = "b";
    members[1].key_len = 1;
    members[1].value = value;
    status = json89_value_object_new(NULL, members, 2, &object);
    check(status == JSON89_OK, "object ok");
    check(json89_value_object_length(object) == 2, "object len");
    check(json89_value_object_key_length(object, 0) == 1, "key 0 len");
    check(memcmp(json89_value_object_key(object, 0), "a", 1) == 0, "key 0");
    check(json89_value_object_value(object, 0) == value, "value 0");
    check(json89_value_object_value(object, 1) == value, "value 1");
    check(json89_value_object_find(object, "a", 1) == value, "find a");
    check(json89_value_object_find(object, "b", 1) == value, "find b");
    check(json89_value_object_find(object, "c", 1) == NULL, "find c absent");
    check(json89_value_object_find(object, "ab", 2) == NULL, "find ab absent");

    json89_value_release(value);
    check(json89_value_object_value(object, 0) ==
              json89_value_object_find(object, "a", 1),
          "shared child survives");
    json89_value_release(object);

    /* Duplicate keys rejected, including via embedded NUL. */
    status = json89_value_number_new(NULL, 9.0, &value);
    check(status == JSON89_OK, "dup member value");
    members[0].value = value;
    members[1].value = value;
    members[0].key = "x";
    members[0].key_len = 1;
    members[1].key = "x";
    members[1].key_len = 1;
    check(json89_value_object_new(NULL, members, 2, &object) == JSON89_EINVAL,
          "duplicate key rejected");
    members[0].key = "a\0b";
    members[0].key_len = 3;
    members[1].key = "a\0c";
    members[1].key_len = 3;
    status = json89_value_object_new(NULL, members, 2, &object);
    check(status == JSON89_OK, "distinct embedded-nul keys ok");
    json89_value_release(object);
    members[1].key = "a\0b";
    members[1].key_len = 3;
    check(json89_value_object_new(NULL, members, 2, &object) == JSON89_EINVAL,
          "duplicate embedded-nul key rejected");
    members[0].key = "";
    members[0].key_len = 0;
    members[1].key = "";
    members[1].key_len = 0;
    check(json89_value_object_new(NULL, members, 2, &object) == JSON89_EINVAL,
          "duplicate empty key rejected");
    json89_value_release(value);
}

/* ---- Shared subtrees ----------------------------------------------------- */

static void test_shared(void)
{
    json89_value *x;
    json89_value *items[3];
    json89_value *a;
    json89_value *b;
    json89_value_member member;
    json89_status status;

    status = json89_value_string_new(NULL, "x", 1, &x);
    check(status == JSON89_OK, "shared x");
    items[0] = x;
    items[1] = x;
    items[2] = x;
    status = json89_value_array_new(NULL, items, 3, &a);
    check(status == JSON89_OK, "shared array");
    member.key = "x";
    member.key_len = 1;
    member.value = x;
    status = json89_value_object_new(NULL, &member, 1, &b);
    check(status == JSON89_OK, "shared object");
    json89_value_release(x);
    json89_value_release(a);
    check(json89_value_object_value(b, 0) != NULL, "b.x still valid");
    check(json89_value_string_length(json89_value_object_value(b, 0)) == 1,
          "b.x still x");
    json89_value_release(b);
}

static void test_retain_release_null(void)
{
    json89_value *x;
    json89_value *y;

    json89_value_retain(NULL);
    json89_value_release(NULL);
    check(json89_value_null_new(NULL, &x) == JSON89_OK, "x for retain");
    json89_value_retain(x);
    y = x;
    json89_value_release(x);
    json89_value_release(y);
}

int main(void)
{
    test_scalars();
    test_rejections();
    test_arrays();
    test_objects();
    test_shared();
    test_retain_release_null();
    if (failures != 0)
    {
        fprintf(stderr, "test_owned: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_owned: OK\n");
    return 0;
}
