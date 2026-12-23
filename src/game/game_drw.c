// game_drw.c -- loading, drawing and freeing the match: the court, the players, the ball, their lights and shadows
//
// game_DrwInit loads what game->drw_init_stat asks for, game_DrwExec draws every picture of the game, menus included, and
// game_DrwInGame the match. chara_lod says for each player which model is drawn: 0 the simple one, 1 the better one, which has
// its hair and the light of the face apart.
//
// Locals marked "unused" are unused in the original as well: the debug info lists them and the stack frame has room for them.

// RULE-EXCEPTION: R25, the original called game_AnimGetRotation without a prototype (see game_DrwBoy): it takes the float in $f0 for an int in $v0.
// functions.h has a prototype, so the function gets another name while the headers are read
#define game_AnimGetRotation game_AnimGetRotation_with_prototype
#include "common.h"
#undef game_AnimGetRotation

static void game_DrwBall(Game *game, MagVec *ball_p, MagVec *ball_r, int alpha, float k);
static void game_DrwBallShadow(Game *game, MagVec *p);

float lgt_k1 = 0.3f;
float lgt_k2 = 0.9f;
static int shadow_alpha_tbl[5] = { 100, 160, 160, 70, 70 };
static char *wink_tbl[10][4] = {
    { "b_eye", "b_eye3", "b_eye4", "b_eye5" },
    { "a_eye1", "a_eye3", "a_eye4", "a_eye5" },
    { "c_eye4", "c_eye6", "c_eye7", "c_eye8" },
    { "s_eye", "s_eye2", "s_eye3", "s_eye4" },
    { "m_eye1", "m_eye3", "m_eye4", "m_eye5" },
    { "l_eye1", "l_eye3", "l_eye4", "l_eye5" },
    { "n_eye", "n_eye2", "n_eye3", "n_eye4" },
    { "d_eye", "d_eye3", "d_eye4", "d_eye5" },
    { "h_eye", "h_eye3", "h_eye4", "h_eye5" },
    { "r_eye1", "r_eye3", "r_eye4", "r_eye5" }
};
static int judge_num[5] = { 4, 6, 4, 6, 4 };
static MagVec boy3_pos[2][5] = {
    {
        { 7.6386f, 1.0101f, -19.0425f },
        { -7.6107f, 1.0101f, -20.2461f },
        { 7.6407f, 1.0156f, -18.6709f },
        { 7.039f, 1.0052f, -19.2033f },
        { 7.6386f, 1.0101f, -19.0425f }
    },
    {
        { 7.6386f, 1.0101f, -19.0425f },
        { -7.6107f, 1.0101f, -20.2461f },
        { 7.6407f, 1.0156f, -19.0307f },
        { 7.039f, 1.0052f, -19.2033f },
        { 7.6386f, 1.0101f, -19.0425f }
    }
};
static MagVec boy_pos[2][5][2] = {
    {
        {
            { -7.4166f, 0.4794f, 1.2617f },
            { 7.3426f, 0.4797f, -1.2847f }
        },
        {
            { -6.9751f, 0.4879f, 1.2733f },
            { -6.9751f, 0.4879f, -1.3425f }
        },
        {
            { -6.9125f, 0.4857f, 1.2658f },
            { 6.8901f, 0.4851f, -1.3262f }
        },
        {
            { -7.1859f, 0.4701f, 1.2891f },
            { 7.131f, 0.4701f, -1.2817f }
        },
        {
            { -7.4229f, 0.4697f, 1.2452f },
            { 7.3694f, 0.4697f, -1.2966f }
        }
    },
    {
        {
            { -6.4037f, 0.4794f, 1.2617f },
            { 6.3884f, 0.4797f, -1.2847f }
        },
        {
            { -5.4451f, 0.4879f, 1.2733f },
            { -5.4451f, 0.4879f, -1.3425f }
        },
        {
            { -6.2138f, 0.4843f, 1.6145f },
            { 6.5137f, 0.4843f, -0.9845f }
        },
        {
            { -5.6973f, 0.4701f, 1.2891f },
            { 5.558f, 0.4701f, -1.2817f }
        },
        {
            { -6.4024f, 0.4697f, 1.2452f },
            { 6.3883f, 0.4697f, -1.2966f }
        }
    }
};
static MagVec head_pos_judge[2][5][8] = {
    {
        {
            { -8.20088f, 2.33047f, 0.00674f },
            { 7.20971f, 1.20686f, 0.00335f },
            { 9.58764f, 1.20034f, -12.47185f },
            { 9.58993f, 1.17034f, 12.48152f },
            { -6.912f, 0.7816f, 1.3066f },
            { 6.8385f, 0.7838f, -1.3285f }
        },
        {
            { 8.16993f, 2.32768f, -0.01035f },
            { -7.12286f, 1.23697f, 0.0084f },
            { -10.34251f, 1.20034f, -11.90284f },
            { -10.3425f, 1.20035f, -6.20534f },
            { -10.3425f, 1.20035f, 6.23125f },
            { -10.34252f, 1.20034f, 11.90523f },
            { -6.4706f, 0.793f, 1.3174f },
            { -6.4706f, 0.793f, -1.298f }
        },
        {
            { -8.14346f, 2.33047f, -0.00946f },
            { 7.15605f, 1.18975f, -0.00946f },
            { 9.66119f, 1.20034f, -11.90457f },
            { 9.66119f, 1.20034f, 11.9044f },
            { -6.4082f, 0.7895f, 1.3094f },
            { 6.3888f, 0.7882f, -1.3691f }
        },
        {
            { -8.1263f, 2.33047f, 0.00168f },
            { 7.27586f, 1.20686f, 0.00051f },
            { 9.76211f, 1.20034f, -11.90523f },
            { 9.763f, 1.20011f, -6.24923f },
            { 9.763f, 1.20011f, 6.19941f },
            { 9.7644f, 1.20034f, 11.90284f },
            { -6.681f, 0.7737f, 1.3345f },
            { 6.6269f, 0.7737f, -1.3255f }
        },
        {
            { -8.2f, 2.33047f, 0.00044f },
            { 7.20885f, 1.20686f, 0.00431f },
            { 9.58764f, 1.20034f, -12.47185f },
            { 9.58993f, 1.17034f, 12.48152f },
            { -6.9182f, 0.7738f, 1.2896f },
            { 6.8648f, 0.7738f, -1.341f }
        }
    },
    {
        {
            { -6.25541f, 2.33047f, -0.01035f },
            { 5.70784f, 1.20686f, 0.0077f },
            { 9.58764f, 1.20034f, -12.47185f },
            { 9.58993f, 1.17034f, 12.48152f },
            { -5.8988f, 0.7816f, 1.3066f },
            { 5.8842f, 0.7838f, -1.3285f }
        },
        {
            { 6.73841f, 2.34332f, -0.01035f },
            { -5.61239f, 1.23697f, 0.0084f },
            { -10.34251f, 1.20034f, -11.90284f },
            { -10.3425f, 1.20035f, -6.20534f },
            { -10.3425f, 1.20035f, 6.23125f },
            { -10.34235f, 1.20035f, 11.90523f },
            { -4.9406f, 0.793f, 1.3174f },
            { -4.9406f, 0.793f, -1.298f }
        },
        {
            { -7.23555f, 2.33047f, -0.01035f },
            { 5.76662f, 1.18975f, -0.01035f },
            { 9.68042f, 1.20034f, -11.90242f },
            { 9.68042f, 1.20034f, 11.89855f },
            { -5.7088f, 0.7895f, 1.6596f },
            { 6.0113f, 0.7882f, -1.0292f }
        },
        {
            { -6.64395f, 2.33047f, -0.00168f },
            { 5.71524f, 1.20686f, 0.00051f },
            { 9.76211f, 1.20034f, -11.90523f },
            { 9.763f, 1.20011f, -6.24923f },
            { 9.763f, 1.20011f, 6.19941f },
            { 9.7644f, 1.20034f, 11.90284f },
            { -5.1921f, 0.7737f, 1.3345f },
            { 5.0526f, 0.7737f, -1.3255f }
        },
        {
            { -6.25541f, 2.33047f, -0.01035f },
            { 5.70784f, 1.20686f, 0.0077f },
            { 9.58764f, 1.20034f, -12.47185f },
            { 9.58993f, 1.17034f, 12.48152f },
            { -5.8975f, 0.7738f, 1.2896f },
            { 5.8838f, 0.7738f, -1.341f }
        }
    }
};
int man_test = 0;    // not used
int drw_clump;

/*
================
game_DispConcStat

Shows on the debug screen which occasions of the concentration apply to player 0. Not used
================
*/
void game_DispConcStat(Game *game)
{
    int plyr_no;
    int stat;
    int i;
    float y;
    static char str[28][64] = {
        "FIRST_PHASE",
        "MIDDLE_PHASE",
        "LAST_PHASE",
        "OWN_MATCH_POINT",
        "OPP_MATCH_POINT",
        "OWN_SET_POINT",
        "OPP_SET_POINT",
        "SERVICE_FIRST_POINT",
        "RECEIVE_FIRST_POINT",
        "TIE_BREAK",
        "30_15",
        "15_30",
        "40_0",
        "0_40",
        "OWN_GAME_POINT",
        "OPP_GAME_POINT",
        "OWN_LEAD",
        "OPP_LEAD",
        "EVEN",
        "OWN_STAYBACK",
        "OPP_STAYBACK",
        "OWN_NET",
        "OPP_NET",
        "1ST_SERVICE",
        "2ND_SERVICE",
        "1ST_RETURN",
        "2ND_RETURN",
        "LONG_RALLY"
    };

    for (plyr_no = 0; plyr_no < 1; plyr_no++) {
        y = 300.0f;
        for (i = 0; i < 12; i++) {
            if (game->phase != 26 && plyr_no == 0) {
                stat = game->plyr_conc_stat_rec[i];
            } else {
                stat = game->plyr_conc_stat[plyr_no][i];
            }
            if (stat < 0) {
                continue;
            }
            DBG_FontPrint(NULL, 500, (int) y, str[stat]);
            y += 16.0f;
        }
    }
}

/*
================
game_DrwTermOnGameTex
================
*/
void game_DrwTermOnGameTex(Game *game)
{
    int n;

    n = Spr_DeleteMergeSprite(game->advice_tex->raster, NULL);
    printf("advice spr deleted(%d)\n", n);
    RwRasterDestroy(game->advice_tex->raster);
    RwTextureDestroy(game->advice_tex);
    game->advice_tex = NULL;

    n = Spr_DeleteMergeSprite(game->on_game_tex->raster, NULL);
    printf("on game spr deleted(%d)\n", n);
    RwRasterDestroy(game->on_game_tex->raster);
    RwTextureDestroy(game->on_game_tex);
    game->on_game_tex = NULL;
}

/*
================
game_DrwProcVcnt

Shows on the debug screen how many frames timer 0 took, as a row of digits: from "1" to "-54321". Not used
================
*/
void game_DrwProcVcnt(void)
{
    static char str[7];
    int i;
    int v;
    float time;

    time = Timer_Get(0) / 256.0f;
    strcpy(str, "-54321");
    v = (int) (-0.5f + (time - 3.0f) * 60.0f / 1000.0f);
    if (v < 0) {
        v = 0;
    } else if (v >= 6) {
        v = 5;
    }
    for (i = 0; i < 5 - v; i++) {
        str[i] = ' ';
    }
    DBG_FontPrint(NULL, 580, 12, str);
}

/*
================
game_LenzFlare

The flare of the sun, a long model along the line of sight when the camera looks towards it. None indoors and at night
================
*/
void game_LenzFlare(Game *game)
{
    RwFrame *frame;
    MagMtx *mtx_p;
    MagMtx mtx;
    MagVec v;
    MagVec v2;
    MagVec r;
    static MagVec sun_p = { 0.0f, 0.0f, 45.0f };
    MagVec sun_v;
    MagVec far_p;
    MagVec near_p;
    float k;
    int alpha;

    if (game->court_type == 3 || game->court_type == 4) {
        return;
    }
    if (game->cur_calg->alg_no == 8) {
        SET_VECTOR(&sun_v, 1.0f, -1.0f, 0.2f);
    } else {
        SET_VECTOR(&sun_v, -0.5f, -1.0f, 0.5f);
    }
    SET_VECTOR(&far_p, 0.0f, 0.0f, 90.0f);
    SET_VECTOR(&near_p, 0.0f, 0.0f, 0.1f);
    LGT_DisableAll();

    Magmtx_InitMatrix(&mtx);
    Magmtx_RotateZ(&mtx, -game->cur_cam->r.z);
    Magmtx_RotateX(&mtx, -game->cur_cam->r.x);
    Magmtx_RotateY(&mtx, -game->cur_cam->r.y);
    Magmtx_Transform(&mtx, &v, &sun_v);
    Magvec_NormalVector(&v, &v);
    k = -0.6f;
    if (v.z > k) {
        return;
    }

    k = (v.z - k) / (-1.0f - k);
    alpha = (int) (k * k * 255.0f);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *) rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *) rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *) FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *) FALSE);

    k = (near_p.z - sun_p.z) / v.z;
    RwV3dScale(&v2, &v, k);
    RwV3dAdd(&near_p, &sun_p, &v2);
    k = (far_p.z - sun_p.z) / v.z;
    RwV3dScale(&v2, &v, k);
    RwV3dAdd(&far_p, &sun_p, &v2);

    Magmtx_InitMatrix(&mtx);
    Magmtx_Translate(&mtx, &game->cur_cam->p);
    Magmtx_RotateZXY(&mtx, &game->cur_cam->r);
    Magmtx_Transform(&mtx, &near_p, &near_p);
    Magmtx_Transform(&mtx, &far_p, &far_p);

    frame = RpClumpGetFrame(game->lenz_clump);
    mtx_p = RwFrameGetMatrix(frame);
    if (mtx_p) {
        UTL_ChangeAlpha(game->lenz_clump, alpha);
        Magmtx_InitMatrix(mtx_p);
        Rwutl_WorldTranslate(mtx_p);
        Magmtx_Translate(mtx_p, &far_p);
        RwV3dSub(&v2, &near_p, &far_p);

        Magmtx_InitMatrix(&mtx);
        Magmtx_TurnVMatrix(&mtx, &v2);
        Magmtx_GetMatrixAngle(&mtx, &r);
        Magmtx_RotateY(mtx_p, r.y);
        Magmtx_RotateX(mtx_p, r.x);

        Magmtx_RotateY(mtx_p, 180.0f);
        k = 4.5f / game->cur_cam->fx;
        SET_VECTOR(&v, k, k, Magvec_GetSizeVector(&v2) / 40.0f);
        Magmtx_ScaleV(mtx_p, &v);
        RwMatrixUpdate(mtx_p);
        RwFrameUpdateObjects(frame);
        RpClumpRender(game->lenz_clump);
    }
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *) rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *) TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *) TRUE);
}

/*
================
game_DemoFadeOut

Darkens the last half second of the demo
================
*/
void game_DemoFadeOut(Game *game)
{
    if (!game->demo_flag) {
        return;
    }
    if (game->demo_timer < 30) {
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *) FALSE);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *) rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *) rwBLENDINVSRCALPHA);
        Spr_DrawBoxFill(0.0f, 0.0f, 0.0f, 640.0f, 448.0f, 0, 0, 0, (30 - game->demo_timer) * 255 / 30);
    }
}

/*
================
game_DrwAto

The marks of the ball on the ground (ato), which fade away
================
*/
void game_DrwAto(Game *game)
{
    int ct;
    int i;
    int j;
    MagVec p;
    MagVec r;
    GameAto *ato;

    ct = game->court_type;
    if (ct == 2 || ct == 3) {
        return;
    }
    SET_VECTOR(&p, 0.0f, 0.0f, 0.0f);
    SET_VECTOR(&r, 0.0f, 0.0f, 0.0f);
    ato = game->ato;
    for (i = 0; i < 64; i++) {
        j = ato->type;
        if (j < 0) {
            break;
        }
        p.x = ato->x;
        p.z = ato->z;
        r.y = ato->r;
        UTL_DrwClump(game->ato_clump[ct][j], &p, &r);
        ato++;
    }
}

/*
================
game_DrwSmkTsk

A cloud at the feet of a player. work[0] is its kind, 0 a step, 1 sand, 2 grass; work[1] and [2] are x and z, work[3] is the
side to which the player turns
================
*/
void game_DrwSmkTsk(Tsk *tsk)
{
    Game *game;
    MagVec p;
    MagVec r;
    int i;    // unused
    int j;
    int type;
    int td;
    float dx;

    if (tsk->stat == -1 || tsk->stat == -2) {
        TSK_DelSelf(tsk);
    } else {
        game = tsk->ptr;
        type = (int) tsk->work[0];
        SET_VECTOR(&p, tsk->work[1], 0.0f, tsk->work[2]);
        SET_VECTOR(&r, 0.0f, 0.0f, 0.0f);
        dx = type == 0 ? 0.5f : 1.5f;
        if (tsk->work[3] * p.z > 0.0f) {
            p.x += dx;
            r.y = 180.0f;
        } else {
            p.x -= dx;
        }

        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *) FALSE);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *) FALSE);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *) rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *) rwBLENDINVSRCALPHA);
        switch (type) {
        case 0:
            td = 4;
            if (tsk->timer >= td * 9) {
                tsk->stat = -2;
            } else {
                j = tsk->timer / td;
                UTL_ChangeAlpha(game->sml_smk_clump[j], 160);
                UTL_DrwClump(game->sml_smk_clump[j], &p, NULL);
            }
            break;
        case 1:
            td = 4;
            if (tsk->timer >= td * 9) {
                tsk->stat = -2;
            } else {
                j = tsk->timer / td;
                UTL_DrwClumpK(game->cly_smk_clump[j], &p, &r, 2.0f);
            }
            break;
        case 2:
            td = 3;
            if (tsk->timer >= td * 8) {
                tsk->stat = -2;
            } else {
                j = tsk->timer / td;
                UTL_ChangeAlpha(game->lwn_smk_clump[j], 200);
                UTL_DrwClumpK(game->lwn_smk_clump[j], &p, &r, 6.0f);
            }
            break;
        }
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *) TRUE);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *) TRUE);
    }
}

