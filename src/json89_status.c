/* json89_status.c - structured arena status (CONVENTIONS.md section 14).
 *
 * The arena records a structured classification alongside its diagnostic
 * text. Both inspection functions are total: an unknown integer value yields
 * a defined fallback. Neither allocates; both return immutable static
 * storage.
 */

#include "json89_priv.h"

void json89_priv_set_status(json89_arena *a, json89_status status)
{
    a->status = status;
}

void json89_priv_mark_failed(json89_arena *a, json89_status status)
{
    json89_priv_set_status(a, status);
    a->failed = 1;
}

json89_status json89_arena_status(const json89_arena *a)
{
    return a->status;
}

const char *json89_status_name(json89_status status)
{
    if (status == JSON89_OK)
    {
        return "OK";
    }
    if (status == JSON89_ENOMEM)
    {
        return "ENOMEM";
    }
    if (status == JSON89_EFORMAT)
    {
        return "EFORMAT";
    }
    if (status == JSON89_EINVAL)
    {
        return "EINVAL";
    }
    if (status == JSON89_ESTATE)
    {
        return "ESTATE";
    }
    if (status == JSON89_EINTERNAL)
    {
        return "EINTERNAL";
    }
    return "UNKNOWN";
}

const char *json89_status_message(json89_status status)
{
    if (status == JSON89_OK)
    {
        return "success";
    }
    if (status == JSON89_ENOMEM)
    {
        return "allocation failed";
    }
    if (status == JSON89_EFORMAT)
    {
        return "input is not well-formed JSON";
    }
    if (status == JSON89_EINVAL)
    {
        return "invalid argument";
    }
    if (status == JSON89_ESTATE)
    {
        return "operation forbidden in the current state";
    }
    if (status == JSON89_EINTERNAL)
    {
        return "internal invariant failed";
    }
    return "unknown status";
}
