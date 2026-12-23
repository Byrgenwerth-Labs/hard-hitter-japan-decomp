// game_mnu.c -- menus: title, options, a new player, the settings of a single match, the tournaments of the world tour
//
// Every screen has the set of functions that game_mn2.c describes. Here most of them keep the merge file in memory until
// Delete..Sprite; only Fm and Mt free it in Set..Sprite. The short names of the screens:
//
// Ptype   the style of a new player      Title   title
// Na      nationality                    Court   court of a single match
// Pl      face, clothes and so on        Ex1     singles or doubles
// Fm      strokes                        Ex2     who plays whom
// Name    name                           Se      number of sets
//                                        Mt      tournaments of the week in the world tour
//
// A new player goes through Name, Ptype, Pl, Na and Fm. The choice itself is in the Mnu.. functions here, or in the phases of
// game.c. Their stat counts the steps: load, show, choose, leave. The last is mostly 100.

#include "common.h"

static char *menu_mrg_fname[14] = {
    "common", "intro_vs", "mrg_rslt", "mrg_slct", "mrg_ttl", "on_game", "option", "saveload", "new/nameentr",
    "new/q_and_a", "new/stylslct", "new/nation", "new/frm_slct", "go_00"
};
static int menu2mrg_tbl[25][2] = {
    { 0 },
    { 1 },
    { 2 },
    { 2, 1 },
    { 2, 2 },
    { 3 },
    { 3, 1 },
    { 3, 2 },
    { 8 },
    { 9 },
    { 3, 3 },
    { 10 },
    { 11 },
    { 12 },
    { 3, 4 },
    { 3, 5 },
    { 3, 6 },
    { 3, 7 },
    { 3, 8 },
    { 4 },
    { 4, 1 },
    { 5 },
    { 6 },
    { 7 },
    { 13 }
};
static int phase2menu_tbl[18][2] = {
    { 3, 19 },
    { 5, 20 },
    { 6, 5 },
    { 7, 14 },
    { 8, 16 },
    { 9, 17 },
    { 10, 6 },
    { 11, 22 },
    { 12, 8 },
    { 14, 9 },
    { 15, 10 },
    { 16, 11 },
    { 17, 12 },
    { 18, 13 },
    { 25, 1 },
    { 26, 21 },
    { 29, 3 },
    { -1 }
};
static char pad_tbl[9][4][5] = {
    {
        { 0, 1, -1 },
        "\377",
        "\377",
        "\377"
    },
    {
        { 0, -1 },
        { 1, -1 },
        "\377",
        "\377"
    },
    {
        { 0, 1, -1 },
        "\377",
        "\377",
        "\377"
    },
    {
        { 0, 1, 2, 3, -1 },
        "\377",
        "\377",
        "\377"
    },
    {
        { 0, 2, 3, -1 },
        { 1, -1 },
        "\377",
        "\377"
    },
    {
        { 0, 1, -1 },
        { 2, 3, -1 },
        "\377",
        "\377"
    },
    {
        { 0, -1 },
        { 1, -1 },
        { 2, 3, -1 },
        "\377"
    },
    {
        { 0, -1 },
        { 1, -1 },
        { 2, -1 },
        { 3, -1 }
    },
    {
        { 0, 1, 2, 3, -1 },
        "\377",
        "\377",
        "\377"
    }
};
static int pad_idx[4];
static int new_active;

/*
================
game_GetMenuNo
================
*/
int game_GetMenuNo(Game *game, int phase_no)
{
    int i;
    int n;

    for (i = 0;; i++) {
        if (phase2menu_tbl[i][0] < 0) {
            n = -1;
            break;
        }

        if (phase2menu_tbl[i][0] == phase_no) {
            n = phase2menu_tbl[i][1];
            if (!game->is_singles) {
                if (phase_no == 7 || phase_no == 10 || phase_no == 29) {
                    n++;
                }
            }
            break;
        }
    }
    return n;
}

/*
================
game_StartReadNextMrgFile
================
*/
int game_StartReadNextMrgFile(Game *game)
{
    int menu_no;
    int mrg_no;

    menu_no = game_GetMenuNo(game, game->phase_after_exit);
    if (menu_no < 0) {
        return -1;
    }
    mrg_no = menu2mrg_tbl[menu_no][0];
    if (mrg_no < 0 || mrg_no >= 14) {
        return -1;
    }
    game_StartReadMenuMrgFile(game, mrg_no);
    return 0;
}

/*
================
game_GetMrgFileAdr
================
*/
void *game_GetMrgFileAdr(Game *game, int no)
{
    return game->menu_mrg_file[menu2mrg_tbl[no][0]];
}

/*
================
game_PreLoadAndSetSpriteTim2Tex
================
*/
SprInfo *game_PreLoadAndSetSpriteTim2Tex(char *name, BOOL half_alpha)
{
    RwTexture *tex;

    tex = UTL_PreLoadTim2Tex("cdrom0:/", name, 0, 0.0f, half_alpha);
    return Spr_SetSprite(tex->raster, name);
}

/*
================
game_InitCommonParts
================
*/
void game_InitCommonParts(Game *game)
{
    char name[16];
    int i;

    Cdrom_ReadMrgFile("cdrom0:/common.mrg", 0x100000);
    for (i = 0; i < 2; i++) {
        sprintf(name, "common%d", i + 1);
        game->menu_com_tex[i] = UTL_LoadTim2Tex("cdrom0:/", name, 0, 0.0f, 1);
        strcat(name, ".map");
        Spr_SetMergeSprite(game->menu_com_tex[i]->raster, Cdrom_GetMrgFileAdr(name));
    }
    for (i = 0; i < 2; i++) {
        sprintf(name, "bg%d", i + 1);
        game->menu_bg_tex[i] = UTL_LoadTim2Tex("cdrom0:/", name, 0, 0.0f, 1);
        Spr_SetSprite(game->menu_bg_tex[i]->raster, name);
    }
    Cdrom_ReleaseMrgFile();

    strcpy(name, "c_a");
    for (i = 0; i < 26; i++) {
        name[2] = i + 97;
        game->alphabet[i] = Spr_GetSprInfoByName(name);
    }
    game->alphabet[i++] = Spr_GetSprInfoByName("c_dot");
    game->alphabet[i++] = Spr_GetSprInfoByName("c_minus");
}

/*
================
game_TermCommonParts
================
*/
void game_TermCommonParts(Game *game)
{
    int i;
    int n;
    int n2;

    for (i = n = n2 = 0; i < 2; i++) {
        n += Spr_DeleteMergeSprite(game->menu_bg_tex[i]->raster, NULL);
        RwTextureDestroy(game->menu_bg_tex[i]);
        game->menu_bg_tex[i] = NULL;
        n2 += Spr_DeleteMergeSprite(game->menu_com_tex[i]->raster, NULL);
        RwTextureDestroy(game->menu_com_tex[i]);
        game->menu_com_tex[i] = NULL;
    }
    printf("common spr deleted(%d+%d)\n", n, n2);
}

/*
================
game_InitLayobjMenu
================
*/
void game_InitLayobjMenu(Game *game, int menu_no)
{
    char str[128];    // unused in the original as well: the debug info lists it and the stack frame has room for it
    void *p;    // unused as well
    int n;
    int no;
    void *mrg;

    mrg = game_GetMrgFileAdr(game, menu_no);
    Cdrom_SetMrgFileAdr(mrg);
    game->menu_tex = UTL_PreLoadTim2Tex("cdrom0:/", "merge", 0, 0.0f, 1);
    if (!game->menu_tex) {
        DBG_FatalErr("menu_tex can't create", "", (void *) menu_no, game);
    }
    n = Spr_SetMergeSprite(game->menu_tex->raster, Cdrom_GetMrgFileAdr("merge.map"));
    printf("SET:spr_num = %d\n", n);
    no = menu2mrg_tbl[menu_no][1];
    Layobj_InitData(UTL_GetMrgPtr(mrg, no));
    Layobj_SetModeAll(1, 0);
    Layobj_SetModeAll(2, 0);
    game->menu_slct_ok = 0;
    Cdrom_ReleaseMrgFile2();
}

/*
================
game_TermLayobjMenu
================
*/
void game_TermLayobjMenu(Game *game, int menu_no)
{
    int n;
    int i;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    static char str1[9] = "mrg1.map";
    static char str2[5] = "mrg1";
    RwTexture *tex;    // unused as well

    if (menu_no == 11) {
        for (;;) {
        }
    } else if (menu_no == 9) {
        for (;;) {
        }
    } else {
        Layobj_TermData();
        Cdrom_SetMrgFileAdr(game_GetMrgFileAdr(game, menu_no));

        n = Spr_DeleteMergeSprite(game->menu_tex->raster, Cdrom_GetMrgFileAdr("merge.map"));
        printf("DEL:spr_num = %d\n", n);
        UTL_ReleasePreLoadTexOne("merge");
        game->menu_tex = NULL;
        Cdrom_ReleaseMrgFile2();
    }
}

