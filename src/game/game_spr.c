// game_spr.c -- the 2D displays of a match: the score, the players' boxes, the umpire's calls, the pause menu, the effects
//
// Most of them are tasks (tsk.c). Their places come from layouts: on_lay0 for play, sc1_lay0 and sc2_lay0 for the score,
// res_lay0 for the result, vc_lay0 for the presentation, rep_lay0 for the replay and ad_lay0 for the advice.

#include "common.h"

// not used
static int plyr_col[][3] = {
    { 0, 160, 255 },
    { 255, 200, 0 },
    { 0, 255, 87 },
    { 255, 0, 142 }
};
// not used
static int chrslct_csr_obj_no[2][2][4] = {
    {
        { 8, 9 },
        { 8, 39, 9, 41 }
    },
    {
        { 11, 13 },
        { 11, 38, 13, 40 }
    }
};
static char *ptype_str[] = { "typ_net", "typ_all", "typ_hard", "typ_strk" };    // not used
static char *who_str[9] = { "1p", "2p", "3p", "4p", "com", "com_1", "com_2", "com_3", "com_4" };
static char *who_str2[9] = { "1p_l", "2p_l", "3p_l", "4p_l", "com_l", "com_1_l", "com_2_l", "com_3_l", "com_4_l" };
static char *who_str3[] = { "1p", "2p", "3p", "4p", "com_s", "com_1_s", "com_2_s", "com_3_s", "com_4_s" };    // not used
static char *who_str4[9] =
        { "com_1_s", "com_2_s", "com_3_s", "com_4_s", "com_s", "com_1_s", "com_2_s", "com_3_s", "com_4_s" };
// not used
static char *who_str5[] = { "1p_s", "2p_s", "3p_s", "4p_s", "com_s", "com_1_s", "com_2_s", "com_3_s", "com_4_s" };
static char *who_str6[9] = { "on_1p", "on_2p", "on_3p", "on_4p", "com", "com_1", "com_2", "com_3", "com_4" };
static char *who_str7[9] =
        { "1p_ll", "2p_ll", "3p_ll", "4p_ll", "com_ll", "com_1_ll", "com_2_ll", "com_3_ll", "com_4_ll" };
static char *ending_tex_tbl[12] = {
    "copylght", "designer", "director", "executive", "motion", "present", "program", "sound", "special", "staff",
    "voice", NULL
};
static struct {
    SprInfo *p_plate;                               // 0x0
    SprInfo *s_serve;                               // 0x4
    SprInfo *f_serve;                               // 0x8
    SprInfo *me_ch;                                 // 0xC
    SprInfo *me_ch_co;                              // 0x10
    SprInfo *me;                                    // 0x14
    SprInfo *me_co;                                 // 0x18
    SprInfo *light[3];                              // 0x1C
    SprInfo *bar;                                   // 0x28
} on_game_spr;

/*
================
game_DispNameEntry
================
*/
void game_DispNameEntry(Game *game)
{
    static char str[16];
    SprInfo *spr;
    float x;
    float y;
    float k1;
    float k2;
    float cy;
    int i;
    int j;
    int csr_x;
    int csr_y;
    int c;
    int t;
    static char *tbl[4] = { "dot", "minus", "back", "end" };

    if (game->stat == 2) {
        t = game->enter_timer;
        k1 = MAX(0.0f, MIN(1.0f, t / 10.0f));
        k2 = MAX(0.0f, MIN(1.0f, (t - 10) / 10.0f));
    } else if (game->stat == 100) {
        t = game->exit_timer;
        k1 = 1.0f - MAX(0.0f, MIN(1.0f, (t - 10) / 10.0f));
        k2 = 1.0f - MAX(0.0f, MIN(1.0f, t / 10.0f));
    } else {
        k1 = k2 = 1.0f;
    }

    csr_x = game->menu_csr_ary[0];
    csr_y = game->menu_csr_ary[1];
    spr = Spr_GetSprInfoByName("l_waku");
    cy = spr->h / 2.0f;
    x = csr_x * 49 + 77;
    y = csr_y * 49 + 200;
    SET_COLOR(&spr->col, 0, 160, 255, 255);
    Spr_ScaleSpr(spr, x, y + cy, 0.0f, 0.0f, cy, 1.0f, k2, 0, 255);

    x = game->menu_csr * 49 + 50;
    SET_COLOR(&spr->col, 255, 255, 255, 255);
    Spr_ScaleSpr(spr, x, cy + 100.0f, 0.0f, 0.0f, cy, 1.0f, k2, 0, 255);

    x = 50.0f;
    for (i = 0; i <= game->menu_csr; i++) {
        c = game->plyr[0].save.name[i];
        if (c == 0) {
            break;
        }
        if (c == 46) {
            strcpy(str, tbl[0]);
        } else if (c == 45) {
            strcpy(str, tbl[1]);
        } else {
            sprintf(str, "%c_na", tolower(c));
        }
        spr = Spr_GetSprInfoByName(str);
        SET_COLOR(&spr->col, 0, 0, 0, 255);
        Spr_ScaleSpr(spr, x, cy + 100.0f, 0.0f, 0.0f, cy, 1.0f, k1, 0, 255);
        x += 49.0f;
    }

    y = 200.0f;
    for (j = 0; j < 3; j++) {
        x = 77.0f;
        for (i = 0; i < 10; i++) {
            c = j * 10 + i;
            if (c >= 26) {
                strcpy(str, tbl[c - 26]);
            } else {
                sprintf(str, "%c_na", c + 97);
            }
            spr = Spr_GetSprInfoByName(str);
            cy = spr->h / 2.0f;
            SET_COLOR(&spr->col, 0, 0, 0, 255);
            Spr_ScaleSpr(spr, x, y + cy, 0.0f, 0.0f, cy, 1.0f, k1, 0, 255);
            x += 49.0f;
        }
        y += 49.0f;
    }
}

/*
================
game_DispPltpDMS
================
*/
void game_DispPltpDMS(Game *game)
{
    int i;
    int j;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int idx;    // unused as well
    int alpha;
    float x0;
    float y0;
    float xx;
    float yy;
    float k1;
    float k2;
    float k3;
    float waku_cy;
    float cy;
    SprInfo *waku_spr;
    SprInfo *spr;
    static char str[16];

    if (game->stat < 2) {
        return;
    }
    waku_spr = Spr_GetSprInfoByName("qa_sqea1");
    waku_cy = waku_spr->h * 0.5f;
    x0 = 192.0f;
    y0 = 91.0f;
    if (game->stat == 2) {
        k1 = MIN(1.0f, game->enter_timer / 10.0f);
        k2 = MIN(1.0f, MAX(0, game->enter_timer - 10) / 10.0f);
        k3 = MIN(1.0f, MAX(0, game->enter_timer - 20) / 10.0f);
    } else if (game->stat == 4) {
        k1 = 1.0f - MIN(1.0f, MAX(0, game->exit_timer - 20) / 10.0f);
        k2 = 1.0f - MIN(1.0f, MAX(0, game->exit_timer - 10) / 10.0f);
        k3 = 1.0f - MIN(1.0f, MAX(0, game->exit_timer) / 10.0f);
    } else {
        k1 = k2 = k3 = 1.0f;
    }

    Spr_DrawBoxFill(0.0f, 0.0f, 0.0f, 640.0f, 448.0f, 255, 255, 255, 255);
    Spr_ScaleSpr(waku_spr, x0, waku_cy * 4.0f + y0, 0.0f, 0.0f, waku_cy, 4.0f, k1 * 4.0f, 0, 255);

    xx = x0 + 34.0f;
    yy = y0 + 30.0f;
    spr = Spr_GetSprInfoByName("qes_qes");
    cy = spr->h * 0.5f;
    SET_COLOR(&spr->col, 0, 0, 0, 255);
    Spr_ScaleSpr(spr, xx, yy + cy, 0.0f, 0.0f, cy, 1.0f, k2, 0, 255);

    alpha = (game->timer * 25) & 0x1FF;
    if (alpha >= 256) {
        alpha = 512 - alpha;
    }
    xx = x0 + 27.0f;
    yy = y0 + 112.0f + game->menu_csr * 69 - 5.0f;
    spr = Spr_GetSprInfoByName("qes_slct");
    cy = spr->h * 0.5f;
    SET_COLOR(&spr->col, 0, 164, 255, 255);
    Spr_ScaleSpr(spr, xx, yy + cy, 0.0f, 0.0f, cy, 1.0f, k3, 0, alpha);

    xx = x0 + 30.0f;
    yy = y0 + 112.0f;
    for (i = 0; i < 2; i++) {
        sprintf(str, "qes_a%d", i + 1);
        spr = Spr_GetSprInfoByName(str);
        SET_COLOR(&spr->col, 0, 0, 0, 255);
        Spr_ScaleSpr(spr, xx, yy + cy, 0.0f, 0.0f, cy, 1.0f, k2, 0, 255);
        yy += 79.0f;
    }
}

/*
================
game_DispQandA
================
*/
void game_DispQandA(Game *game)
{
    int i;
    int j;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int idx;    // unused as well
    int que_no;
    float x0;
    float y0;
    float x1;
    float y1;
    float xx;
    float yy;
    float k1;
    float k2;
    float k3;
    float waku_cy;
    float cy;
    float d;
    SprInfo *waku_spr;
    SprInfo *spr;
    static char str[16];

    if (game->stat < 3) {
        return;
    }
    waku_spr = Spr_GetSprInfoByName("qa_sqea2");
    waku_cy = waku_spr->h * 0.5f;
    x0 = 96.0f;
    y0 = 120.0f;
    x1 = 340.0f;
    y1 = 120.0f;
    if (game->stat == 3) {
        k1 = MIN(1.0f, game->enter_timer / 10.0f);
    } else if (game->stat == 9) {
        k1 = 1.0f - MIN(1.0f, game->exit_timer / 10.0f);
    } else {
        k1 = 1.0f;
    }

    if (game->stat < 5 || game->stat >= 9) {
        k2 = k3 = 0.0f;
    } else if (game->stat == 5) {
        k2 = MIN(1.0f, MAX(0, game->enter_timer) / 10.0f);
        k3 = MIN(1.0f, MAX(0, game->enter_timer - 10) / 10.0f);
    } else if (game->stat == 8) {
        k2 = 1.0f - MIN(1.0f, game->exit_timer / 10.0f);
        k3 = 0.0f;
    } else {
        k2 = k3 = 1.0f;
    }

    Spr_DrawBoxFill(0.0f, 0.0f, 0.0f, 640.0f, 448.0f, 255, 255, 255, 255);
    d = k2 * 10.0f;
    xx = x0 - d * 2.0f;
    yy = y0 + d * 2.0f;
    for (i = 0; i < 3; i++) {
        Spr_ScaleSpr(waku_spr, xx, waku_cy * 4.0f + yy, 0.0f, 0.0f, waku_cy, 4.0f, k1 * 4.0f, 0, 255);
        xx += d;
        yy -= d;
    }
    xx = x1 + d * 2.0f;
    yy = y1 - d * 2.0f;
    for (i = 0; i < 3; i++) {
        Spr_ScaleSpr(waku_spr, xx, waku_cy * 4.0f + yy, 0.0f, 0.0f, waku_cy, 4.0f, k1 * 4.0f, 0, 255);
        xx -= d;
        yy += d;
    }

    que_no = game->menu_csr_ary[4] + 1;
    xx = x0 + 6.0f;
    yy = y0 + 70.0f;
    sprintf(str, "q_%02d", que_no);
    spr = Spr_GetSprInfoByName(str);
    cy = spr->h * 0.5f;
    SET_COLOR(&spr->col, 0, 0, 0, 255);
    Spr_ScaleSpr(spr, xx, yy + cy, 0.0f, 0.0f, cy, 1.0f, k2, 0, 255);

    xx = x1 + 14.0f;
    yy = y1 + 54.0f + game->menu_csr * 24;
    spr = Spr_GetSprInfoByName("qa_slct");
    cy = spr->h * 0.5f;
    SET_COLOR(&spr->col, 0, 164, 255, 255);
    Spr_ScaleSpr(spr, xx, cy * 4.0f + yy, 0.0f, 0.0f, cy, 4.0f, k3 * 4.0f, 0, 255);

    xx = x1 + 14.0f;
    yy = y1 + 54.0f;
    for (i = 0; i < 4; i++) {
        sprintf(str, "a_%02d_%02d", que_no, game->ans_type_ary[i] + 1);
        spr = Spr_GetSprInfoByName(str);
        SET_COLOR(&spr->col, 0, 0, 0, 255);
        Spr_ScaleSpr(spr, xx, yy + cy, 0.0f, 0.0f, cy, 1.0f, k2, 0, 255);
        yy += 24.0f;
    }
}

/*
================
game_DispQandAResult
================
*/
void game_DispQandAResult(Game *game)
{
    int i;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int j;    // unused as well
    int idx;    // unused as well
    int alpha;    // unused as well
    float x0;
    float y0;
    float xx;
    float yy;
    float k1;
    float k2;
    float k3;    // unused as well
    float waku_cy;
    float cy;
    SprInfo *waku_spr;
    SprInfo *spr;
    static char str[16];
    static char *type_str[4] = { "qes_net", "qes_all", "qes_hrd", "qes_str" };

    if (game->stat < 10) {
        return;
    }
    waku_spr = Spr_GetSprInfoByName("qa_sqea1");
    waku_cy = waku_spr->h * 0.5f;
    x0 = 192.0f;
    y0 = 91.0f;
    if (game->stat == 10) {
        k1 = MIN(1.0f, game->enter_timer / 10.0f);
        k2 = MIN(1.0f, MAX(0, game->enter_timer - 10) / 10.0f);
    } else if (game->stat == 11) {
        k1 = 1.0f - MIN(1.0f, MAX(0, game->exit_timer - 10) / 10.0f);
        k2 = 1.0f - MIN(1.0f, game->exit_timer / 10.0f);
    } else {
        k1 = k2 = 0.0f;
    }

    Spr_DrawBoxFill(0.0f, 0.0f, 0.0f, 640.0f, 448.0f, 255, 255, 255, 255);
    Spr_ScaleSpr(waku_spr, x0, waku_cy * 4.0f + y0, 0.0f, 0.0f, waku_cy, 4.0f, k1 * 4.0f, 0, 255);

    xx = x0 + 41.0f;
    yy = y0 + 50.0f;
    spr = Spr_GetSprInfoByName("qes_you");
    cy = spr->h * 0.5f;
    SET_COLOR(&spr->col, 0, 0, 0, 255);
    Spr_ScaleSpr(spr, xx, yy + cy, 0.0f, 0.0f, cy, 1.0f, k2, 0, 255);

    xx = x0 + 7.0f;
    yy = y0 + 169.0f;
    spr = Spr_GetSprInfoByName(type_str[game->plyr[0].save.type]);
    cy = spr->h * 0.5f;
    SET_COLOR(&spr->col, 0, 0, 0, 255);
    Spr_ScaleSpr(spr, xx, yy + cy, 0.0f, 0.0f, cy, 1.0f, k2, 0, 255);
}