/*
================
game_GenSmk

Starts the clouds of the players who brace their feet or, on sand, kick the ground
================
*/
void game_GenSmk(Game *game)
{
    Tsk *tsk;
    int i;
    int j;

    if (!game->is_singles) {
        return;
    }
    if (game->court_type != 1 && game->court_type != 2) {
        return;
    }
    for (i = 0; i < game->plyr_num; i++) {
        j = -1;
        if (game_AnmIsFunbari(game, i)) {
            j = game->court_type == 1 ? 1 : 2;
        } else if (game->court_type == 1 && game_AnmIsKick(game, i) && !TSK_FuncSearch(game_DrwSmkTsk, 5)) {
            j = 0;
        }
        if (j >= 0) {
            tsk = TSK_Set(6, game_DrwSmkTsk);
            if (tsk) {
                tsk->ptr = game;
                tsk->work[0] = j;
                tsk->work[1] = game->plyr[i].p.x;
                tsk->work[2] = game->plyr[i].p.z;
                tsk->work[3] = game->plyr[i].fore_sgn * HAND_SIGN(&game->plyr[i]);
            }
        }
    }
}

/*
================
game_ChangeMaterialColor

For RpClumpForAllAtomics
================
*/
RpAtomic *game_ChangeMaterialColor(RpAtomic *atomic, void *data)
{
    UTL_AtomicColorChange(atomic, data);

    return atomic;
}

/*
================
game_MaterialWhite

For RpClumpForAllAtomics
================
*/
RpAtomic *game_MaterialWhite(RpAtomic *atomic, void *data)
{
    MagCol col = { 255, 255, 255, 255 };

    UTL_AtomicColorChange(atomic, &col);

    return atomic;
}

/*
================
game_PreLitWhite

For RpClumpForAllAtomics. Not used
================
*/
RpAtomic *game_PreLitWhite(RpAtomic *atomic, void *data)
{
    MagCol col = { 255, 255, 255, 255 };

    UTL_SetPreLightColor(atomic, &col, NULL);

    return atomic;
}

/*
================
game_PreLitBlack

For RpClumpForAllAtomics. Not used
================
*/
RpAtomic *game_PreLitBlack(RpAtomic *atomic, void *data)
{
    MagCol col = { 0 };

    UTL_SetPreLightColor(atomic, &col, NULL);

    return atomic;
}

/*
================
game_CourtLightTest

Shows the directions of the court's lights as arrows; start on the second debug pad prints them. Not used
================
*/
void game_CourtLightTest(Game *game)
{
    MagVec p;
    MagVec r;    // unused
    RwMatrix mtx;
    MagCol col;
    int i;

    LGT_DisableAll();
    LGT_Enable(game->chara_lgt[1]);
    LGT_Enable(game->chara_lgt[2]);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *) TRUE);
    for (i = 1; i < 5; i++) {
        Magmtx_InitMatrix(&mtx);
        Magmtx_TurnVMatrix(&mtx, &game->court_lgt[i]->v);
        SET_VECTOR(&p, 0.0f, 0.0f, 2.0f);
        Magmtx_Transform(&mtx, &p, &p);
        p.y += 2.2f;
        col = game->court_lgt[i]->col;
        if (i == game->dbg_csr1) {
            col.alpha = 255;
        } else {
            col.alpha = 96;
        }
        UTL_ChangeColor(game->tri_clump, &col);
        UTL_DrwClumpDirectional(game->tri_clump, &p, &game->court_lgt[i]->v, 0.5f);
    }
}

/*
================
game_LoadBoy

Loads the three ball boys, who are dressed for the court
================
*/
void game_LoadBoy(Game *game)
{
    int i;
    int j;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int k;    // unused as well
    int idx;    // unused as well
    int cn;    // unused as well
    int skip;    // unused as well
    int wear;    // unused as well
    TexConvTbl *tc_tbl;    // unused as well
    char root[128];
    char fn[128];
    char mrg_fn[128];    // unused as well
    char str[64];    // unused as well
    char **tex_tbl;    // unused as well
    char *tex_name;    // unused as well
    char *tbl;    // unused as well
    char *p;    // unused as well
    int sex;    // unused as well
    void *tmp_p;    // unused as well
    RpAtomic *atomic;    // unused as well
    static char *path1[5] = { "hard_h", "clay_h", "lawn_h", "indoor_h", "hard2_h" };

    strcpy(root, "cdrom0:/court/");

    for (i = 0; i < 3; i++) {
        strcpy(fn, root);

        strcat(fn, path1[game->court_type]);
        sprintf(fn, "%s/ballboy%d.dff", fn, i + 1);
        game->boy_skin[i] = RhSkinAnimSkinLoad(fn);
        RhSkinAnimFrameInitialize(game->boy_skin[i], game->boy_bone_frame_ary[i]);
    }
}

/*
================
game_LoadCourt

Loads the court: textures, models, ball boys and judges, lights, the ball's marks, the clouds at the feet
================
*/
void game_LoadCourt(Game *game)
{
    RwFrame *frame;    // unused
    RwMatrix *mtx;    // unused
    RpGeometry *geo;    // unused
    RpMaterialList *ml;    // unused
    RpMeshHeader *mesh;    // unused
    RwTexture *tex;
    GameCourtTex *court_tex;
    GameCourtDff *court_dff;
    MagVec v;
    void *mrg_p;
    float k;
    int i;
    int j;
    int n;
    int flag;    // unused as well
    static char str[128];
    static char root[128];
    static char mrg_fn[128];
    static char fn[64];
    static char path[64];
    static char *path1[5] = { "hard", "clay", "lawn", "indoor", "hard2" };
    static char *path2[] = { "_s", "_d" };

    strcpy(root, "cdrom0:/court/");

    strcpy(path, path1[game->court_type]);
    i = game->is_singles == 0;
    strcat(path, path2[i]);

    strcpy(str, root);
    strcat(str, path);
    strcat(str, "/");

    strcpy(mrg_fn, str);
    strcat(mrg_fn, "tex.mrg");

    mrg_p = MEM_AllocWithType(-3, 0x100000);

    do {
        i = Cdrom_LoadFile(mrg_fn, mrg_p, 0);
    } while (i <= 0);
    if (game->make_pow_tbl_sw) {
        game_MakePowDistTbl(game, game->plyr);
        if (game->round_no == 0) {
            game_SetGrowthInfo(game, 0);
        }
        game->make_pow_tbl_sw = 0;
    }
    while (!Cdrom_IsLoadFileEnd()) {
    }

    Cdrom_SetMrgFileAdr(mrg_p);

    n = Cdrom_GetMrgFileNum();
    court_tex = game_GetCourtTexTbl(game);

    for (i = 0;; i++) {
        if (!court_tex[i].name) {
            break;
        }
        strcpy(fn, court_tex[i].name);
        k = court_tex[i].mip_k;
        if (k >= 0.0f) {
            tex = UTL_PreLoadTim2Tex(str, fn, 0, 0.0f, 1);
        } else {
            tex = UTL_PreLoadTim2Tex(str, fn, 1, k, 1);
        }
        if (tex) {
            RwTextureSetFilterMode(tex, court_tex[i].filter);
        }
    }

    Cdrom_ReleaseMrgFile2();
    MEM_Free(mrg_p);

    game_LoadBoy(game);

    strcpy(str, root);
    strcat(str, path);
    strcat(str, "/");
    strcpy(mrg_fn, str);
    strcat(mrg_fn, "dff.mrg");
    Cdrom_ReadMrgFile(mrg_fn, 0x200000);

    for (i = 0; i < 40; i++) {
        game->court_clump[i] = NULL;
    }
    court_dff = game_GetCourtDffTbl(game);
    for (i = 0; i < 40; i++) {
        if (!court_dff[i].name) {
            break;
        }
        sprintf(str, "%s%s/%s.dff", root, path, court_dff[i].name);
        game->court_clump[i] = UTL_ReadClump(str);
    }

    Cdrom_ReleaseMrgFile();

    for (i = 0; i < 2; i++) {
        for (j = 0; j < 6; j++) {
            if (game->head_clump[i][j]) {
                game->head_clump[i][j] = NULL;
            }
        }
    }
    for (i = 0; i < judge_num[game->court_type]; i++) {
        sprintf(str, "%s%s_h/%s%d.dff", root, path1[game->court_type], "sin_", i);
        game->head_clump[0][i] = UTL_ReadClump(str);
    }
    for (i = 0; i < 2; i++) {
        sprintf(str, "%s%s_h/%s%d.dff", root, path1[game->court_type], "boy_", i);
        game->head_clump[1][i] = UTL_ReadClump(str);
    }

    game->court_lgt[0] = LGT_CreateAmbient(Rwutl_GetWorld());
    LGT_SetColor(game->court_lgt[0], 0.0f, 0.0f, 0.0f);
    for (i = 1; i < 5; i++) {
        game->court_lgt[i] = LGT_CreateDirectional(Rwutl_GetWorld());
        LGT_SetColor(game->court_lgt[i], 0.5f, 0.5f, 0.5f);
        SET_VECTOR(&v, 0.0f, 0.0f, 1.0f);
        Magvec_RotateY(&v, &v, i * 60.0f);
        game->court_lgt[i]->v = v;
        LGT_SetDir(game->court_lgt[i], v.x, v.y, v.z);
    }
}

/*
================
game_DrwHead

Draws the heads of the judges, and of ball boys 0 and 1 unless they are moving. During a rally they look at where the ball
was 9 frames ago, up to 80 degrees to each side; after the point straight ahead.

When player 0 is less than 1 m tall, the heads grow with the rally, up to five times as large
================
*/
void game_DrwHead(Game *game)
{
    RpClump *clump;
    RwFrame *frame;
    MagMtx *mtx;
    MagVec v;
    MagVec pos;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    float s;    // unused as well
    float ang;
    float scale;
    int i;
    int j;
    int k;
    int start;
    int end;
    int k2;
    static int no = 0;    // these three are not used
    static MagVec tmp;
    static MagVec delta;

    if (game->plyr[0].save.height < 1.0f) {
        if (game->shot_cnt >= 80) {
            scale = 5.0f;
        } else if (game->shot_cnt >= 2) {
            scale = game->shot_cnt % 80 / 20.0f + 1.0f;
        } else {
            scale = 1.0f;
        }
    } else {
        scale = 1.0f;
    }

    if (game->is_boy_move || game->is_boy2_move) {
        k2 = 1;
    } else {
        k2 = 2;
    }

    for (k = 0; k < k2; k++) {
        switch (k) {
        case 0:
            start = 0;
            end = judge_num[game->court_type];
            break;
        case 1:
            start = judge_num[game->court_type];
            end = judge_num[game->court_type] + 2;
            break;
        }
        for (i = start; i < end; i++) {
            clump = game->head_clump[k][i - start];
            frame = RpClumpGetFrame(clump);

            if (game->game_mode == 0) {
                if (game->panm[1].index == 166 && game->panm[1].cur >= 40) {
                    no = game->trng_tgt_no;
                    RwV3dSub(&v, &game->trng_ball[no].p, &head_pos_judge[game->is_singles][game->court_type][i]);
                } else if (game->trng_tgt_no == 0) {
                    RwV3dSub(&v, &game->ball.p, &head_pos_judge[game->is_singles][game->court_type][i]);
                } else {
                    RwV3dSub(&v, &game->trng_ball[no].p, &head_pos_judge[game->is_singles][game->court_type][i]);
                }
                if (game->trng_ball[no].bound_cnt >= 2) {
                    SET_VECTOR(&pos, 0.5f, 0.5f, -10.0f);
                    if (game->trng_ball[no].bound_cnt != game->trng_ball[no].pre_bound_cnt
                            && game->trng_ball[no].bound_cnt == 2) {
                        tmp = game->trng_ball[no].p;
                        delta.x = pos.x - tmp.x;
                        delta.y = pos.y - tmp.y;
                        delta.z = pos.z - tmp.z;
                        delta.x *= 0.01;
                        delta.y *= 0.01;
                        delta.z *= 0.01;
                    } else {
                        if (tmp.z > -10.0f) {
                            tmp.x += delta.x;
                            tmp.y += delta.y;
                            tmp.z += delta.z;
                        }
                    }
                    RwV3dSub(&v, &tmp, &head_pos_judge[game->is_singles][game->court_type][i]);
                }

                ang = UTL_Adj180(RAD2DEG(atan2f(v.x, v.z)));
            } else {
                if (game->phase != 28) {
                    if (game->ball.stat == 4) {
                        j = 9;
                        j = MAX(0, MIN(game->antcp_time, game->ball.time - j));
                        RwV3dSub(&v, &game->antcp_ball[j].p, &head_pos_judge[game->is_singles][game->court_type][i]);
                    } else {
                        RwV3dSub(&v, &game->ball.p, &head_pos_judge[game->is_singles][game->court_type][i]);
                    }
                    ang = UTL_Adj180(RAD2DEG(atan2f(v.x, v.z)));
                } else {
                    if (head_pos_judge[game->is_singles][game->court_type][i].x > 0.0f) {
                        ang = 270.0f;
                    } else {
                        ang = 90.0f;
                    }
                }
            }

            if (head_pos_judge[game->is_singles][game->court_type][i].x > 0.0f) {
                ang = MIN(80.0f, MAX(-80.0f, UTL_Adj180(ang + 90.0f))) + 270.0f;
            } else {
                ang = MIN(80.0f, MAX(-80.0f, UTL_Adj180(ang + 270.0f))) + 90.0f;
            }
            if (frame) {
                mtx = RwFrameGetMatrix(frame);
                if (mtx) {
                    Magmtx_InitMatrix(mtx);
                    UTL_WorldTranslate(mtx);
                    Magmtx_Translate(mtx, &head_pos_judge[game->is_singles][game->court_type][i]);
                    Magmtx_RotateY(mtx, ang);

                    Magmtx_Scale(mtx, scale);
                }
                RwMatrixUpdate(mtx);
                RwFrameUpdateObjects(frame);
                RpClumpRender(clump);
            }
        }
    }
}

/*
================
game_DrwCourt

Draws the court piece by piece. When a point is over, five textures take turns as "cou_05" (guess: the spectators). The
pieces on the near side (temae) are left out in play, and later as long as the camera looks from there. The marks of the ball
come after "cousha" (guess: the shadows of the court). A net that shakes is drawn as the model after it, and so are the
lights of the hard court at night in every second frame
================
*/
void game_DrwCourt(Game *game)
{
    MagVec p;    // unused
    MagVec r;
    MagVec v;    // unused
    MagMtx mtx;    // unused
    MagCol col;    // unused
    int i;
    int j;
    int sa;
    int da;
    int zt;
    int zw;
    float ry;
    static float mip_k = -8.5f;    // not used
    static float sky_ry = 0.0f;
    static int court_anim_idx = 0;
    RwTexture *tex;
    RwRaster *dst;
    RwRaster *src;
    void *dp;
    void *sp;
    GameCourtDff *court_dff;
    static char str[8] = "cou_051";
    static char anm_tbl[] = { 0, 1, 2, 3, 4, 3, 2, 1 };

    // the crowd moves after a point, and in the replay of one
    if ((game->phase == 28 && !game->anm_stop[game->rply_plyr_no]) || (game->phase == 26 && game->ball.bound_cnt >= 2)) {
        if (!(game->timer & 3)) {
            court_anim_idx = (court_anim_idx + 1) % 8;
            tex = Rwutl_TexDictionaryFindNamedTexture("cou_05");
            dst = tex->raster;
            str[6] = anm_tbl[court_anim_idx] + '1';
            tex = Rwutl_TexDictionaryFindNamedTexture(str);
            src = tex->raster;
            if (dst && src) {
                dp = RwRasterLock(dst, 0, rwRASTERLOCKWRITE | rwRASTERLOCKREAD);
                if (dp) {
                    sp = RwRasterLock(src, 0, rwRASTERLOCKREAD);
                    if (sp) {
                        memcpy(dp, sp, dst->height * dst->stride);
                        RwRasterUnlock(src);
                    }
                    RwRasterUnlock(dst);
                }
            }
            dp = RwRasterLockPalette(dst, rwRASTERLOCKWRITE | rwRASTERLOCKREAD);
            if (dp) {
                sp = RwRasterLockPalette(src, rwRASTERLOCKREAD);
                if (sp) {
                    memcpy(dp, sp, 1024);
                    RwRasterUnlockPalette(src);
                }
                RwRasterUnlockPalette(dst);
            }
        }
    }

    LGT_DisableAll();

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *) FALSE);
    RwRenderStateSet(rwRENDERSTATESTENCILENABLE, (void *) FALSE);

    court_dff = game_GetCourtDffTbl(game);
    sa = da = zt = zw = -1;
    for (i = 0; i < 40; i++) {
        if (!game->court_clump[i]) {
            continue;
        }
        if (!strcmp(court_dff[i].name, "light01") || !strcmp(court_dff[i].name, "light02")) {
            continue;
        }
        if (!strcmp(court_dff[i].name, "cou13") || !strcmp(court_dff[i].name, "net10")) {
            continue;
        }
        ry = game->cur_cam->r.y;
        ry = fabsf(UTL_Adj180(ry + 180.0f));
        if (!game->after_play || ry < 90.0f) {
            if (!strcmp(court_dff[i].name, "cou15")) {
                continue;
            }
            if (!strcmp(court_dff[i].name, "kabe2")) {
                continue;
            }
            if (!strcmp(court_dff[i].name, "moji2")) {
                continue;
            }
            if (!strcmp(court_dff[i].name, "enkin2")) {
                continue;
            }
            if (!strcmp(court_dff[i].name, "hana2")) {
                continue;
            }
            if (!strcmp(court_dff[i].name, "komono2")) {
                continue;
            }
            if (!strcmp(court_dff[i].name, "sinpan2")) {
                continue;
            }
            if (!strcmp(court_dff[i].name, "light2")) {
                continue;
            }
            if (game->cur_calg->alg_no != 8) {
                if (!strcmp(court_dff[i].name, "stand2")) {
                    continue;
                }
            }
        }
        ry = fabsf(UTL_Adj180(game->cur_cam->r.y));
        if (ry < 90.0f) {
            if (!strcmp(court_dff[i].name, "sinpan1")) {
                continue;
            }
        }
        if (game->is_boy_move || game->is_boy2_move) {
            if (!strcmp(court_dff[i].name, "ballboy")) {
                continue;
            }
        }
        if (game->is_boy3_move) {
            if (!strcmp(court_dff[i].name, "ballboy2")) {
                continue;
            }
        }
        if (sa != court_dff[i].src_alpha) {
            RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *) court_dff[i].src_alpha);
            sa = court_dff[i].src_alpha;
        }
        if (da != court_dff[i].dst_alpha) {
            RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *) court_dff[i].dst_alpha);
            da = court_dff[i].dst_alpha;
        }
        if (zt != court_dff[i].ztest) {
            RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *) court_dff[i].ztest);
            zt = court_dff[i].ztest;
        }
        if (zw != court_dff[i].zwrite) {
            RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *) court_dff[i].zwrite);
            zw = court_dff[i].zwrite;
        }
        if (!strcmp(court_dff[i].name, "cou09")) {
            SET_VECTOR(&r, 0.0f, sky_ry, 0.0f);
            drw_clump = i;

            UTL_DrwClump(game->court_clump[i], NULL, &r);

            drw_clump = -1;
            sky_ry += 0.008333334f;
            if (sky_ry >= 180.0f) {
                sky_ry -= 360.0f;
            }
        } else {
            drw_clump = i;

            j = i;
            if (game->court_type == 4 && (game->timer & 1)) {
                if (!strcmp(court_dff[i].name, "light1") || !strcmp(court_dff[i].name, "light2")) {
                    j = i + 1;
                }
            }
            if (game->net_vibraion && game->net_vib_timer > 0) {
                if (!strcmp(court_dff[i].name, "cou03") || !strcmp(court_dff[i].name, "net00")) {
                    j = i + 1;
                }
            }
            UTL_DrwClump(game->court_clump[j], NULL, NULL);

            drw_clump = -1;
        }
        if (!strcmp(court_dff[i].name, "cou00")) {
            drw_clump = 99;
            game_DrwAto(game);
            drw_clump = -1;
        }
        if (!strcmp(court_dff[i].name, "cou02")) {
            if (game->game_mode == 0) {
                j = (game->pause_mode ^ 1) & 1;
                TSK_Exec(7, j);
            }
        }
    }
}