/*
================
game_TskReadMenuMrgFile
================
*/
void game_TskReadMenuMrgFile(Tsk *tsk)
{
    void *p;
    int mrg_no;
    int size;
    int cnt;
    Game *game;
    char tmp_fn[64];

    if (tsk->stat == 0) {
        *(void **) &tsk->work[1] = NULL;    // the file's address goes into a float's place
        tsk->stat++;
    }
    if (tsk->stat == -2 || tsk->stat == -1) {
        p = *(void **) &tsk->work[1];
        if (p) {
            MEM_Free(p);
        }
        TSK_DelSelf(tsk);
    } else {
        game = tsk->ptr;
        mrg_no = (int) tsk->work[0];

        switch (tsk->stat) {
        case 1:
            if (!Cdrom_IsLoadFileEnd()) {
                break;
            }
            cnt = (int) tsk->work[2];
            if (cnt < 60) {
                tsk->work[2] = cnt + 1;
                if (Sound_IsCdReading()) {
                    break;
                }
            }
            tsk->stat++;
            // fall through
        case 2:
            if (mrg_no == 10) {
                size = 0x180000;
            } else if (mrg_no == 0 || mrg_no == 3 || mrg_no == 9 || mrg_no == 4 || mrg_no == 7) {
                size = 0x100000;
            } else {
                size = 0x80000;
            }
            p = MEM_AllocWithType(-3, size);
            strcpy(tmp_fn, "cdrom0:/");
            if (mrg_no == 13) {
                strcat(tmp_fn, "gameover/");
                menu_mrg_fname[mrg_no][4] = game->plyr[0].save.face + 48;
            }
            strcat(tmp_fn, menu_mrg_fname[mrg_no]);
            strcat(tmp_fn, ".mrg");
            size = Cdrom_LoadFile(tmp_fn, p, 0);
            if (size > 0) {
                p = MEM_ReAlloc(p, size);
                *(void **) &tsk->work[1] = p;
                tsk->stat++;
            } else {
                MEM_Free(p);
            }
            break;
        case 3:
            if (Cdrom_IsLoadFileEnd()) {
                p = *(void **) &tsk->work[1];
                if (!game->menu_mrg_file[mrg_no]) {
                    game->menu_mrg_file[mrg_no] = p;
                }
                TSK_DelSelf(tsk);
            }
            break;
        }
    }
}

/*
================
game_StartReadMenuMrgFile
================
*/
void game_StartReadMenuMrgFile(Game *game, int mrg_no)
{
    Tsk *tsk;
    int i;

    if (game->menu_mrg_file[mrg_no]) {
        return;
    }

    for (i = 0;; i++) {
        tsk = TSK_FuncSearch(game_TskReadMenuMrgFile, i);
        if (tsk) {
            if ((int) tsk->work[0] == mrg_no) {
                return;
            }
            continue;
        }
        break;
    }

    tsk = TSK_Set(5, game_TskReadMenuMrgFile);
    if (!tsk) {
        game_DrwTermDispTsk(game);
        tsk = TSK_Set(5, game_TskReadMenuMrgFile);
        if (!tsk) {
            DBG_FatalErr("fread tsk cant create.\n", (void *) mrg_no, NULL, NULL);
        }
    }
    tsk->ptr = game;
    tsk->work[0] = mrg_no;
}

/*
================
game_DestroyMenuMrgFile
================
*/
void game_DestroyMenuMrgFile(Game *game)
{
    int i;

    for (i = 0; i < 14; i++) {
        if (game->menu_mrg_file[i]) {
            MEM_Free(game->menu_mrg_file[i]);
            game->menu_mrg_file[i] = NULL;
        }
    }
}

/*
================
game_InitQandA
================
*/
void game_InitQandA(Game *game)
{
    static char str[64];
    int menu_no;
    int n;
    int i;
    void *mrg;
    RwTexture *tex;

    menu_no = 9;
    mrg = game_GetMrgFileAdr(game, menu_no);
    Cdrom_SetMrgFileAdr(mrg);
    for (i = 0; i < 3; i++) {
        sprintf(str, "mrg%d", i + 1);
        tex = UTL_PreLoadTim2Tex("cdrom0:/", str, 0, 0.0f, 1);
        if (!tex) {
            DBG_FatalErr("Q and A menu_tex can't create", "", (void *) i, game);
        }
        sprintf(str, "mrg%d.map", i + 1);
        n = Spr_SetMergeSprite(tex->raster, Cdrom_GetMrgFileAdr(str));
        printf("SET:spr_num = %d\n", n);
    }
    game->menu_slct_ok = 0;
    Cdrom_ReleaseMrgFile2();
}

/*
================
game_TermQandA
================
*/
void game_TermQandA(Game *game)
{
    int menu_no;
    int n;
    int i;
    static char str1[9] = "mrg1.map";
    static char str2[5] = "mrg1";
    RwTexture *tex;

    menu_no = 9;
    Cdrom_SetMrgFileAdr(game_GetMrgFileAdr(game, menu_no));
    for (i = 0; i < 3; i++) {
        str1[3] = str2[3] = i + 49;
        tex = Rwutl_TexDictionaryFindNamedTexture(str2);
        n = Spr_DeleteMergeSprite(tex->raster, Cdrom_GetMrgFileAdr(str1));
        printf("DEL:spr_num = %d\n", n);
        UTL_ReleasePreLoadTexOne(str2);
    }
    Cdrom_ReleaseMrgFile2();
}

/*
================
game_InitStylSlct
================
*/
void game_InitStylSlct(Game *game)
{
    char str[128];
    void *p;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int menu_no;
    int n;
    int i;
    void *mrg;
    RwTexture *tex;

    menu_no = 11;
    mrg = game_GetMrgFileAdr(game, menu_no);
    Cdrom_SetMrgFileAdr(mrg);
    for (i = 0; i < 7; i++) {
        sprintf(str, "mrg%d", i + 1);
        tex = UTL_PreLoadTim2Tex("cdrom0:/", str, 0, 0.0f, 1);
        if (!tex) {
            DBG_FatalErr("stylslct menu_tex can't create", "", (void *) i, game);
        }
        sprintf(str, "mrg%d.map", i + 1);
        n = Spr_SetMergeSprite(tex->raster, Cdrom_GetMrgFileAdr(str));
        printf("SET:spr_num = %d\n", n);
    }
    Layobj_InitData(UTL_GetMrgPtr(mrg, 0));
    Layobj_SetModeAll(1, 0);
    Layobj_SetModeAll(2, 0);
    game->menu_slct_ok = 0;
    Cdrom_ReleaseMrgFile2();
}

/*
================
game_TermStylSlct
================
*/
void game_TermStylSlct(Game *game)
{
    int n;
    int i;
    static char str1[9] = "mrg1.map";
    static char str2[5] = "mrg1";
    RwTexture *tex;

    Layobj_TermData();

    for (i = 0; i < 7; i++) {
        str1[3] = str2[3] = i + 49;
        tex = Rwutl_TexDictionaryFindNamedTexture(str2);
        n = Spr_DeleteMergeSprite(tex->raster, Cdrom_GetMrgFileAdr(str1));
        printf("DEL:spr_num = %d\n", n);
        UTL_ReleasePreLoadTexOne(str2);
    }
}

/*
================
game_StylSlctUpdateFace
================
*/
void game_StylSlctUpdateFace(Game *game)
{
    static char face_str[8] = "styl_00";
    static char alpha_str[2] = "a";

    face_str[6] = game->menu_csr_ary[0] + 48;
    Layobj_ChangeTex(3, face_str);
    alpha_str[0] = game->menu_csr_ary[0] + 97;
    Layobj_ChangeTex(20, alpha_str);
}

/*
================
game_StylSlctUpdateWear
================
*/
void game_StylSlctUpdateWear(Game *game)
{
    static char wear_str[7] = "wear00";
    static char alpha_str[2] = "a";
    int i;

    if (game->menu_csr_ary[0] == 7 || game->menu_csr_ary[0] == 8) {
        i = game->menu_csr_ary[1] + 10;
    } else {
        i = game->menu_csr_ary[1] + 20;
    }
    sprintf(wear_str, "wear%02d", i);
    Layobj_ChangeTex(4, wear_str);
    alpha_str[0] = game->menu_csr_ary[1] + 97;
    Layobj_ChangeTex(21, alpha_str);
}

/*
================
game_StylSlctUpdateHeight
================
*/
void game_StylSlctUpdateHeight(Game *game)
{
    Layobj *obj;
    LayobjKF *kf;
    int i;
    int j;
    int m;
    float k;
    static char num_str[4] = "0_s";

    j = game->menu_csr_ary[2];
    for (i = 0; i < 3; i++) {
        num_str[0] = j % 10 + 48;
        j /= 10;
        Layobj_ChangeTex(24 - i, num_str);
    }

    k = game->menu_csr_ary[2] / 180.0f;
    obj = Layobj_GetObjPtr(5);
    for (m = 0; m < 16; m++) {
        kf = obj->kf_top[m];
        while (kf) {
            kf->kx = kf->ky = k;
            kf = kf->next;
        }
    }
}

