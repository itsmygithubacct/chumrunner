#include <math.h>

/*
 * glibc 2.38 gave fmodf a new symbol version. The game kit's rasterizer
 * and mixer call fmodf, so a release linked on a newer host would refuse
 * to start on the glibc baseline the release declares. The link wraps
 * fmodf (-Wl,--wrap=fmodf), and this routes every call to the original
 * x86-64 symbol, which returns the same exact remainder.
 */
float __wrap_fmodf(float x, float y);

#if defined(__GLIBC__) && defined(__x86_64__)
float chum_baseline_fmodf(float x, float y);
__asm__(".symver chum_baseline_fmodf,fmodf@GLIBC_2.2.5");

float __wrap_fmodf(float x, float y)
{
    return chum_baseline_fmodf(x, y);
}
#else
float __real_fmodf(float x, float y);

float __wrap_fmodf(float x, float y)
{
    return __real_fmodf(x, y);
}
#endif
