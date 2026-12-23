// game_lcl.c -- the play itself: charging, moving, hitting, where the ball goes, faults and points
//
// Lengths are in metres and times in frames, 60 a second. docs/numbers.md has the numbers that all of game/ shares.
//
// A shot begins with a button: charge_btn 0x80 square flat, 0x40 cross slice, 0x20 circle topspin, 0x10 triangle lob.
// charge_cnt counts while it is held; 20 is a full charge, or 10 for a volley or a lob. Letting go moves the count to
// charge_cnt_rec. lock is set when the player can get to the ball and the animation takes over. swing_cnt then counts
// up from 1, and the ball is hit when it reaches impact_cnt.

// RULE-EXCEPTION: R25, the original called game_AnimGetDirect without a prototype (see game_ChkLock): it passes the stick as
// two ints. functions.h has a prototype, so the function gets another name while the headers are read
#define game_AnimGetDirect game_AnimGetDirect_with_prototype
#include "common.h"
#undef game_AnimGetDirect

static void game_LoadPowDistTbl(Game *game, PLYR *plyr);
static float game_GetMinPow(PLYR *plyr, float d, float *ang_dst);

// not used
float kk1 = 0.95f;
float kk2 = 0.025f;
float kk3 = 0.0f;
float _ofx = 0.0f;
float _ofy = 0.0f;
float _ofz = 0.0f;
static SHOT_PARAM game_shot_param[6][3] = {
    {
        { 300.0f, 10.0f, 0.6f },
        { 300.0f, 4.0f, 0.45f },
        { 1600.0f, 20.0f, 0.5f }
    },
    {
        { 0.0f, 10.0f, 0.55f },
        { 250.0f, 4.0f, 0.45f },
        { 0.0f, 0.0f, 0.4f }
    },
    {
        { 50.0f, 10.0f, 1.2f },
        { 1700.0f, 4.0f, 0.7f }
    },
    {
        { 50.0f, 0.0f, 0.85f },
        { 1700.0f, 4.0f, 0.7f },
        { 2500.0f, 20.0f, 0.65f }
    },
    {
        { 0.0f, 20.0f, 0.4f },
        { 500.0f, 10.0f, 0.4f },
        { 1500.0f, 10.0f, 0.25f }
    },
    { { 500.0f, 50.0f, 1.0f } }
};
static GameTossUpInfo game_toss_up_info[9] = {
    { 119, 59, { -0.008f, 0.109f, -0.005f } },
    { 145, 45, { -0.019f, 0.087f, -0.003f } },
    { 84, 65, { -0.001f, 0.108f, -0.01f } },
    { 99, 42, { -0.012f, 0.085f, -0.008f } },
    { 249, 51, { -0.01f, 0.097f, -0.01f } },
    { 19, 29, { -0.009f, 0.076f, -0.017f } },
    { 89, 44, { 0.002f, 0.087f, -0.01f } },
    { 159, 48, { 0.006f, 0.085f, -0.01f } },
    { 99, 15, { 0.035f, 0.009f, 0.0f } }
};
// the file of game_CdFopen and game_CdFread
static sceCdlFILE game_fp;
static sceCdRMode game_fp_mode;

/*
================
game_InitWork

Sets up what lasts for the whole run: the options, the capture buffer, the buffers for replays, the characters
================
*/
void game_InitWork(Game *game)
{
    PLYR *plyr;
    int i;
    int j;
    int k;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int sz;
    void *p;
    void *tmp1;
    void *tmp2;

    game->phase = 0;

    MEM_SetType2(12);
    game->boot = 1;
    game->movie_no = 0;

    MEM_BackwardSearchSw(0);
    tmp1 = MEM_Alloc(640);
    tmp2 = MEM_Alloc(1024);
    MEM_Free(tmp1);

    game->cap_raster = RwRasterCreate(1024, 256, 16, rwRASTERTYPETEXTURE);
    p = MEM_ReAlloc(game->cap_raster->cpPixels, 0xD2000);
    if (p != game->cap_raster->cpPixels) {
        DBG_FatalErr("capture realloc error.", p, game->cap_raster->cpPixels, NULL);
    }
    MEM_Free(tmp2);
    game->cap_raster->cpPixels = p;
    game->cap_buf = game->cap_raster->cpPixels;
    game->cap_tex = RwTextureCreate(game->cap_raster);
    RwTextureSetFilterMode(game->cap_tex, rwFILTERLINEAR);
    MEM_BackwardSearchSw(1);
    MEM_SetType2(10);

    PANM_LoadDataStart();

    game->memcard_init = 0;
    game->is_singles = 1;
    game->court_type = 0;
    game->plyr_num = 2;
    CORT_Init(game->court_type, game->is_singles);
    game->court_width = CORT_GetCourtWidth();
    game->court_length = CORT_GetCourtLength();

    game->option.change_end_sw = 0;
    game->option.stereo_mode = 1;
    game->option.advice_sw = 1;
    game->option.disp_charge_sw = 1;
    game->option.bgm_vol = 5;
    game->to_modeslct = 0;
    game->demo_flag = 0;
    game->drw_init_stat = 0;
    game->disp = 0;
    game->inchiki_specular = 0;
    game->frame_blur_sw = 0;
    game->rply_watch_ball = 0;
    game->trng_level = 0;
    game->hide_mentality_flag = 0;
    game->make_pow_tbl_sw = 0;
    game->mc_init = 0;
    game_InitEmotionAnmRecord();
    Score_InitMatch(&game->score);

    MEM_SetType2(11);
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 40; j++) {
            game->bone_frame_ary[i][j] = RwFrameCreate();
        }
    }
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 40; j++) {
            game->boy_bone_frame_ary[i][j] = RwFrameCreate();
        }
    }

    // the fixed buffer: the ball's flight ahead, then the players' replay
    p = Cdrom_GetFixedBufAdr();
    MEM_SetType2(7);
    sz = 98000;
    if (sz > 0x100000) {
        DBG_FatalErr("antcp ball buff too large!!\n", (void *) sz, (void *) 0x100000, NULL);
    }
    game->antcp_ball = p;
    p = (void *) ((int) p + ((sz + 1023) & 0xFFC00));

    MEM_SetType2(8);
    game->plyr_save_buf = MEM_Alloc(sizeof(PLYR_SAVE) * 4);
    for (i = 0; i < 4; i++) {
        game->plyr_save_buf[i].type = -1;
        game->save_seq_no_rec[i] = -1;
    }
    game->save_seq_no = 0;
    MEM_SetType2(9);

    for (i = 0; i < 4; i++) {
        plyr = &game->plyr[i];
        plyr->chara_no = plyr->save.face = i;
        plyr->save.type = 1;
        plyr->save.wear = 10;
        plyr->save.name[0] = '\0';
        plyr->save.lefty = i == 4 || i == 5;    // never: i stops at 3
        plyr->save.fore_type = plyr->save.back_type = plyr->save.weak_side_sgn = 0;
        plyr->score = &game->score;
        plyr->ball = &game->ball;
        plyr->antcp_ball = game->antcp_ball;
        game->chara_lod[i] = game->prev_lod[i] = 0;
        game->anm_stop[i] = 0;
        game->cpu_level[i] = 0;

        game->rply_anm[i] = p;
        sz = 79200;
        p = (void *) ((int) p + ((sz + 1023) & 0xFFC00));
    }
    sz = (int) p - (int) Cdrom_GetFixedBufAdr();
    if (sz > 0x100000) {
        DBG_FatalErr("fixed buff over!!\n", (void *) sz, (void *) 0x100000, NULL);
    }
    MEM_ReturnType2();
    for (i = 0; i < 4; i++) {
        game->cpu_level_rec[i] = 2;
    }
    game->dbg_csr1 = game->dbg_csr2 = game->dbg_csr3 = 0;
    game->pause_mode = 0;
    MEM_BackwardSearchSw(0);
}

/*
================
game_InitPlyr

Sets up the players for a match, with their partners, opponents, AI and animation
================
*/
void game_InitPlyr(Game *game)
{
    int i;
    int j;
    int a1;
    int a2;
    int a3;
    int a4;
    PLYR *plyr;
    PLYR_SKILL_PARAM *skill;

    Cdrom_ReadMrgFile("cdrom0:/shotpara.mrg", 0xC800);
    for (i = 0; i < game->plyr_num; i++) {
        plyr = &game->plyr[i];
        skill = &plyr->save.skill;
        PLYR_Init(plyr, game->is_singles == 0, i);
        if (game->is_singles) {
            plyr->pair = NULL;
            plyr->opp_plyr = &game->plyr[i ^ 1];
        } else {
            plyr->pair = &game->plyr[i ^ 1];
            plyr->opp_plyr = &game->plyr[(i ^ 2) & 2];
        }
        if (plyr->is_cpu) {
            if (game->game_mode == 1) {
                plyr->footwork = game->round_no * 0.08f + 0.65f;
            } else {
                plyr->footwork = game->cpu_level[i] * 0.12f + 0.65f;
            }
        }
        if (plyr->chara_no < 8) {
            game_LoadPowDistTbl(game, plyr);
        }

        for (j = 0; j < 3; j++) {
            skill->footwork[j].run_count = 0;
        }
        for (a1 = 0; a1 < 2; a1++) {
            for (a2 = 0; a2 < 2; a2++) {
                for (a3 = 0; a3 < 3; a3++) {
                    for (a4 = 0; a4 < 5; a4++) {
                        skill->stroke[a1][a2][a3][a4].total_shot_cnt = skill->stroke[a1][a2][a3][a4].success_shot_cnt =
                                0.0f;
                    }

                    for (a4 = 0; a4 < 3; a4++) {
                        skill->volley[a1][a2][a3][a4].total_shot_cnt = skill->volley[a1][a2][a3][a4].success_shot_cnt =
                                skill->serve[a1][a2][a3][a4].total_shot_cnt =
                                skill->serve[a1][a2][a3][a4].success_shot_cnt = 0.0f;
                    }
                }
            }

            for (a2 = 0; a2 < 3; a2++) {
                skill->smash[a1][a2].total_shot_cnt = skill->smash[a1][a2].success_shot_cnt = 0.0f;
            }
        }

        skill->rising_shot_count = skill->half_volley_count = skill->girigiri_count = skill->quick_response_count = 0;

        memset(&game->ai_info[i], 0, sizeof(game->ai_info[i]));
        for (j = 0; j < 4; j++) {
            game->ai_info[i].other_ai[j] = &game->ai_info[j];
        }
        Ai_Init(&game->ai_info[i], plyr);
        game->ai_info[i].level = game->cpu_level[i];

        PANM_Init(&game->panm[i], plyr, &game->ball, &game->score);
        PANM_SetPosition(&game->panm[i]);
    }
    Cdrom_ReleaseMrgFile();
}

/*
================
game_InitArcadeModeWork

The world tour: one player against the computer. A match is a single tie-break
================
*/
void game_InitArcadeModeWork(Game *game)
{
    game->score.plyr_num = game->plyr_num = 2;
    game->plyr[0].team = 0;
    game->plyr[1].team = 1;
    game->plyr[0].is_cpu = 0;
    game->plyr[1].is_cpu = 1;
    game->cpu_num = 1;
    game->plyr_ptn = 0;
    game->is_singles = 1;
    game->score.total_set = 1;
    game->score.set_compo = 0;
}

/*
================
game_InitTrainingModeWork

Sets up a singles match of player 9 against the coach, player 7
================
*/
void game_InitTrainingModeWork(Game *game)
{
    int i;

    game->score.plyr_num = game->plyr_num = 2;
    for (i = 0; i < 2; i++) {
        game->plyr[i].team = i;
        game->plyr[i].is_cpu = i;
    }
    game->cpu_num = 1;
    game->plyr_ptn = 0;
    game->is_singles = 1;
    game->score.total_set = 1;
    game->score.set_compo = 0;
    game->plyr[0].chara_no = 0;
    game->plyr[1].chara_no = 1;
    game->court_type = 4;
    for (i = 0; i < 2; i++) {
        game->plyr[i].save.face = game->plyr[i].chara_no;
    }
    game->trng_tgt_no = 0;
    game->trng_hit_num = 0;
}

/*
================
game_InitTrainingPlyrPos
================
*/
void game_InitTrainingPlyrPos(Game *game)
{
    SET_VECTOR(&game->plyr[0].p, 0.0f, 0.0f, 11.885f + 1.0f);
    SET_VECTOR(&game->plyr[1].p, 2.0f, 0.0f, -11.885f + 1.0f);
}

/*
================
game_GetSpinType

Returns 0 flat, 1 slice or 2 topspin for a button. A smash has no topspin
================
*/
int game_GetSpinType(int btn, int shot_type)
{
    int spin_type;

    if (btn & 0x80) {    // square
        spin_type = 0;
    } else if (btn & 0x40) {    // cross
        spin_type = 1;
    } else {
        spin_type = 2;
    }
    if (shot_type == 2 && spin_type == 2) {
        spin_type = 0;
    }
    return spin_type;
}

/*
================
game_SetServiceTgtBase

The middle of the box that the service has to go into. The left stick only turns the ball's direction later on
================
*/
void game_SetServiceTgtBase(Game *game, PLYR *plyr, MagVec *dst)
{
    float x;
    float z;

    x = 4.115f / 2.0f;
    if (!plyr->drop_shot) {
        if (plyr->spin_type == 2) {
            z = 4.4f;
        } else {
            z = 4.8f;
        }
    } else {
        z = 3.2f;
    }
    if (!((game->score.point[0] + game->score.point[1] + plyr->end) & 1)) {
        x *= -1.0f;
    }
    z *= -END_SIGN(plyr);
    dst->x = x;
    dst->y = 0.0f;
    dst->z = z;
}

/*
================
game_SetTgtPos

Turns the left stick into the place where a person's shot should come down: left and right across the court, up and down
from just behind the net to just inside the baseline. How near the net it may be depends on the shot. A slice that is
aimed in front of the service line becomes a drop shot.

In the release of 2001 the block is the else of an `if (0)`. The code switched off there chose between a few fixed places by the
direction of the stick, and used aax, width and len. Nothing here shows whether it is still there
================
*/
void game_SetTgtPos(Game *game, PLYR *plyr)
{
    Ipt *ipt;
    int aax;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int ax;
    int ay;
    float ang;
    float r;
    float width;
    float len;

    if (plyr->is_cpu) {
        return;
    }
    plyr->tgt.y = 0.0f;
    ipt = &game->pad[plyr->no];
    if (plyr->stat == 1) {    // serving
        game_SetServiceTgtBase(game, plyr, &plyr->tgt);
        game->service_ax = ipt->ax;
        game->service_ay = ipt->ay;
    } else {
        plyr->drop_shot = 0;

        width = game->court_width / 2.0f;
        len = 11.885f;
        ax = ipt->ax;
        ay = ipt->ay * (plyr->end == 0 ? -1 : 1);
        ang = RAD2DEG(atan2f(ax, ay));
        r = sqrtf(ax * ax + ay * ay);
        if (fabsf(ang) < 60.0f && r > 64.0f) {
            plyr->tgt.z = len - 0.75f;
        } else if (fabsf(ang) < 120.0f || r <= 64.0f) {
            if (plyr->spin_type == 2) {
                plyr->tgt.z = 6.9f;
            } else {
                plyr->tgt.z = len - 3.5f;
            }
        } else {
            if (plyr->shot_type == 2) {
                plyr->tgt.z = 5.0f;
            } else if (plyr->spin_type == 2) {
                plyr->tgt.z = MAX(8.0f, fabsf(plyr->p.z)) / 8.0f + 3.0f;
            } else if (plyr->spin_type == 0) {
                plyr->tgt.z = 5.0f;
            } else {
                plyr->tgt.z = MAX(8.0f, fabsf(plyr->p.z)) / 8.0f + 1.5f;
                plyr->drop_shot = 1;
            }
        }
        aax = ipt->ax < 0 ? -ipt->ax : ipt->ax;
        if ((fabsf(ang) > 40.0f && fabsf(ang) < 140.0f && r > 96.0f) || aax >= 111) {
            if (fabsf(plyr->p.z) < 5.4f) {
                plyr->tgt.x = width - 0.3f;
            } else {
                plyr->tgt.x = width - 0.5f;
            }
            if (plyr->drop_shot) {
                plyr->tgt.x *= 0.95f;
            }
        } else if (aax >= 49) {
            plyr->tgt.x = 2.0f;
            if (!game->is_singles) {
                plyr->tgt.x *= (4.115f + 1.37f) / 4.115f;
            }
        } else {
            plyr->tgt.x = 0.0f;
        }
        if (ipt->ax < 0) {
            plyr->tgt.x *= -1.0f;
        }
        plyr->tgt.z *= plyr->end == 0 ? -1.0f : 1.0f;
    }
}

/*
================
game_GetCrossIdx

Returns 0 for a straight shot, 1 for one across the court and 2 for one the other way (strg, crss, rvcr)
================
*/
int game_GetCrossIdx(float r, float k)
{
    if (r > k) {
        return 1;
    } else if (-k > r) {
        return 2;
    } else {
        return 0;
    }
}

/*
================
game_GetSkill

Finds the player's record for the shot that is coming, by the angle to the target, and copies it to limit_skill. For the
character that the user has made, the copy is held below the values of the character it plays like, by its level.
The string tables name the four indexes. Nothing prints them any more
================
*/
PLYR_SHOT_PARAM *game_GetSkill(Game *game, PLYR *plyr)
{
    BALL *ball;
    float k;
    float ang;
    int a1;
    int a2;
    int a3;
    int a4;
    int a5;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    MagVec v;
    static char *shot1[] = { "fore", "back" };
    static char *strk2[] = { "rtrn", "rlly" };
    static char *shot3[3] = { "strg", "crss", "rvcr" };
    static char *strk4[5] = { "flat", "slic", "spin", "drop", "lobs" };
    static char *vlly2[] = { "frst", "othr" };
    static char *vlly4[3] = { "nrml", "drop", "lobs" };

    ball = &game->ball;

    RwV3dSub(&v, &plyr->tgt, &ball->p);
    if (plyr->end) {
        v.x *= -1.0f;
        v.z *= -1.0f;
    }
    ang = RAD2DEG(atan2f(-v.x, -v.z)) * plyr->fore_sgn * (plyr->save.lefty ? -1.0f : 1.0f);
    a1 = plyr->fore_sgn < 1;

    switch (plyr->shot_type) {
    case 0:
    case 1:
        if (plyr->shot_type == 0) {
            a2 = game->shot_cnt == 1 ? 0 : 1;
        } else {
            if (game->plyr_1st_volley_flag[plyr->no]) {
                a2 = 1;
            } else {
                a2 = 0;
            }
        }
        k = plyr->shot_type == 0 ? 10.0f : 15.0f;
        a3 = game_GetCrossIdx(ang, k);
        a4 = plyr->spin_type;
        if (plyr->shot_type == 0) {
            if (plyr->drop_shot) {
                a4 = 3;
            } else if (plyr->lob_shot) {
                a4 = 4;
            }
            printf("      --- SHOT stroke (%s.%s.%s.%s) ang(%f)\n", shot1[a1], strk2[a2], shot3[a3], strk4[a4], ang);
            return &plyr->save.skill.stroke[a1][a2][a3][a4];
        } else {
            if (plyr->drop_shot) {
                a4 = 1;
            } else if (plyr->lob_shot) {
                a4 = 2;
            } else {
                a4 = 0;
            }
            printf("      --- SHOT volley (%s.%s.%s.%s) ang(%f)\n", shot1[a1], vlly2[a2], shot3[a3], vlly4[a4], ang);
            return &plyr->save.skill.volley[a1][a2][a3][a4];
        }
        // fall through
    case 2:
        a2 = game_GetCrossIdx(ang, 30.0f);
        return &plyr->save.skill.smash[a1][a2];
    case 3:
        a1 = ang < 0.0f ? 0 : 1;
        a2 = game->score.second_service ? 1 : 0;
        ang = game->service_ax;
        if (plyr->end) {
            ang *= -1.0f;
        }
        a3 = game_GetCrossIdx(ang, 16.0f);
        a4 = plyr->spin_type;
        return &plyr->save.skill.serve[a1][a2][a3][a4];
        break;
    }
    return NULL;
}