/*
================
game_StylSlctUpdateHand
================
*/
void game_StylSlctUpdateHand(Game *game)
{
    static char *hand_tbl[] = { "right", "left" };

    Layobj_ChangeTex(34, hand_tbl[game->menu_csr_ary[3]]);
}

/*
================
game_ChangeFormAnim

Starts the movement that fits the cursor on both models: forehand, backhand or serve in the chosen form. On OK, where
game_DrwExec draws neither, they stand still
================
*/
void game_ChangeFormAnim(Game *game)
{
    static char *name[13] =
            { "m036", "m043", "m078", "m087", "m161", "m159", "m162", "m164", "m160", "m166", "m165", "m163", "m181" };
    RhSkinAnimSkin *animskin;
    int sex;
    int anm_no;
    int i;
    float spd;

    sex = game->plyr->save.face == 7 || game->plyr->save.face == 8;
    animskin = game->panm[sex].skin[0];
    RhSkinAnimStopAllAnims(animskin);
    spd = 1.0f;
    if (game->menu_csr == 0) {
        anm_no = game->menu_csr_ary[0];
    } else if (game->menu_csr == 1) {
        anm_no = game->menu_csr_ary[1] + 2;
    } else if (game->menu_csr == 2) {
        anm_no = game->menu_csr_ary[2] + 4;
        spd = 1.3f;
    } else {
        anm_no = 12;
        spd = 0.0f;
    }
    RhSkinAnimDirectStartAnim(animskin, name[anm_no], 0.0f, 100.0f, spd, 1.0f, 1, 0);

    for (i = 0; i < 2; i++) {
        RhSkinAnimAddTime(game->panm[i].skin[0], 1000.0f / 60.0f);
    }
}

/*
================
game_InitFormPlayer

Loads a man and a woman who show the forms
================
*/
void game_InitFormPlayer(Game *game)
{
    int i;

    game->panm[0].skin[0] = RhSkinAnimSkinLoad("cdrom0:/chara/agassi/agassi0.dff");
    game->panm[1].skin[0] = RhSkinAnimSkinLoad("cdrom0:/chara/hingis/hingis0.dff");
    for (i = 0; i < 2; i++) {
        UTL_DisablePreLit(game->panm[i].skin[0]->atomic, NULL);
        game_MaterialWhite(game->panm[i].skin[0]->atomic, NULL);
    }
    game_ChangeFormAnim(game);

    game_CamSetCurIdx(game, 0);
    game->cur_calg->next_alg_no = -2;
    SET_VECTOR(&game->cur_cam->p, 0.0f, 0.0f, 0.0f);
    SET_VECTOR(&game->cur_cam->r, 0.0f, 0.0f, 0.0f);

    game->chara_lgt[0] = LGT_CreateAmbient(Rwutl_GetWorld());
}

/*
================
game_TermFormPlayer
================
*/
void game_TermFormPlayer(Game *game)
{
    int i;

    LGT_Destroy(game->chara_lgt[0]);
    game->chara_lgt[0] = NULL;
    for (i = 0; i < 2; i++) {
        RhSkinAnimSkinDestroy(game->panm[i].skin[0]);
    }
}

/*
================
game_DispFormPlayer

Draws the one of the two that fits the player's face, and the racket at frame 8 of the skeleton
================
*/
void game_DispFormPlayer(Game *game)
{
    RwFrame *frame;
    MagMtx *mtx;
    int i;
    int j;
    int lod;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int t;    // unused as well
    int alpha;    // unused as well
    void *tmp_p;    // unused as well
    RhSkinAnimSkin *skin;
    static float lgt_ang = 0.0f;    // not used
    static MagVec col[4] = {
        { 11.0f, 174.0f, 232.0f },
        { 255.0f, 128.0f, 0.0f },
        { 0.0f, 169.0f, 53.0f }
    };
    static MagVec fv[4] = {
        { -1.0f, -0.9f, 10.0f },
        { -0.9f, -0.9f, 10.0f },
        { -0.9f, -0.9f, 10.0f },
        { -0.9f, -0.9f, 10.0f }
    };

    if (game->stat < 2 || game->stat >= 100) {
        return;
    }
    MEM_SetType(-13);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *) rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *) rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *) FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *) TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *) TRUE);

    i = game->menu_csr;
    LGT_SetColor(game->chara_lgt[0], col[i].x / 255.0f, col[i].y / 255.0f, col[i].z / 255.0f);
    LGT_DisableAll();
    LGT_Enable(game->chara_lgt[0]);

    j = game->plyr[0].save.face;
    if (j == 7 || j == 8) {
        i = 1;
    } else {
        i = 0;
    }
    skin = game->panm[i].skin[0];
    frame = RpAtomicGetFrame(skin->atomic);
    if (frame) {
        mtx = RwFrameGetMatrix(frame);
        if (mtx) {
            Magmtx_InitMatrix(mtx);
            Magmtx_Translate(mtx, &fv[game->menu_csr]);
            Magmtx_RotateY(mtx, -180.0f);
            RpAtomicRender(skin->atomic);
        }
    }
    LGT_DisableAll();
    MEM_ReturnType();
}

/*
================
game_MnuAnsShuffle
================
*/
void game_MnuAnsShuffle(Game *game)
{
    int i;
    int j;
    int s1;
    int s2;

    for (i = 0; i < 4; i++) {
        game->ans_type_ary[i] = i;
    }
    for (i = 0; i < 20; i++) {
        s1 = RANDOM() % 4;
        s2 = RANDOM() % 4;
        j = game->ans_type_ary[s1];
        game->ans_type_ary[s1] = game->ans_type_ary[s2];
        game->ans_type_ary[s2] = j;
    }
}

/*
================
game_MnuCsrV

Moves menu_csr up or down between min and max, with loop from one end to the other. Returns 1 if it has moved
================
*/
int game_MnuCsrV(Game *game, int min, int max, int loop)
{
    if (IPT_menu_pad->btn_r & 0x24000) {
        if (!loop) {
            if (game->menu_csr + 1 > max) {
                return 0;
            }
        }
        if (++game->menu_csr > max) {
            game->menu_csr = min;
        }
    } else if (IPT_menu_pad->btn_r & 0x11000) {
        if (!loop) {
            if (game->menu_csr - 1 < min) {
                return 0;
            }
        }
        if (--game->menu_csr < min) {
            game->menu_csr = max;
        }
    } else {
        return 0;
    }
    game_SndPlaySystem(game, 1);
    return 1;
}

/*
================
game_MnuSetOptLayobjBgmVol
================
*/
void game_MnuSetOptLayobjBgmVol(Game *game)
{
    static char str[6] = "c_0_l";

    str[2] = game->menu_csr_ary[0] + 48;
    Layobj_ChangeTex(7, str);
}

/*
================
game_MnuSetOptLayobjModeV
================
*/
void game_MnuSetOptLayobjModeV(Game *game)
{
    int m1;
    int m2;
    int i;

    Layobj_SetModeAll(1, 0);
    Layobj_SetMode(game->menu_csr, 4, 0);
    Layobj_SetMode(game->menu_csr + 16, 4, 0);
    Layobj_SetMode(6, 4, 0);

    for (i = 0; i < 5; i++) {
        if (i == game->menu_csr) {
            m1 = m2 = 4;
            Layobj_SetMode(i + 7, m1, 0);
            if (i) {
                Layobj_SetMode(i + 11, m2, 0);
            }
            continue;
        }
        if (game->menu_csr_ary[i]) {
            m1 = 5;
            m2 = 1;
        } else {
            m1 = 1;
            m2 = 5;
        }
        Layobj_SetMode(i + 7, m1, 0);
        if (i) {
            Layobj_SetMode(i + 11, m2, 0);
        }
    }
}

/*
================
game_MnuSetOptLayobjModeWaku
================
*/
void game_MnuSetOptLayobjModeWaku(Game *game)
{
    int m1;
    int m2;
    int i;

    if (game->menu_csr_ary[game->menu_csr] && game->menu_csr) {
        m1 = 5;
        m2 = 4;
    } else {
        m1 = 4;
        m2 = 5;
    }
    if (game->menu_csr != 5) {
        Layobj_SetMode(game->menu_csr + 22, m1, 0);
        if (game->menu_csr) {
            Layobj_SetMode(game->menu_csr + 27, m2, 0);
        }
    }

    for (i = 32; i < 42; i++) {
        Layobj_SetMode(i, 1, 0);
    }
    i = game->menu_csr * 2;
    if (i == 10) {
        i--;
    } else if (i) {
        if (game->menu_csr_ary[game->menu_csr] == 0) {
            i--;
        }
    }
    Layobj_SetMode(i + 32, 4, 0);
}

/*
================
game_MnuSetCharSlctLayobj
================
*/
void game_MnuSetCharSlctLayobj(Game *game)
{
    int i;
    int cn;

    if (game->game_mode == 1) {
        cn = game->plyr[0].chara_no & 0x3F;
        if (cn >= 12) {
            game->plyr[1].chara_no = 63;
        } else if (cn >= 8) {
            cn -= 8;
            if (game->plyr_save_buf[cn].type < 0) {
                game->plyr[1].chara_no = 63;
            } else {
                game->plyr[0].save.face = game->plyr_save_buf[cn].face;
                game_SetArcadeEnemy(game);
            }
        } else {
            game_SetArcadeEnemy(game);
        }
    }
    for (i = 0; i < game->plyr_num; i++) {
        game_SprSetChrSlctCsrPos(game, i, game->plyr[i].chara_no & 0x3F);
    }
    game_SprSetCharaSlctTex(game);
}