/*
================
game_DrwInitTrainingTgt
================
*/
void game_DrwInitTrainingTgt(Game *game)
{
    int i;
    static char tm2_fn[16];
    static char dff_fn[16];

    if (game->game_mode) {
        return;
    }
    Cdrom_ReadMrgFile("cdrom0:/mato.mrg", 0x80000);
    for (i = 0; i < 4; i++) {
        sprintf(tm2_fn, "mato%d", i);
        UTL_PreLoadTim2Tex("", tm2_fn, 0, 0.0f, 1);
        strcpy(dff_fn, tm2_fn);
        strcat(dff_fn, ".dff");
        game->trng_tgt_clump[i] = UTL_ReadClump(dff_fn);
        RpClumpForAllAtomics(game->trng_tgt_clump[i], game_PreLitWhite, NULL);
        RpClumpForAllAtomics(game->trng_tgt_clump[i], game_MaterialWhite, NULL);
    }
    for (i = 0; i < 5; i++) {
        sprintf(tm2_fn, "mt%d", i + 1);
        UTL_PreLoadTim2Tex("", tm2_fn, 0, 0.0f, 1);
        strcpy(dff_fn, tm2_fn);
        strcat(dff_fn, ".dff");
        game->trng_hit_clump[i] = UTL_ReadClump(dff_fn);
        RpClumpForAllAtomics(game->trng_hit_clump[i], game_PreLitWhite, NULL);
        RpClumpForAllAtomics(game->trng_hit_clump[i], game_MaterialWhite, NULL);
    }
    UTL_PreLoadTim2Tex("", "light", 0, 0.0f, 1);
    for (i = 0; i < 4; i++) {
        sprintf(tm2_fn, "waku%d", i + 1);
        strcpy(dff_fn, tm2_fn);
        strcat(dff_fn, ".dff");
        game->trng_waku_clump[i] = UTL_ReadClump(dff_fn);
        RpClumpForAllAtomics(game->trng_waku_clump[i], game_PreLitWhite, NULL);
        RpClumpForAllAtomics(game->trng_waku_clump[i], game_MaterialWhite, NULL);
    }
    Cdrom_ReleaseMrgFile();
}

/*
================
game_DrwTermTrainingTgt
================
*/
void game_DrwTermTrainingTgt(Game *game)
{
    int i;

    if (game->game_mode) {
        return;
    }
    for (i = 0; i < 4; i++) {
        RpClumpDestroy(game->trng_tgt_clump[i]);
        game->trng_tgt_clump[i] = NULL;
    }
    for (i = 0; i < 5; i++) {
        RpClumpDestroy(game->trng_hit_clump[i]);
        game->trng_hit_clump[i] = NULL;
    }
    for (i = 0; i < 4; i++) {
        RpClumpDestroy(game->trng_waku_clump[i]);
        game->trng_waku_clump[i] = NULL;
    }
}

/*
================
game_DrwTrainingBallShadow
================
*/
void game_DrwTrainingBallShadow(Game *game)
{
    BALL *ball;
    int i;
    int alpha;

    if (game->game_mode) {
        return;
    }
    for (i = 0; i < game->trng_tgt_num; i++) {
        ball = &game->trng_ball[i];
        alpha = 255;
        if (ball->stat == 0) {
            break;
        } else if (ball->stat == 5) {
            continue;
        } else if (ball->bound_cnt >= 2) {
            continue;
        }
        game_DrwBallShadow(game, (MagVec *) ball);
    }
}

/*
================
game_DrwTrainingBall
================
*/
void game_DrwTrainingBall(Game *game)
{
    BALL *ball;
    int i;
    int j;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int alpha;

    if (game->game_mode || game->phase != 26) {
        return;
    }
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *) rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *) rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *) FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *) FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *) FALSE);
    for (i = 0; i < game->trng_tgt_num; i++) {
        ball = &game->trng_ball[i];
        alpha = 255;
        if (ball->stat == 0) {
            break;
        } else if (ball->stat == 5) {
            continue;
        } else if (ball->bound_cnt >= 2) {
            alpha = (ball->time - ball->drop2_time) * 15;
            if (alpha >= 256) {
                ball->stat = 5;
                continue;
            }

            alpha = 255 - alpha;
        }

        game_DrwBall(game, (MagVec *) ball, &ball->r, alpha, 1.0f);
    }
}

/*
================
game_TskTrngTgtDisp
================
*/
void game_TskTrngTgtDisp(Tsk *tsk)
{
    Game *game;
    GameTrngTgt *cur;
    MagVec p;
    int no;
    int j;
    int alpha;
    int t;

    if (tsk->stat == -2 || tsk->stat == -1) {
        TSK_DelSelf(tsk);
    } else {
        if (tsk->timer >= 601) {
            TSK_DelSelf(tsk);
        } else {
            if (tsk->stat == 0) {
                tsk->work[3] = 255.0f;
                tsk->stat = 1;
            }
            RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *) rwBLENDINVSRCALPHA);
            RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *) rwBLENDSRCALPHA);
            RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *) FALSE);
            RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *) FALSE);
            RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *) FALSE);
            game = tsk->ptr;
            no = (int) tsk->work[0];
            cur = &game->trng_tgt[no];
            if (game->trng_ball[no].bound_cnt >= 2) {
                TSK_DelSelf(tsk);
            } else {
                p = cur->p;
                t = cur->time;
                if (no == game->trng_tgt_no && (t < cur->et || t < cur->et2)) {
                    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *) rwBLENDONE);
                    j = (tsk->timer >> 2) & 3;
                    UTL_ChangeAlpha(game->trng_waku_clump[j], 255);
                    UTL_DrwClumpK(game->trng_waku_clump[j], &p, NULL, cur->k);
                    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *) rwBLENDINVSRCALPHA);
                }
                if ((t >= cur->st && t < cur->et) || (cur->et < cur->st2 && t >= cur->st2 && t < cur->et2)) {
                    alpha = 255;
                } else {
                    alpha = 0;
                }

                if (alpha == 255 && cur->result) {
                    tsk->work[3] -= 20.0f;
                    if (tsk->work[3] < 0.0f) {
                        TSK_DelSelf(tsk);
                        return;
                    }

                    alpha = (int) tsk->work[3];
                }

                j = cur->type;
                UTL_ChangeAlpha(game->trng_tgt_clump[j], alpha);
                UTL_DrwClumpK(game->trng_tgt_clump[j], &p, NULL, cur->k);
            }
        }
    }
}

/*
================
game_TskTrngHitDisp
================
*/
void game_TskTrngHitDisp(Tsk *tsk)
{
    Game *game;
    GameTrngTgt *cur;
    MagVec p;
    MagVec r;
    int no;
    int j;

    if (tsk->stat == -2 || tsk->stat == -1) {
        TSK_DelSelf(tsk);
    } else {
        if (tsk->timer >= 31) {
            TSK_DelSelf(tsk);
        } else {
            RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *) rwBLENDINVSRCALPHA);
            RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *) rwBLENDSRCALPHA);
            RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *) FALSE);
            RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *) TRUE);
            RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *) TRUE);
            game = tsk->ptr;
            no = (int) tsk->work[0];
            cur = &game->trng_tgt[no];
            j = game->trng_tgt[no].type;
            j = tsk->timer / 4;
            if (j < 5) {
                p = cur->p;
                SET_VECTOR(&r, 0.0f, 180.0f, 0.0f);
                UTL_ChangeAlpha(game->trng_hit_clump[j], 128);
                UTL_DrwClumpK(game->trng_hit_clump[j], &p, &r, cur->k);
            }
        }
    }
}

/*
================
game_SetRacketPreLightColor
================
*/
RpAtomic *game_SetRacketPreLightColor(RpAtomic *atomic, void *data)
{
    RpGeometry *geo;
    RpMaterialList *ml;
    RpMaterial *mat;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    RwRGBA *col_p;    // unused as well
    RpTriangle *tri;    // unused as well
    char *tn;    // unused as well
    int flags;    // unused as well
    int i;
    int j;    // unused as well
    int k;    // unused as well
    BOOL vert_create;    // unused as well

    geo = atomic->geometry;
    ml = &geo->matList;
    for (i = 0; i < ml->numMaterials; i++) {
        ml->materials[i]->surfaceProps.ambient = 0.5f;
        ml->materials[i]->surfaceProps.diffuse = 0.1f;
        ml->materials[i]->surfaceProps.specular = 10.0f;
    }
    return atomic;
}

/*
================
game_LoadBall

Loads the ball, its shadow and effects, and makes their lights
================
*/
void game_LoadBall(Game *game)
{
    RwTexture *tex;    // unused
    char str[32];
    char str2[64];    // unused
    static char *str3 = "0";    // not used
    int i;
    int j;    // unused
    static RwRGBA col = { 255, 255, 255, 255 };    // not used
    static MagCol col2 = { 255, 255, 255, 255 };

    Cdrom_ReadMrgFile("cdrom0:/ball.mrg", 0x100000);
    UTL_PreLoadTim2Tex("", "ball1", 0, 0.0f, 1);
    UTL_PreLoadTim2Tex("", "mizo", 0, 0.0f, 1);
    UTL_PreLoadTim2Tex("", "lenz", 0, 0.0f, 1);
    game->ball_clump[0] = UTL_ReadClump("cdrom0:/ball01.dff");
    game->ball_clump[1] = UTL_ReadClump("cdrom0:/ball1.dff");
    game->ball_blur_clump = UTL_ReadClump("cdrom0:/ball02.dff");
    game->ball_sdw_clump = UTL_ReadClump("cdrom0:/ball_sdw.dff");
    col2.alpha = shadow_alpha_tbl[game->court_type];
    RpClumpForAllAtomics(game->ball_sdw_clump, game_ChangeMaterialColor, &col2);

    strcpy(str, "hit1");
    for (i = 0; i < 8; i++) {
        str[3] = i + '1';
        game_PreLoadAndSetSpriteTim2Tex(str, 1);
    }

    game->lenz_clump = UTL_ReadClump("cdrom0:/lenz.dff");

    for (j = 0; j < 5; j++) {
        for (i = 0; i < 3; i++) {
            if (j == 3) {
                game->hikari_tex[j][i] = NULL;
                game->hikari_spr[j][i] = NULL;
            } else {
                sprintf(str, "hikari%d", i + 1);
                if (j == 4) {
                    strcat(str, "n");
                } else if (j == 0) {
                    strcat(str, "y");
                } else if (j == 1) {
                    strcat(str, "h");
                } else {
                    strcat(str, "a");
                }
                tex = UTL_LoadTim2Tex("", str, 0, 0.0f, 1);
                RwTextureSetFilterMode(tex, rwFILTERLINEAR);
                game->hikari_spr[j][i] = Spr_SetSprite(tex->raster, str);
                game->hikari_tex[j][i] = tex;
            }
        }
    }

    for (j = 0; j < 5; j++) {
        if (j == 3 || j == 2) {
            continue;
        }
        if (j == 4) {
            strcpy(str, "h2ato");
        } else if (j == 0) {
            strcpy(str, "h_ato");
        } else if (j == 1) {
            strcpy(str, "c_ato");
        }
        tex = UTL_PreLoadTim2Tex("", str, 1, -8.5f, 1);
        RwTextureSetFilterMode(tex, rwFILTERLINEAR);
        for (i = 0; i < 6; i++) {
            sprintf(str2, "%s%d.dff", str, i);
            game->ato_clump[j][i] = UTL_ReadClump(str2);
        }
    }

    strcpy(str2, "c_ato10.dff");
    for (i = 0; i < 9; i++) {
        str2[6] = i + 48;
        game->sml_smk_clump[i] = UTL_ReadClump(str2);
    }

    UTL_PreLoadTim2Tex("", "cly_smk", 0, 0.0f, 1);
    strcpy(str2, "cly_smk0.dff");
    for (i = 0; i < 9; i++) {
        str2[7] = i + 49;
        game->cly_smk_clump[i] = UTL_ReadClump(str2);
        RpClumpForAllAtomics(game->cly_smk_clump[i], game_PreLitWhite, NULL);
        RpClumpForAllAtomics(game->cly_smk_clump[i], game_MaterialWhite, NULL);
    }

    strcpy(str, "law1");
    strcpy(str2, "siba0.dff");
    for (i = 0; i < 8; i++) {
        str[3] = i + 49;
        UTL_PreLoadTim2Tex("", str, 0, 0.0f, 1);
        str2[4] = i + 49;
        game->lwn_smk_clump[i] = UTL_ReadClump(str2);
        RpClumpForAllAtomics(game->lwn_smk_clump[i], game_PreLitWhite, NULL);
        RpClumpForAllAtomics(game->lwn_smk_clump[i], game_MaterialWhite, NULL);
    }
    Cdrom_ReleaseMrgFile();

    game->ball_lgt[0] = LGT_CreateAmbient(Rwutl_GetWorld());
    game->ball_lgt[1] = LGT_CreateDirectional(Rwutl_GetWorld());
    game->ball_lgt[2] = LGT_CreateDirectional(Rwutl_GetWorld());
    LGT_SetColor(game->ball_lgt[0], 0.5f, 0.5f, 0.5f);
    LGT_SetColor(game->ball_lgt[1], 0.7f, 0.7f, 0.7f);
    LGT_SetColor(game->ball_lgt[2], 0.7f, 0.7f, 0.7f);
    LGT_SetDir(game->ball_lgt[1], 0.5f, -0.5f, 1.0f);
    LGT_SetDir(game->ball_lgt[2], -0.5f, -0.5f, -1.0f);

    game->ball_lgt_emotion[0] = LGT_CreateAmbient(Rwutl_GetWorld());
    game->ball_lgt_emotion[1] = LGT_CreateDirectional(Rwutl_GetWorld());
    game->ball_lgt_emotion[2] = LGT_CreateDirectional(Rwutl_GetWorld());
    LGT_SetDir(game->ball_lgt_emotion[1], 0.5f, -0.5f, 1.0f);
    LGT_SetDir(game->ball_lgt_emotion[2], -0.5f, -0.5f, -1.0f);
}

