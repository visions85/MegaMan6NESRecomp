/* macOS app bundle support.
 *
 * The engine reads and writes beside SDL_GetBasePath(): assets/, mods/ (packages + state.toml),
 * saves/, diagnostics/, the netplay name. Inside a .app that is Contents/Resources, which must
 * stay read-only (code signature, /Applications, other users). The bundle's launcher sets
 * MM6_BASE_DIR to a per-user folder in Application Support that links assets/ and
 * mods/packages/ back into the bundle and holds the writable files itself; this definition of
 * SDL_GetBasePath, linked into the executable, takes precedence over libSDL's for every caller
 * in the game and engine. Without MM6_BASE_DIR it forwards to SDL's own. */
#ifdef __APPLE__
#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>

extern void *SDL_malloc(size_t size);

char *SDL_GetBasePath(void)
{
    const char *dir = getenv("MM6_BASE_DIR");
    if (dir && *dir) {
        size_t n = strlen(dir);
        int slash = dir[n - 1] == '/';
        char *out = SDL_malloc(n + 2);
        if (!out) return NULL;
        memcpy(out, dir, n);
        if (!slash) out[n++] = '/';
        out[n] = 0;
        return out;
    }
    char *(*real)(void) = (char *(*)(void))dlsym(RTLD_NEXT, "SDL_GetBasePath");
    return real ? real() : NULL;
}
#else
typedef int mm6_macos_unused;
#endif
