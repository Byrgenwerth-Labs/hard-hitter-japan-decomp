// ball.c -- the ball's flight: gravity, spin, the net, bounces and walls
//
// Lengths are in metres and times in frames, 60 a second. 0.0325 is the ball's radius, 1.067 the height of the net at
// the posts, and 9.8 gravity. v is the speed, pv and ppv those of the last two frames, pp the last position. rs is the
// spin in degrees a frame, around axis. stat: 0 in the hand, 1 a trick before the serve, 2 tossed up, 3 served,
// 4 in play, 5 dead

#include "common.h"

/*
================
BALL_InitShot

Resets the state for a new shot. v is already set
================
*/
void BALL_InitShot(BALL *ball)
{
    ball->v0 = ball->pv = ball->v;
    ball->bound_cnt = 0;
    ball->grav_k = 1.0f;
}

/*
================
ball_NetProc

Stops the ball when it has flown into the net in this frame, between pp and p, and returns 1. chk_net_ofst is added to
the height of the net. The real ball has 0; only then can a ball that touches the upper edge roll over it
================
*/
int ball_NetProc(BALL *ball, float chk_net_ofst)
{
    int j0;    // unused in the original as well: the debug info lists it
    int j1;    // unused as well
    int j2;
    float dy;
    float k;
    float cmp_y;
    MagVec p;
    MagVec v;

    cmp_y = 1.067f + 0.0325f + chk_net_ofst;
    if (ball->p.y > cmp_y && ball->pp.y > cmp_y) {
        return 0;
    }
    if (ball->let) {
        return 0;
    }
    j2 = 0;
    if (ball->p.z * ball->pp.z <= 0.0f) {
        j2 = 2;
    }
    if (!j2) {
        return 0;
    }

    RwV3dSub(&v, &ball->p, &ball->pp);
    k = fabsf(ball->pp.z / v.z);
    RwV3dScale(&v, &v, k);
    RwV3dAdd(&p, &v, &ball->pp);
    dy = p.y - (CORT_GetNetHeight(p.x) + chk_net_ofst);
    if (dy > 0.0325f) {
        return 0;
    }

    if (CORT_GetNetHeight(p.x) == 0.0f) {
        return 0;
    }

    if (j2) {
        ball->p = p;
    } else {
        ball->p = ball->pp;
    }
    ball->p.z = ball->v.z < 0.0f ? 0.0445f : -0.0445f;
    ball->v.x *= 0.6f;
    ball->v.y *= 0.6f;
    if (chk_net_ofst == 0.0f && dy > -0.05f) {
        if (dy > 0.0f) {
            dy = (dy + 0.05f) / (0.0325f + 0.05f);
            printf("jump_k = %f\n", dy);
            ball->v.z *= 0.25f;
            ball->v.y = dy * 0.04f + 0.01f;
            ball->p.z *= -1.0f;
        } else {
            ball->v.z *= -0.2f;
        }
    } else {
        ball->v.x *= 0.5f;
        if (ball->v.y > 0.0f) {
            ball->v.y *= 0.5f;
        }
        ball->v.z *= -0.1f;
    }

    ball->pp = ball->p;
    ball->pv = ball->v;
    ball->rs *= 0.01f;
    if (ball->bound_cnt == 0) {
        ball->let = 1;
    }
    ball->net = 1;

    return 1;
}

/*
================
BALL_Rotate

Turns the ball that is drawn
================
*/
void BALL_Rotate(BALL *ball)
{
    float r;
    MagMtx mtx;

    Magmtx_InitMatrix(&mtx);
    r = MAX(-100.0f, MIN(100.0f, ball->rs));
    RwMatrixRotate(&mtx, &ball->axis, r, rwCOMBINEPRECONCAT);
    Magmtx_RotateZXY(&mtx, &ball->r);
    Magmtx_GetMatrixAngle(&mtx, &ball->r);
}

