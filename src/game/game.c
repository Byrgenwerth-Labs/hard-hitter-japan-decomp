// game.c -- the game's phases, from the first screen to the ending, and the call that runs one frame
//
// GAME_Exec calls the function of game->phase once a frame; game_func_tbl has the numbers. A phase starts with stat, timer,
// enter_timer and exit_timer at 0 and counts its own steps in stat. It ends by setting next_phase. phase_after_exit is where a
// menu goes once its closing step is through, phase_after_replay where the match goes after the replay and the emotion.
//
// game_mode: 0 training, 1 the arcade mode, 2 a single match; 3 is the options in the main menu
// Buttons: 0x820 is start or circle, 0x40 cross, 0x10 triangle. Up is 0x11000, down 0x24000, left 0x48000 and right 0x82000,
// each on the pad or the left stick
// game_SndPlaySystem: 0 decide, 1 choice, 2 cancel, as the effects are called in dsound.c. 2 is also for "not possible"
// MEM_SetType2: the numbers belong to the names in game_DispMemInfo (game_lcl.c)

#include "common.h"

static BOOL ball_stop = FALSE;    // never set
static Game game_info;

/*
================
game_PhaseInit

The first phase, only entered at the start. Waits a second, and for the animation data that game_InitWork has asked for
================
*/
void game_PhaseInit(Game *game)
{
    if (!Cdrom_IsLoadFileEnd()) {
        return;
    }
    if (game->timer < 60) {
        return;
    }

    PANM_LoadDataEnd();

    game->next_phase = 1;
}

/*
================
game_PhaseDrwInit

Readies the drawing for the menus. Then comes the memory card after the start, and later the main menu or the title
================
*/
void game_PhaseDrwInit(Game *game)
{
    MEM_SetType2(16);
    game_DrwInit(game);
    if (game->drw_init_stat == 5) {
        game_InitCommonParts(game);

        if (game->boot) {
            game->next_phase = 2;
        } else if (game->to_modeslct) {
            game->next_phase = 5;
        } else {
            game->next_phase = 3;
        }
    }

    MEM_ReturnType2();
}

/*
================
game_PhaseChkMemCard

Looks at the memory card once, after the start: loads the options, or saves them for the first time. Then come the films
================
*/
void game_PhaseChkMemCard(Game *game)
{
    int ret;

    switch (game->stat) {
    case 0:
        game_MemCardInitWork(game);
        game_McInitDisp(game);
        game->no_mc_boot = 0;
        game->disp = 1;
        game->stat++;
        break;
    case 1:
        ret = game_MemCardBootCheck(game);
        FlushCache(0);
        if (ret < 0) {
            printf("MemCard Boot OK!!\n");
            game->mc.focus = 0;
            game->mc.rno[0] = 0;

            MemCardSetAddress(&game->option);
            MemCardSetLength(20);
            Memcard_SetMode(2);
            if (!MemCardSystemTerm(4)) {
                if (MemCardSystemTerm(5) == 7) {
                    if (!MemCardSystemTerm(7)) {
                        game->mc.focus = FOCUS_INIT;
                        game->mc.rno[0] = 0;
                        printf("File Exist\n");
                        game->stat = 2;
                        break;
                    }
                }
            }

            Memcard_SetMode(0);
            printf("File No Exist\n");
            game->stat = 3;
        } else if (ret > 0) {
            printf("MemCard Boot OK!!\n");
            game->no_mc_boot = 1;
            game->stat = 99;
        }
        break;
    case 2:
        ret = game_MemCardMain(game, 1);
        FlushCache(0);
        if (ret < 0) {
            game->stat = 1;
            game->mc.focus = FOCUS_INIT;
            game->mc.rno[0] = 0;
            printf("ret = %d\n", ret);
        } else if (ret > 0) {
            game_SndSetBgmVolume(game->option.bgm_vol);
            Sound_ChangeMode(game->option.stereo_mode);
            game->stat = 99;
            printf("ret = %d\n", ret);
        }
        break;
    case 3:
        ret = game_MemCardMain(game, 0);
        FlushCache(0);
        if (ret < 0) {
            game->stat = 1;
            printf("ret = %d\n", ret);
        } else if (ret > 0) {
            game->stat = 99;
            printf("ret = %d\n", ret);
        }
        break;
    case 99:
        game_McTermDisp(game);
        game->disp = 0;
        game->boot = 0;
        game->next_phase = 4;
        break;
    }
}

/*
================
game_PhaseTitle

The title. Start or circle leads to the main menu. Without a button the films start after 841 frames
================
*/
void game_PhaseTitle(Game *game)
{
    MEM_SetType2(17);

    switch (game->stat) {
    case 0:
        game->movie_no = 0;
        game_StopBgm(game);
        game_StartReadMenuMrgFile(game, 4);
        game->stat++;
        // fall through
    case 1:
        if (game_GetMrgFileAdr(game, 19)) {
            game_SetOrDeleteTitleSpr(game, 1);

            game_InitLayobjMenu(game, 19);
            game->menu_slct_ok = 0;
            game->disp = 1;
            game->stat++;
        }
        break;
    case 2:
        if (game->enter_timer++ >= 139) {
            Layobj_SetModeAll(1, 0);

            game->menu_slct_ok = 1;
            game->stat++;
        } else if (game->enter_timer == 112) {
            while (Sound_IsCdReading()) {
            }

            game_NrtPlay(game, 0, 190);
        }
        break;
    case 3:
        if (IPT_menu_pad->btn_e & 0x820) {
            game_SndPlaySystem(game, 0);
            game->phase_after_exit = 5;
            game->stat = 100;
        } else if (game->timer >= 841) {
            game->phase_after_exit = 4;
            game->stat = 100;
        }
        break;
    case 100:
        game_StartReadNextMrgFile(game);
        Layobj_SetModeAll(3, 0);
        game->stat++;
        break;
    case 101:
        if (game->exit_timer++ < 20) {
            break;
        }
        game->disp = 0;
        game_SetOrDeleteTitleSpr(game, 0);
        game_TermLayobjMenu(game, 19);
        game->next_phase = game->phase_after_exit;

        if (game->next_phase == 4) {
            game_StopBgm(game);
        }
        break;
    }
    MEM_ReturnType2();
}

/*
================
game_PhaseMovie

Shows the film MAGI.PSS, RenderWare's logo or the film BT6000.PSS; movie_no says which, and counts on each time. From the
memory card or the title all three run in turn and then the demo. Start or circle leads to the title
================
*/
void game_PhaseMovie(Game *game)
{
    MovieInfo *movi;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    RwTexture *tex;
    static int skip;
    static Cam cam;
    static SprInfo *spr;
    static char *movie_fname[3] = { "\\MOVIE\\MAGI.PSS;1", "\\MOVIE\\RWSPLASH.PSS;1", "\\MOVIE\\BT6000.PSS;1" };
    int h;    // unused as well
    static int end_time[3] = { 476, 424, 6000 };

    MEM_SetType2(37);
    switch (game->stat) {
    case 0:
        if (game->movie_no == 1) {
            Cdrom_ReadMrgFile("cdrom0:/rwlogo.mrg", 0x80000);
            tex = UTL_PreLoadTim2Tex("cdrom0:/", "rw1", 0, 0.0f, 1);
            Spr_SetSprite(tex->raster, "rw1");
            tex = UTL_PreLoadTim2Tex("cdrom0:/", "rw2", 0, 0.0f, 1);
            Spr_SetSprite(tex->raster, "rw2");
            Cdrom_ReleaseMrgFile();
            game->disp = 1;
            game->stat = 10;
        } else if (!MovieOpen(movie_fname[game->movie_no], 320, 240, 2)) {
            game->next_phase = 1;
        } else {
            MAIN_SetVagSw(0);
            skip = 0;
            game->stat++;
        }
        break;
    case 1:
        MovieStart();
        Spr_SetSprite(MovieGetRaster(), "movie_spr");
        game->timer = 0;
        game->disp = 1;
        game->stat++;
        break;
    case 2:
        // BUG: if two of these come in one frame, stat jumps over 3, and no case takes it from there
        if (game->timer >= end_time[game->movie_no]) {
            game->stat++;
        }
        if (!MovieIsPlaying()) {
            game->stat++;
        }
        if (IPT_menu_pad->btn_e & 0x820) {
            game_SndPlaySystem(game, 0);
            skip = 1;
            game->stat++;
        }
        break;
    case 3:
        if (game->movie_no != 1) {
            MovieClose();
            Spr_Delete(Spr_GetSprInfoByName("movie_spr"));
        }
        game->disp = 0;
        MAIN_SetVagSw(1);
        if (game->movie_no == 2 || skip) {
            if (skip) {
                game->phase_after_exit = 3;
                game_StartReadNextMrgFile(game);
            } else {
                game->phase_after_exit = 19;
            }
        } else {
            game->phase_after_exit = 4;
        }
        game->stat = 100;
        break;
    case 10:
        if (IPT_menu_pad->btn_e & 0x820) {
            game_SndPlaySystem(game, 0);
            skip = 1;
            game->stat = 3;
        } else if (game->timer >= 181) {
            game->stat = 3;
        }
        break;
    case 100:
        if (game->movie_no == 1) {
            Spr_Delete(Spr_GetSprInfoByName("rw1"));
            UTL_ReleasePreLoadTexOne("rw1");
            Spr_Delete(Spr_GetSprInfoByName("rw2"));
            UTL_ReleasePreLoadTexOne("rw2");
        }
        game->movie_no = (game->movie_no + 1) % 3;
        game->next_phase = game->phase_after_exit;
        break;
    }
    MEM_ReturnType2();
}