/*
================
game_DecideChara
================
*/
void game_DecideChara(Game *game, int cn2, int pl, int pad)
{
    int i;
    int j;

    Layobj_SetMode(cn2 + 14, pl + 8, 0);
    game->plyr[pl].chara_no &= 0x3F;
    j = ++pad_idx[pad];
    j = pad_tbl[game->plyr_ptn][pad][j];
    if (j >= 0) {
        game->plyr[j].chara_no = j | 0x40;
        if (pad == 1) {
            i = 3;
        } else {
            i = game_GetCharaSlctActiveCpu(game);
        }
        game_AvoidCharaBatting(game, i);
        new_active = game->plyr[j].chara_no & 0x3F;
    }
}

/*
================
game_MnuGetPad1Chara
================
*/
int game_MnuGetPad1Chara(Game *game)
{
    return game->plyr[pad_tbl[game->plyr_ptn][0][pad_idx[0]]].chara_no;
}

/*
================
game_MnuOption

The options. menu_csr is the line, menu_csr_ary the settings:

0  volume of the music, 0 to 5
1  0 stereo, 1 mono
2  advice, 3 change of ends, 4 power gauge, 5 scope: 0 on, 1 off
6  loads the options

Volume and sound change at once; start takes over everything and saves it

stat 0  copies the options into menu_csr_ary
     1  loads the pictures
     3  the choice
     4  sets up loading from the memory card, 5 loads
     6  sets up saving, 7 saves
     100  leaves for phase_after_exit
================
*/
void game_MnuOption(Game *game)
{
    int old;
    int old2;
    int i;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int m1;    // unused as well
    int m2;    // unused as well
    int ret;
    int d;
    int max;

    switch (game->stat) {
    case 0:
        game->menu_csr = 0;
        game->menu_csr_ary[0] = game->option.bgm_vol;
        game->menu_csr_ary[1] = game->option.stereo_mode != 1;
        game->menu_csr_ary[2] = game->option.advice_sw == 0;
        game->menu_csr_ary[3] = game->option.change_end_sw == 0;
        game->menu_csr_ary[4] = game->option.disp_charge_sw == 0;
        game_StartReadMenuMrgFile(game, 6);
        game->stat++;
        // fall through
    case 1:
        if (!game_GetMrgFileAdr(game, 22)) {
            break;
        }
        game_InitLayobjMenu(game, 22);
        game_MnuSetOptLayobjBgmVol(game);
        game_McInitDisp(game);
        MemCardSetAddress(&game->option);
        MemCardSetLength(20);
        game->disp = 1;
        game->stat++;
        // fall through
    case 2:
        if (game->enter_timer++ >= 20) {
            Layobj_SetModeAll(1, 0);
            game_MnuSetOptLayobjModeV(game);
            game_MnuSetOptLayobjModeWaku(game);
            game->menu_slct_ok = 1;
            game->stat++;
        }
        break;
    case 3:
        old = game->menu_csr;
        if (game_MnuCsrV(game, 0, 5, 0)) {
            game_MnuSetOptLayobjModeV(game);
            game_MnuSetOptLayobjModeWaku(game);
        } else if ((IPT_menu_pad->btn_e & 0xCA000) && game->menu_csr != 5) {
            d = IPT_menu_pad->btn_e & 0x48000 ? -1 : 1;
            max = game->menu_csr == 0 ? 5 : 1;
            old2 = game->menu_csr_ary[game->menu_csr];
            game->menu_csr_ary[game->menu_csr] = MAX(0, MIN(max, old2 + d));
            if (game->menu_csr_ary[game->menu_csr] != old2) {
                game_SndPlaySystem(game, 1);
                if (game->menu_csr == 0) {
                    game_SndSetBgmVolume(game->menu_csr_ary[game->menu_csr]);
                    game_MnuSetOptLayobjBgmVol(game);
                } else if (game->menu_csr == 1) {
                    Sound_ChangeMode(game->menu_csr_ary[1] == 0);
                }
                Layobj_SetMode(game->menu_csr + 7, 4, 0);
                if (game->menu_csr) {
                    Layobj_SetMode(game->menu_csr + 11, 4, 0);
                }
                game_MnuSetOptLayobjModeWaku(game);
            }
        } else if (IPT_menu_pad->btn_e & 0x20) {
            if (game->menu_csr == 5) {
                game_SndPlaySystem(game, 0);

                game->stat = 4;
            }
        } else if (IPT_menu_pad->btn_e & 0x800) {
            game_SndPlaySystem(game, 0);
            game->option.bgm_vol = game->menu_csr_ary[0];
            game->option.stereo_mode = game->menu_csr_ary[1] == 0;
            game->option.advice_sw = game->menu_csr_ary[2] == 0;
            game->option.change_end_sw = game->menu_csr_ary[3] == 0;
            game->option.disp_charge_sw = game->menu_csr_ary[4] == 0;
            game_McInitDisp(game);

            game->stat = 6;
        } else if (IPT_menu_pad->btn_e & 0x40) {
            game_SndSetBgmVolume(game->option.bgm_vol);
            Sound_ChangeMode(game->option.stereo_mode);
            game_SndPlaySystem(game, 2);
            game->phase_after_exit = 5;
        }
        break;
    case 4:
        game->mc.focus = 0;
        game->mc.rno[0] = 0;
        Memcard_SetMode(MC_MODE_SYSLOAD);
        game->stat++;
        break;
    case 5:
        ret = game_MemCardMain(game, 1);
        FlushCache(0);
        if (ret) {
            if (ret > 0) {
                game->menu_csr_ary[0] = game->option.bgm_vol;
                game->menu_csr_ary[1] = game->option.stereo_mode != 1;
                game->menu_csr_ary[2] = game->option.advice_sw == 0;
                game->menu_csr_ary[3] = game->option.change_end_sw == 0;
                game->menu_csr_ary[4] = game->option.disp_charge_sw == 0;
                game_MnuSetOptLayobjBgmVol(game);
                game_MnuSetOptLayobjModeV(game);
                game_MnuSetOptLayobjModeWaku(game);
                game_SndSetBgmVolume(game->option.bgm_vol);
                Sound_ChangeMode(game->option.stereo_mode);
            }
            game->stat = 3;
        }
        break;
    case 6:
        game->mc.focus = 0;
        game->mc.rno[0] = 0;
        Memcard_SetMode(MC_MODE_SYSSAVE);
        game->stat++;
        break;
    case 7:
        ret = game_MemCardMain(game, 0);
        FlushCache(0);
        if (ret > 0) {
            game->phase_after_exit = 5;
        } else if (ret == -2) {
            game->phase_after_exit = 5;
        } else if (ret < 0) {
            game->stat = 6;
        }
        break;
    case 100:
        if (game->exit_timer++ < 20) {
            break;
        }
        game->disp = 0;
        game_TermLayobjMenu(game, 22);
        game->next_phase = game->phase_after_exit;
    }
    if (game->phase_after_exit >= 0 && game->stat < 100) {
        Layobj_SetModeAll(1, 0);
        Layobj_SetModeAll(3, 0);
        game_McTermDisp(game);
        game->stat = 100;
    }
}