/*
================
game_DispNtnltySlct
================
*/
void game_DispNtnltySlct(Game *game)
{
    int i;
    int j;
    int idx;
    float x;
    float y;
    float xx;
    float yy;
    float k1;
    float k2;
    float waku_cy;
    float cy;
    SprInfo *waku_spr;
    SprInfo *spr;
    static char str[16];

    if (game->stat < 2) {
        return;
    }
    waku_spr = Spr_GetSprInfoByName("ntonkaku");
    if (!waku_spr) {
        return;
    }
    waku_cy = waku_spr->h * 0.5f;
    if (game->stat == 2) {
        k1 = MIN(1.0f, game->enter_timer / 10.0f);
        k2 = MAX(0.0f, MIN(1.0f, (game->enter_timer - 10) / 10.0f));
    } else if (game->stat >= 99) {
        k1 = 1.0f - MAX(0.0f, MIN(1.0f, (game->exit_timer - 10) / 10.0f));
        k2 = 1.0f - MIN(1.0f, game->exit_timer / 10.0f);
    } else {
        k1 = k2 = 1.0f;
    }
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 8; j++) {
            x = j * 69 + 45;
            y = i * 80 + 140;
            idx = i * 8 + j;

            if (idx == game->menu_csr) {
                waku_spr->col.red = plyr_col[0][0];
                waku_spr->col.green = plyr_col[0][1];
                waku_spr->col.blue = plyr_col[0][2];
            }
            if (k1 == 1.0f) {
                Spr_ScaleSpr(waku_spr, x, y, 0.0f, 0.0f, 0.0f, 4.0f, 4.0f, 0, 255);
            } else {
                Spr_ScaleSpr(waku_spr, x, waku_cy * 4.0f + y, 0.0f, 0.0f, waku_cy, 4.0f, k1 * 4.0f, 0, 255);
            }
            if (idx == game->menu_csr) {
                SET_COLOR(&waku_spr->col, 255, 255, 255, 255);
            }

            sprintf(str, "flag_%02d", idx);
            spr = Spr_GetSprInfoByName(str);
            cy = spr->h * 0.5f;
            xx = x + 14.0f;
            yy = y + 15.0f;
            if (k2 == 1.0f) {
                Spr_NormSpr(spr, xx, yy, 0.0f, 255);
            } else {
                Spr_ScaleSpr(spr, xx, yy + cy, 0.0f, 0.0f, cy, 1.0f, k1, 0, 255);
            }

            sprintf(str, "nation%02d", idx);
            spr = Spr_GetSprInfoByName(str);
            SET_COLOR(&spr->col, 0, 0, 0, 255);
            cy = spr->h * 0.5f;
            xx = x + 17.0f;
            yy = y + 44.0f;
            if (k2 == 1.0f) {
                Spr_NormSpr(spr, xx, yy, 0.0f, 255);
            } else {
                Spr_ScaleSpr(spr, xx, yy + cy, 0.0f, 0.0f, cy, 1.0f, k2, 0, 255);
            }
        }
    }
}

/*
================
game_GetWhoSprIdx

Returns which label a player gets: 0 to 3 for the pads, 4 to 7 for the computer's players, 8 if there is only one of those
================
*/
int game_GetWhoSprIdx(Game *game, int idx)
{
    int who;

    if (game->plyr[idx].is_cpu) {
        if (game->cpu_num >= 2) {
            who = game->plyr[idx].cpu_no + 5;
        } else {
            who = 4;
        }
    } else if (game->plyr_ptn == 5 && idx == 2) {
        who = 1;
    } else {
        who = idx;
    }
    return who;
}

/*
================
game_GetWhoSprPtr
================
*/
SprInfo *game_GetWhoSprPtr(Game *game, int idx)
{
    return Spr_GetSprInfoByName(who_str4[game_GetWhoSprIdx(game, idx)]);
}

/*
================
game_SetOnGameSprPtr
================
*/
void game_SetOnGameSprPtr(void)
{
    on_game_spr.p_plate = Spr_GetSprInfoByName("p_plate");
    on_game_spr.s_serve = Spr_GetSprInfoByName("s_serve");
    on_game_spr.f_serve = Spr_GetSprInfoByName("f_serve");
    on_game_spr.me_ch = Spr_GetSprInfoByName("me_ch");
    on_game_spr.me_ch_co = Spr_GetSprInfoByName("me_ch_co");
    on_game_spr.me = Spr_GetSprInfoByName("me");
    on_game_spr.me_co = Spr_GetSprInfoByName("me_co");
    on_game_spr.light[0] = Spr_GetSprInfoByName("light_r");
    on_game_spr.light[1] = Spr_GetSprInfoByName("light_y");
    on_game_spr.light[2] = Spr_GetSprInfoByName("light_g");
    on_game_spr.bar = Spr_GetSprInfoByName("bar");
}

/*
================
game_DrwChargeBox
================
*/
void game_DrwChargeBox(Game *game)
{
    int i;
    int j;
    int k;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int end;
    int alpha;
    int pos;
    int lv;
    int t;
    int who_idx;
    RwIm2DVertex v2d[5];    // unused as well
    float x;
    float y;
    float z;
    float w;
    float h;
    float ofx;
    float ofy;
    float ofx2;
    float ofy2;
    float pow;
    float d;
    SprInfo *spr;
    BOOL next;
    BOOL disp_charge;
    static char texname[3];
    static char *light_name[3] = { "light_r", "light_y", "light_g" };
    static int who_ofx[9] = { 7, 6, 6, 6, -2, -2, -4, -3, -3 };

    if (game->phase != 24 && game->phase != 26) {
        return;
    }
    if (game->pause_mode) {
        return;
    }
    if (game->hide_mentality_flag) {
        return;
    }
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *) rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *) rwBLENDINVSRCALPHA);
    z = 1.0f;
    for (i = 0; i < game->plyr_num; i++) {
        if (game->game_mode == 0 && game->plyr[i].is_cpu) {
            continue;
        }
        for (j = 2; j < 4; j++) {
            disp_charge = !(!game->option.disp_charge_sw || game->plyr[i].is_cpu);
            pos = game->plyr[i].position;
            end = game->plyr[i].end;
            x = pos == 1 || pos == 2 ? 20.0f : 574.0f;
            if (disp_charge) {
                y = end == 0 ? 382.0f : 20.0f;
            } else {
                y = end == 0 ? 400.0f : 20.0f;
                if (end && j == 2) {
                    y -= 18.0f;
                }
            }
            ofx = x > 320.0f ? -131.0f : 43.0f;

            switch (game->gauge_efct_mode) {
            case 0:
                if (game->gauge_efct_timer < 60) {
                    y += (60 - game->gauge_efct_timer) * (y < 224.0f ? -2 : 2);
                }
                break;
            case 1:
                t = MIN(21, game->gauge_efct_timer);
                if (j == 0 || j == 2) {
                    y += t * (y < 224.0f ? 2 : -2);
                } else {
                    x += t * (x < 320.0f ? -2 : 2);
                }
                break;
            case 2:
                if (j == 0 || j == 2) {
                    y += y < 224.0f ? 43.0f : -43.0f;
                } else {
                    x += x < 320.0f ? -43.0f : 43.0f;
                }
                break;
            case 3:
                if (j == 0 || j == 2) {
                    t = MIN(25, game->gauge_efct_timer);
                    x += t * (x < 320.0f ? -4 : 4);
                    y += y < 224.0f ? 43.0f : -43.0f;
                } else {
                    x += x < 320.0f ? -43.0f : 43.0f;
                }
                break;
            case 4:
            case 5:
            case 6:
            case 7:
            case 8:
                break;
            }

            if (game->gauge_efct_mode >= 4) {
                if (j == 0 || j == 2) {
                    continue;
                } else {
                    x += x < 320.0f ? -43.0f : 43.0f;
                }
            }
            if (j == 0 || j == 2) {
                w = 47.0f;
                h = 47.0f;
            } else {
                x += ofx;
                w = 135.0f;
                h = 47.0f;
            }
            if (j >= 2) {
                alpha = j == 3 ? 103 : 255;
            }
            if (j >= 2) {
                if (j == 2) {
                    spr = on_game_spr.p_plate;
                    SET_COLOR(&spr->col, plyr_col[i][0], plyr_col[i][1], plyr_col[i][2], 255);
                    Spr_NormSpr(spr, x, y, 1.0f, 255);

                    who_idx = game_GetWhoSprIdx(game, i);
                    spr = Spr_GetSprInfoByName(who_str6[who_idx]);
                    Spr_NormSpr(spr, who_ofx[who_idx] + x, y + 12.0f, 1.0f, 255);
                } else if (j == 3) {
                    if (game->gauge_efct_mode != 4 && game->gauge_efct_mode != 5 && game->gauge_efct_mode < 9
                            && game->game_mode && game->plyr[i].is_server) {
                        spr = game->score.second_service ? on_game_spr.s_serve : on_game_spr.f_serve;
                        ofx = x > 320.0f ? 0.0f : 60.0f;
                        ofy = y > 224.0f ? -50.0f : 50.0f;
                        if (x < 320.0f && game->score.second_service) {
                            ofx -= 4.0f;
                        }
                        if (game->gauge_efct_mode == 3 || game->gauge_efct_mode == 6 || game->gauge_efct_mode == 8) {
                            t = MIN(25, game->gauge_efct_timer);
                            d = t * (x < 320.0f ? -4 : 4);
                            if (game->gauge_efct_mode == 6) {
                                d = -d + (x < 320.0f ? -100.0f : 100.0f);
                            }
                            ofx += d;
                        }
                        Spr_NormSpr(spr, x + ofx, y + ofy, 1.0f, 255);
                    }
                    if (disp_charge) {
                        Spr_NormSpr(on_game_spr.me_ch, x, y, 0.0f, 255);
                        spr = on_game_spr.me_ch_co;
                    } else {
                        Spr_NormSpr(on_game_spr.me, x, y, 0.0f, 255);
                        spr = on_game_spr.me_co;
                    }
                    SET_COLOR(&spr->col, plyr_col[i][0], plyr_col[i][1], plyr_col[i][2], 255);
                    Spr_NormSpr(spr, x, y, 0.0f, 255);

                    lv = (int) (game->plyr[i].concentration * 2.5f);
                    lv = MAX(0, MIN(2, lv));
                    spr = on_game_spr.light[lv];
                    ofx2 = ofy2 = lv == 1 ? 1.0f : 0.0f;
                    Spr_NormSpr(spr, x + ofx2 + 82.0f, y + ofy2 + 7.0f, 1.0f, 255);
                    if (disp_charge) {
                        spr = on_game_spr.bar;
                        if (!game->plyr[i].is_turn) {
                            pow = 0.0f;
                        } else if (game->plyr[i].charge_cnt <= 0) {
                            pow = game->plyr[i].charge_cnt_rec;
                        } else {
                            pow = game->plyr[i].charge_cnt;
                        }
                        pow /= 20.0f;
                        if (pow > 0.0f) {
                            if (pow < 1.0f) {
                                Spr_RotScaleSpr(spr, x + 72.0f, y + 30.0f, 1.0f, 0.0f, 0.0f, pow, 1.0f, 0.0f, 0.0f,
                                        0.0f, 0, 255);
                            } else {
                                Spr_NormSpr(spr, x + 72.0f, y + 30.0f, 1.0f, 255);
                            }
                        }
                    }
                }
            }
        }
    }
    game->gauge_efct_timer++;

    next = 0;
    switch (game->gauge_efct_mode) {
    case 0:
        if (game->gauge_efct_timer >= 60) {
            next = 1;
        }
        break;
    case 1:
        if (game->gauge_efct_timer >= 22) {
            next = 1;
        }
        break;
    case 2:
        if (game->plyr[game->score.server].stat) {
            next = 1;
        }
        break;
    case 3:
        if (game->gauge_efct_timer >= 25) {
            next = 1;
        }
        break;
    case 5:
        if (game->gauge_efct_timer >= 30) {
            next = 1;
        }
        break;
    case 6:
    case 8:
        if (game->gauge_efct_timer >= 25) {
            next = 1;
        }
        break;
    case 7:
        if (game->plyr[game->score.server].stat) {
            next = 1;
        }
        break;
    }
    if (next) {
        game->gauge_efct_timer = 0;
        game->gauge_efct_mode++;
    }
}

/*
================
game_DispNum
================
*/
void game_DispNum(int number, int size, float x, float y, int col)
{
    static char *num_str_src[] = { "c_0_s", "c_0_l" };
    static int width[] = { 13, 24 };
    static char num_str[6];
    SprInfo *spr;
    int i;
    int n;

    strcpy(num_str, num_str_src[size]);
    n = number;

    for (i = 0;; i++) {
        num_str[2] = n % 10 + 48;
        spr = Spr_GetSprInfoByName(num_str);
        SET_COLOR(&spr->col, col, col, col, 255);
        Spr_NormSpr(spr, x, y, 1.0f, 255);
        x -= width[size];
        n /= 10;
        if (n == 0) {
            break;
        }
    }
}