/*
================
BALL_Move

Moves the ball on by one frame. Below 0, chk_net_ofst switches the net off. Without calc_bound a bounce is only counted
and its place noted, and there are no walls
================
*/
void BALL_Move(BALL *ball, float chk_net_ofst, int calc_bound)
{
    MagMtx mtx;    // unused in the original as well: the debug info lists it
    MagVec v;
    MagVec a;
    MagVec mv;
    MagVec up;
    MagVec spn_v;
    float y;
    float y2;
    float k;
    float s;
    float r;
    float d;
    float scl;
    float ret;
    float ret2;

    if (ball->time == 0) {
        ball->p0 = ball->p;
    }
    ball->pre_bound_cnt = ball->bound_cnt;
    ball->ppv = ball->pv;
    ball->pv = ball->v;
    ball->pp = ball->p;
    ball->net = 0;
    ball->wall_reflect = 0;
    if (ball->stat == 0 || ball->stat == 5) {
        SET_VECTOR(&ball->v, 0.0f, 0.0f, 0.0f);
        return;
    } else if (ball->stat == 1) {
        return;
    }

    RwV3dAdd(&v, &ball->pv, &ball->ppv);
    RwV3dScale(&v, &v, 0.5f);
    RwV3dAdd(&ball->p, &ball->p, &v);
    if (ball->stat == 2) {
        ball->v.y -= 9.8f / 60.0f / 60.0f;
        BALL_Rotate(ball);
    } else {
        if (ball->p.y > ball->top_p.y) {
            ball->top_p = ball->p;
        }
        if (chk_net_ofst >= 0.0f) {
            if (ball_NetProc(ball, chk_net_ofst)) {
                return;
            }
        }
        y = 0.0325f - 0.01f;
        if (ball->p.y < y && v.y < 0.0f) {
            if (v.y < -0.0001f) {
                y2 = ball->p.y - y;
                k = 1.0f - y2 / v.y;
                RwV3dScale(&v, &v, k);
                RwV3dAdd(&ball->p, &ball->pp, &v);
            }
            ball->p.y = y;
            if (calc_bound) {
                ball->v.y *= CORT_GetBoundYK();

                s = ball->rs * (0.0325f * 2.0f * 3.1415927f) / 360.0f;
                SET_VECTOR(&up, 0.0f, 1.0f, 0.0f);
                SET_VECTOR(&spn_v, (&ball->axis)->y * up.z - (&ball->axis)->z * up.y,
                        (&ball->axis)->z * up.x - (&ball->axis)->x * up.z,
                        (&ball->axis)->x * up.y - (&ball->axis)->y * up.x);
                Magvec_ResizeVector(&spn_v, &spn_v, s);
                RwV3dSub(&v, &spn_v, &ball->v);
                s = ball->v.x * v.x + ball->v.z * v.z;
                d = Magvec_GetSizeVectorXZ(&v);
                k = CORT_GetBoundXZK();
                r = RAD2DEG(atan2f(fabsf(ball->v.y), Magvec_GetSizeVectorXZ(&ball->v)));
                if (r > 15.0f) {
                    s = 0.0f;
                }
                if (s < 0.0f && d > CORT_GetSlipLimit()) {
                    ball->v.x *= k;
                    ball->v.z *= k;
                    ball->slip = 1;
                } else {
                    if (ball->bound_cnt == 0 && d > 0.01f) {
                        ball->v.x *= k * 0.7f;
                        ball->v.z *= k * 0.7f;
                    } else {
                        ball->v.x *= k;
                        ball->v.z *= k;
                    }
                    RwV3dScale(&v, &v, 0.15f);
                    v.y = 0.0f;
                    RwV3dAdd(&ball->v, &ball->v, &v);
                    ball->slip = 0;
                }
                SET_VECTOR(&ball->axis, up.y * (&ball->v)->z - up.z * (&ball->v)->y,
                        up.z * (&ball->v)->x - up.x * (&ball->v)->z, up.x * (&ball->v)->y - up.y * (&ball->v)->x);
                Magvec_NormalVector(&ball->axis, &ball->axis);
                ball->rs = Magvec_GetSizeVectorXZ(&ball->v) * 360.0f / (0.0325f * 2.0f * 3.1415927f);
                ball->pv = ball->v;
            }
            if (ball->bound_cnt == 0) {
                ball->drop_p = ball->p;
            } else if (ball->bound_cnt == 1) {
                ball->drop2_p = ball->p;
            }
            ball->bound_cnt++;
        }
        if (calc_bound) {
            d = CORT_GetWallZ();
            if (fabsf(ball->p.z) >= d && fabsf(ball->pp.z) < d) {
                ball->p.z = d * SIGN(ball->p.z);
                ball->v.z *= -0.35f;
                ball->pv = ball->v;
                ball->wall_reflect = 1;
                if (ball->bound_cnt == 0) {
                    ball->drop_p = ball->p;
                } else if (ball->bound_cnt == 1) {
                    ball->drop2_p = ball->p;
                }
                ball->bound_cnt++;
            }
        }

        ret = Magvec_NormalVector(&v, &ball->v);
        ret2 = Magvec_NormalVector(&a, &ball->axis);
        if (ret != 0.0f && ret2 != 0.0f) {
            k = 1.0f - fabsf(v.x * a.x + v.y * a.y + v.z * a.z);
            s = k * 0.0325f * 2.0f * 3.1415927f * ball->rs / 360.0f;
            s *= Magvec_GetSizeVector(&ball->v);
            SET_VECTOR(&mv, a.y * v.z - a.z * v.y, a.z * v.x - a.x * v.z, a.x * v.y - a.y * v.x);
            RwV3dScale(&mv, &mv, s * 0.01f);
            RwV3dAdd(&ball->v, &ball->v, &mv);
        }
        ball->rs *= 0.994f;
        scl = ball->grav_k == 1.0f ? 0.997f : 0.99f;
        RwV3dScale(&ball->v, &ball->v, scl);
        ball->v.y -= ball->grav_k * (9.8f / 60.0f / 60.0f);

        if (chk_net_ofst == 0.0f && calc_bound) {
            BALL_Rotate(ball);
        }
        ball->spd = Magvec_GetSizeVector(&ball->v);
        ball->time++;
    }
}