/*
================
game_MnuCharaSlct

The choice of the characters. stat: 0 load, 1 set up, 2 choose, 3 set up the memory card, 4 load a player from it, 5 leave

clw->decide of each player: 0 choosing, 1 choosing the level of the computer, 2 done
================
*/
void game_MnuCharaSlct(Game *game)
{
    int i;
    int j;
    int cn;
    int cn2;
    int old;
    int chara_num;
    int n;
    int ret;
    int pl;
    BOOL all_decide;
    BOOL menu_pad_used;    // unused in the original as well: the debug info and the stack frame have it
    BOOL changed;
    unsigned int btn_e;
    unsigned int btn_r;
    static int pad;
    static int pad_num;
    static int load_pn;
    static int enable[4];

    MEM_SetType2(23);
    chara_num = 13;
    if (game->game_mode == 2) {
        chara_num--;
    }

    switch (game->stat) {
    case 0:
        for (i = 0; i < game->plyr_num; i++) {
            if (game->game_mode != 1) {
                game->plyr[i].chara_no = i;

                game->plyr[i].chara_no |= 0x40;
            } else {
                if (i == 0) {
                    game->plyr[i].chara_no = 64;
                    game->plyr[i].save.face = 0;
                } else {
                    game_SetArcadeEnemy(game);
                }
            }
            pad_idx[i] = 0;
            game->cpu_level[i] = game->cpu_level_rec[i];
        }
        game_StartReadMenuMrgFile(game, 3);
        game->stat++;
        // fall through
    case 1:
        i = game->is_singles ? 6 : 7;
        if (!game_GetMrgFileAdr(game, i)) {
            break;
        }
        game_InitLayobjMenu(game, i);
        game_SprSetCharaSlctTex(game);
        game_SprInitChrSlctCsr(game);
        game->disp = 1;
        game->stat++;
        // fall through
    case 2:
        if (game->enter_timer++ >= 20) {
            Layobj_ChangeModeAll(2, 1, 0);
            n = game->game_mode != 1 ? game->plyr_num : 1;
            for (i = 0; i < n; i++) {
                if (i == 0 || !game->plyr[i].is_cpu) {
                    Layobj_SetMode(i + 14, 4, 0);
                }
            }
            game->menu_slct_ok = 1;
            game->stat++;
        }
        break;
    case 3:
        all_decide = 1;
        for (i = 0; i < game->plyr_num; i++) {
            if (game->plyr[i].chara_no & 0xC0) {
                all_decide = 0;
                break;
            }
        }

        for (i = 0; i < game->plyr_num; i++) {
            enable[i] = 0;
        }
        if (all_decide) {
            for (i = 0; i < game->plyr_num; i++) {
                if (game->plyr[i].chara_no >= 12) {
                    game->plyr[i].chara_no = 12;
                } else if (game->plyr[i].chara_no >= 8) {
                    j = game->plyr[i].chara_no - 8;
                    game->plyr[i].save = game->plyr_save_buf[j];
                } else {
                    game->plyr[i].save.face = game->plyr[i].chara_no;
                }
            }
            if (game->game_mode == 1 && game->plyr[0].chara_no == 12) {
                game_InitPlyr0Save(game);
                game->phase_after_exit = 12;
            } else {
                for (i = 0; i < game->plyr_num; i++) {
                    game->cpu_level_rec[i] = game->cpu_level[i];
                }
                game->phase_after_exit = 20;
            }
        } else {
            changed = 0;
            pad_num = MAX(1, game->plyr_num - game->cpu_num);
            for (pad = 0; pad < pad_num; pad++) {
                new_active = -1;
                pl = pad_tbl[game->plyr_ptn][pad][pad_idx[pad]];
                btn_e = (int) IPT_pad[pad].btn_e;
                btn_r = (int) IPT_pad[pad].btn_r;
                if (pl >= 0) {
                    enable[pl] = 1;
                    cn = game->plyr[pl].chara_no;
                    cn2 = cn & 0x3F;
                    if (cn & 0x80) {
                        old = game->cpu_level[pl];
                        if (btn_r & 0x48000) {
                            game->cpu_level[pl] = MAX(0, old - 1);
                        } else if (btn_r & 0x82000) {
                            game->cpu_level[pl] = MIN(4, old + 1);
                        } else if (btn_e & 0x820) {
                            game_SndPlaySystem(game, 0);
                            game_DecideChara(game, cn2, pl, pad);
                            changed = 1;
                        }
                        if (old != game->cpu_level[pl]) {
                            game_SndPlaySystem(game, 1);
                        }
                    } else if (cn & 0x40) {
                        j = cn2 - 8;
                        if (btn_e & 0x80) {
                            if (j >= 0 && j < 4 && pad == 0) {
                                if (game->plyr_save_buf[j].type >= 0) {
                                    game_SndPlaySystem(game, 0);
                                    game->plyr_save_buf[j].type = -1;
                                    changed = 1;
                                }
                            }
                        } else if (btn_e & 0x820) {
                            game_SndPlaySystem(game, 0);
                            if (j >= 0 && j < 4) {
                                if (game->plyr_save_buf[j].type < 0) {
                                    if (pad == 0) {
                                        load_pn = pl;
                                        game->stat++;
                                    }
                                    break;
                                } else {
                                    game->plyr_save_idx[pl] = j;
                                }
                            }
                            if (game->plyr[pl].is_cpu) {
                                game->plyr[pl].chara_no |= 0x80;
                                game->plyr[pl].chara_no &= ~0x40;
                                game->lv_slct_timer[pl] = 0;
                            } else {
                                game_DecideChara(game, cn2, pl, pad);
                                changed = 1;
                            }
                        } else {
                            old = cn2;
                            if (btn_r & 0x24000) {
                                game_SndPlaySystem(game, 1);

                                do {
                                    if (chara_num <= ++cn2) {
                                        cn2 = 0;
                                    }
                                } while (game_IsOtherCsrExist(game, pad, pl, cn2));
                                changed = 1;
                            } else if (btn_r & 0x11000) {
                                game_SndPlaySystem(game, 1);

                                do {
                                    if (--cn2 < 0) {
                                        cn2 = chara_num - 1;
                                    }
                                } while (game_IsOtherCsrExist(game, pad, pl, cn2));
                                changed = 1;
                            }
                            if (old != cn2) {
                                Layobj_SetMode(old + 14, 1, 0);
                                game->chara_slct_name_timer[old] = -1;
                                new_active = cn2;
                            }
                            game->plyr[pl].chara_no = cn2 | 0x40;
                            if (cn2 < 8) {
                                game->plyr[pl].save.face = cn2;
                            } else if (cn2 == 12) {
                                // nothing under this test in the release
                            } else {
                                game->plyr[pl].save.face = game->plyr_save_buf[game->plyr_save_idx[pl]].face;
                            }
                        }
                    }
                } else {
                    pl = pad_tbl[game->plyr_ptn][pad][pad_idx[pad] - 1];
                    if (pl >= 0) {
                        cn = game->plyr[pl].chara_no;
                        cn2 = cn & 0x3F;
                    }
                }
                if ((btn_e & 0x860) == 64 && !(btn_r & 0x35000)) {
                    if (cn & 0x80) {
                        game->plyr[pl].chara_no &= 0x3F;
                        game->plyr[pl].chara_no |= 0x40;
                        game_SndPlaySystem(game, 2);
                    } else if (cn & 0x40) {
                        if (pad_idx[pad] > 0 || pad == 0) {
                            Layobj_SetMode(cn2 + 14, 1, 0);
                            game->chara_slct_name_timer[cn2] = -1;
                            game_SndPlaySystem(game, 2);
                        }
                        if (pad_idx[pad] > 0) {
                            j = pad_tbl[game->plyr_ptn][pad][--pad_idx[pad]];
                            cn2 = game->plyr[j].chara_no & 0x3F;
                            game->plyr[j].chara_no = cn2 | 0x40;
                            new_active = cn2;
                        } else if (pad == 0) {
                            if (game->game_mode == 2) {
                                game->phase_after_exit = 9;
                            } else {
                                game->phase_after_exit = 5;
                            }
                        }
                    } else {
                        game->plyr[pl].chara_no |= 0x40;
                        new_active = cn2;
                        pad_idx[pad]--;
                        game_SndPlaySystem(game, 2);
                    }
                }
                if (new_active >= 0) {
                    Layobj_SetMode(new_active + 14, 4, 0);
                    game->chara_slct_name_timer[new_active] = 0;
                    if (new_active == 12) {
                        Layobj_SetMode(27, 4, 0);
                    } else if (old == 12) {
                        Layobj_SetMode(27, 1, 0);
                    }
                }
            }
        }
        if (changed) {
            game_MnuSetCharSlctLayobj(game);
        }
        game_SprHideChrSlctCsr(game, enable);
        if (game->phase_after_exit >= 0) {
            for (i = 0; i < 13; i++) {
                Layobj_SetMode(i + 14, 1, 0);
                game->chara_slct_name_timer[i] = -1;
            }
            Layobj_SetMode(27, 1, 0);
            Layobj_ChangeModeAll(1, 3, 0);
            game->stat = 100;
        }
        break;
    case 4:
        game_McInitDisp(game);
        Memcard_SetMode(5);
        MemCardSetAddress(&game->plyr[3].save);
        MemCardSetLength(5572);
        game->mc.focus = 0;
        game->mc.rno[0] = 0;
        game->stat++;
        break;
    case 5:
        ret = game_MemCardMain(game, 1);

        FlushCache(0);
        if (ret < 0) {
            game->plyr[load_pn].chara_no |= 0x40;
            game->stat = 3;
        } else if (ret > 0) {
            j = (game->plyr[load_pn].chara_no & ~0x40) - 8;
            game->plyr_save_buf[j] = game->plyr[3].save;
            game->save_seq_no_rec[j] = game->save_seq_no++;
            game_MnuSetCharSlctLayobj(game);
            game->chara_slct_name_timer[j + 8] = 0;
            game->stat = 3;
        }
        break;
    case 100:
        if (game->exit_timer++ < 30) {
            break;
        }
        game_McTermDisp(game);
        game->disp = 0;
        i = game->is_singles ? 6 : 7;
        game_TermLayobjMenu(game, i);
        game->next_phase = game->phase_after_exit;
    }
    for (i = 0; i < 13; i++) {
        if (game->chara_slct_name_timer[i] >= 0 && game->chara_slct_name_timer[i] < 127) {
            game->chara_slct_name_timer[i]++;
        }
    }
    MEM_ReturnType2();
}