/*
================
game_SprInitGmRslt
================
*/
void game_SprInitGmRslt(Game *game)
{
    static int obj_no[2][4] = {
        { 12, 14 },
        { 12, 13, 14, 15 }
    };
    static int obj_no2[3] = { 20, 19, 18 };
    static char str[8];
    int i;
    int j;
    int k;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int m;

    for (i = 0; i < game->plyr_num; i++) {
        j = game_GetWhoSprIdx(game, i);
        Layobj_ChangeTex(obj_no[!game->is_singles ? 1 : 0][i], who_str5[j]);
    }

    strcpy(str, "c_0_s");
    m = (int) (game->game_play_time / 3600.0);
    for (i = 0; i < 3; i++) {
        str[2] = m % 10 + 48;
        Layobj_ChangeTex(obj_no2[i], str);
        m /= 10;
        if (m == 0) {
            break;
        }
    }
    for (i++; i < 3; i++) {
        Layobj_GetObjPtr(obj_no2[i])->use = 0;
    }
}

/*
================
game_SprDispResult
================
*/
void game_SprDispResult(Game *game)
{
    GameRecord *rec;
    int i;
    int j;
    float x;
    float x2;
    float y;
    float dy;
    PLYR *plyr;

    for (i = 0; i < 2; i++) {
        rec = &game->record[i];
        x = i == 0 ? 158.0f : 482.0f;
        y = 164.0f;
        dy = 43.0f;

        j = rec->sv1st_success * 100 / rec->sv1st_total;
        x2 = x + (j >= 100 && i == 1 ? 23.0f : 0.0f);
        game_DispNum(j, 1, x2, y, 0);
        y += dy;

        game_DispNum(rec->aces % 100, 1, x, y, 0);
        y += dy;

        game_DispNum(rec->dbl_faults % 100, 1, x, y, 0);
        y += dy;

        game_DispNum(rec->winners % 100, 1, x, y, 0);
        y += dy;

        game_DispNum(rec->unforced_errs % 100, 1, x, y, 0);
        y += dy;

        game_DispNum(rec->break_pnt_won % 100, 1, x, y, 0);
        y += dy;

        if (game->score.total_set == 1) {
            j = game->score.game_cnt[0][i] % 100;
        } else {
            j = game->score.set_cnt[i] % 100;
        }
        x = i == 0 ? 288.0f : 351.0f;
        x2 = x - (j < 10 ? 12.0f : 0.0f);
        game_DispNum(j, 1, x2, 96.0f, 255);

        x = i == 0 ? 43.0f : 457.0f;
        y = game->is_singles ? 97.0f : 82.0f;
        if (game->is_singles) {
            plyr = &game->plyr[i];
        } else {
            plyr = &game->plyr[i * 2];
        }
        j = game->plyr_num / 2;
        for (; j > 0; j--) {
            game_SprDrwCharaName(game, x, y, plyr->save.name, 255, 255);
            plyr = plyr->pair;
            y += 43.0f;
        }
    }
}

/*
================
game_DispGameCountNum
================
*/
void game_DispGameCountNum(int cnt0, int cnt1, int size, float x, float y, int t, int st, int et)
{
    static char *bar_str[3] = { "bar_m", "bar_l", "bar_l" };
    static char *num_str_src[] = { "0_m", "0_l" };
    static char *num_str_src2[5] = { "pnt_0", "pnt_15", "pnt_30", "pnt_40", "adv" };
    static char num_str[4];
    SprInfo *bar_spr;
    SprInfo *spr;
    float w;
    float x2;
    float ofx;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    float ofx2;

    if (t < st) {
        return;
    }
    cnt0 %= 100;
    cnt1 %= 100;
    x2 = x;
    bar_spr = Spr_GetSprInfoByName(bar_str[size]);
    w = bar_spr->w / 2.0f;
    ofx2 = 0.0f;
    if (t < et) {
        ofx2 += (et - t) * 320 / (et - st);
    }
    if (size < 2) {
        strcpy(num_str, num_str_src[size]);
        num_str[0] = cnt0 % 10 + 48;
        spr = Spr_GetSprInfoByName(num_str);
    } else {
        spr = Spr_GetSprInfoByName(num_str_src2[cnt0]);
    }
    Spr_NormSpr(spr, x + ofx2 - spr->w, y, 1.0f, 255);
    if (cnt0 >= 10) {
        num_str[0] = cnt0 / 10 + 48;
        spr = Spr_GetSprInfoByName(num_str);
        Spr_NormSpr(spr, x + ofx2 - spr->w * 2.0f, y, 1.0f, 255);
    }

    if (size < 2) {
        strcpy(num_str, num_str_src[size]);
        num_str[0] = cnt1 % 10 + 48;
        spr = Spr_GetSprInfoByName(num_str);
    } else {
        spr = Spr_GetSprInfoByName(num_str_src2[cnt1]);
    }
    x += bar_spr->w;
    if (cnt1 >= 10) {
        x += spr->w;
    }
    Spr_NormSpr(spr, x + ofx2, y, 1.0f, 255);
    if (cnt1 >= 10) {
        num_str[0] = cnt1 / 10 + 48;
        spr = Spr_GetSprInfoByName(num_str);
        Spr_NormSpr(spr, x + ofx2 - spr->w, y, 1.0f, 255);
    }
    Spr_NormSpr(bar_spr, x2 + ofx2, y, 1.0f, 255);
}

/*
================
game_BlackBar
================
*/
void game_BlackBar(float y, float thin, int t, int st, int et)
{
    float k;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    float w;

    if (t >= et) {
        w = 640.0f;
    } else if (t <= st) {
        return;
    } else {
        w = (t - st) * 640.0f / (et - st);
    }
    Spr_DrawBoxFill(0.0f, y, 1.0f, w, thin, 0, 0, 0, 255);
}

/*
================
game_SprTskDispPoint

The score after a point. work[0] is 1 if work[2] and work[3] are games, and 0 if they are points
================
*/
void game_SprTskDispPoint(Tsk *tsk)
{
    Game *game;
    SprInfo *spr;
    float x;
    float y;
    int t;
    int tt;
    int pnt0;
    int pnt1;

    if (tsk->stat == -2 || tsk->stat == -1) {
        TSK_DelSelf(tsk);
    } else {
        if (tsk->timer >= 166) {
            TSK_DelSelf(tsk);
        } else {
            game = tsk->ptr;

            pnt0 = (int) tsk->work[2];
            pnt1 = (int) tsk->work[3];
            x = 500.0f;
            y = 348.0f;
            tt = 53;
            game_BlackBar(368.0f, 30.0f, tsk->timer, 0, tt);
            if (!game->score.tie_break) {
                if (pnt0 == pnt1 && pnt0 >= 3) {
                    x = 483.0f;
                    t = tt - tsk->timer;
                    if (t > 0 && t < 320) {
                        x += t * 6;
                    }
                    spr = Spr_GetSprInfoByName("deuce");
                    Spr_NormSpr(spr, x, 343.0f, 1.0f, 255);
                } else {
                    while (pnt0 >= 4 && pnt1 >= 4) {
                        pnt0--;
                        pnt1--;
                    }
                    game_DispGameCountNum(pnt0, pnt1, 2, x, y, tsk->timer, 0, tt);
                }
                return;
            }
            game_DispGameCountNum(pnt0, pnt1, 1, x, y, tsk->timer, 0, tt);
        }
    }
}

/*
================
game_SprTskDispJudge

Shows the sprite ptr at work[0] and work[1], for work[3] frames or, with 0, until somebody ends the task
================
*/
void game_SprTskDispJudge(Tsk *tsk)
{
    int t;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    float x;    // unused as well
    float y;    // unused as well
    SprInfo *spr;

    if (tsk->stat == -2 || tsk->stat == -1) {
        TSK_DelSelf(tsk);
    } else {
        if (tsk->timer >= 61) {
            TSK_DelSelf(tsk);
        } else {
            spr = tsk->ptr;
            x = 320.0f;
            y = 224.0f;
            x -= spr->w / 2.0f;
            y -= spr->h / 2.0f;
            Spr_NormSpr(spr, x, y, 1.0f, 255);
        }
    }
}

/*
================
game_SprTskDispSituation
================
*/
void game_SprTskDispSituation(Tsk *tsk)
{
    int t;
    int time;
    int del_time;
    int type;
    float x;
    float y;
    SprInfo *spr;
    static float pos[5][2] = {
        { 300.0f, 367.0f },
        { 300.0f, 367.0f },
        { 378.0f, 303.0f },
        { 423.0f, 335.0f },
        { 28.0f, 349.0f }
    };

    if (tsk->stat == -2 || tsk->stat == -1) {
        TSK_DelSelf(tsk);
    } else {
        if (tsk->stat == 0) {
            if (tsk->timer < 10) {
                return;
            }
            tsk->stat++;
        }
        time = tsk->timer - 10;
        del_time = 110;
        type = (int) tsk->work[0];
        x = pos[type][0];
        y = pos[type][1];
        if (type == 2 || type == 4) {
            if (time < 20) {
                return;
            } else {
                time -= 20;
                del_time += 20;
            }
        } else {
            del_time += 45;
        }
        if (tsk->work[0] != 5.0f && time > del_time) {
            TSK_DelSelf(tsk);
        } else {
            spr = tsk->ptr;
            t = 53 - time;
            if (t > 0 && t * 6 < 320) {
                if (type == 2 || type == 4) {
                    x += t * 6;
                } else {
                    x -= t * 6;
                }
            }

            Spr_NormSpr(spr, x, y, 1.0f, 255);
        }
    }
}

/*
================
game_SprTskDispMark

The marks above and below the players before a service
================
*/
void game_SprTskDispMark(Tsk *tsk)
{
    Game *game;
    SprInfo *spr;
    PLYR *plyr;
    MagVec v;
    float cy;
    float x;
    float y;
    float w;
    float k;
    float ky;
    float ang;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int i;
    int j;
    static char *tex = "1p";
    static char *com_tex = "com_1";

    if (tsk->stat == -2 || tsk->stat == -1) {
        TSK_DelSelf(tsk);
    } else {
        game = tsk->ptr;
        if (game->plyr[game->score.server].stat) {
            TSK_DelSelf(tsk);
        } else {
            if (game->pause_mode || game->phase == 25 || game->phase == 27 || game->phase == 28) {
                return;
            }
            if (game->game_mode == 0) {
                if (game->timer >= 121) {
                    return;
                }
            }
            for (i = j = 0; i < game->plyr_num; i++) {
                plyr = &game->plyr[i];
                if (plyr->end == 0 && game->cur_calg->alg_no == 7) {
                    continue;
                }

                v = plyr->p;
                if (fabsf(v.x) > CORT_GetCourtWidth() * 2.0f || fabsf(v.z) > CORT_GetCourtLength()
                        || fabsf(v.y) > 2.0f) {
                    continue;
                }
                v.y += plyr->end == 0 ? 2.5f : -1.0f;
                UTL_TransRWCoord(&v, &v);
                if (v.z < 0.1f) {
                    continue;
                }
                UTL_Trans2D(&v, &v);
                if (fabsf(v.x) > 352.0f || fabsf(v.y) > 256.0f) {
                    continue;
                }
                v.x += 320.0f;
                v.y += 224.0f;

                spr = Spr_GetSprInfoByName(who_str[game_GetWhoSprIdx(game, i)]);
                cy = plyr->end == 0 ? spr->h : 0.0f;
                k = 0.75f;
                x = v.x - 18.0f;
                y = v.y - 8.0f - cy * k;
                w = 35.0f;
                Spr_DrawBoxFill(x, y, 1.0f, w, w, 0, 0, 0, 255);
                x += 2.0f;
                y += 2.0f;
                w -= 4.0f;
                Spr_DrawBoxFill(x, y, 1.0f, w, w, plyr_col[i][0], plyr_col[i][1], plyr_col[i][2], 255);
                Spr_RotScaleSpr(spr, v.x, v.y, 1.0f, spr->w / 2.0f, cy, k, k, 0.0f, 0.0f, 0.0f, 0, 255);
                spr = Spr_GetSprInfoByName("yaji_d");
                y += plyr->end == 0 ? w : 0.0f;
                ky = plyr->end == 0 ? 1.0f : -1.0f;
                Spr_RotScaleSpr(spr, (int) x + w / 2.0f, (int) y, 1.0f, spr->w / 2.0f, 0.0f, 1.0f, ky, 0.0f, 0.0f, 0.0f,
                        1, 255);
            }
        }
    }
}

/*
================
game_SprTskDispServiceSpeed

The speed of the service, beside the server's box
================
*/
void game_SprTskDispServiceSpeed(Tsk *tsk)
{
    Game *game;
    SprInfo *spr;
    PLYR *plyr;
    MagVec v;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    float cy;    // unused as well
    float x;
    float y;
    float w;
    float k;    // unused as well
    float ang;    // unused as well
    static char *nstr = "0_s";
    int *col;
    int spd;

    if (tsk->stat == -2 || tsk->stat == -1) {
        TSK_DelSelf(tsk);
    } else {
        if (tsk->timer >= 241) {
            TSK_DelSelf(tsk);
        } else {
            game = tsk->ptr;
            plyr = &game->plyr[game->score.server];

            spr = Spr_GetSprInfoByName("km");
            x = plyr->position == 1 || plyr->position == 2 ? 20.0f : 569.0f;
            y = plyr->end == 0 ? 333.0f : 65.0f;
            w = 52.0f;
            if (!game->option.disp_charge_sw || plyr->is_cpu) {
                y += y > 224.0f ? 18.0f : -18.0f;
            }
            if (tsk->timer < 60) {
                x += (60 - tsk->timer) * (x > 320.0f ? 4 : -4);
            } else if (tsk->timer >= 181) {
                x += (tsk->timer - 180) * (x > 320.0f ? 4 : -4);
            }
            Spr_DrawBox(x, y, 1.0f, w, w, 4, 0, 0, 0, 255);
            x += 4.0f;
            y += 4.0f;
            w -= 8.0f;
            col = plyr_col[plyr->no];
            Spr_DrawBoxFill(x, y, 1.0f, w, w, *col, col[1], col[2], 255);

            y -= 2.0f;
            Spr_NormSpr(spr, x, y + 26.0f, 1.0f, 255);

            spd = (int) tsk->work[0];
            x += spd >= 100 ? 24.0f : 19.0f;
            y += 3.0f;

            do {
                *nstr = spd % 10 + 48;
                Spr_NormSpr(Spr_GetSprInfoByName(nstr), x, y, 1.0f, 255);
                spd /= 10;
                x -= 13.0f;
            } while (spd > 0);
        }
    }
}