/*
================
game_SetImpact

The ball is hit. Decides where it is meant to go, how fast, with which spin and how badly it goes wrong, and then
works out its whole flight into game->antcp_ball, one BALL for each frame.

miss says what made the shot harder: 1 a volley from far back, 2 a ball that has only just bounced, 3 little time
since the opponent's shot, 4 a fast ball, 5 a ball that was hard to reach. miss_d, 0 to 1, says how much, and takes
power away. miss_rx and miss_ry are the angles by which the ball leaves its course
================
*/
void game_SetImpact(Game *game, PLYR *plyr)
{
    static PLYR_SHOT_PARAM under_sv_skill_param = { 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0, 0 };
    MagVec v;
    MagVec v2;
    MagVec a;
    MagVec min_v;
    MagVec min_p;
    MagVec tgt;
    MagVec tgt0;
    float r;
    float r2;
    float rx;
    float rx2;
    float rx3;
    float ry;
    float d;
    float d2;
    float min_d;
    float max_cnt;
    float pow_rate;
    float k;
    float k2;
    float t;
    float t2;
    float f;
    float f2;
    float f3;
    float max;
    float pow_base;
    float spd;
    float h;
    float h2;    // unused as well
    float x;
    float y;
    float z;
    float chk_net_ofst;
    float miss_d;
    float miss_rx;
    float miss_ry;
    float accu;
    float conc_k;
    float xz_spd;    // unused as well
    int try_cnt;
    int i;
    int pre_bound;    // unused as well
    int miss;
    int shot_dist;
    int passing;
    int handi;
    int cpu_level;
    BOOL limitter;
    BOOL chain_volley;
    BOOL far_shot;
    BOOL force_single_hand;
    BOOL change_volley;
    BALL *ball;
    BALL *ball0;
    BALL old_ball;
    SHOT_PARAM *base_param;
    PLYR_SHOT_PARAM *skill_param;
    PANM *panm;

    if (plyr->is_cpu) {
        cpu_level = game->ai_info[plyr->no].level;
    } else {
        cpu_level = 0;
    }
    panm = &game->panm[plyr->no];
    old_ball = game->old_ball;
    spd = Magvec_GetSizeVectorXZ(&old_ball.v);
    change_volley = 0;
    if (plyr->charge_cnt > 0) {
        plyr->charge_cnt_rec = plyr->charge_cnt;
        plyr->charge_cnt = 0;
    }
    if (plyr->shot_type == 2) {
        plyr->lob_shot = plyr->drop_shot = 0;
    }
    if (panm->shot.change_volley) {
        if (game->shot_cnt == 1) {
            if (plyr->spin_type == 2) {
                change_volley = 1;
            }
        } else {
            if (plyr->spin_type != 1) {
                change_volley = 1;
            }
        }
    } else if (plyr->shot_type == 2) {
        if (plyr->spin_type == 2 || (plyr->spin_type == 1 && plyr->fore_sgn < 0)) {
            plyr->spin_type = 0;
        }
    } else if (panm->shot.special) {
        plyr->spin_type = 0;
    }
    if (change_volley) {
        plyr->shot_type = 1;
        plyr->spin_type = 0;
    }
    if (plyr->shot_type == 1 && plyr->spin_type == 2) {
        chain_volley = 1;
    } else {
        chain_volley = 0;
    }
    far_shot = 0;

    shot_dist = panm->shot.level;
    if (shot_dist >= 3) {
        if (plyr->spin_type == 2) {
            far_shot = 1;
        }
    }
    if (far_shot && plyr->fore_sgn < 0 && plyr->spin_type != 1 && plyr->save.back_type == 0) {
        force_single_hand = 1;
    } else {
        force_single_hand = 0;
    }

    i = (int) (plyr->concentration * 2.5f);
    i = MAX(0, MIN(2, i));
    if (i == 0) {
        conc_k = 3.0f;
    } else if (i == 1) {
        conc_k = 1.0f;
    } else {
        conc_k = 0.25f;
    }

    miss_rx = miss_ry = 0.0f;
    miss = 0;
    miss_d = 0.0f;
    if (plyr->shot_type != 3 && plyr->shot_type != 2) {
        if (old_ball.bound_cnt == 0) {
            f = 7.4f;
            if (fabsf(plyr->p.z) > f) {
                miss_d = MIN(1.0f, (fabsf(plyr->p.z) - f) * 2.0f / 11.885f);
                f = MIN(1.0f, spd / 0.4f);
                miss_d *= f;
                miss = 1;
            }
        } else if (!plyr->lob_shot) {
            t = old_ball.time - old_ball.drop_time;
            if (change_volley) {
                f = plyr->save.skill.half_volley;
            } else {
                f = plyr->save.skill.rising_shot;
            }
            if (old_ball.shot_type == 3) {
                t2 = 30.0f - f * 5.0f;
                y = plyr->save.height * (1.2f - f * 0.3f);
                f = old_ball.v.y - 0.01f;
            } else {
                t2 = 20.0f - f * 5.0f;
                y = plyr->save.height * (1.0f - f * 0.3f);
                f = old_ball.v.y - 0.02f;
            }
            rx = RAD2DEG(atan2f(MAX(0.0f, f), MAX(0.0001f, spd)));

            if (old_ball.p.y < y && t >= 0.0f && t < t2 && rx > 5.0f) {
                f = MIN(20.0f, rx) / 60.0f;
                d = (f + 0.5f) * (t2 + 5.0f - t) / t2;
                miss = 2;
            }
            if (miss) {
                if (change_volley) {
                    d /= plyr->save.skill.half_volley * 2.0f;
                } else {
                    d /= plyr->save.skill.rising_shot * 2.0f;
                }
                if (plyr->spin_type == 1) {
                    miss_d *= 0.5f;    // BUG: lost in the next line. Probably d
                }
                miss_d = MIN(1.0f, d);
                printf("rising_miss_d = %f\n", miss_d);
            }
        }

        if (old_ball.shot_type == 3) {
            t = 30 - old_ball.time;
        } else {
            t = 40 - old_ball.time;
        }
        if (game->powerful_shot && fabsf(plyr->p.z) < 7.4f) {
            t += 5.0f;
        }
        if (plyr->is_cpu) {
            t -= cpu_level * 4;
        }

        if (t > 5.0f) {
            t = MIN(20.0f, t - 5.0f) / 20.0f;
            if (old_ball.bound_cnt == 0) {
                miss_rx = RANDOM() % 200 * 0.1f;
            } else {
                miss_rx = RANDOM() % 200 * 0.1f;
            }
            miss_rx *= -t;
            miss_ry = (RANDOM() % 100 - 50) * 0.2f * t;
            if (miss == 0) {
                miss_d = t;
                miss = 3;
            }
        }
        f = Magvec_GetSizeVectorXZ(&old_ball.v);
        if (plyr->shot_type == 0) {
            if (plyr->spin_type == 1 || plyr->charge_cnt_rec < 10.0f) {
                f -= 0.8f;
            } else {
                f -= 0.4f;
            }
        } else {
            f -= 0.4f;
        }
        if (f > 0.0f) {
            max = 0.8f;
            f = MIN(f, max) / max;
            if (miss == 3) {
                miss_rx *= f + 1.0f;
                miss_ry *= f + 1.0f;
                miss_d = MAX(miss_d, f);
            } else {
                miss_rx = (RANDOM() % 200 - 100) * 0.01f * f * 4.0f;
                miss_ry = (RANDOM() % 200 - 100) * 0.01f * f * 4.0f;
                if (miss == 0) {
                    miss_d = f;
                    miss = 4;
                }
            }
        } else if (far_shot && (!plyr->is_cpu || cpu_level < 3)) {
            if (miss == 3) {
                miss_rx *= 2.0f;
                miss_ry *= 2.0f;
            } else {
                miss_ry = (RANDOM() % 200 - 100) * 0.03f;
                if (miss == 0) {
                    miss_d = 0.2f;
                    miss = 5;
                }
            }
        }
    }

    if (plyr->shot_type == 3) {
        if (plyr->is_cpu) {
            tgt.x = game->ai_info[plyr->no].tgt_x * (plyr->end ? -1.0f : 1.0f);
            tgt.z = -fabsf(game->ai_info[plyr->no].tgt_z) * (plyr->end ? -1.0f : 1.0f);
        } else {
            game_SetServiceTgtBase(game, plyr, &tgt);
        }
    } else {
        if (plyr->is_cpu) {
            tgt.x = game->ai_info[plyr->no].tgt_x * (plyr->end ? -1.0f : 1.0f);
            tgt.z = -fabsf(game->ai_info[plyr->no].tgt_z) * (plyr->end ? -1.0f : 1.0f);
        } else {
            tgt = plyr->tgt;
        }
        if (plyr->lob_shot) {
            if (fabsf(plyr->p.z) < 11.885f) {
                tgt.z = plyr->end == 0 ? -(11.885f - 0.15f) : 11.885f - 0.15f;
            } else {
                tgt.z = plyr->end == 0 ? -11.835f : 11.835f;
            }
        }
    }
    tgt.y = 0.0f;
    if (miss) {
        if (!plyr->lob_shot || old_ball.bound_cnt == 0) {
            f = 1.2f;
            d = 5.4f;
            f = (fabsf(tgt.z) - d) * (f - MIN(1.0f, miss_d * conc_k)) / f + d;
            tgt.z = f * SIGN(tgt.z);
        }
    }
    RwV3dSub(&v, &tgt, &game->ball.p);
    d = Magvec_GetSizeVectorXZ(&v);

    plyr->tgt = tgt;
    Magvec_NormalVector(&v, &v);

    if (plyr->spin_type == 1) {
        if (plyr->shot_type == 2 || plyr->shot_type == 3) {
            SET_VECTOR(&a, 0.0f, 1.0f, 0.0f);
        } else {
            SET_VECTOR(&a, 1.0f, 0.0f, 0.0f);
        }
    } else {
        if (plyr->shot_type == 3 && plyr->spin_type == 2) {
            if (plyr->drop_shot) {
                SET_VECTOR(&a, 0.3f, -1.0f, 0.0f);
            } else {
                SET_VECTOR(&a, -1.0f, 0.3f, -0.2f);
            }
            Magvec_NormalVector(&a, &a);
        } else {
            SET_VECTOR(&a, -1.0f, 0.0f, 0.0f);
        }
    }
    a.y *= HAND_SIGN(plyr);
    a.z *= HAND_SIGN(plyr);
    if (plyr->lob_shot) {
        base_param = game_shot_param[5];
    } else if (plyr->drop_shot && (plyr->shot_type == 0 || plyr->shot_type == 3)) {
        base_param = &game_shot_param[4][plyr->spin_type];
    } else {
        base_param = &game_shot_param[plyr->shot_type][plyr->spin_type];
    }
    rx = base_param->rx;
    r = RAD2DEG(atan2f(-v.x, -v.z));
    Magvec_RotateY(&game->ball.axis, &a, r);
    Magvec_NormalVector(&game->ball.axis, &game->ball.axis);
    if (plyr->drop_shot && plyr->shot_type == 3) {
        skill_param = &under_sv_skill_param;
    } else {
        skill_param = game_GetSkill(game, plyr);
    }
    accu = skill_param->accuracy;
    game->ball.rs = base_param->rs * skill_param->spin;
    if (game->ball.rs == 0.0f) {
        game->ball.rs = (RANDOM() % 500 + 500) / 100.0f;
    }
    if (plyr->spin_type == 2 && old_ball.slip && old_ball.time - old_ball.drop_time < 15) {
        game->ball.rs *= 0.5f;
    }

    k = plyr->shot_type == 1 || plyr->lob_shot ? 0.5f : 1.0f;
    if (plyr->is_cpu) {
        plyr->charge_cnt_rec = (int) (plyr->charge_cnt_rec * k);
    }
    max_cnt = k * 20.0f;
    game->powerful_shot = 0;
    f = 1.0f;
    if (miss) {
        f = (1.0f - miss_d) * 0.8f + 0.2f;
    } else if (!change_volley && !force_single_hand && plyr->charge_cnt_rec >= max_cnt) {
        if (plyr->shot_type == 0) {
            h = plyr->save.height * 1.2f * 0.4f;
        } else {
            h = plyr->save.height * 1.2f * 0.7f;
        }
        if ((shot_dist == 0 && plyr->shot_type == 0 && !plyr->pass_by_lob) || (shot_dist < 3 && plyr->shot_type == 1)) {
            if (plyr->spin_type == 0 && game->ball.p.y > h) {
                if (game->ball.p.y > h * 1.3f) {
                    f *= 1.8f;
                } else {
                    f *= 1.5f;
                }
                game->powerful_shot = 1;
                game->ball.rs += 350.0f;
            } else if (plyr->spin_type == 2 && plyr->shot_type == 0 && !plyr->lob_shot && fabsf(tgt.z) < 7.4f
                    && (!game->is_singles || fabsf(plyr->opp_plyr->p.z) < 7.4f)) {
                if (fabsf(plyr->p.z) < 8.4f) {
                    if (game->is_singles) {
                        f *= 3.0f;
                        game->ball.rs += 3500.0f;
                    } else {
                        f *= 1.5f;
                        game->ball.rs += 1500.0f;
                    }
                    game->powerful_shot = 1;
                } else {
                    f *= 1.5f;
                    game->powerful_shot = 1;
                    if (fabsf(tgt.z) < 6.4f) {
                        game->ball.rs += 1500.0f;
                    } else {
                        game->ball.rs += 500.0f;
                    }
                }
            }
            if (game->powerful_shot) {
                tgt.x *= 0.98f;
                plyr->tgt = tgt;
            }
        }
    }

    if (plyr->lob_shot && old_ball.bound_cnt > 0) {
        f = 1.0f;
    }

    plyr->charge_cnt_rec = MIN((int) (f * max_cnt), plyr->charge_cnt_rec);
    switch (plyr->lob_shot) {
    case 0:
        if (shot_dist >= 3 && plyr->shot_type == 1) {
            if (!plyr->is_cpu || cpu_level < 4) {
                plyr->charge_cnt_rec = (int) (max_cnt * 0.3f);
            }
        } else if (plyr->shot_type == 3) {
            if (plyr->drop_shot) {
                plyr->charge_cnt_rec = (int) max_cnt;
            }
        } else if (plyr->drop_shot) {
            plyr->charge_cnt_rec = MAX(3, plyr->charge_cnt_rec);
            if (miss == 4) {
                f = plyr->charge_cnt_rec + miss_d * max_cnt * 0.5f;
                plyr->charge_cnt_rec = (int) MIN(max_cnt, f);
            }
        } else {
            if (plyr->spin_type == 1 && plyr->shot_type == 0) {
                plyr->charge_cnt_rec = MAX(8, plyr->charge_cnt_rec);
            } else {
                plyr->charge_cnt_rec = MAX(3, plyr->charge_cnt_rec);
            }
            if (plyr->shot_type == 0) {
                h = plyr->save.height * 1.2f;
                if (plyr->fore_sgn < 0 && plyr->spin_type == 0 && plyr->save.back_type == 1) {
                    h *= 0.7f;
                }
                if (game->ball.p.y > h) {
                    plyr->charge_cnt_rec = MIN((int) (max_cnt * 0.7f), plyr->charge_cnt_rec);
                }
            }
        }
    }

    limitter = 0;
    if (plyr->shot_type == 1) {
        limitter = 1;
    } else if (fabsf(plyr->p.z) < 9.4f) {
        limitter = 1;
    }
    if (plyr->lob_shot || plyr->drop_shot) {
        limitter = 0;
    }

    if (limitter) {
        h2 = 1.0f - accu;
        h = (1.067f - game->ball.p.y) * 1.5f;
        if (plyr->spin_type == 1) {
            h += 0.15f;
        }
        if (miss == 1) {
            h += 0.35f;
            if (plyr->spin_type == 0) {
                h += h2 * 2.0f + 0.55f;
            }
        }
        h += h2;

        if (plyr->shot_type == 1) {
            f = plyr->spin_type == 0 ? 0.15f : 0.3f;
        } else {
            f = 0.15f;
        }
        k2 = plyr->charge_cnt_rec / max_cnt;
        if (h > 0.0f && k2 > f) {
            rx3 = RAD2DEG(atan2f(h, fabsf(game->ball.p.z)));
            rx2 = MIN(15.0f, rx3) / 15.0f;
            f2 = 1.0f - (1.0f - f) * rx2;
            f3 = f2 + (k2 - f2) * 0.25f;
            plyr->charge_cnt_rec = (int) (max_cnt * f3);
        }
    }

    if (change_volley) {
        plyr->charge_cnt_rec = (int) MIN(max_cnt * 0.25f, plyr->charge_cnt_rec);
    } else if (force_single_hand) {
        plyr->charge_cnt_rec = (int) MIN(max_cnt * 0.6f, plyr->charge_cnt_rec);
    }

    d2 = d / game->court_length;
    pow_rate = plyr->charge_cnt_rec / max_cnt;
    game->ball.rs *= sqrtf(pow_rate);
    if (plyr->shot_type == 2) {
        z = MIN(0.1f, sqrtf(d2) * 0.1f) + 0.9f;
        plyr->power = MIN(1.0f, z * 0.7f + pow_rate * 0.3f);
    } else if (plyr->shot_type == 3) {
        plyr->power = pow_rate * 0.6f + 0.6f - RANDOM() % 300 / 10000.0f;
    } else {
        pow_base = game_GetMinPow(plyr, d, &rx);
        if (plyr->drop_shot) {
            plyr->power = MIN(1.0f, pow_base * (pow_rate * 0.2f + 0.9f));
        } else if (plyr->lob_shot) {
            if (plyr->shot_type == 0) {
                plyr->power = pow_base * 1.2f;
            } else {
                plyr->power = pow_base * 1.1f;
            }
            rx = 45.0f;
        } else {
            if (plyr->shot_type == 0) {
                plyr->power = MIN(2.0f, pow_base + (1.0f - pow_base) * pow_rate);
            } else {
                plyr->power = MIN(2.0f, pow_base * (pow_rate + 0.9f));
            }
            if (game->powerful_shot == 0) {
                plyr->power = MIN(1.0f, plyr->power);
            }
        }
        if (game->is_singles && !plyr->drop_shot && !plyr->is_cpu && (plyr->shot_type == 1 || plyr->shot_type == 0)) {
            // counts for game_CheckAdvice
            passing = 0;
            if (fabsf(plyr->p.z) > 6.4f && fabsf(plyr->opp_plyr->p.z) < 6.4f) {
                if (!plyr->lob_shot) {
                    passing = 1;
                }
            }

            if (plyr->lob_shot) {
                game->advice.lob_shot_cnt++;
            } else if (passing) {
                game->advice.passing_shot_cnt++;
            } else {
                if (plyr->charge_cnt_rec < max_cnt / 3.0f) {
                    if (change_volley) {
                        game->advice.late_shot_cnt++;
                        game->advice.enable_sw |= 4;
                    } else {
                        game->advice.weak_shot_cnt++;
                        game->advice.enable_sw |= 0x100;
                    }
                }
                if (tgt.x == 0.0f) {
                    game->advice.center_shot_cnt++;
                    game->advice.enable_sw |= 8;
                }
                if (miss == 4 && plyr->charge_cnt_rec > max_cnt / 2.0f && miss_d > 0.3f) {
                    game->advice.fast_hardhit_cnt++;
                    game->advice.enable_sw |= 0x40;
                } else if (miss == 2 && miss_d > 0.6f) {
                    game->advice.rising_shot_cnt++;
                    game->advice.enable_sw |= 0x80;
                } else if (miss == 1 && miss_d > 0.2f) {
                    game->advice.long_volley_cnt++;
                    game->advice.enable_sw |= 0x200;
                }
                if (plyr->shot_type == 1) {
                    game->advice.volley_cnt++;
                } else if (plyr->shot_type == 0) {
                    game->advice.stroke_cnt++;
                }
            }
        }
    }
    f = sqrtf(skill_param->speed);
    if (plyr->shot_type == 0 && plyr->spin_type) {
        f = sqrtf(f);
    }
    Magvec_ResizeVector(&v, &v, plyr->power * base_param->pow * f);

    Magvec_RotateY(&v, &v, -r);
    Magvec_VectorRotateX(&v, &v, rx);
    Magvec_RotateY(&game->ball.v, &v, r);
    BALL_InitShot(&game->ball);
    game->ball.grav_k = plyr->lob_shot ? 1.1f : 1.0f;
    game->ball.time = 0;
    game->ball.bound_in = 0;
    game->ball.let = 0;
    game->ball.slip = 0;
    game->ball.spin_type = plyr->spin_type;
    game->ball.shot_type = plyr->shot_type;
    SET_VECTOR(&game->ball.top_p, 0.0f, 0.0f, 0.0f);
    if (game->ball.stat == 2) {
        game->ball.stat = 3;
    } else {
        game->ball.stat = 4;
    }

    // tries out the vertical angle until the ball comes down at the target and clears the net by chk_net_ofst. k says
    // how many metres a degree makes; for a lob a greater angle makes it shorter
    if (plyr->lob_shot) {
        k = -1.0f;
    } else {
        k = 2.0f;
    }
    rx = 0.0f;
    min_d = -1.0f;

    if (game->powerful_shot) {
        chk_net_ofst = 0.03f;
    } else if (miss == 1) {
        f = fabsf(plyr->p.z) - 7.9f;
        f = MAX(0.0f, MIN(0.7f, f * 0.4f));
        chk_net_ofst = f + 0.7f - accu * 0.7f;
    } else if (plyr->drop_shot) {
        if (fabsf(plyr->p.z) > 6.4f || plyr->shot_type == 0) {
            chk_net_ofst = 0.7f;
        } else {
            chk_net_ofst = 0.5f;
        }
        if (plyr->is_cpu) {
            chk_net_ofst = 1.0f;
        }
        chk_net_ofst -= accu * 0.2f;
    } else if (plyr->shot_type == 0 && fabsf(plyr->p.z) < 6.4f) {
        chk_net_ofst = 0.05f;
    } else if (plyr->lob_shot) {
        chk_net_ofst = fabsf(plyr->p.z - 0.5f) / 5.0f;
    } else if (plyr->shot_type == 0 && plyr->spin_type == 0) {
        f = skill_param->speed;
        chk_net_ofst = 0.2f - f * 0.1f;
    } else if (plyr->shot_type == 1) {
        chk_net_ofst = 0.25f - accu * 0.2f;
    } else {
        chk_net_ofst = 0.05f;
    }
    if (plyr->is_cpu && cpu_level >= 3) {
        chk_net_ofst *= 0.5f;
    } else if (miss) {
        chk_net_ofst += miss_d * 0.2f;
    }
    if (old_ball.p.y < 1.067f + 0.3f && fabsf(old_ball.p.z) < 1.0f && !plyr->drop_shot) {
        chk_net_ofst = MIN(chk_net_ofst, 0.05f);
    }

    ball = (BALL *) 0x70000000;
    ball0 = (BALL *) 0x70000800;
    *ball0 = game->ball;

    for (try_cnt = 0; try_cnt < 20; try_cnt++) {
        *ball = *ball0;
        for (i = 0; i < 500; i++) {
            BALL_Move(ball, chk_net_ofst, 0);
            if (ball->bound_cnt > 0 || ball->let) {
                break;
            }
        }
        handi = 0;
        if (ball->let) {
            d2 = fabsf(CORT_GetNetHeight(ball->p.x) + 0.13f - ball->p.y) * 10.0f + 100.0f;
        } else if (ball->p.z * tgt.z <= 0.0f) {
            d2 = Magvec_GetDistanceXZ((MagVec *) ball, &tgt) * 30.0f + 200.0f;
        } else {
            d2 = Magvec_GetDistanceXZ((MagVec *) ball, &tgt);
            if (CORT_IsOut(ball->p.x, ball->p.z)) {
                handi = 1;
            }
        }
        if (d2 < 0.1f) {
            break;
        }
        if (min_d < 0.0f || handi + d2 < min_d) {
            min_d = d2 + handi;
            min_v = ball0->v;
            min_p = ball->p;
        }
        RwV3dSub(&v, &ball->p, &ball0->p);
        r2 = RAD2DEG(atan2f(-v.x, -v.z));
        d2 = Magvec_GetSizeVectorXZ(&v);
        Magvec_RotateY(&v2, &ball0->v, -r);

        rx2 = rx;
        if (ball->let) {
            rx = 2.0f;
        } else if (ball->p.z * tgt.z <= 0.0f) {
            rx = 5.0f;
        } else {
            rx = MIN(5.0f, MAX(-5.0f, (d - d2) / k));
        }
        Magvec_VectorRotateX(&v2, &v2, rx);
        Magvec_RotateY(&ball0->v, &v2, r);
        ball0->pv = ball0->v;
        if (d2 / d > 0.7f && fabsf(r2 - r) > 1.0f) {
            Magvec_RotateY(&ball0->v, &ball0->v, r - r2);
        }
        if (rx * rx2 < 0.0f) {
            k *= 2.0f;
        }
    }

    if (try_cnt >= 20 && min_d >= 0.0f) {
        d = Magvec_GetSizeVectorXZ(&min_v);
        ball0->v = min_v;
    }

    game->ball = *ball0;

    rx = ry = 0.0f;
    if (plyr->shot_type == 3) {
        if (!plyr->is_cpu) {
            ry = game->service_ax * (plyr->end == 0 ? -1 : 1) / 12.0f;

            rx = -game->service_ay / 64.0f;
        }
        if (plyr->spin_type != 2) {
            if (plyr->spin_type == 0) {
                r = (RANDOM() % 101 - 50) / 50.0f;
                r *= conc_k * pow_rate;
                miss_rx += r;
            }

            r = (RANDOM() % 101 - 50) / 50.0f;
            r *= conc_k * 2.0f * pow_rate;
            miss_ry += r;
        }
    } else if (miss) {
        if (miss == 1 || miss == 2) {
            if (fabsf(tgt.x) < 1.0f) {
                miss_ry = 0.0f;
            } else {
                tgt0 = tgt;
                tgt0.x = 0.0f;
                miss_ry = Magvec_GetAngle(&tgt, &tgt0, &old_ball.p);
                f = (RANDOM() % 10 + 5) / 15.0f * miss_d * conc_k;
                miss_ry *= MIN(1.0f, f);
                if (tgt.x * (plyr->end == 0 ? 1.0f : -1.0f) < 0.0f) {
                    miss_ry *= -1.0f;
                }
            }
        }
        if (plyr->lob_shot) {
            if (old_ball.bound_cnt == 0) {
                miss_rx *= -1.5f;
            } else {
                miss_rx = 0.0f;
            }
        }
    }

    miss_rx /= skill_param->accuracy * 2.0f;
    miss_ry /= skill_param->accuracy * 2.0f;

    Magvec_VectorRotateX(&game->ball.v, &game->ball.v, plyr->end ? miss_rx * -1.0f + rx : rx + miss_rx);
    Magvec_RotateY(&game->ball.v, &game->ball.v, ry + miss_ry);

    game->ball.pv = game->ball.v;
    *game->antcp_ball = game->ball;
    BALL_Move(game->antcp_ball, 0.0f, 1);
    for (i = 1; i < 499; i++) {
        game->antcp_ball[i] = game->antcp_ball[i - 1];
        BALL_Move(i + game->antcp_ball, 0.0f, 1);
        if (game->antcp_ball[i].pre_bound_cnt == 0 && game->antcp_ball[i].bound_cnt > 0) {
            game->ball.drop_p = game->antcp_ball[i].p;
            game->ball.drop_time = i;
        } else if (game->antcp_ball[i].bound_cnt >= 2) {
            game->ball.drop2_p = game->antcp_ball[i].p;
            game->ball.drop2_time = i;
            break;
        }
    }

    game->antcp_ball[i].stat = 5;
    game->antcp_time = i;
    game->last_hitter = plyr->no;
    plyr->hit_time_valid = 0;

    skill_param->cur_shot_cnt++;
    z = game->ball.drop_p.z * (plyr->end == 0 ? -1.0f : 1.0f);
    if (game->score.point[0] < 8) {
        i = 0;
        if (plyr->shot_type == 3) {
            x = game->ball.drop_p.x;
            if (!(((&game->score)->point[0] + (&game->score)->point[1]) & 1)) {
                x *= -1.0f;
            }
            x *= plyr->end ? -1.0f : 1.0f;
            if (!CORT_IsFault(x, z)) {
                i = 1;
            }
        } else {
            if (!CORT_IsOut(game->ball.drop_p.x, z) && game->shot_cnt < 11) {
                i = 1;
            }
        }
        if (i) {
            skill_param->cur_success_cnt++;
            game->last_shot_param = skill_param;
        }

        if (shot_dist >= 3) {
            plyr->save.skill.cur_girigiri_count++;
        }
        if (miss == 2) {
            if (change_volley) {
                plyr->save.skill.cur_half_volley_count++;
            } else {
                plyr->save.skill.cur_rising_shot_count++;
            }
        }
    }

    PLYR_SetShotRecord(plyr, game->shot_cnt);
    game->panm[plyr->no].shot.change_volley = 0;
    if (game->game_mode == 0) {
        game->trng_tgt[game->trng_tgt_no].shot_btn = plyr->charge_btn;
    }
    if (plyr->shot_type == 1 && game->plyr_1st_volley_flag[plyr->no] == 0) {
        game->plyr_1st_volley_flag[plyr->no] = 1;
    }
}

