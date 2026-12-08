/* Next uses True/False for RDP booleans; legacy cores use enabled/disabled. */
#ifndef NPS64_NEXT_OPTIONS_H
#define NPS64_NEXT_OPTIONS_H
#include <string.h>
static inline const char *nps64_next_option_value(const char *key, const char *value)
{
    if (value && !strncmp(key, "mupen64plus-parallel-rdp-", 25)) {
        if (!strcmp(value, "enabled")) return "True";
        if (!strcmp(value, "disabled")) return "False";
    }
    return value;
}
#endif