/*
================
game_DispWho
================
*/
void game_DispWho(char *name, int who1, int who2, float x, float y, int t, int st, int et)
{
    SprInfo *spr_who1;
    SprInfo *spr_who2;
    SprInfo *spr;
    float w;
    float ofx;
    float ofx2;

    if (t < st) {
        return;
    }
    if (t < et) {
        x += (et - t) * 320.0f / (et - st);
    }
    spr_who1 = Spr_GetSprInfoByName(who_str7[who1]);
    if (who2 >= 0) {
        spr_who2 = Spr_GetSprInfoByName(who_str7[who2]);
    } else {
        spr_who2 = NULL;
    }
    spr = Spr_GetSprInfoByName(name);
    w = spr->w + spr_who1->w;
    if (spr_who2) {
        w += spr_who2->w;
    }
    ofx = 0.0f;
    Spr_NormSpr(spr, x + 376.0f, y, 1.0f, 255);
    if (!spr_who2) {
        ofx = 495.0f;
    } else {
        ofx = who1 < 4 ? 476.0f : 462.0f;
        ofx2 = who2 < 4 ? 546.0f : 534.0f;
    }
    SET_COLOR(&spr_who1->col, 255, 255, 255, 255);
    Spr_NormSpr(spr_who1, x + ofx, y, 1.0f, 255);
    if (spr_who2) {
        SET_COLOR(&spr_who2->col, 255, 255, 255, 255);
        Spr_NormSpr(spr_who2, x + ofx2, y, 1.0f, 255);
    }
}

/*
================
game_SprTskDispGameCount
================
*/
void game_SprTskDispGameCount(Tsk *tsk)
{
    int delay;
    int timer;
    int tt;
    int i;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    float x;
    float y;
    float w;    // unused as well
    Game *game;
    SprInfo *spr;    // unused as well
    SprInfo *spr_who1;
    SprInfo *spr_who2;
    int team;
    int who1;
    int who2;
    BOOL game_only;

    if (tsk->stat == -2 || tsk->stat == -1) {
        TSK_DelSelf(tsk);
    } else {
        timer = tsk->timer * 2;
        if (timer >= 226) {
            TSK_DelSelf(tsk);
        } else {
            game = tsk->ptr;
            team = (int) tsk->work[0];
            game_only = tsk->work[1] != 0.0f;

            if (game->is_singles) {
                who1 = game_GetWhoSprIdx(game, team);
                who2 = -1;
            } else {
                who1 = game_GetWhoSprIdx(game, team * 2);
                who2 = game_GetWhoSprIdx(game, team * 2 + 1);
            }
            spr_who1 = Spr_GetSprInfoByName(who_str[who1]);
            if (who2 >= 0) {
                spr_who2 = Spr_GetSprInfoByName(who_str[who2]);
            } else {
                spr_who2 = NULL;
            }

            if (game->score.set_compo) {
                if (game_only) {
                    y = 361.0f;
                    game_BlackBar(368.0f, 30.0f, timer, 0, 100);
                    if (game_only || timer < 180) {
                        game_DispWho("game", who1, who2, 0.0f, y, timer, 0, 100);
                        x = spr_who2 ? 491.0f : 476.0f;
                        game_DispGameCountNum((int) tsk->work[2], (int) tsk->work[3], 0, x, 388.0f, timer, 0, 100);
                    }
                }
            }
            if (game_only == 0) {
                delay = 0;
                y = 361.0f;

                tt = 100;
                game_BlackBar(382.0f, 30.0f, timer, delay, delay + tt);
                game_DispWho("set", who1, who2, 0.0f, y, timer, delay, delay + tt);
                x = spr_who2 ? 491.0f : 476.0f;
                game_DispGameCountNum((int) tsk->work[2], (int) tsk->work[3], 0, x, 388.0f, timer, delay, delay + tt);
            }
        }
    }
}

/*
================
game_SprTskDispWinLose

Who has won. If the computer beats a user, it says instead that the user has lost. In the team mode it always speaks of the
computer
================
*/
void game_SprTskDispWinLose(Tsk *tsk)
{
    Game *game;
    int team;
    int t;
    int t2;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int st;
    int et;
    int winlose;
    int i;
    int who1;
    int who2;
    float x;
    float y;
    float ofx;
    float ofx2;
    float ofy;
    float ofy2;
    float w;
    SprInfo *spr_who1;
    SprInfo *spr_who2;
    SprInfo *spr;
    static char *str[] = { "win", "lose" };

    if (tsk->stat == -2 || tsk->stat == -1) {
        TSK_DelSelf(tsk);
    } else {
        t = tsk->timer;
        if (t < 0) {
            return;
        }
        if (t >= 181) {
            TSK_DelSelf(tsk);
        } else {
            game = tsk->ptr;
            team = game->get_team;
            winlose = 0;

            if (game->is_singles) {
                if (game->plyr_num - game->cpu_num > 0 && game->plyr[team].is_cpu) {
                    who1 = game_GetWhoSprIdx(game, team ^ 1);
                    winlose = 1;
                } else {
                    who1 = game_GetWhoSprIdx(game, team);
                }
                who2 = -1;
            } else {
                team *= 2;
                i = team ^ 2;
                if (game->plyr_num - game->cpu_num > 0 && team == 1 && game->plyr[i].is_cpu
                        && game->plyr[i + 1].is_cpu) {
                    who1 = game_GetWhoSprIdx(game, i);
                    who2 = game_GetWhoSprIdx(game, i + 1);
                    winlose = 1;
                } else {
                    who1 = game_GetWhoSprIdx(game, team);
                    who2 = game_GetWhoSprIdx(game, team + 1);
                }
            }
            y = 371.0f;
            game_BlackBar(y, 37.0f, t, 0, 60);
            st = 0;
            et = 60;

            if (t < st) {
                return;
            }
            x = 0.0f;
            if (t < et) {
                x += (et - t) * 320.0f / (et - st);
            }
            spr_who1 = Spr_GetSprInfoByName(who_str2[who1]);
            if (who2 >= 0) {
                spr_who2 = Spr_GetSprInfoByName(who_str2[who2]);
            } else {
                spr_who2 = NULL;
            }
            spr = Spr_GetSprInfoByName(str[winlose]);
            w = spr->w + spr_who1->w;
            if (spr_who2) {
                w += spr_who2->w;
            }
            ofx = 0.0f;
            Spr_NormSpr(spr, x + 351.0f, y + 1.0f, 1.0f, 255);
            if (!spr_who2) {
                ofx = who1 < 4 ? 461.0f : 446.0f;
                ofy = who1 < 4 ? 3.0f : 6.0f;
            } else {
                ofx = who1 < 4 ? 461.0f : 446.0f;
                ofx2 = who2 < 4 ? 538.0f : 523.0f;
                ofy = who1 < 4 ? 3.0f : 6.0f;
                ofy2 = who2 < 4 ? 3.0f : 6.0f;
            }
            Spr_NormSpr(spr_who1, x + ofx, y + ofy, 1.0f, 255);
            if (spr_who2) {
                Spr_NormSpr(spr_who2, x + ofx2, y + ofy2, 1.0f, 255);
            }
        }
    }
}

/*
================
game_SprDispPointNum
================
*/
void game_SprDispPointNum(Game *game, float x, float y, float dx, float dy)
{
    int j;
    int s;
    int sc[2];
    SprInfo *spr_num;
    static char *num_str = "0_s";

    for (j = 0; j < 2; j++) {
        sc[j] = game->score.point[j];
    }
    if (!game->score.tie_break) {
        if (sc[0] == sc[1] && sc[0] >= 3) {
            sc[1] = -1;
            sc[0] = -1;
        } else if (sc[0] >= 4 || sc[1] >= 4) {
            if (sc[0] < sc[1]) {
                sc[0] = 3;
                sc[1] = -2;
            } else {
                sc[0] = -2;
                sc[1] = 3;
            }
        }
        for (j = 0; j < 2; j++) {
            if (sc[j] >= 0) {
                sc[j] = MIN(40, sc[j] * 15);
            }
        }
    }
    for (j = 0; j < 2; j++) {
        s = sc[j];
        if (s >= 100) {
            s %= 100;
        }
        if (s == -1) {
            spr_num = Spr_GetSprInfoByName("deuce_s");
            Spr_NormSpr(spr_num, x, y, 1.0f, 255);
        } else if (s == -2) {
            spr_num = Spr_GetSprInfoByName("adv_s");
            Spr_NormSpr(spr_num, x, y, 1.0f, 255);
        } else if (s < 10) {
            *num_str = s + 48;
            spr_num = Spr_GetSprInfoByName(num_str);
            Spr_NormSpr(spr_num, x + 7.0f, y + 5.0f, 1.0f, 255);
        } else {
            *num_str = s / 10 + 48;
            spr_num = Spr_GetSprInfoByName(num_str);
            Spr_NormSpr(spr_num, x + 1.0f, y + 5.0f, 1.0f, 255);
            *num_str = s % 10 + 48;
            spr_num = Spr_GetSprInfoByName(num_str);
            Spr_NormSpr(spr_num, x + 12.0f, y + 5.0f, 1.0f, 255);
        }
        x += dx;
        y += dy;
    }
}

/*
================
game_SprDispPauseMenu

The pause menu with the score of all sets, or the help
================
*/
void game_SprDispPauseMenu(Game *game)
{
    SprInfo *spr;
    SprInfo *spr_num;
    SprInfo *spr_who11;
    SprInfo *spr_who12;
    SprInfo *spr_who21;
    SprInfo *spr_who22;
    float x;
    float y;
    float w;
    float h;
    float x2;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    float y2;    // unused as well
    float ofx;
    float who1_ofx;
    float who2_ofx;
    float scr_ofx;
    float pnt_ofx;
    float grid_ofx;
    float grid2_ofx;
    int who11;
    int who12;
    int who21;
    int who22;
    int total_set;    // unused as well
    int s;
    int *col;    // unused as well
    int alpha;
    int i;
    int j;
    int cur_set;
    static float csr_ofy[] = { 32.0f, 60.0f };
    static char *num_str = "0_s";
    static char *num_str2[5] = { "pnt_0", "pnt_15", "pnt_30", "pnt_40", "adv" };

    x = 250.0f;
    y = 181.0f;
    w = 210.0f;
    h = 124.0f;
    ofx = MAX(0.0f, (1600.0f / 60.0f - game->pause_timer) * 12.0f);
    i = (int) (game->pause_timer - 1600.0f / 60.0f);
    if (i >= 0 && i < 8) {
        alpha = i * 32;
    } else {
        alpha = 255;
    }

    Spr_NormSpr(Spr_GetSprInfoByName("pause"), x + ofx, y, 1.0f, 255);
    spr = Spr_GetSprInfoByName(who_str5[game->pause_pad_no]);
    SET_COLOR(&spr->col, 255, 255, 255, 255);
    Spr_NormSpr(spr, x + ofx + 14.0f, y + 2.0f, 1.0f, 255);
    if (ofx == 0.0f) {
        Spr_NormSpr(Spr_GetSprInfoByName("yaji_r"), x + 9.0f, y + csr_ofy[game->pause_csr], 1.0f, alpha);
    }
    if (game->is_singles) {
        who11 = game_GetWhoSprIdx(game, 0);
        who21 = game_GetWhoSprIdx(game, 1);
        who12 = who22 = -1;
        spr_who12 = spr_who22 = NULL;
    } else {
        who11 = game_GetWhoSprIdx(game, 0);
        who12 = game_GetWhoSprIdx(game, 1);
        who21 = game_GetWhoSprIdx(game, 2);
        who22 = game_GetWhoSprIdx(game, 3);
        spr_who12 = Spr_GetSprInfoByName(who_str[who12]);
        spr_who22 = Spr_GetSprInfoByName(who_str[who22]);
    }
    if (game->game_mode == 0) {
        return;
    }
    game_BlackBar(332.0f, 28.0f, game->pause_timer, 0, 26);
    game_BlackBar(367.0f, 28.0f, game->pause_timer, 0, 26);
    spr_who11 = Spr_GetSprInfoByName(who_str[who11]);
    spr_who21 = Spr_GetSprInfoByName(who_str[who21]);
    if (game->score.set_compo == 0) {
        if (game->score.total_set == 5) {
            who1_ofx = 142.0f;
            who2_ofx = 214.0f;
            scr_ofx = 286.0f;
            grid_ofx = 350.0f;
        } else if (game->score.total_set == 3) {
            who1_ofx = 169.0f;
            who2_ofx = 241.0f;
            scr_ofx = 313.0f;
            grid_ofx = 377.0f;
        } else {
            who1_ofx = 194.0f;
            who2_ofx = 266.0f;
            scr_ofx = 340.0f;
            grid_ofx = 404.0f;
        }
    } else {
        if (game->score.total_set == 5) {
            who1_ofx = 86.0f;
            who2_ofx = 158.0f;
            scr_ofx = 230.0f;
            pnt_ofx = 453.0f;
            grid_ofx = 294.0f;
            grid2_ofx = 525.0f;
        } else if (game->score.total_set == 3) {
            who1_ofx = 116.0f;
            who2_ofx = 188.0f;
            scr_ofx = 260.0f;
            pnt_ofx = 423.0f;
            grid_ofx = 324.0f;
            grid2_ofx = 495.0f;
        } else {
            who1_ofx = 145.0f;
            who2_ofx = 217.0f;
            scr_ofx = 289.0f;
            pnt_ofx = 392.0f;
            grid_ofx = 353.0f;
            grid2_ofx = 464.0f;
        }
    }
    Spr_NormSpr(spr_who11, who1_ofx + ofx, 332.0f, 1.0f, 255);
    Spr_NormSpr(spr_who21, who1_ofx + ofx, 367.0f, 1.0f, 255);
    if (spr_who12) {
        Spr_NormSpr(spr_who12, who2_ofx + ofx, 332.0f, 1.0f, 255);
        Spr_NormSpr(spr_who22, who2_ofx + ofx, 367.0f, 1.0f, 255);
    }
    spr = Spr_GetSprInfoByName("scr_grid");
    cur_set = game->score.set_cnt[0] + game->score.set_cnt[1];
    for (i = 0; i < game->score.total_set; i++) {
        Spr_NormSpr(spr, grid_ofx + ofx + i * 30, 332.0f, 1.0f, 255);
        if (i < cur_set + 1) {
            for (j = 0; j < 2; j++) {
                s = game->score.game_cnt[i][j] % 100;
                if (s < 10) {
                    *num_str = s + 48;
                    spr_num = Spr_GetSprInfoByName(num_str);
                    Spr_NormSpr(spr_num, grid_ofx + ofx + i * 30 + 9.0f, j * 29 + 339, 1.0f, 255);
                } else {
                    *num_str = s / 10 + 48;
                    spr_num = Spr_GetSprInfoByName(num_str);
                    Spr_NormSpr(spr_num, grid_ofx + ofx + i * 30 + 3.0f, j * 29 + 339, 1.0f, 255);
                    *num_str = s % 10 + 48;
                    spr_num = Spr_GetSprInfoByName(num_str);
                    Spr_NormSpr(spr_num, grid_ofx + ofx + i * 30 + 14.0f, j * 29 + 339, 1.0f, 255);
                }
            }
        }
    }
    Spr_NormSpr(Spr_GetSprInfoByName("scr_scr"), scr_ofx + ofx, 352.0f, 1.0f, 255);
    if (game->score.set_compo) {
        Spr_NormSpr(spr, grid2_ofx + ofx, 332.0f, 1.0f, 255);
        Spr_NormSpr(Spr_GetSprInfoByName("scr_pnt"), pnt_ofx + ofx, 352.0f, 1.0f, 255);
        game_SprDispPointNum(game, grid2_ofx + ofx + 2.0f, 334.0f, 0.0f, 30.0f);
    }
}