/*
================
game_IsTurn

Returns 1 if the player may hit the ball: it is their side's turn and the ball hasn't bounced twice, nor once outside
================
*/
int game_IsTurn(Game *game, PLYR *plyr)
{
    int is_turn;

    is_turn = 0;
    if (plyr->stat == 2) {
        if (game->ball.let) {
            return 0;
        }
    }
    if (game->ball.pre_bound_cnt == 0 || (game->ball.pre_bound_cnt == 1 && game->ball.bound_in)) {
        if (plyr->mode == 0) {
            if (game->turn == plyr->no) {
                is_turn = 1;
            }
        } else {
            if (plyr->stat != 3 && game->turn == plyr->no / 2) {
                is_turn = 1;
            }
        }
    }

    return is_turn;
}

/*
================
game_ChkLock

Decides whether the player gets to the ball: when it will pass within reach, or the stick is held towards it, the lock
starts and the animation takes the player to the place where they hit it. A lock ends when the ball turns out not to
be theirs
================
*/
void game_ChkLock(Game *game, int plyr_no)
{
    PLYR *plyr;
    Ipt *ipt;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    float d;    // unused as well
    float ang;    // unused as well
    float r;    // unused as well
    float dist;
    MagVec bp;    // unused as well
    MagVec v;    // unused as well
    MagVec p;    // unused as well
    MagVec pp;    // unused as well
    BALL *ball;
    int direct;

    plyr = &game->plyr[plyr_no];
    if (!game_IsTurn(game, plyr)) {
        plyr->lock = 0;
    } else {
        ball = &game->ball;

        if (game->panm[plyr_no].shot.index == -1) {
            if (fabsf(ball->p.z) > fabsf(plyr->p.z) + 1.0f && ball->p.z * (plyr->end == 0 ? 1.0f : -1.0f) > 0.0f) {
                plyr->lock = 0;
                return;
            }
        }

        if (game->panm[plyr_no].shot.index != -1) {
            if (fabsf(ball->p.z) > fabsf(plyr->hit_p.z) + 1.0f && ball->p.z * (plyr->end == 0 ? 1.0f : -1.0f) > 0.0f) {
                plyr->lock = 0;
                return;
            }
        }

        if (fabsf(plyr->p.z) - 5.0f > fabsf(ball->drop2_p.z)) {
            plyr->lock = 0;
        } else {
            if (fabsf(plyr->p.z) > 11.885f && fabsf(ball->drop_p.z) > 12.385f) {
                plyr->lock = 0;
            } else {
                if (game->antcp_ball[game->antcp_time - 1].drop_p.z * (plyr->end == 0 ? 1.0f : -1.0f) <= 0.0f) {
                    plyr->lock = 0;
                } else {
                    if (plyr->lock) {
                        return;
                    }
                    if (!PLYR_SearchHitPos(plyr, 5.0f)) {
                        return;
                    }

                    if (game->panm[plyr_no].status == 4) {
                        return;
                    }

                    dist = fabsf(plyr->p.x - plyr->hit_p.x);
                    if ((plyr->hit_p.x - plyr->p.x) * (plyr->end == 0 ? 1.0f : -1.0f) > 0.0f
                            && game->ball.v.x * (plyr->end == 0 ? 1.0f : -1.0f) > 0.0f) {
                        dist *= sinf(DEG2RAD(RAD2DEG(atan2f(-game->ball.v.z * (plyr->end ? -1.0f : 1.0f),
                                fabsf(game->ball.v.x)))));
                    } else if ((plyr->hit_p.x - plyr->p.x) * (plyr->end == 0 ? 1.0f : -1.0f) < 0.0f
                            && game->ball.v.x * (plyr->end == 0 ? 1.0f : -1.0f) < 0.0f) {
                        dist *= sinf(DEG2RAD(RAD2DEG(atan2f(-game->ball.v.z * (plyr->end ? -1.0f : 1.0f),
                                fabsf(game->ball.v.x)))));
                    }

                    if (fabsf(dist) > 5.0f) {
                        return;
                    }

                    direct = game_AnimGetDirect(game, plyr_no, 8, game->pad[plyr_no].ax, game->pad[plyr_no].ay);
                    if ((direct == 0 || direct == 4 || direct == 5)
                            && (plyr->hit_p.x - plyr->p.x) * (plyr->end == 0 ? 1.0f : -1.0f) > 0.0f) {
                        // nothing under this test in the release
                    } else if ((direct == 1 || direct == 6 || direct == 7)
                            && (plyr->hit_p.x - plyr->p.x) * (plyr->end == 0 ? 1.0f : -1.0f) < 0.0f) {
                        // nothing under this test in the release
                    } else if (fabsf(dist) <= 3.0f) {
                        // nothing under this test in the release
                    } else if (plyr->is_cpu) {
                        // nothing under this test in the release
                    } else {
                        return;
                    }

                    if (plyr->is_cpu) {
                        if (plyr->hit_time - game->ball.time < 30) {
                            if (game->ai_info[plyr_no].alg_type == 3) {
                                game->ai_info[plyr_no].alg_no = -1;
                                return;
                            }
                        }
                    }

                    if (fabsf(plyr->p.x - plyr->hit_p.x) <= 1.5f) {
                        plyr->lock_ready = 1;
                    }
                    if (plyr->charge_cnt <= 0 && plyr->charge_cnt_rec <= 0) {
                        return;
                    }

                    plyr->spin_type = game_GetSpinType(plyr->charge_btn, plyr->shot_type);
                    plyr->lock = 1;
                    plyr->lock_ready = 0;
                    game_SetLockAnim(game, plyr_no);
                }
            }
        }
    }
}

/*
================
game_LockAdjust

Nothing is left of it. In the release of 2001 the code still stands behind a `return;`: it moved a player who is locked on the
ball step by step to a place beside the line on which the ball flies
================
*/
void game_LockAdjust(Game *game, int idx)
{
    float r;
    float d;
    MagVec v;
    PLYR *plyr;

    return;

    plyr = &game->plyr[idx];
    if (plyr->swing_cnt > 0) {
        return;
    } else if (!plyr->lock) {
        return;
    } else if (plyr->stat != 4 && plyr->stat != 2) {
        return;
    }

    r = RAD2DEG(atan2f(-game->ball.v.x, -game->ball.v.z));
    RwV3dSub(&v, &plyr->p, &game->ball.p);
    Magvec_RotateY(&v, &v, -r);
    if (fabsf(plyr->p.z) > fabsf(game->ball.drop2_p.z)) {
        v.z = 0.1f;
    } else if (v.z > -0.5f && game->ball.p.y > 3.0f) {
        v.z = -0.1f;
    } else {
        v.z = 0.0f;
    }
    if (game->ball.top_p.y > 6.0f && game->ball.p.y > 3.0f) {
        d = 0.0f;
    } else {
        if (v.x > 0.0f) {
            d = 0.8f;
        } else {
            d = -0.8f;
        }
    }
    v.x -= d;
    if (v.x > 0.1f) {
        v.x = -0.075f;
    } else if (v.x < -0.1f) {
        v.x = 0.075f;
    } else {
        v.x = 0.0f;
    }
    v.y = 0.0f;
    Magvec_RotateY(&v, &v, r);
    RwV3dScale(&v, &v, plyr->footwork);
    RwV3dAdd(&plyr->p, &plyr->p, &v);
}

/*
================
game_MovePlayer

Counts how a player runs for the growth of the footwork, and calls up two pieces of advice at the start of a match: 2
when somebody presses the direction buttons, 0 when a shot button is pressed while the tossed ball falls. The moving
itself is done by the animations, in game_anm.c
================
*/
void game_MovePlayer(Game *game, int idx, Ipt *ipt)
{
    PLYR *plyr;
    float d;
    float ang;
    float r;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    float sx;    // unused as well
    float ex;    // unused as well
    float k;
    float x;
    float z;
    float acc;    // unused as well
    int gcnt;
    int pcnt;
    int add;

    plyr = &game->plyr[idx];

    if (CURRENT_SET(&game->score) > 0) {
        gcnt = pcnt = 99;
    } else {
        gcnt = game->score.game_cnt[0][0] + game->score.game_cnt[1][0];    // BUG: [0][1]. The set is the first index
        pcnt = game->score.point[0] + game->score.point[1];
    }
    if (ipt->btn_e & 0xF000) {    // the direction buttons
        if (gcnt == 0 && pcnt < 4) {
            game_SprSetAdviceTsk(game, 0);
            return;
        }
    }

    if (plyr->stat == 1 && game->ball.stat == 2 && (ipt->btn_e & 0xE0)) {
        if (gcnt < 2 && pcnt < 2 && game->ball.v.y < 0.0f) {
            game->advice.no = 1;
        }
    }

    if (plyr->lock || plyr->swing_cnt > 0) {
        return;
    }
    if (plyr->stat) {
        d = ipt->ax * ipt->ax + ipt->ay * ipt->ay;
        d = sqrtf(d);
        x = z = 0.0f;
        if (d > 64.0f) {
            ang = RAD2DEG(atan2f(ipt->ay, ipt->ax)) + 360.0f;
            ang = (ang + 22.5f) / 45.0f;
            ang = ((int) ang - 8) * 45.0f;
            k = fabsf(ang - 90.0f * END_SIGN(plyr)) < 30.0f ? 0.08f : 0.12f;
            x = cosf(DEG2RAD(ang)) * k;
            z = sinf(DEG2RAD(ang)) * k;
        }

        if (game->shot_cnt > 0 && game->shot_cnt < 11 && d > 64.0f) {
            if (x != 0.0f) {
                add = z != 0.0f ? 1 : 2;
                plyr->save.skill.footwork[2].run_count += add;
                if (plyr->is_turn && plyr->fore_sgn * x > 0.0f && plyr->ball->time < 10 && (ipt->btn_e & 0xC0000)) {
                    plyr->save.skill.cur_quick_response_count++;
                }
            }
            if (z != 0.0f) {
                add = x != 0.0f ? 1 : 2;
                if (z * END_SIGN(plyr) < 0.0f) {
                    plyr->save.skill.footwork[0].run_count += add;
                } else {
                    plyr->save.skill.footwork[1].run_count += add;
                }
            }
        }
    }
}

/*
================
game_SetChargeBtn

Starts charging a shot with the button
================
*/
void game_SetChargeBtn(PLYR *plyr, int btn)
{
    if (btn & 0x20) {
        plyr->charge_btn = 0x20;
    } else if (btn & 0x10) {
        plyr->charge_btn = 0x10;
    } else if (btn & 0x40) {
        plyr->charge_btn = 0x40;
    } else {
        plyr->charge_btn = 0x80;
    }
    plyr->charge_cnt = 1;
    plyr->lob_shot = (btn >> 4) & 1;
    plyr->drop_shot = 0;
    plyr->spin_type = game_GetSpinType(plyr->charge_btn, plyr->shot_type);
}