/*
================
game_MnuNameEntry

A new player's name, up to 13 letters from an on-screen keyboard. Keys 0 to 25 are the letters, 26 '.', 27 '-', 28 takes back
the last one, and 29 is OK, three places wide

BUG: the '\0' is written to nlw->name, not to save->name. Who comes back from the next screen and enters a shorter name
keeps the end of the longer one
================
*/
void game_MnuNameEntry(Game *game)
{
    int i;
    int j;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int btn_r;
    int c;
    PLYR_SAVE *save;

    MEM_SetType2(25);

    save = &game->plyr[0].save;

    switch (game->stat) {
    case 0:
        game_StartReadMenuMrgFile(game, 8);
        for (i = 0; i < 9; i++) {
            if (save->name[i] == '\0') {
                break;
            }
        }
        game->menu_csr = i;
        game->menu_csr_ary[0] = game->menu_csr_ary[1] = 0;
        game->stat++;
        // fall through
    case 1:
        if (!game_GetMrgFileAdr(game, 8)) {
            break;
        }
        game_InitLayobjMenu(game, 8);
        game->disp = 1;
        game->stat++;
        // fall through
    case 2:
        if (game->enter_timer++ >= 20) {
            game->menu_slct_ok = 1;
            game->stat++;
        }
        break;
    case 3:
        c = game->menu_csr_ary[1] * 10 + game->menu_csr_ary[0];
        btn_r = IPT_menu_pad->btn_r;
        if (btn_r & 0x11000) {
            game->menu_csr_ary[1] = (game->menu_csr_ary[1] + 2) % 3;
        } else if (IPT_menu_pad->btn_r & 0x24000) {
            game->menu_csr_ary[1] = (game->menu_csr_ary[1] + 1) % 3;
        }
        if (btn_r & 0x48000) {
            game->menu_csr_ary[0] = (game->menu_csr_ary[0] + 9) % 10;
        } else if (btn_r & 0x82000) {
            game->menu_csr_ary[0] = (game->menu_csr_ary[0] + 1) % 10;
        } else if ((IPT_menu_pad->btn_e & 0x800) && game->menu_csr > 0) {
            if (c == 29) {
                IPT_menu_pad->btn_e = 32;
                btn_r = 32;
            } else {
                game->menu_csr_ary[0] = 9;
                game->menu_csr_ary[1] = 2;
                game_SndPlaySystem(game, 1);
            }
        }
        if (btn_r & 0xFF000) {
            game_SndPlaySystem(game, 1);
        } else if (IPT_menu_pad->btn_e & 0x20) {
            if (c == 29) {
                if (game->menu_csr > 0) {
                    game_SndPlaySystem(game, 0);
                    game->phase_after_exit = 13;
                    game->menu_slct_ok = 0;
                    game->stat++;
                }
            } else {
                if (c == 28) {
                    if (game->menu_csr > 0) {
                        if (save->name[game->menu_csr] == '\0') {
                            game->menu_csr--;
                        }
                        save->name[game->menu_csr] = '\0';
                    }
                    game_SndPlaySystem(game, 2);
                } else {
                    if (c == 26) {
                        c = 46;
                    } else if (c == 27) {
                        c = 45;
                    } else {
                        c += 65;
                    }
                    save->name[game->menu_csr] = c;
                    save->name[game->menu_csr + 1] = '\0';
                    game->menu_csr = MIN(9, game->menu_csr + 1);
                    game_SndPlaySystem(game, 0);
                }
            }
        } else if (IPT_menu_pad->btn_e & 0x40) {
            game_SndPlaySystem(game, 2);
            if (game->menu_csr > 0) {
                if (save->name[game->menu_csr] == '\0') {
                    game->menu_csr--;
                }
                save->name[game->menu_csr] = '\0';
            } else {
                game->phase_after_exit = 10;
                game->menu_slct_ok = 0;
                game->stat++;
            }
        }
        break;
    case 4:
        if (game->phase_after_exit >= 0) {
            Layobj_SetModeAll(1, 0);
            Layobj_SetModeAll(3, 0);
            game_StartReadNextMrgFile(game);
            game->stat = 100;
        }
        // fall through
    case 100:
        if (game->exit_timer++ >= 20) {
            game->disp = 0;
            game_TermLayobjMenu(game, 8);
            game->next_phase = game->phase_after_exit;
        }
        break;
    }
    MEM_ReturnType2();
}

/*
================
game_MnuPltpDMS
================
*/
void game_MnuPltpDMS(Game *game)
{
    int old;

    MEM_SetType2(26);

    switch (game->stat) {
    case 0:
        game_StartReadMenuMrgFile(game, 9);
        game->menu_csr = 0;
        game->stat++;
        // fall through
    case 1:
        if (!game_GetMrgFileAdr(game, 9)) {
            break;
        }
        game_InitQandA(game);
        game->disp = 1;
        game->stat++;
        // fall through
    case 2:
        if (game->enter_timer++ >= 20) {
            game->menu_slct_ok = 1;
            game->stat++;
        }
        break;
    case 3:
        old = game->menu_csr;
        if (IPT_menu_pad->btn_r & 0x11000) {
            game->menu_csr = 0;
        } else if (IPT_menu_pad->btn_r & 0x24000) {
            game->menu_csr = 1;
        } else if (IPT_menu_pad->btn_e & 0x820) {
            game_SndPlaySystem(game, 0);
            if (game->menu_csr == 0) {
                game->phase_after_exit = 14;
            } else {
                game->phase_after_exit = 15;
            }
            game->menu_slct_ok = 0;
            game->stat++;
        } else if (IPT_menu_pad->btn_e & 0x40) {
            game_SndPlaySystem(game, 2);
            game->phase_after_exit = 12;
            game->menu_slct_ok = 0;
            game->stat++;
        }
        if (old != game->menu_csr) {
            game_SndPlaySystem(game, 1);
        }
        break;
    case 4:
        if (game->exit_timer++ >= 20) {
            game->disp = 0;
            if (game->phase_after_exit != 14) {
                game_TermQandA(game);
            }
            game->next_phase = game->phase_after_exit;
        }
        break;
    }
    MEM_ReturnType2();
}

/*
================
game_MnuQandA

Empty: the phase QandA is not used
================
*/
void game_MnuQandA(Game *game)
{
    void *mrg;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int i;
    int j;
    int s1;
    int s2;
    int old;
    static int que_idx;
    static int que_ary[32];
    static int type_tbl[4] = { 3, 0, 2, 1 };

    MEM_SetType2(27);

    switch (game->stat) {
    case 0:
        que_idx = 0;
        for (i = 0; i < 5; i++) {
            game->menu_csr_ary[i] = 0;
        }

        for (i = 0; i < 32; i++) {
            que_ary[i] = i;
        }
        for (i = 0; i < 100; i++) {
            s1 = RANDOM() % 32;
            s2 = RANDOM() % 32;
            j = que_ary[s1];
            que_ary[s1] = que_ary[s2];
            que_ary[s2] = j;
        }
        game->menu_csr_ary[4] = que_ary[que_idx];
        game->menu_csr = 0;
        game_MnuAnsShuffle(game);
        game->stat++;
        // fall through
    case 1:
        game->disp = 1;
        game->stat++;
        // fall through
    case 2:
        game->enter_timer = 0;
        game->stat++;
        // fall through
    case 3:
        if (game->enter_timer++ >= 10) {
            game->menu_slct_ok = 1;
            game->stat++;
        }
        break;
    case 4:
        game->enter_timer = 0;
        game->disp = 1;
        game->stat++;
        // fall through
    case 5:
        if (game->enter_timer++ >= 20) {
            game->menu_slct_ok = 1;
            game->stat++;
        }
        break;
    case 6:
        old = game->menu_csr;
        if (IPT_menu_pad->btn_r & 0x11000) {
            game->menu_csr = MAX(0, game->menu_csr - 1);
        } else if (IPT_menu_pad->btn_r & 0x24000) {
            game->menu_csr = MIN(3, game->menu_csr + 1);
        } else if (IPT_menu_pad->btn_e & 0x820) {
            game_SndPlaySystem(game, 0);
            game->menu_csr_ary[game->ans_type_ary[game->menu_csr]]++;
            game->stat++;
        } else if (que_idx == 0 && (IPT_menu_pad->btn_e & 0x40)) {
            game_SndPlaySystem(game, 2);
            que_idx = -1;
            game->stat++;
        }
        if (old != game->menu_csr) {
            game_SndPlaySystem(game, 1);
        }
        break;
    case 7:
        game->exit_timer = 0;
        game->menu_slct_ok = 0;
        game->stat++;
        // fall through
    case 8:
        if (game->exit_timer++ >= 10) {
            if (que_idx < 0) {
                game->stat = 20;
            } else if (++que_idx >= 10) {
                game->exit_timer = 0;
                s1 = -1;
                for (i = 0; i < 4; i++) {
                    j = game->menu_csr_ary[i] * 100 + RANDOM() % 100;
                    if (j > s1) {
                        s1 = j;
                        s2 = i;
                    }
                }
                game->plyr[0].save.type = type_tbl[s2];
                game->stat++;
            } else {
                game->menu_csr_ary[4] = que_ary[que_idx];
                game_MnuAnsShuffle(game);
                game->disp = 0;
                game->stat = 4;
            }
        }
        break;
    case 9:
        if (game->exit_timer++ >= 20) {
            game->enter_timer = 0;
            game->stat++;
        }
        break;
    case 10:
        if (game->enter_timer < 20) {
            game->enter_timer++;
        } else if (IPT_menu_pad->btn_e & 0x820) {
            game_SndPlaySystem(game, 0);
            game->exit_timer = 0;
            game->stat++;
        }
        break;
    case 11:
        if (game->exit_timer++ >= 30) {
            game_TermQandA(game);
            game->disp = 0;
            game->next_phase = 16;
        }
        break;
    case 20:
        if (game->exit_timer++ >= 20) {
            game->disp = 0;
            game->next_phase = 13;
        }
        break;
    }
    MEM_ReturnType2();
}