/*
================
game_DrwBallForBallBoy

game_DrwBall for the ball that a ball boy has: only for cameras 105 to 107. It has lights of its own, darker ones on courts
4 and 5
================
*/
void game_DrwBallForBallBoy(Game *game, MagVec *ball_p, MagVec *ball_r, int alpha, float k)
{
    RpClump *clump;
    RwFrame *frame;
    MagMtx *mtx;
    MagVec p3d;
    float s;    // only set
    int lod;

    if (game->cur_calg->alg_no != 48 && game->cur_calg->alg_no != 46 && game->cur_calg->alg_no != 47) {
        return;
    }
    UTL_TransRWCoord(&p3d, ball_p);
    if (p3d.z < -0.01f) {
        return;
    }

    s = UTL_GetCamScale(p3d.z) * 0.0325f * 2.0f;
    lod = 1;
    if (alpha < 255) {
        clump = game->ball_blur_clump;
    } else {
        clump = game->ball_clump[lod];
    }
    frame = RpClumpGetFrame(clump);
    if (frame) {
        mtx = RwFrameGetMatrix(frame);
        if (mtx) {
            Magmtx_InitMatrix(mtx);
            UTL_WorldTranslate(mtx);
            Magmtx_Translate(mtx, ball_p);

            Magmtx_RotateZXY(mtx, ball_r);
            Magmtx_Scale(mtx, 1.32f);
            if ((game->court_type == 0 || game->court_type == 4) && game->cur_calg->alg_no != 48) {
                LGT_SetColor(game->ball_lgt_emotion[0], 0.5f / 3.0f, 0.5f / 3.0f,
                        0.5f / 3.0f);
                LGT_SetColor(game->ball_lgt_emotion[1], 0.7f / 3.0f, 0.7f / 3.0f,
                        0.7f / 3.0f);
                LGT_SetColor(game->ball_lgt_emotion[2], 0.7f / 3.0f, 0.7f / 3.0f,
                        0.7f / 3.0f);
            } else {
                LGT_SetColor(game->ball_lgt_emotion[0], 0.5f, 0.5f, 0.5f);
                LGT_SetColor(game->ball_lgt_emotion[1], 0.7f, 0.7f, 0.7f);
                LGT_SetColor(game->ball_lgt_emotion[2], 0.7f, 0.7f, 0.7f);
            }

            LGT_Enable(game->ball_lgt_emotion[0]);
            LGT_Enable(game->ball_lgt_emotion[1]);
            LGT_Enable(game->ball_lgt_emotion[2]);
            Magmtx_Scale(mtx, k * 1.2f);
            if (game->phase != 27) {
                if ((game->ball.time - game->ball.drop_time <= 0 ? game->ball.drop_time - game->ball.time
                        : game->ball.time - game->ball.drop_time) == 1) {
                    SET_VECTOR(&p3d, 1.0f, 0.7f, 1.0f);
                    Magmtx_ScaleV(mtx, &p3d);
                } else if (game->ball.pre_bound_cnt != game->ball.bound_cnt) {
                    SET_VECTOR(&p3d, 1.0f, 0.5f, 1.0f);
                    Magmtx_ScaleV(mtx, &p3d);
                }
            }
            RwMatrixUpdate(mtx);
            RwFrameUpdateObjects(frame);
            UTL_ChangeAlpha(clump, alpha);
            RpClumpRender(clump);

            LGT_DisableAll();
        }
    }
}

/*
================
game_DrwBall

Draws a ball, k times its size. One that would be smaller than 6 pixels is drawn larger than it is. In play it is flat in the
frame of the bounce, and a little flat in the ones before and after
================
*/
static void game_DrwBall(Game *game, MagVec *ball_p, MagVec *ball_r, int alpha, float k)
{
    RpClump *clump;
    RwFrame *frame;
    MagMtx *mtx;
    MagVec p3d;
    float s;
    int lod;

    UTL_TransRWCoord(&p3d, ball_p);
    if (p3d.z < -0.01f) {
        return;
    }

    s = UTL_GetCamScale(p3d.z) * 0.0325f * 2.0f;
    lod = 0;
    if (game->cur_calg->alg_no == 8 && game->cur_calg->timer > 18.0f) {
        lod = 1;
    } else if (game->phase == 28) {
        lod = 1;
    } else if (game->phase == 27 && alpha == 255 && k >= 1.0f) {
        if (Magvec_GetDistance(&game->cur_cam->p, ball_p) < 15.0f) {
            lod = 1;
        }
    }
    if (alpha < 255) {
        clump = game->ball_blur_clump;
    } else {
        clump = game->ball_clump[lod];
    }
    frame = RpClumpGetFrame(clump);
    if (frame) {
        mtx = RwFrameGetMatrix(frame);
        if (mtx) {
            Magmtx_InitMatrix(mtx);
            UTL_WorldTranslate(mtx);
            Magmtx_Translate(mtx, ball_p);
            if (lod == 0) {
                if (s < 6.0f) {
                    Magmtx_Scale(mtx, sqrtf(6.0f / s));
                }
                Magmtx_Scale(mtx, 1.32f);
                if (game->court_type == 2) {
                    Magmtx_RotateY(mtx, 45.0f);
                }
            } else {
                Magmtx_RotateZXY(mtx, ball_r);
                Magmtx_Scale(mtx, 1.32f);
                LGT_Enable(game->ball_lgt[0]);
                LGT_Enable(game->ball_lgt[1]);
                LGT_Enable(game->ball_lgt[2]);
            }
            Magmtx_Scale(mtx, k * 1.2f);
            if (game->phase != 27 && game->phase != 28) {
                if ((game->ball.time - game->ball.drop_time <= 0 ? game->ball.drop_time - game->ball.time
                        : game->ball.time - game->ball.drop_time) == 1) {
                    SET_VECTOR(&p3d, 1.0f, 0.7f, 1.0f);
                    Magmtx_ScaleV(mtx, &p3d);
                } else if (game->ball.pre_bound_cnt != game->ball.bound_cnt) {
                    SET_VECTOR(&p3d, 1.0f, 0.5f, 1.0f);
                    Magmtx_ScaleV(mtx, &p3d);
                }
            }
            RwMatrixUpdate(mtx);
            RwFrameUpdateObjects(frame);
            UTL_ChangeAlpha(clump, alpha);
            RpClumpRender(clump);
        }
    }
}

/*
================
game_DrwBallBlur

The trail of a fast ball: more balls behind it, smaller and fainter each time. A powerful shot has a longer one
================
*/
void game_DrwBallBlur(Game *game)
{
    float d;
    float ad;
    int i;
    int alpha;
    int n;
    float k;
    float dk;
    float s;
    MagVec p;
    MagVec v;

    if (game->phase == 28) {
        return;
    }

    MEM_SetType(-13);
    UTL_TransRWCoord(&p, &game->ball.p);
    if (p.z < -0.01f) {
        return;
    }
    s = UTL_GetCamScale(p.z) * 0.0325f * 2.0f;
    if (Magvec_GetDistance(&game->cur_cam->p, &game->ball.p) / s < 3.0f) {
        return;
    }
    LGT_DisableAll();
    d = Magvec_GetSizeVector(&game->ball.v);
    if (d > 0.2f) {
        if ((game->ball.time - game->ball.drop_time <= 0 ? game->ball.drop_time - game->ball.time
                : game->ball.time - game->ball.drop_time) >= 3) {
            RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *) rwBLENDSRCALPHA);
            RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *) rwBLENDONE);
            RwV3dScale(&v, &game->ball.v, game->phase == 27 ? 0.2f : 0.4f);
            v.y *= 0.5f;
            p = game->ball.p;
            d = MIN(15.0f, Magvec_GetDistance(&game->cur_cam->p, &p)) / 15.0f;
            if (game->powerful_shot) {
                RwV3dScale(&v, &v, 0.5f);
                alpha = (int) (d * 96.0f);
                ad = d * 3.0f;
                dk = 0.03f;
                n = 24;
            } else {
                alpha = (int) (d * 64.0f);
                ad = d * 6.0f;
                dk = 0.1f;
                n = 8;
            }
            k = 0.9f;
            alpha = MIN(255, alpha);
            for (i = 0; i < n; i++) {
                RwV3dSub(&p, &p, &v);
                game_DrwBall(game, &p, &game->ball.r, (int) (alpha * 0.7f), k);
                alpha = (int) (alpha - ad);
                k -= dk;
            }
            RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *) rwBLENDINVSRCALPHA);
        }
    }
    MEM_ReturnType();
}

/*
================
game_DrwBallShadow

The shadow lies straight under the ball. A small one is drawn larger than it is. A ball under the ground is lifted to it, not
only for the shadow: p is the place of the ball itself
================
*/
static void game_DrwBallShadow(Game *game, MagVec *p)
{
    RwFrame *frame;
    MagMtx *mtx;
    MagVec tp;
    MagVec p3d;
    MagVec scl;
    float s;
    float k;

    SET_VECTOR(&tp, p->x, 0.0f, p->z);
    UTL_TransRWCoord(&p3d, &tp);
    if (p3d.z < -0.01f) {
        return;
    }

    if (p->y < 0.0f) {
        p->y = 0.0f;
    }
    k = MAX(2.0f - p->y, 1.0f) * 0.75f;
    s = UTL_GetCamScale(p3d.z) * 0.0325f * k;
    frame = RpClumpGetFrame(game->ball_sdw_clump);
    if (frame) {
        mtx = RwFrameGetMatrix(frame);
        if (mtx) {
            Magmtx_InitMatrix(mtx);
            UTL_WorldTranslate(mtx);
            Magmtx_Translate(mtx, &tp);
            if (s < 6.0f) {
                Magmtx_Scale(mtx, sqrtf(6.0f / s));
            }
            SET_VECTOR(&scl, 1.2f, 0.1f, 1.2f);
            Magmtx_ScaleV(mtx, &scl);
            RwMatrixUpdate(mtx);
            RwFrameUpdateObjects(frame);
            RpClumpRender(game->ball_sdw_clump);
        }
    }
}

/*
================
game_DrwEmotionBall

The ball that a player plays with in an emotion (game_MoveEmotionBall)
================
*/
void game_DrwEmotionBall(Game *game)
{
    MagVec p;
    MagVec r;

    p = game->antcp_ball->p;
    r = game->antcp_ball->r;
    game_DrwBall(game, &p, &r, 255, 1.0f);
}

/*
================
game_ReplaceWear
================
*/
void game_ReplaceWear(TexConvTbl *tc_tbl, char *root, int wear, int cn, int sex, int idx)
{
    int type;
    int j;
    int res;
    int x;
    int y;
    int w;
    int h;
    RwRaster *mrg_raster;
    RwRaster *parts_ras;
    RwTexture *tex;
    GameWearXYWH *wear_xywh_tbl;
    char str[32];
    char wear_mrg_fn[128];
    char **wear_tbl;

    for (type = 0; type < 2; type++) {
        if (type == 0) {
            tex = Rwutl_TexDictionaryFindNamedTexture((char *) tc_tbl);
            mrg_raster = tex->raster;
            sprintf(wear_mrg_fn, "%swear_m/wear%02d.mrg", root, wear);
        } else {
            if (wear == cn) {
                continue;
            }
            strcpy(str, "a_128");
            str[0] = PLYR_GetInitial(cn);
            if (idx > 0) {
                str[1] = idx + 48;
            }
            tex = Rwutl_TexDictionaryFindNamedTexture(str);
            mrg_raster = tex->raster;
            sprintf(wear_mrg_fn, "%swear_s/wear%02d.mrg", root, wear);
        }
        Cdrom_ReadMrgFile(wear_mrg_fn, 0x80000);
        wear_xywh_tbl = game_GetCharaWearXYWHTbl(cn);

        wear_tbl = game_GetWearTbl(sex);

        for (j = 0;; j++) {
            if (!wear_tbl[j]) {
                break;
            }
            if (type > 0) {
                x = wear_xywh_tbl[j].x;
                y = wear_xywh_tbl[j].y;
                w = wear_xywh_tbl[j].w;
                h = wear_xywh_tbl[j].h;
                if (w == 0) {
                    continue;
                }
            }
            strcpy(str, wear_tbl[j]);
            strcat(str, ".tm2");
            tex = UTL_LoadTim2Tex("", str, 0, 0.0f, 1);
            if (!tex) {
                printf("mrg tex replace err(1)\n");
                break;
            }

            strcpy(str, wear_tbl[j]);
            str[0] = PLYR_GetInitial(cn);
            if (idx > 0) {
                str[1] = idx + 48;
            }
            parts_ras = tex->raster;
            if (type == 0) {
                res = UTL_ReplaceRasterTc(tc_tbl, str, mrg_raster, parts_ras);
            } else {
                res = UTL_ReplaceRaster(str, mrg_raster, parts_ras, x, y, w, h);
            }
            if (res < 0) {
                printf("mrg tex replace err(2)\n");
                RwTextureDestroy(tex);
                break;
            }

            RwTextureDestroy(tex);
        }
        Cdrom_ReleaseMrgFile();
    }
}

/*
================
game_SetBoyLight

Lights the ball boys: from the camera's direction during play, and for the replay and the emotion from fixed directions
or from that of the player who is shown
================
*/
void game_SetBoyLight(Game *game)
{
    static MagVec vvv = { 0.0f, 1.0f, 0.0f };
    static int bone_no = 21;
    MagMtx *mtx;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    MagMtx tmp_mtx;
    RwFrame *frame;
    MagVec v;
    MagVec v2;
    float ry;
    int alg_no;
    int old_alg_no;
    int i;
    int court;
    Calg *calg;
    RhSkinAnimSkin *animskin;
    MagVec *cv;
    static MagVec lgt_tbl[5][3] = {
        {
            { 0.7f, 0.35f, 0.3f },
            { 0.7f, 0.35f, 0.3f },
            { 0.44f, 0.35f, 0.3f }
        },
        {
            { 0.3f, 0.3f, 0.3f },
            { 0.3f, 0.3f, 0.3f },
            { 0.9f, 0.9f, 0.9f }
        },
        {
            { 0.3f, 0.3f, 0.3f },
            { 0.3f, 0.3f, 0.3f },
            { 0.9f, 0.9f, 0.9f }
        },
        {
            { 0.3f, 0.3f, 0.3f },
            { 0.3f, 0.3f, 0.3f },
            { 0.9f, 0.9f, 0.9f }
        },
        {
            { 0.3f, 0.3f, 0.3f },
            { 0.3f, 0.3f, 0.3f },
            { 0.9f, 0.9f, 0.9f }
        }
    };

    SET_VECTOR(&v2, *(RwReal *) "", 0.0f, 0.0f);

    court = game->court_type;

    cv = lgt_tbl[court];
    for (i = 0; i < 3; i++) {
        LGT_SetColor(game->boy_lgt[i + 1], cv[i].x, cv[i].y, cv[i].z);
    }
    calg = game->cur_calg;
    alg_no = calg->alg_no;
    old_alg_no = calg->old_alg_no;
    ry = UTL_Adj180(calg->cam->r.y);
    if (!game->after_play) {
        SET_VECTOR(&v, 0.5f, -0.5f, 1.0f);
        if (court == 0) {
            v.y *= 0.5f;
        }
        Magvec_RotateY(&v, &v, ry);
        LGT_SetDir(game->boy_lgt[2], v.x, v.y, v.z);

        SET_VECTOR(&v, 0.5f, -0.5f, 1.0f);
        if (court == 0) {
            v.y *= 0.5f;
        }
        Magmtx_InitMatrix(&tmp_mtx);
        Magmtx_RotateY(&tmp_mtx, ry + 120.0f + 87.0f);
        Magmtx_RotateZXY(&tmp_mtx, &game->cur_cam->r);
        Magmtx_Transform(&tmp_mtx, &v, &v);
        LGT_SetDir(game->boy_lgt[3], v.x, v.y, v.z);
    } else if (game->phase == 27) {
        SET_VECTOR(&v, -1.0f, 0.0f, 1.0f);
        LGT_SetDir(game->boy_lgt[1], v.x, v.y, v.z);

        SET_VECTOR(&v, -1.0f, 0.0f, -1.0f);
        LGT_SetDir(game->boy_lgt[2], v.x, v.y, v.z);

        SET_VECTOR(&v, 0.0f, -0.5f, fabsf(ry) < 90.0f ? 1.0f : -1.0f);
        LGT_SetDir(game->boy_lgt[3], v.x, v.y, v.z);
    } else {
        SET_VECTOR(&v, 0.5f, -0.5f, 1.0f);
        LGT_SetDir(game->boy_lgt[1], v.x, v.y, v.z);

        SET_VECTOR(&v, 1.0f, -0.5f, -1.0f);
        LGT_SetDir(game->boy_lgt[2], v.x, v.y, v.z);
        if (game->cur_calg->alg_no == 30) {
            if (game->plyr[game->rply_plyr_no].end == 0) {
                Magvec_RotateY(&v, &v, 180.0f);
            }
        } else if (game->cur_calg->alg_no == 5) {
            Magmtx_InitMatrix(&tmp_mtx);
            Magmtx_RotateY(&tmp_mtx, ry + 180.0f);
            Magmtx_Transform(&tmp_mtx, &v, &v);
        } else {
            animskin = game->panm[game->rply_plyr_no].skin[0];
            frame = RhSkinFrameGetFrame(animskin, bone_no);
            SET_VECTOR(&v, -0.5f, -1.0f, 0.0f);
            RwV3dTransformVectors(&v, &v, 1, RwFrameGetMatrix(frame));
            v.y = -0.5f;
            if (v.z * (fabsf(ry) < 90.0f ? 1.0f : -1.0f) < 0.0f) {
                v.x *= -1.0f;
                v.z *= -1.0f;
            }
        }
        LGT_SetDir(game->boy_lgt[3], v.x, v.y, v.z);
    }

    LGT_DisableAll();

    if (!game->after_play) {
        i = 2;
    } else {
        i = 1;
    }
    for (; i < 4; i++) {
        LGT_Enable(game->boy_lgt[i]);
    }
}

/*
================
game_GetBoyPos

Returns the place of ball boy 0
================
*/
MagVec game_GetBoyPos(Game *game)
{
    MagVec pos;

    pos = boy_pos[game->is_singles][game->court_type][0];

    return pos;
}

/*
================
game_GetBoy3Pos

Returns the place of ball boy 2
================
*/
MagVec game_GetBoy3Pos(Game *game)
{
    MagVec pos;

    pos = boy3_pos[game->is_singles][game->court_type];

    return pos;
}