/*
================
game_ChkCharge

The shot buttons of a person: starts, goes on with and ends the charging. Before the service a button also starts the
toss, and R3 (0x400) an underhand one. During a stroke's swing another button can still change the shot, up to 30
frames before the hit
================
*/
void game_ChkCharge(Game *game, int idx, Ipt *ipt)
{
    PLYR *plyr;
    MagVec bp;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    MagVec v;    // unused as well
    int btn;

    plyr = &game->plyr[idx];

    if (plyr->charge_cnt < 0) {
        plyr->charge_cnt++;
    } else {
        if (plyr->is_cpu || !game_IsTurn(game, plyr)) {
            return;
        }
        if (game->panm[idx].index == 247 || game->panm[idx].index == 224) {
            return;
        }
        if (game->pause_mode) {
            btn = ipt->btn;
        } else {
            btn = ipt->btn_e;
        }
        if (plyr->stat == 0 || plyr->stat == 1) {
            btn &= ~0x10;
        }
        if (plyr->swing_cnt > 0 || plyr->lock) {
            if (plyr->charge_cnt <= 0) {
                if (plyr->shot_type == 0) {
                    btn &= plyr->charge_btn;
                }
                if (btn & 0xF0) {
                    game_SetChargeBtn(plyr, btn);
                }
            } else {
                if (ipt->btn & plyr->charge_btn) {
                    plyr->charge_cnt++;
                } else {
                    plyr->charge_cnt_rec = plyr->charge_cnt;
                    plyr->charge_cnt = 0;
                }
            }
            return;
        }

        if (plyr->stat == 0 && (btn & 0x400)) {
            plyr->charge_btn = 64;
            plyr->charge_cnt_rec = 1;
            plyr->charge_cnt = 0;
            plyr->lob_shot = 0;
            plyr->drop_shot = 1;
            plyr->shot_type = 3;
            plyr->spin_type = 2;
            plyr->stat = 1;
            plyr->lock = 1;
            game->toss_up_timer = game_toss_up_info[8].start;
        } else {
            if (plyr->charge_cnt <= 0 && (btn & 0xF0)) {
                game_SetChargeBtn(plyr, btn);
                if (plyr->stat == 0) {
                    plyr->stat = 1;
                    plyr->shot_type = 3;
                    plyr->lock = 1;
                    game->toss_up_timer = game_toss_up_info[plyr->save.service_form].start;
                } else {
                    plyr->shot_type = 1;
                }
                return;
            }
            if (plyr->charge_cnt > 0) {
                if (ipt->btn & plyr->charge_btn) {
                    plyr->charge_cnt++;
                } else {
                    plyr->charge_cnt_rec = plyr->charge_cnt;
                    plyr->charge_cnt = 0;
                }
            }
        }
    }
}

/*
================
game_CpuExec

Carries out what the AI has decided for a player of the computer: its movement as the left stick, and its shot as a
button that has been charged
================
*/
void game_CpuExec(Game *game, int idx)
{
    static int spin2btn[3] = { 0x80, 0x40, 0x20 };
    PLYR *plyr;
    AI *ai;
    float x;
    float y;
    float d;

    plyr = &game->plyr[idx];
    ai = &game->ai_info[idx];
    if (plyr->stat == 0) {
        if (ai->tossup_sw) {
            plyr->charge_btn = spin2btn[ai->spin];
            plyr->charge_cnt = (int) (ai->power * 20.0f);
            plyr->lob_shot = 0;
            plyr->drop_shot = 0;
            plyr->stat = 1;
            plyr->lock = 1;
            game->toss_up_timer = game_toss_up_info[plyr->save.service_form].start;
        } else {
            x = ai->move_x * END_SIGN(plyr);
            if (x < 0.0f) {
                game->pad[idx].btn |= 0x40000;
            } else if (x > 0.0f) {
                game->pad[idx].btn |= 0x80000;
            }
        }
        return;
    }
    x = ai->move_x * (plyr->end ? -1.0f : 1.0f);
    y = ai->move_z * (plyr->end ? -1.0f : 1.0f);
    d = sqrtf(x * x + y * y);
    if (d > 0.0f) {
        game->pad[idx].ax = (int) (x * 127.0f / d);
        game->pad[idx].ay = (int) (y * 127.0f / d);
    }
    if (ai->power > 0.0f) {
        if (plyr->lock) {
            plyr->charge_cnt = plyr->charge_cnt_rec = (int) (ai->power * 20.0f);
        } else {
            if (ai->lob_sw) {
                plyr->charge_btn = 16;
            } else {
                plyr->charge_btn = spin2btn[ai->spin];
            }
            plyr->charge_cnt = plyr->charge_cnt_rec = (int) (ai->power * 20.0f);
            plyr->lob_shot = ai->lob_sw;
            plyr->drop_shot = ai->drop_sw;
            plyr->shot_type = 0;
            plyr->spin_type = game_GetSpinType(plyr->charge_btn, plyr->shot_type);
        }
    }
}

/*
================
game_Shot

One frame of a player's shot: lets go of a ball that goes out, starts the swing when the racket will reach the ball,
and hits it at the right frame. Returns 1 when the ball is hit
================
*/
int game_Shot(Game *game, int plyr_no)
{
    PLYR *plyr;
    int shot;
    int i;
    int watch;
    float k;

    shot = 0;
    plyr = &game->plyr[plyr_no];
    if (plyr->swing_cnt == 0) {
        if (game_IsTurn(game, plyr)) {
            if (plyr->stat == 1) {
                if (game->ball.stat == 2) {
                    if (--game->toss_up_timer <= 0) {
                        plyr->shot_type = 3;
                        plyr->swing_cnt = plyr->impact_cnt = 1;
                    }
                }
            } else {
                if (plyr->charge_cnt_rec > 0 || plyr->charge_cnt > 0) {
                    // the computer judges by its level whether the ball goes out. If it is far out, everybody leaves it
                    watch = 0;
                    if (plyr->is_cpu) {
                        k = 1.0f - game->ai_info[plyr->no].level * 0.03f;
                        if (CORT_IsOut(game->ball.drop_p.x * k, game->ball.drop_p.z * k * (plyr->end ? -1.0f : 1.0f))) {
                            if (fabsf(game->ball.drop_p.z) > fabsf(plyr->p.z)) {
                                watch = 1;
                            }
                        }
                    }

                    if (watch == 0) {
                        if (CORT_IsOut(game->ball.drop_p.x * 0.8f, game->ball.drop_p.z * 0.5f * END_SIGN(plyr))) {
                            if (fabsf(game->ball.drop_p.z) > fabsf(plyr->p.z)) {
                                watch = 1;
                            }
                        }
                    }
                    if (watch == 0) {
                        if (fabsf(plyr->p.z) > fabsf(game->ball.drop_p.z)) {
                            if (game_AnimCheckRacketHit(game, plyr_no)) {
                                plyr->swing_cnt = 1;
                                if (plyr->hit_time - game->ball.time <= 0) {
                                    plyr->impact_cnt = 1;
                                } else {
                                    plyr->impact_cnt = plyr->hit_time - game->ball.time + 1;
                                }
                            }
                        } else {
                            if (game_AnimCheckRacketHit(game, plyr_no)) {
                                plyr->swing_cnt = 1;
                                if (plyr->hit_time - game->ball.time <= 0) {
                                    plyr->impact_cnt = 1;
                                } else {
                                    plyr->impact_cnt = plyr->hit_time - game->ball.time + 1;
                                }
                            }
                        }
                        if (plyr->swing_cnt == 0 && !plyr->is_cpu) {
                            if (IPT_pad[plyr->no].btn_e & 2) {
                                plyr->charge_cnt = plyr->charge_cnt_rec = 0;
                                plyr->lock = 0;
                                plyr->lock_ready = 0;
                                plyr->swing_cnt = 0;
                                plyr->lob_shot = plyr->drop_shot = 0;
                            }
                        }
                    }
                }
            }

            if (plyr->swing_cnt > 0) {
                if (plyr->shot_type == 3) {
                    plyr->spin_type = game_GetSpinType(plyr->charge_btn, plyr->shot_type);
                }
                if (plyr->shot_type == 2) {
                    if (plyr->spin_type == 2) {
                        plyr->spin_type = 0;
                    }
                    plyr->lob_shot = 0;
                }
                plyr->swing_total_cnt = PLYR_GetSwingTotalCnt(plyr);
                if (plyr->shot_type == 3 && plyr->drop_shot) {
                    plyr->spin_type = 2;
                }
            }
        }
    } else if (plyr->swing_cnt > 0) {
        if (plyr->swing_cnt > plyr->impact_cnt) {
            if (plyr->swing_cnt > plyr->swing_total_cnt) {
                plyr->swing_cnt = 0;
                plyr->charge_cnt = plyr->charge_cnt_rec = 0;
                plyr->lock = 0;
                if (plyr->chara_no == 4 && plyr->shot_type == 3) {
                    game->anm_stop[plyr_no] = 1;
                }
            }
        } else if (plyr->swing_cnt == plyr->impact_cnt) {
            if (game_IsTurn(game, plyr)) {
                game_SetTgtPos(game, plyr);
                game_SetImpact(game, plyr);
                game_NrtSetInfo(game, plyr_no);
                game_SndPlayShot(game);
                game_SprImpact(game, plyr_no);
                plyr->stat = 4;
                plyr->charge_cnt = plyr->charge_cnt_rec = 0;
                if (!game->is_singles) {
                    plyr->pair->stat = 4;
                    plyr->pair->charge_cnt = plyr->pair->charge_cnt_rec = 0;
                    plyr->pair->lock = 0;
                    plyr->pair->lock_ready = 0;
                    plyr->pair->swing_cnt = 0;
                }
                if (game->game_mode == 1) {
                    if (plyr->save.growing || (plyr->opp_plyr->save.growing && plyr->shot_type == 3)) {
                        for (i = 0; i < 12; i++) {
                            game->plyr_conc_stat_rec[i] = game->plyr_conc_stat[0][i];
                        }
                    }
                }
                game->turn ^= 1;
                shot = 1;
            }
        } else {
            // nothing under this test in the release
        }

        if (plyr->swing_cnt > 0) {
            plyr->swing_cnt++;
        }
    }
    return shot;
}

/*
================
game_GetPointStat

Returns the situation before a point, as an index of concentration_skill: 3 own match point, 4 the other side's, 5 and
6 the same for the set, 7 the first point of a game, serving, 8 returning, 9 tie-break, 10 ahead at 30-15 (5-4 in a
match of one tie-break), 11 behind, 12 to 15 game points, 16 ahead in games, 17 behind, 18 level
================
*/
int game_GetPointStat(Game *game, PLYR *plyr)
{
    int i;
    int j;
    int pnt;
    int cur_set;

    if (game->score.total_set >= 2 || game->score.set_compo) {
        i = Score_WhoseMatchPoint(&game->score);
        if (i == plyr->team) {
            return 3;
        } else if (i >= 0) {
            return 4;
        }
    }
    if (game->score.total_set >= 2) {
        i = Score_WhoseSetPoint(&game->score);
        if (i == plyr->team) {
            return 5;
        } else if (i >= 0) {
            return 6;
        }
    }
    if (game->score.point[0] + game->score.point[1] == 0) {
        if (game->plyr[game->score.server].team == plyr->team) {
            return 7;
        } else {
            return 8;
        }
    }

    if (game->score.tie_break && game->score.set_compo) {
        return 9;
    }
    if (game->score.set_compo) {
        pnt = 2;
    } else {
        pnt = 5;
    }
    if (game->score.point[plyr->team] == pnt && game->score.point[plyr->opp_plyr->team] == pnt - 1) {
        return 10;
    } else if (game->score.point[plyr->team] == pnt - 1 && game->score.point[plyr->opp_plyr->team] == pnt) {
        return 11;
    }
    i = Score_WhoseGamePoint(&game->score);
    if (i >= 0) {
        if (game->score.point[plyr->opp_plyr->team] == 0) {
            return 12;    // the other side has no point
        } else if (game->score.point[plyr->team] == 0) {
            return 13;    // the player has none
        }
        if (i == plyr->team) {
            return 14;
        } else {
            return 15;
        }
    }

    cur_set = CURRENT_SET(&game->score);
    i = game->score.game_cnt[cur_set][plyr->team];
    j = game->score.game_cnt[cur_set][plyr->opp_plyr->team];
    if (i > j) {
        return 16;
    } else if (i < j) {
        return 17;
    }
    return 18;
}

/*
================
game_GetRallyStat

The same for the situation in a rally. There can be several at once: each call returns the next one after pre_no, or
-1. 19 at the back, 20 at the net, 21 and 22 the same for the opponent, 23 serving, 24 a second service, 25 returning,
26 a second service, 27 a rally of 11 shots or more
================
*/
int game_GetRallyStat(Game *game, PLYR *plyr, int pre_no)
{
    if (pre_no < 19) {
        if (fabsf(plyr->p.z) > 7.9f) {
            return 19;
        }
    }
    if (pre_no < 20) {
        if (game->is_singles && fabsf(plyr->opp_plyr->p.z) > 7.9f) {
            return 20;
        }
    }
    if (pre_no < 21) {
        if (fabsf(plyr->p.z) <= 7.9f) {
            return 21;
        }
    }
    if (pre_no < 22) {
        if (game->is_singles && fabsf(plyr->opp_plyr->p.z) <= 7.9f) {
            return 22;
        }
    }
    if (plyr->stat == 0 || plyr->stat == 1) {
        if (pre_no < 23) {
            if (!game->score.second_service) {
                return 23;
            }
        }
        if (pre_no < 24) {
            if (game->score.second_service) {
                return 24;
            }
        }
    } else if (plyr->stat == 2) {
        if (pre_no < 25) {
            if (!game->score.second_service) {
                return 25;
            }
        }
        if (pre_no < 26) {
            if (game->score.second_service) {
                return 26;
            }
        }
    }
    if (pre_no < 27) {
        if (game->shot_cnt >= 11) {
            return 27;
        }
    }
    return -1;
}

/*
================
game_SetPointConcentration

The part of the concentration that stays the same for the whole point
================
*/
void game_SetPointConcentration(Game *game, int plyr_no)
{
    PLYR *plyr;
    int stat1;
    int stat2;
    int i;

    for (i = 0; i < 12; i++) {
        game->plyr_conc_stat[plyr_no][i] = -1;
        if (plyr_no == 0) {
            game->plyr_conc_stat_rec[i] = -1;
        }
    }
    plyr = &game->plyr[plyr_no];
    if (game->game_mode == 0) {    // training
        plyr->concentration = 1.0f;
        return;
    }

    stat1 = Score_GetPhase(&game->score);
    stat2 = game_GetPointStat(game, plyr);
    plyr->point_concentration = plyr->save.concentration_skill[stat1];
    game->plyr_conc_stat[plyr_no][0] = stat1;
    if (stat2 >= 0) {
        plyr->point_concentration += plyr->save.concentration_skill[stat2];
        plyr->point_concentration *= 0.5f;
        game->plyr_conc_stat[plyr_no][1] = stat2;
    }
}

/*
================
game_SetConcentration

The concentration in this frame, 0 to 1: by the situation in the rally, the point, and how the last points went
================
*/
void game_SetConcentration(Game *game, int plyr_no)
{
    PLYR *plyr;
    int j;
    int cnt;
    float conc;

    plyr = &game->plyr[plyr_no];
    if (game->game_mode == 0) {
        plyr->concentration = 1.0f;
    } else {
        for (cnt = 2; cnt < 12; cnt++) {
            game->plyr_conc_stat[plyr_no][cnt] = -1;
        }

        j = 0;
        cnt = 2;
        conc = 0.5f;
        while (1) {
            j = game_GetRallyStat(game, plyr, j);
            if (j < 0) {
                break;
            }
            conc *= plyr->save.concentration_skill[j] / 0.5f;
            game->plyr_conc_stat[plyr_no][cnt++] = j;
        }
        conc = (conc - 0.5f) * 2.0f;
        conc += plyr->point_concentration * 0.5f + plyr->bonus_concentration * 0.7f;
        conc += 0.3f;
        if (plyr->is_cpu) {
            j = game->cpu_level[plyr_no] - 2;
            conc += j * 0.15f;
        }
        plyr->concentration = MIN(1.0f, MAX(0.0f, conc));
    }
}

/*
================
game_CalcBonusConcentration

A point won gives self-confidence, a point lost takes some away
================
*/
void game_CalcBonusConcentration(Game *game)
{
    int i;
    int j;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    PLYR *plyr;

    for (i = 0; i < game->plyr_num; i++) {
        plyr = &game->plyr[i];
        if (game->get_team == plyr->team) {
            plyr->bonus_concentration += plyr->save.concentration_k * 0.3f;
        } else {
            plyr->bonus_concentration -= plyr->save.concentration_k * 0.3f;
        }
        plyr->bonus_concentration = MIN(1.0f, MAX(-1.0f, plyr->bonus_concentration));
    }
}

/*
================
game_ConcentrationBalance

Brings the self-confidence back towards 0: by half before a set, by a fifth before a game
================
*/
void game_ConcentrationBalance(Game *game, float k)
{
    PLYR *plyr;
    int i;

    for (i = 0; i < game->plyr_num; i++) {
        plyr = &game->plyr[i];
        plyr->bonus_concentration = MIN(1.0f, MAX(-1.0f, plyr->bonus_concentration * k));
    }
}

/*
================
game_AddConcentrationExp

Counts for the player who grows in which situations points were played and won
================
*/
void game_AddConcentrationExp(Game *game)
{
    int i;
    int j;
    PLYR *plyr;
    BOOL won;

    plyr = game->plyr;
    if (!plyr->save.growing) {
        return;
    }
    won = plyr->team == game->get_team;

    for (i = 0; i < 12; i++) {
        j = game->plyr_conc_stat_rec[i];
        if (j < 0) {
            continue;
        }
        plyr->concentration_total_point[j]++;
        if (won) {
            plyr->concentration_won_point[j]++;
        }
    }
}

/*
================
game_AddPoint

Gives the point: to the side that hit last when their ball was good, or else to the other. Returns what Score_AddPoint
says: 0 a point, 1 the game, 2 the set, 3 the match
================
*/
int game_AddPoint(Game *game)
{
    BALL *ball;
    int cur_set;    // unused in the original as well: the debug info lists it and the stack frame has room for it

    ball = &game->ball;
    if (!ball->bound_in) {
        game->get_team = game->turn;
    } else {
        game->get_team = game->turn ^ 1;
    }
    game_CalcBonusConcentration(game);
    game_AddConcentrationExp(game);
    if (game->get_team == game->plyr[game->last_hitter].team) {
        if (game->shot_cnt == 1) {
            game->record[game->get_team].aces++;
        } else {
            game->record[game->get_team].winners++;
        }
    } else {
        game->record[game->get_team ^ 1].unforced_errs++;
    }

    return Score_AddPoint(&game->score, game->get_team);
}

/*
================
game_SetBallInHand

Puts the ball in the hand of the server, before the toss
================
*/
void game_SetBallInHand(Game *game)
{
    MagVec v;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    MagVec p;
    RwFrame *frame;
    RwMatrix *mtx;
    int t;    // unused as well

    frame = RhSkinFrameGetFrame(game->panm[game->score.server].skin[0], 15);
    if (frame) {
        mtx = RwFrameGetMatrix(frame);

        SET_VECTOR(&p, 0.08f, 0.0f, -0.01f);
        RwV3dTransformPoints(&p, &p, 1, mtx);
        RwV3dSub(&game->ball.p, &p, RpWorldGetOrigin(Rwutl_GetWorld()));

        game->antcp_ball[0] = game->ball;
    }
}

/*
================
game_SetBallInHandBoy

Puts the ball in the hand of a ball boy
================
*/
void game_SetBallInHandBoy(Game *game, int boy_no)
{
    MagVec v;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    MagVec p;
    RwFrame *frame;
    RwMatrix *mtx;
    int t;    // unused as well

    frame = RhSkinFrameGetFrame(game->boy_skin[boy_no], 7);
    if (frame) {
        mtx = RwFrameGetMatrix(frame);

        SET_VECTOR(&p, 0.08f, 0.0f, -0.01f);
        RwV3dTransformPoints(&p, &p, 1, mtx);
        RwV3dSub(&game->ball.p, &p, RpWorldGetOrigin(Rwutl_GetWorld()));
    }
}

/*
================
game_CheckAdvice

After a point, looks for a habit that deserves advice, and shows it: 8 always passing shots and never a lob, 1 shots
hit late, 6 weak shots, 9 always to the middle, 4 hard shots at fast balls, 3 low flat shots that go out, 10 short
crosses that go out, 5 rising shots, 7 volleys from far back. enable_sw has a bit for each that happened in the point
================
*/
void game_CheckAdvice(Game *game)
{
    int total;

    if (game->advice.no < 0) {
        if (game->advice.passing_shot_cnt >= 11 && game->advice.lob_shot_cnt == 0) {
            game->advice.no = 5;
            game->advice.passing_shot_cnt = 0;
            game->advice.lob_shot_cnt = 0;
        } else {
            total = game->advice.stroke_cnt + game->advice.volley_cnt;
            if (total >= 3 && game->advice.late_shot_cnt > total * 0.2f && (game->advice.enable_sw & 4)) {
                game->advice.no = 2;
                game->advice.late_shot_cnt = 0;
            } else if (total >= 6 && game->advice.weak_shot_cnt > total * 0.5f && (game->advice.enable_sw & 0x100)) {
                game->advice.no = 8;
                game->advice.weak_shot_cnt = 0;
            } else if (total >= 6 && game->advice.center_shot_cnt > total * 0.5f && (game->advice.enable_sw & 8)) {
                game->advice.no = 3;
                game->advice.center_shot_cnt = 0;
            } else if (game->advice.fast_hardhit_cnt > 0 && (game->advice.enable_sw & 0x40)) {
                game->advice.no = 6;
                game->advice.fast_hardhit_cnt = 0;
            } else if (game->advice.rising_shot_cnt > 0 && (game->advice.enable_sw & 0x80)) {
                game->advice.no = 7;
                game->advice.rising_shot_cnt = 0;
            } else if (game->advice.long_volley_cnt > 0 && (game->advice.enable_sw & 0x200)) {
                game->advice.no = 9;
                game->advice.long_volley_cnt = 0;
            }
        }
    }
    if (game->advice.no < 0) {
        return;
    }
    game_SprSetAdviceTsk(game, game->advice.no);
}