/*
================
game_MnuPltpSlct

How a new player gets their style: line 0 goes to the test (phase 17), 1 to 4 choose save.type directly
================
*/
void game_MnuPltpSlct(Game *game)
{
    int old;
    int i;
    PLYR_SAVE *save;

    MEM_SetType2(28);
    save = &game->plyr[0].save;

    switch (game->stat) {
    case 0:
        game_StartReadMenuMrgFile(game, 3);
        game->menu_csr_ary[0] = save->type;
        game->stat++;
        // fall through
    case 1:
        if (!game_GetMrgFileAdr(game, 10)) {
            break;
        }
        game_InitLayobjMenu(game, 10);
        game->disp = 1;
        game->stat++;
        // fall through
    case 2:
        if (game->enter_timer++ >= 30) {
            Layobj_SetModeAll(1, 0);
            i = game->menu_csr_ary[0] + 8;
            Layobj_SetModeAll(i, 0);
            game->menu_slct_ok = 1;
            game->stat++;
        }
        break;
    case 3:
        old = game->menu_csr_ary[0];
        if (IPT_menu_pad->btn_e & 0x11000) {
            game->menu_csr_ary[0] = MAX(0, game->menu_csr_ary[0] - 1);
        } else if (IPT_menu_pad->btn_e & 0x24000) {
            game->menu_csr_ary[0] = MIN(3, game->menu_csr_ary[0] + 1);
        } else if (IPT_menu_pad->btn_e & 0x820) {
            save->type = game->menu_csr_ary[0];
            game_SndPlaySystem(game, 0);
            game->phase_after_exit = 16;
        } else if (IPT_menu_pad->btn_e & 0x40) {
            game_SndPlaySystem(game, 2);
            game->phase_after_exit = 13;
        }

        if (old != game->menu_csr_ary[0]) {
            Layobj_SetModeAll(1, 0);
            i = game->menu_csr_ary[0] + 8;
            Layobj_SetModeAll(i, 0);
            game_SndPlaySystem(game, 1);
        }
        if (game->phase_after_exit >= 0) {
            Layobj_SetModeAll(1, 0);
            Layobj_SetModeAll(3, 0);
            game_StartReadNextMrgFile(game);
            game->stat = 100;
        }
        break;
    case 100:
        if (game->exit_timer++ < 20) {
            break;
        }
        game->disp = 0;
        game_TermLayobjMenu(game, 10);
        game->next_phase = game->phase_after_exit;
        break;
    }

    MEM_ReturnType2();
}

/*
================
game_MnuStylSlct

The look of a new player. stat is the line as well:

3  face, menu_csr_ary[0]. There is no picture for 7
4  clothes, menu_csr_ary[1]: 0 to 19 for men, 20 to 39 for women
5  racket, menu_csr_ary[4]
6  height, menu_csr_ary[2]: 165 to 195 cm. A secret: 80 cm for who holds left for more than 600 frames
7  menu_csr_ary[3], 1 for a left-hander
8  OK
================
*/
void game_MnuStylSlct(Game *game)
{
    static char alpha_str[2] = "a";
    int old;
    int i;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int j;    // unused as well
    int c;    // unused as well
    int btn_e;
    int btn_r;
    static int wear_num;    // not used
    PLYR_SAVE *save;

    MEM_SetType2(29);
    save = &game->plyr[0].save;
    btn_e = IPT_menu_pad->btn_e;
    btn_r = IPT_menu_pad->btn_r;

    switch (game->stat) {
    case 0:
        game_StartReadMenuMrgFile(game, 10);
        game->menu_csr = 0;
        game->menu_csr_ary[0] = save->face;
        game->menu_csr_ary[1] = save->wear % 10;
        game->menu_csr_ary[2] = (int) (save->height * 100.0f + 0.5f);
        game->menu_csr_ary[3] = save->lefty;
        game->stat++;
        // fall through
    case 1:
        if (!game_GetMrgFileAdr(game, 11)) {
            break;
        }
        game_InitStylSlct(game);
        game_StylSlctUpdateFace(game);
        game_StylSlctUpdateWear(game);
        game_StylSlctUpdateHeight(game);
        game_StylSlctUpdateHand(game);
        game->disp = 1;
        game->stat++;
        // fall through
    case 2:
        if (game->enter_timer++ >= 20) {
            Layobj_SetModeAll(1, 0);
            Layobj_SetModeAll(8, 0);
            game->menu_slct_ok = 1;
            game->stat++;
        }
        break;
    case 3:
        old = game->menu_csr_ary[0];
        if (btn_r & 0x48000) {
            game->menu_csr_ary[0] = (game->menu_csr_ary[0] + 9) % 10;
        } else if (btn_r & 0x82000) {
            game->menu_csr_ary[0] = (game->menu_csr_ary[0] + 1) % 10;
        } else if (btn_r & 0x24000) {
            game_SndPlaySystem(game, 1);
            Layobj_SetModeAll(9, 0);
            wear_num = game->menu_csr_ary[0] == 7 || game->menu_csr_ary[0] == 8 ? 6 : 10;
            game->stat++;
        } else if (btn_e & 0x800) {
            game_SndPlaySystem(game, 1);
            Layobj_SetModeAll(12, 0);
            game->stat = 7;
        }

        if (old != game->menu_csr_ary[0]) {
            game_SndPlaySystem(game, 1);
            game_StylSlctUpdateFace(game);

            wear_num = game->menu_csr_ary[0] == 7 || game->menu_csr_ary[0] == 8 ? 6 : 10;
            if (game->menu_csr_ary[1] >= wear_num) {
                game->menu_csr_ary[1] = 0;
            }
            game_StylSlctUpdateWear(game);
        }
        break;
    case 4:
        old = game->menu_csr_ary[1];
        if (btn_r & 0xFF000) {
            game_SndPlaySystem(game, 1);
        }
        if (btn_r & 0x48000) {
            game->menu_csr_ary[1] = (wear_num + game->menu_csr_ary[1] - 1) % wear_num;
        } else if (btn_r & 0x82000) {
            game->menu_csr_ary[1] = (game->menu_csr_ary[1] + 1) % wear_num;
        } else if (btn_r & 0x11000) {
            Layobj_SetModeAll(8, 0);
            game->stat--;
        } else if (btn_r & 0x24000) {
            Layobj_SetModeAll(10, 0);
            game->stat++;
        } else if (btn_e & 0x800) {
            game_SndPlaySystem(game, 1);
            Layobj_SetModeAll(12, 0);
            game->stat = 7;
        }
        if (old != game->menu_csr_ary[1]) {
            game_StylSlctUpdateWear(game);
        }
        break;
    case 5:
        btn_r = btn_e;
        if (IPT_menu_pad->rpt_timer > 30 && !(IPT_menu_pad->rpt_timer & 3)) {
            btn_r |= IPT_menu_pad->btn;
        }
        btn_r = (btn_r & 0xCA000) | IPT_menu_pad->btn_r;
        old = game->menu_csr_ary[2];
        if (btn_r & 0x48000) {
            game->menu_csr_ary[2] = MAX(165, game->menu_csr_ary[2] - 1);
            if (IPT_menu_pad->rpt_timer > 600 && game->menu_csr_ary[2] == 165) {
                game->menu_csr_ary[2] = 80;
            }
        } else if (btn_r & 0x82000) {
            game->menu_csr_ary[2] = MAX(165, MIN(195, game->menu_csr_ary[2] + 1));
        } else if (btn_e & 0x800) {
            game_SndPlaySystem(game, 1);
            Layobj_SetModeAll(12, 0);
            game->stat = 7;
        }
        if (old != game->menu_csr_ary[2]) {
            game_SndPlaySystem(game, 1);
            game_StylSlctUpdateHeight(game);
        }
        if (btn_r & 0x11000) {
            game_SndPlaySystem(game, 1);
            Layobj_SetModeAll(9, 0);
            game->stat--;
        } else if (btn_r & 0x24000) {
            game_SndPlaySystem(game, 1);
            Layobj_SetModeAll(11, 0);
            game->stat++;
        }
        break;
    case 6:
        old = game->menu_csr_ary[3];
        if (btn_r & 0xFF000) {
            game_SndPlaySystem(game, 1);
        }
        if (btn_r & 0xCA000) {
            game->menu_csr_ary[3] ^= 1;
        } else if (btn_r & 0x11000) {
            Layobj_SetModeAll(10, 0);
            game->stat--;
        } else if (btn_r & 0x24000) {
            Layobj_SetModeAll(12, 0);
            game->stat++;
        } else if (btn_e & 0x800) {
            game_SndPlaySystem(game, 1);
            Layobj_SetModeAll(12, 0);
            game->stat = 7;
        }
        if (old != game->menu_csr_ary[3]) {
            game_StylSlctUpdateHand(game);
        }
        break;
    case 7:
        if (btn_e & 0x820) {
            game_SndPlaySystem(game, 0);
            save->face = game->menu_csr_ary[0];
            if (save->face == 7 || save->face == 8) {
                save->wear = game->menu_csr_ary[1] + 10;
            } else {
                save->wear = game->menu_csr_ary[1] + 20;
            }

            save->height = game->menu_csr_ary[2] / 100.0f;
            save->lefty = game->menu_csr_ary[3];
            game->phase_after_exit = 17;
        } else if (btn_e & 0x11000) {
            Layobj_SetModeAll(11, 0);
            game_SndPlaySystem(game, 1);
            game->stat--;
        }
        break;
    case 100:
        if (game->exit_timer++ < 20) {
            break;
        }
        game->disp = 0;
        game_TermStylSlct(game);
        game->next_phase = game->phase_after_exit;
        break;
    }

    if (game->stat >= 3 && game->next_phase < 0 && game->phase_after_exit < 0) {
        if (btn_e & 0x40) {
            game_SndPlaySystem(game, 2);
            game->phase_after_exit = 15;
        }
    }
    if (game->phase_after_exit >= 0 && game->stat < 100) {
        Layobj_SetModeAll(1, 0);
        Layobj_SetModeAll(3, 0);
        game_StartReadNextMrgFile(game);
        game->stat = 100;
    }
    MEM_ReturnType2();
}