/*
================
game_DrwBoy
================
*/
void game_DrwBoy(Game *game)
{
    RwFrame *frame;
    MagMtx *mtx;
    MagMtx tmp_mtx;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    RhSkinAnimSkin *skin;
    PLYR *plyr;
    MagVec v;
    MagVec tmp;
    MagVec *cur_p;
    MagVec tmp1;
    MagVec tmp2;    // unused as well
    float scale;
    float cur;
    float rot;
    float speed;
    int i;
    int j;
    int t;    // unused as well
    static float weight[2];
    static float rot_cur[2];
    static float rot_delta[2];
    static int sw[2];
    static int flg_blend[2];
    static int flg_init[2];
    static int flg_end[2];

    speed = 1.6f;

    game->is_boy_move = 1;

    if (game->ball.bound_cnt < 2 || game->phase != 26) {
        game->is_boy_move = 0;
    } else if (fabsf(game->ball.drop2_p.z) >= 6.4f) {
        game->is_boy_move = 0;
    } else {
        for (i = 0; i < 2; i++) {
            if (game->ball.drop2_p.z * boy_pos[game->is_singles][game->court_type][i].z > 0.0f) {
                if (fabsf(boy_pos[game->is_singles][game->court_type][i].x - game->ball.drop2_p.x) < 4.115f) {
                    game->is_boy_move = 0;
                }
            }
        }
    }

    if (!game->is_boy_move) {
        for (i = 0; i < 2; i++) {
            if (RhSkinAnimIsPlaying(game->boy_skin[i]) && !game->is_boy2_move) {
                RhSkinAnimStopAllAnims(game->boy_skin[i]);
            }
        }
        return;
    }

    LGT_DisableAll();
    for (i = 0; i < 2; i++) {
        plyr = &game->plyr[i];
        tmp = boy_pos[game->is_singles][game->court_type][i];
        SET_VECTOR(&tmp, boy_pos[game->is_singles][game->court_type][i].x, 0.0f,
                boy_pos[game->is_singles][game->court_type][i].z);
        skin = game->boy_skin[i];
        frame = RpAtomicGetFrame(skin->atomic);
        if (!(game->pause_mode & 1)) {
            if (game->ball.bound_cnt != game->ball.pre_bound_cnt && game->ball.bound_cnt == 2) {
                RhSkinAnimStopAllAnims(game->boy_skin[i]);
                RhSkinAnimDirectStartAnim(game->boy_skin[i], "m209", 0.0f, 3000.0f, speed, 1.0f, 0, 1);
                flg_blend[i] = 1;
                flg_init[i] = 1;
                flg_end[i] = 0;
                sw[i] = 0;
                rot_delta[i] = 0.0f;
                rot_cur[i] = 0.0f;
            } else {
                cur = RhSkinAnimGetCurrentAnimFrame(game->boy_skin[i]);
                if (flg_blend[i] == 0) {
                    weight[i] += 0.1;
                    if (weight[i] <= 1.0f) {
                        rhSkinAnimChangeWeight(game->boy_skin[i], "m209", 1.0f - weight[i]);
                        rhSkinAnimChangeWeight(game->boy_skin[i], "m020a", weight[i] + 0.0f);
                    } else {
                        if (flg_end[i] == 0) {
                            flg_end[i] = 1;
                        }
                    }
                }
                if (flg_end[i] == 1) {
                    RhSkinAnimStopAnim(game->boy_skin[i], "m209");
                    flg_end[i] = 2;
                }
                if (!RhSkinAnimIsPlaying(game->boy_skin[i])) {
                    if (sw[i] == 0) {
                        RhSkinAnimDirectStartAnim(game->boy_skin[i], "m020b", 0.0f, 1000.0f, speed, 1.0f, 0, 1);
                        sw[i] = 1;
                    } else {
                        sw[i] = 0;
                        RhSkinAnimDirectStartAnim(game->boy_skin[i], "m020a", 0.0f, 1000.0f, speed, 1.0f, 0, 1);
                    }
                    flg_init[i] = 1;
                    cur_p = RaAtomicGetPos(game->boy_skin[i]->atomic);
                    Rwutl_LocalTransform(&tmp, cur_p);
                }
                if (cur >= 55.0f) {
                    if (flg_blend[i]) {
                        rhSkinAnimTransAnim(game->boy_skin[i], "m020a", 0.0f, 1000.0f, speed, 0.0f, 0, 1);
                        weight[i] = 0.0f;
                        flg_blend[i] = 0;
                        flg_init[i] = 1;
                        cur_p = RaAtomicGetPos(game->boy_skin[i]->atomic);
                        Rwutl_LocalTransform(&tmp, cur_p);
                    } else {
                        // nothing under this test in the release
                    }
                }
            }

            RhSkinAnimAddTime(game->boy_skin[i], 1000.0f / 60.0f);
        }
        if (game->ball.drop2_p.z * boy_pos[game->is_singles][game->court_type][i].z > 0.0f) {
            SET_VECTOR(&tmp1, 1.0f, 0.0f, 0.0f);
            rot = game_AnimGetRotation(game, 0, &tmp1, &game->ball.drop2_p);
            rot_delta[i] = rot / 10.0f;
            if (rot_cur[i] < fabsf(rot)) {
                rot_cur[i] += rot_delta[i];
            }
        } else {
            rot_delta[i] = 0.0f;
            rot_cur[i] += rot_delta[i];
            rot_cur[i] = 0.0f;
        }

        if (flg_init[i]) {
            if (frame) {
                mtx = RwFrameGetMatrix(frame);
                if (mtx) {
                    Magmtx_InitMatrix(mtx);
                    UTL_WorldTranslate(mtx);
                    Magmtx_Translate(mtx, &tmp);
                    if (boy_pos[game->is_singles][game->court_type][i].x > 0.0f) {
                        Magmtx_RotateY(mtx, 270.0f);
                    } else {
                        Magmtx_RotateY(mtx, 90.0f);
                    }
                    scale = 1.0f;
                    SET_VECTOR(&v, scale, scale, scale);
                    Magmtx_ScaleV(mtx, &v);
                }
                if (!(game->pause_mode & 1)) {
                    // nothing under this test in the release
                }

                RwMatrixUpdate(mtx);
                RwFrameUpdateObjects(frame);
            }
            flg_init[i] = 0;
        }

        if (frame) {
            mtx = RwFrameGetMatrix(frame);
            if (mtx) {
                for (j = 1; j < 4; j++) {
                }

                if (!UTL_IsInScreen(&tmp, 2.0f)) {
                    continue;
                }
                *mtx = *RwFrameGetMatrix(RpAtomicGetFrame(game->boy_skin[i]->atomic));
                RwMatrixUpdate(mtx);
                RwFrameUpdateObjects(frame);
                skin->atomic->renderCallBack(skin->atomic);
            }
        }
    }
    LGT_DisableAll();
}

/*
================
game_DrwBoy2

Ball boy 0 in the emotion phase, for camera 107
================
*/
void game_DrwBoy2(Game *game)
{
    RwFrame *frame;
    MagMtx *mtx;
    MagMtx tmp_mtx;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    RhSkinAnimSkin *skin;
    PLYR *plyr;    // unused as well
    MagVec v;
    MagVec tmp;
    MagVec *cur_p;    // unused as well
    MagVec tmp1;    // unused as well
    MagVec tmp2;    // unused as well
    float scale;
    float cur;    // unused as well
    float rot;    // unused as well
    float speed;
    int i;
    int j;    // unused as well
    int t;    // unused as well
    static int flg_init[2];
    static int flg_end[2];

    speed = 1.8f;

    i = 0;

    game->is_boy2_move = 1;
    if (game->phase != 28 || game->cur_calg->alg_no != 48) {
        game->is_boy2_move = 0;
    }

    if (!game->is_boy2_move) {
        if (RhSkinAnimIsPlaying(game->boy_skin[i]) && !game->is_boy_move) {
            RhSkinAnimStopAllAnims(game->boy_skin[i]);
        }
        return;
    }

    LGT_DisableAll();

    tmp = boy_pos[game->is_singles][game->court_type][i];
    SET_VECTOR(&tmp, boy_pos[game->is_singles][game->court_type][i].x, 0.0f,
            boy_pos[game->is_singles][game->court_type][i].z);
    skin = game->boy_skin[i];
    frame = RpAtomicGetFrame(skin->atomic);
    if (game->cur_calg->timer == 1) {
        RhSkinAnimDirectStartAnim(game->boy_skin[0], "m207c", 0.0f, 1000.0f, 1.8f, 1.0f, 0, 1);
        RhSkinAnimAddTime(game->boy_skin[0], 1000.0f / 60.0f);
        flg_init[i] = 1;
    }
    if (flg_init[i]) {
        if (frame) {
            mtx = RwFrameGetMatrix(frame);
            if (mtx) {
                Magmtx_InitMatrix(mtx);
                UTL_WorldTranslate(mtx);
                Magmtx_Translate(mtx, &tmp);
                // BUG: without a prototype, 0.0 goes as a double in $a1. Magmtx_RotateY turns by whatever is in $f12
                Magmtx_RotateY(mtx, 0.0);
                scale = 1.0f;
                SET_VECTOR(&v, scale, scale, scale);
                Magmtx_ScaleV(mtx, &v);
            }
            RwMatrixUpdate(mtx);
            RwFrameUpdateObjects(frame);
        }
        flg_init[i] = 0;
    }

    if (frame) {
        mtx = RwFrameGetMatrix(frame);
        if (mtx) {
            if (!UTL_IsInScreen(&tmp, 2.0f)) {
                // nothing under this test in the release
            } else {
                *mtx = *RwFrameGetMatrix(RpAtomicGetFrame(game->boy_skin[i]->atomic));
                RwMatrixUpdate(mtx);
                RwFrameUpdateObjects(frame);
                RpAtomicRender(skin->atomic);
            }
        }
    }
    LGT_DisableAll();
}

/*
================
game_DrwBoy3

Ball boy 2 in the emotion phase, for cameras 105 and 106
================
*/
void game_DrwBoy3(Game *game)
{
    RwFrame *frame;
    MagMtx *mtx;
    MagMtx tmp_mtx;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    RhSkinAnimSkin *skin;
    PLYR *plyr;    // unused as well
    MagVec v;
    MagVec tmp;
    MagVec *cur_p;    // unused as well
    MagVec tmp1;    // unused as well
    MagVec tmp2;    // unused as well
    float scale;
    float cur;    // unused as well
    float rot;    // unused as well
    float speed;
    int i;
    int j;    // unused as well
    int t;    // unused as well
    static int flg_init[2];
    static int flg_end[2];

    speed = 1.8f;

    game->is_boy3_move = 1;
    i = 2;
    if (game->phase != 28) {
        game->is_boy3_move = 0;
    }
    if (game->cur_calg->alg_no != 46 && game->cur_calg->alg_no != 47) {
        game->is_boy3_move = 0;
    }

    if (!game->is_boy3_move) {
        if (RhSkinAnimIsPlaying(game->boy_skin[i])) {
            RhSkinAnimStopAllAnims(game->boy_skin[i]);
        }
        return;
    }

    LGT_DisableAll();
    tmp = boy3_pos[game->is_singles][game->court_type];
    SET_VECTOR(&tmp, boy3_pos[game->is_singles][game->court_type].x, 0.0f,
            boy3_pos[game->is_singles][game->court_type].z);
    skin = game->boy_skin[i];
    frame = RpAtomicGetFrame(skin->atomic);
    if (game->cur_calg->timer == 1) {
        flg_init[i] = 1;
    }
    if (flg_init[i]) {
        if (frame) {
            mtx = RwFrameGetMatrix(frame);
            if (mtx) {
                Magmtx_InitMatrix(mtx);
                UTL_WorldTranslate(mtx);
                Magmtx_Translate(mtx, &tmp);
                if (game->cur_calg->alg_no == 47) {
                    if (game->court_type == 1) {
                        Magmtx_RotateY(mtx, 60.0f);
                    } else {
                        Magmtx_RotateY(mtx, 310.0f);
                    }
                } else {
                    Magmtx_RotateY(mtx, 0.0f);
                }
                scale = 1.0f;
                SET_VECTOR(&v, scale, scale, scale);
                Magmtx_ScaleV(mtx, &v);
            }
            RwMatrixUpdate(mtx);
            RwFrameUpdateObjects(frame);
        }
        flg_init[i] = 0;
    }

    if (frame) {
        mtx = RwFrameGetMatrix(frame);
        if (mtx) {
            if (!UTL_IsInScreen(&tmp, 2.0f)) {
                // nothing under this test in the release
            } else {
                *mtx = *RwFrameGetMatrix(RpAtomicGetFrame(game->boy_skin[i]->atomic));
                RwMatrixUpdate(mtx);
                RwFrameUpdateObjects(frame);
                skin->atomic->renderCallBack(skin->atomic);
            }
        }
    }
    LGT_DisableAll();
}

/*
================
game_LoadPlyr

Loads the players: clothes, rackets, faces, models. arcade_reload keeps player 0, for the next opponent in the world tour
================
*/
void game_LoadPlyr(Game *game, BOOL arcade_reload)
{
    int i;
    int j;
    int k;    // unused
    int idx;    // unused
    int cn;
    int skip;
    int wear;
    TexConvTbl *tc_tbl;
    char *name[] = { "becker", "agassi", "chang", "sampras", "mcenroe", "leconte", "noah", "dokic", "hingis", "rios" };
    char root[128];
    char path[128];
    char fn[128];
    char mrg_fn[128];
    char wear_fn[32];
    char wear_rn[32];
    char wear_mrg_fn[128];
    char str[64];
    char **tex_tbl;
    char *tex_name;
    char *tbl;
    char *p;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    char **wear_tbl;
    int sex;
    int sf_no;
    void *tmp_p;
    RpAtomic *atomic;
    RwTexture *old_tex;
    RwTexture *new_tex;

    for (i = 0; i < 10; i++) {
        game->face_cnt[i] = 0;
    }

    strcpy(root, "cdrom0:/chara/");

    game->not_use_hi = game->is_singles == 0;

    i = arcade_reload != 0;
    for (; i < game->plyr_num; i++) {
        cn = game->plyr[i].save.face;
        game->same_face_no[i] = game->face_cnt[cn];
        sf_no = game->same_face_no[i];
        strcpy(path, root);
        strcat(path, name[cn]);
        strcat(path, "/");
        RwImageSetPath(path);
        TEX_ReInit();
        TEX_SetPath(path);
        skip = 0;

        sex = cn == 7 || cn == 8;
        wear_tbl = game_GetWearTbl(sex);
        switch (skip) {
        case 0:
            wear = game->plyr[i].save.wear;

            sprintf(wear_mrg_fn, "%swear_l/wear%02d.mrg", root, wear);
            Cdrom_ReadMrgFile(wear_mrg_fn, 0x80000);

            for (j = 0;; j++) {
                if (!wear_tbl[j]) {
                    break;
                }
                strcpy(wear_fn, wear_tbl[j]);
                strcat(wear_fn, ".tm2");
                idx = Cdrom_GetMrgFileIdx(wear_fn);
                tbl = (char *) ((int) Cdrom_GetMrgFileTopAdr() + 16);
                tbl = &tbl[idx * 32];
                *tbl = toupper(PLYR_GetInitial(cn));
                for (k = 0; tbl[k]; k++) {
                    wear_fn[k] = tolower(tbl[k]);
                }
                if (sf_no == 0) {
                    UTL_PreLoadTim2Tex("", wear_fn, 0, 0.0f, 1);
                } else {
                    strcpy(wear_rn, wear_tbl[j]);
                    wear_rn[0] = PLYR_GetInitial(cn);
                    wear_rn[1] = sf_no + 48;
                    UTL_PreLoadTim2Tex2("", wear_rn, wear_fn, 0, 0.0f, 1);
                }
            }
            Cdrom_ReleaseMrgFile();

            strcpy(mrg_fn, path);
            strcat(mrg_fn, "tex.mrg");
            Cdrom_ReadMrgFile(mrg_fn, 0x100000);

            tex_tbl = game_GetCharaTexTbl(cn);

            for (j = 0;; j++) {
                tex_name = tex_tbl[j];
                if (!tex_name) {
                    break;
                }
                if (j > 0 || sf_no == 0) {
                    UTL_PreLoadTim2Tex("", tex_name, 0, 0.0f, 1);
                } else {
                    strcpy(str, tex_name);
                    str[1] = sf_no + 48;
                    UTL_PreLoadTim2Tex2("", str, tex_name, 0, 0.0f, 1);
                }
            }
            if (game->not_use_hi == 0) {
                for (j = 1; j < 4; j++) {
                    UTL_PreLoadTim2Tex("", wink_tbl[cn][j], 0, 0.0f, 1);
                }
            }
        }
        for (j = 0; j < 3; j++) {
            if (j == 2) {
                game->panm[i].skin[j] = NULL;
                break;
            }

            sprintf(fn, "%s%s%d.dff", path, name[cn], j != 0);
            game->panm[i].skin[j] = RhSkinAnimSkinLoad(fn);
        }
        RhSkinAnimFrameInitialize(game->panm[i].skin[0], game->bone_frame_ary[i]);

        if (sf_no > 0) {
            for (j = 0;; j++) {
                if (!wear_tbl[j]) {
                    break;
                }
                strcpy(wear_fn, wear_tbl[j]);
                wear_fn[0] = PLYR_GetInitial(cn);
                strcpy(wear_rn, wear_fn);
                wear_rn[1] = sf_no + 48;
                old_tex = Rwutl_TexDictionaryFindNamedTexture(wear_fn);
                new_tex = Rwutl_TexDictionaryFindNamedTexture(wear_rn);
                UTL_ChangeTexPtr(game->panm[i].skin[1]->atomic, old_tex, new_tex);
            }
            strcpy(str, "a_128");
            str[0] = PLYR_GetInitial(cn);
            old_tex = Rwutl_TexDictionaryFindNamedTexture(str);
            str[1] = sf_no + 48;
            new_tex = Rwutl_TexDictionaryFindNamedTexture(str);
            UTL_ChangeTexPtr(game->panm[i].skin[0]->atomic, old_tex, new_tex);
        }

        atomic = game->panm[i].skin[1]->atomic;
        if (game->not_use_hi) {
            for (j = 0; j < 2; j++) {
                game->uv_save[i][j] = NULL;
                game->tex_save[i][j] = NULL;
            }
        } else {
            MEM_SetType2(15);
            j = atomic->geometry->numVertices - 12000;
            if (j > 0) {
                for (;;) {
                }
            }
            j = atomic->geometry->matList.numMaterials - 100;
            if (j > 0) {
                for (;;) {
                }
            }
            for (j = 0; j < 2; j++) {
                game->uv_save[i][j] = MEM_Alloc(96000);
                game->tex_save[i][j] = MEM_Alloc(400);
            }

            tmp_p = game->uv_save[i][1];
            TEX_SaveUVAtomic(atomic, &tmp_p);
            tmp_p = game->tex_save[i][1];
            TEX_SaveTexAtomic(atomic, &tmp_p);
            MEM_ReturnType2();
        }

        strcpy(fn, name[cn]);
        if (sf_no == 0) {
            UTL_PreLoadTim2Tex(path, fn, 0, 0.0f, 1);
        } else {
            sprintf(str, "%s%d", fn, sf_no);
            UTL_PreLoadTim2Tex2(path, str, fn, 0, 0.0f, 1);
        }
        tc_tbl = game_GetCharaTexConvTbl(cn, sf_no);
        if (!TEX_Read(tc_tbl, 2, 1.0f)) {
            TEX_ChangeUVAtomic(atomic, tc_tbl);
            TEX_ChangeTexAtomic(atomic, tc_tbl);
        }
        Cdrom_ReleaseMrgFile();
        if (game->not_use_hi) {
            TEX_ReleaseVirtual();
        } else {
            tmp_p = game->uv_save[i][0];
            TEX_SaveUVAtomic(atomic, &tmp_p);
            tmp_p = game->tex_save[i][0];
            TEX_SaveTexAtomic(atomic, &tmp_p);
        }
        game_ReplaceWear(tc_tbl, root, wear, cn, sex, sf_no);

        game->face_cnt[cn]++;
    }
    if (game->not_use_hi) {
        i = arcade_reload != 0;
        for (; i < game->plyr_num; i++) {
            if (game->same_face_no[i] > 0) {
                continue;
            }
            tc_tbl = game_GetCharaTexConvTbl(game->plyr[i].save.face, game->same_face_no[i]);

            for (j = 0;; j++) {
                if (tc_tbl[j].mrg_name[0] == '\0') {
                    break;
                }
                if (UTL_ReleasePreLoadTexOne(tc_tbl[j].org_name) < 0) {
                    printf("Release Error : %s\n", tc_tbl[j].org_name);
                }
            }
        }
    }
}