/*
================
game_GetCarry

How far a shot flies from the ground to the ground, with that speed, angle and spin
================
*/
float game_GetCarry(BALL *ball, float spd, float ang, int spin, float rs)
{
    SET_VECTOR(&ball->p, 0.0f, 0.0f, 0.0f);
    SET_VECTOR(&ball->v, 0.0f, 0.0f, spd);
    Magvec_VectorRotateX(&ball->v, &ball->v, -ang);
    if (spin == 1) {
        SET_VECTOR(&ball->axis, 1.0f, 0.0f, 0.0f);
    } else {
        SET_VECTOR(&ball->axis, -1.0f, 0.0f, 0.0f);
    }
    ball->rs = rs;
    ball->grav_k = spin == 4 ? 1.1f : 1.0f;    // lob
    BALL_MoveFast(ball);

    return ball->drop_p.z;
}

/*
================
game_MakePowDistTbl

Works out for a player how far each shot flies at 20 steps of power, and at which angle it flies farthest, for
game_GetMinPow. h: forehand, backhand. spin: 0 to 4 are strokes, flat, slice, topspin, drop shot and lob, and 5 is a
volley
================
*/
void game_MakePowDistTbl(Game *game, PLYR *plyr)
{
    register float dist;
    register float d;
    register float ang;
    register float ang_d;
    register float f;
    int spin;
    int n;
    int i;
    int h;
    float pow;
    float spd;
    float rs;
    PLYR_SHOT_PARAM *skill_param;
    SHOT_PARAM *shot_param;
    register BALL *ball;
    u_int fd;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    static char fname[64];

    printf("Make Pow Tbl(%d) ---- start\n", plyr->chara_no);
    ball = (BALL *) 0x70000000;    // in the scratchpad, the fast memory

    ball->type = 0;
    n = 20;
    for (h = 0; h < 2; h++) {
        for (spin = 0; spin < 6; spin++) {
            if (spin < 5) {
                skill_param = &plyr->save.skill.stroke[h][1][0][spin];
                if (spin == 3) {
                    shot_param = game_shot_param[4];
                } else if (spin == 4) {
                    shot_param = game_shot_param[5];
                } else {
                    shot_param = &game_shot_param[0][spin];
                }
            } else {
                skill_param = plyr->save.skill.volley[h][1][0];
                shot_param = game_shot_param[1];
            }
            for (i = 0; i < n; i++) {
                pow = (i + 1) * 0.05f;
                f = sqrtf(skill_param->speed);
                if (spin < 3) {
                    f = sqrtf(f);
                }
                spd = pow * shot_param->pow * f;
                rs = shot_param->rs * skill_param->spin * sqrtf(pow);

                ang = 35.0f;
                ang_d = 10.0f;
                dist = game_GetCarry(ball, spd, ang, spin, rs);

                do {
                    ang += ang_d;
                    d = game_GetCarry(ball, spd, ang, spin, rs);
                    if (d < dist) {
                        ang_d *= -0.5f;
                    }
                    dist = d;
                } while (fabsf(ang_d) > 0.2f);

                plyr->save.dist_ang_tbl[h][spin][i].dist = dist;
                plyr->save.dist_ang_tbl[h][spin][i].ang = ang;

                if (dist > 30.0f) {
                    break;
                }
            }
        }
    }

    printf("                 +--- end\n", plyr->chara_no);
}

/*
================
game_LoadPowDistTbl
================
*/
static void game_LoadPowDistTbl(Game *game, PLYR *plyr)
{
    u_int fd;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int n;
    static char fname[64];

    n = plyr->chara_no;
    if (n == 8) {
        n += plyr->save.type;
    }
    sprintf(fname, "cdrom0:/para_p%02d.bin", n);
    if (Cdrom_LoadFile(fname, &plyr->save.dist_ang_tbl, 0) <= 0) {
        DBG_FatalErr("File '%s' could not open.", NULL, NULL, NULL);
    }
}

/*
================
game_GetMinPow

Returns the least power that carries the player's shot d metres, between two steps of the table, and in ang_dst its
angle. If no step is enough, a3 ends up behind the table
================
*/
static float game_GetMinPow(PLYR *plyr, float d, float *ang_dst)
{
    float pow;
    float d1;
    float d2;
    float ang1;
    float ang2;
    float k;
    int a1;
    int a2;
    int a3;

    if (d >= 30.0f) {
        d = 29.9f;
    }
    a1 = plyr->fore_sgn > 0 ? 0 : 1;
    if (plyr->lob_shot) {
        a2 = 4;
    } else if (plyr->shot_type == 0) {
        if (plyr->drop_shot) {
            a2 = 3;
        } else {
            a2 = plyr->spin_type;
        }
    } else {
        a2 = 5;
    }
    d2 = 0.0f;
    for (a3 = 0; a3 < 21; a3++) {
        d1 = d2;
        d2 = plyr->save.dist_ang_tbl[a1][a2][a3].dist;
        if (d2 > d) {
            break;
        }
    }

    k = (d - d1) / (d2 - d1);

    pow = (a3 + 1 + k) * 0.05f;
    ang2 = plyr->save.dist_ang_tbl[a1][a2][a3].ang;
    if (a3 > 0) {
        ang1 = plyr->save.dist_ang_tbl[a1][a2][a3 - 1].ang;
    } else {
        ang1 = ang2;
    }
    *ang_dst = ang1 + (ang2 - ang1) * k;

    return pow;
}

/*
================
game_SkillUpSub

Improves one shot by how often it was played, with full effect from 5 times on, and less the better it is. Speed and spin end at
1.2 times those of src_param. The accuracy grows more if 80% were good. Returns what related shots get of it. The empty loops stop
the game if a value falls
================
*/
float game_SkillUpSub(PLYR_SHOT_PARAM *param, float pow_k, float accu_k, float accu_k2)
{
    float k;
    float f;
    float ff;
    float ff2;
    float ret_f;
    float spd;
    float spn;
    float acc;
    float cnt;

    ret_f = 0.0f;
    if (param->total_shot_cnt > 0.0f) {
        cnt = MIN(2.0f, param->total_shot_cnt) / 2.0f;

        f = sqrtf(cnt) / pow_k;

        spd = param->speed;
        ff = MAX(0.0f, 1.1f - spd * spd) / 1.1f;
        param->speed = MIN(1.0f, param->speed + MIN(0.1f, ff * f));

        spn = param->spin;
        ff2 = MAX(0.0f, 1.1f - spn * spn) / 1.1f;
        param->spin = MIN(1.0f, param->spin + MIN(0.1f, ff2 * f));

        ret_f = MIN(0.1f, ff * f) * 0.7f;

        f = sqrtf(cnt) / accu_k;
        acc = param->accuracy;
        ff = MAX(0.0f, 1.2f - acc * acc) / 1.2f;
        param->accuracy += MIN(0.1f, ff * f);
        if (param->total_shot_cnt >= 3.0f) {
            k = param->success_shot_cnt / param->total_shot_cnt;
            if (k >= 0.8f) {
                param->accuracy += MIN(0.1f, 1.0f / accu_k2);
            }
        }
    }
    return ret_f;
}

/*
================
game_FootWorkUp

Takes *dst by the part k nearer to limit
================
*/
void game_FootWorkUp(float *dst, float limit, float k)
{
    float f;

    f = MAX(0.0f, MIN(limit, *dst));
    f += (limit - f) * k;
    *dst = MAX(0.0f, MIN(limit, f));
}

/*
================
game_SkillUp

The growth after a week: each shot by its use in the matches, and a little for the same shot in other situations; rising shots, half
volleys, footwork, and the concentration, by the points won in each of its 28 situations

BUG: for the serves the inner loop runs over _a1 but changes serve[a1]. guess: _a1 was meant
================
*/
void game_SkillUp(Game *game, PLYR *plyr)
{
    float k;
    float f;
    int a1;
    int a2;
    int a3;
    int a4;
    int _a2;
    int _a3;
    int i;
    int j;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    PLYR_SHOT_PARAM *param;
    PLYR_SKILL_PARAM *skill;
    PLYR_FOOT_PARAM *fw;

    skill = &plyr->save.skill;

    for (a1 = 0; a1 < 2; a1++) {
        for (a2 = 0; a2 < 2; a2++) {
            for (a3 = 0; a3 < 3; a3++) {
                for (a4 = 0; a4 < 5; a4++) {
                    f = game_SkillUpSub(&skill->stroke[a1][a2][a3][a4], 0.5f, 0.2f, 0.2f);
                    for (_a3 = 0; _a3 < 3; _a3++) {
                        if (_a3 != a3) {
                            param = &skill->stroke[a1][a2][_a3][a4];
                            param->speed = MIN(1.0f, param->speed + f);
                            param->spin = MIN(1.0f, param->spin + f);
                        }
                    }
                }
                for (a4 = 0; a4 < 3; a4++) {
                    f = game_SkillUpSub(&skill->volley[a1][a2][a3][a4], 0.5f, 0.2f, 0.2f);
                    for (_a3 = 0; _a3 < 3; _a3++) {
                        if (_a3 != a3) {
                            param = &skill->volley[a1][a2][_a3][a4];
                            param->speed = MIN(1.0f, param->speed + f);
                            param->spin = MIN(1.0f, param->spin + f);
                        }
                    }
                }
                for (a4 = 0; a4 < 3; a4++) {
                    f = game_SkillUpSub(&skill->serve[a1][a2][a3][a4], 1.0f, 0.4f, 0.4f);
                    for (_a3 = 0; _a3 < 3; _a3++) {
                        if (_a3 != a3) {
                            param = &skill->serve[a1][a2][_a3][a4];
                            param->speed = MIN(1.0f, param->speed + f);
                            param->spin = MIN(1.0f, param->spin + f);
                        }
                    }
                }
            }
        }
        for (a2 = 0; a2 < 3; a2++) {
            f = game_SkillUpSub(&skill->smash[a1][a2], 2.0f, 1.0f, 1.0f);
            for (_a2 = 0; _a2 < 3; _a2++) {
                if (_a2 != a2) {
                    param = &skill->smash[a1][_a2];
                    param->speed = MIN(1.0f, param->speed + f);
                    param->spin = MIN(1.0f, param->spin + f);
                }
            }
        }
    }

    f = 1.5f - skill->rising_shot;
    f *= MIN(0.2f, skill->rising_shot_count / 30.0f);
    skill->rising_shot += f;

    f = 1.5f - skill->half_volley;
    f *= MIN(0.3f, skill->half_volley_count / 10.0f);
    skill->half_volley += f;

    fw = skill->footwork;
    k = MIN(0.2f, skill->girigiri_count / 50.0f);
    game_FootWorkUp((float *) fw, 0.9f, k);
    game_FootWorkUp(&fw[2].top_speed, 1.0f, k);
    game_FootWorkUp(&fw[1].top_speed, 0.8f, k * 0.5f);
    printf("footwork_k(1) = %f\n", k);
    k = MIN(0.3f, skill->quick_response_count / 30.0f);
    game_FootWorkUp(&fw->acceleration, 0.9f, k);
    game_FootWorkUp(&fw[2].acceleration, 1.0f, k);
    game_FootWorkUp(&fw[1].acceleration, 0.8f, k * 0.5f);
    game_FootWorkUp(&fw[0].top_speed, 0.9f, k * 0.2f);
    game_FootWorkUp(&fw[2].top_speed, 1.0f, k * 0.2f);
    game_FootWorkUp(&fw[1].top_speed, 0.8f, k * 0.1f);
    printf("footwork_k(2) = %f\n", k);

    for (i = 0; i < 3; i++) {
        k = MIN(0.02f, fw[i].run_count / 20000.0f);
        if (i == 0) {
            f = 0.9f;
        } else {
            f = i == 1 ? 0.8f : 1.0f;
        }
        game_FootWorkUp(&fw[i].top_speed, f, k);
        game_FootWorkUp(&fw[i].acceleration, f, k);
    }

    for (i = 0; i < 28; i++) {
        if (i == 3 || i == 5) {
            f = plyr->save.concentration_skill[14];
        } else if (i == 4 || i == 6) {
            f = plyr->save.concentration_skill[15];
        } else if (i == 8) {
            f = plyr->save.concentration_skill[7];
        } else {
            f = plyr->save.concentration_skill[i];
            k = plyr->concentration_total_point[i];
            if (k > 0.0f) {
                k = plyr->concentration_won_point[i] / k;
                if (k > 0.8f) {
                    f += 0.1f;
                } else {
                    f -= 0.1f;
                }
            } else if (i != 9 && i != 23 && i != 24 && i != 25 && i != 26) {
                if (i < 19) {
                    f -= 0.02f;
                } else {
                    f -= 0.05f;
                }
            }
        }
        plyr->save.concentration_skill[i] = MAX(0.0f, MIN(1.0f, f));
    }
}

/*
================
game_InitSkillShotCnt

Clears the counts of a point
================
*/
void game_InitSkillShotCnt(Game *game)
{
    int a1;
    int a2;
    int a3;
    int a4;
    int i;
    PLYR *plyr;
    PLYR_SKILL_PARAM *skill;

    for (i = 0; i < game->plyr_num; i++) {
        plyr = &game->plyr[i];
        skill = &plyr->save.skill;
        for (a1 = 0; a1 < 2; a1++) {
            for (a2 = 0; a2 < 2; a2++) {
                for (a3 = 0; a3 < 3; a3++) {
                    for (a4 = 0; a4 < 5; a4++) {
                        skill->stroke[a1][a2][a3][a4].cur_shot_cnt = skill->stroke[a1][a2][a3][a4].cur_success_cnt = 0;
                    }

                    for (a4 = 0; a4 < 3; a4++) {
                        skill->volley[a1][a2][a3][a4].cur_shot_cnt = skill->volley[a1][a2][a3][a4].cur_success_cnt =
                                skill->serve[a1][a2][a3][a4].cur_shot_cnt =
                                skill->serve[a1][a2][a3][a4].cur_success_cnt = 0;
                    }
                }
            }

            for (a2 = 0; a2 < 3; a2++) {
                skill->smash[a1][a2].cur_shot_cnt = skill->smash[a1][a2].cur_success_cnt = 0;
            }
        }

        skill->cur_rising_shot_count = 0;
        skill->cur_half_volley_count = 0;
        skill->cur_girigiri_count = 0;
        skill->cur_quick_response_count = 0;
    }
}

/*
================
game_AddSkillShotCnt

Adds the counts of a point to those of the week. The side that won it gets twice as much. In a long rally each shot counts less,
and a second serve more
================
*/
void game_AddSkillShotCnt(Game *game)
{
    int a1;
    int a2;
    int a3;
    int a4;
    float d;
    float d_st;
    float d_sv;
    int i;
    PLYR *plyr;
    PLYR_SKILL_PARAM *skill;

    if (game->last_shot_param) {
        game->last_shot_param->cur_success_cnt += 4;
        if (game->last_shot_param->cur_success_cnt > game->last_shot_param->cur_shot_cnt) {
            game->last_shot_param->cur_shot_cnt = game->last_shot_param->cur_success_cnt;
        }
    }
    for (i = 0; i < game->plyr_num; i++) {
        plyr = &game->plyr[i];
        if (!plyr->save.growing) {
            continue;
        }
        if (plyr->team != game->get_team) {
            continue;
        }
        skill = &plyr->save.skill;
        d = MAX(1, (game->shot_cnt - 1) / 2);
        d_sv = game->score.second_service ? 0.5f : 1.0f;
        for (a1 = 0; a1 < 2; a1++) {
            for (a2 = 0; a2 < 2; a2++) {
                for (a3 = 0; a3 < 3; a3++) {
                    for (a4 = 0; a4 < 5; a4++) {
                        d_st = a2 ? d : 1.0f;
                        skill->stroke[a1][a2][a3][a4].total_shot_cnt += skill->stroke[a1][a2][a3][a4].cur_shot_cnt
                                / d_st;

                        skill->stroke[a1][a2][a3][a4].success_shot_cnt += skill->stroke[a1][a2][a3][a4].cur_success_cnt
                                / d_st;
                    }

                    for (a4 = 0; a4 < 3; a4++) {
                        skill->volley[a1][a2][a3][a4].total_shot_cnt += skill->volley[a1][a2][a3][a4].cur_shot_cnt / d;

                        skill->volley[a1][a2][a3][a4].success_shot_cnt += skill->volley[a1][a2][a3][a4].cur_success_cnt
                                / d;

                        skill->serve[a1][a2][a3][a4].total_shot_cnt += skill->serve[a1][a2][a3][a4].cur_shot_cnt / d_sv;

                        skill->serve[a1][a2][a3][a4].success_shot_cnt += skill->serve[a1][a2][a3][a4].cur_success_cnt
                                / d_sv;
                    }
                }
            }

            for (a2 = 0; a2 < 3; a2++) {
                skill->smash[a1][a2].total_shot_cnt += skill->smash[a1][a2].cur_shot_cnt;

                skill->smash[a1][a2].success_shot_cnt += skill->smash[a1][a2].cur_success_cnt;
            }
        }

        skill->rising_shot_count += skill->cur_rising_shot_count;
        skill->half_volley_count += skill->cur_half_volley_count;
        skill->girigiri_count += skill->cur_girigiri_count;
        skill->quick_response_count += skill->cur_quick_response_count;
        if (skill->cur_girigiri_count > 0 || skill->cur_quick_response_count > 0) {
            printf("ぎりぎりで拾った（ %d 回）\n", skill->cur_girigiri_count);
            printf("素早い反応（ %d 回）\n", skill->cur_quick_response_count);
        }
    }
}

/*
================
game_SetServerAndReturner

Marks who serves and who returns. In doubles that depends on the side that the point is played from
================
*/
void game_SetServerAndReturner(Game *game)
{
    int i;

    for (i = 0; i < game->plyr_num; i++) {
        game->plyr[i].is_server = game->plyr[i].is_returner = 0;
    }
    game->plyr[game->score.server].is_server = 1;
    if (game->is_singles) {
        game->plyr[game->score.server ^ 1].is_returner = 1;
    } else {
        if ((game->score.point[0] + game->score.point[1]) & 1) {
            game->plyr[(game->score.server | 1) ^ 2].is_returner = 1;
        } else {
            game->plyr[(game->score.server & 2) ^ 2].is_returner = 1;
        }
    }
}

/*
================
game_DispMemInfo

Goes through the memory by type and by use, for a listing that is no longer printed. tbl names the uses, the numbers
that MEM_SetType2 takes
================
*/
void game_DispMemInfo(void)
{
    int i;
    static char *tbl[39] = {
        "DEFAULT", "INIT_BALL", "ON_GAME", "INTRO_VS", "INIT_PLYR", "CHARA_LGT", "INIT_COURT", "ANTCP_BALL",
        "PLYR_LOAD_BUF", "PLYR_REPLAY_BUF", "SKADATA", "SKINFRAME", "CAPTURE", "ANIMATION", "MC_SPR",
        "MC_SAVE_UVTEX", "DRW_INIT", "TITLE", "MODE_SLCT", "GAME_FORM", "VS_SLCT", "SET_SLCT", "COURT_SLCT",
        "CHARA_SLCT", "OPTION", "NAME_ENTRY", "PLTP_DMS", "Q_AND_A", "PLYRTYPESLCT", "STYLE_SLCT", "NTNLTY_SLCT",
        "FORM_SLCT", "RESULT", "GROWTH", "GAMEOVER", "ENDING", "TEX_DIC", "MOVIE", ""
    };

    printf("\n//////// Type1 ////////\n", MEM_GetFree());
    for (i = -15; i <= 0; i++) {
        MEM_DispInfo(i, -99, 0, 0, NULL, NULL);
    }
    printf("\n//////// Type2 ////////\n", MEM_GetFree());
    for (i = 0; i < 38; i++) {
        MEM_DispInfo(-99, i, 0, 0, NULL, tbl);
    }
    printf("\n//////// Type2 is Default ////////\n", MEM_GetFree());
    for (i = -15; i <= 0; i++) {
        MEM_DispInfo(i, 0, 0, 0, NULL, NULL);
    }
    printf("\nMem Free = %x\n", MEM_GetFree());
    printf("Max Free = %x\n", MEM_GetMaxFree());
    MEM_DispSeparateInfo(0);
}

