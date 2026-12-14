// Matematica propria em C puro (sem chamar a libm do sistema).
// No PS4 o app travava na primeira chamada de sinf(); estas versoes nao dependem de nada.
#pragma once

#define JPI   3.14159265f
#define J2PI  6.28318531f

static inline float jfabs(float x) { return x < 0 ? -x : x; }

// raiz quadrada: vira a instrucao sqrtss do processador (sem chamada de biblioteca)
static inline float jsqrt(float x) { return x > 0 ? __builtin_sqrtf(x) : 0.f; }

static inline long jlround(float x) { return (long)(x >= 0 ? x + 0.5f : x - 0.5f); }

static inline float jfmod(float a, float b)
{
    if (b == 0) return 0;
    long k = (long)(a / b);
    float r = a - (float)k * b;
    if (r < 0) r += b;
    return r;
}

// seno com reducao para [-pi, pi] e polinomio de 7a ordem (erro < 0,001)
static inline float jsin(float x)
{
    long k = (long)(x / J2PI);
    x -= (float)k * J2PI;
    if (x > JPI) x -= J2PI;
    else if (x < -JPI) x += J2PI;
    // reflete para [-pi/2, pi/2]
    if (x > JPI / 2) x = JPI - x;
    else if (x < -JPI / 2) x = -JPI - x;
    float x2 = x * x;
    return x * (1.f - x2 * (1.f / 6.f - x2 * (1.f / 120.f - x2 * (1.f / 5040.f))));
}

static inline float jcos(float x) { return jsin(x + JPI / 2); }
