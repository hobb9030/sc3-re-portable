/* The backend registry. */
#include "sc3/sc3_platform.h"
#include "sc3/sc3_config.h"

#include <stdio.h>
#include <string.h>

static int streq_ci(const char *a, const char *b)
{
    while (*a && *b) {
        char ca = *a;
        char cb = *b;

        if (ca >= 'A' && ca <= 'Z')
            ca = (char)(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z')
            cb = (char)(cb - 'A' + 'a');
        if (ca != cb)
            return 0;
        a++;
        b++;
    }
    return *a == *b;
}

const sc3_platform *sc3_platform_find(const char *name)
{
    const char *want = name;

    if (want == NULL || want[0] == '\0' || streq_ci(want, "auto"))
        want = SC3_DEFAULT_BACKEND;

    if (streq_ci(want, "null"))
        return sc3_platform_null();

#if defined(SC3_BACKEND_WIN32)
    if (streq_ci(want, "win32"))
        return sc3_platform_win32();
#endif

#if defined(SC3_BACKEND_SDL3)
    if (streq_ci(want, "sdl3") || streq_ci(want, "sdl"))
        return sc3_platform_sdl3();
#endif

    return NULL;
}

const char *sc3_platform_list(void)
{
    static char list[128];

    list[0] = '\0';
    strcat(list, "null");
#if defined(SC3_BACKEND_WIN32)
    strcat(list, ", win32");
#endif
#if defined(SC3_BACKEND_SDL3)
    strcat(list, ", sdl3");
#endif
    return list;
}