/*
================
game_DispProcTime

Reads the timers. Nothing is printed any more
================
*/
void game_DispProcTime(void)
{
    int i;

    printf("\n+++++ Proc Time +++++\n\n");
    for (i = 0; i < 16; i++) {
        printf("%2d: %10.4f\n", i, Timer_Get(i) / 256.0f);
    }
    printf("\n+++++++++++++++++++++\n\n");
}

/*
================
game_TossUp

Counts down to the toss and throws the ball up. When camera 8 shows the service, it sees a false ball first
("inchiki"), antcp_ball[0], and the play stands still until inchiki_ball_timer runs out: see game_ServiceExecution
================
*/
void game_TossUp(Game *game, PLYR *plyr)
{
    float ang;
    GameTossUpInfo *info;
    MagVec v;

    if (--game->toss_up_timer <= 0) {
        ang = plyr->end == 0 ? 0.0f : 180.0f;
        if (game->panm[plyr->no].index == 224) {
            info = &game_toss_up_info[8];
        } else {
            info = &game_toss_up_info[plyr->save.service_form];
        }
        v = info->v;
        if (plyr->save.lefty) {
            v.x *= -1.0f;
        }
        Magvec_RotateY(&game->ball.v, &v, ang);
        game->ball.pv = game->ball.v;
        game->ball.stat = 2;
        game->toss_up_timer = info->impact;

        if (game->cur_calg->alg_no == 8) {
            *game->antcp_ball = game->ball;
            SET_VECTOR(&game->antcp_ball->v, 0.0f, 0.2f, 0.0f);
            SET_VECTOR(&game->antcp_ball->axis, -1.0f, 1.0f, 0.0f);
            Magvec_NormalVector(&game->antcp_ball->axis, &game->antcp_ball->axis);
            game->antcp_ball->rs = 8.0f;
            game->inchiki_ball_timer = 120;
        }
    }
}

/*
================
game_PauseMenuExec

One frame of the pause menu. Returns whether the play stands still. Cross takes an entry: 0 go on, 1 leave the match,
after a question, 2 help
================
*/
BOOL game_PauseMenuExec(Game *game)
{
    unsigned int btn;

    if (game->phase != 26 || game->timer < 3) {
        return 0;
    }

    if (game->pause_mode == 0) {
        return FALSE;
    }
    if (game->pause_mode == 2) {
        game->pause_mode = 3;
    }
    btn = (int) IPT_pad[game->pause_pad_no].btn_e;
    if (btn & 0x800) {
        if (game->pause_csr == 0) {
            game->hide_game2d_flag = 0;

            game->pause_mode = -1;
        } else if (game->pause_csr == 1 && !game->hide_game2d_flag && game->pause_mode != 3) {
            game->next_phase = 33;
        }
        return 0;
    } else {
        if (!game->hide_game2d_flag) {
            if (btn & 0x11000) {
                if (--game->pause_csr < 0) {
                    game->pause_csr = 1;
                }
            } else if (btn & 0x24000) {
                if (++game->pause_csr >= 2) {
                    game->pause_csr = 0;
                }
            }
        } else if (IPT_pad[game->pause_pad_no].btn_r & 0x4000) {
            // nothing under this test in the release; 2001, line 3546: the same
        }
    }

    game->pause_timer++;
    return TRUE;
}

/*
================
game_SetGamePad

Gives each player their pad. The right stick works as the shot buttons: up a lob, down a slice, right topspin, left
flat. shot_mask takes buttons away
================
*/
void game_SetGamePad(Game *game)
{
    int i;
    int j;
    PLYR *plyr;

    for (i = 0; i < game->plyr_num; i++) {
        plyr = &game->plyr[i];
        if (plyr->is_cpu) {
            game->pad[i].btn = game->pad[i].btn_e = 0;
            game->pad[i].ax = game->pad[i].ay = 0;
        } else {
            if (game->plyr_ptn == 5) {    // doubles, a person on each side: 0 and 2
                j = i != 0;
            } else {
                j = i;
            }
            game->pad[i] = IPT_pad[j];
        }
    }
}

/*
================
game_SetReplayCalg

Chooses the camera that shows the last shots in one go. Newest events in which nobody hit the ball are left out
================
*/
void game_SetReplayCalg(Game *game)
{
    Cam *cam;
    Calg *calg;

    game_CamSetCurIdx(game, 2);
    calg = game->cur_calg;
    cam = calg->cam;
    CAM_SetDefaultFocus(cam);
    CAM_SetNearClip(cam, 1.0f);
    if (game->rply_event_num >= 2 && RANDOM() % 100 >= 11) {
        calg->next_alg_no = 14;
        game->rply_event_mode = 2;
    } else if (game->rply_event_num == 2 && game->ball.shot_type != 3 && RANDOM() % 100 >= 51) {
        calg->next_alg_no = 6;
        game->rply_event_mode = 0;
    } else {
        calg->next_alg_no = 12;
        game->rply_event_mode = 1;
    }
}

/*
================
game_ChkForeSgn

Decides whether the player takes the ball with the forehand (1) or the backhand (-1), by the side on which it passes
================
*/
void game_ChkForeSgn(Game *game, int plyr_no)
{
    PLYR *plyr;
    BALL *ball;
    MagVec v1;
    MagVec v2;
    MagVec otr;

    plyr = &game->plyr[plyr_no];
    if (plyr->lock) {
        return;
    }
    ball = &game->ball;
    if (ball->stat == 0 || ball->stat == 2 || game->antcp_time <= 0) {
        plyr->fore_sgn = HAND_SIGN(plyr);
        return;
    }

    v1 = ball->v;
    if (Magvec_GetSizeVectorXZ(&v1) == 0.0f) {
        RwV3dSub(&v1, &ball->drop_p, &ball->p0);
        if (Magvec_GetSizeVectorXZ(&v1) == 0.0f) {
            plyr->fore_sgn = HAND_SIGN(plyr);
            return;
        }
    }

    RwV3dSub(&v2, &plyr->p, &ball->p);
    v1.y = v2.y = 0.0f;
    RwV3dCrossProduct(&otr, &v1, &v2);
    plyr->fore_sgn = (otr.y < 0.0f ? 1 : -1) * HAND_SIGN(plyr);
}

/*
================
game_RotateRplyEventBuf

Makes room for a new event at 7
================
*/
void game_RotateRplyEventBuf(Game *game)
{
    int i;

    for (i = 0; i < 3; i++) {
        game->rply_event[i] = game->rply_event[i + 1];
    }
    game->rply_event[i].start = game->rply_event[i].end = 0;
}

/*
================
game_RecordReplayAnim

Records this frame: for each player the animations, the place and the angles, and the ball. Also keeps rply_event: an
event begins with a swing (game_AnmCheckShot returns 1) or the toss, and ends with the swing (2) or the next event
================
*/
void game_RecordReplayAnim(Game *game)
{
    int plyr_no;
    int i;
    int j;
    int cur;
    GameRplyAnim *rply;
    RhSkinAnimSkin *animskin;
    RHSKINANIMDATA *skinanimdata;
    MagMtx *mtx;
    MagVec p;    // unused in the original as well: the debug info lists it and the stack frame has room for it

    cur = game->rply_anm_rec_cur;
    for (plyr_no = 0; plyr_no < game->plyr_num; plyr_no++) {
        rply = &game->rply_anm[plyr_no][cur];
        animskin = game->panm[plyr_no].skin[0];
        skinanimdata = animskin->skinanimdata;
        if (!skinanimdata) {
            printf("moke");
        }

        for (i = 0; i < 4; i++) {
            if (!skinanimdata || *skinanimdata->name == '\0') {
                rply->anm_no[i] = -1;
            } else {
                for (j = 0;; j++) {
                    if (!game_anim_name[j]) {
                        j = -1;
                        break;
                    } else if (!strcmp(game_anim_name[j], skinanimdata->name)) {
                        break;
                    }
                }
                if (j < 0) {
                    rply->anm_no[i] = -1;
                } else {
                    rply->anm_no[i] = j;
                    rply->time[i] = skinanimdata->skeleton->currentTime;
                    rply->weight[i] = skinanimdata->weight;
                    rply->speed[i] = skinanimdata->speed;
                }
                skinanimdata = skinanimdata->next;
            }
        }
        rply->p = game->plyr[plyr_no].p;
        rply->rot = game->panm[plyr_no].rot.cur;
        mtx = RwFrameGetMatrix(RhSkinFrameGetFrame(animskin, 8));
        rply->racket_p = mtx->pos;
        rply->racket_at = mtx->at;
        rply->racket_up = mtx->up;
        rply->racket_right = mtx->right;
        rply->shoulder_rot = game->panm[plyr_no].shot.gap_angle.cur;
        if (game->rally_time >= 2) {
            if (game->plyr[plyr_no].stat == 1) {
                i = game->toss_up_timer == 1 && game->ball.stat == 0;
            } else {
                i = game_AnmCheckShot(game, plyr_no);
            }
            j = 3;
            if (i == 1) {
                if (game->rply_event[j].end == -1) {
                    game->rply_event[j].end = game->rally_time;
                    game->rply_event_num = MIN(4, game->rply_event_num + 1);
                }
                game_RotateRplyEventBuf(game);
                game->rply_event[j].plyr_no = plyr_no;
                game->rply_event[j].start = game->rally_time;
                game->rply_event[j].end = -1;
                game->rply_event[j].rply_top = cur;
                if (game->rally_time == 0) {
                    printf("rally time is 0!!\n");
                }
            } else if (i == 2) {
                if (game->rply_event[j].end == -1) {
                    game->rply_event[j].end = game->rally_time;
                    game->rply_event_num = MIN(4, game->rply_event_num + 1);
                    if (game->rally_time == 1) {
                        printf("rally time is 1!!\n");
                    }
                }
            }
        }
    }
    game->rply_ball[cur] = game->ball.p;
    game->rply_ball_r[cur] = game->ball.r;
    game->rply_anm_rec_cur = (cur + 1) % 600;
    game->rply_anm_num = MIN(600, game->rply_anm_num + 1);
}

/*
================
game_WatchBall

Turns the head towards the ball, or during a rally towards where it was 5 frames ago. The head goes 60 degrees to the side
at most, and slowly back to the front once the ball is behind the player
================
*/
void game_WatchBall(Game *game, PLYR *plyr, RhSkinAnimSkin *animskin)
{
    static MagVec vvv = { 1.0f, 0.0f, 0.0f };
    static int bone_no = 21;
    float ang0;
    float ang;
    float ang_d;
    MagVec v;
    RpSkinSkeleton *ske;
    RpSkinFrame *frm;
    RwFrame *frame;
    int j;

    if (game->phase == 28) {
        return;
    }
    if (plyr->stat == 0 || plyr->stat == 1) {
        return;
    }
    if (animskin->skinanimdata) {
        frame = RhSkinFrameGetFrame(animskin, bone_no);
        SET_VECTOR(&v, 0.0f, 1.0f, 0.0f);
        RwV3dTransformVectors(&v, &v, 1, RwFrameGetMatrix(frame));
        ang0 = RAD2DEG(atan2f(v.x, -v.z));

        if (game->ball.stat == 4 && game->phase != 27) {
            j = 5;

            j = MAX(0, MIN(game->antcp_time, game->ball.time - j));
            RwV3dSub(&v, &game->antcp_ball[j].p, &plyr->p);
        } else {
            RwV3dSub(&v, &game->ball.p, &plyr->p);
        }
        ang_d = UTL_Adj180(RAD2DEG(atan2f(v.x, -v.z)) - ang0) * 0.7f;
        if (fabsf(ang_d) > 80.0f && plyr->ball->p.z * (plyr->end == 0 ? 1.0f : -1.0f) < fabsf(plyr->p.z)) {
            ang_d = SIGN(ang_d) * 80.0f;
        }
        if (fabsf(ang_d) <= 80.0f) {
            if (fabsf(ang_d) > 60.0f) {
                ang_d = SIGN(ang_d) * 60.0f;
            }
            plyr->face_ang = plyr->face_ang * 0.6f + ang_d * 0.4f;
        } else {
            plyr->face_ang *= 0.6f;
            if (fabsf(plyr->face_ang) < 3.0f) {
                plyr->face_ang = 0.0f;
            }
        }
    }
    if (plyr->face_ang != 0.0f) {
        ske = animskin->skin->pCurrentSkeleton;
        frm = (RpSkinFrame *) (ske + 1);
        ang = plyr->face_ang * (plyr->save.lefty ? -1.0f : 1.0f);
        RtQuatRotate(&frm[bone_no].q, &vvv, ang, rwCOMBINEPOSTCONCAT);
        RpSkinUpdateMatrices(animskin->skin);
    }
}

/*
================
game_BoneRotate

Not called. A test: turns one bone of player 0 round and round. Up and down on the developers' pad choose the bone
================
*/
void game_BoneRotate(Game *game, PLYR *plyr, RhSkinAnimSkin *animskin)
{
    static MagVec vvv = { 0.0f, 0.0f, 1.0f };
    static int bone_no = 5;
    static int bone_no2 = 13;    // not used
    float ang;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    float ang_d;    // unused as well
    MagVec v;
    RpSkinSkeleton *ske;
    RpSkinFrame *frm;
    RwFrame *frame;
    MagMtx mtx;
    MagMtx mtx2;
    int j;    // unused as well

    if (plyr->no) {
        return;
    }
    if (IPT_dbg_pad->btn_e & 0x1000) {
        bone_no = MAX(0, bone_no - 1);
        printf("bone_no = %d\n", bone_no);
    } else if (IPT_dbg_pad->btn_e & 0x4000) {
        bone_no = MIN(35, bone_no + 1);
        printf("bone_no = %d\n", bone_no);
    }
    if (game->timer % 360 == 0) {
        frame = RhSkinFrameGetFrame(animskin, bone_no);
        mtx = *RwFrameGetMatrix(frame);
        RwMatrixInvert(&mtx2, &mtx);
        SET_VECTOR(&v, 0.0f, 0.0f, 1.0f);
        Magmtx_TransformRot(&mtx2, &vvv, &v);
    }
    ske = animskin->skin->pCurrentSkeleton;
    frm = (RpSkinFrame *) (ske + 1);
    RtQuatRotate(&frm[bone_no].q, &vvv, game->timer % 360, rwCOMBINEPOSTCONCAT);
    RpSkinUpdateMatrices(animskin->skin);
}

/*
================
game_ReplayAnim

Shows the frame rply_anm_cur and goes on by add_time frames. Animations that run already are only moved on, unless they
are other ones than in the recording
================
*/
void game_ReplayAnim(Game *game, int add_time)
{
    int plyr_no;
    int i;
    int j;
    int cur;
    int lod;
    int same;
    int size;
    int loop;
    PANM *panm;
    GameRplyAnim *rply;
    RhSkinAnimSkin *animskin;
    RHSKINANIMDATA *skinanimdata;
    MagMtx mtx;
    RpSkinSkeleton *ske0;
    RpSkinSkeleton *ske1;
    RpSkinSkeleton *ske2;    // unused
    BOOL first;

    if (game->timer >= game->rply_anm_num) {
        return;
    }
    cur = game->rply_anm_cur;
    for (plyr_no = 0; plyr_no < game->plyr_num; plyr_no++) {
        rply = &game->rply_anm[plyr_no][cur];
        panm = &game->panm[plyr_no];
        if (game->rally_time == game->rply_event[game->rply_event_idx].start) {
            first = 1;
        } else {
            first = 0;
        }
        if (first || plyr_no == game->rply_plyr_no || UTL_IsInScreen(&game->plyr[plyr_no].p, 2.0f)) {
            lod = 0;
            animskin = panm->skin[lod];

            skinanimdata = animskin->skinanimdata;
            if (first) {
                same = 0;
            } else {
                same = 1;
                for (i = 0; i < 4; i++) {
                    j = rply->anm_no[i];
                    if (!skinanimdata || *skinanimdata->name == '\0') {
                        if (j >= 0) {
                            same = 0;
                        } else {
                            // nothing under this test in the release
                        }

                        break;
                    } else if (j < 0) {
                        same = 0;
                        break;
                    }

                    if (strcmp(skinanimdata->name, game_anim_name[j])) {
                        same = 0;
                        break;
                    }

                    skinanimdata = skinanimdata->next;
                }
            }
            if (same) {
                skinanimdata = animskin->skinanimdata;
                for (i = 0; i < 4; i++) {
                    if (!skinanimdata || *skinanimdata->name == '\0') {
                        break;
                    }
                    skinanimdata->weight = rply->weight[i];
                    skinanimdata->speed = rply->speed[i];
                    skinanimdata = skinanimdata->next;
                }
                RhSkinAnimAddTime(animskin, 1000.0f / 60.0f);
            } else {
                skinanimdata = animskin->skinanimdata;

                RhSkinAnimStopAllAnims(animskin);
                for (i = 0; i < 4; i++) {
                    j = rply->anm_no[i];
                    if (j < 0) {
                        break;
                    }
                    if (j >= 0 && j < 14) {
                        loop = 1;
                    } else {
                        loop = 0;
                    }
                    RhSkinAnimDirectStartAnim(animskin, game_anim_name[j], rply->time[i], 1000.0f, rply->speed[i],
                            rply->weight[i], loop, 0);
                }

                skinanimdata = animskin->skinanimdata;
                for (i = 0; i < 4; i++) {
                    if (!skinanimdata || *skinanimdata->name == '\0') {
                        break;
                    }
                    skinanimdata->flag |= 8;
                    skinanimdata = skinanimdata->next;
                }
                RhSkinAnimAddTime(animskin, 0.0f);
            }
            if (rply->anm_no[0] < 216 || rply->anm_no[0] >= 225) {
                game_WatchBall(game, &game->plyr[plyr_no], animskin);
            }
            game_AnmRplyRotShoulder(game, plyr_no, animskin);

            ske0 = panm->skin[0]->skin->pCurrentSkeleton;
            ske1 = panm->skin[1]->skin->pCurrentSkeleton;
            size = (int) &((RpSkinFrame *) (ske0 + 1))[ske0->numBones] - (int) (ske0 + 1);
            memcpy(ske1 + 1, ske0 + 1, size);
            RpSkinUpdateMatrices(panm->skin[1]->skin);
            if (panm->skin[2]) {
                ske2 = panm->skin[2]->skin->pCurrentSkeleton;
                memcpy(ske2 + 1, ske0 + 1, size);
                RpSkinUpdateMatrices(panm->skin[2]->skin);
            }
        }

        game->plyr[plyr_no].pp = game->plyr[plyr_no].p;
        game->plyr[plyr_no].p = rply->p;
        RwV3dSub(&game->plyr[plyr_no].v, &game->plyr[plyr_no].p, &game->plyr[plyr_no].pp);

        for (i = 3; i > 0; i--) {
            game->racket_mtx[plyr_no][i] = game->racket_mtx[plyr_no][i - 1];
        }
        Magmtx_InitMatrix(&mtx);
        mtx.at = rply->racket_at;
        mtx.up = rply->racket_up;
        mtx.right = rply->racket_right;
        if (game->plyr[plyr_no].save.lefty) {
            RwV3dScale(&mtx.right, &mtx.right, -1.0f);
        }
        RwMatrixOrthoNormalize(&game->racket_mtx[plyr_no], &mtx);
        game->racket_mtx[plyr_no][0].pos = rply->racket_p;
        panm->rot.cur = rply->rot;
        PANM_SetRotation(panm, panm->rot.cur, 1);
        PANM_SetPosition(panm);
    }
    game->ball.pp = game->ball.p;
    game->ball.p = game->rply_ball[cur];
    game->ball.r = game->rply_ball_r[cur];

    RwV3dSub(&game->ball.v, &game->ball.p, &game->ball.pp);
    game->rply_anm_cur = (cur + add_time) % 600;
}

/*
================
game_AnmStopAtOnce

Ends a player's animation in this frame, where it stands
================
*/
void game_AnmStopAtOnce(Game *game, int plyr_no)
{
    PANM *panm;

    panm = &game->panm[plyr_no];
    PANM_CorrectPosition(panm);
    if (RhSkinAnimIsPlaying(panm->skin[0])) {
        RhSkinAnimStopAllAnims(panm->skin[0]);
    }
    panm->blend.prev_index = panm->blend_index;
    panm->prev_index = panm->index;
    panm->index = panm->blend_index = -1;
    panm->play.wait = 0;
}

