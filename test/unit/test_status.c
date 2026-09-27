/* test_status.c - CONVENTIONS.md section 14 status surface. */
#include <stdio.h>
#include <string.h>

#include "json89.h"

static int failures;

static void fail(const char *msg)
{
    fprintf(stderr, "FAIL: %s\n", msg);
    failures = failures + 1;
}

static void test_sign(void)
{
    if (JSON89_OK != 0)
    {
        fail("OK is zero");
    }
    if (!(JSON89_ENOMEM < 0))
    {
        fail("ENOMEM negative");
    }
    if (!(JSON89_EFORMAT < 0))
    {
        fail("EFORMAT negative");
    }
    if (!(JSON89_EINVAL < 0))
    {
        fail("EINVAL negative");
    }
    if (!(JSON89_ESTATE < 0))
    {
        fail("ESTATE negative");
    }
    if (!(JSON89_EINTERNAL < 0))
    {
        fail("EINTERNAL negative");
    }
}

static void test_names(void)
{
    if (strcmp(json89_status_name(JSON89_OK), "OK") != 0)
    {
        fail("name OK");
    }
    if (strcmp(json89_status_name(JSON89_EFORMAT), "EFORMAT") != 0)
    {
        fail("name EFORMAT");
    }
    if (strcmp(json89_status_name((json89_status)9999), "UNKNOWN") != 0)
    {
        fail("name unknown");
    }
    if (json89_status_message(JSON89_OK) == NULL)
    {
        fail("message OK");
    }
    if (json89_status_message((json89_status)9999) == NULL)
    {
        fail("message unknown");
    }
}

static void test_parse_format(void)
{
    json89_arena a;
    json89_len root;
    json89_arena_init(&a);
    if (json89_arena_status(&a) != JSON89_OK)
    {
        fail("clean arena status");
    }
    root = json89_parse("{", 1, &a);
    if (root != JSON89_BAD)
    {
        fail("parse returns BAD");
    }
    if (json89_arena_status(&a) != JSON89_EFORMAT)
    {
        fail("parse status EFORMAT");
    }
    json89_arena_destroy(&a);
}

static void test_builder_einval(void)
{
    json89_arena a;
    json89_len s;
    const char badutf8[2] = {(char)0xff, (char)0xfe};
    json89_arena_init(&a);
    s = json89_string_new(&a, badutf8, 2);
    if (s != JSON89_BAD)
    {
        fail("bad utf8 returns BAD");
    }
    if (json89_arena_status(&a) != JSON89_EINVAL)
    {
        fail("builder status EINVAL");
    }
    json89_arena_destroy(&a);
}

int main(void)
{
    test_sign();
    test_names();
    test_parse_format();
    test_builder_einval();
    if (failures != 0)
    {
        fprintf(stderr, "test_status: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_status: OK\n");
    return 0;
}