/*
================
game_SprDrwCharaName

Writes a name with the sprites of game->alphabet: a to z, the full stop, the hyphen. Not called in this release
================
*/
void game_SprDrwCharaName(Game *game, float x, float y, char *name, int col, int alpha)
{
    SprInfo *spr;
    int i;    // unused in the original as well: the debug info lists it and the stack frame has room for it

    while (*name) {
        if (*name != ' ') {
            if (*name == '.') {
                spr = game->alphabet[26];
            } else if (*name == '-') {
                spr = game->alphabet[27];
            } else {
                spr = game->alphabet[tolower(*name) - 'a'];
            }
            SET_COLOR(&spr->col, col, col, col, 255);
            Spr_NormSpr(spr, x, y, 0.0f, alpha);
        }
        x += 13.0f;
        name++;
    }
}

/*
================
game_SprTskDispIntroVs

The presentation before a match. In the world tour the round comes first, for zoom_t frames. Then the length of the match, the
court and the players slide in
================
*/
void game_SprTskDispIntroVs(Tsk *tsk)
{
    Game *game;
    PLYR *plyr;
    int t;
    int cn;
    int alpha;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int i;
    int j;
    int who11;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int who12;    // unused as well
    int who21;    // unused as well
    int who22;    // unused as well
    float x;
    float y;
    float ofx;
    float ofy;
    float w;
    float h;
    float x2;
    float y2;
    float x3;
    float k;
    static char *num_str = "1_m";
    static char *face_str = "face_0";
    static char *style_str[4] = { "typ_net", "typ_all", "typ_hard", "typ_strk" };
    static char *court_str[5] = { "vs_hrd", "vs_cly", "vs_lwn", "vs_indr", "vs_hrd" };
    static char *name_str = "name_0";
    static char str[16];
    SprInfo *spr;
    SprInfo *spr_who11;    // unused as well
    SprInfo *spr_who12;    // unused as well
    SprInfo *spr_who21;    // unused as well
    SprInfo *spr_who22;    // unused as well

    if (tsk->stat == -2 || tsk->stat == -1) {
        TSK_DelSelf(tsk);
    } else {
        t = tsk->timer;
        if (t < 0) {
            return;
        }
        if (t >= 301) {
            TSK_DelSelf(tsk);
        } else {
            game = tsk->ptr;
            alpha = 255;

            x = 66.0f;
            y = game->is_singles ? 153.0f : 98.0f;
            h = game->is_singles ? 115.0f : 230.0f;
            Spr_DrawBoxFill(66.0f, y, 1.0f, 509.0f, 33.0f, 0, 0, 0, alpha);
            Spr_DrawBoxFill(66.0f, y + 33.0f, 1.0f, 4.0f, h, 0, 0, 0, alpha);
            Spr_DrawBoxFill(207.0f, y + 33.0f, 1.0f, 4.0f, h, 0, 0, 0, alpha);
            Spr_DrawBoxFill(300.0f, y + 33.0f, 1.0f, 4.0f, h, 0, 0, 0, alpha);
            Spr_DrawBoxFill(337.0f, y + 33.0f, 1.0f, 4.0f, h, 0, 0, 0, alpha);
            Spr_DrawBoxFill(430.0f, y + 33.0f, 1.0f, 4.0f, h, 0, 0, 0, alpha);
            Spr_DrawBoxFill(571.0f, y + 33.0f, 1.0f, 4.0f, h, 0, 0, 0, alpha);
            Spr_DrawBoxFill(70.0f, y + 33.0f + 111.0f, 1.0f, 230.0f, 4.0f, 0, 0, 0, alpha);
            Spr_DrawBoxFill(341.0f, y + 33.0f + 111.0f, 1.0f, 230.0f, 4.0f, 0, 0, 0, alpha);
            if (!game->is_singles) {
                Spr_DrawBoxFill(70.0f, y + 33.0f + 111.0f + 4.0f + 111.0f, 1.0f, 230.0f, 4.0f, 0, 0, 0, alpha);
                Spr_DrawBoxFill(341.0f, y + 33.0f + 111.0f + 4.0f + 111.0f, 1.0f, 230.0f, 4.0f, 0, 0, 0, alpha);
            }

            ofy = y + 6.0f;
            if (game->score.set_compo == 0) {
                spr = Spr_GetSprInfoByName("tie_brk");
                SET_COLOR(&spr->col, 255, 255, 255, 255);

                Spr_NormSpr(spr, x + 5.0f, ofy, 1.0f, alpha);
            } else {
                strcpy(str, "3game");
                str[0] = game->score.set_compo == 2 ? '6' : '3';
                spr = Spr_GetSprInfoByName(str);
                SET_COLOR(&spr->col, 255, 255, 255, 255);

                Spr_NormSpr(spr, x + 5.0f, ofy, 1.0f, alpha);
            }
            strcpy(str, "1setmtch");
            str[0] = game->score.total_set + 48;
            spr = Spr_GetSprInfoByName(str);
            SET_COLOR(&spr->col, 255, 255, 255, 255);

            Spr_NormSpr(spr, x + 130.0f, ofy, 1.0f, alpha);

            spr = Spr_GetSprInfoByName(court_str[game->court_type]);
            SET_COLOR(&spr->col, 255, 255, 255, 255);

            Spr_NormSpr(spr, x + 328.0f, ofy + 1.0f, 1.0f, alpha);

            for (i = 0; i < game->plyr_num; i++) {
                plyr = &game->plyr[i];
                x = i < game->plyr_num / 2 ? 70.0f : 434.0f;
                ofy = !game->is_singles ? (i & 1) * 115 : 55.0f;
                Spr_DrawBoxFill(x, ofy + 131.0f, 1.0f, 137.0f, 111.0f, plyr_col[i][0], plyr_col[i][1], plyr_col[i][2],
                        alpha / 2);

                cn = game->plyr[i].save.face;
                face_str[5] = cn + 48;
                spr = Spr_GetSprInfoByName(face_str);
                if (i < game->plyr_num / 2) {
                    Spr_RotScaleSpr(spr, spr->w + 211.0f, ofy + 131.0f, 1.0f, 0.0f, 0.0f, -1.0f, 1.0f, 0.0f, 0.0f, 0.0f,
                            0, alpha);
                } else {
                    ofx = 130.0f;
                    Spr_NormSpr(spr, ofx + 211.0f, ofy + 131.0f, 1.0f, alpha);
                }

                sprintf(str, "flag_%02d", plyr->save.nationality);
                ofx = i < game->plyr_num / 2 ? 120.0f : 449.0f;
                Spr_NormSpr(Spr_GetSprInfoByName(str), ofx, ofy + 136.0f, 1.0f, alpha);

                sprintf(str, "nation%02d", plyr->save.nationality);
                spr = Spr_GetSprInfoByName(str);
                SET_COLOR(&spr->col, 0, 0, 0, 255);
                Spr_NormSpr(spr, ofx + 41.0f, ofy + 142.0f, 1.0f, alpha);

                ofx = i < game->plyr_num / 2 ? 74.0f : 437.0f;
                spr = Spr_GetSprInfoByName(plyr->save.lefty ? "hand_l" : "hand_r");
                Spr_NormSpr(spr, ofx, ofy + 216.0f, 1.0f, alpha);

                spr = Spr_GetSprInfoByName(style_str[plyr->save.type]);
                SET_COLOR(&spr->col, 0, 0, 0, 255);
                Spr_NormSpr(spr, ofx, ofy + 229.0f, 1.0f, alpha);

                ofx = i < game->plyr_num / 2 ? 71.0f : 437.0f;
                game_SprDrwCharaName(game, ofx, ofy + 171.0f, plyr->save.name, 0, 255);

                j = game_GetWhoSprIdx(game, i);
                spr = Spr_GetSprInfoByName(who_str3[j]);
                SET_COLOR(&spr->col, 255, 255, 255, 255);
                k = j < 4 ? 0.75f : 1.0f;
                x3 = x2 = i < game->plyr_num / 2 ? 68.0f : 537.0f;
                y2 = ofy + 131.0f;
                w = 36.0f;
                Spr_DrawBoxFill(x2, y2, 1.0f, w, w, 0, 0, 0, 255);
                x2 += 2.0f;
                y2 += 2.0f;
                w -= 4.0f;
                Spr_DrawBoxFill(x2, y2, 1.0f, w, w, plyr_col[i][0], plyr_col[i][1], plyr_col[i][2], 255);
                if (j >= 4) {
                    x3 -= 5.0f;
                    y2 -= 4.0f;
                }
                Spr_RotScaleSpr(spr, x3, y2 + 6.0f, 1.0f, 0.0f, 0.0f, k, k, 0.0f, 0.0f, 0.0f, 0, 255);
            }
            Spr_NormSpr(Spr_GetSprInfoByName("vs"), 286.0f, 226.0f, 1.0f, alpha);
        }
    }
}

/*
================
game_SprDispTrngPoint
================
*/
void game_SprDispTrngPoint(Game *game)
{
    static char *num_str = "0_s";
    int i;
    int j;
    int n;
    float x;
    SprInfo *spr;

    Spr_ScaleSpr(Spr_GetSprInfoByName("scr_waku"), 20.0f, 20.0f, 1.0f, 0.0f, 0.0f, 4.0f, 4.0f, 0, 255);
    spr = Spr_GetSprInfoByName("tr_scr");
    SET_COLOR(&spr->col, 0, 0, 0, 255);
    Spr_NormSpr(spr, 47.0f, 29.0f, 1.0f, 255);
    spr = Spr_GetSprInfoByName("naname");
    SET_COLOR(&spr->col, 0, 0, 0, 255);
    Spr_NormSpr(spr, 215.0f, 28.0f, 1.0f, 255);

    for (i = 0; i < 2; i++) {
        if (i == 0) {
            n = game->trng_hit_num;
            x = 189.0f;
        } else {
            n = game->trng_tgt_num;
            x = n < 10 ? 243.0f : 268.0f;
        }
        for (j = 0; j < 2; j++) {
            *num_str = n % 10 + 48;
            spr = Spr_GetSprInfoByName(num_str);
            Spr_NormSpr(spr, x, 30.0f, 1.0f, 255);
            x -= 25.0f;
            n /= 10;
            if (n == 0) {
                break;
            }
        }
    }
}

/*
================
game_SprDispPoint

The small score during play, faint while the ball is in play
================
*/
void game_SprDispPoint(Game *game)
{
    SprInfo *spr;    // unused in the original as well: the debug info lists it and the stack frame has room for it

    if (game->game_mode == 0) {
        game_SprDispTrngPoint(game);
    } else {
        Spr_NormSpr(Spr_GetSprInfoByName("pnt_grid"), 30.0f, 199.0f, 1.0f, 255);
        Spr_NormSpr(Spr_GetSprInfoByName("point_s"), 30.0f, 229.0f, 1.0f, 255);
        game_SprDispPointNum(game, 31.0f, 201.0f, 29.0f, 0.0f);
    }
}

/*
================
game_SprCalcWhiteInColor

The colour of one corner of the screen: from black to white in 64 frames, then transparent in 64 more. Each corner starts 10
frames after the one before
================
*/
void game_SprCalcWhiteInColor(RwIm2DVertex *v2d, int index, int cnt)
{
    int r;
    int g;
    int b;
    int alpha;

    cnt -= index * 10;
    if (cnt < 0) {
        r = g = b = 0;
        alpha = 255;
    } else if (cnt < 64) {
        r = g = b = cnt * 4;
        alpha = 255;
    } else {
        cnt -= 64;
        if (cnt >= 64) {
            r = g = b = alpha = 0;
        } else {
            r = g = b = 255;
            alpha = (64 - cnt) * 4;
        }
    }
    RwIm2DVertexSetIntRGBA(&v2d[index], r, g, b, alpha);
}

/*
================
game_SprWhiteIn

Fades the picture in over white
================
*/
void game_SprWhiteIn(Game *game, int cnt)
{
    int k;
    int alpha;
    RwIm2DVertex v2d[4];
    static char *str = "c_1_l";    // not used
    static MagCol col;
    SprInfo *spr;    // unused in the original as well: the debug info lists it and the stack frame has room for it

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    for (k = 0; k < 4; k++) {
        game_SprCalcWhiteInColor(v2d, k, cnt);
    }
    Spr_SetBoxVert(v2d, 0.0f, 0.0f, 1.0f, 640.0f, 448.0f, 4);
    RwIm2DRenderPrimitive(rwPRIMTYPETRIFAN, v2d, 4);
    if (cnt > 0 && game->game_mode == 1) {
        // neither the color nor alpha is used: what they were for is gone
        k = MAX(0, 255 - cnt * 4);
        col.red = k;
        col.green = k;
        col.blue = k;
        col.alpha = 255;
        alpha = cnt >= 60 ? MAX(0, 255 - (cnt - 60) * 4) : 255;
        spr = Spr_GetSprInfoByName("round");
        spr->col = col;
        if (game->round_no < 5) {
            str[2] = game->round_no + 49;
            Spr_NormSpr(spr, 244.0f, 200.0f, 0.0f, alpha);
            spr = Spr_GetSprInfoByName(str);
            spr->col = col;
            Spr_NormSpr(spr, 372.0f, 200.0f, 0.0f, alpha);
        } else {
            Spr_NormSpr(spr, 311.0f, 200.0f, 0.0f, alpha);
            spr = Spr_GetSprInfoByName("final");
            spr->col = col;
            Spr_NormSpr(spr, 205.0f, 200.0f, 0.0f, alpha);
        }
    }
}