/*
================
game_StopReplayAnim

Stops the animations of all players
================
*/
void game_StopReplayAnim(Game *game)
{
    int plyr_no;
    int i;    // unused
    int j;    // unused
    int cur;    // unused
    int lod;    // unused
    PANM *panm;    // unused
    RHSKINANIMDATA *skinanimdata;    // unused

    for (plyr_no = 0; plyr_no < game->plyr_num; plyr_no++) {
        game_AnmStopAtOnce(game, plyr_no);
        game->anm_stop[plyr_no] = 0;
    }
}

/*
================
game_InitRplyEvent

Forgets the recording, at the start of a rally
================
*/
void game_InitRplyEvent(Game *game)
{
    int i;

    game->rply_anm_rec_cur = game->rply_anm_num = 0;
    game->rply_event_idx = 0;
    game->rply_event_num = 0;
    for (i = 0; i < 4; i++) {
        game->rply_event[i].start = game->rply_event[i].end = 0;
    }
    for (i = 0; i < game->plyr_num; i++) {
        game->anm_stop[i] = 0;
    }
}

/*
================
game_PrepareRplyEvent

Chooses what the replay shows and by which cameras. Returns -1 if there is nothing to show
================
*/
int game_PrepareRplyEvent(Game *game)
{
    int i;    // unused as well
    int last;

    last = 3;
    if (game->rply_event[last].end == -1) {
        game->rply_event[last].end = game->rally_time_rec - 30;
        game->rply_event_num = MIN(4, game->rply_event_num + 1);
    }
    if (game->rply_event_num == 0) {
        return -1;
    }
    if (game->rply_event[last].end < game->last_drop_time + 30) {
        game->rply_event[last].end = game->last_drop_time + 30;
    }
    game_SetReplayCalg(game);

    game->rply_event_idx = 4 - game->rply_event_num;
    if (game->rply_event_mode == 1) {
        game->rply_event_idx = 4 - MIN(2, game->rply_event_num);
        game->rply_plyr_no = game->rply_event[last].plyr_no;
    } else {
        game->rply_plyr_no = game->rply_event[game->rply_event_idx].plyr_no;
    }
    game->rply_anm_cur = game->rply_event[game->rply_event_idx].rply_top;
    game->rally_time = game->rply_event[game->rply_event_idx].start;
    return 0;
}

/*
================
game_ChkRplyCancelByBtn

Returns 1 when a player skips the replay, or the emotions after it, with cross. The emotions can't be skipped for 60
frames after a game or a set, and for 1000 after the match. In mode 10 L1 or R1 must be held as well
================
*/
BOOL game_ChkRplyCancelByBtn(Game *game)
{
    int pad_disable_time;
    int i;
    int j;

    if (game_IsSkipSceneOk()) {
        pad_disable_time = 0;
        if (game->score_result == 3) {
            pad_disable_time = 1000;
        } else if (game->score_result) {
            pad_disable_time = 60;
        }
        if (game->timer > pad_disable_time) {
            game_SetGamePad(game);
            j = MAX(1, game->plyr_num - game->cpu_num);
            for (i = 0; i < j; i++) {
                if (IPT_pad[i].btn_e & 0x20) {
                    if (game->rply_event_mode == 3) {
                        if (IPT_pad[i].btn & 0xC) {
                            return 1;
                        }
                    } else {
                        return 1;
                    }
                }
            }
        }
    }

    return 0;
}

/*
================
game_DbgProc

The developers' keys: select on the second debug pad looks through the memory. Their own camera (5) gets the position
of the one in use
================
*/
void game_DbgProc(Game *game)
{
    if (IPT_dbg_pad2->btn_e & 0x100) {
        // nothing under this test in the release; 2001, line 3665: the same
    }

    if (IPT_dbg_pad2->btn_e & 0x100) {
        game_DispMemInfo();
    }

    if (game->cam_idx == 3 && game->cur_calg) {
        game->cur_calg->wk_v0 = game->cam[game->cam_idx_in_game].p;
        game->cur_calg->wk_v1 = game->cam[game->cam_idx_in_game].r;
        CALG_SetFocus(game->cur_calg, game->calg[game->cam_idx_in_game].focus_x);
    }
}

/*
================
game_CheckPause

Start (0x800) pauses the match. Any of the people playing can do it, and has the menu then
================
*/
void game_CheckPause(Game *game)
{
    int i;
    int j;

    if (game->next_phase >= 0 || game->pause_mode) {
        return;
    }

    if (game->phase != 26) {
        return;
    } else if (!game_IsSkipSceneOk()) {
        return;
    }

    j = MAX(1, game->plyr_num - game->cpu_num);
    for (i = 0; i < j; i++) {
        if (IPT_pad[i].btn_e & 0x800) {
            game->pause_mode = 1;
            game->pause_pad_no = i;
            game->pause_csr = 0;
            game->pause_timer = 0;
        }
    }
}

/*
================
game_ManipulateDbgLight

Changed the lights of the court with the second debug pad: dbg_csr1 is the light, dbg_csr2 the part of its colour. The
return at the top turns it off

What follows the return leaves no instructions, only the stack of the six locals (144 bytes) and the length in lines. It
is taken from the Japanese Hard Hitter 2 (SLPS-20173, December 2001), whose compiler kept such code. There the function
has the same return, on line 3730, and the same number of lines. guess: the numbers and the statements are still those of that release
================
*/
void game_ManipulateDbgLight(Game *game)
{
    return;

    if (IPT_dbg_pad2->btn & 0x40) {
        MagVec v;
        MagVec yv;
        MagVec rv;
        MagCol *col_p;
        MagMtx mtx;
        unsigned char *p8;

        col_p = &game->court_lgt[game->dbg_csr1]->col;
        if (game->dbg_csr2 == 0) {
            p8 = &col_p->red;
        } else if (game->dbg_csr2 == 1) {
            p8 = &col_p->green;
        } else {
            p8 = &col_p->blue;
        }
        if (IPT_dbg_pad2->btn & 0x1000) {
            *p8 = MAX(0, *p8 - 2);
        } else if (IPT_dbg_pad2->btn & 0x4000) {
            *p8 = MIN(255, *p8 + 2);
        }
        LGT_ReflectColor(game->court_lgt[game->dbg_csr1]);
        if (IPT_dbg_pad2->btn_r & 0x8000) {
            game->dbg_csr2 = MAX(0, game->dbg_csr2 - 1);
        } else if (IPT_dbg_pad2->btn_r & 0x2000) {
            game->dbg_csr2 = MIN(2, game->dbg_csr2 + 1);
        }
        if (game->dbg_csr1 > 0) {    // 0 is the ambient light, which has no direction
            if (IPT_dbg_pad2->btn & 0xF0000) {
                v = game->court_lgt[game->dbg_csr1]->v;
                if (IPT_dbg_pad2->btn & 0x40000) {
                    Magvec_RotateY(&v, &v, 4.0f);
                } else if (IPT_dbg_pad2->btn & 0x80000) {
                    Magvec_RotateY(&v, &v, -4.0f);
                }
                if (IPT_dbg_pad2->btn & 0x30000) {
                    SET_VECTOR(&yv, 0.0f, 1.0f, 0.0f);
                    RwV3dCrossProduct(&rv, &yv, &v);
                    Magmtx_InitMatrix(&mtx);
                    if (IPT_dbg_pad2->btn & 0x10000) {
                        Magmtx_Rotate(&mtx, &rv, 4.0f);
                    } else {
                        Magmtx_Rotate(&mtx, &rv, -4.0f);
                    }
                    Magmtx_Transform(&mtx, &v, &v);
                }
                LGT_SetDirPos(game->court_lgt[game->dbg_csr1], &v, NULL);
                game->court_lgt[game->dbg_csr1]->v = v;
            }
        }
        return;
    }
    if (IPT_dbg_pad2->btn_r & 0x1000) {
        game->dbg_csr1 = MAX(0, game->dbg_csr1 - 1);
    } else if (IPT_dbg_pad2->btn_r & 0x4000) {
        game->dbg_csr1 = MIN(4, game->dbg_csr1 + 1);
    }
    if (IPT_dbg_pad2->btn_r & 0x8000) {
        game->dbg_csr2 = MAX(0, game->dbg_csr2 - 1);
    } else if (IPT_dbg_pad2->btn_r & 0x2000) {
        game->dbg_csr2 = MIN(2, game->dbg_csr2 + 1);
    }
}

/*
================
game_ChgCamera

Left and right change the camera during a match: 0 to 3 in singles, 0 to 2 in doubles. Not while the ball is being
tossed up for a service that has a camera of its own
================
*/
void game_ChgCamera(Game *game)
{
    int idx;    // unused in the original as well: the debug info lists it and the stack frame has room for it

    if (IPT_dbg_pad->btn_e & 0xA000) {
        if (game->phase == 26 && (game->plyr[game->score.server].stat != 1 || game->cur_calg->alg_no == 0
                || game->cur_calg->alg_no == 10)) {
            game->cam_idx_in_game ^= 1;
            game_CamSetCurIdx(game, game->cam_idx_in_game);
        }
    }
}

/*
================
game_StopAllPlyrAnim

Has all players' animations ended after this frame
================
*/
void game_StopAllPlyrAnim(Game *game)
{
    int j;

    for (j = 0; j < game->plyr_num; j++) {
        game->anm_stop[j] = 1;
    }
}

/*
================
game_InitRecord
================
*/
void game_InitRecord(Game *game)
{
    int i;

    for (i = 0; i < 2; i++) {
        memset(&game->record[i], 0, sizeof(game->record[i]));
    }
}

/*
================
game_IsOtherCsrExist

While characters are chosen: returns whether player plyr_no can't take character cn, because someone else has it, or
because it is an empty place of the saved ones (15 to 18). Players who are still choosing (0x40) and whose turn hasn't
come don't count
================
*/
BOOL game_IsOtherCsrExist(Game *game, int pad, int plyr_no, int cn)
{
    int cn2;
    int i;
    int slcting;
    BOOL active_cpu = TRUE;

    cn &= 0x3F;

    if (pad && cn >= 8 && cn < 12) {
        i = cn - 8;
        if (game->plyr_save_buf[i].type < 0) {
            return TRUE;
        }
    }

    slcting = 0xC0;
    for (i = 0; i < game->plyr_num; i++) {
        cn2 = game->plyr[i].chara_no;
        if (cn2 & slcting) {
            if (i == 0 && game->plyr_ptn != 6) {
                active_cpu = FALSE;
            } else if (i == 2 && game->plyr_ptn == 6) {
                active_cpu = FALSE;
            } else if (game->plyr[i].is_cpu) {
                if (active_cpu) {
                    active_cpu = FALSE;
                } else if (game->plyr_ptn == 5) {
                    if (i == 1 && (game->plyr[0].chara_no & slcting)) {
                        continue;
                    } else if (i == 3 && (game->plyr[2].chara_no & slcting)) {
                        continue;
                    }
                } else {
                    continue;
                }
            }
        }

        if (i != plyr_no) {
            cn2 &= 0x3F;
            if (cn == cn2) {
                return TRUE;
            }
        }
    }
    return FALSE;
}

/*
================
game_GetCharaSlctActiveCpu

Returns the first player of the computer whose character isn't chosen yet, or -1
================
*/
int game_GetCharaSlctActiveCpu(Game *game)
{
    int i;

    for (i = 0; i < game->plyr_num; i++) {
        if (game->plyr[i].is_cpu && (game->plyr[i].chara_no & 0x40)) {
            break;
        }
    }
    if (i >= game->plyr_num) {
        i = -1;
    }
    return i;
}

/*
================
game_AvoidCharaBatting

Moves a player who is about to choose to a character that nobody has: their own if it is free, or else the first free
one ("batting": a clash)
================
*/
void game_AvoidCharaBatting(Game *game, int plyr_idx)
{
    int i;
    int j;
    int cn;
    int cn2;
    BOOL first;

    i = plyr_idx;
    if (i < 0) {
        return;
    }
    cn = game->plyr[i].chara_no & 0x3F;
    first = TRUE;

    while (1) {
        for (j = 0; j < game->plyr_num; j++) {
            if (i == j) {
                continue;
            }
            cn2 = game->plyr[j].chara_no;
            if (game->plyr_ptn == 5) {
                if (j == 1 && (game->plyr[0].chara_no & 0x40)) {
                    continue;
                } else if (j == 3 && (game->plyr[2].chara_no & 0x40)) {
                    continue;
                }
            } else {
                if (game->plyr[j].is_cpu && (cn2 & 0x40)) {
                    continue;
                }
            }
            cn2 &= 0x3F;
            if (cn2 != cn) {
                continue;
            }
            break;
        }

        if (j < game->plyr_num) {
            if (first) {
                cn = 0;
                first = FALSE;
            } else {
                cn++;
            }
        } else {
            break;
        }
    }

    game->plyr[i].chara_no = cn | 0x40;
}

/*
================
game_ChrSlctGetName

The name of the character that a player has chosen or stands on, "" for an empty place
================
*/
char *game_ChrSlctGetName(Game *game, int plyr_no)
{
    static char *empty = "";
    PLYR_SAVE *save;
    int cn;

    cn = game->plyr[plyr_no].chara_no & 0x3F;
    if (cn < 8) {
        return PLYR_GetName(cn);
    } else {
        if (cn < 12) {
            save = &game->plyr_save_buf[cn - 8];
            if (save->type < 0) {
                return empty;
            } else {
                return save->name;
            }
            return;
        }
        return empty;
    }
}

/*
================
game_SetNewCharaParam

For a player whom the user has made
================
*/
void game_SetNewCharaParam(Game *game)
{
    static float ck_tbl[4] = { 1.0f, 0.6f, 0.8f, 0.4f };
    PLYR *plyr;
    PLYR_SAVE *save;

    plyr = game->plyr;
    save = &plyr->save;

    plyr->chara_no = 8;
    save->return_wait_form = RANDOM() % 8;
    save->weak_side_sgn = -1;
    save->concentration_k = ck_tbl[save->type];
    save->growing = 1;
    PLYR_InitSkillParam(plyr);
    PLYR_SetConcentrationSkill(plyr);
    game->make_pow_tbl_sw = 1;
}

/*
================
game_SetGrowthInfo

Works out six values from 0 to 1000 from the skills, for the display and for game_GetLevel: serve, forehand, backhand, volley, smash
and footwork. idx says when: 0 at the start of the career, 1 and 2 before and after a week's growth
================
*/
void game_SetGrowthInfo(Game *game, int idx)
{
    PLYR_SKILL_PARAM *skl;
    GameGrowth *g;
    float s;
    float s1;
    float s2;
    float s3;
    float n;
    float *pf;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    float f;
    int a1;
    int a2;
    int a3;
    int a4;
    int i;

    g = &game->growth[idx];
    skl = &game->plyr[0].save.skill;

    s = n = 0.0f;
    for (a1 = 0; a1 < 2; a1++) {
        for (a2 = 0; a2 < 2; a2++) {
            for (a3 = 0; a3 < 3; a3++) {
                for (a4 = 0; a4 < 3; a4++) {
                    s1 = skl->serve[a1][a2][a3][a4].speed;
                    s2 = skl->serve[a1][a2][a3][a4].spin;
                    s3 = skl->serve[a1][a2][a3][a4].accuracy;
                    f = s1 * 0.2f + s2 * 0.1f + s3 * 0.7f;
                    s += f;
                    n += 1.0f;
                }
            }
        }
    }
    g->serve = s * 1000.0f / n;

    s = n = 0.0f;
    for (a2 = 0; a2 < 2; a2++) {
        for (a3 = 0; a3 < 3; a3++) {
            for (a4 = 0; a4 < 5; a4++) {
                s1 = skl->stroke[0][a2][a3][a4].speed;
                s2 = skl->stroke[0][a2][a3][a4].spin;
                s3 = skl->stroke[0][a2][a3][a4].accuracy;
                f = s1 * 0.3f + s2 * 0.1f + s3 * 0.6f;
                s += f * f;
                n += 1.0f;
            }
        }
    }
    g->fore = s * 1000.0f / n;

    s = n = 0.0f;
    for (a2 = 0; a2 < 2; a2++) {
        for (a3 = 0; a3 < 3; a3++) {
            for (a4 = 0; a4 < 5; a4++) {
                s1 = skl->stroke[1][a2][a3][a4].speed;
                s2 = skl->stroke[1][a2][a3][a4].spin;
                s3 = skl->stroke[1][a2][a3][a4].accuracy;
                f = s1 * 0.3f + s2 * 0.1f + s3 * 0.6f;
                s += f * f;
                n += 1.0f;
            }
        }
    }
    g->back = s * 1000.0f / n;

    s = n = 0.0f;
    for (a1 = 0; a1 < 2; a1++) {
        for (a2 = 0; a2 < 2; a2++) {
            for (a3 = 0; a3 < 3; a3++) {
                for (a4 = 0; a4 < 3; a4++) {
                    s1 = skl->volley[a1][a2][a3][a4].speed;
                    s2 = skl->volley[a1][a2][a3][a4].spin;
                    s3 = skl->volley[a1][a2][a3][a4].accuracy;
                    f = s1 * 0.1f + s2 * 0.0f + s3 * 0.9f;
                    s += f * f;
                    n += 1.0f;
                }
            }
        }
    }
    g->volley = s * 1000.0f / n;

    s = n = 0.0f;
    for (a1 = 0; a1 < 2; a1++) {
        for (a2 = 0; a2 < 3; a2++) {
            s1 = skl->smash[a1][a2].speed;
            s2 = skl->smash[a1][a2].spin;
            s3 = skl->smash[a1][a2].accuracy;
            f = s1 * 0.1f + s2 * 0.1f + s3 * 0.8f;
            s += f * f;
            n += 1.0f;
        }
    }
    g->smash = s * 1000.0f / n;

    s = n = 0.0f;
    for (a1 = 0; a1 < 3; a1++) {
        s1 = skl->footwork[a1].top_speed;
        s2 = skl->footwork[a1].acceleration;
        f = s1 * 0.4f + s2 * 0.6f;
        s += f * f * f;
        n += 1.0f;
    }
    g->footwork = s * 1000.0f / n;

    s = 0.0f;
    pf = (float *) g;
    for (i = 0; i < 6; i++) {
        s += *pf++;
    }
    s += skl->half_volley * 500.0f;
    s += skl->rising_shot * 500.0f;
    s = MAX(0.0f, MIN(9999.0f, (s - 1500.0f) * 3.0f));
    printf("score --- %d : %d\n", idx, (int) s);
    if (idx == 2) {
        skl->point = (int) s;
    }
}

/*
================
game_BallBounce

The server's trick before the service: bounces the ball on the ground twice. The rest of the time the ball is in the
hand
================
*/
void game_BallBounce(Game *game)
{
    static int tt1 = 28;
    static int tt2 = 48;
    static int tt3 = 55;
    static int tt4 = 72;
    static MagVec fsv1 = { 0.005f, -0.1f, 0.0f };
    static MagVec fsv2 = { 0.0f, -0.1f, 0.0f };
    BALL *ball;
    PLYR *plyr;
    float y;
    MagVec v;
    int t;

    ball = &game->ball;
    plyr = &game->plyr[game->score.server];
    t = ball->time;
    if (t < tt1 || (t >= tt2 && t < tt3) || t >= tt4) {
        game_SetBallInHand(game);
        if (t >= tt4) {
            ball->stat = 0;
            ball->time = 0;
            return;
        }
    } else if (ball->time == tt1 || ball->time == tt3) {
        if (ball->time == tt1) {
            ball->v = fsv1;
        } else {
            ball->v = fsv2;
        }
        ball->v.x *= HAND_SIGN(plyr) * END_SIGN(plyr);
        ball->pv = ball->v;
    } else {
        ball->ppv = ball->pv;
        ball->pv = ball->v;
        RwV3dAdd(&v, &ball->pv, &ball->ppv);
        RwV3dScale(&v, &v, 0.5f);
        RwV3dAdd(&ball->p, &ball->p, &v);
        ball->v.y -= 9.8f / 60.0f / 60.0f;

        y = 0.0325f - 0.01f;
        if (ball->p.y < y && v.y < 0.0f) {
            ball->v.y *= -0.8f;
            ball->pv = ball->v;
            ball->p.y = y;
        }
    }
    ball->time++;
}

