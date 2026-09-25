/* j89_status.c - structured arena status (CONVENTIONS.md section 14).
 *
 * The arena records a structured classification alongside its diagnostic
 * text. Both inspection functions are total: an unknown integer value yields
 * a defined fallback. Neither allocates; both return immutable static
 * storage.
 */

#include "j89_priv.h"

void j89_priv_set_status(j89_arena *a, j89_status status)
{
    a->status = status;
}

void j89_priv_mark_failed(j89_arena *a, j89_status status)
{
    j89_priv_set_status(a, status);
    a->failed = 1;
}

j89_status j89_arena_status(const j89_arena *a)
{
    return a->status;
}

const char *j89_status_name(j89_status status)
{
    if (status == J89_OK)
    {
        return "OK";
    }
    if (status == J89_ENOMEM)
    {
        return "ENOMEM";
    }
    if (status == J89_EFORMAT)
    {
        return "EFORMAT";
    }
    if (status == J89_EINVAL)
    {
        return "EINVAL";
    }
    if (status == J89_ESTATE)
    {
        return "ESTATE";
    }
    if (status == J89_EINTERNAL)
    {
        return "EINTERNAL";
    }
    return "UNKNOWN";
}

const char *j89_status_message(j89_status status)
{
    if (status == J89_OK)
    {
        return "success";
    }
    if (status == J89_ENOMEM)
    {
        return "allocation failed";
    }
    if (status == J89_EFORMAT)
    {
        return "input is not well-formed JSON";
    }
    if (status == J89_EINVAL)
    {
        return "invalid argument";
    }
    if (status == J89_ESTATE)
    {
        return "operation forbidden in the current state";
    }
    if (status == J89_EINTERNAL)
    {
        return "internal invariant failed";
    }
    return "unknown status";
}