/*
================
game_SprSetCharaSlctTex
================
*/
void game_SprSetCharaSlctTex(Game *game)
{
    static int face_idx[6] = { 0, 2, 0, 48, 2, 49 };
    static int flag_idx[6] = { 10, 12, 10, 50, 12, 51 };
    static int nation_idx[6] = { 6, 7, 6, 44, 7, 45 };
    static int ptype_idx[6] = { 1, 3, 1, 46, 3, 47 };
    static char str[16];
    int i;
    int j;
    int k;
    int cn;
    int style;
    int ntn;

    for (i = 0; i < game->plyr_num; i++) {
        cn = game->plyr[i].chara_no & 0x3F;
        style = -1;
        if (cn >= 12) {
            cn = 99;
            ntn = 99;
        } else if (cn >= 8) {
            k = cn - 8;
            if (game->plyr_save_buf[k].type < 0) {
                cn = 99;
                ntn = 99;
            } else {
                cn = game->plyr_save_buf[k].face;
                style = game->plyr_save_buf[k].type;
                ntn = game->plyr_save_buf[k].nationality;
            }
        } else {
            ntn = PLYR_GetNationality(cn);
            style = PLYR_GetPlayStyle(cn);
        }
        j = i + (!game->is_singles ? 2 : 0);

        sprintf(str, "face_%d", cn);
        Layobj_ChangeTex(face_idx[j], str);

        sprintf(str, "flag_%02d", ntn);
        Layobj_ChangeTex(flag_idx[j], str);

        sprintf(str, "nation%02d", ntn);
        Layobj_ChangeTex(nation_idx[j], str);

        if (cn == 99) {
            Layobj_ChangeTex(ptype_idx[j], "typ_xxx");
        } else {
            if (style < 0) {
                style = PLYR_GetPlayStyle(cn);
            }
            Layobj_ChangeTex(ptype_idx[j], ptype_str[style]);
        }
    }
}

/*
================
game_SprCharaSlctBase
================
*/
void game_SprCharaSlctBase(Game *game)
{
    static float xy_tbl[6][2] = {
        { 33.0f, 138.0f },
        { 234.0f, 138.0f },
        { 33.0f, 47.0f },
        { 33.0f, 235.0f },
        { 234.0f, 47.0f },
        { 234.0f, 235.0f }
    };
    int i;
    int j;
    float x;
    float y;

    for (i = 0; i < game->plyr_num; i++) {
        j = i + (!game->is_singles ? 2 : 0);
        x = xy_tbl[j][0];
        y = xy_tbl[j][1];
        Spr_DrawBoxFill(x, y, 0.0f, 151.0f, 186.0f, 0, 0, 0, 255);
        game_SprCharaSlctBaseOne(x, y, i);
    }
}

/*
================
game_SprCharaSlctName
================
*/
void game_SprCharaSlctName(Game *game)
{
    int i;
    int j;
    int cn;
    int alpha;
    int col;
    int t;
    int x;
    int y;
    float k;
    float cy;
    char *name;
    SprInfo *spr;
    Layobj *obj;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    static float xy[2][4][2] = {
        {
            { 42.0f, 304.0f },
            { 252.0f, 304.0f }
        },
        {
            { 42.0f, 214.0f },
            { 42.0f, 410.0f },
            { 252.0f, 214.0f },
            { 252.0f, 410.0f }
        }
    };
    static char *num_str = "c_0_s";

    alpha = MIN(255, game->timer * 8);
    for (i = 0; i < 12; i++) {
        t = game->chara_slct_name_timer[i];
        if (t < 0) {
            col = 255;
        } else {
            col = 255 - MIN(255, t * 10);
        }
        if (i < 8) {
            game_SprDrwCharaName(game, 475.0f, i * 29 + 40, PLYR_GetName(i), col, alpha);
        } else {
            j = i - 8;
            if (j < 4) {
                if (game->plyr_save_buf[j].type >= 0) {
                    name = game->plyr_save_buf[j].name;
                    game_SprDrwCharaName(game, 475.0f, i * 29 + 56, name, col, alpha);
                }
            }
        }
    }

    j = game->is_singles == 0;
    for (i = 0; i < game->plyr_num; i++) {
        game_SprDrwCharaName(game, xy[j][i][0], xy[j][i][1], game_ChrSlctGetName(game, i), 0, 255);
    }

    for (i = 0; i < game->plyr_num; i++) {
        j = game->plyr[i].chara_no;
        if (j & 0x80) {
            j &= 0x3F;
            x = 470;
            y = j * 29 + 32;
            if (j >= 8) {
                y += 15;
            }
            t = game->lv_slct_timer[i]++;
            if (t < 10) {
                k = t / 10.0f;
                col = 255;
            } else {
                k = 1.0f;
                col = t % 60;
                if (col >= 31) {
                    col = 60 - col;
                }
                col = col * 55 / 30 + 200;
            }
            Spr_DrawBoxFill(x + 4, y + 4, 0.0f, 136.0f, 19.0f, col, col, col, 255);
            spr = Spr_GetSprInfoByName("level");
            SET_COLOR(&spr->col, 0, 0, 0, 255);
            if (k < 1.0f) {
                cy = spr->h * 0.5f;
                Spr_ScaleSpr(spr, x + 17, y + 6 + cy, 0.0f, 0.0f, cy, 1.0f, k, 0, 255);
            } else {
                Spr_NormSpr(spr, x + 17, y + 6, 0.0f, 255);
            }
            spr = Spr_GetSprInfoByName("lv_yaji");
            SET_COLOR(&spr->col, 0, 0, 0, 255);
            if (k < 1.0f) {
                cy = spr->h * 0.5f;
                Spr_ScaleSpr(spr, x + 92, y + 5 + cy, 0.0f, 0.0f, cy, 1.0f, k, 0, 255);
            } else {
                Spr_NormSpr(spr, x + 92, y + 5, 0.0f, 255);
            }
            num_str[2] = game->cpu_level[i] + 49;
            spr = Spr_GetSprInfoByName(num_str);
            SET_COLOR(&spr->col, 0, 0, 0, 255);
            if (k < 1.0f) {
                cy = spr->h * 0.5f;
                Spr_ScaleSpr(spr, x + 106, y + 7 + cy, 0.0f, 0.0f, cy, 1.0f, k, 0, 255);
            } else {
                Spr_NormSpr(spr, x + 106, y + 7, 0.0f, 255);
            }
        }
    }

    cn = game_MnuGetPad1Chara(game);
    if (cn >= 0) {
        cn &= 0x3F;
        i = cn - 8;
        if (i >= 0 && i < 4) {
            if (game->plyr_save_buf[i].type >= 0) {
                if (game->chara_slct_name_timer[cn] < 'x') {
                    spr = Spr_GetSprInfoByName("sakujyo");
                    y = i * 29 + 242;
                    Spr_NormSpr(spr, 285.0f, y, 0.0f, 255);
                }
            }
        }
    }
}

/*
================
game_SprSetChrSlctCsrPos
================
*/
void game_SprSetChrSlctCsrPos(Game *game, int plyr_no, int csr_pos)
{
    static int mode_tbl[] = { 1, 3 };
    Layobj *obj;
    LayobjKF *kf;
    int i;
    int mi;
    float y;

    for (i = 0; i < 2; i++) {
        obj = Layobj_GetObjPtr(chrslct_csr_obj_no[i][!game->is_singles ? 1 : 0][plyr_no]);
        for (mi = 0; mi < 2; mi++) {
            kf = obj->kf_top[mode_tbl[mi]];
            y = csr_pos * 29 + (i == 0 ? 45 : 30);
            if (csr_pos >= 8) {
                y += 15.0f;
            }
            while (kf) {
                kf->p.y = y;
                kf = kf->next;
            }
        }
    }
}

/*
================
game_SprHideChrSlctCsr
================
*/
void game_SprHideChrSlctCsr(Game *game, int *enable)
{
    static char str[8];
    int pl;
    int i;
    BOOL flag[4];
    Layobj *obj;

    for (pl = 0; pl < game->plyr_num; pl++) {
        flag[pl] = enable[pl];
    }

    for (pl = 0; pl < game->plyr_num; pl++) {
        for (i = 0; i < 2; i++) {
            obj = Layobj_GetObjPtr(chrslct_csr_obj_no[i][!game->is_singles ? 1 : 0][pl]);
            if (flag[pl]) {
                obj->mode = 1;
            } else {
                obj->mode = 0;
            }
        }
    }
}

/*
================
game_SprInitChrSlctCsr
================
*/
void game_SprInitChrSlctCsr(Game *game)
{
    static int mode_tbl[3] = { 2, 1, 3 };
    static int who_obj_no[2][4] = {
        { 30, 31 },
        { 30, 52, 31, 53 }
    };
    static char str[8];
    int pl;
    int i;
    int mi;
    float y;
    Layobj *obj;
    LayobjKF *kf;
    SprInfo *spr;

    for (pl = 0; pl < game->plyr_num; pl++) {
        if (game->plyr_ptn == 5 && pl == 2) {
            i = 1;
        } else {
            i = game_GetWhoSprIdx(game, pl);
        }
        spr = Spr_GetSprInfoByName(who_str5[i]);
        for (i = 0; i < 3; i++) {
            if (i < 2) {
                obj = Layobj_GetObjPtr(chrslct_csr_obj_no[i][!game->is_singles ? 1 : 0][pl]);
                y = pl * 29 + (i == 0 ? 45 : 30);
            } else {
                obj = Layobj_GetObjPtr(who_obj_no[!game->is_singles ? 1 : 0][pl]);
            }
            for (mi = 0; mi < 3; mi++) {
                kf = obj->kf_top[mode_tbl[mi]];
                while (kf) {
                    if (i == 2) {
                        kf->tex = (RwTexture *) spr;
                    } else {
                        if (i == 0) {
                            kf->tex = (RwTexture *) spr;
                            SET_COLOR(&kf->col, 255, 255, 255, 255);
                        } else if (i == 1) {
                            kf->col.red = plyr_col[pl][0];
                            kf->col.green = plyr_col[pl][1];
                            kf->col.blue = plyr_col[pl][2];
                            kf->col.alpha = 255;
                        }
                        kf->p.y = y;
                    }
                    kf = kf->next;
                }
            }
            if (i < 2) {
                if (pl > 0 && game->plyr[pl].is_cpu) {
                    obj->mode = 0;
                }
            }
        }
    }
    for (i = 0; i < 13; i++) {
        game->chara_slct_name_timer[i] = -1;
        if (i < game->plyr_num) {
            if (i == 0 || !game->plyr[i].is_cpu) {
                game->chara_slct_name_timer[i] = 0;
            }
        }
    }
}

/*
================
game_SprCharaSlctBaseOne
================
*/
void game_SprCharaSlctBaseOne(float x, float y, int no)
{
    Spr_DrawBoxFill(x + 4.0f, y + 4.0f, 0.0f, 143.0f, 178.0f, plyr_col[no][0], plyr_col[no][1], plyr_col[no][2], 255);
}

/*
================
game_SetDispJudgeTsk

Shows the umpire's call for 60 frames: 0 let, 1 fault, 2 double fault, 3 out
================
*/
void game_SetDispJudgeTsk(Game *game, int type)
{
    Tsk *tsk;
    SprInfo *spr;
    int i;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    static char *texname[4] = { "let", "fault", "d_fault", "out" };

    if (type == 0) {
        return;
    }
    spr = Spr_GetSprInfoByName(texname[type]);
    if (spr) {
        TSK_FuncDel(game_SprTskDispJudge);
        tsk = TSK_Set(1, game_SprTskDispJudge);
        if (tsk) {
            tsk->ptr = spr;
        }
    }
}

/*
================
game_SetDispSituationTsk

Shows what is special: 0 break point, 1 match point, 2 change of ends, 4 tie-break, 5 replay, 6 demo. 3 has the picture of
2 and isn't used
================
*/
void game_SetDispSituationTsk(Game *game, int type)
{
    Tsk *tsk;
    SprInfo *spr;
    int i;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    static char *texname[6] = { "b_point", "m_point", "change", "p_change", "on_tie", "replay" };

    if (type < 0) {
        return;
    }
    spr = Spr_GetSprInfoByName(texname[type]);
    if (spr) {
        if (TSK_FuncSearch(game_SprTskDispSituation, 2)) {
            TSK_FuncDel(game_SprTskDispSituation);
        }
        tsk = TSK_Set(1, game_SprTskDispSituation);
        if (tsk) {
            tsk->ptr = spr;
            tsk->work[0] = type;
        }
    }
}

/*
================
game_SetDispGameCountTsk
================
*/
Tsk *game_SetDispGameCountTsk(Game *game, int win_team, int game_only)
{
    Tsk *tsk;

    TSK_FuncDel(game_SprTskDispGameCount);
    tsk = TSK_Set(1, game_SprTskDispGameCount);
    if (!tsk) {
        return NULL;
    }
    tsk->ptr = game;
    tsk->work[0] = Magvec_GetSizeVector(&game->ball.v) * 60.0f * 60.0f * 60.0f / 1000.0f;
    tsk->work[0] = MIN(999.0f, MAX(0.0f, tsk->work[0]));

    tsk->work[0] = win_team;
    tsk->work[1] = game_only;

    return tsk;
}

