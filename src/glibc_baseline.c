#include <math.h>

/* glibc 2.38 changed the default symbol version of fmodf and 2.43
 * changed sqrtf. Calls from both the game and its static libraries
 * must stay within the release's glibc 2.34 baseline. */
float __wrap_fmodf(float x, float y);
float __wrap_sqrtf(float x);

#if defined(__GLIBC__) && defined(__x86_64__)
float chum_baseline_fmodf(float x, float y);
float chum_baseline_sqrtf(float x);
__asm__(".symver chum_baseline_fmodf,fmodf@GLIBC_2.2.5");
__asm__(".symver chum_baseline_sqrtf,sqrtf@GLIBC_2.2.5");
#else
float __real_fmodf(float x, float y);
float __real_sqrtf(float x);
#define chum_baseline_fmodf __real_fmodf
#define chum_baseline_sqrtf __real_sqrtf
#endif

float __wrap_fmodf(float x, float y)
{
    return chum_baseline_fmodf(x, y);
}

float __wrap_sqrtf(float x)
{
    return chum_baseline_sqrtf(x);
}