/*
================
game_InitCharaLgt
================
*/
void game_InitCharaLgt(Game *game)
{
    int i;

    game->chara_lgt[0] = LGT_CreateAmbient(Rwutl_GetWorld());
    if (!game->chara_lgt[0]) {
        for (;;) {
        }
    }
    game->ambient_lgt = LGT_CreateAmbient(Rwutl_GetWorld());
    if (!game->ambient_lgt) {
        for (;;) {
        }
    }
    LGT_SetColor(game->ambient_lgt, 255.0f, 255.0f, 255.0f);
    for (i = 1; i < 4; i++) {
        game->chara_lgt[i] = LGT_CreateDirectional(Rwutl_GetWorld());
        if (!game->chara_lgt[i]) {
            for (;;) {
            }
        }
    }
    LGT_SetColor(game->chara_lgt[0], 0.0f, 0.0f, 0.0f);
    LGT_SetColor(game->chara_lgt[1], 0.3f, 0.3f, 0.3f);
    LGT_SetColor(game->chara_lgt[2], 0.0f, 0.0f, 0.0f);
    LGT_SetColor(game->chara_lgt[3], 0.0f, 0.0f, 0.0f);
    LGT_SetDir(game->chara_lgt[1], 0.5f, -0.5f, 1.0f);
    LGT_SetDir(game->chara_lgt[2], -0.5f, -0.5f, 1.0f);
    LGT_SetDir(game->chara_lgt[3], 0.0f, -0.3f, -1.0f);
}

/*
================
game_GetCharaLod

Returns which model a player gets: 1, the better one, near the camera and for the player whose emotion is shown. The two last
tests both give 1; there may have been a third model
================
*/
int game_GetCharaLod(Game *game, int plyr_no)
{
    float dist;
    BOOL emt_pl;
    MagVec p;

    p = game->plyr[plyr_no].p;
    dist = Magvec_GetDistance(&p, &game->cur_cam->p);
    dist *= 4.5f / game->cur_cam->fx;
    CAM_TransRWCoord(game->cur_cam, &p, &p);
    if (p.z < 0.01f) {
        dist = 999.0f;
    }
    if (!game->after_play) {
        if (dist < 12.0f) {
            return 1;
        } else {
            return 0;
        }
        return;
    }
    emt_pl = 0;
    if (game->phase == 28 && plyr_no == game->rply_plyr_no) {
        emt_pl = 1;
    }
    if (game->not_use_hi == 0) {
        if (dist < 5.0f || (dist < 10.0f && emt_pl)) {
            return 2;
        } else if (dist < 25.0f || emt_pl) {
            return 1;
        } else {
            return 0;
        }
        return;
    }
    if (dist < 20.0f || (dist < 25.0f && emt_pl)) {
        return 1;
    } else {
        return 0;
    }
}

/*
================
game_DrwPlayerPreProc

Moves a player's model to its place. A player who turns does so about the foot that is on the ground, or else about the
middle
================
*/
void game_DrwPlayerPreProc(Game *game, int plyr_no)
{
    RwFrame *frame;
    MagMtx *mtx;
    MagMtx tmp_mtx;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    RhSkinAnimSkin *skin;
    PANM *panm;
    PLYR *plyr;
    MagVec v;
    MagVec v2;    // unused
    int lod;
    float scale;

    panm = &game->panm[plyr_no];
    plyr = &game->plyr[plyr_no];
    lod = 0;
    skin = panm->skin[lod];
    frame = RpAtomicGetFrame(skin->atomic);
    if (frame) {
        mtx = RwFrameGetMatrix(frame);
        if (mtx) {
            if (PANM_CheckMtxFlg(panm, lod)) {
                Magmtx_InitMatrix(mtx);
                UTL_WorldTranslate(mtx);
                Magmtx_Translate(mtx, &plyr->p);
                if (plyr->end == 0) {
                    Magmtx_RotateY(mtx, panm->rot.cur + 180.0f);
                } else {
                    Magmtx_RotateY(mtx, panm->rot.cur);
                }
                scale = plyr->save.height / 1.85f * 1.2f;
                SET_VECTOR(&v, scale * (plyr->save.lefty ? -1.0f : 1.0f), scale, scale);
                Magmtx_ScaleV(mtx, &v);
            }
            if (!(game->pause_mode & 1)) {
                PANM_ExecTrans(panm, mtx);
                PANM_ExecRotate(panm, mtx);
            }

            RwMatrixUpdate(mtx);
            RwFrameUpdateObjects(frame);
        }
    }
}

/*
================
game_DrwPlayerShadow

The shadows are the simple models, pressed flat and pushed aside in the direction of the light. Some emotion cameras show none
================
*/
void game_DrwPlayerShadow(Game *game)
{
    RwFrame *frame;
    MagMtx *mtx;
    MagMtx tmp_mtx;
    RhSkinAnimSkin *skin;
    MagVec *v;    // unused
    int plyr_no;
    int ct;
    static RwRGBA sdw_col = { 0, 0, 0, 0 };
    static float xz_tbl[4][2] = {
        { -1.0f, 0.5f },
        { 0.5f, -0.15f },
        { -0.5f, 0.25f },
        { -0.5f, 0.25f }
    };

    if (game->cur_calg->alg_no == 45) {
        return;
    }
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *) FALSE);
    ct = game->court_type;
    sdw_col.alpha = shadow_alpha_tbl[ct];
    for (plyr_no = 0; plyr_no < game->plyr_num; plyr_no++) {
        if (!UTL_IsInScreen(&game->plyr[plyr_no].p, 2.0f)) {
            continue;
        }
        skin = game->panm[plyr_no].skin[0];
        UTL_RemoveDffTex(skin->atomic);
        UTL_AtomicColorChange(skin->atomic, &sdw_col);
        frame = RpAtomicGetFrame(skin->atomic);
        if (frame) {
            mtx = RwFrameGetMatrix(frame);
            if (mtx) {
                tmp_mtx = *mtx;

                mtx->up.x += xz_tbl[ct][0];
                mtx->up.z += xz_tbl[ct][1];
                mtx->right.y = 0.0f;
                mtx->up.y = 0.0f;
                mtx->at.y = 0.0f;
                RwMatrixUpdate(mtx);
                RwFrameUpdateObjects(frame);
                RpAtomicRender(skin->atomic);
                *mtx = tmp_mtx;
                RwMatrixUpdate(mtx);
                RwFrameUpdateObjects(frame);
            }
        }
        UTL_RecoverDffTex(skin->atomic);
        UTL_RecoverAtomicColor(skin->atomic);
    }
}

/*
================
game_DrwPlayerBlur
================
*/
void game_DrwPlayerBlur(Game *game, float k, int alpha)
{
    RwFrame *frame;
    MagMtx *mtx;
    MagMtx tmp_mtx;
    RhSkinAnimSkin *skin;
    MagVec v;
    int plyr_no;
    static RwRGBA sdw_col = { 255, 255, 255, 128 };
    RwRGBA col;
    float k2;
    float d;

    plyr_no = game->rply_plyr_no;
    skin = game->panm[plyr_no].skin[0];
    col = sdw_col;
    k2 = Magvec_GetDistance(&game->plyr[plyr_no].p, &game->cur_cam->p);
    k2 = MIN(10.0f, k2 / 10.0f);
    col.alpha = (int) (alpha * k2);
    UTL_RemoveDffTex(skin->atomic);
    UTL_AtomicColorChange(skin->atomic, &col);
    frame = RpAtomicGetFrame(skin->atomic);
    if (frame) {
        mtx = RwFrameGetMatrix(frame);
        if (mtx) {
            tmp_mtx = *mtx;

            RwV3dScale(&v, &game->plyr[plyr_no].v, 0.1f);
            d = Magvec_GetSizeVector(&v);
            if (d > 0.02f) {
                Magvec_ResizeVector(&v, &v, 0.02f);
            }
            mtx->pos.x -= v.x * k;
            mtx->pos.y -= v.y * k;
            mtx->pos.z -= v.z * k;
            RwMatrixUpdate(mtx);
            RwFrameUpdateObjects(frame);
            skin->atomic->renderCallBack(skin->atomic);
            *mtx = tmp_mtx;
            RwMatrixUpdate(mtx);
            RwFrameUpdateObjects(frame);
        }
    }
    UTL_RecoverDffTex(skin->atomic);
    UTL_RecoverAtomicColor(skin->atomic);
}

/*
================
game_GetRacketAng
================
*/
void game_GetRacketAng(MagMtx *mtx, MagVec *dst)
{
    MagMtx mtx2;

    mtx2 = *mtx;
    Magmtx_RotateY(&mtx2, 90.0f);
    Magmtx_GetMatrixAngle(&mtx2, dst);
}

/*
================
game_AdjustRacketAng
================
*/
void game_AdjustRacketAng(MagVec *r0, MagVec *r1)
{
    float *pf0;
    float *pf1;
    float f0;
    float f1;
    int i;

    pf0 = (float *) r0;
    pf1 = (float *) r1;
    for (i = 0; i < 3; i++) {
        f0 = *pf0;
        f1 = *pf1;
        if (fabsf(f0 - f1) > fabsf(f0 + 360.0f - f1)) {
            f0 += 360.0f;
        }
        if (fabsf(f1 - f0) > fabsf(f1 + 360.0f - f0)) {
            f1 += 360.0f;
        }
        *pf0++ = f0;
        *pf1++ = f1;
    }
}

/*
================
game_SetInterpMtx
================
*/
void game_SetInterpMtx(MagMtx *mtx, MagVec *p, MagVec *r0, MagVec *r1, float k)
{
    MagVec r;

    Magvec_Blend(&r, r0, r1, k);
    Magmtx_InitMatrix(mtx);
    Magmtx_Translate(mtx, p);
    Magmtx_RotateZXY(mtx, &r);
    Magmtx_RotateY(mtx, -90.0f);
}

/*
================
game_DrwRacketBlur
================
*/
void game_DrwRacketBlur(Game *game)
{
    RwFrame *frame;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    MagMtx *mtx;    // unused as well
    MagMtx mtx2[8];    // unused as well
    MagVec *p;    // unused as well
    MagVec r0;    // unused as well
    MagVec r1;    // unused as well
    MagVec v;    // unused as well
    MagVec add360;    // unused as well
    float ang;    // unused as well
    float sgn;    // unused as well
    int plyr_no;    // unused as well
    int i;    // unused as well
    static RwRGBA blur_col = { 255, 255, 255, 128 };
    RwRGBA col;    // unused as well
    RhSkinAnimSkin *animskin;    // unused as well

    return;
}

/*
================
game_SetCharaLight

Sets the lights for a player. Light 4 is for the better model only. Light 5 gives the highlights: it comes from
above the camera, and it is weaker the less the camera looks the way that light 1 shines
================
*/
void game_SetCharaLight(Game *game)
{
    static MagVec vvv = { 0.0f, 1.0f, 0.0f };    // not used
    static int bone_no = 21;    // not used
    MagMtx *mtx;
    MagMtx tmp_mtx;
    RwFrame *frame;    // unused
    MagVec v;
    MagVec v2;
    float ry;
    int alg_no;
    int old_alg_no;
    int i;
    int court;
    Calg *calg;
    RhSkinAnimSkin *animskin;
    MagVec *cv;
    static MagVec lgt_tbl[5][3] = {
        {
            { 0.7f, 0.35f, 0.3f },
            { 0.7f, 0.35f, 0.3f },
            { 0.44f, 0.35f, 0.3f }
        },
        {
            { 0.3f, 0.3f, 0.3f },
            { 0.3f, 0.3f, 0.3f },
            { 0.9f, 0.9f, 0.9f }
        },
        {
            { 0.3f, 0.3f, 0.3f },
            { 0.3f, 0.3f, 0.3f },
            { 0.9f, 0.9f, 0.9f }
        },
        {
            { 0.3f, 0.3f, 0.3f },
            { 0.3f, 0.3f, 0.3f },
            { 0.9f, 0.9f, 0.9f }
        },
        {
            { 0.3f, 0.3f, 0.3f },
            { 0.3f, 0.3f, 0.3f },
            { 0.9f, 0.9f, 0.9f }
        }
    };

    SET_VECTOR(&v2, -0.0f, 0.0f, 0.0f);

    court = game->court_type;

    cv = lgt_tbl[court];
    for (i = 0; i < 3; i++) {
        LGT_SetColor(game->chara_lgt[i + 1], cv[i].x, cv[i].y, cv[i].z);
    }
    calg = game->cur_calg;
    alg_no = calg->alg_no;
    old_alg_no = calg->old_alg_no;
    ry = UTL_Adj180(calg->cam->r.y);
    if (!game->after_play) {
        SET_VECTOR(&v, 0.5f, -0.5f, 1.0f);
        if (court == 0) {
            v.y *= 0.5f;
        }
        Magvec_RotateY(&v, &v, ry);
        LGT_SetDir(game->chara_lgt[2], v.x, v.y, v.z);

        SET_VECTOR(&v, 0.5f, -0.5f, 1.0f);
        if (court == 0) {
            v.y *= 0.5f;
        }
        Magmtx_InitMatrix(&tmp_mtx);
        Magmtx_RotateY(&tmp_mtx, ry + 120.0f + 87.0f);
        Magmtx_RotateZXY(&tmp_mtx, &game->cur_cam->r);
        Magmtx_Transform(&tmp_mtx, &v, &v);
        LGT_SetDir(game->chara_lgt[3], v.x, v.y, v.z);
    } else if (game->phase == 27) {
        SET_VECTOR(&v, -1.0f, 0.0f, 1.0f);
        LGT_SetDir(game->chara_lgt[1], v.x, v.y, v.z);

        SET_VECTOR(&v, -1.0f, 0.0f, -1.0f);
        LGT_SetDir(game->chara_lgt[2], v.x, v.y, v.z);

        SET_VECTOR(&v, 0.0f, -0.5f, fabsf(ry) < 90.0f ? 1.0f : -1.0f);
        LGT_SetDir(game->chara_lgt[3], v.x, v.y, v.z);
    } else if (game->timer < 20) {
        SET_VECTOR(&v, 0.5f, -0.5f, 1.0f);
        LGT_SetDir(game->chara_lgt[1], v.x, v.y, v.z);

        SET_VECTOR(&v, 1.0f, -0.5f, -1.0f);
        LGT_SetDir(game->chara_lgt[2], v.x, v.y, v.z);
        if (game->cur_calg->alg_no == 30) {
            if (game->plyr[game->rply_plyr_no].end == 0) {
                Magvec_RotateY(&v, &v, 180.0f);
            }
        } else if (game->cur_calg->alg_no == 5) {
            Magmtx_InitMatrix(&tmp_mtx);
            Magmtx_RotateY(&tmp_mtx, ry + 180.0f);
            Magmtx_Transform(&tmp_mtx, &v, &v);
        } else {
            animskin = game->panm[game->rply_plyr_no].skin[0];
            frame = RhSkinFrameGetFrame(animskin, bone_no);
            SET_VECTOR(&v, -0.5f, -1.0f, 0.0f);
            RwV3dTransformVectors(&v, &v, 1, RwFrameGetMatrix(frame));
            v.y = -0.5f;
            if (v.z * (fabsf(ry) < 90.0f ? 1.0f : -1.0f) < 0.0f) {
                v.x *= -1.0f;
                v.z *= -1.0f;
            }
        }
        LGT_SetDir(game->chara_lgt[3], v.x, v.y, v.z);
    }

    LGT_DisableAll();

    if (!game->after_play) {
        i = 2;
    } else {
        i = 1;
    }
    for (; i < 4; i++) {
        LGT_Enable(game->chara_lgt[i]);
    }
}

