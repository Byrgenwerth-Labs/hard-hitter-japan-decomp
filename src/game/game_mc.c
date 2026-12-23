// game_mc.c -- the game's side of the memory card: the steps of saving and loading, and what they show
//
// game->mc.focus is the step, 0 to 51. The names (FOCUS_INIT and so on, in library.h) are the original's: game_MCprintSeq has them as
// text. Each step has its own picture, msg00 to msg51. The work with the card itself is in memcard/mcmain.c: MemCardSystemSeq does one piece of it and
// returns how it went (the numbers are at MemCardSystemTerm). What is saved is save_buf, a player with their world tour, or
// save_bufs, the options and the rankings of the mini games ("system data"): Memcard_GetMode tells which, and whether to
// save or to load.
//
// An older display of the files has left its traces: functions without content and places that nothing draws at.

#include "common.h"

static int aft_save_sw = 0;
static int opModeSw3 = 0;    // not used
// one for each panel in the list of files
SprInfo *spr_parts[11];
SprInfo *spr_name[11][14];    // only cleared
SprInfo *spr_date[11][12];
SprInfo *spr_face[11];
SprInfo *spr_point[11][5];
SprInfo spr[20];    // not used
MagVec spr_parts_p[11];
MagVec spr_name_p[11][14];    // not used
MagVec spr_date_p[11][12];
MagVec spr_face_p[11];    // not used
MagVec spr_point_p[11][5];
MagVec spr_p[11];    // not used
SprInfo spr_number[10];
SprInfo spr_alphabet[28];
int opModeSw5;    // only set
int lw_entry;    // how many panels there are
// What SetPanelField has been told. The first one is the system data; it isn't shown when a player is saved or loaded
static DateStruct GlobalDate[11];

/*
================
game_MemCardInitHeader

Fills in icon.sys, which tells the console's browser the title, the icon and how to light it
================
*/
void game_MemCardInitHeader(sceMcIconSys *icon)
{
    static sceVu0IVECTOR bgcolor[4] = {
        { 128 },
        { 0, 128 },
        { 0, 0, 128 },
        { 128, 128, 128 }
    };
    static sceVu0FVECTOR lightdir[3] = {
        { 0.5f, 0.5f, 0.5f },
        { 0.0f, -0.4f, -0.1f },
        { -0.5f, -0.5f, 0.5f }
    };
    static sceVu0FVECTOR lightcol[3] = {
        { 0.48f, 0.48f, 0.03f },
        { 0.5f, 0.33f, 0.2f },
        { 0.14f, 0.14f, 0.38f }
    };
    static sceVu0FVECTOR ambient = { 0.5f, 0.5f, 0.5f };

    strcpy((char *) icon->Head, "PS2D");
    icon->Reserv1 = 0;
    icon->OffsLF = 20;
    icon->Reserv2 = 0;
    icon->TransRate = 96;

    memcpy(icon->BgColor, bgcolor, sizeof(icon->BgColor));
    memcpy(icon->LightDir, lightdir, sizeof(icon->LightDir));
    memcpy(icon->LightColor, lightcol, sizeof(icon->LightColor));
    memcpy(icon->Ambient, ambient, sizeof(icon->Ambient));

    strcpy((char *) &icon->TitleName, "ＨａｒｄＨｉｔｔｅｒ魔法株式会社");

    strcpy((char *) icon->FnameView, "icon1.ico");
    strcpy((char *) icon->FnameCopy, "icon1.ico");
    strcpy((char *) icon->FnameDel, "icon1.ico");

    memset(icon->Reserve3, 0, sizeof(icon->Reserve3));
}

/*
================
game_MemCardInitWork
================
*/
void game_MemCardInitWork(Game *game)
{
    memset(&game->mc, 0, sizeof(game->mc));
}

/*
================
game_MemCardSetMode
================
*/
int game_MemCardSetMode(Game *game, int mode)
{
    game->mc.mode = mode;
    return game->mc.mode;
}

/*
================
game_MemCardBootCheck

Runs the check of the card at the start of the game. Returns 0 until it is done
================
*/
int game_MemCardBootCheck(Game *game)
{
    game_MemCardSetMode(game, 0);
    return game_MemCardMain(game, 4);
}

/*
================
MemCardSystemSeq
================
*/
int MemCardSystemSeq(int seq)
{
    return MemCardSystemTerm(seq);
}

/*
================
game_CsrDelete

Does nothing, like game_KillDateFiles, game_CsrSlct, game_SelectPanel and game_WakuSelect
================
*/
void game_CsrDelete(void)
{
}

/*
================
game_MakeDataFiles

Gets the panels ready for game_McDispFile: which kind each one is, the name, the face and the date
================
*/
void game_MakeDataFiles(Game *game)
{
    int m;
    RwInt32 ii;
    RwInt32 jj;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    RwInt32 i;
    RwInt32 j;
    RwInt32 k;
    RwInt32 s;    // unused as well
    RwReal y0;
    RwReal y1;
    RwReal y2;
    DateStruct *gd;
    static char str[4] = "c_a";
    SuujiStruct *Sp;    // unused as well

    m = Memcard_GetMode();
    game->mc.entry = lw_entry;
    game_KillDateFiles(game);
    for (i = 0; i < 10; i++) {
        spr_number[i] = *Spr_GetSprInfoByName("suji0");
        spr_number[i].u = i * 10.0f;
        spr_number[i].w = 10.0f;
        SET_COLOR(&spr_number[i].col, 0, 0, 0, 255);
    }
    k = 0;
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 12; j++) {
            spr_alphabet[k] = *Spr_GetSprInfoByName("moji0");
            spr_alphabet[k].u = j * 10.0f;
            spr_alphabet[k].v = i * 17.0f;
            spr_alphabet[k].w = 10.0f;
            spr_alphabet[k].h = 15.0f;
            if (++k >= 28) {
                break;
            }
        }
    }
    for (ii = 0; ii < game->mc.entry; ii++) {
        gd = &GlobalDate[ii];
        if (m == MC_MODE_SAVE || m == MC_MODE_LOAD) {
            gd++;
        }
        y0 = y1 = y2 = ii * 76;
        y0 += 100.0f;
        y1 += 110.0f;
        y2 += 140.0f;

        switch (gd->stat) {
        case 0:
            spr_parts[ii] = Spr_GetSprInfoByName("parts");
            spr_parts_p[ii].x = 70.0f;
            spr_parts_p[ii].y = y0;

            for (j = 0; j < 15; j++) {

                if (gd->name[j] == '\0') {
                    break;
                }
                i = tolower(gd->name[j]);
                if (i == 46) {
                    i = 26;
                } else if (i == 45) {
                    i = 27;
                } else {
                    i -= 97;
                }
                spr_name[ii][j] = &spr_alphabet[i];
                spr_name_p[ii][j].x = j * 10 + 200;
                spr_name_p[ii][j].y = y1;
            }
            for (; j < 15; j++) {    // BUG: the arrays have 14 places
                spr_name[ii][j] = NULL;
            }

            sprintf(str, "face_%d", gd->face);
            spr_face[ii] = Spr_GetSprInfoByName(str);
            spr_face_p[ii].x = 110.0f;
            spr_face_p[ii].y = y1;

            k = 0;

            j = MIN(99, MAX(0, gd->YY - 2000));
            spr_date[ii][k] = &spr_number[j / 10];
            spr_date_p[ii][k].x = 381.0f;
            k++;
            spr_date[ii][k] = &spr_number[j % 10];
            spr_date_p[ii][k].x = spr_date_p[ii][k - 1].x + 10.0f;
            k++;

            j = MIN(12, MAX(1, gd->MM));
            spr_date[ii][k] = &spr_number[j / 10];
            spr_date_p[ii][k].x = 410.0f;
            k++;
            spr_date[ii][k] = &spr_number[j % 10];
            spr_date_p[ii][k].x = spr_date_p[ii][k - 1].x + 10.0f;
            k++;

            j = MIN(31, MAX(1, gd->DD));
            spr_date[ii][k] = &spr_number[j / 10];
            spr_date_p[ii][k].x = 440.0f;
            k++;
            spr_date[ii][k] = &spr_number[j % 10];
            spr_date_p[ii][k].x = spr_date_p[ii][k - 1].x + 10.0f;
            k++;

            j = MIN(23, MAX(0, gd->HH));
            spr_date[ii][k] = &spr_number[j / 10];
            spr_date_p[ii][k].x = 475.0f;
            k++;
            spr_date[ii][k] = &spr_number[j % 10];
            spr_date_p[ii][k].x = spr_date_p[ii][k - 1].x + 10.0f;
            k++;

            j = MIN(59, MAX(0, gd->FF));
            spr_date[ii][k] = &spr_number[j / 10];
            spr_date_p[ii][k].x = 504.0f;
            k++;
            spr_date[ii][k] = &spr_number[j % 10];
            spr_date_p[ii][k].x = spr_date_p[ii][k - 1].x + 10.0f;
            k++;

            for (j = 0; j < 10; j++) {
                spr_date_p[ii][j].y = y2;
            }

            for (k = 0; k < 5; k++) {
                spr_point[ii][k] = NULL;
                spr_point_p[ii][k].x = k * 10 + 500;
                spr_point_p[ii][k].y = y1;
            }
            s = MIN(99999, MAX(0, gd->point));
            for (k = 4; k >= 0; k--) {
                spr_point[ii][k] = &spr_number[s % 10];
                s /= 10;
                if (s == 0) {
                    break;
                }
            }

            opModeSw5 = ii + 1;
            break;
        case 1:
            spr_parts[ii] = Spr_GetSprInfoByName("newdata");
            spr_parts_p[ii].x = 70.0f;
            spr_parts_p[ii].y = y0;
            break;
        case 2:
            spr_parts[ii] = Spr_GetSprInfoByName("broken");
            spr_parts_p[ii].x = 70.0f;
            spr_parts_p[ii].y = y0;
            break;
        }
    }
}