/*
================
game_SetDispPointTsk

Shows the score after a point: 0 the points, 1 the games of the set, which may just have ended
================
*/
void game_SetDispPointTsk(Game *game, int type)
{
    Tsk *tsk;
    int cur_set;

    if (type < 0) {
        return;
    }
    switch (type) {
    case 0:
        TSK_FuncDel(game_SprTskDispPoint);
        tsk = TSK_Set(1, game_SprTskDispPoint);
        if (!tsk) {
            return;
        }
        tsk->work[0] = type;
        tsk->work[2] = game->score.point[0];
        tsk->work[3] = game->score.point[1];
        break;
    case 1:
        tsk = game_SetDispGameCountTsk(game, game->get_team, 1);
        if (!tsk) {
            return;
        }
        cur_set = (&game->score)->set_cnt[0] + (&game->score)->set_cnt[1];
        if (cur_set > 0 && game->score.game_cnt[cur_set][0] + game->score.game_cnt[cur_set][1] == 0) {
            cur_set--;
        }
        tsk->work[2] = game->score.game_cnt[cur_set][0];
        tsk->work[3] = game->score.game_cnt[cur_set][1];
        break;
    case 2:
        tsk = game_SetDispGameCountTsk(game, game->get_team, 0);
        if (!tsk) {
            return;
        }
        tsk->work[2] = game->score.set_cnt[0];
        tsk->work[3] = game->score.set_cnt[1];
        break;
    }

    tsk->ptr = game;
}

/*
================
game_SetDispWinLoseTsk
================
*/
void game_SetDispWinLoseTsk(Game *game)
{
    Tsk *tsk;

    if (game->score_result == 3) {
        TSK_FuncDel(game_SprTskDispWinLose);
        tsk = TSK_Set(1, game_SprTskDispWinLose);
        if (tsk) {
            tsk->ptr = game;
        }
    }
}

/*
================
game_SetDispMarkTsk
================
*/
void game_SetDispMarkTsk(Game *game)
{
    Tsk *tsk;

    TSK_FuncDel(game_SprTskDispMark);
    tsk = TSK_Set(1, game_SprTskDispMark);
    if (tsk) {
        tsk->ptr = game;
    }
}

/*
================
game_SetDispServiceTsk

Starts the display of the speed, in km/h. Each press of the button L3 during the toss has made it 1 km/h higher
================
*/
void game_SetDispServiceTsk(Game *game)
{
    Tsk *tsk;

    TSK_FuncDel(game_SprTskDispServiceSpeed);
    tsk = TSK_Set(1, game_SprTskDispServiceSpeed);
    if (!tsk) {
        return;
    }
    tsk->ptr = game;
    tsk->work[0] = Magvec_GetSizeVector(&game->ball.v) * 60.0f * 60.0f * 60.0f / 1000.0f;
    tsk->work[0] += game->sv_spdup_cnt;
    tsk->work[0] = MIN(999.0f, MAX(0.0f, tsk->work[0]));
}

/*
================
game_SprTskHitEffect

The flash when a racket hits the ball: 8 pictures, one a frame, on a square that faces the camera. ptr is its place, work[0]
its size
================
*/
void game_SprTskHitEffect(Tsk *tsk)
{
    static RwIm3DVertex v3d[4];
    static MagVec ov = { 0.0f, 0.0f, 0.0f };
    static MagVec vert[4] = {
        { 0.15f, 0.15f, 0.0f },
        { 0.15f, -0.15f, 0.0f },
        { -0.15f, 0.15f, 0.0f },
        { -0.15f, -0.15f, 0.0f }
    };
    static char name[16];
    MagMtx *mtx;
    MagVec v;
    MagVec v2;
    SprInfo *spr;
    int i;
    int ptn;

    if (tsk->stat == -2 || tsk->stat == -1) {
        TSK_DelSelf(tsk);
        return;
    }

    ptn = tsk->timer;
    if (ptn >= 8) {
        TSK_DelSelf(tsk);
        return;
    }

    if (tsk->stat == 0) {
        tsk->stat++;
    }
    mtx = tsk->ptr;
    Magmtx_Transform(mtx, &v, &ov);
    for (i = 0; i < 4; i++) {
        RwV3dScale(&v2, &vert[i], tsk->work[0] * -1.0f);
        CAM_DirectToCam(CAM_GetCurrent(), &v2, &v2);
        RwV3dAdd(&v2, &v2, &v);
        RwIm3DVertexSetPos(&v3d[i], v2.x, v2.y, v2.z);
        RwIm3DVertexSetU(&v3d[i], i < 2 ? 0.0f : 1.0f);
        RwIm3DVertexSetV(&v3d[i], i & 1 ? 1.0f : 0.0f);
        RwIm3DVertexSetRGBA(&v3d[i], 255, 255, 255, 255);
    }
    strcpy(name, "hit1");
    name[3] = ptn + '1';
    spr = Spr_GetSprInfoByName(name);
    if (!spr) {
        TSK_DelSelf(tsk);
        return;
    }

    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *) rwSHADEMODEGOURAUD);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *) rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *) rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *) FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *) FALSE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, spr->raster);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *) FALSE);
    if (RwIm3DTransform(v3d, 4, NULL, rwIM3D_VERTEXUV)) {
        RwIm3DRenderPrimitive(rwPRIMTYPETRISTRIP);
    }
    RwIm3DEnd();
}

/*
================
game_SetHitEffectTsk
================
*/
void game_SetHitEffectTsk(Game *game, int plyr_no)
{
    // In the release of 2001 mtx_idx and frame belong to a second way that never runs: at the frame 8 of the player's
    // skin, with mtx[0] and mtx[1] in turn
    static int mtx_idx = 0;    // not used
    static MagMtx mtx[4];
    RwFrame *frame;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    Tsk *tsk;
    MagVec tmp;
    MagVec tmp2;
    PANM *panm;

    panm = &game->panm[plyr_no];

    tsk = TSK_Set(2, game_SprTskHitEffect);
    if (tsk) {
        MagMtx tmp_mtx;    // unused as well

        tmp2 = game->ball.p;
        Rwutl_WorldTransform(&tmp, &tmp2);
        tsk->ptr = &mtx[plyr_no];
        Magmtx_InitMatrix(&mtx[plyr_no]);
        Magmtx_Translate(&mtx[plyr_no], &tmp);
        tsk->ptr = &mtx[plyr_no];
    }
    if (0) {    // never true
        frame = RhSkinFrameGetFrame(game->panm[plyr_no].skin[0], 8);
        if (frame) {
            tsk = TSK_Set(2, game_SprTskHitEffect);
            if (tsk) {
                if (mtx_idx && mtx_idx != 1) {
                    mtx_idx = 0;
                }
                tsk->ptr = &mtx[mtx_idx];
                mtx[mtx_idx] = *RwFrameGetMatrix(frame);
                mtx_idx ^= 1;
            }
        }
    }
    if (tsk) {
        if (game->powerful_shot) {
            tsk->work[0] = 3.0f;
        } else {
            tsk->work[0] = game->plyr[plyr_no].charge_cnt_rec / 30.0f + 1.0f;
        }
    }
}

/*
================
game_SprImpact

The displays for the moment when a player hits the ball
================
*/
void game_SprImpact(Game *game, int plyr_no)
{
    if (game->plyr[plyr_no].shot_type == 3) {
        game_SetDispServiceTsk(game);
    }
    game_SetHitEffectTsk(game, plyr_no);
}

/*
================
game_SetOrDeleteTitleSpr

Not called in this release
================
*/
void game_SetOrDeleteTitleSpr(Game *game, int sw)
{
    static char *tex_name[] = { "ttl_bg", "ttl_bg2" };
    int i;

    if (sw) {
        Cdrom_SetMrgFileAdr(game->menu_mrg_file[4]);
        for (i = 0; i < 2; i++) {
            game_PreLoadAndSetSpriteTim2Tex(tex_name[i], 1);
        }
        Cdrom_ReleaseMrgFile2();
    } else {
        for (i = 0; i < 2; i++) {
            Spr_Delete(Spr_GetSprInfoByName(tex_name[i]));
            UTL_ReleasePreLoadTexOne(tex_name[i]);
        }
    }
}

/*
================
game_SetOrDeleteCourtSlctSpr

Not called in this release
================
*/
void game_SetOrDeleteCourtSlctSpr(Game *game, int sw)
{
    static char *co_name[4] = { "co_hrd2", "co_cly2", "co_lwn2", "co_indr2" };
    int i;

    if (sw) {
        Cdrom_SetMrgFileAdr(game->menu_mrg_file[3]);
        for (i = 0; i < 4; i++) {
            game_PreLoadAndSetSpriteTim2Tex(co_name[i], 1);
        }
        Cdrom_ReleaseMrgFile2();
    } else {
        for (i = 0; i < 4; i++) {
            Spr_Delete(Spr_GetSprInfoByName(co_name[i]));
            UTL_ReleasePreLoadTexOne(co_name[i]);
        }
    }
}

/*
================
gamen_SprNowLoading

Draws the loading screen at once, outside the normal frame
================
*/
void gamen_SprNowLoading(Game *game)
{
    RwTexture *tex;
    SprInfo *spr;

    CAM_SetCurrent(game->cam);
    CAM_Clear();
    CAM_Begin();
    tex = UTL_LoadTim2Tex("cdrom0:/", "nowload", 0, 0.0f, 0);
    spr = Spr_SetSprite(tex->raster, "nowload");
    Spr_NormSpr(spr, 400.0f, 350.0f, 1.0f, 255);
    CAM_End();
    CAM_ShowRaster();
    RwTextureDestroy(tex);
    Spr_Delete(spr);
}

/*
================
game_SprInitGrowth
================
*/
void game_SprInitGrowth(Game *game)
{
    PLYR_SAVE *save;
    static char str[16];
    int i;
    int j;
    int s;
    float *pf;    // unused in the original as well: the debug info lists it and the stack frame has room for it

    save = &game->plyr[0].save;

    sprintf(str, "face_%d", save->face);
    Layobj_ChangeTex(6, str);

    sprintf(str, "flag_%d", save->nationality);
    Layobj_ChangeTex(8, str);

    sprintf(str, "nation_%d", save->nationality);
    Layobj_ChangeTex(31, str);

    Layobj_ChangeTex(32, ptype_str[save->type]);

    s = save->skill.point;
    strcpy(str, "c_0_s");
    for (i = 3; i >= 0; i--) {
        j = s % 10;
        str[2] = s % 10 + 48;
        Layobj_ChangeTex(i + 18, str);
        s /= 10;
        if (s == 0) {
            i--;
            break;
        }
    }

    for (; i >= 0; i--) {
        Layobj_ChangeTex(i + 18, "///");
    }
}

/*
================
game_SprDispGrowth
================
*/
void game_SprDispGrowth(Game *game)
{
    RwIm2DVertex v2d[8];
    float cx;
    float cy;
    float x;
    float y;
    float ang;
    float r;
    float k;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    float f;
    float rk;
    float *pf[3];
    int i;
    int j;

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    cx = 210.0f;
    cy = 228.0f;
    for (j = 0; j < 3; j++) {
        pf[j] = &game->growth[j].fore;
    }
    if (game->stat == 9) {
        rk = (20 - game->exit_timer) / 20.0f;
        if (rk <= 0.0f) {
            return;
        }
    } else {
        rk = 1.0f;
    }
    for (j = 0; j < 3; j++) {
        ang = -30.0f;
        for (i = 0; i < 8; i++) {
            if (j == 0) {
                RwIm2DVertexSetIntRGBA(&v2d[i], 0.0f, 0.0f, 128.0f, 150.0f);
            } else if (j == 1) {
                RwIm2DVertexSetIntRGBA(&v2d[i], 0.0f, 0.0f, 128.0f, 100.0f);
            } else {
                RwIm2DVertexSetIntRGBA(&v2d[i], 0.0f, 0.0f, 128.0f, 50.0f);
            }
            if (i == 7) {
                v2d[i] = v2d[1];
            } else {
                if (i == 0) {
                    x = y = 0.0f;
                } else {
                    if (j != 2) {
                        r = pf[j][i - 1] * 0.8f / 600.0f;
                    } else {
                        f = sqrtf(pf[j][i - 1] - pf[1][i - 1]) * 20.0f;
                        r = (pf[1][i - 1] * 0.8f + f) / 600.0f;
                    }
                    r = MIN(1.0f, r) * 90.0f * rk;
                    x = r * cosf(DEG2RAD(ang));
                    y = r * sinf(DEG2RAD(ang));
                }
                SET_VECTOR(&v2d[i].u.els.scrVertex, cx + x, cy - y, 1.0f);
                ang += 60.0f;
            }
        }
        RwIm2DRenderPrimitive(rwPRIMTYPETRIFAN, v2d, 8);
    }
}

/*
================
game_SprDispGameOver
================
*/
void game_SprDispGameOver(Game *game)
{
    int alpha;
    int t;
    static int x = 200;
    static int y = 200;

    if (game->stat >= 5) {
        t = (60 - game->timer) * 255 / 60;
    } else {
        t = game->timer * 2;
    }
    alpha = MAX(0, MIN(255, t));
    Spr_NormSpr(Spr_GetSprInfoByName("gover_l"), 64.0f, 0.0f, 0.0f, alpha);
    Spr_NormSpr(Spr_GetSprInfoByName("gover_r"), 320.0f, 0.0f, 0.0f, alpha);
    if (alpha >= 255) {
        Spr_NormSpr(Spr_GetSprInfoByName("gameover"), x, y, 0.0f, alpha);
    }
}

/*
================
game_SprDispEnding

The ending: a picture that fades in and out in 120 frames each, and its text, which comes after it and goes before it
================
*/
void game_SprDispEnding(Game *game)
{
    int a1;
    int a2;
    int t;
    static int x = 200;
    static int y = 200;

    t = game->enter_timer - 1;
    if (t < 0) {
        return;
    }
    if (t < 120) {
        a1 = t * 255 / 120;
        a2 = 0;
    } else if (t < 240) {
        t -= 120;
        a1 = 255;
        a2 = t * 255 / 120;
    } else if (t < 300) {
        a1 = 0;
        a2 = 255;
    } else if (t < 420 && game->round_no < 14) {
        a1 = 0;
        t = 420 - t;
        a2 = t * 255 / 120;
    } else {
        a1 = 0;
        a2 = 255;
    }
    Spr_SetDefaultRenderState();

    Spr_NormSpr(game->end_bg_spr[0], 0.0f, 0.0f, 1.0f, a1);
    Spr_NormSpr(game->end_bg_spr[1], 512.0f, 0.0f, 1.0f, a1);
    Spr_NormSpr(game->end_bg_spr[2], 0.0f, 0.0f, 1.0f, a2);
    Spr_NormSpr(game->end_bg_spr[3], 512.0f, 0.0f, 1.0f, a2);
}