/*
================
BALL_MoveFast

Moves the ball on to where it first touches the ground: BALL_Move in one go, without the net and the walls. time doesn't
change
================
*/
void BALL_MoveFast(BALL *ball)
{
    MagVec v;
    MagVec a;
    MagVec mv;
    float y;
    float y2;
    float k;
    float s;
    float scl;
    float ret;
    float ret2;

    BALL_InitShot(ball);
    ball->stat = 4;
    ball->p0 = ball->p;
    ret2 = Magvec_NormalVector(&a, &ball->axis);
    scl = ball->grav_k == 1.0f ? 0.997f : 0.99f;

    while (1) {
        ball->ppv = ball->pv;
        ball->pv = ball->v;
        ball->pp = ball->p;

        RwV3dAdd(&v, &ball->pv, &ball->ppv);
        RwV3dScale(&v, &v, 0.5f);
        RwV3dAdd(&ball->p, &ball->p, &v);
        if (v.y < 0.0f && ball->p.y < 0.0325f - 0.01f) {
            break;
        }

        ret = Magvec_NormalVector(&v, &ball->v);
        if (ret != 0.0f && ret2 != 0.0f) {
            k = 1.0f - fabsf(v.x * a.x + v.y * a.y + v.z * a.z);
            s = k * 0.0325f * 2.0f * 3.1415927f * ball->rs / 360.0f;
            s *= Magvec_GetSizeVector(&ball->v);
            SET_VECTOR(&mv, a.y * v.z - a.z * v.y, a.z * v.x - a.x * v.z, a.x * v.y - a.y * v.x);
            RwV3dScale(&mv, &mv, s * 0.01f);
            RwV3dAdd(&ball->v, &ball->v, &mv);
        }
        ball->rs *= 0.994f;
        RwV3dScale(&ball->v, &ball->v, scl);
        ball->v.y -= ball->grav_k * (9.8f / 60.0f / 60.0f);
    }

    y = 0.0325f - 0.01f;
    if (v.y < -0.0001f) {
        y2 = ball->p.y - y;
        k = 1.0f - y2 / v.y;
        RwV3dScale(&v, &v, k);
        RwV3dAdd(&ball->p, &ball->pp, &v);
    }
    ball->p.y = y;
    ball->drop_p = ball->p;
    ball->bound_cnt++;
}