/*
================
game_KillDateFiles
================
*/
void game_KillDateFiles(Game *game)
{
}

/*
================
game_MessAllDelete
================
*/
void game_MessAllDelete(Game *game)
{
    game_CsrDelete();
    game_KillDateFiles(game);
}

/*
================
game_MemCardCheckInSlot

Goes to the step for a missing card if there is none
================
*/
void game_MemCardCheckInSlot(Game *game)
{
    int m;

    switch (MemCardSystemSeq(3)) {
    case 3:
        m = Memcard_GetMode();
        if (m == MC_MODE_SYSSAVE_BOOT || m == MC_MODE_SYSLOAD_BOOT) {
            game->mc.focus = FOCUS_ERR_NOCARD_BOOT;
        } else {
            game->mc.focus = FOCUS_ERR_NOCARD;
        }
        game_MessAllDelete(game);
        break;
    }
}

/*
================
game_CsrSe

Plays the sound for the button that was pressed, if it is in UseKey
================
*/
void game_CsrSe(Game *game, int UseKey)
{
    if (IPT_menu_pad->btn_e & UseKey & 0x820) {
        game_SndPlaySystem(game, 0);
    } else if (IPT_menu_pad->btn_e & UseKey & 0x40) {
        game_SndPlaySystem(game, 2);
    } else if (IPT_menu_pad->btn_e & UseKey & 0xCA000) {
        game_SndPlaySystem(game, 1);
    } else if (IPT_menu_pad->btn_e & UseKey & 0x35000) {
        game_SndPlaySystem(game, 1);
    }
}

/*
================
game_CsrSlct
================
*/
void game_CsrSlct(RwInt32 sel)
{
}

/*
================
game_SelectPanel
================
*/
void game_SelectPanel(Game *game)
{
}

/*
================
game_WakuSelect
================
*/
void game_WakuSelect(Game *game, RwInt32 no, RwInt32 se, RwInt32 nn)
{
}

/*
================
game_ProgramMsg
================
*/
RwInt32 game_ProgramMsg(Game *game, RwInt32 no)
{
    RwInt32 ret = 1;

    return ret;
}

/*
================
game_McInitDisp

Loads the pictures and the layout
================
*/
void game_McInitDisp(Game *game)
{
    RwTexture *tex;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    char *mrg;
    char *tbl;
    char str[64];
    int i;
    int j;

    if (game->mc_init) {
        return;
    }
    game->mc.spr = MEM_AllocWithType(14, 256);
    game->mc.tex = MEM_AllocWithType(14, 256);
    Cdrom_ReadMrgFile("cdrom0:/saveload.mrg", 0x100000);
    mrg = Cdrom_GetMrgFileTopAdr();
    game->mc.spr_num = *(int *) (mrg + 8);
    if (game->mc.spr_num >= 65) {
        DBG_FatalErr("mc spr num over(%d)\n", (void *) game->mc.spr_num, (void *) 0x40, NULL);
    }
    tbl = mrg + 16;
    for (i = 0; i < game->mc.spr_num; i++) {
        game->mc.tex[i] = UTL_LoadTim2Tex("cdrom0:/", tbl, 0, 0.0f, 1);
        strcpy(str, tbl);

        for (j = 0;; j++) {
            if (str[j] == '\0') {
                break;
            }
            if (str[j] == '.') {
                str[j] = '\0';
                break;
            }

            str[j] = tolower(str[j]);
        }
        game->mc.spr[i] = Spr_SetSprite(game->mc.tex[i]->raster, str);
        tbl += 32;
    }
    Cdrom_ReleaseMrgFile();
    game->mc_init = 1;
}

/*
================
game_McTermDisp

Releases what game_McInitDisp has loaded
================
*/
void game_McTermDisp(Game *game)
{
    int i;

    if (!game->mc_init) {
        return;
    }
    for (i = 0; i < game->mc.spr_num; i++) {
        RwTextureDestroy(game->mc.tex[i]);
        Spr_Delete(game->mc.spr[i]);
    }
    MEM_Free(game->mc.tex);
    MEM_Free(game->mc.spr);
    game->mc.tex = NULL;
    game->mc.spr = NULL;
    game->mc_init = 0;
}

/*
================
game_McDispFile

The list of the files, four at a time. A player's panel has the name, the face, the date and how far the world tour is
================
*/
void game_McDispFile(Game *game)
{
    int i;
    int ii;
    int j;
    int alpha;
    int ofy;
    int m;
    DateStruct *gd;

    m = Memcard_GetMode();
    game->mc.entry = lw_entry;
    if (game->mc.file >= game->mc.disp_top + 4) {
        game->mc.disp_top = game->mc.file - 3;
    } else if (game->mc.file < game->mc.disp_top) {
        game->mc.disp_top = game->mc.file;
    }

    ofy = (int) (spr_parts_p[0].y - spr_parts_p[game->mc.disp_top].y);
    for (i = 0; i < 4; i++) {
        ii = game->mc.disp_top + i;
        if (ii >= game->mc.entry) {
            break;
        }
        if (ii == game->mc.file) {
            alpha = game_CalcBlink(game);
        } else {
            alpha = 255;
        }

        SET_COLOR(&spr_parts[ii]->col, alpha, 255, 255, 255);
        Spr_NormSpr(spr_parts[ii], spr_parts_p[ii].x, spr_parts_p[ii].y + ofy, 0.0f, 255);
        gd = &GlobalDate[ii];
        if (m == MC_MODE_SAVE || m == MC_MODE_LOAD) {
            gd++;
        }

        m = Memcard_GetMode();
        if (m == 4 || m == 5) {
            Spr_NormSpr(&spr_number[ii], spr_parts_p[ii].x + 16.0f, spr_parts_p[ii].y + ofy + 16.0f, 0.0f, 255);
        }

        if (gd->stat) {
            continue;
        }

        for (j = 0; j < 10; j++) {
            if (!spr_date[ii][j]) {
                break;
            }
            Spr_NormSpr(spr_date[ii][j], spr_date_p[ii][j].x, spr_date_p[ii][j].y + ofy, 0.0f, 255);
        }
        if (m != MC_MODE_SAVE && m != MC_MODE_LOAD) {
            continue;
        }

        for (j = 0; j < 15; j++) {
            if (!spr_name[ii][j]) {
                break;
            }
            if (!spr_name[ii][j]->raster) {
                break;
            }
            Spr_NormSpr(spr_name[ii][j], spr_name_p[ii][j].x, spr_name_p[ii][j].y + ofy, 0.0f, 255);
        }

        if (spr_face[ii]->raster) {
            Spr_ScaleSpr(spr_face[ii], spr_face_p[ii].x, spr_face_p[ii].y + ofy, 0.0f, 0.0f, 0.0f, 0.45f, 0.45f, 0,
                    255);
        }

        for (j = 0; j < 5; j++) {
            if (spr_point[ii][j]) {
                Spr_NormSpr(spr_point[ii][j], spr_point_p[ii][j].x, spr_point_p[ii][j].y + ofy, 0.0f, 255);
            }
        }
    }
}

