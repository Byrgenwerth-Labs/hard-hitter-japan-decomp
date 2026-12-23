// ai_rn.c -- algorithms for running to the ball
//
// Like all algorithms, each of these is called in two ways: while alg_no is negative it returns its score as a
// candidate, and once it is chosen, it does its work.

#include "common.h"

/*
================
ai_AlgRnIdle
================
*/
int ai_AlgRnIdle(AI *ai)
{
    int s;

    if (ai->alg_no < 0) {
        s = 0;
        return s;
    } else {
        return 0;
    }
}

/*
================
ai_AlgRnNormal

Waits a time that depends on the level, then runs to where the ball can be hit. Gives up its place (alg_no = -1) when it
is no longer this player's turn, when the shot is near, and after the first step if the ball is a high one that comes
down behind the player
================
*/
int ai_AlgRnNormal(AI *ai)
{
    static char *alg_name = "RN_NORMAL";    // nothing in the original uses it
    int s;
    float x;
    float z;
    float z2;
    float sn_k;    // calculated below, but not used in the original either
    float d;
    static int delay_tbl[5] = { 30, 25, 18, 10, 1 };
    static float near_d_tbl[5] = { 1.5f, 1.7f, 2.0f, 2.5f, 5.0f };

    if (ai->alg_no < 0) {
        s = 100;

        return s;
    } else {
        ai->move_x = ai->move_z = 0.0f;
        d = delay_tbl[ai->level];
        if (fabsf(ai->plyr->p.z) < 6.4f) {
            d *= 0.5f;
        } else if (ai->plyr->stat == 2 && ai->plyr->score->plyr_num >= 3) {
            d *= 0.5f;
        }
        if (ai_GetHitDistX(ai) < near_d_tbl[ai->level]) {
            d -= 15.0f;
        }
        if (ai->plyr->ball->time < d) {
            return 0;
        }
        if (ai->plyr->ball->bound_cnt >= 2) {
            return 0;
        }

        // where to: the point of the hit if there is one, else where the ball comes down
        ai->hit_time = ai_SetHitTime(ai);
        if (ai->hit_time > 0 && ai->plyr->hit_time_valid) {
            x = ai->plyr->hit_p.x;
        } else if (ai->plyr->ball->bound_cnt > 0) {
            x = ai->plyr->ball->drop_p.x;
        } else {
            x = ai->plyr->ball->drop2_p.x;
        }
        x *= ai->end_sgn;
        z = ai->plyr->ball->drop_p.z * ai->end_sgn;
        z2 = ai->plyr->ball->drop2_p.z * ai->end_sgn;

        d = MAX(0.1f, x * x + z * z);
        sn_k = fabsf(z / sqrtf(d));

        if (ai->p.z >= z2 - 1.5f) {
            ai->move_z = -1.0f;
        } else if (ai->plyr->stat == 2) {
            if (ai->p.z <= z + 0.5f) {
                ai->move_z = 1.0f;
            }
        } else if (ai->p.z < z) {
            if (ai->plyr->antcp_ball[ai->hit_time].p.y > 2.5f) {
                ai->move_z = 1.0f;
            }
        }
        if (ai->p.x >= x + 1.0f) {
            ai->move_x = -1.0f;
        } else if (ai->p.x <= x - 1.0f) {
            ai->move_x = 1.0f;
        }

        return 0;
    }
}
