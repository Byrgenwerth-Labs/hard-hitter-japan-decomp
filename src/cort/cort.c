// cort.c -- the court: its size, surface and walls, and whether a ball is out. Lengths are in metres

#include "common.h"

static float bound_yk[5] = { -0.67f, -0.6f, -0.57f, -0.64f, -0.67f };
static float bound_xzk[5] = { 0.82f, 0.77f, 0.86f, 0.9f, 0.82f };
static float slip_limit[5] = { 0.4f, 0.5f, 0.3f, 0.2f, 0.4f };
static float z_tbl[5] = { 20.0f, 21.0f, 19.8f, 21.0f, 20.0f };
static float x_tbl[5] = { 10.0f, 11.0f, 9.8f, 11.0f, 10.0f };
static int cort_type;
static int cort_mode;
static float cort_width;
static float cort_length;

/*
================
CORT_Init
================
*/
void CORT_Init(int type, int is_singles)
{
    cort_type = type;
    cort_mode = is_singles == 0;
    cort_width = is_singles ? 8.23f : 8.23f + 1.37f * 2.0f;
    cort_length = 23.77f;
}

/*
================
CORT_GetType
================
*/
int CORT_GetType(void)
{
    return cort_type;
}

/*
================
CORT_GetCourtWidth
================
*/
float CORT_GetCourtWidth(void)
{
    return cort_width;
}

/*
================
CORT_GetCourtLength
================
*/
float CORT_GetCourtLength(void)
{
    return cort_length;
}

/*
================
CORT_GetNetHeight

The height of the net at x: 0.91 in the middle, 1.067 at the posts, and 0 beyond them
================
*/
float CORT_GetNetHeight(float x)
{
    float y;
    float w;

    x = fabsf(x);
    w = cort_width * 0.5f + 0.91f;
    if (w + 0.05f < x) {
        return 0.0f;
    } else if (x > w) {
        return 1.067f;
    }

    y = 0.91f + x / w * 0.157f;
    return y;
}

/*
================
CORT_GetWallZ
================
*/
float CORT_GetWallZ(void)
{
    return z_tbl[cort_type];
}

/*
================
CORT_GetWallX
================
*/
float CORT_GetWallX(void)
{
    return x_tbl[cort_type];
}

/*
================
CORT_GetBoundYK
================
*/
float CORT_GetBoundYK(void)
{
    return bound_yk[cort_type];
}

/*
================
CORT_GetBoundXZK
================
*/
float CORT_GetBoundXZK(void)
{
    return bound_xzk[cort_type];
}

/*
================
CORT_GetSlipLimit
================
*/
float CORT_GetSlipLimit(void)
{
    return slip_limit[cort_type];
}

/*
================
CORT_IsOut

Returns 1 for a ball beyond a side line, 2 for one beyond the net or the base line, both added, and 0 for one that is in.
z counts from the net towards the half where the ball should come down
================
*/
int CORT_IsOut(float x, float z)
{
    int res;

    res = 0;
    if (fabsf(x) > cort_width / 2.0f + 0.01f) {
        res |= 1;
    }
    if (z < 0.0f || z > cort_length / 2.0f + 0.01f) {
        res |= 2;
    }
    return res;
}

/*
================
CORT_IsGiriGiriIn

"Only just in": returns 1 for a ball that is in but within dist of a side line, 2 for the base line, both added, or 0.
BUG: the original uses x where the length is tested, here and in the call, and z nowhere
================
*/
int CORT_IsGiriGiriIn(float x, float z, float dist)
{
    int res;

    res = CORT_IsOut(x, fabsf(z));

    if (res) {
        return 0;
    }

    if (fabsf(x) > cort_width / 2.0f - 0.01f - dist) {
        res |= 1;
    }
    if (fabsf(z) > cort_length / 2.0f - 0.01f - dist) {
        res |= 2;
    }

    return res;
}

/*
================
CORT_IsFault

CORT_IsOut for a service. x counts from the centre line towards the side where the ball should come down. The box is
4.115 by 6.4, and the ball may be 5 cm beyond the centre line and 3 cm beyond the others
================
*/
int CORT_IsFault(float x, float z)
{
    int res;

    res = 0;
    if (x < -0.05f || x > 4.115f + 0.03f) {
        res |= 1;
    }
    if (z < 0.0f || z > 6.4f + 0.03f) {
        res |= 2;
    }
    return res;
}