/*
================
game_MnuNtnltySlct

A new player's nationality: 24 flags, 8 in a row
================
*/
void game_MnuNtnltySlct(Game *game)
{
    int i;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int n;
    int btn_e;
    int btn_r;

    MEM_SetType2(31);
    btn_e = IPT_menu_pad->btn_e;
    btn_r = IPT_menu_pad->btn_r;

    switch (game->stat) {
    case 0:
        game->menu_csr = game->plyr[0].save.nationality;
        game_StartReadMenuMrgFile(game, 11);
        game->stat++;
        // fall through
    case 1:
        if (!game_GetMrgFileAdr(game, 12)) {
            break;
        }
        game_InitLayobjMenu(game, 12);
        game->disp = 1;
        game->stat++;
        // fall through
    case 2:
        if (game->enter_timer++ >= 20) {
            Layobj_SetModeAll(1, 0);
            game->menu_slct_ok = 1;
            game->stat++;
        }
        break;
    case 3:
        if (btn_r & 0xFF000) {
            game_SndPlaySystem(game, 1);
            n = 24;
            if (btn_r & 0x11000) {
                game->menu_csr -= 8;
                if (game->menu_csr < 0) {
                    game->menu_csr += n;
                }
            } else if (btn_r & 0x24000) {
                game->menu_csr += 8;
                if (game->menu_csr >= n) {
                    game->menu_csr -= n;
                }
            } else if (btn_r & 0x48000) {
                if (game->menu_csr % 8 == 0) {
                    game->menu_csr += 7;
                } else {
                    game->menu_csr--;
                }
            } else if (btn_r & 0x82000) {
                if (game->menu_csr % 8 == 7) {
                    game->menu_csr -= 7;
                } else {
                    game->menu_csr++;
                }
            }
        } else if (btn_e & 0x860) {
            Layobj_SetModeAll(1, 0);
            Layobj_SetModeAll(3, 0);
            if (btn_e & 0x40) {
                game_SndPlaySystem(game, 2);
                game->phase_after_exit = 16;
            } else {
                game_SndPlaySystem(game, 0);
                game->plyr[0].save.nationality = game->menu_csr;
                game->phase_after_exit = 18;
            }
            game->stat = 100;
            game_StartReadNextMrgFile(game);
        }
        break;
    case 100:
        if (game->exit_timer++ < 25) {
            break;
        }
        game->disp = 0;
        game_TermLayobjMenu(game, 12);
        game->next_phase = game->phase_after_exit;
        break;
    }
    MEM_ReturnType2();
}

/*
================
game_MnuFormSlct

A new player's strokes, and the last step in making them. menu_csr is the line: 0 forehand and 1 backhand with 2 forms each,
2 serve with 8, 3 OK

stat 0  loads the pictures and the models
     3  the choice
     4  sets up the new player and the world tour, and saving
     5  saves. Goes on without, if the user doesn't want to
     100  leaves for phase_after_exit
================
*/
void game_MnuFormSlct(Game *game)
{
    int old;
    int old2;
    int i;
    int num;
    int csr;
    PLYR_SAVE *save;
    static char alpha_str[2] = "a";

    MEM_SetType2(31);

    save = &game->plyr[0].save;

    switch (game->stat) {
    case 0:
        game->menu_csr = 0;
        game->menu_csr_ary[0] = save->fore_type;
        game->menu_csr_ary[1] = save->back_type;
        game->menu_csr_ary[2] = save->service_form;
        game_InitFormPlayer(game);
        game_StartReadMenuMrgFile(game, 12);
        game->disp = 1;
        game->stat++;
        // fall through
    case 1:
        if (!game_GetMrgFileAdr(game, 13)) {
            break;
        }
        game_InitLayobjMenu(game, 13);
        for (i = 0; i < 3; i++) {
            alpha_str[0] = game->menu_csr_ary[i] + 97;
            Layobj_ChangeTex(i + 23, alpha_str);
        }
        game->disp = 1;
        game->stat++;
        // fall through
    case 2:
        if (game->enter_timer++ >= 20) {
            Layobj_SetModeAll(1, 0);
            i = game->menu_csr + 8;
            Layobj_SetModeAll(i, 0);
            game->menu_slct_ok = 1;
            game->stat++;
        }
        break;
    case 3:
        csr = game->menu_csr;
        old = csr;
        old2 = game->menu_csr_ary[csr];
        num = game->menu_csr == 2 ? 8 : 2;
        if (game->menu_csr == 3) {
            if (IPT_menu_pad->btn_e & 0x820) {
                game_SndPlaySystem(game, 0);
                save->fore_type = game->menu_csr_ary[0];
                save->back_type = game->menu_csr_ary[1];
                save->service_form = game->menu_csr_ary[2];
                game_SetNewCharaParam(game);
                game->phase_after_exit = 20;
            }
        } else {
            if (IPT_menu_pad->btn_r & 0x48000) {
                game_SndPlaySystem(game, 1);
                game->menu_csr_ary[csr] = (game->menu_csr_ary[csr] + num - 1) % num;
            } else if (IPT_menu_pad->btn_r & 0x82000) {
                game_SndPlaySystem(game, 1);
                game->menu_csr_ary[csr] = (game->menu_csr_ary[csr] + 1) % num;
            }
            if (IPT_menu_pad->btn_r & 0xCA000) {
                alpha_str[0] = game->menu_csr_ary[game->menu_csr] + 97;
                Layobj_ChangeTex(game->menu_csr + 23, alpha_str);
            }
        }
        if (IPT_menu_pad->btn_e & 0x40) {
            game_SndPlaySystem(game, 2);
            game->phase_after_exit = 17;
        } else if (IPT_menu_pad->btn_r & 0x11000) {
            game->menu_csr = MAX(0, game->menu_csr - 1);
        } else if (IPT_menu_pad->btn_r & 0x24000) {
            game->menu_csr = MIN(3, game->menu_csr + 1);
        } else if ((IPT_menu_pad->btn_e & 0x800) && game->menu_csr < 3) {
            game_SndPlaySystem(game, 1);
            game->menu_csr = 3;
        }
        if (old != game->menu_csr) {
            Layobj_SetModeAll(1, 0);
            i = game->menu_csr + 8;
            Layobj_SetModeAll(i, 0);
            game_ChangeFormAnim(game);
            game_SndPlaySystem(game, 1);
        } else if (old2 != game->menu_csr_ary[game->menu_csr]) {
            game_ChangeFormAnim(game);
        }
        if (game->phase_after_exit >= 0) {
            Layobj_SetModeAll(1, 0);
            Layobj_SetModeAll(3, 0);
            game_TermFormPlayer(game);
            game->stat = 100;
        } else {
            for (i = 0; i < 2; i++) {
                RhSkinAnimAddTime(game->panm[i].skin[0], 1000.0f / 60.0f);
            }
        }
        break;
    case 100:
        if (game->exit_timer++ < 30) {
            break;
        }
        game_TermLayobjMenu(game, 13);
        game->disp = 0;
        game->next_phase = game->phase_after_exit;
        break;
    }

    MEM_ReturnType2();
}