/*
================
game_FirstBoundProc

The ball bounces for the first time: in, out, fault or let. x and z are turned to the half where it should come down.
Calls and the crowd's reaction follow at once; the point is given later, in game_PointProc
================
*/
void game_FirstBoundProc(Game *game)
{
    float x;
    float z;
    int i;

    if (game->plyr[0].mode == 0) {
        i = game->turn ^ 1;
    } else {
        i = game->turn == 0 ? 2 : 0;
    }
    x = game->ball.p.x;
    z = game->ball.p.z * ((&game->plyr[i])->end == 0 ? -1.0f : 1.0f);
    if (game->ball.stat == 3) {
        if (!ADVANTAGE_COURT(&game->score)) {
            x *= -1.0f;
        }
        x *= END_SIGN(&game->plyr[game->score.server]);
        if (CORT_IsFault(x, z)) {
            game_SetDispJudgeTsk(game, game->score.second_service ? 2 : 1);
            if (z > 0.0f) {
                game_SndPlayJudge(game, 2);
            }
            if (game->score.second_service) {
                game->record[game->plyr[game->score.server].team].dbl_faults++;
            }
            game_NrtSetInfoOut(game, 0, 0, 0, 1);
            game_SndPlayEnv(game, 0);
            if (fabsf(z) > 6.4f && fabsf(x) <= game->court_width) {
                game_PlaySeParam(1015, 80, 60, 64);
            }
        } else {
            if (game->ball.let) {
                game_SetDispJudgeTsk(game, 0);
            } else {
                if (!game->score.second_service) {
                    game->record[game->plyr[game->score.server].team].sv1st_success++;
                }
            }
            game->ball.bound_in = 1;
        }
        if (!game->score.second_service) {
            game->record[game->plyr[game->score.server].team].sv1st_total++;
        }
    } else {
        if (CORT_IsOut(x, z)) {
            game_SetDispJudgeTsk(game, 3);
            game_NrtSetInfoOut(game, 0, 1, 1, 0);
            if (z > 0.0f) {
                game_SndPlayJudge(game, 0);
                game_NrtSetInfoOut(game, 0, 1, 0, 0);
            }
            game_SndPlayEnv(game, 0);
        } else {
            game->ball.bound_in = 1;
        }
    }
    game->mark_p = game->ball.p;
    game->mark_wait = 30;
    game->last_drop_time = game->rally_time;
    game->last_drop_p = game->ball.p;
    game_SetBallAto(game);

    if (game->game_mode == 0) {
        game->trng_ball[game->trng_tgt_no] = game->ball;
    }
}

/*
================
game_PointProc

The ball is dead. After a fault or a let the service is repeated (phase 29). Otherwise someone gets the point, and
phase_after_replay says where the match goes from here: 28 the next point, 27 the next game, 26 the next set, 34 the end
================
*/
void game_PointProc(Game *game)
{
    int cg;
    int ptype;
    int stype;
    int mtype;
    int chg_end;
    int cur_set;
    int i;

    cg = ptype = stype = mtype = chg_end = -1;
    if (game->ball.stat == 3) {
        if (!game->ball.bound_in) {
            if (!game->score.second_service) {
                for (i = 0; i < game->plyr_num; i++) {
                    game->anm_stop[i] = 1;
                }
                game->score.second_service = 1;
                game->scene_change = 1;
                game->next_phase = 24;
            }
        } else if (game->ball.let) {
            for (i = 0; i < game->plyr_num; i++) {
                game->anm_stop[i] = 1;
            }
            game->scene_change = 1;
            game->next_phase = 24;
        }
    }
    if (game->next_phase < 0) {
        game->phase_after_replay = -1;

        game->score_result = game_AddPoint(game);
        game_AddSkillShotCnt(game);

        switch (game->score_result) {
        case 0:
            ptype = 0;
            if (game->score.tie_break) {
                i = game->score.point[0] + game->score.point[1];
                if (i > 0 && i % 6 == 0) {
                    if (!game->vs_com_flag || game->option.change_end_sw) {
                        game->change_end = 1;
                    }
                }
            }
            if (game->score.set_compo == 0) {
                if (game->get_team != game->plyr[game->score.server].team) {
                    game->record[game->get_team].break_pnt_won++;
                }
            }
            if (Score_WhoseMatchPoint(&game->score) >= 0) {
                stype = 1;
            } else {
                if (Score_WhoseGamePoint(&game->score) == (game->plyr[game->score.server].team ^ 1)) {
                    stype = 0;    // break point
                }
            }
            game->phase_after_replay = 23;
            break;
        case 1:
            cur_set = game->score.set_cnt[0] + game->score.set_cnt[1];    // CURRENT_SET gives other code here
            if ((game->score.game_cnt[cur_set][0] + game->score.game_cnt[cur_set][1]) & 1) {
                if (!game->vs_com_flag || game->option.change_end_sw) {
                    game->change_end = 1;
                }
            } else if (game->score.game_cnt[cur_set][0] == 6 && game->score.game_cnt[cur_set][1] == 6) {
                game->score.tie_break = TRUE;
                stype = 4;    // tie-break
            }
            ptype = 1;
            game->phase_after_replay = 22;
            break;
        case 2:
            ptype = 2;
            game->phase_after_replay = 21;
            break;
        case 3:
            if (game->score.set_compo == 0) {    // in a match of one tie-break, each point against the service counts
                if (game->get_team != game->plyr[game->score.server].team) {
                    game->record[game->get_team].break_pnt_won++;
                }
            }
            game->phase_after_replay = 29;
            break;
        }
        if (game->score_result == 1 || game->score_result == 2 || game->score_result == 3) {
            if (game->get_team != game->plyr[game->score.server].team) {
                if (game->score.set_compo) {
                    game->record[game->get_team].break_pnt_won++;
                }
            }
        }
        if (game->change_end) {
            chg_end = 2;    // change of ends
        }

        if (game->phase_after_replay >= 0) {
            game->next_phase = 28;
            if (game->get_team == game->plyr[game->last_hitter].team) {
                if (game->score_result == 0) {
                    game->next_phase = 27;
                }
            }

            game_StopAllPlyrAnim(game);
            game->scene_change = 1;
        }
        game_NrtPoint(game, 1);
        game_SndPlayCount(game);
        game_SetDispPointTsk(game, ptype);
        game_SetDispSituationTsk(game, stype);
        game_SetDispSituationTsk(game, chg_end);
        game_SetDispWinLoseTsk(game);
    }
    game_CheckAdvice(game);
    game->ball.stat = 5;
}

/*
================
game_InitAdvice
================
*/
void game_InitAdvice(Game *game)
{
    memset(&game->advice, 0, sizeof(game->advice));
    game->advice.no = -1;
}

/*
================
game_MakeIcon

Its code can't be reached: in the release of 2001 it stands behind a `return;`, and here its texts are still in the
executable. It wrote the model of the memory card icon as text for the developers' converter, from logo1.dff to
logo4.dff into logo.mdl
================
*/
static void game_MakeIcon(int no)
{
    RpClump *clump[4];
    RpAtomic *atom[4];
    RpGeometry *geo[4];
    RpMorphTarget *mrp[4];
    RwTexCoords *txc[4];
    RpMaterial **mat[4];
    int tri_num[4];
    RwV3d *v;
    RwRGBA *col;
    int i;
    int j;
    int k;
    int mi;
    int n;
    int ic;
    int fd;
    int len;
    int num;
    static char str[256];

    return;

    num = 4;
    for (ic = 0; ic < num; ic++) {
        sprintf(str, "host0:/home/work/icon/icon%d/logo%d.dff", no, ic + 1);
        clump[ic] = UTL_ReadClump(str);
        if (!clump[ic]) {
            DBG_FatalErr("can not open file\n", str, NULL, NULL);
        }
        atom[ic] = UTL_GetFirstAtomic(clump[ic]);
        geo[ic] = atom[ic]->geometry;
        mrp[ic] = geo[ic]->morphTarget;
        txc[ic] = geo[ic]->vertexTexCoords;
        mat[ic] = geo[ic]->matList.materials;
        tri_num[ic] = geo[ic]->numTriangles;
    }
    sprintf(str, "host0:/home/work/icon/logo%d.mdl", no);
    fd = sceOpen(str, 1539);
    if (fd < 0) {
        printf("can not open '.mdl'\n");
    } else {
        len = sprintf(str, ";----------- MODEL SECTION -----------\n");
        sceWrite(fd, str, len);
        len = sprintf(str, "%d \t;[nb of vertices]\n\n", tri_num[0] * 3);
        sceWrite(fd, str, len);
        n = 0;
        for (i = 0; i < tri_num[0]; i++) {
            for (j = 0; j < 3; j++) {
                k = geo[0]->triangles[i].vertIndex[j];
                v = &mrp[0]->verts[k];
                len = sprintf(str, "%f, %f, %f \t;[position %d]\n", v->x, -v->y, -v->z, n);
                sceWrite(fd, str, len);

                for (ic = 1; ic < num; ic++) {
                    k = geo[ic]->triangles[i].vertIndex[j];
                    v = &mrp[ic]->verts[k];
                    len = sprintf(str, "%f, %f, %f\n", v->x, -v->y, -v->z, n);
                    sceWrite(fd, str, len);
                }

                v = &mrp[0]->normals[k];
                len = sprintf(str, "%f, %f, %f \t;[normal %d]\n", v->x, -v->y, -v->z, n);
                sceWrite(fd, str, len);
                mi = geo[0]->triangles[i].matIndex;
                if (!mat[0][mi]->texture) {
                    len = sprintf(str, "%f, %f \t\t;[st %d]\n", 0, 0, n);
                } else {
                    len = sprintf(str, "%f, %f \t\t;[st %d]\n", txc[0][k].u, txc[0][k].v, n);
                }
                sceWrite(fd, str, len);
                col = &mat[0][mi]->color;
                len = sprintf(str, "%d, %d, %d, %d \t\t;[rgba %d]\n\n", col->red / 2,
                        col->green / 2, col->blue / 2, 128, n);
                sceWrite(fd, str, len);
                n++;
            }
            MAIN_WaitVSync(1);
        }
        sceClose(fd);
        printf("complete.\n\n");

        for (i = 0; i < 2; i++) {
            MAIN_WaitVSync(300);
            printf("\n");
        }
        for (ic = 0; ic < num; ic++) {
            RpClumpDestroy(clump[ic]);
        }
    }
}

/*
================
game_TrainingAi

Runs the coach as a computer player, in the lessons that need a return and only while one is needed
================
*/
void game_TrainingAi(Game *game)
{
}

/*
================
game_TrainingExec

One frame of training mode
================
*/
void game_TrainingExec(Game *game)
{
    GameTrngTgt *cur;
    BALL *ball;
    PLYR *plyr;
    int i;
    int no;
    int sbtn;
    int t;
    float scale;
    MagVec tmp;
    Tsk *tsk;
    float dx;
    float dz;
    int tn;
    int tp;
    int hit;

    if (game->timer < 120) {
        return;
    }
    for (i = 0; i < game->trng_tgt_num; i++) {
        cur = &game->trng_tgt[i];
        ball = &game->trng_ball[i];
        if (ball->bound_cnt >= 3) {
            ball->stat = 5;
        }
        if (ball->stat && ball->stat != 5) {
            BALL_Move(ball, 0.0f, 1);
            cur->time++;
            if (ball->bound_cnt != ball->pre_bound_cnt) {
                game_SndPlayBound(game, ball);
            }
            if (ball->v.z < 0.0f && ball->pre_bound_cnt == 0 && ball->bound_cnt == 1) {
                hit = 0;
                tn = i;
                dx = fabsf(cur->p.x - ball->p.x) / cur->k;
                dz = fabsf(cur->p.z - ball->p.z) / cur->k;
                if (dx < 0.5f && dz < 0.5f && (ball->shot_type == 0 || ball->shot_type == 1 || ball->shot_type == 2)) {
                    tp = cur->type;
                    sbtn = cur->shot_btn;
                    if ((tp == 0 && sbtn == 0x20) || (tp == 2 && sbtn == 0x80) || (tp == 3 && sbtn == 0x40)
                            || (tp == 1 && sbtn == 0x10)) {
                        hit = 1;
                    }
                }

                if (hit) {
                    hit = 0;
                    t = cur->time;
                    if ((t >= cur->st && t < cur->et) || (cur->et < cur->st2 && t >= cur->st2 && t < cur->et2)) {
                        hit = 1;
                    }
                }

                if (hit) {
                    cur->result = 1;
                    game->trng_hit_num++;
                    game_SndPlayEnv2(game, 0);

                    tsk = TSK_Set(6, game_TskTrngHitDisp);
                    if (tsk) {
                        tsk->ptr = game;
                        tsk->work[0] = i;
                    }
                    continue;
                }
                cur->result = 2;
                game_SndPlayEnv(game, 0);
            }
        }
    }

    no = game->trng_tgt_no;
    if (no >= game->trng_tgt_num) {
        if (game->trng_ball[game->trng_tgt_num - 1].stat == 5) {
            printf("Training is Over\n");
            game->scene_change = 1;
            game->score_result = 0;
            game->next_phase = 28;
        }
        return;
    }

    cur = &game->trng_tgt[no];
    ball = &game->trng_ball[no];
    plyr = game->plyr;

    if (ball->stat == 0) {
        if (game->trng_ball_wait < 60) {
            game->trng_ball_wait++;
            if (game->trng_ball_wait == 27) {
                game_AnmChangeStatus(game, 1, 4);
            }
        } else {
            scale = game->plyr[1].save.height / 1.85f;
            game_AnmChangeStatus(game, 1, 0);
            game_SndPlayShot(game);
            SET_VECTOR(&tmp, game->plyr[1].p.x - 0.829905, game->plyr[1].p.y + 1.036281, game->plyr[1].p.z - 0.820962);
            RwV3dScale(&tmp, &tmp, scale);

            ball->p = tmp;
            ball->v = cur->v;
            SET_VECTOR(&ball->axis, 1.0f, 0.0f, 0.0f);
            ball->rs = 300.0f;
            BALL_InitShot(&game->ball);
            if (ball->v.y > 0.2f) {
                ball->grav_k = 1.1f;
            } else {
                ball->grav_k = 1.0f;
            }
            ball->time = 0;
            ball->bound_in = 0;
            ball->let = 0;
            ball->slip = 0;
            ball->spin_type = 0;
            ball->shot_type = 0;
            SET_VECTOR(&ball->top_p, 0.0f, 0.0f, 0.0f);
            ball->stat = 4;

            ball->pv = ball->v;
            *game->antcp_ball = *ball;
            BALL_Move(game->antcp_ball, 0.0f, 1);
            for (i = 1; i < 499; i++) {
                game->antcp_ball[i] = game->antcp_ball[i - 1];
                BALL_Move(i + game->antcp_ball, 0.0f, 1);
                if (game->antcp_ball[i].pre_bound_cnt == 0 && game->antcp_ball[i].bound_cnt > 0) {
                    ball->drop_p = game->antcp_ball[i].p;
                    ball->drop_time = i;
                } else if (game->antcp_ball[i].bound_cnt >= 2) {
                    ball->drop2_p = game->antcp_ball[i].p;
                    ball->drop2_time = i;
                    ball->top_p = game->antcp_ball[i].top_p;
                    break;
                }
            }

            game->antcp_ball[i].stat = 5;
            game->antcp_time = i;
            game->turn = 0;
            game->trng_ball_wait = 0;
            plyr->charge_cnt = game->plyr[0].charge_cnt_rec = 0;
            plyr->lock = 0;
            plyr->swing_cnt = 0;

            tsk = TSK_Set(7, game_TskTrngTgtDisp);
            if (tsk) {
                tsk->ptr = game;
                tsk->work[0] = no;
            }
        }
    } else if (ball->stat == 5 || ball->v.z < 0.0f) {
        SET_VECTOR(&tmp, 2.0f, 0.0f, -10.885f);
        game->panm[1].correct_pos = tmp;
        PANM_SetTrans(&game->panm[1], tmp, 10, 0);
        game->trng_tgt_no++;
    }
    game->ball = *ball;
}

/*
================
game_InitAto

No marks on the ground
================
*/
void game_InitAto(Game *game)
{
    int i;

    for (i = 0; i < 64; i++) {
        game->ato[i].type = -1;
    }
    game->ato_idx = 0;
}

/*
================
game_SetAto

Now and then a player who runs leaves a mark on the ground, for 15 seconds. Only in singles, and on all surfaces but
grass only inside the court
================
*/
void game_SetAto(Game *game)
{
    GameAto *ato;
    int i;

    if (!game->is_singles) {
        return;
    }
    for (i = 0; i < game->plyr_num; i++) {
        if (game->plyr[i].stat != 4) {
            continue;
        }
        if (Magvec_GetSizeVectorXZ(&game->plyr[i].v) < 0.05f) {
            break;    // BUG: when the first player stands still, the second leaves no marks either
        }

        if (RANDOM() % 30 != 10) {
            continue;
        }
        if (game->court_type != 1) {
            if (fabsf(game->plyr[i].p.x) > CORT_GetCourtWidth() * 0.5f - 1.0f
                    || fabsf(game->plyr[i].p.z) > CORT_GetCourtLength() * 0.5f - 1.0f) {
                continue;
            }
        }

        ato = &game->ato[game->ato_idx];
        ato->type = RANDOM() % 4 + 1;
        ato->x = game->plyr[i].p.x;
        ato->z = game->plyr[i].p.z;
        ato->r = RANDOM() % 360;
        if (++game->ato_idx >= 64) {
            game->ato_idx = 0;
        }
    }
}

/*
================
game_SetBallAto

The mark of the ball where it bounces: a long one if it comes in flat
================
*/
void game_SetBallAto(Game *game)
{
    GameAto *ato;
    BALL *ball;
    int i;    // unused in the original as well: the debug info lists it and the stack frame has room for it

    ball = &game->ball;
    if (game->court_type != 1) {
        if (fabsf(ball->p.x) > CORT_GetCourtWidth() * 0.5f - 0.1f
                || fabsf(ball->p.z) > CORT_GetCourtLength() * 0.5f - 0.1f) {
            return;
        }
    }

    ato = &game->ato[game->ato_idx];
    if (fabsf(ball->v.y) / MAX(0.0001f, fabsf(ball->v.z)) < 0.3f) {
        ato->type = 5;
    } else {
        ato->type = 0;
    }
    ato->x = ball->p.x;
    ato->z = ball->p.z;
    if (ball->v.z < 0.0f) {
        ato->r = 0.0f;
    } else {
        ato->r = 180.0f;
    }
    if (++game->ato_idx >= 64) {
        game->ato_idx = 0;
    }
}

/*
================
game_InitPlyr0Save
================
*/
void game_InitPlyr0Save(Game *game)
{
    PLYR_SAVE *save;
    int i;

    save = &game->plyr[0].save;
    memset(save, 0, sizeof(*save));

    save->weak_side_sgn = -1;
    save->growing = TRUE;
    save->height = 1.8f;
    save->concentration_k = 0.5f;
    for (i = 0; i < 28; i++) {
        save->concentration_skill[i] = 0.5f;
    }
}

/*
================
game_CdFopen

Looks for a file on the disc, for game_CdFread
================
*/
void game_CdFopen(char *fname)
{
    int ret;

    while (Sound_IsCdReading()) {
    }

    do {
        ret = sceCdDiskReady(0);
    } while (ret != 2);    // 2: the drive is ready

    printf("Search Filename: %s\n", fname);

    ret = sceCdSearchFile(&game_fp, fname);
    if (ret == 0) {
        printf("file '%s' could not open.(ret=%d)\n", fname, ret);
    }
}

/*
================
game_CdFread

Reads the next sectors of the file. The last byte is set to 0x99 first; if it is still that afterwards, they are read
again
================
*/
void game_CdFread(void *dst, int sectors)
{
    int ret;
    int err;
    int rpt;

    while (Sound_IsCdReading()) {
    }

    ((u_char *) dst)[sectors * 2048 - 1] = 0x99;

    do {
        rpt = 0;

        do {
            do {
                do {
                    ret = sceCdDiskReady(0);
                } while (ret != 2);    // 2: the drive is ready
                ret = sceCdRead(game_fp.lsn, sectors, dst, &game_fp_mode);
            } while (!ret);
            ret = sceCdSync(0);
            err = sceCdGetError();
        } while (err);
        if (((u_char *) dst)[sectors * 2048 - 1] == 0x99) {
            sceCdBreak();
            rpt = 1;
        }
    } while (rpt);
    game_fp.lsn += sectors;
}