/*
================
game_McDisp

Shows the current step: its picture, with "yes" and "no" where there is a choice, and the files
================
*/
void game_McDisp(Game *game)
{
    int i;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int j;
    int x;    // unused as well
    int y;    // unused as well
    int m;
    int disp;
    static int hide_item[14] = { 40, 43, 10, 3, 4, 5, 6, 7, 8, 9, 1, 0, 39, -1 };

    Spr_SetDefaultRenderState();
    Spr_DrawBoxFill(0.0f, 0.0f, 0.0f, 640.0f, 448.0f, 0, 0, 0, 200);

    m = Memcard_GetMode();
    disp = 1;

    for (j = 0;; j++) {
        if (hide_item[j] < 0) {
            break;
        }
        if (game->mc.focus == hide_item[j]) {
            disp = 0;
            break;
        }
    }

    if (game->mc.focus == FOCUS_SELECT_FILE && (m == MC_MODE_SYSSAVE_BOOT || m == MC_MODE_SYSSAVE
            || m == MC_MODE_SYSLOAD_BOOT || m == MC_MODE_SYSLOAD)) {
        disp = 0;
    }
    if (game->mc.focus == FOCUS_CONFIRM_LOAD && (m == MC_MODE_SYSLOAD_BOOT || m == MC_MODE_SYSLOAD)) {
        disp = 0;
    }

    switch (game->mc.focus) {
    case 2:
    case 15:
    case 16:
    case 17:
    case 18:
    case 28:
    case 29:
    case 30:
    case 32:
    case 33:
    case 37:
    case 38:
    case 50:
        if (disp) {
            if (m == 4 || m == 0 || m == 1) {
                Spr_NormSpr(Spr_GetSprInfoByName("mc_save"), 70.0f, 16.0f, 0.0f, 255);
            } else {
                Spr_NormSpr(Spr_GetSprInfoByName("mc_load"), 70.0f, 16.0f, 0.0f, 255);
            }
            game_McDispFile(game);
        }
        break;
    }
    i = game->mc.focus + 5;
    if (game->mc.focus == 2) {
        x = 100;
        y = 390;
    } else {
        x = 100;
        y = 160;
    }
    if (disp) {
        Spr_NormSpr(game->mc.spr[i], x, y, 0.0f, 255);
    }

    switch (game->mc.focus) {
    case 11:
    case 12:
    case 13:
    case 14:
    case 15:
    case 16:
    case 17:
    case 18:
    case 42:
    case 45:
    case 47:
    case 48:
    case 51:
        if (game->mc.sel >= 0 && disp && (m != 2 || game->mc.focus != 18)) {
            Spr_NormSpr(Spr_GetSprInfoByName("cursor"), game->mc.sel * 200 + 150, y + 110, 0.0f, game_CalcBlink(game));
        }
        break;
    }
}

/*
================
game_MCprintSeq

A new step begins: prints its name and puts the cursor where it starts. -1 means that there is nothing to choose
================
*/
void game_MCprintSeq(Game *game, int n)
{
    static unsigned char seqname[52][256] = {
        "FOCUS_INIT メモリーカード処理初期化",
        "FOCUS_SELECT_SLOT スロット選択：左右で選択 ○で決定",
        "FOCUS_SELECT_FILE ファイル選択：上下で選択 ○で決定",
        "FOCUS_CHECK_INCARD カードさしこみチェック中",
        "FOCUS_CHECK_SLOT スロットチェック中です",
        "FOCUS_CHECK_DIR ディレクトリ情報取得中",
        "FOCUS_CHECK_ICON アイコン定義データ取得中",
        "FOCUS_CHECK_FILE ファイルチェック中",
        "FOCUS_CHECK_FILE_EXIST ファイル存在チェック中",
        "FOCUS_CHECK_END_SAVE セーブ終了時のチェック中",
        "FOCUS_CHECK_CARDCHANGE スロット1&2 カード差しかえられたか？",
        "FOCUS_CONFIRM_EXIT_SAVE セーブ時の終了選択：左右で選択 ○で決定",
        "FOCUS_CONFIRM_EXIT_LOAD ロード時の終了選択：左右で選択 ○で決定",
        "FOCUS_CONFIRM_FORMAT 初期化選択：左右で選択 ○で決定",
        "FOCUS_CONFIRM_NEW_SYSFILE 新規システムデータ作成選択：左右で選択 ○で決定",
        "FOCUS_CONFIRM_NEWFILE 新規プレイヤーデータ作成選択：左右で選択 ○で決定",
        "FOCUS_CONFIRM_OVERWRITE_SYSFILE システムデータオーバライト選択：左右で選択 ○で決定",
        "FOCUS_CONFIRM_OVERWRITE プレイヤーデータオーバライト選択：左右で選択 ○で決定",
        "FOCUS_CONFIRM_LOAD ロード選択：左右で選択 ○で決定",
        "FOCUS_ERR_NOCARD カードが抜かれたor検出できなかった",
        "FOCUS_ERR_NOFORMAT フォーマットされていません",
        "FOCUS_ERR_NOSPACE_FILE キャラクターファイルの空き容量がありません",
        "FOCUS_ERR_NOSPACE 空き容量がありません",
        "FOCUS_ERR_NOFILE ファイルがありません",
        "FOCUS_ERR_BADCARD PS2形式ではないメモリーカードです",
        "FOCUS_ERR_FORMAT 初期化に失敗しました",
        "FOCUS_ERR_SYNC 同期に失敗しました",
        "FOCUS_ERR_MAKENEWDATA 新規データ作成に失敗しました",
        "FOCUS_ERR_SAVE セーブに失敗しました",
        "FOCUS_ERR_LOAD ロードに失敗しました",
        "FOCUS_ERR_CANNOT_SYSLOAD 破損データをロードしようとしました",
        "FOCUS_IN_FORMAT 初期化中です",
        "FOCUS_IN_SAVE セーブ中です",
        "FOCUS_IN_LOAD ロード中です",
        "FOCUS_IN_MAKENEWDATA 新規データ作成中です",
        "FOCUS_END_FORMAT 初期化終了しました",
        "FOCUS_END_MAKENEWDATA 新規データ作成が終了しました",
        "FOCUS_END_SAVE セーブが終了しました",
        "FOCUS_END_LOAD ロードが終了しました",
        "FOCUS_FINISH メモリーカード処理を終了します",
        "FOCUS_CHECK_NOCARD_BOOT カード抜き起動チェック",
        "FOCUS_ERR_NOCARD_BOOT カードがありません",
        "FOCUS_CONFIRM_NOCARD_BOOT カード無しで起動するか：左右で選択 ○で決定",
        "FOCUS_CHECK_NOSPACE_BOOT カード容量不足起動チェック",
        "FOCUS_ERR_NOSPACE_BOOT 空き容量がありません",
        "FOCUS_CONFIRM_NOSPACE_BOOT 容量なしで起動するか：左右で選択 ○で決定",
        "FOCUS_CHECKING_CARDCHANGE カード交換チェック中",
        "FOCUS_CONFIRM_NOCARD カード無しで続けるか：左右で選択 ○で決定",
        "FOCUS_CONFIRM_NOSPACE 容量なしで続ける：左右で選択 ○で決定",
        "FOCUS_ERR_NOSYSFILE システムファイルがありません",
        "FOCUS_ERR_CANNOT_LOAD 破損キャラクターデータをロードしようとしました",
        "FOCUS_CONFIRM_INVALID_CARD_BOOT 未初期化や容量不足など、無効なカードを差したまま起動するか"
    };

    printf("PROGRAM %02d %s\n", n, seqname[n]);

    switch (n) {
    case FOCUS_SELECT_FILE:
        // nothing under these tests in the release
        break;
    case FOCUS_SELECT_SLOT:
        break;
    }

    switch (n) {
    case 1:
    case 2:
    case 11:
    case 12:
    case 14:
    case 15:
    case 16:
    case 18:
    case 42:
    case 45:
    case 47:
    case 48:
    case 51:
        game->mc.sel = 0;
        break;
    case FOCUS_CONFIRM_FORMAT:
    case FOCUS_CONFIRM_OVERWRITE:
        game->mc.sel = 1;
        break;
    default:
        game->mc.sel = -1;
    }
}

/*
================
SetPanelField

Fills in panel n. c is a SAVE_BUF and dir its file; type is 0 for a file, 1 for the panel of a new file, 2 for a broken one
================
*/
void SetPanelField(int n, void *c, sceMcTblGetDir *dir, int type)
{
    int m;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    RwInt32 ii;    // unused as well
    DateStruct *gd = &GlobalDate[n];
    PLYR_SAVE *save;

    if (n > 10) {
        return;
    }
    GlobalDate[n].stat = type;

    if (type == 0) {
        gd->YY = dir->_Modify.Year;
        gd->MM = dir->_Modify.Month;
        gd->DD = dir->_Modify.Day;
        gd->HH = dir->_Modify.Hour;
        gd->FF = dir->_Modify.Min;
        gd->SS = dir->_Modify.Sec;

        save = c;

        gd->face = save->face;
        gd->point = save->skill.point;
        strcpy(gd->name, save->name);
    }
}