/*
================
game_DrwPlayer

Draws the players. In singles, each is drawn once more with light 5 alone, without textures, and added to the picture: the
highlights. Then come the hair and the racket in the same way
================
*/
void game_DrwPlayer(Game *game)
{
    RwFrame *frame;
    MagMtx *mtx;
    int i;
    int j;
    int lod;
    int t;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int alpha;    // unused as well
    void *tmp_p;
    RhSkinAnimSkin *skin;
    static float lgt_ang = 0.0f;

    MEM_SetType(-13);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *) rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *) rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *) FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *) TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *) TRUE);

    game_SetCharaLight(game);
    for (i = 0; i < game->plyr_num; i++) {
        lod = game->chara_lod[i];
        skin = game->panm[i].skin[lod ? 1 : 0];

        if (game->not_use_hi == 0 && lod) {
            if (lod != game->prev_lod[i]) {
                j = lod != 1;
                tmp_p = game->uv_save[i][j];
                TEX_LoadUVAtomic(skin->atomic, &tmp_p);
                tmp_p = game->tex_save[i][j];
                TEX_LoadTexAtomic(skin->atomic, &tmp_p);
                game->prev_lod[i] = lod;
            }
        }

        frame = RpAtomicGetFrame(skin->atomic);
        if (frame) {
            mtx = RwFrameGetMatrix(frame);
            if (mtx) {
                if (!UTL_IsInScreen(&game->plyr[i].p, 2.0f)) {
                    continue;
                }
                if (lod) {
                    *mtx = *RwFrameGetMatrix(RpAtomicGetFrame(game->panm[i].skin[0]->atomic));
                    RwMatrixUpdate(mtx);
                    RwFrameUpdateObjects(frame);
                }
                skin->atomic->renderCallBack(skin->atomic);
            }
        }
    }
    LGT_DisableAll();
    MEM_ReturnType();
}

/*
================
game_DrwShadow

Draws all shadows. They go only into the alpha of the picture, so that those that overlap aren't darker; then a black box
darkens the picture by that alpha
================
*/
void game_DrwShadow(Game *game)
{
    MEM_SetType(-13);
    LGT_DisableAll();
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *) TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *) FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *) TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *) rwBLENDZERO);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *) rwBLENDONE);
    Spr_DrawBoxFill(0.0f, 0.0f, 1.0f, 640.0f, 448.0f, 0, 0, 0, 0);
    game_DrwPlayerShadow(game);
    if (game->phase == 28 && game->emotion_ball_stat) {
        game_DrwBallShadow(game, (MagVec *) game->antcp_ball);
    } else if (game->phase != 28 && game->game_mode && game->ball.stat && game->ball.stat != 2) {
        game_DrwBallShadow(game, &game->ball.p);
    }
    game_DrwTrainingBallShadow(game);

    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *) rwBLENDZERO);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *) rwBLENDINVDESTALPHA);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *) TRUE);
    Spr_DrawBoxFill(0.0f, 0.0f, 1.0f, 640.0f, 448.0f, 0, 0, 0, 0);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *) FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *) TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *) TRUE);
    MEM_ReturnType();
}

/*
================
game_DrwSpecGround

A shine on the ground that depends on where the camera is. Not used
================
*/
void game_DrwSpecGround(Game *game)
{
    RwIm3DVertex v3d[4];
    MagVec p[4];
    int i;
    int col[4];
    float r;

    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *) rwSHADEMODEGOURAUD);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *) TRUE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *) rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *) rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *) FALSE);
    SET_VECTOR(&p[0], -15.0f, 0.0f, -21.0f);
    SET_VECTOR(&p[1], -15.0f, 0.0f, 21.0f);
    SET_VECTOR(&p[2], 15.0f, 0.0f, 21.0f);
    SET_VECTOR(&p[3], 15.0f, 0.0f, -21.0f);
    for (i = 0; i < 4; i++) {
        r = game->cur_cam->p.z + game->cur_cam->p.x;
        r += i * 45 + game->cur_cam->r.y * 4.0f;
        while (r >= 180.0f) {
            r -= 360.0f;
        }
        while (r < -180.0f) {
            r += 360.0f;
        }
        r = fabsf(r) / 180.0f;
        r *= r * r;
        col[i] = (int) (r * 250.0f);
        RwIm3DVertexSetRGBA(&v3d[i], col[i], col[i], col[i], 64);
    }
    for (i = 0; i < 4; i++) {
        RwV3dAdd(&p[i], &p[i], RpWorldGetOrigin(Rwutl_GetWorld()));
        RwIm3DVertexSetPos(&v3d[i], p[i].x, p[i].y, p[i].z);
    }
    if (RwIm3DTransform(v3d, 4, NULL, 0)) {
        RwIm3DRenderPrimitive(rwPRIMTYPETRIFAN);
    }
    RwIm3DEnd();

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *) TRUE);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *) rwBLENDINVSRCALPHA);
}

/*
================
game_DrwReplayBlur
================
*/
void game_DrwReplayBlur(Game *game)
{
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *) FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *) TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *) rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *) rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *) FALSE);
    if (Magvec_GetSizeVector(&game->plyr[game->rply_plyr_no].v) > 0.05f) {
        game_DrwPlayerBlur(game, 6.0f, 32);
        game_DrwPlayerBlur(game, 4.0f, 48);
        game_DrwPlayerBlur(game, 2.0f, 64);
    }
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *) TRUE);
    game_DrwRacketBlur(game);
}

/*
================
game_CaptureToRaster

Copies the picture that UTL_CaptureRawMem has fetched into cap_raster: 640 x 256 pixels, every second line, from 24 bits to 16.
Returns -1 if there is none

The original has assembly in the inner loop, too: 20 of these 29 instructions are multimedia ones, which C can't give (AGENTS.md,
R18). The instructions are the original's; how they are laid out and their comments are ours
================
*/
int game_CaptureToRaster(Game *game)
{
    register unsigned long or_data;
    register unsigned int *s32;
    register unsigned long *d64;
    register int x;
    register int y;
    void *img;

    img = UTL_CaptureChk();
    if (!img) {
        return -1;
    }
    RwRasterLock(game->cap_raster, 0, rwRASTERLOCKWRITE | rwRASTERLOCKREAD);

    or_data = 0x8000800080008000;
    d64 = (unsigned long *) game->cap_raster->cpPixels;
    s32 = img;
    y = 224;
    do {
        x = 160;
        do {
            __asm__ volatile(
                // three words are four pixels of 24 bits
                "lwu    $7, 0(%0)\n"
                "mtsab  $0, 14\n"
                "lwu    $8, 4(%0)\n"
                "lwu    $9, 8(%0)\n"
                "pextlw $6, $9, $7\n"
                "pextlw $6, $8, $6\n"
                // one pixel in each word: $6 has the first, $7, $8 and $9 have the others, shifted by 8, 16 and 24 bits
                "qfsrv  $8, $6, $0\n"
                "dsll   $7, $6, 8\n"
                "nop\n"
                "nop\n"
                "mtsab  $0, 13\n"
                "qfsrv  $9, $6, $0\n"
                "li     $4, 0x00FFFFFF\n"
                "pand   $6, $6, $4\n"
                "mtsah  $0, 6\n"
                "qfsrv  $4, $4, $0\n"
                "pand   $7, $7, $4\n"
                "qfsrv  $4, $4, $0\n"
                "pand   $8, $8, $4\n"
                "qfsrv  $4, $4, $0\n"
                "pand   $9, $9, $4\n"
                "por    $6, $6, $7\n"
                "por    $6, $6, $8\n"
                "por    $6, $6, $9\n"
                // to 5 bits a colour, and four pixels into 64 bits
                "ppac5  $6, $6\n"
                "ppach  $5, $6, $6\n"
                "por    $5, $5, %1\n"
                "sd     $5, 0(%2)\n"
                :
                : "r" (s32), "r" (or_data), "r" (d64)
                : "$4", "$5", "$6", "$7", "$8", "$9");
            d64++;
            s32 += 3;
        } while (--x);
        d64 += 96;
        s32 += 480;
    } while (--y);
    RwRasterUnlock(game->cap_raster);

    return 0;
}

/*
================
game_WinkExec

Its code can't be reached: in the release of 2001 it stands behind a `return;`, and here its message is still in the
executable. It let the man whose emotion is shown (phase 33) wink now and then: a texture of wink_tbl in each frame, shut and
open again
================
*/
void game_WinkExec(Game *game)
{
    static OneTexConv otc;
    int pl;
    int face;
    int idx;

    if (game->phase != 28) {
        return;
    }

    pl = game->rply_plyr_no;
    if (game->plyr[pl].save.face == 7 || game->plyr[pl].save.face == 8) {
        return;
    }
    if (game->wink_cnt < 0) {
        if (game->chara_lod[pl] == 2) {
            if (--game->wink_timer <= 0) {
                game->wink_cnt = 0;
            }
        }
        return;
    }
    face = game->plyr[pl].save.face;
    idx = game->wink_cnt < 4 ? game->wink_cnt : 6 - game->wink_cnt;
    strcpy(otc.src_name, wink_tbl[face][idx]);
    game->wink_cnt++;
    idx = game->wink_cnt < 4 ? game->wink_cnt : 6 - game->wink_cnt;
    idx = game->wink_cnt < 4 ? game->wink_cnt : 6 - game->wink_cnt;
    otc.dst_tex = Rwutl_TexDictionaryFindNamedTexture(wink_tbl[face][idx]);
    if (!otc.dst_tex) {
        DBG_FatalErr("tex not found.", wink_tbl[face][idx], (void *) game->wink_cnt, NULL);
    }
    TEX_ChangeOneTexAtomic(game->panm[pl].skin[1]->atomic, &otc);
    if (game->wink_cnt >= 6) {
        game->wink_cnt = -1;
        game->wink_timer = RANDOM() % 50 + 10;
    }
}

/*
================
game_WinkTerm

The same here. It gave the player the texture with open eyes back
================
*/
void game_WinkTerm(Game *game)
{
    static OneTexConv otc;
    int pl;
    int face;
    int idx;

    if (game->wink_cnt < 0) {
        return;
    }
    pl = game->rply_plyr_no;
    face = game->plyr[pl].save.face;
    idx = game->wink_cnt < 4 ? game->wink_cnt : 6 - game->wink_cnt;
    strcpy(otc.src_name, wink_tbl[face][idx]);
    otc.dst_tex = Rwutl_TexDictionaryFindNamedTexture(wink_tbl[face][0]);
    if (!otc.dst_tex) {
        DBG_FatalErr("tex not found.", wink_tbl, NULL, NULL);    // BUG: the table, not the name
    }
    TEX_ChangeOneTexAtomic(game->panm[pl].skin[1]->atomic, &otc);
    game->wink_cnt = -1;
}

/*
================
game_DelTimerSprTsk

Ends the displays that go away after a time
================
*/
void game_DelTimerSprTsk(Game *game)
{
    TSK_FuncDel(game_SprTskDispSituation);
    TSK_FuncDel(game_SprTskDispPoint);
    TSK_FuncDel(game_SprTskDispGameCount);
    TSK_FuncDel(game_SprTskDispServiceSpeed);
}

/*
================
game_SetForceLowPoly

Leaves the better model to the two players nearest to the camera. With some cameras the player
they show counts as nearer, and in doubles so does the partner
================
*/
void game_SetForceLowPoly(Game *game)
{
    float d;
    float min[2];
    int min_idx[2];
    int i;
    int j;

    min[0] = min[1] = 999.0f;
    min_idx[0] = -1;
    min_idx[0] = -1;    // BUG: probably meant for min_idx[1], which gets no value here
    for (i = 0; i < game->plyr_num; i++) {
        if (game->chara_lod[i] == 0) {
            d = 999.0f;
            continue;
        } else if (game->phase == 28 && i == game->rply_plyr_no) {
            d = 0.0f;
        } else {
            d = Magvec_GetDistance(&game->plyr[i].p, &game->cur_cam->p);
            j = game->cur_calg->alg_no;
            if (j == 11 || j == 1 || j == 6 || j == 15) {
                if (i == game->rply_plyr_no) {
                    d *= 0.3f;
                } else if (!game->is_singles) {
                    if (i == (game->rply_plyr_no ^ 1)) {
                        d *= 0.7f;
                    }
                }
            }
        }
        if (d < min[1]) {
            if (d < min[0]) {
                min[1] = min[0];
                min_idx[1] = min_idx[0];
                min[0] = d;
                min_idx[0] = i;
            } else {
                min[1] = d;
                min_idx[1] = i;
            }
        }
    }
    for (i = 0; i < game->plyr_num; i++) {
        if (game->chara_lod[i]) {
            if (i != min_idx[0] && i != min_idx[1]) {
                game->chara_lod[i] = 0;
            }
        }
    }
}

/*
================
game_DrwInGame

Draws the match. mode is 0 in play and 2 in replays and emotions, which makes no difference
================
*/
void game_DrwInGame(Game *game, int mode)
{
    int i;
    int cnt;
    int alpha;    // unused as well
    static RwUInt32 FogColor = 0xFFFFFFFF;
    static RwReal FogDensity = 0.02f;
    MagVec v;    // unused as well
    MagVec p;    // unused as well
    float k;    // unused as well
    float d;    // unused as well
    BOOL force_empty;
    static MagVec pos = { 0.0f, 3.0f, 0.0f };    // not used
    static MagVec ang = { 0.0f, 0.0f, 0.0f };    // not used

    LGT_DisableAll();

    Timer_Start(5);
    MEM_SetType(-13);
    game_DrwCourt(game);
    game_DrwTrainingBall(game);
    MEM_ReturnType();
    Timer_End(5);
    LGT_DisableAll();
    Timer_Start(6);
    force_empty = 0;

    for (i = 0; i < game->plyr_num; i++) {
        game_DrwPlayerPreProc(game, i);
    }
    for (i = 0; i < game->plyr_num; i++) {
        game->chara_lod[i] = game_GetCharaLod(game, i);
    }
    if (game->phase == 28 && game->wink_cnt >= 0) {
        game->chara_lod[game->rply_plyr_no] = 2;
    }
    for (i = cnt = 0; i < game->plyr_num; i++) {
        if (game->chara_lod[i]) {
            cnt++;
        }
    }
    if (cnt >= 3) {
        game_SetForceLowPoly(game);
    }
    for (i = 0; i < game->plyr_num; i++) {
        if (game->not_use_hi == 0 && game->chara_lod[i] && game->chara_lod[i] != game->prev_lod[i]) {
            force_empty = 1;
        }
    }
    if (force_empty) {
        RwResourcesEmptyArena();
    }
    game_DrwShadow(game);
    if (game->phase == 27 && mode == 2) {
        game_DrwReplayBlur(game);
    }
    Timer_End(6);
    Timer_Start(7);
    game_DrwPlayer(game);
    game_DrwBoy(game);
    game_DrwBoy2(game);
    game_DrwBoy3(game);
    game_DrwHead(game);
    Timer_End(7);
    i = !(game->pause_mode & 1);
    TSK_Exec(6, i);

    LGT_DisableAll();
    if (game->game_mode) {
        if (game->inchiki_ball_timer == 0) {
            if (game->phase == 28) {
                game_DrwBallForBallBoy(game, &game->ball.p, &game->ball.r, 255, 1.0f);
            } else {
                game_DrwBall(game, &game->ball.p, &game->ball.r, 255, 1.0f);
            }
        } else {
            game_DrwBall(game, (MagVec *) game->antcp_ball, &game->antcp_ball->r, 255, 1.0f);
        }
        if (game->ball.time) {
            game_DrwBallBlur(game);
        }
    }
    game_LenzFlare(game);

    if (game->phase == 28 && game->emotion_ball_stat) {
        game_DrwEmotionBall(game);
    }
    if (mode == 0 || mode == 2) {
        Spr_SetDefaultRenderState();
        Timer_Start(8);
        game_SprDispHikariEffect(game);
        i = (game->pause_mode ^ 1) & 1;
        if (!game->hide_game2d_flag) {
            game_DrwChargeBox(game);
            TSK_Exec(1, i);
        }
        TSK_Exec(2, i);
        Timer_End(8);
        Timer_Start(9);
        TSK_Exec(4, i);
        Timer_End(9);
        Timer_Start(10);
        Spr_SetDefaultRenderState();
        if (game->pause_mode == 1) {
            if (!game->hide_game2d_flag) {
                game_SprDispPauseMenu(game);
            }
        } else if (game->phase == 26 && game->next_phase < 0 && !game->hide_game2d_flag) {
            game_SprDispPoint(game);
        }

        if (game->next_phase < 0 && (game->phase == 26 || game->phase == 27 || game->phase == 28)) {
            TSK_Exec(3, 60 / MAIN_GetFPS());
        }

        Timer_End(10);
    }
}

/*
================
game_InitCam

Four views for play, one for everything else, and the one of the developers
================
*/
void game_InitCam(Game *game)
{
    Cam *cam;
    Calg *calg;
    int i;
    static int calg_no[4] = { 0, 10, -2, -3 };

    for (i = 0; i < 4; i++) {
        cam = &game->cam[i];
        calg = &game->calg[i];
        CAM_Init(cam, i);
        CAM_SetNearClip(cam, 1.0f);
        CAM_SetFarClip(cam, 120.0f);
        CALG_Init(calg, cam);
        calg->ptr[0] = game;
        calg->tgt_p = &game->ball.p;
        calg->tgt_v = &game->ball.v;
        calg->tgt_r = &game->ball.r;
        SET_VECTOR(&calg->wk_v0, 0.0f, 0.0f, 0.0f);
        SET_VECTOR(&calg->wk_v1, 0.0f, 0.0f, 0.0f);
        SET_VECTOR(&cam->p, 0.0f, 10.0f, 29.0f);
        SET_VECTOR(&cam->r, 21.0f, 180.0f, 0.0f);
        calg->next_alg_no = calg_no[i];
    }
    game_CamSetCurIdx(game, 0);
    CAM_SetCurrent(game->calg[game->cam_idx].cam);
}