/*
================
game_PhaseModeSlct

The main menu (stat 3): training, the arcade mode, a single match and the options
================
*/
void game_PhaseModeSlct(Game *game)
{
    int old;
    static void *buf;

    MEM_SetType2(18);

    switch (game->stat) {
    case 0:
        game->game_mode = 1;

        game_StartReadMenuMrgFile(game, 4);
        if (game->prev_phase == 3 || game->to_modeslct) {
            game_PlayBgm(game, 0);
        }
        game->to_modeslct = 0;
        game->demo_flag = 0;
        game->stat++;
        // fall through
    case 1:
        if (!game_GetMrgFileAdr(game, 20)) {
            break;
        }
        game_InitLayobjMenu(game, 20);
        game->disp = 1;
        game->stat++;
        // fall through
    case 2:
        if (game->enter_timer++ >= 20) {
            Layobj_SetModeAll(1, 0);
            Layobj_SetModeAll(game->game_mode + 8, 0);

            game->menu_slct_ok = 1;
            game->stat++;
        }
        break;
    case 3:
        old = game->game_mode;
        if (IPT_menu_pad->btn_e & 0x11000) {
            game->game_mode = MAX(0, game->game_mode - 1);
        } else if (IPT_menu_pad->btn_e & 0x24000) {
            game->game_mode = MIN(3, game->game_mode + 1);
        } else if (IPT_menu_pad->btn_e & 0x820) {
            game_SndPlaySystem(game, 0);
            game->round_no = 0;
            if (game->game_mode == 0) {
                game->game_mode = 0;
                game_InitTrainingModeWork(game);
                game->phase_after_exit = 20;
            } else if (game->game_mode == 1) {
                game_InitArcadeModeWork(game);
                game->phase_after_exit = 10;
            } else if (game->game_mode == 2) {
                game->phase_after_exit = 6;
            } else if (game->game_mode == 3) {
                game->phase_after_exit = 11;
            }
        } else if (IPT_menu_pad->btn_e & 0x40) {
            game_SndPlaySystem(game, 2);
            game->phase_after_exit = 3;
        }
        if (old != game->game_mode) {
            Layobj_SetModeAll(1, 0);
            Layobj_SetModeAll(game->game_mode + 8, 0);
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
        game_TermLayobjMenu(game, 20);
        game->next_phase = game->phase_after_exit;
    }
    MEM_ReturnType2();
}

/*
================
game_PhaseGameformSlct

Singles or doubles, for a single match
================
*/
void game_PhaseGameformSlct(Game *game)
{
    int i;
    int old;

    MEM_SetType2(19);

    switch (game->stat) {
    case 0:
        game->is_singles = 1;

        game_StartReadMenuMrgFile(game, 3);
        game->stat++;
        // fall through
    case 1:
        if (!game_GetMrgFileAdr(game, 5)) {
            break;
        }
        game_InitLayobjMenu(game, 5);
        game->disp = 1;
        game->stat++;
        break;
    case 2:
        if (game->enter_timer++ >= 20) {
            Layobj_SetModeAll(1, 0);
            i = !game->is_singles ? 9 : 8;
            Layobj_SetModeAll(i, 0);
            game->menu_slct_ok = 1;
            game->stat++;
        }
        break;
    case 3:
        old = game->is_singles;
        if (IPT_menu_pad->btn_e & 0x11000) {
            game->is_singles = 1;
        } else if (IPT_menu_pad->btn_e & 0x24000) {
            game->is_singles = 0;
        } else if (IPT_menu_pad->btn_e & 0x820) {
            game_SndPlaySystem(game, 0);
            game->plyr_num = game->is_singles ? 2 : 4;

            for (i = 0; i < game->plyr_num; i++) {
                if (game->is_singles) {
                    game->plyr[i].team = i;
                } else {
                    game->plyr[i].team = i / 2;
                }
            }
            game->score.plyr_num = game->plyr_num;
            game->phase_after_exit = 7;
        } else if (IPT_menu_pad->btn_e & 0x40) {
            game_SndPlaySystem(game, 2);
            game->phase_after_exit = 5;
        }
        if (old != game->is_singles) {
            Layobj_SetModeAll(1, 0);
            i = !game->is_singles ? 9 : 8;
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
        game_TermLayobjMenu(game, 5);
        game->next_phase = game->phase_after_exit;
    }
    MEM_ReturnType2();
}

/*
================
game_PhaseVsSlct

Who plays, in plyr_ptn. Singles: 0 one player against the computer, 1 two players, 2 only the computer. Doubles: 3 one player
and the computer against the computer, 4 two players against the computer, 5 two players against each other, each with the
computer, 6 three players, 7 four players, 8 only the computer
================
*/
void game_PhaseVsSlct(Game *game)
{
    int min;
    int max;
    int i;
    int j;
    int old;

    MEM_SetType2(20);

    if (game->is_singles) {
        min = 0;
        max = 2;
    } else {
        min = 3;
        max = 8;
    }

    switch (game->stat) {
    case 0:
        game->plyr_ptn = min;

        game_StartReadMenuMrgFile(game, 3);
        game->stat++;
        // fall through
    case 1:
        if (!game_GetMrgFileAdr(game, 5)) {
            break;
        }
        i = game->is_singles ? 14 : 15;
        game_InitLayobjMenu(game, i);
        game->disp = 1;
        game->stat++;
        // fall through
    case 2:
        if (game->enter_timer++ >= 20) {
            Layobj_SetModeAll(1, 0);
            i = 8 + game->plyr_ptn - min;
            Layobj_SetModeAll(i, 0);
            game->menu_slct_ok = 1;
            game->stat++;
        }
        break;
    case 3:
        old = game->plyr_ptn;
        if (IPT_menu_pad->btn_e & 0x11000) {
            game->plyr_ptn--;
        } else if (IPT_menu_pad->btn_e & 0x24000) {
            game->plyr_ptn++;
        } else if (IPT_menu_pad->btn_e & 0x820) {
            game_SndPlaySystem(game, 0);
            if (game->is_singles) {
                game->plyr[0].is_cpu = game->plyr_ptn == 2;
                game->plyr[1].is_cpu = game->plyr_ptn != 1;
            } else {
                game->plyr[0].is_cpu = game->plyr_ptn == 8;
                game->plyr[1].is_cpu = game->plyr_ptn == 8 || game->plyr_ptn == 3 || game->plyr_ptn == 5;
                game->plyr[2].is_cpu = !(game->plyr_ptn == 6 || game->plyr_ptn == 7 || game->plyr_ptn == 5);
                game->plyr[3].is_cpu = game->plyr_ptn != 7;
            }

            game->cpu_num = 0;
            for (i = j = 0; i < game->plyr_num; i++) {
                if (game->plyr[i].is_cpu) {
                    game->cpu_num++;
                    game->plyr[i].cpu_no = j++;
                }
            }
            game->phase_after_exit = 8;
        } else if (IPT_menu_pad->btn_e & 0x40) {
            game_SndPlaySystem(game, 2);
            game->phase_after_exit = 6;
        }
        game->plyr_ptn = MIN(max, MAX(min, game->plyr_ptn));
        if (old != game->plyr_ptn) {
            Layobj_SetModeAll(1, 0);
            if (game->is_singles) {
                i = game->plyr_ptn + 8;
            } else {
                i = game->plyr_ptn + 5;
            }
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
        game_TermLayobjMenu(game, 5);
        game->next_phase = game->phase_after_exit;
    }
    MEM_ReturnType2();
}

/*
================
game_PhaseSetSlct

The length of the match: first the games of a set (set_compo), then the sets, 1, 3 or 5
================
*/
void game_PhaseSetSlct(Game *game)
{
    int i;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int old;

    MEM_SetType2(21);

    switch (game->stat) {
    case 0:
        game->score.total_set = 1;
        game->score.set_compo = 1;

        game_StartReadMenuMrgFile(game, 3);
        game->stat++;
        // fall through
    case 1:
        if (!game_GetMrgFileAdr(game, 16)) {
            break;
        }
        game_InitLayobjMenu(game, 16);
        game->disp = 1;
        game->stat++;
        // fall through
    case 2:
        if (game->enter_timer++ >= 20) {
            Layobj_SetModeAll(1, 0);
            i = (game->score.total_set - 1) / 2 + 11;
            Layobj_SetModeAll(i, 0);
            i = game->score.set_compo + 8;
            Layobj_SetModeAll(i, 0);
            Layobj_SetModeAll(14, 0);
            game->menu_slct_ok = 1;
            game->stat++;
        }
        break;
    case 3:
        old = game->score.set_compo;
        if (IPT_menu_pad->btn_e & 0x11000) {
            game->score.set_compo = MAX(0, game->score.set_compo - 1);
        } else if (IPT_menu_pad->btn_e & 0x24000) {
            game->score.set_compo = MIN(2, game->score.set_compo + 1);
        } else if (IPT_menu_pad->btn_e & 0x820) {
            game_SndPlaySystem(game, 0);
            Layobj_SetModeAll(15, 0);
            i = (game->score.total_set - 1) / 2 + 11;
            Layobj_SetModeAll(i, 0);
            game->stat++;
        } else if (IPT_menu_pad->btn_e & 0x40) {
            game_SndPlaySystem(game, 2);
            game->phase_after_exit = 7;
        }
        if (old != game->score.set_compo) {
            i = game->score.set_compo + 8;
            Layobj_SetModeAll(i, 0);
            game_SndPlaySystem(game, 1);
        }
        break;
    case 4:
        old = game->score.total_set;
        if (IPT_menu_pad->btn_e & 0x11000) {
            game->score.total_set = MAX(1, game->score.total_set - 2);
        } else if (IPT_menu_pad->btn_e & 0x24000) {
            game->score.total_set = MIN(5, game->score.total_set + 2);
        } else if (IPT_menu_pad->btn_e & 0x820) {
            game_SndPlaySystem(game, 0);
            game->phase_after_exit = 9;
        } else if (IPT_menu_pad->btn_e & 0x40) {
            game_SndPlaySystem(game, 2);
            Layobj_SetModeAll(14, 0);
            i = game->score.set_compo + 8;
            Layobj_SetModeAll(i, 0);
            game->stat--;
        }
        if (old != game->score.total_set) {
            i = (game->score.total_set - 1) / 2 + 11;
            Layobj_SetModeAll(i, 0);
            game_SndPlaySystem(game, 1);
        }
        break;
    case 100:
        if (game->exit_timer++ < 20) {
            break;
        }
        game->disp = 0;
        game_TermLayobjMenu(game, 16);
        game->next_phase = game->phase_after_exit;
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
game_PhaseCourtSlct
================
*/
void game_PhaseCourtSlct(Game *game)
{
    int i;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int old;
    int num;

    MEM_SetType2(22);

    switch (game->stat) {
    case 0:
        game->court_type = 0;

        game_StartReadMenuMrgFile(game, 3);
        game->stat++;
        // fall through
    case 1:
        if (!game_GetMrgFileAdr(game, 17)) {
            break;
        }
        game_SetOrDeleteCourtSlctSpr(game, 1);
        game_InitLayobjMenu(game, 17);
        game->disp = 1;
        game->stat++;
        break;
    case 2:
        if (game->enter_timer++ >= 20) {
            Layobj_SetModeAll(1, 0);
            i = game->court_type + 8;
            Layobj_SetModeAll(i, 0);
            game->menu_slct_ok = 1;
            game->stat++;
        }
        break;
    case 3:
        old = game->court_type;
        num = 4;    // the fifth court is only reached with R1 (button 8) held
        if (IPT_menu_pad->btn_e & 0x24000) {
            game->court_type = MIN(num - 1, game->court_type + 1);
        } else if (IPT_menu_pad->btn_e & 0x11000) {
            game->court_type = MAX(0, game->court_type - 1);
        } else if (IPT_menu_pad->btn_e & 0x820) {
            if ((IPT_menu_pad->btn & 8) && game->court_type == 0) {
                game->court_type = 4;
            }

            game_SndPlaySystem(game, 0);
            game->phase_after_exit = 10;
        } else if (IPT_menu_pad->btn_e & 0x40) {
            game_SndPlaySystem(game, 2);
            game->phase_after_exit = 8;
        }
        if (old != game->court_type) {
            Layobj_SetModeAll(1, 0);
            i = game->court_type + 8;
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
        game_SetOrDeleteCourtSlctSpr(game, 0);
        game_TermLayobjMenu(game, 17);
        game->next_phase = game->phase_after_exit;
    }
    MEM_ReturnType2();
}

/*
================
game_PhaseCharaSlct
================
*/
void game_PhaseCharaSlct(Game *game)
{
    game_MnuCharaSlct(game);
}

/*
================
game_PhaseOption
================
*/
void game_PhaseOption(Game *game)
{
    game_MnuOption(game);
}

/*
================
game_PhaseNameEntry
================
*/
void game_PhaseNameEntry(Game *game)
{
    game_MnuNameEntry(game);
}

/*
================
game_PhasePltpDMS

Asks whether the player type is to be settled by questions (phase 14) or chosen (phase 15)
================
*/
void game_PhasePltpDMS(Game *game)
{
    game_MnuPltpDMS(game);
}

/*
================
game_PhaseQandA
================
*/
void game_PhaseQandA(Game *game)
{
    game_MnuQandA(game);
}

/*
================
game_PhasePlyrTypeSlct
================
*/
void game_PhasePlyrTypeSlct(Game *game)
{
    game_MnuPltpSlct(game);
}

/*
================
game_PhaseStyleSlct
================
*/
void game_PhaseStyleSlct(Game *game)
{
    game_MnuStylSlct(game);
}

/*
================
game_PhaseNtnltySlct
================
*/
void game_PhaseNtnltySlct(Game *game)
{
    game_MnuNtnltySlct(game);
}

/*
================
game_PhaseFormSlct
================
*/
void game_PhaseFormSlct(Game *game)
{
    game_MnuFormSlct(game);
}

/*
================
game_PhaseInitDemo

Sets up the demo: a doubles match of four computer players of level 4 on court 4, for at most 2700 frames
================
*/
void game_PhaseInitDemo(Game *game)
{
    int i;

    game->demo_flag = 1;
    game->demo_timer = 2700;
    game->game_mode = 2;
    game->score.plyr_num = game->plyr_num = 4;
    for (i = 0; i < 4; i++) {
        game->plyr[i].team = i / 2;
        game->plyr[i].is_cpu = 1;
        game->plyr[i].cpu_no = i;
        game->cpu_level[i] = 4;
    }
    game->cpu_num = 4;
    game->plyr_ptn = 8;
    game->is_singles = 0;
    game->score.total_set = 1;
    game->score.set_compo = 0;
    game->plyr[0].chara_no = 0;
    game->plyr[1].chara_no = 7;
    game->plyr[2].chara_no = 6;
    game->plyr[3].chara_no = 2;
    game->court_type = 4;
    game->next_phase = 20;
}

/*
================
game_PhaseInitMatch

Sets up a match, or the next round of the arcade mode: first the loading screen, then the match, then the court and the players
================
*/
void game_PhaseInitMatch(Game *game)
{
    int i;
    int j;
    PLYR *opp;
    static int arcade_level_tbl[6] = { 0, 0, 1, 1, 2, 3 };

    if (game->stat == 0) {
        game_StopBgm(game);
        game_DestroyMenuMrgFile(game);
        RwResourcesEmptyArena();
        gamen_SprNowLoading(game);
        game->disp = 0;
        game->stat++;
    } else if (game->stat == 1) {
        RwResourcesEmptyArena();

        game_NrtInit(game);
        if (game->game_mode == 1) {
            j = MIN(4, arcade_level_tbl[game->round_no]);
            for (i = 0; i < game->plyr_num; i++) {
                game->cpu_level[i] = j;
            }
        }

        game->plyr_num = game->is_singles ? 2 : 4;
        if (game->game_mode == 1) {
            game_SetArcadeEnemy(game);
        }
        game_InitPlyr(game);
        if (game->demo_flag) {
            game->plyr[3].save.face = 8;
            strcpy(game->plyr[3].save.name, "Y.Kanno");
            game->plyr[3].save.nationality = 12;
            game->plyr[3].save.wear = 10;
        }
        game->capture_timer = 0;
        CORT_Init(game->court_type, game->is_singles);
        game->court_width = CORT_GetCourtWidth();
        game->court_length = CORT_GetCourtLength();
        Score_InitMatch(&game->score);

        // is the other side only the computer?
        game->vs_com_flag = TRUE;
        opp = game->plyr[0].opp_plyr;
        if (!opp->is_cpu) {
            game->vs_com_flag = FALSE;
        } else if (opp->pair) {
            if (!opp->pair->is_cpu) {
                game->vs_com_flag = FALSE;
            }
        }

        if (game->game_mode == 0) {
            game->score.server = 0;
        }
        game->tie_break_first_server = -1;
        game->change_end = FALSE;
        game->pause_mode = 0;
        game->intro_vs_mode = 0;
        game->hide_game2d_flag = 0;
        game_InitRecord(game);
        game->game_play_time = 0;
        game->rply_fixed_cam_idx = 0;
        game->wink_cnt = -1;
        game->wink_timer = RANDOM() % 25 + 7;
        game->hide_mentality_flag = 0;
        game_InitAdvice(game);

        game->cs_alg_no = RANDOM() % 8;
        game->scene_change = 0;
        game->cam_idx_in_game = 0;
        if (game->game_mode != 1 || game->round_no == 0) {
            game->drw_init_stat = 1;
        } else {
            game->drw_init_stat = 2;
        }
        game->stat++;
    } else {
        game_DrwInit(game);
        if (game->drw_init_stat == 5) {
            game_SndInit(game);
            game_PlayBgm(game, 1);
            game->next_phase = 21;
        }
    }
}

/*
================
game_PhaseInitSet
================
*/
void game_PhaseInitSet(Game *game)
{
    int cur_set;    // unused in the original as well: the debug info lists it and the stack frame has room for it

    game->disp = 0;
    if (game->tie_break_first_server >= 0) {
        game->score.server = game->tie_break_first_server;
        game->tie_break_first_server = -1;
    }
    Score_InitSet(&game->score);
    game_ConcentrationBalance(game, 0.5f);
    game->next_phase = 22;
}

/*
================
game_PhaseInitGame

Starts a game, and says how many games each side has won
================
*/
void game_PhaseInitGame(Game *game)
{
    int cur_set;    // unused in the original as well: the debug info lists it and the stack frame has room for it

    game->disp = 0;
    Score_InitGame(&game->score);
    game_ConcentrationBalance(game, 0.8f);
    if (game->score.tie_break && game->score.set_compo) {
        game->tie_break_first_server = game->score.server;
    }
    game->next_phase = 23;
    game_NrtGameStart(game);
}

/*
================
game_PhaseInitPoint

Starts a point: the score, server and returner, and the players' ends. In training the singles match against the coach is
set up anew
================
*/
void game_PhaseInitPoint(Game *game)
{
    int i;

    game->disp = 0;
    game->advice.no = -1;
    if (game->game_mode == 0) {
        game_InitTrainingModeWork(game);
    }
    Score_InitPoint(&game->score);
    game_SetServerAndReturner(game);
    game_InitAto(game);

    for (i = 0; i < game->plyr_num; i++) {
        if (game->change_end) {
            game->plyr[i].end ^= 1;
        }
        PLYR_CheckPosition(&game->plyr[i]);
        game_SetPointConcentration(game, i);
    }
    game_InitSkillShotCnt(game);

    game->change_end = 0;
    TSK_FuncDel(game_SprTskDispServiceSpeed);
    game_NrtBeforeServe(game, 0);
    game_SndStopEnv2(game, 0);

    game->next_phase = 24;
}

/*
================
game_PhaseInitService

Puts the players and the ball in their places for a service, the second one included
================
*/
void game_PhaseInitService(Game *game)
{
    PANM *panm;
    int i;
    int j;    // unused in the original as well: the debug info lists it and the stack frame has room for it

    for (i = 0; i < game->plyr_num; i++) {
        PLYR_Init2(&game->plyr[i]);
        if (game->game_mode == 0) {
            game_InitTrainingPlyrPos(game);
        }
        game->plyr_1st_volley_flag[i] = 0;
        panm = &game->panm[i];
        PANM_StopAll(panm);
        panm->rot.cur = panm->rot.end = 0.0f;
        PANM_SetPosition(panm);
        game_DrwPlayerPreProc(game, i);
        game->anm_stop[i] = 0;
    }
    game_CamSetCurIdx(game, 2);
    game->cur_calg->next_alg_no = -2;
    for (i = 0; i < game->plyr_num; i++) {
        game->ai_info[i].alg_no = -1;
    }
    game->ball.stat = 0;
    game->ball.bound_cnt = 0;
    game->ball.time = 0;
    game->ball.let = 0;
    game->ball.grav_k = 1.0f;
    game->mark_wait = 0;
    game->turn = game->plyr[game->score.server].team;
    game->shot_cnt = 0;
    game->net_vibraion = 0;
    game->net_vib_timer = 0;
    game->is_replay = 0;
    game_SetBallInHand(game);
    game_SetDispMarkTsk(game);
    game->gauge_efct_timer = 0;
    game->inchiki_ball_timer = 0;
    game->last_shot_param = NULL;
    game->advice.enable_sw = 0;
    game->hikari_timer = 0;
    game->sv_spdup_cnt = 0;
    game->powerful_shot = 0;
    game->disp = 0;
    for (i = 0; i < game->plyr_num; i++) {
        game->anm_stop[i] = 0;
    }
    if (game->score.second_service) {
        game->gauge_efct_mode = 5;
    } else {
        game->gauge_efct_mode = 0;
    }
    if (!game->intro_vs_mode) {
        game->next_phase = 25;
    } else {
        game->next_phase = 26;
    }
}

/*
================
game_PhaseIntroVs

What comes before the first service of a match: in training the menu of the levels (stat 1 and 2), otherwise the presentation
of the players (10)
================
*/
void game_PhaseIntroVs(Game *game)
{
    static int cnt = 0;    // not used

    switch (game->stat) {
    case 0:
        if (game->game_mode == 0) {
            game->cur_calg->next_alg_no = 0;
            game->stat = 1;
        } else {
            TSK_Set(1, game_SprTskDispIntroVs)->ptr = game;
            game_CamSetCurIdx(game, 2);
            game->cur_calg->next_alg_no = 13;
            game->stat = 10;
        }
        game->disp = 1;
        break;
    case 1:
        if (game->timer >= 121) {
            TSK_Set(1, game_SprTskDispTraining)->ptr = game;
            game->timer = 0;
            game->stat++;
        }
        break;
    case 2:
        if (TSK_FuncSearch(game_SprTskDispTraining, 0)) {
            if (IPT_menu_pad->btn_r & 0x48000) {
                if (game->trng_level > 0) {
                    game->trng_level--;
                    game_SndPlaySystem(game, 1);
                }
            } else if (IPT_menu_pad->btn_r & 0x82000) {
                if (game->trng_level < 29) {
                    game->trng_level++;
                    game_SndPlaySystem(game, 1);
                }
            } else if (IPT_menu_pad->btn_e & 0x820) {
                TSK_FuncDel(game_SprTskDispTraining);
                game_InitTarget(game);
                game_SndPlaySystem(game, 0);
                game->phase_after_exit = 26;
            } else if (IPT_menu_pad->btn_e & 0x40) {
                TSK_FuncDel(game_SprTskDispTraining);
                game_SndPlaySystem(game, 2);
                game->phase_after_exit = 33;
            }
        } else {
            game->intro_vs_mode = 1;
            game->scene_change = 1;
            game->next_phase = game->phase_after_exit;
        }
        break;
    case 10:
        if (game->timer >= 121) {
            if (TSK_FuncSearch(game_SprTskDispIntroVs, 0)) {
                if (IPT_menu_pad->btn_e & 0x820) {
                    if (game->demo_flag) {
                        game_SndPlaySystem(game, 0);
                        game->demo_timer = 10;
                    }
                    TSK_FuncDel(game_SprTskDispIntroVs);
                }
            } else {
                game->intro_vs_mode = 1;
                game->scene_change = 1;
                game->next_phase = 26;
            }
        }
        break;
    }
}

/*
================
game_PhaseInGame

One frame of a rally
================
*/
void game_PhaseInGame(Game *game)
{
    int i;
    int j;
    int shot;
    PLYR *plyr;
    PLYR *opp;    // unused in the original as well: the debug info lists it and the stack frame has room for it

    if (game->stat == 0) {
        RwResourcesEmptyArena();
        game->rally_time = 0;
        game_CamSetCurIdx(game, game->cam_idx_in_game);
        game->cur_calg->mode = 0;
        if (game->is_singles && game->vs_com_flag && game->plyr[game->score.server].end == 0
                && game->cam_idx_in_game == 0) {
            game->cur_calg->next_alg_no = 7;
        }
        TSK_FuncDel(game_SprTskDispSituation);
        game_InitRplyEvent(game);
        if (game->demo_flag) {
            if (game->demo_timer < 30) {
                game->demo_timer = 30;
            }
        }

        game->disp = 1;
        game->stat++;
    }
    game_ChgCamera(game);
    game_ManipulateDbgLight(game);
    if (game_PauseMenuExec(game)) {
        game_AnmChangeIndex(game);
    } else {
        if (game->inchiki_ball_timer > 0) {
            BALL_Move(game->antcp_ball, 0.0f, 1);
            game->inchiki_ball_timer--;
            game_CheckPause(game);
            if (game->pause_mode < 0) {
                game->pause_mode = 0;
            }
            return;
        }
        if (!ball_stop) {
            game->old_ball = game->ball;
            if (game->game_mode == 0) {
                game_TrainingExec(game);
            } else if (game->ball.stat == 1) {
                game_BallBounce(game);
            } else {
                BALL_Move(&game->ball, 0.0f, 1);
                if (game->ball.net) {
                    game->net_vibraion = 1;
                    game->net_vib_timer = 3;
                }
            }
        }
        shot = 0;
        for (i = 0; i < game->plyr_num; i++) {
            game->plyr[i].is_turn = game->turn == game->plyr[i].team;
            game_SetConcentration(game, i);
            game_ChkForeSgn(game, i);
        }
        game_SetGamePad(game);
        for (i = 0; i < game->plyr_num; i++) {
            plyr = &game->plyr[i];
            if (plyr->is_cpu) {
                if (game->game_mode == 0) {
                    game_TrainingAi(game);
                } else {
                    Ai_Exec(&game->ai_info[i]);
                }
                game_CpuExec(game, i);
            } else {
                // nothing under this test in the release
            }

            if (game->rally_time >= 16) {
                game_MovePlayer(game, i, &game->pad[i]);
                game_ChkCharge(game, i, &game->pad[i]);
            }
            game_ChkLock(game, i);
            game_LockAdjust(game, i);
            shot |= game_Shot(game, i);
            if (game->score.server == i) {
                if (game->ball.stat == 0) {
                    game_SetBallInHand(game);
                    if (plyr->stat == 1) {
                        game_TossUp(game, plyr);
                    }
                    continue;
                }
                if (game->ball.stat == 2 && !plyr->is_cpu) {
                    if (game->pad[i].btn_e & 0x200) {
                        game->sv_spdup_cnt++;
                    }
                }
            }
        }
        if (shot) {
            game->shot_cnt++;
            if (game->game_mode == 0) {
                game->trng_ball[game->trng_tgt_no] = game->ball;
            }
        }
        game_GenSmk(game);
        if (game->ball.pre_bound_cnt != game->ball.bound_cnt && game->ball.bound_cnt < 4) {
            if (game->ball.bound_cnt == 1) {
                game_FirstBoundProc(game);
            } else if (game->ball.bound_cnt == 2) {
                if (fabsf(game->ball.p.z) < 6.4f) {
                    game->last_drop_time = game->rally_time;
                    game->last_drop_p = game->ball.p;
                }
            }
            if (game->game_mode && !game->ball.wall_reflect) {
                game_SndPlayBound(game, &game->ball);
            }
        }
        game_SndPlayHit(game);
        game_SndPlaySpike(game);
        game_SndExec();
        if (game->game_mode) {
            if (fabsf(game->ball.p.z) > 25.0f
                    || (game->ball.bound_cnt >= 3 && game->ball.time > game->ball.drop2_time + 30)) {
                game_PointProc(game);
            }
        }
        game_SetAto(game);

        game->rally_time++;
        if (game->mark_wait > 0) {
            game->mark_wait--;
        }
        game_CheckPause(game);
        if (game->pause_mode < 0) {
            game->pause_mode = 0;
        }
        game->game_play_time++;
        if (game->demo_flag) {
            if (IPT_menu_pad->btn & 0x820) {
                game_SndPlaySystem(game, 0);
                game->demo_timer = 0;
            }
            if (game->demo_timer <= 0) {
                game->next_phase = 33;
            }
        }
        if (game->net_vibraion) {
            if (--game->net_vib_timer <= 0) {
                game->net_vibraion = 0;
                game->net_vib_timer = 0;
            }
        }

        j = MAX(1, game->plyr_num - game->cpu_num);
        for (i = 0; i < j; i++) {
            if ((IPT_pad[i].btn & 0xC) == 12 && (IPT_pad[i].btn_e & 0xC)) {
                game->hide_mentality_flag ^= 1;
                break;
            }
        }
    }
}

/*
================
game_PhaseReplay

The replay after a point, or the demo. A point that ended with an error is only shown if it was close: 3% further in, the ball
would have been good
================
*/
void game_PhaseReplay(Game *game)
{
    BOOL end_flag;
    int i;
    int j;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int t;    // unused as well
    int cur;
    int end_time;
    int last_event;
    static BOOL term;

    if (game->stat == 0) {
        game->rally_time_rec = game->rally_time;
        game_SetDispSituationTsk(game, 5);
        game_InitAto(game);
        if (game_PrepareRplyEvent(game) < 0) {
            game->next_phase = game->phase_after_replay;
            return;
        }

        if (game->rply_event_mode != 2) {
            MAIN_SetFPS(30);
        }
        game_CamSetCurIdx(game, 2);
        game->after_play = 1;
        term = 0;
        game->stat++;
    }

    game_ChgCamera(game);
    if (game_PauseMenuExec(game)) {
        game_AnmChangeIndex(game);
    } else {
        end_flag = 0;
        cur = game->rply_event_idx;
        last_event = 3;
        i = game->rply_event[last_event].plyr_no;
        if (game->plyr[i].team != game->get_team && game->rply_event_num >= 3) {
            game->rply_event[last_event - 1].end = game->rply_event[last_event].end;
            last_event--;
        }
        if (game->rply_event_mode == 3) {
            end_time = 9999;
            if (game->rally_time >= game->rply_event[last_event].end || game->rally_time >= game->rally_time_rec) {
                game->rply_anm_cur = game->rply_event[0].rply_top;
                game->rally_time = game->rply_event[0].start;
                game->timer = 0;
            }
        } else if (game->rply_event_mode == 2) {
            end_time = game->rply_event[last_event].end;

            if (game->rally_time >= end_time) {
                end_flag = 1;
            } else if (game->rally_time == game->rply_event[last_event].start) {
                game->rply_event_idx = last_event;
                game->rply_anm_cur = game->rply_event[last_event].rply_top;
                game->rply_plyr_no = game->rply_event[last_event].plyr_no;
                if (game->plyr[game->rply_plyr_no].team == game->get_team) {
                    switch (RANDOM() % 4) {
                    case 0:
                        i = 6;
                        break;
                    case 1:
                        i = -2;
                        break;
                    case 2:
                        i = 15;
                        game->rply_event[last_event].end -= 10;
                        break;
                    default:
                        i = 11;
                        game->rply_event[last_event].end -= 10;
                    }
                    if (game->calg[2].alg_no != 14 || i != -2) {
                        game->calg[2].next_alg_no = i;
                    }
                } else {
                    game->calg[2].next_alg_no = 1;
                }
                MAIN_SetFPS(30);
                game->rally_time = game->rply_event[last_event].start;
            }
        } else if (game->rply_event_mode == 0) {
            end_time = game->rply_event[cur].end;
            if (game->rally_time >= end_time) {
                if (++cur > last_event) {
                    end_flag = 1;
                } else {
                    game->rply_anm_cur = game->rply_event[cur].rply_top;
                    game->rply_plyr_no = game->rply_event[cur].plyr_no;
                    game->cur_calg->mode = 0;
                    game->rally_time = game->rply_event[cur].start;
                    game->rply_event_idx = cur;
                    if (game->rply_event_idx == last_event) {
                        game->calg[2].next_alg_no = 11;
                    }
                }
            }
        } else if (game->rply_event_mode == 1) {
            end_time = game->rply_event[last_event].end;
            if (game->rally_time >= end_time) {
                end_flag = 1;
            }
        }
        if (game->demo_flag) {
            if (IPT_menu_pad->btn & 0x820) {
                game_SndPlaySystem(game, 0);
                game->demo_timer = 10;
                end_flag = 1;
            }
        }
        if (term) {
            end_flag = 1;
        } else if (!end_flag) {
            if (game_ChkRplyCancelByBtn(game)) {
                TSK_FuncDel(game_SprTskDispPoint);
                term = 1;
                if (game->score_result != 3) {
                    // nothing under this test in the release
                }
            } else if (game->rally_time == end_time - 1) {
                // nothing under this test in the release
            }
        }

        if (end_flag) {
            TSK_FuncDel(game_SprTskDispSituation);
            TSK_FuncDel(game_SprTskDispPoint);
            TSK_FuncDel(game_SprTskDispGameCount);
            TSK_FuncDel(game_SprTskDispServiceSpeed);
            game->next_phase = 28;
            for (i = 0; i < game->plyr_num; i++) {
                game->panm[i].rot.cur = game->panm[i].rot.end = 0.0f;
            }
        } else {
            game_CheckPause(game);
            game->rally_time++;
        }

        if (game->pause_mode < 0) {
            game->pause_mode = 0;
        }
        game->game_play_time++;
    }
}

/*
================
game_PhaseEmotion

The joy or grief of the players after the point. rply_plyr_no is the one whom the camera shows
================
*/
void game_PhaseEmotion(Game *game)
{
    BOOL end_flag;
    int i;
    int j;
    int pad_disable_time;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    PLYR *plyr;    // unused as well
    MagVec v;    // unused as well

    if (game->stat == 0) {
        MAIN_SetFPS(30);
        game_SetEmotionPlyrNo(game);
        for (i = 0; i < game->plyr_num; i++) {
            PANM_StopAll(&game->panm[i]);
            game_SetEmotionAnim(game, i);
            game->anm_stop[i] = 0;
        }

        game_SetEmotionCalg(game);

        if (game->cur_calg->next_alg_no == 5) {
            for (i = 0; i < game->plyr_num; i++) {
                game->plyr[i].p.x = (&game->plyr[i])->end == 0 ? 1.0f : -1.0f;
                game->plyr[i].p.z = (&game->plyr[i])->end == 0 ? 7.0f : -7.0f;
            }
        } else if (game->cur_calg->next_alg_no == 31 || game->cur_calg->next_alg_no == 38) {
            plyr = &game->plyr[game->rply_plyr_no];
            PLYR_Init2(plyr);

            plyr = plyr->opp_plyr;
            plyr->p.z = 1000.0f;
        } else if (game->cur_calg->next_alg_no == 32 || game->cur_calg->next_alg_no == 37) {
            plyr = &game->plyr[game->rply_plyr_no];
            plyr->p.x = -(CORT_GetCourtWidth() * 0.5f + 1.0f);
            plyr->p.z = -4.0f;
            if (plyr->end) {
                plyr->p.x *= -1.0f;
                plyr->p.z *= -1.0f;
            }

            plyr = plyr->opp_plyr;
            plyr->p.z = 1000.0f;
        } else {
            for (i = 0; i < game->plyr_num; i++) {
                game->plyr[i].p.x = MIN(5.0f, MAX(-5.0f, game->plyr[i].p.x));
                if (fabsf(game->plyr[i].p.z) < 7.0f) {
                    game->plyr[i].p.z = (&game->plyr[i])->end == 0 ? 7.0f : -7.0f;
                } else if (fabsf(game->plyr[i].p.z) > 13.0f) {
                    game->plyr[i].p.z = (&game->plyr[i])->end == 0 ? 13.0f : -13.0f;
                }
            }
        }

        if (!game->is_singles) {
            plyr = &game->plyr[game->rply_plyr_no];
            for (i = 0; i < 2; i++) {
                if (Magvec_GetDistanceXZ(&plyr->p, &plyr->pair->p) < 2.0f) {
                    RwV3dSub(&v, &plyr->pair->p, &plyr->p);
                    Magvec_ResizeVector(&v, &v, 2.0f);
                    RwV3dSub(&plyr->pair->p, &plyr->p, &v);
                }
                plyr = &game->plyr[(plyr->team ^ 1) * 2];
            }
        }
        for (i = 0; i < game->plyr_num; i++) {
            PANM_SetRotation(&game->panm[i], 0.0f, 1);
            PANM_SetPosition(&game->panm[i]);
            game_DrwPlayerPreProc(game, i);
        }

        if (game_IsEmtUseBall(game)) {
            game->emotion_ball_stat = 1;
        } else {
            game->emotion_ball_stat = 0;
        }
        game->after_play = 1;
        game->stat++;
    } else {
        if (game->stat == 1) {
            game_NrtEmotion(game, game->rply_plyr_no);
            game->stat++;
        }
        game_MoveEmotionBall(game);
        game_ChgCamera(game);
        if (game_PauseMenuExec(game)) {
            game_AnmChangeIndex(game);
            return;
        }

        for (i = 0; i < game->plyr_num; i++) {
            if (game->timer >= game->emotion_anm_stop_time[i]) {
                game->anm_stop[i] = 2;
            }
        }
        if (game->anm_stop[game->rply_plyr_no] == 2) {
            game_WinkTerm(game);
        } else {
            game_WinkExec(game);
        }
        end_flag = 0;
        if (game->score_result == 3) {
            if (game->timer >= 121) {
                end_flag = TRUE;
            }
        } else if (game->score_result == 0) {
            if (game->timer >= game->emotion_anm_stop_time[game->rply_plyr_no]) {
                end_flag = TRUE;
            }
        } else {
            if (game->timer >= 91) {
                end_flag = 1;
            }
        }
        if (game->demo_flag) {
            if (IPT_menu_pad->btn & 0x820) {
                game_SndPlaySystem(game, 0);
                game->demo_timer = 10;
                end_flag = 1;
            }
        }
        if (!end_flag) {
            if (game_ChkRplyCancelByBtn(game)) {
                end_flag = TRUE;
            }
        }

        if (end_flag) {
            game_DelTimerSprTsk(game);
            game_WinkTerm(game);
            if (game->game_mode == 0) {
                if (game->trng_hit_num == game->trng_tgt_num) {
                    if (game->trng_level < 29) {
                        game->trng_level++;
                    }
                }
                game->intro_vs_mode = 0;
                game->next_phase = 23;
            } else {
                game->next_phase = game->phase_after_replay;
            }
            if (game->score_result != 3) {
                for (j = 0; j < game->plyr_num; j++) {
                    if (game->anm_stop[j] == 0) {
                        game->anm_stop[j] = 1;
                    }
                }
                game->scene_change = 1;
            }
            MAIN_SetFPS(60);
        } else {
            game_CheckPause(game);
        }
        if (game->pause_mode < 0) {
            game->pause_mode = 0;
        }
    }
    game->game_play_time++;
}

/*
================
game_PhaseResult

The table after the match. In the arcade mode the growth follows, otherwise the title
================
*/
void game_PhaseResult(Game *game)
{
    int i;

    MEM_SetType2(32);
    switch (game->stat) {
    case 0:
        RwResourcesEmptyArena();
        if (game->timer >= 6) {
            game->stat++;
        }
        break;
    case 1:
        game->disp = 0;
        game_DrwTermDispTsk(game);
        game->after_play = 1;
        for (i = 0; i < game->plyr_num; i++) {
            game->anm_stop[i] = 2;
        }
        game_StopBgm(game);
        if (game->game_mode == 1) {
            if (game->get_team || game->round_no + 1 >= 6) {
                game_DrwTermExbition(game);
            } else {
                game_DrwTermArcadeContinue(game);
            }
        } else {
            game_DrwTermExbition(game);
        }

        RwResourcesEmptyArena();

        game_StartReadMenuMrgFile(game, 2);
        game->stat++;
        break;
    case 2:
        if (game_GetMrgFileAdr(game, 3)) {
            i = game->is_singles ? 3 : 4;
            game_InitLayobjMenu(game, i);
            game_SprInitGmRslt(game);
            game->disp = 1;
            game->stat++;
        }
        break;
    case 3:
        if (game->enter_timer++ >= 20) {
            Layobj_SetModeAll(1, 0);
            game->stat++;
        }
        break;
    case 4:
        RwResourcesEmptyArena();

        if (IPT_pad[0].btn_e & 0x820) {
            game_SndPlaySystem(game, 0);
            Layobj_SetModeAll(1, 0);
            Layobj_SetModeAll(3, 0);
            game->stat++;
        }
        break;
    case 5:
        if (game->exit_timer++ >= 41) {
            i = game->is_singles ? 3 : 4;
            game_TermLayobjMenu(game, i);
            if (game->game_mode == 1) {
                game->disp = 0;
                game->next_phase = 30;
            } else {
                game->exit_timer = 0;
                game->stat++;
            }
        }
        break;
    case 6:
        RwResourcesEmptyArena();
        if (game->exit_timer++ >= 6) {
            game_DrwTerm(game);

            game->drw_init_stat = 0;
            game->next_phase = 1;
        }
        break;
    }
    MEM_ReturnType2();
}

/*
================
game_PhaseGrowth

After a match of the arcade mode: raises the skills of a growing player and shows it. When the run is over (a match lost, or
six rounds) the player is kept in plyr_save_buf and saved to the memory card. Then comes the next match, the game over or the
ending
================
*/
void game_PhaseGrowth(Game *game)
{
    int i;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int j;    // unused as well
    int min;    // unused as well
    int ret;    // unused as well
    static BOOL growth_end;

    MEM_SetType2(33);
    switch (game->stat) {
    case 0:
        if (!game->plyr[0].save.growing) {
            game->stat = 99;
        } else {
            game_StartReadMenuMrgFile(game, 2);

            game_SetGrowthInfo(game, 1);
            game_SkillUp(game, game->plyr);
            game_SetGrowthInfo(game, 2);
            game->stat++;
        }
        break;
    case 1:
        if (game_GetMrgFileAdr(game, 2)) {
            game_LoadGrowthBg(game);
            game_InitLayobjMenu(game, 2);
            game_SprInitGrowth(game);
            game->disp = 1;
            game->stat++;
        }
        break;
    case 2:
        if (game->timer >= 31) {
            if ((game->get_team || game->round_no >= 5) && game->plyr[0].save.growing) {
                growth_end = 1;
                game->stat++;
            } else {
                growth_end = 0;
                game->stat = 4;
            }
        }
        break;
    case 3:
        game_MakePowDistTbl(game, game->plyr);
        game->plyr[0].save.growing = 0;

        for (i = 0; i < 4; i++) {
            if (game->plyr_save_buf[i].type < 0) {
                break;
            }
        }
        if (i >= 4) {
            j = min = -1;
            for (i = 0; i < 4; i++) {
                if (min < 0 || game->save_seq_no_rec[i] < min) {
                    min = game->save_seq_no_rec[i];
                    j = i;
                }
            }
            if (j >= 4) {
                i = 0;
            } else {
                i = j;
            }
        }
        game->plyr_save_buf[i] = game->plyr[0].save;
        game->save_seq_no_rec[i] = game->save_seq_no++;
        game->stat++;
        break;
    case 4:
        RwResourcesEmptyArena();
        if (IPT_pad[0].btn_e & 0x820) {
            game_SndPlaySystem(game, 0);
            if (growth_end) {
                game->stat++;
            } else {
                if (game->plyr[0].save.growing) {
                    game->make_pow_tbl_sw = 1;
                }
                game->stat = 8;
            }
        }
        break;
    case 5:
        game_McInitDisp(game);
        Memcard_SetMode(4);
        MemCardSetAddress(&game->plyr[0].save);
        MemCardSetLength(5572);
        game->mc.focus = 0;
        game->mc.rno[0] = 0;
        game->stat++;
        break;
    case 6:
        ret = game_MemCardMain(game, 0);
        FlushCache(0);
        if (ret < 0) {
            game->stat++;
            printf("ret = %d\n", ret);
        } else if (ret > 0) {
            game->stat++;
            printf("ret = %d\n", ret);
        }
        break;
    case 7:
        game_McTermDisp(game);
        game->stat = 8;
        break;
    case 8:
        Layobj_SetModeAll(1, 0);
        Layobj_SetModeAll(3, 0);
        game->stat++;
        break;
    case 9:
        if (game->exit_timer++ >= 31) {
            game_TermLayobjMenu(game, 3);
            game_DestroyGrowthBg(game);
            game->disp = 0;
            game->stat = 99;
        }
        break;
    case 99:
        if (game->get_team == 0 && ++game->round_no < 6) {
            RwResourcesEmptyArena();
            game->intro_vs_mode = 0;
            game->next_phase = 20;
        } else {
            if (game->get_team) {
                game->next_phase = 31;
            } else {
                game->next_phase = 32;
            }
        }
        break;
    }
    MEM_ReturnType2();
}

/*
================
game_PhaseGameover
================
*/
void game_PhaseGameover(Game *game)
{
    static char fn[64];
    int ret;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    RwTexture *tex;
    void *mrg;

    MEM_SetType2(34);
    switch (game->stat) {
    case 0:
        game_StartReadMenuMrgFile(game, 13);
        game->stat++;
        break;
    case 1:
        if (game_GetMrgFileAdr(game, 24)) {
            MEM_SetType2(34);
            mrg = game_GetMrgFileAdr(game, 24);
            Cdrom_SetMrgFileAdr(mrg);
            tex = UTL_PreLoadTim2Tex("cdrom0:/", "go_00_01", 0, 0.0f, 1);
            Spr_SetSprite(tex->raster, "go_00_01");
            tex = UTL_PreLoadTim2Tex("cdrom0:/", "go_00_02", 0, 0.0f, 1);
            Spr_SetSprite(tex->raster, "go_00_02");
            tex = UTL_PreLoadTim2Tex("cdrom0:/", "gameover", 0, 0.0f, 1);
            Spr_SetSprite(tex->raster, "gameover");
            Layobj_InitData(UTL_GetMrgPtr(mrg, 0));
            Layobj_SetModeAll(1, 0);
            Layobj_SetModeAll(2, 0);
            Cdrom_ReleaseMrgFile2();
            game->disp = 1;
            game->stat++;
        }
        break;
    case 2:
        if (game->enter_timer++ >= 61) {
            game->timer = 0;
            game->stat = 99;
        }
        break;
    case 99:
        // BUG: stat counts on outside the test, so the 301 frames are not waited for and mode 3 is never set
        if (game->timer >= 301) {
            Layobj_SetModeAll(3, 0);
        }
        game->stat++;
        break;
    case 100:
        if (game->exit_timer++ >= 121) {
            game->timer = 0;
            game->stat++;
        }
        break;
    case 101:
        RwResourcesEmptyArena();
        if (game->timer >= 6) {
            game->disp = 0;
            Layobj_TermData();
            Spr_Delete(Spr_GetSprInfoByName("gameover"));
            Spr_Delete(Spr_GetSprInfoByName("go_00_02"));
            Spr_Delete(Spr_GetSprInfoByName("go_00_01"));
            UTL_ReleasePreLoadTexOne("gameover");
            UTL_ReleasePreLoadTexOne("go_00_02");
            UTL_ReleasePreLoadTexOne("go_00_01");
            RwResourcesEmptyArena();
            game_DrwTerm(game);

            game->drw_init_stat = 0;
            game->next_phase = 1;
        }
        break;
    }
    MEM_ReturnType2();
}

/*
================
game_PhaseEnding

The ending of the arcade mode: after 480 frames 15 pictures with their texts, each in two halves, 420 frames each. The last
one stays until frame 7901
================
*/
void game_PhaseEnding(Game *game)
{
    int ret;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int i;
    int j;
    int n;    // unused as well
    RwTexture *tex;    // unused as well
    RwRaster *ras;
    void *d;
    void *s;
    unsigned char *d8;
    unsigned char *s8;
    TIM2_PICTUREHEADER *ph;
    char str[32];

    MEM_SetType2(35);
    switch (game->stat) {
    case 0:
        Cdrom_ReadMrgFile("cdrom0:/gameover/ending.mrg", 0x100000);
        game_InitEndingSpr(game);
        Layobj_InitData(Cdrom_GetMrgFilePtr(0));
        Layobj_SetModeAll(2, 0);
        Cdrom_ReleaseMrgFile();
        game->disp = 1;
        sprintf(str, "\\GAMEOVER\\END%02d.MRG;1", game->plyr[0].save.face);
        game_CdFopen(str);
        game->mrg_file = MEM_Alloc(579584);
        game_CdFread(game->mrg_file, 283);
        Cdrom_SetMrgFileAdr(game->mrg_file);
        for (i = 0; i < 4; i++) {
            sprintf(str, "%02d_00_%c%d", game->plyr[0].save.face, "ab"[i / 2], (i & 1) + 1);
            game->end_bg_tex[i] = UTL_LoadTim2Tex("", str, 0, 0.0f, 1);
            game->end_bg_spr[i] = Spr_SetSprite(game->end_bg_tex[i]->raster, str);
        }
        game->round_no = 0;
        game_PlayBgm(game, 3);
        game->stat++;
        break;
    case 1:
        if (game->timer < 480) {
            game->enter_timer = 0;
        } else {
            game->enter_timer++;
        }
        if (game->enter_timer >= 420 && game->round_no < 14) {
            game_CdFread(game->mrg_file, 283);
            RwResourcesEmptyArena();
            for (i = 0; i < 4; i++) {
                ras = game->end_bg_spr[i]->raster;
                d = RwRasterLock(ras, 0, rwRASTERLOCKWRITE | rwRASTERLOCKREAD);
                ph = Tim2GetPictureHeader(Cdrom_GetMrgFilePtr(i), 0);
                s = Tim2GetImage(ph, 0);
                memcpy(d, s, ras->height * ras->stride);
                RwRasterUnlock(ras);
                d = RwRasterLockPalette(ras, rwRASTERLOCKWRITE | rwRASTERLOCKREAD);
                s = Tim2GetClut(ph);
                d8 = d;
                s8 = s;
                for (j = 0; j < 256; j++) {
                    d8[0] = s8[0];
                    d8[1] = s8[1];
                    d8[2] = s8[2];
                    d8[3] = s8[3] >> 1;    // the hardware's alpha goes up to 128
                    d8 += 4;
                    s8 += 4;
                }
                RwRasterUnlockPalette(ras);
            }
            RwResourcesEmptyArena();
            game->round_no++;
            game->enter_timer = 0;
        }
        if (game->timer >= 7901) {
            game->timer = 0;
            game->stat = 99;
        }
        break;
    case 99:
        if (game->timer >= 61) {
            game->timer = 0;
            game->stat++;
        }
        break;
    case 100:
        RwResourcesEmptyArena();
        if (game->timer >= 6) {
            game->disp = 0;
            Layobj_TermData();
            Cdrom_ReleaseMrgFile2();
            MEM_Free(game->mrg_file);
            game->mrg_file = NULL;
            for (i = 0; i < 4; i++) {
                RwRasterDestroy(game->end_bg_spr[i]->raster);
                Spr_Delete(game->end_bg_spr[i]);
                game->end_bg_spr[i] = NULL;
                RwTextureDestroy(game->end_bg_tex[i]);
                game->end_bg_tex[i] = NULL;
            }
            game_TermEndingSpr(game);
            RwResourcesEmptyArena();
            game_DrwTerm(game);

            game->drw_init_stat = 0;
            game->next_phase = 1;
        }
        break;
    }
    MEM_ReturnType2();
}

/*
================
game_PhaseAbortGame

Leaves a match for the main menu, or the demo for the title
================
*/
void game_PhaseAbortGame(Game *game)
{
    switch (game->stat) {
    case 0:
        game->pause_mode = 0;
        game->inchiki_ball_timer = 0;
        MAIN_SetFPS(60);
        game_SndClear(game);
        game_StopBgm(game);
        game->stat++;
        break;
    case 1:
        RwResourcesEmptyArena();
        if (game->timer >= 6) {
            game->disp = 0;
            game_DrwTermDispTsk(game);
            game_DrwTermExbition(game);
            game_DrwTerm(game);
            game->stat++;
        }
        break;
    case 2:
        if (!game->demo_flag) {
            game->to_modeslct = 1;
        } else {
            game->demo_flag = 0;
        }
        RwResourcesEmptyArena();
        printf("--- Phase Abort Game Exit ---\n");
        game_DispMemInfo();
        game->next_phase = 1;
        break;
    }
}

/*
================
game_PhaseTerm
================
*/
void game_PhaseTerm(Game *game)
{
}

/*
================
game_PhaseExit

Ends the game: GAME_Exec returns 1
================
*/
void game_PhaseExit(Game *game)
{
    game->phase = -1;
}

/*
================
GAME_Exec

Runs one frame: the phase, the animation, the cameras and the drawing. Then changes to next_phase, if there is one. init_flag
is 0 in the first call. Returns 0 as long as the game goes on
================
*/
int GAME_Exec(int *init_flag)
{
    Game *game;
    int i;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int j;
    int plyr_no;    // unused as well
    char str[16];    // unused as well
    static GameModeFunc *game_func_tbl[36] = {
        game_PhaseInit, game_PhaseDrwInit, game_PhaseChkMemCard, game_PhaseTitle, game_PhaseMovie,
        game_PhaseModeSlct, game_PhaseGameformSlct, game_PhaseVsSlct, game_PhaseSetSlct, game_PhaseCourtSlct,
        game_PhaseCharaSlct, game_PhaseOption, game_PhaseNameEntry, game_PhasePltpDMS, game_PhaseQandA,
        game_PhasePlyrTypeSlct, game_PhaseStyleSlct, game_PhaseNtnltySlct, game_PhaseFormSlct, game_PhaseInitDemo,
        game_PhaseInitMatch, game_PhaseInitSet, game_PhaseInitGame, game_PhaseInitPoint, game_PhaseInitService,
        game_PhaseIntroVs, game_PhaseInGame, game_PhaseReplay, game_PhaseEmotion, game_PhaseResult,
        game_PhaseGrowth, game_PhaseGameover, game_PhaseEnding, game_PhaseAbortGame, game_PhaseTerm,
        game_PhaseExit
    };

    MEM_SetType2(0);
    game = &game_info;
    if (!*init_flag) {
        memset(game, 0, sizeof(*game));
        game_InitWork(game);
        *init_flag = 1;
    }

    Timer_Start(2);
    MEM_BackwardSearchSw(1);
    game_func_tbl[game->phase](game);
    TSK_Exec(5, 1);
    MEM_BackwardSearchSw(0);
    Timer_End(2);

    MEM_SetType2(13);
    Timer_Start(3);
    if (game->inchiki_ball_timer == 0) {
        game_AnimProc(game);
    }
    Timer_End(3);
    MEM_ReturnType2();
    if (game->drw_init_stat > 0) {
        game_CalgExec(game);
    }
    if (game->disp) {
        Timer_Start(4);
        game_DrwExec(game);
        Timer_End(4);
    }

    for (j = 0; j < game->plyr_num; j++) {
        if (game->anm_stop[j] == 1) {
            game_AnmStopAtOnce(game, j);
            game->anm_stop[j] = 0;
        }
    }

    if (!(game->pause_mode & 1) && game->inchiki_ball_timer == 0) {
        game->timer++;
    }
    if (game->demo_timer > 0) {
        game->demo_timer--;
    }
    if (game->next_phase >= 0) {
        if (game->phase == 27) {
            game_StopReplayAnim(game);
        }
        game->after_play = 0;
        game->prev_phase = game->phase;
        game->phase = game->next_phase;
        game->next_phase = -1;
        game->phase_after_exit = -1;
        game->stat = 0;
        game->timer = 0;
        game->enter_timer = game->exit_timer = 0;
    }
    if (game->phase < 0) {
        return -game->phase;
    } else {
        return 0;
    }
}