/*
================
game_SprAdviceTsk

The advice, in the middle of the match. It stays for 31 to 91 frames; after the first 31 a button ends it
================
*/
void game_SprAdviceTsk(Tsk *tsk)
{
    SprInfo *spr;
    float x;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    float y;    // unused as well
    float a;    // unused as well
    int pushed;
    int i;
    int j;

    if (tsk->stat == -1 || tsk->stat == -2) {
        TSK_DelSelf(tsk);
    } else {
        spr = Spr_GetSprInfoByName("ad_waku");
        SET_COLOR(&spr->col, 255, 255, 0, 255);
        Spr_NormSpr(spr, 64.0f, 208.0f, 0.0f, 255);

        spr = tsk->ptr;
        SET_COLOR(&spr->col, 0, 0, 0, 255);
        Spr_NormSpr(spr, 70.0f, 213.0f, 0.0f, 255);
        j = (int) tsk->work[1];
        pushed = 0;
        for (i = 0; i < j; i++) {
            if (IPT_pad[i].btn_e & 0x820) {
                pushed = 1;
                break;
            }
        }

        if (tsk->timer >= 181 || (tsk->timer >= 61 && pushed)) {
            tsk->stat = -2;
        }
    }
}

/*
================
game_SprSetAdviceTsk
================
*/
void game_SprSetAdviceTsk(Game *game, int no)
{
    static char str[9] = "ad_ms_00";
    SprInfo *spr;
    Tsk *tsk;

    if (!game->option.advice_sw) {
        return;
    } else if (game->advice.disp_cnt[game->advice.no] >= 3) {
        return;
    } else if (game->game_mode == 1 && game->round_no >= 3) {
        return;
    }

    str[7] = no + '0';    // BUG: 10 gives ':' (guess: without a sprite of that name)
    spr = Spr_GetSprInfoByName(str);
    if (spr) {
        TSK_FuncDel(game_SprAdviceTsk);
        tsk = TSK_Set(3, game_SprAdviceTsk);
        if (tsk) {
            tsk->work[0] = no;
            tsk->work[1] = MAX(1, game->plyr_num - game->cpu_num);
            tsk->ptr = spr;
            // BUG: when game_MovePlayer asks for number 2, advice.no can be -1, and this counts up enable_sw
            game->advice.disp_cnt[game->advice.no]++;
        }
    }
}

/*
================
game_SprIsAdviceDisp

Not called in this release
================
*/
int game_SprIsAdviceDisp(void)
{
    if (TSK_FuncSearch(game_SprAdviceTsk, 0)) {
        return 1;
    } else {
        return 0;
    }
}

/*
================
game_CalcBlink

Returns an alpha that goes up and down between 127 and 255, 64 frames for both ways
================
*/
int game_CalcBlink(Game *game)
{
    int alpha;

    alpha = game->timer * 4 % 256;
    if (alpha >= 129) {
        alpha = 256 - alpha;
    }
    alpha += 127;

    return alpha;
}

/*
================
game_SprDispHikariEffect
================
*/
void game_SprDispHikariEffect(Game *game)
{
    float cs;
    float ofx;
    float k;
    float k2;
    float kx;
    float ky;
    float kc;
    float rx;
    float ry;
    float sgn;
    int t1;
    int t2;
    int t3;
    int t;
    int a;
    int i;
    int j;
    PLYR *plyr;
    Calg *calg;
    MagVec *r;
    static int tbl[12][3] = {
        { 0, 2, 30 },
        { 2, 7, 10 },
        { 7, 10, 20 },
        { 7, 10, 20 },
        { 10, 15, 30 },
        { 15, 18, 20 },
        { 18, 20, 10 },
        { 20, 28, 20 },
        { 28, 30, 30 },
        { 30, 33, 10 },
        { 33, 38, 30 },
        { 38, 40, 10 }
    };

    if (game->court_type == 3) {
        return;
    }
    if (game->court_type == 4) {
        t = game->timer % 2400;
        i = 0;
        for (; t > tbl[i][1] * 60; i++) {
        }

        kc = t - tbl[i][0] * 60;
        j = tbl[i][1] - tbl[i][0];
        kc /= j * 60;
        kc = (int) (kc * 360.0f * tbl[i][2] * j) % 360;
        kc = (cosf(DEG2RAD(kc - 180.0f)) + 1.0f) * 0.5f;
        kc = kc * 0.1f + 0.9f;
    } else {
        kc = 1.0f;
    }
    plyr = &game->plyr[game->score.server];
    calg = game->cur_calg;

    if (game->phase == 27 || game->phase == 28) {
        r = &calg->cam->r;
        rx = UTL_Adj180(r->x - -10.0f);
        ry = fabsf(UTL_Adj180(r->y - -5.0f));
        if (rx > 25.0f) {
            k = 0.0f;
        } else if (rx < -25.0f) {
            k = 0.0f;
        } else if (ry < 135.0f) {
            k = 0.0f;
        } else {
            k = 1.0f - fabsf(rx / 25.0f);
            k *= (ry - 135.0f) / 45.0f;
            k = MAX(0.0f, MIN(1.0f, k));
        }
        k2 = k;
    } else {
        if (calg->alg_no == 8) {
            k = MAX(0.0f, 1.0f - calg->timer / 60.0f);
            k2 = k;
        } else {
            if (calg->alg_no == 7) {
                k = 0.0f;
                if (plyr->stat == 1) {
                    if (plyr->ball->stat) {
                        k = MAX(0.0f, 1.0f - calg->timer / 60.0f);
                    } else {
                        k = 1.0f;
                    }
                } else if (plyr->stat == 0) {
                    k = 1.0f;
                }
            } else {
                if (game->hikari_timer < 60) {
                    k = game->hikari_timer / 60.0f;
                    game->hikari_timer++;
                } else {
                    k = 1.0f;
                }
                k = 0.0f;
            }
            k = (k + 1.0f) * 0.5f;
            k2 = 1.0f;
        }
    }

    ky = 0.5f;
    if (game->court_type == 1) {
        sgn = -1.0f;
        ofx = 640.0f;
    } else {
        sgn = 1.0f;
        ofx = 0.0f;
    }
    kx = sgn;
    t1 = 240;
    t2 = 240;
    t3 = 360;

    j = game->court_type;
    t = game->timer;
    if (j == 4) {
        t = 0;
    }

    cs = cosf(DEG2RAD(t % t1 * (360.0f / t1)));
    cs = (cs + 1.0f) * 0.5f;
    a = (int) (cs * 64.0f + 160.0f);
    Spr_ScaleSpr(game->hikari_spr[j][0], ofx, 0.0f, 0.0f, 0.0f, 0.0f, kx * 640.0f / 128.0f, ky * 448.0f / 64.0f, 0,
            (int) (a * k * kc));

    if (j == 1) {
        return;
    }
    cs = cosf(DEG2RAD(t % t2 * (360.0f / t2)));
    cs = (cs + 1.0f) * 0.5f;
    a = (int) (cs * 32.0f + 160.0f);
    Spr_ScaleSpr(game->hikari_spr[j][1], sgn * cs * 64.0f + ofx, 0.0f, 0.0f, 0.0f, 0.0f, kx * 640.0f / 128.0f,
            ky * 448.0f / 64.0f, 0, (int) (a * k2 * kc));

    cs = cosf(DEG2RAD((t + 10) % t3 * (360.0f / t3)));
    cs = (cs + 1.0f) * 0.5f;
    a = (int) (cs * 32.0f + 160.0f);
    Spr_ScaleSpr(game->hikari_spr[j][2], sgn * cs * 64.0f + ofx, 0.0f, 0.0f, 0.0f, 0.0f, kx * 640.0f / 128.0f,
            ky * 448.0f / 64.0f, 0, (int) (a * k2 * kc));
}

/*
================
game_InitTrainingSpr
================
*/
void game_InitTrainingSpr(Game *game)
{
    int n;

    Cdrom_ReadMrgFile("cdrom0:/training.mrg", 0x80000);
    game->training_tex = UTL_LoadTim2Tex("cdrom0:/", "training", 0, 0.0f, 1);
    n = Spr_SetMergeSprite(game->training_tex->raster, Cdrom_GetMrgFileAdr("training.map"));
    printf("training spr set(%d)\n", n);
    Cdrom_ReleaseMrgFile();
}

/*
================
game_TermTrainingSpr
================
*/
void game_TermTrainingSpr(Game *game)
{
    int n;

    n = Spr_DeleteMergeSprite(game->training_tex->raster, NULL);
    printf("training spr deleted(%d)\n", n);
    RwRasterDestroy(game->training_tex->raster);
    RwTextureDestroy(game->training_tex);
    game->training_tex = NULL;
}

/*
================
game_SprTskDispTraining
================
*/
void game_SprTskDispTraining(Tsk *tsk)
{
    Game *game;
    SprInfo *spr;
    int i;
    int level;
    float x;
    float y;
    float t;
    float cy;
    float k;
    float kk;
    static char str[16];
    struct {
    char *name;                                     // 0x0
    float k;                                        // 0x4
    float x;                                        // 0x8
    float y;                                        // 0xC
    int delay;                                      // 0x10
    int col;                                        // 0x14
} tbl[] = {
        { "tr_kaku", 4.0f, 170.0f, 76.0f, 0, 1 },
        { "trinng", 1.0f, 220.0f, 84.0f, 10, 0 },
        { "bun", 1.0f, 189.0f, 138.0f, 10, 0 },
        { "level", 1.0f, 227.0f, 193.0f, 10, 0 },
        { "arrow02", 1.0f, 335.0f, 194.0f, 10, 0 },
        { "c_0_l", 1.0f, 347.0f, 190.0f, 10, 0 },
        { "c_1_l", 1.0f, 372.0f, 190.0f, 10, 0 },
        { "arrow01", 1.0f, 400.0f, 194.0f, 10, 0 },
        { "tr_waku", 4.0f, 196.0f, 232.0f, 10, 1 },
        { "mato_01", 1.0f, 203.0f, 239.0f, 20, 1 },
        { "bttn_01", 1.0f, 263.0f, 239.0f, 20, 1 },
        { "mato_02", 1.0f, 327.0f, 239.0f, 20, 1 },
        { "bttn_02", 1.0f, 387.0f, 239.0f, 20, 1 },
        { "mato_03", 1.0f, 203.0f, 303.0f, 20, 1 },
        { "bttn_03", 1.0f, 263.0f, 303.0f, 20, 1 },
        { "mato_04", 1.0f, 327.0f, 303.0f, 20, 1 },
        { "bttn_04", 1.0f, 387.0f, 303.0f, 20, 1 },
        { NULL }
    };

    if (tsk->stat == -1 || tsk->stat == -2) {
        TSK_DelSelf(tsk);
    } else {
        game = tsk->ptr;
        level = game->trng_level + 1;
        t = tsk->timer;

        for (i = 0;; i++) {
            if (!tbl[i].name) {
                break;
            }
            strcpy(str, tbl[i].name);
            if (!strcmp(str, "c_0_l")) {
                str[2] = level / 10 + 48;
            } else if (!strcmp(str, "c_1_l")) {
                str[2] = level % 10 + 48;
            }
            spr = Spr_GetSprInfoByName(str);
            if (tbl[i].col) {
                SET_COLOR(&spr->col, 255, 255, 255, 255);
            } else {
                SET_COLOR(&spr->col, 0, 0, 0, 255);
            }
            cy = spr->h / 2.0f;
            x = tbl[i].x;
            y = tbl[i].y;
            k = tbl[i].k;
            kk = MAX(0.0f, MIN(1.0f, (t - tbl[i].delay) / 10.0f));
            Spr_ScaleSpr(spr, x, cy * k + y, 0.0f, 0.0f, cy, k, k * kk, 0, 255);
        }
        return;
        tsk->stat = -2;
    }
}

/*
================
game_LoadGrowthBg

Not called in this release
================
*/
void game_LoadGrowthBg(Game *game)
{
    int face;
    int i;
    int j;
    char name[64];

    face = game->plyr[0].save.face;
    i = game->round_no;
    sprintf(name, "cdrom0:/new/chr%02d%c.mrg", face, "ab"[game->round_no / 3]);
    Cdrom_ReadMrgFile(name, 0x100000);
    for (j = 0; j < 2; j++) {
        sprintf(name, "chr%02d_%d%d", face, i, j + 1);
        game->growth_bg_tex[j] = UTL_LoadTim2Tex("", name, 0, 0.0f, 1);
        sprintf(name, "grw_bg%d", j + 1);
        game->growth_spr[j] = Spr_SetSprite(game->growth_bg_tex[j]->raster, name);
    }
    Cdrom_ReleaseMrgFile();
}

/*
================
game_DestroyGrowthBg

Not called in this release
================
*/
void game_DestroyGrowthBg(Game *game)
{
    int j;

    for (j = 0; j < 2; j++) {
        Spr_Delete(game->growth_spr[j]);
        game->growth_spr[j] = NULL;
        RwRasterDestroy(game->growth_bg_tex[j]->raster);
        RwTextureDestroy(game->growth_bg_tex[j]);
        game->growth_bg_tex[j] = NULL;
    }
}

/*
================
game_InitEndingSpr
================
*/
void game_InitEndingSpr(Game *game)
{
    RwTexture *tex;
    int i;

    for (i = 0;; i++) {
        if (!ending_tex_tbl[i]) {
            break;
        }
        tex = UTL_PreLoadTim2Tex("", ending_tex_tbl[i], 0, 0.0f, 1);
        Spr_SetSprite(tex->raster, ending_tex_tbl[i]);
    }
}

/*
================
game_TermEndingSpr
================
*/
void game_TermEndingSpr(Game *game)
{
    int i;

    for (i = 0;; i++) {
        if (!ending_tex_tbl[i]) {
            break;
        }
        UTL_ReleasePreLoadTexOne(ending_tex_tbl[i]);
        Spr_Delete(Spr_GetSprInfoByName(ending_tex_tbl[i]));
    }
}