/*
================
game_DrwTermDispTsk

Ends all tasks that draw
================
*/
void game_DrwTermDispTsk(Game *game)
{
    static int tsk_type[8] = { 1, 2, 3, 4, 5, 6, 7, -1 };
    int i;
    int j;

    for (i = 0;; i++) {
        j = tsk_type[i];
        if (j < 0) {
            break;
        }
        TSK_TypeDel(j);
        TSK_Exec(j, 0);
    }
}

/*
================
game_DrwTermDispCourt
================
*/
void game_DrwTermDispCourt(Game *game)
{
    GameCourtTex *ct;
    int i;
    int j;

    UTL_ReleasePrelitBuf();
    for (i = 0; i < 40; i++) {
        if (game->court_clump[i]) {
            RpClumpDestroy(game->court_clump[i]);
            game->court_clump[i] = NULL;
        }
    }
    for (i = 0; i < 2; i++) {
        for (j = 0; j < 6; j++) {
            if (game->head_clump[i][j]) {
                RpClumpDestroy(game->head_clump[i][j]);
                game->head_clump[i][j] = NULL;
            }
        }
    }
    for (i = 0; i < 3; i++) {
        RhSkinAnimSkinDestroy(game->boy_skin[i]);
    }

    ct = game_GetCourtTexTbl(game);

    for (i = 0;; i++) {
        if (!ct[i].name) {
            break;
        }
        UTL_ReleasePreLoadTexOne(ct[i].name);
    }

    for (i = 0; i < 5; i++) {
        LGT_Destroy(game->court_lgt[i]);
        game->court_lgt[i] = NULL;
    }
}

/*
================
game_DrwTermDispPlyr

arcade_cont keeps player 0
================
*/
void game_DrwTermDispPlyr(Game *game, BOOL arcade_cont)
{
    int i;
    int j;
    void *tmp_p;    // unused

    i = arcade_cont ? 1 : 0;
    for (; i < game->plyr_num; i++) {
        if (game->not_use_hi == 0) {
            tmp_p = game->uv_save[i][1];
            TEX_LoadUVAtomic(game->panm[i].skin[1]->atomic, &tmp_p);
            tmp_p = game->tex_save[i][1];
            TEX_LoadTexAtomic(game->panm[i].skin[1]->atomic, &tmp_p);
            for (j = 0; j < 2; j++) {
                MEM_Free(game->uv_save[i][j]);
                MEM_Free(game->tex_save[i][j]);
            }
        }
        for (j = 0; j < 3; j++) {
            if (game->panm[i].skin[j]) {
                RhSkinAnimSkinDestroy(game->panm[i].skin[j]);
            }
        }
    }
}

/*
================
game_DrwTermDispBall
================
*/
void game_DrwTermDispBall(Game *game)
{
    static char str[16];
    int i;
    int j;    // unused

    RpClumpDestroy(game->ball_clump[0]);
    RpClumpDestroy(game->ball_clump[1]);
    RpClumpDestroy(game->ball_blur_clump);
    RpClumpDestroy(game->ball_sdw_clump);
    RpClumpDestroy(game->lenz_clump);

    strcpy(str, "hit1");
    for (i = 0; i < 8; i++) {
        str[3] = i + 49;
        if (Spr_Delete(Spr_GetSprInfoByName(str))) {
            printf("Hit effect spr is nothing\n");
        }
        UTL_ReleasePreLoadTexOne(str);
    }
    UTL_ReleasePreLoadTexOne("lenz");
    UTL_ReleasePreLoadTexOne("ball1");
    UTL_ReleasePreLoadTexOne("mizo");

    for (j = 0; j < 5; j++) {
        for (i = 0; i < 3; i++) {
            if (!game->hikari_spr[j][i]) {
                continue;
            }
            Spr_Delete(game->hikari_spr[j][i]);
            game->hikari_spr[j][i] = NULL;
            RwTextureDestroy(game->hikari_tex[j][i]);
            game->hikari_tex[j][i] = NULL;
        }
    }

    for (j = 0; j < 5; j++) {
        if (j == 3 || j == 2) {
            continue;
        }

        for (i = 0; i < 6; i++) {
            RpClumpDestroy(game->ato_clump[j][i]);
            game->ato_clump[j][i] = NULL;
        }

        if (j == 4) {
            strcpy(str, "h2ato");
        } else if (j == 0) {
            strcpy(str, "h_ato");
        } else if (j == 1) {
            strcpy(str, "c_ato");
        }
        UTL_ReleasePreLoadTexOne(str);
    }

    for (i = 0; i < 9; i++) {
        if (game->sml_smk_clump[i]) {
            RpClumpDestroy(game->sml_smk_clump[i]);
            game->sml_smk_clump[i] = NULL;
        }
    }
    for (i = 0; i < 9; i++) {
        if (game->cly_smk_clump[i]) {
            RpClumpDestroy(game->cly_smk_clump[i]);
            game->cly_smk_clump[i] = NULL;
        }
    }
    UTL_ReleasePreLoadTexOne("cly_smk");
    for (i = 0; i < 8; i++) {
        strcpy(str, "law1");
        str[3] = i + 49;
        UTL_ReleasePreLoadTexOne(str);
        if (game->lwn_smk_clump[i]) {
            RpClumpDestroy(game->lwn_smk_clump[i]);
            game->lwn_smk_clump[i] = NULL;
        }
    }

    game->ball_clump[0] = game->ball_clump[1] = game->ball_blur_clump = game->ball_sdw_clump = game->racket_clump =
            NULL;
}

/*
================
game_DrwReleaseCharaTex

Frees a player's textures. Those of a face are freed with the first player who has it
================
*/
void game_DrwReleaseCharaTex(Game *game, int plyr_no)
{
    TexConvTbl *tc_tbl;    // unused in the original as well: the debug info and the stack frame have it
    char **tex_tbl;
    char *tex_name;
    char str[16];
    RwTexture *tex;    // unused as well
    char **wear_tbl;
    int i;    // unused as well
    int j;
    int cn;
    int cnt;    // unused as well
    int sex;

    cn = game->plyr[plyr_no].save.face;
    sex = cn == 7 || cn == 8;
    wear_tbl = game_GetWearTbl(sex);

    if (game->same_face_no[plyr_no] > 0) {
        for (j = 0;; j++) {
            if (!wear_tbl[j]) {
                break;
            }
            strcpy(str, wear_tbl[j]);
            str[0] = PLYR_GetInitial(cn);
            str[1] = game->same_face_no[plyr_no] + 48;
            if (UTL_ReleasePreLoadTexOne(str) < 0) {
                printf("wear tex release err(%s)\n", str);
            }
        }
    }

    if (game->not_use_hi == 0) {
        tex_tbl = game_GetCharaTexTbl(cn);

        for (j = 0;; j++) {
            tex_name = tex_tbl[j];
            if (!tex_name) {
                break;
            }
            strcpy(str, tex_name);
            if (game->same_face_no[plyr_no] > 0) {
                continue;
            }
            if (UTL_ReleasePreLoadTexOne(str) < 0) {
                printf("plyr tex release err(%s)\n", str);
            }
        }

        for (j = 1; j < 4; j++) {
            UTL_ReleasePreLoadTexOne(wink_tbl[cn][j]);
        }
    }

    strcpy(str, "a_128");
    str[0] = PLYR_GetInitial(cn);
    if (game->same_face_no[plyr_no] > 0) {
        str[1] = game->same_face_no[plyr_no] + '0';
    }
    if (UTL_ReleasePreLoadTexOne(str) < 0) {
        printf("low-poly tex release err(%s)\n", str);
    }

    tc_tbl = game_GetCharaTexConvTbl(cn, game->same_face_no[plyr_no]);
    if (UTL_ReleasePreLoadTexOne((char *) tc_tbl) < 0) {
        printf("plyr tex release err(%s)\n", tc_tbl);
    }
}

/*
================
game_DrwInit

Does the next step of loading: 0 for the menus only, 1 everything, 2 only the opponent (world tour), 3 the court and the
sprites, which follows 1 and 2. 5 means ready
================
*/
void game_DrwInit(Game *game)
{
    void *map;    // unused
    void *p;    // unused

    switch (game->drw_init_stat) {
    case 0:
        MEM_SetType2(36);
        Rwutl_TexDictionaryDestroy();
        Rwutl_TexDictionaryCreate();
        MEM_ReturnType2();
        game_InitCam(game);
        SkinAnimCompCacheInit();
        game->drw_init_stat = 5;
        break;
    case 1:
        game_InitCam(game);
        MEM_SetType2(1);
        game_LoadBall(game);
        game_DrwInitTrainingTgt(game);
        MEM_SetType2(2);

        Cdrom_ReadMrgFile("cdrom0:/on_game.mrg", 0x80000);
        game->on_game_tex = UTL_LoadTim2Tex("cdrom0:/", "on_game", 0, 0.0f, 1);
        Spr_SetMergeSprite(game->on_game_tex->raster, Cdrom_GetMrgFileAdr("on_game.map"));
        Cdrom_ReleaseMrgFile();
        game_SetOnGameSprPtr();

        Cdrom_ReadMrgFile("cdrom0:/advice.mrg", 0x40000);
        game->advice_tex = UTL_LoadTim2Tex("cdrom0:/", "advice", 0, 0.0f, 1);
        Spr_SetMergeSprite(game->advice_tex->raster, Cdrom_GetMrgFileAdr("advice.map"));
        Cdrom_ReleaseMrgFile();

        game->cap_spr = Spr_SetSprite(game->cap_raster, "capture");
        game->cap_spr->w = 640.0f;
        game->cap_spr->h = 224.0f;

        MEM_SetType2(5);
        game_InitCharaLgt(game);

        MEM_SetType2(4);
        game_LoadPlyr(game, 0);
        game->drw_init_stat = 3;
        MEM_ReturnType2();
        break;
    case 2:
        MEM_SetType2(4);
        game_LoadPlyr(game, 1);
        MEM_ReturnType2();
        game->drw_init_stat = 3;
        break;
    case 3:
        SkinAnimCompCacheTerm();
        SkinAnimCompCacheInit();
        MEM_SetType2(6);
        game_LoadCourt(game);
        MEM_ReturnType2();
        if (game->game_mode == 0) {
            game_InitTrainingSpr(game);
        }
        game->disp = 1;
        game->drw_init_stat = 5;
        break;
    }
}

/*
================
game_DrwTerm

Frees everything
================
*/
void game_DrwTerm(Game *game)
{
    int i;
    int j;    // unused

    game->disp = 0;
    game_DrwTermDispTsk(game);
    if (game->game_mode == 0) {
        game_TermTrainingSpr(game);
    }
    game_TermCommonParts(game);
    Spr_DeleteAll();
    LGT_DestroyAll();
    i = UTL_ReleasePreLoadTex();
    printf("remain preload tex(%d)\n", i);
    for (i = 0; i < 4; i++) {
        game->calg[i].next_alg_no = -2;
        CAM_Term(&game->cam[i]);
    }
    game->cur_calg = NULL;
    game->cur_cam = NULL;
    game_DestroyMenuMrgFile(game);
    RwResourcesEmptyArena();
    game->movie_no = 0;
    game->drw_init_stat = 0;
}

/*
================
game_DrwTermArcadeContinue

Frees the court and the opponent before the next match of the world tour
================
*/
void game_DrwTermArcadeContinue(Game *game)
{
    game->disp = 0;
    game_DrwTermDispTsk(game);
    game_DrwTermDispCourt(game);
    game_DrwTermDispPlyr(game, 1);
    game_DrwReleaseCharaTex(game, 1);
    SkinAnimCompCacheTerm();
    SkinAnimCompCacheInit();
    RwResourcesEmptyArena();
}

/*
================
game_DrwTermExbition

Frees the match: the court, the players, the ball and the displays
================
*/
void game_DrwTermExbition(Game *game)
{
    int i;

    game->disp = 0;
    game_DrwTermDispTsk(game);
    game_DrwTermDispCourt(game);
    game_DrwTermDispPlyr(game, 0);
    for (i = game->plyr_num - 1; i >= 0; i--) {
        game_DrwReleaseCharaTex(game, i);
    }
    SkinAnimCompCacheTerm();
    SkinAnimCompCacheInit();
    game_DrwTermTrainingTgt(game);
    game_DrwTermDispBall(game);
    game_DrwTermOnGameTex(game);
    RwResourcesEmptyArena();
}

/*
================
game_DrwExec

Draws one picture
================
*/
void game_DrwExec(Game *game)
{
    RpGeometry *g;    // unused
    RwReal time;    // unused
    int i;    // unused
    int cn;    // unused
    int m;    // unused
    char texname[64];    // unused
    static int arena_size = 0;

    if (game->capture_timer > 0) {
        if (!UTL_CaptureRawMem(game->cap_buf)) {
            Timer_Start(12);
            if (game_CaptureToRaster(game) < 0) {
                game->capture_timer = game->scene_change = 0;
                game_SprCSDelChangeSceneTsk();
                Timer_End(12);
                printf("Capture To Raster Failed...\n");
            } else {
                Timer_End(12);

                game->capture_timer--;
            }
        } else {
            game->capture_timer = game->scene_change = 0;
            game_SprCSDelChangeSceneTsk();
        }
    }
    if (!game->disp) {
        return;
    }
    arena_size = MAX(arena_size, RwResourcesGetArenaUsage());
    CAM_SetCurrent(game->calg[game->cam_idx].cam);
    MEM_SetType(-15);
    CAM_Clear();
    CAM_Begin();

    MEM_ReturnType();
    if (game->drw_init_stat == 5) {
        switch (game->phase) {
        case 3:
        case 5:
        case 6:
        case 7:
        case 8:
        case 9:
        case 15:
        case 20:
            Layobj_DispAll();
            Layobj_Exec();
            break;
        case 2:
            game_McDisp(game);
            break;
        case 12:
            Layobj_DispAll();
            Layobj_Exec();
            game_DispNameEntry(game);
            break;
        case 13:
            game_DispPltpDMS(game);
            break;
        case 14:
            if (game->stat >= 10 && game->stat < 20) {
                game_DispQandAResult(game);
            } else {
                game_DispQandA(game);
            }
            break;
        case 16:
            Layobj_DispAll();
            Layobj_Exec();
            break;
        case 17:
            Layobj_DispAll();
            Layobj_Exec();
            game_DispNtnltySlct(game);
            break;
        case 18:
            Layobj_DispAll();
            Layobj_Exec();
            if (game->stat >= 3 || (game->stat == 2 && game->enter_timer > 0)) {
                game_DispFormPlayer(game);
            }
            break;
        case 4:
            if (game->movie_no == 1) {
                Spr_NormSpr(Spr_GetSprInfoByName("rw1"), 0.0f, 0.0f, 0.0f, 255);
                Spr_NormSpr(Spr_GetSprInfoByName("rw2"), 512.0f, 0.0f, 0.0f, 255);
            } else if (MovieIsPlaying()) {
                MovieUpdate();
                Spr_SetDefaultRenderState();
                RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *) rwBLENDONE);
                Spr_DrawBoxFill(0.0f, 0.0f, 0.0f, 640.0f, 448.0f, 0, 0, 128, 255);
                Spr_ScaleSpr(Spr_GetSprInfoByName("movie_spr"), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f,
                        448.0f / 240.0f, 0, 255);
            }

            break;
        case 10:
            Layobj_DispAll();
            Layobj_Exec();
            if (game->stat >= 2 && game->stat < 100) {
                game_SprCharaSlctName(game);
            }
            if (game->stat == 5) {
                game_McDisp(game);
            }
            break;
        case 11:
            Layobj_DispAll();
            Layobj_Exec();
            if (game->stat >= 5 && game->stat < 99) {
                game_McDisp(game);
            }
            break;
        case 24:
        case 25:
        case 26:
            game_DrwInGame(game, 0);
            if (game->phase == 25) {
                if (game->stat == 1 || game->stat == 10) {
                    game_SprWhiteIn(game, game->timer);
                }
            } else if (!game->intro_vs_mode) {
                game_SprWhiteIn(game, 0);
            }
            game_DemoFadeOut(game);
            break;
        case 27:
        case 28:
            game_DrwInGame(game, 2);
            break;
        case 29:
            if (game->stat > 0 && game->stat < 6) {
                Layobj_DispAll();
                Layobj_Exec();
                if (game->enter_timer >= 21 && game->stat < 5) {
                    game_SprDispResult(game);
                }
            }
            break;
        case 30:
            if (game->stat >= 2) {
                Layobj_DispAll();
                Layobj_Exec();
                if ((game->stat == 2 && game->timer > 20) || (game->stat >= 3 && game->stat < 10)) {
                    game_SprDispGrowth(game);
                }

                if (game->stat == 3) {
                    Spr_NormSpr(Spr_GetSprInfoByName("keisan"), 169.0f, 198.0f, 1.0f, 255);
                }
                if (game->stat == 6) {
                    game_McDisp(game);
                }
            }
            break;
        case 31:
            if (game->stat >= 2 && game->stat < 101) {
                Layobj_DispAll();
                Layobj_Exec();
            }
            break;
        case 32:
            if (game->stat < 100) {
                game_SprDispEnding(game);
                Layobj_DispAll();
                Layobj_Exec();
            }
            break;
        }
    }

    CAM_End();

    CAM_SetCurrent(game->cur_cam);

    Timer_Start(11);
    CAM_ShowRaster();
    Timer_End(11);

    if (game->scene_change) {
        TSK_TypeDel(6);
        TSK_TypeDel(2);
        TSK_Exec(6, 0);
        TSK_Exec(2, 0);
        game_SetChangeSceneTsk(game);
        game->scene_change = 0;
    }
}