/*
================
game_MemCardMain

Runs the steps, one call per frame. mode is 0 to save, 1 to load, 4 for the check at the start.
Returns 0 until it is over, then 1, or -1 if the check finds a card that can be used, or if the player gives up loading
================
*/
int game_MemCardMain(Game *game, int mode)
{
    int ret;
    int reply;
    int m;
    static int timer;

    game->mc.entry = lw_entry;
    reply = 0;
    switch (game->mc.rno[0]) {
    case 0:
        game->mc.mode = mode;
        game->mc.focus = FOCUS_INIT;
        game->mc.focusold = -1;
        game->mc.sel = 0;
        game->mc.file = 0;
        game->mc.cont_save = 0;
        aft_save_sw = 0;
        game->mc.rno[0]++;
        // fall through
    case 1:
        if (game->mc.focus != game->mc.focusold) {
            if (game_ProgramMsg(game, game->mc.focus)) {
                game->mc.focusold = game->mc.focus;
                game_MCprintSeq(game, game->mc.focus);
            }
            break;
        }

        switch (game->mc.focus) {
        case FOCUS_INIT:
            if (mode == 4) {
                game->mc.retry = 0;
                game->mc.focus = FOCUS_CHECK_NOCARD_BOOT;
            } else {
                game->mc.focus = FOCUS_SELECT_SLOT;
            }
            game->mc.rno[1] = 0;
            break;
        case FOCUS_SELECT_SLOT:
            game->mc.slot = game->mc.sel;
            MemCardSetSlot(game->mc.slot);
            game->mc.focus = FOCUS_CHECK_SLOT;
            break;

            game_CsrSe(game, 829536);
            game_CsrSlct(game->mc.sel);
            game->mc.slot = -1;
            if (IPT_menu_pad->btn_e & 0x820) {
                game_CsrDelete();
                game->mc.slot = game->mc.sel;
                MemCardSetSlot(game->mc.slot);
                game->mc.focus = FOCUS_CHECK_SLOT;
                break;
            }
            if (IPT_menu_pad->btn_e & 0x40) {
                game_CsrDelete();
                if (Memcard_GetMode() == MC_MODE_SAVE || Memcard_GetMode() == MC_MODE_SYSSAVE_BOOT || Memcard_GetMode() == MC_MODE_SYSSAVE) {
                    game->mc.focus = FOCUS_CONFIRM_EXIT_SAVE;
                } else {
                    game->mc.focus = FOCUS_CONFIRM_EXIT_LOAD;
                }
                break;
            }
            if (IPT_menu_pad->btn_e & 0xCA000) {
                if (IPT_menu_pad->btn_e & 0x48000) {
                    if (game->mc.sel > 0) {
                        game->mc.sel--;
                    }
                }
                if (IPT_menu_pad->btn_e & 0x82000) {
                    if (game->mc.sel <= 0) {
                        game->mc.sel++;
                    }
                }
                printf("スロット %d\n", game->mc.sel);
                break;
            }
            break;
        case FOCUS_CHECK_SLOT:
            ret = MemCardSystemSeq(4);
            m = Memcard_GetMode();
            switch (ret) {
            case 3:
                if (m == MC_MODE_SYSSAVE_BOOT || m == MC_MODE_SYSLOAD_BOOT) {
                    game->mc.focus = FOCUS_ERR_NOCARD_BOOT;
                } else {
                    game->mc.focus = FOCUS_ERR_NOCARD;
                }
                break;
            case 4:
                game->mc.focus = FOCUS_ERR_NOFORMAT;
                break;
            case 2:
                game->mc.focus = FOCUS_ERR_BADCARD;
                break;
            case 0:
                game->mc.focus = FOCUS_CHECK_DIR;
                break;
            default:
                game->mc.focus = FOCUS_ERR_SYNC;
                break;
            }
            break;
        case FOCUS_CHECK_DIR:
            ret = MemCardSystemSeq(5);
            m = Memcard_GetMode();
            switch (ret) {
            case 5:
                if (m == MC_MODE_SAVE) {
                    Memcard_SetMode(MC_MODE_SYSSAVE);
                    m = Memcard_GetMode();
                    game->mc.cont_save = 1;
                }
                if (m == MC_MODE_SYSSAVE_BOOT || m == MC_MODE_SYSSAVE) {
                    ret = MemCardSystemSeq(43);
                    if (ret == 0) {
                        game->mc.focus = FOCUS_CONFIRM_NEW_SYSFILE;
                    } else if (ret == 3) {
                        if (m == MC_MODE_SYSSAVE_BOOT) {
                            game->mc.focus = FOCUS_ERR_NOCARD_BOOT;
                        } else {
                            game->mc.focus = FOCUS_ERR_NOCARD;
                        }
                    } else {
                        game->mc.focus = FOCUS_ERR_NOSPACE;
                    }
                } else if (m == MC_MODE_LOAD) {
                    game->mc.focus = FOCUS_ERR_NOFILE;
                } else {
                    game->mc.focus = FOCUS_ERR_NOSYSFILE;
                }
                break;
            case 7:
                game->mc.focus = FOCUS_CHECK_ICON;
                break;
            case 3:
                if (m == MC_MODE_SYSSAVE_BOOT || m == MC_MODE_SYSLOAD_BOOT) {
                    game->mc.focus = FOCUS_ERR_NOCARD_BOOT;
                } else {
                    game->mc.focus = FOCUS_ERR_NOCARD;
                }
                break;
            default:
                game->mc.focus = FOCUS_ERR_SYNC;
                break;
            }
            break;
        case FOCUS_CHECK_ICON:
            ret = MemCardSystemSeq(6);
            m = Memcard_GetMode();
            switch (ret) {
            case 6:
                if (m == MC_MODE_SAVE) {
                    Memcard_SetMode(MC_MODE_SYSSAVE);
                    m = Memcard_GetMode();
                    game->mc.cont_save = 1;
                }
                if (m == MC_MODE_SYSSAVE_BOOT || m == MC_MODE_SYSSAVE) {
                    ret = MemCardSystemSeq(43);
                    if (ret == 0) {
                        game->mc.focus = FOCUS_CONFIRM_NEW_SYSFILE;
                    } else if (ret == 3) {
                        if (m == MC_MODE_SYSSAVE_BOOT) {
                            game->mc.focus = FOCUS_ERR_NOCARD_BOOT;
                        } else {
                            game->mc.focus = FOCUS_ERR_NOCARD;
                        }
                    } else {
                        game->mc.focus = FOCUS_ERR_NOSPACE;
                    }
                } else if (m == MC_MODE_LOAD) {
                    game->mc.focus = FOCUS_ERR_NOFILE;
                } else {
                    game->mc.focus = FOCUS_ERR_NOSYSFILE;
                }
                break;
            case 8:
                game->mc.focus = FOCUS_CHECK_FILE;
                break;
            case 3:
                if (m == MC_MODE_SYSSAVE_BOOT || m == MC_MODE_SYSLOAD_BOOT) {
                    game->mc.focus = FOCUS_ERR_NOCARD_BOOT;
                } else {
                    game->mc.focus = FOCUS_ERR_NOCARD;
                }
                break;
            default:
                game->mc.focus = FOCUS_ERR_SYNC;
                break;
            }
            break;
        case FOCUS_CHECK_FILE:
            ret = MemCardSystemSeq(7);
            m = Memcard_GetMode();
            switch (ret) {
            case 0:
                game->mc.focus = FOCUS_SELECT_FILE;
                MemCardPrintFileList();
                game_MakeDataFiles(game);
                if (aft_save_sw) {
                    game->mc.focus = FOCUS_END_SAVE;
                }
                break;
            case 11:
                if (m == MC_MODE_SAVE || m == MC_MODE_LOAD) {
                    game->mc.focus = FOCUS_ERR_NOSPACE_FILE;
                } else {
                    game->mc.focus = FOCUS_ERR_NOSPACE;
                }
                break;
            case 3:
                if (m == MC_MODE_SYSSAVE_BOOT || m == MC_MODE_SYSLOAD_BOOT) {
                    game->mc.focus = FOCUS_ERR_NOCARD_BOOT;
                } else {
                    game->mc.focus = FOCUS_ERR_NOCARD;
                }
                break;
            case 10:
                if (m == MC_MODE_LOAD) {
                    game->mc.focus = FOCUS_ERR_NOFILE;
                } else {
                    game->mc.focus = FOCUS_ERR_NOSYSFILE;
                }
                break;
            default:
                game->mc.focus = FOCUS_ERR_SYNC;
                break;
            }
            break;
        case FOCUS_CHECK_FILE_EXIST:
            ret = MemCardSystemSeq(8);
            m = Memcard_GetMode();
            switch (ret) {
            case 9:
                if (m == MC_MODE_SYSSAVE_BOOT) {
                    Memcard_SetMode(MC_MODE_SYSLOAD_BOOT);
                    game->mc.focus = FOCUS_SELECT_SLOT;
                } else if (m == MC_MODE_SYSSAVE) {
                    if (game->mc.cont_save) {
                        Memcard_SetMode(4);
                        MemCardSetAddress(&game->plyr[0].save);
                        MemCardSetLength(5572);
                        game->mc.focus = 7;
                        game->mc.cont_save = 0;
                    } else {
                        game->mc.focus = FOCUS_CONFIRM_OVERWRITE_SYSFILE;
                    }
                } else if (m == MC_MODE_SAVE) {
                    game->mc.focus = FOCUS_CONFIRM_OVERWRITE;
                } else {
                    game->mc.focus = FOCUS_CONFIRM_LOAD;
                }
                break;
            case 10:
                if (m == MC_MODE_SAVE) {
                    game->mc.focus = FOCUS_CONFIRM_NEWFILE;
                } else if (m == MC_MODE_SYSSAVE_BOOT || m == MC_MODE_SYSSAVE) {
                    game->mc.focus = FOCUS_CONFIRM_NEW_SYSFILE;
                } else if (m == MC_MODE_SYSLOAD_BOOT || m == MC_MODE_SYSLOAD) {
                    game->mc.focus = FOCUS_ERR_CANNOT_SYSLOAD;
                } else {
                    game->mc.focus = FOCUS_ERR_CANNOT_LOAD;
                }
                break;
            case 11:
                if (m == MC_MODE_SAVE || m == MC_MODE_LOAD) {
                    game->mc.focus = FOCUS_ERR_NOSPACE_FILE;
                } else {
                    game->mc.focus = FOCUS_ERR_NOSPACE;
                }
                break;
            case 3:
                if (m == MC_MODE_SYSSAVE_BOOT || m == MC_MODE_SYSLOAD_BOOT) {
                    game->mc.focus = FOCUS_ERR_NOCARD_BOOT;
                } else {
                    game->mc.focus = FOCUS_ERR_NOCARD;
                }
                break;
            default:
                game->mc.focus = FOCUS_ERR_SYNC;
                break;
            }
            break;
        case FOCUS_SELECT_FILE:
            m = Memcard_GetMode();
            if (m == MC_MODE_SYSSAVE_BOOT || m == MC_MODE_SYSSAVE || m == MC_MODE_SYSLOAD_BOOT || m == MC_MODE_SYSLOAD) {
                game->mc.sel = 0;
                game->mc.file = game->mc.sel;
                game->mc.disp_top = 0;
                game->mc.focus = FOCUS_CHECK_FILE_EXIST;
                break;
            }

            game_CsrSe(game, 219232);
            game_WakuSelect(game, 0, game->mc.sel, game->mc.entry);
            if (IPT_menu_pad->btn_e & 0x820) {
                game_SelectPanel(game);
                game->mc.file = game->mc.sel;
                MemCardSetSelect(game->mc.sel + 1);
                game->mc.focus = FOCUS_CHECK_FILE_EXIST;
                break;
            }
            if (IPT_menu_pad->btn_e & 0x40) {
                game_KillDateFiles(game);

                if (Memcard_GetMode() == MC_MODE_SAVE) {
                    game->mc.focus = FOCUS_CONFIRM_EXIT_SAVE;
                } else {
                    game->mc.focus = FOCUS_CONFIRM_EXIT_LOAD;
                }

                break;
            }
            if (IPT_menu_pad->btn_e & 0x35000) {
                if (IPT_menu_pad->btn_e & 0x11000) {
                    if (game->mc.sel > 0) {
                        game->mc.sel--;
                    }
                }
                if (IPT_menu_pad->btn_e & 0x24000) {
                    if (game->mc.sel < game->mc.entry - 1) {
                        game->mc.sel++;
                    }
                }
                game->mc.file = game->mc.sel;
                break;
            }
            game->mc.file = game->mc.sel;
            game_MemCardCheckInSlot(game);
            break;
        case 16:
            game_CsrSe(game, 829472);
            game_CsrSlct(game->mc.sel);
            if (IPT_menu_pad->btn_e & 0x820) {
                game_CsrDelete();
                if (game->mc.sel == 0) {
                    game->mc.focus = FOCUS_IN_SAVE;
                    game->mc.cnt[0] = 0;
                } else {
                    game->mc.focus = FOCUS_CONFIRM_EXIT_SAVE;
                }
                break;
            }
            if (IPT_menu_pad->btn_e & 0x48000) {
                if (game->mc.sel > 0) {
                    game->mc.sel--;
                }
                printf("はい\n");
                break;
            }
            if (IPT_menu_pad->btn_e & 0x82000) {
                if (game->mc.sel <= 0) {
                    game->mc.sel++;
                }
                printf("いいえ\n");
                break;
            }
            game_MemCardCheckInSlot(game);
            break;
        case 17:
            game_CsrSe(game, 829472);
            game_CsrSlct(game->mc.sel);
            if (IPT_menu_pad->btn_e & 0x820) {
                game_CsrDelete();
                if (game->mc.sel == 0) {
                    game->mc.focus = FOCUS_IN_SAVE;
                    game->mc.cnt[0] = 0;
                } else {
                    game->mc.focus = FOCUS_SELECT_FILE;
                }
                break;
            }
            if (IPT_menu_pad->btn_e & 0x48000) {
                if (game->mc.sel > 0) {
                    game->mc.sel--;
                }
                printf("はい\n");
                break;
            }
            if (IPT_menu_pad->btn_e & 0x82000) {
                if (game->mc.sel <= 0) {
                    game->mc.sel++;
                }
                printf("いいえ\n");
                break;
            }
            game_MemCardCheckInSlot(game);
            break;
        case 15:
            game_CsrSe(game, 829472);
            game_CsrSlct(game->mc.sel);
            if (IPT_menu_pad->btn_e & 0x820) {
                game_CsrDelete();
                if (game->mc.sel == 0) {
                    game->mc.focus = FOCUS_IN_SAVE;
                    game->mc.cnt[0] = 0;
                } else {
                    game->mc.focus = FOCUS_SELECT_FILE;
                }
                break;
            }
            if (IPT_menu_pad->btn_e & 0x48000) {
                if (game->mc.sel > 0) {
                    game->mc.sel--;
                }
                printf("はい\n");
                break;
            }
            if (IPT_menu_pad->btn_e & 0x82000) {
                if (game->mc.sel <= 0) {
                    game->mc.sel++;
                }
                printf("いいえ\n");
                break;
            }
            game_MemCardCheckInSlot(game);
            break;
        case 14:
            game_CsrSe(game, 829472);
            game_CsrSlct(game->mc.sel);
            if (IPT_menu_pad->btn_e & 0x820) {
                game_CsrDelete();
                m = Memcard_GetMode();
                if (game->mc.sel == 0) {
                    if (m == MC_MODE_SAVE) {
                        Memcard_SetMode(MC_MODE_SYSSAVE);
                        game->mc.cont_save = 1;
                    }
                    MemCardSetAddress(&game->option);
                    MemCardSetLength(20);
                    game->mc.focus = 34;
                    game->mc.cnt[0] = 0;
                } else {
                    game->mc.focus = FOCUS_CONFIRM_EXIT_SAVE;
                }
                break;
            }
            if (IPT_menu_pad->btn_e & 0x48000) {
                if (game->mc.sel > 0) {
                    game->mc.sel--;
                }
                printf("はい\n");
                break;
            }
            if (IPT_menu_pad->btn_e & 0x82000) {
                if (game->mc.sel <= 0) {
                    game->mc.sel++;
                }
                printf("いいえ\n");
                break;
            }
            game_MemCardCheckInSlot(game);
            break;
        case FOCUS_CONFIRM_LOAD:
            m = Memcard_GetMode();
            if (m == MC_MODE_SYSLOAD_BOOT || m == MC_MODE_SYSLOAD) {
                game->mc.focus = FOCUS_IN_LOAD;
                game->mc.cnt[0] = 0;
                break;
            }
            game_CsrSe(game, 829472);
            game_CsrSlct(game->mc.sel);
            if (IPT_menu_pad->btn_e & 0x820) {
                game_CsrDelete();
                if (game->mc.sel == 0) {
                    game->mc.focus = FOCUS_IN_LOAD;
                    game->mc.cnt[0] = 0;
                } else {
                    game->mc.focus = FOCUS_SELECT_FILE;
                }
                break;
            }
            if (IPT_menu_pad->btn_e & 0xCA000) {
                if (IPT_menu_pad->btn_e & 0x48000) {
                    if (game->mc.sel > 0) {
                        game->mc.sel--;
                    }
                }
                if (IPT_menu_pad->btn_e & 0x82000) {
                    if (game->mc.sel <= 0) {
                        game->mc.sel++;
                    }
                }
                printf("%s\n", game->mc.sel == 0 ? "はい" : "いいえ");
                break;
            }
            game_MemCardCheckInSlot(game);
            break;
        case 11:
            game_CsrSe(game, 829472);
            game_CsrSlct(game->mc.sel);
            if (IPT_menu_pad->btn_e & 0x820) {
                game_CsrDelete();
                if (game->mc.sel == 0) {
                    game->mc.focus = FOCUS_FINISH;

                    game->mc.reply_dat = 1;
                } else {
                    aft_save_sw = 0;
                    m = Memcard_GetMode();
                    if (m == 0 || m == 2) {
                        game->mc.focus = 40;
                    } else if (m == 1 && game->mc.cont_save) {
                        Memcard_SetMode(4);
                        MemCardSetAddress(&game->plyr[0].save);
                        MemCardSetLength(5572);
                        game->mc.cont_save = 0;
                        game->mc.focus = FOCUS_SELECT_SLOT;
                    } else {
                        game->mc.focus = FOCUS_SELECT_SLOT;
                    }
                }
                break;
            }
            if (IPT_menu_pad->btn_e & 0xCA000) {
                if (IPT_menu_pad->btn_e & 0x48000) {
                    if (game->mc.sel > 0) {
                        game->mc.sel--;
                    }
                }
                if (IPT_menu_pad->btn_e & 0x82000) {
                    if (game->mc.sel <= 0) {
                        game->mc.sel++;
                    }
                }
                printf("%s\n", game->mc.sel == 0 ? "はい" : "いいえ");
                break;
            }

            break;
        case 12:
            game_CsrSe(game, 829472);
            game_CsrSlct(game->mc.sel);
            if (IPT_menu_pad->btn_e & 0x820) {
                game_CsrDelete();
                if (game->mc.sel == 0) {
                    game->mc.focus = FOCUS_FINISH;
                    if (game->mc.rno[1] == 1) {
                        game->mc.reply_dat = 1;
                    } else {
                        game->mc.reply_dat = -1;
                    }
                } else {
                    aft_save_sw = 0;
                    game->mc.focus = FOCUS_SELECT_SLOT;
                }
                break;
            }
            if (IPT_menu_pad->btn_e & 0xCA000) {
                if (IPT_menu_pad->btn_e & 0x48000) {
                    if (game->mc.sel > 0) {
                        game->mc.sel--;
                    }
                }
                if (IPT_menu_pad->btn_e & 0x82000) {
                    if (game->mc.sel <= 0) {
                        game->mc.sel++;
                    }
                }
                printf("%s\n", game->mc.sel == 0 ? "はい" : "いいえ");
                break;
            }

            break;
        case 13:
            game_CsrSe(game, 829472);
            game_CsrSlct(game->mc.sel);
            m = Memcard_GetMode();
            if (IPT_menu_pad->btn_e & 0x820) {
                game_CsrDelete();
                if (game->mc.sel == 0) {
                    game->mc.focus = FOCUS_IN_FORMAT;
                    game->mc.cnt[0] = 0;
                } else {
                    if (m == MC_MODE_SYSLOAD_BOOT || m == MC_MODE_SYSSAVE_BOOT) {
                        game->mc.focus = FOCUS_CONFIRM_INVALID_CARD_BOOT;
                    } else if (m == MC_MODE_SYSSAVE || m == MC_MODE_SAVE) {
                        game->mc.focus = FOCUS_CONFIRM_EXIT_SAVE;
                    } else {
                        game->mc.focus = FOCUS_SELECT_SLOT;
                    }
                }
                break;
            }
            if (IPT_menu_pad->btn_e & 0x48000) {
                if (game->mc.sel > 0) {
                    game->mc.sel--;
                }
                printf("はい\n");
                break;
            }
            if (IPT_menu_pad->btn_e & 0x82000) {
                if (game->mc.sel <= 0) {
                    game->mc.sel++;
                }
                printf("いいえ\n");
                break;
            }
            game_MemCardCheckInSlot(game);
            break;
        case 19:
            game_CsrSe(game, 2080);
            ret = MemCardSystemSeq(4);
            m = Memcard_GetMode();
            if (ret != 3) {
                if (m == MC_MODE_SYSLOAD_BOOT || m == MC_MODE_SYSSAVE_BOOT) {
                    game->mc.focus = FOCUS_CHECK_NOCARD_BOOT;
                } else {
                    game->mc.focus = FOCUS_CHECK_SLOT;
                }
            } else if (IPT_menu_pad->btn_e & 0x820) {
                if (m == 2 || m == 0) {
                    Memcard_SetMode(0);
                    game->mc.focus = 42;
                } else if (m == 5 || m == 3) {
                    game->mc.focus = 12;
                } else if (m == 4 || m == 1) {
                    game->mc.focus = 11;
                } else {
                    game->mc.focus = FOCUS_SELECT_SLOT;
                }
            }
            break;
        case 22:
            game_CsrSe(game, 2080);
            if (IPT_menu_pad->btn_e & 0x820) {
                m = Memcard_GetMode();
                if (m == MC_MODE_SAVE || m == MC_MODE_SYSSAVE_BOOT || m == MC_MODE_SYSSAVE) {
                    game->mc.focus = FOCUS_CONFIRM_EXIT_SAVE;
                } else if (m == MC_MODE_SYSLOAD_BOOT) {
                    Memcard_SetMode(MC_MODE_SYSSAVE_BOOT);
                    game->mc.focus = FOCUS_SELECT_SLOT;
                } else if (m == MC_MODE_LOAD || m == MC_MODE_SYSLOAD) {
                    game->mc.focus = FOCUS_CONFIRM_EXIT_LOAD;
                } else {
                    game->mc.focus = FOCUS_SELECT_SLOT;
                }
            }

            game_MemCardCheckInSlot(game);
            break;
        case 21:
            game_CsrSe(game, 2080);
            if (IPT_menu_pad->btn_e & 0x820) {
                m = Memcard_GetMode();
                if (m == MC_MODE_SAVE || m == MC_MODE_SYSSAVE_BOOT || m == MC_MODE_SYSSAVE) {
                    game->mc.focus = FOCUS_CONFIRM_EXIT_SAVE;
                } else if (m == MC_MODE_SYSLOAD_BOOT) {
                    Memcard_SetMode(MC_MODE_SYSSAVE_BOOT);
                    game->mc.focus = FOCUS_SELECT_SLOT;
                } else if (m == MC_MODE_LOAD || m == MC_MODE_SYSLOAD) {
                    game->mc.focus = FOCUS_CONFIRM_EXIT_LOAD;
                } else {
                    game->mc.focus = FOCUS_SELECT_SLOT;
                }
            }

            game_MemCardCheckInSlot(game);
            break;
        case 24:
            game_CsrSe(game, 2080);
            if (IPT_menu_pad->btn_e & 0x820) {
                m = Memcard_GetMode();
                if (m == MC_MODE_SYSSAVE_BOOT) {
                    game->mc.focus = FOCUS_CONFIRM_INVALID_CARD_BOOT;
                } else if (m == MC_MODE_SAVE || m == MC_MODE_SYSSAVE) {
                    game->mc.focus = FOCUS_CONFIRM_EXIT_SAVE;
                } else if (m == MC_MODE_SYSLOAD_BOOT) {
                    Memcard_SetMode(MC_MODE_SYSSAVE_BOOT);
                    game->mc.focus = FOCUS_SELECT_SLOT;
                } else if (m == MC_MODE_LOAD || m == MC_MODE_SYSLOAD) {
                    game->mc.focus = FOCUS_CONFIRM_EXIT_LOAD;
                } else {
                    game->mc.focus = FOCUS_SELECT_SLOT;
                }
            }

            game_MemCardCheckInSlot(game);
            break;
        case 20:
            game_CsrSe(game, 2080);
            if (IPT_menu_pad->btn_e & 0x820) {
                m = Memcard_GetMode();
                if (m == MC_MODE_SAVE || m == MC_MODE_SYSSAVE_BOOT || m == MC_MODE_SYSSAVE) {
                    game->mc.focus = FOCUS_CONFIRM_FORMAT;
                } else if (m == MC_MODE_SYSLOAD_BOOT) {
                    Memcard_SetMode(MC_MODE_SYSSAVE_BOOT);
                    game->mc.focus = FOCUS_SELECT_SLOT;
                } else if (m == MC_MODE_LOAD || m == MC_MODE_SYSLOAD) {
                    game->mc.focus = FOCUS_CONFIRM_EXIT_LOAD;
                } else {
                    game->mc.focus = FOCUS_SELECT_SLOT;
                }
            }
            game_MemCardCheckInSlot(game);
            break;
        case 25:
            game_CsrSe(game, 2080);
            if (IPT_menu_pad->btn_e & 0x820) {
                m = Memcard_GetMode();
                if (m == MC_MODE_SYSLOAD_BOOT || m == MC_MODE_SYSSAVE_BOOT) {
                    game->mc.focus = FOCUS_CHECK_NOCARD_BOOT;
                } else {
                    game->mc.focus = FOCUS_SELECT_SLOT;
                }
            }

            break;
        case 26:
            game_CsrSe(game, 2080);
            if (IPT_menu_pad->btn_e & 0x820) {
                game->mc.focus = 1;
            }

            break;
        case 30:
            game_CsrSe(game, 2080);
            if (IPT_menu_pad->btn_e & 0x820) {
                m = Memcard_GetMode();
                if (m == MC_MODE_SYSLOAD_BOOT) {
                    Memcard_SetMode(MC_MODE_SYSSAVE_BOOT);
                    game->mc.focus = FOCUS_CONFIRM_NEW_SYSFILE;
                } else if (m == MC_MODE_SYSLOAD) {
                    game->mc.focus = FOCUS_CONFIRM_EXIT_LOAD;
                } else {
                    game->mc.focus = FOCUS_SELECT_FILE;
                }
            }
            game_MemCardCheckInSlot(game);
            break;
        case 50:
            game_CsrSe(game, 2080);
            if (IPT_menu_pad->btn_e & 0x820) {
                m = Memcard_GetMode();
                if (m == MC_MODE_SYSLOAD_BOOT) {
                    game->mc.focus = FOCUS_CONFIRM_INVALID_CARD_BOOT;
                } else if (m == MC_MODE_SYSLOAD) {
                    game->mc.focus = FOCUS_CONFIRM_EXIT_LOAD;
                } else {
                    game->mc.focus = FOCUS_SELECT_FILE;
                }
            }
            game_MemCardCheckInSlot(game);
            break;
        case FOCUS_IN_MAKENEWDATA:
            if (game->mc.cnt[0]++ > 0) {
                ret = MemCardSystemSeq(34);
                m = Memcard_GetMode();
                switch (ret) {
                case 0:
                    game->mc.focus = FOCUS_END_MAKENEWDATA;
                    break;
                case 11:
                    if (m == MC_MODE_SAVE || m == MC_MODE_LOAD) {
                        game->mc.focus = FOCUS_ERR_NOSPACE_FILE;
                    } else {
                        game->mc.focus = FOCUS_ERR_NOSPACE;
                    }
                    break;
                case 1:
                    game->mc.focus = FOCUS_ERR_MAKENEWDATA;
                    break;
                case 3:
                    game->mc.focus = FOCUS_ERR_MAKENEWDATA;
                    break;
                default:
                    game->mc.focus = FOCUS_ERR_SYNC;
                    break;
                }
            }
            break;
        case FOCUS_IN_FORMAT:
            if (game->mc.cnt[0]++ > 0) {
                ret = MemCardSystemSeq(31);
                m = Memcard_GetMode();
                switch (ret) {
                case 0:
                    game->mc.focus = FOCUS_END_FORMAT;
                    break;
                case 1:
                    game->mc.focus = FOCUS_ERR_FORMAT;
                    break;
                case 3:
                    if (m == MC_MODE_SYSSAVE_BOOT || m == MC_MODE_SYSLOAD_BOOT) {
                        game->mc.focus = FOCUS_ERR_NOCARD_BOOT;
                    } else {
                        game->mc.focus = FOCUS_ERR_NOCARD;
                    }
                    break;
                default:
                    game->mc.focus = FOCUS_ERR_SYNC;
                    break;
                }
            }
            break;
        case 35:
            game_CsrSe(game, 2080);
            if (IPT_menu_pad->btn_e & 0x820) {
                game->mc.focus = 4;
            }
            game_MemCardCheckInSlot(game);
            break;
        case 36:
            game_CsrSe(game, 2080);
            if (IPT_menu_pad->btn_e & 0x820) {
                if (game->mc.cont_save) {
                    Memcard_SetMode(4);
                    MemCardSetAddress(&game->plyr[0].save);
                    MemCardSetLength(5572);
                    game->mc.focus = 4;
                    game->mc.cont_save = 0;
                } else {
                    game->mc.reply_dat = 1;
                    game->mc.focus = FOCUS_FINISH;
                }
            }
            if (game->mc.cont_save) {
                game_MemCardCheckInSlot(game);
            }
            break;
        case FOCUS_END_LOAD:
            m = Memcard_GetMode();
            if (m == MC_MODE_SYSLOAD_BOOT && timer++ > 30) {
                game_MessAllDelete(game);
                game->mc.focus = FOCUS_FINISH;
                game->mc.reply_dat = 1;
                game->mc.cnt[0] = 0;
                break;
            }
            game_CsrSe(game, 2080);
            if (IPT_menu_pad->btn_e & 0x820) {
                game_MessAllDelete(game);
                game->mc.focus = FOCUS_FINISH;
                game->mc.reply_dat = 1;
                game->mc.cnt[0] = 0;
            }
            break;
        case 27:
            game_CsrSe(game, 2080);
            if (IPT_menu_pad->btn_e & 0x820) {
                m = Memcard_GetMode();
                if (m == MC_MODE_SYSSAVE_BOOT) {
                    game->mc.focus = FOCUS_CHECK_NOCARD_BOOT;
                } else if (m == MC_MODE_SYSSAVE) {
                    if (game->mc.cont_save) {
                        game->mc.focus = FOCUS_SELECT_SLOT;
                    } else {
                        game->mc.focus = FOCUS_CONFIRM_EXIT_SAVE;
                    }
                } else if (m == MC_MODE_SAVE) {
                    game->mc.focus = FOCUS_CONFIRM_EXIT_SAVE;
                } else if (m == MC_MODE_LOAD || m == MC_MODE_SYSLOAD_BOOT || m == MC_MODE_SYSLOAD) {
                    game->mc.focus = FOCUS_CONFIRM_EXIT_LOAD;
                } else {
                    game->mc.focus = FOCUS_SELECT_SLOT;
                }
            }

            break;
        case 28:
            game_CsrSe(game, 2080);
            if (IPT_menu_pad->btn_e & 0x820) {
                m = Memcard_GetMode();
                if (m == MC_MODE_SAVE || m == MC_MODE_SYSSAVE_BOOT || m == MC_MODE_SYSSAVE) {
                    game->mc.focus = FOCUS_CONFIRM_EXIT_SAVE;
                } else if (m == MC_MODE_LOAD || m == MC_MODE_SYSLOAD_BOOT || m == MC_MODE_SYSLOAD) {
                    game->mc.focus = FOCUS_CONFIRM_EXIT_LOAD;
                } else {
                    game->mc.focus = FOCUS_SELECT_SLOT;
                }
            }

            break;
        case 29:
            game_CsrSe(game, 2080);
            if (IPT_menu_pad->btn_e & 0x820) {
                m = Memcard_GetMode();
                if (m == MC_MODE_SAVE || m == MC_MODE_SYSSAVE_BOOT || m == MC_MODE_SYSSAVE) {
                    game->mc.focus = FOCUS_CONFIRM_EXIT_SAVE;
                } else if (m == MC_MODE_SYSLOAD_BOOT) {
                    Memcard_SetMode(MC_MODE_SYSSAVE_BOOT);
                    game->mc.focus = FOCUS_SELECT_SLOT;
                } else if (m == MC_MODE_LOAD || m == MC_MODE_SYSLOAD) {
                    game->mc.focus = FOCUS_CONFIRM_EXIT_LOAD;
                } else {
                    game->mc.focus = FOCUS_SELECT_SLOT;
                }
            }

            break;
        case 23:
        case 49:
            game_CsrSe(game, 2080);
            if (IPT_menu_pad->btn_e & 0x820) {
                m = Memcard_GetMode();
                if (m == MC_MODE_SAVE || m == MC_MODE_SYSSAVE_BOOT || m == MC_MODE_SYSSAVE) {
                    game->mc.focus = FOCUS_CONFIRM_EXIT_SAVE;
                } else if (m == MC_MODE_SYSLOAD_BOOT) {
                    Memcard_SetMode(MC_MODE_SYSSAVE_BOOT);
                    game->mc.focus = FOCUS_SELECT_SLOT;
                } else if (m == MC_MODE_LOAD || m == MC_MODE_SYSLOAD) {
                    game->mc.focus = FOCUS_CONFIRM_EXIT_LOAD;
                } else {
                    game->mc.focus = FOCUS_SELECT_SLOT;
                }
            }
            game_MemCardCheckInSlot(game);
            break;
        case FOCUS_CHECK_END_SAVE:
            if (game->mc.cnt[0]++ > 0) {
                ret = MemCardSystemSeq(9);
                m = Memcard_GetMode();
                switch (ret) {
                case 0:
                    game->mc.focus = FOCUS_END_SAVE;
                    MemCardPrintFileList();
                    game_MakeDataFiles(game);
                    aft_save_sw = 1;
                    break;
                case 3:
                    if (m == MC_MODE_SYSSAVE_BOOT || m == MC_MODE_SYSLOAD_BOOT) {
                        game->mc.focus = FOCUS_ERR_NOCARD_BOOT;
                    } else {
                        game->mc.focus = FOCUS_ERR_NOCARD;
                    }
                    break;
                default:
                    game->mc.focus = FOCUS_ERR_SYNC;
                    break;
                }
            }
            break;
        case 37:
            game_CsrSe(game, 2080);
            if (IPT_menu_pad->btn_e & 0x820) {
                game_MessAllDelete(game);

                game->mc.focus = FOCUS_FINISH;

                game->mc.reply_dat = 1;
                game->mc.rno[1] = 1;
            }
            break;
        case FOCUS_IN_SAVE:
            if (game->mc.cnt[0]++ > 0) {
                ret = MemCardSystemSeq(32);
                m = Memcard_GetMode();
                switch (ret) {
                case 0:
                    game->mc.focus = FOCUS_CHECK_END_SAVE;
                    game->mc.cnt[0] = 0;
                    break;
                case 1:
                    game->mc.focus = FOCUS_ERR_SAVE;
                    break;
                case 11:
                    if (m == MC_MODE_SAVE || m == MC_MODE_LOAD) {
                        game->mc.focus = FOCUS_ERR_NOSPACE_FILE;
                    } else {
                        game->mc.focus = FOCUS_ERR_NOSPACE;
                    }
                    break;
                case 3:
                    game->mc.focus = FOCUS_ERR_SAVE;
                    break;
                default:
                    game->mc.focus = FOCUS_ERR_SYNC;
                    break;
                }
            }
            break;
        case FOCUS_IN_LOAD:
            if (game->mc.cnt[0]++ > 0) {
                ret = MemCardSystemSeq(33);
                m = Memcard_GetMode();
                switch (ret) {
                case 0:
                    timer = 0;
                    game->mc.focus = FOCUS_END_LOAD;
                    break;
                case 1:
                    game->mc.focus = FOCUS_ERR_LOAD;
                    break;
                case 12:
                    game->mc.focus = FOCUS_ERR_LOAD;
                    break;
                case 3:
                    game->mc.focus = FOCUS_ERR_LOAD;
                    break;
                default:
                    game->mc.focus = FOCUS_ERR_SYNC;
                    break;
                }
            }
            break;
        case FOCUS_CHECK_NOCARD_BOOT:
            ret = MemCardSystemSeq(40);
            switch (ret) {
            case 0:
                game->mc.focus = FOCUS_CHECK_NOSPACE_BOOT;
                break;
            case 2:
                game->mc.focus = FOCUS_ERR_BADCARD;
                break;
            default:
                if (++game->mc.retry >= 15) {
                    game->mc.focus = FOCUS_ERR_NOCARD_BOOT;
                    game->mc.cnt[0] = 0;
                }
                break;
            }
            break;
        case 41:
            game_CsrSe(game, 2080);
            ret = MemCardSystemSeq(4);
            m = Memcard_GetMode();
            if (ret != 3) {
                if (m == MC_MODE_SYSLOAD_BOOT || m == MC_MODE_SYSSAVE_BOOT) {
                    game->mc.focus = FOCUS_CHECK_NOCARD_BOOT;
                } else {
                    game->mc.focus = FOCUS_CHECK_SLOT;
                }
            } else if (IPT_menu_pad->btn_e & 0x820) {
                m = Memcard_GetMode();
                if (m == MC_MODE_SYSSAVE_BOOT || m == MC_MODE_SYSLOAD_BOOT) {
                    game->mc.focus = FOCUS_CONFIRM_NOCARD_BOOT;
                } else {
                    game->mc.focus = FOCUS_CONFIRM_NOCARD;
                }
            }
            break;
        case FOCUS_CONFIRM_NOCARD_BOOT:
        case FOCUS_CONFIRM_NOCARD:
            ret = MemCardSystemSeq(4);
            m = Memcard_GetMode();
            if (ret != 3) {
                if (m == MC_MODE_SYSLOAD_BOOT || m == MC_MODE_SYSSAVE_BOOT) {
                    game->mc.focus = FOCUS_CHECK_NOCARD_BOOT;
                } else {
                    game->mc.focus = FOCUS_CHECK_SLOT;
                }
                break;
            }
            game_CsrSe(game, 829472);
            game_CsrSlct(game->mc.sel);
            if (IPT_menu_pad->btn_e & 0x820) {
                game_CsrDelete();
                if (game->mc.sel == 0) {
                    game->mc.focus = FOCUS_FINISH;
                    game->mc.cnt[0] = 0;
                    game->mc.reply_dat = 1;
                    game->mc.cnt[0] = 0;
                } else {
                    game->mc.retry = 0;
                    game->mc.focus = FOCUS_CHECK_NOCARD_BOOT;
                }
                break;
            }
            if (IPT_menu_pad->btn_e & 0x48000) {
                if (game->mc.sel > 0) {
                    game->mc.sel--;
                }
                printf("はい\n");
                break;
            }
            if (IPT_menu_pad->btn_e & 0x82000) {
                if (game->mc.sel <= 0) {
                    game->mc.sel++;
                }
                printf("いいえ\n");
                break;
            }
            break;
        case FOCUS_CHECK_NOSPACE_BOOT:
            ret = MemCardSystemSeq(43);

            switch (ret) {
            case 0:
                game->mc.focus = FOCUS_FINISH;
                game->mc.reply_dat = -1;
                game->mc.cnt[0] = 0;
                break;
            case 3:
                game->mc.focus = FOCUS_ERR_NOCARD_BOOT;
                break;
            default:
                game->mc.focus = FOCUS_ERR_NOSPACE_BOOT;
                break;
            }
            break;
        case FOCUS_ERR_NOSPACE_BOOT:
            if (MemCardSystemSeq(10)) {
                game_CsrDelete();
                game->mc.retry = 0;
                game->mc.focus = FOCUS_CHECK_NOCARD_BOOT;
            } else {
                game_CsrSe(game, 2080);
                m = Memcard_GetMode();
                if (IPT_menu_pad->btn_e & 0x820) {
                    if (m == 0 || m == 2) {
                        game->mc.focus = 51;
                    } else {
                        game->mc.focus = FOCUS_CONFIRM_NOSPACE;
                    }
                }
            }
            game_MemCardCheckInSlot(game);
            break;
        case FOCUS_CONFIRM_NOSPACE_BOOT:
        case FOCUS_CONFIRM_NOSPACE:
        case FOCUS_CONFIRM_INVALID_CARD_BOOT:
            if (MemCardSystemSeq(10)) {
                game_CsrDelete();
                game->mc.retry = 0;
                game->mc.focus = FOCUS_CHECK_NOCARD_BOOT;
            } else {
                game_CsrSe(game, 829472);
                game_CsrSlct(game->mc.sel);
                if (IPT_menu_pad->btn_e & 0x820) {
                    game_CsrDelete();
                    if (game->mc.sel == 0) {
                        game->mc.focus = FOCUS_FINISH;
                        game->mc.reply_dat = 1;
                        game->mc.cnt[0] = 0;
                    } else {
                        game->mc.retry = 0;
                        game->mc.focus = FOCUS_CHECK_NOCARD_BOOT;
                    }
                    break;
                }

                if (IPT_menu_pad->btn_e & 0x48000) {
                    if (game->mc.sel > 0) {
                        game->mc.sel--;
                    }
                    printf("はい\n");
                    break;
                }

                if (IPT_menu_pad->btn_e & 0x82000) {
                    if (game->mc.sel <= 0) {
                        game->mc.sel++;
                    }
                    printf("いいえ\n");
                    break;
                }
            }

            game_MemCardCheckInSlot(game);
            break;
        case FOCUS_FINISH:
            if (game->mc.cnt[0]++ > 0) {
                reply = game->mc.reply_dat;
            }
            break;
        default:
            printf("err unknown seq!!\n");
            game->mc.focus = FOCUS_SELECT_SLOT;
        }
        break;
    case 2:
        printf("=== MemCard end phase ===\n");
    }
    return reply;
}

/*
================
MemCardSetEntry

Tells how many files there are. When a player is saved or loaded, the system data doesn't count
================
*/
void MemCardSetEntry(int n)
{
    int m;

    m = Memcard_GetMode();
    lw_entry = n;
    if (m == MC_MODE_SAVE || m == MC_MODE_LOAD) {
        lw_entry--;
    }
    if (lw_entry > 11) {
        lw_entry = 11;
    }
    printf("ファイル総数：%d\n", n);
    printf("有効選択肢数：%d\n", lw_entry);
}
