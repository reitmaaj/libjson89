/* test_status.c - CONVENTIONS.md section 14 status surface. */
#include <stdio.h>
#include <string.h>

#include "j89.h"

static int failures;

static void fail(const char *msg)
{
    fprintf(stderr, "FAIL: %s\n", msg);
    failures = failures + 1;
}

static void test_sign(void)
{
    if (J89_OK != 0)
    {
        fail("OK is zero");
    }
    if (!(J89_ENOMEM < 0))
    {
        fail("ENOMEM negative");
    }
    if (!(J89_EFORMAT < 0))
    {
        fail("EFORMAT negative");
    }
    if (!(J89_EINVAL < 0))
    {
        fail("EINVAL negative");
    }
    if (!(J89_ESTATE < 0))
    {
        fail("ESTATE negative");
    }
    if (!(J89_EINTERNAL < 0))
    {
        fail("EINTERNAL negative");
    }
}

static void test_names(void)
{
    if (strcmp(j89_status_name(J89_OK), "OK") != 0)
    {
        fail("name OK");
    }
    if (strcmp(j89_status_name(J89_EFORMAT), "EFORMAT") != 0)
    {
        fail("name EFORMAT");
    }
    if (strcmp(j89_status_name((j89_status)9999), "UNKNOWN") != 0)
    {
        fail("name unknown");
    }
    if (j89_status_message(J89_OK) == NULL)
    {
        fail("message OK");
    }
    if (j89_status_message((j89_status)9999) == NULL)
    {
        fail("message unknown");
    }
}

static void test_parse_format(void)
{
    j89_arena a;
    j89_len root;
    j89_arena_init(&a);
    if (j89_arena_status(&a) != J89_OK)
    {
        fail("clean arena status");
    }
    root = j89_parse("{", 1, &a);
    if (root != J89_BAD)
    {
        fail("parse returns BAD");
    }
    if (j89_arena_status(&a) != J89_EFORMAT)
    {
        fail("parse status EFORMAT");
    }
    j89_arena_destroy(&a);
}

static void test_builder_einval(void)
{
    j89_arena a;
    j89_len s;
    const char badutf8[2] = {(char)0xff, (char)0xfe};
    j89_arena_init(&a);
    s = j89_string_new(&a, badutf8, 2);
    if (s != J89_BAD)
    {
        fail("bad utf8 returns BAD");
    }
    if (j89_arena_status(&a) != J89_EINVAL)
    {
        fail("builder status EINVAL");
    }
    j89_arena_destroy(&a);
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
