// game_snd.c -- the sounds of a match: shots, bounces, the umpire's calls, the crowd, and the music for each occasion
//
// An effect's index is bank * 1000 + its place in the bank. dsound_se_name in dsound.c has the original names of all of
// them; the comments here leave out their common start, DSOUND_SE_. After the index come the volume, the pitch (a note,
// 60 in the middle) and the place (64 is the centre).

#include "common.h"

static int game_snd_bgm_volume_table[5] = { 0, 4095, 8191, 12287, 16383 };    // not used
static int game_snd_pitch = 60;    // of a bounce
static int game_snd_bgm_volume = 0;    // of the current music, for each step of option.bgm_vol
static int game_snd_shot_table[9][3] = {
    { 0, 1, 13 },
    { 2, 2, 2 },
    { 3, 3, 3 },
    { 4, 5, 5 },
    { 6, 13, 3 },
    { 8, 8, 8 },
    { 9, 10, 10 },
    { 11, 11, 11 },
    { 12, 12, 12 }
};
static int game_snd_bound_table[5] = { 1000, 1001, 1002, 1003, 1000 };
static int game_snd_hit_table[] = { 1005, 1006, 1007 };    // HIT_NET, HIT_POLE, HIT_FENCE
static int game_snd_judge_table[] = { 3075, 3076, 3077 };    // VOICE_B_OUT, VOICE_B_LET, VOICE_B_FAULT
static int game_snd_spike_table[5][2] = {
    { 1009, 1009 },
    { 1010, 1010 },
    { 1011, 1012 },
    { 1013, 1013 },
    { 1009, 1009 }
};
// by the points of the server and the receiver: VOICE_0_15 to VOICE_40_30, and VOICE_DUCE
static int game_snd_count_table[4][4] = {
    { -1, 3000, 3001, 3002 },
    { 3003, 3004, 3005, 3006 },
    { 3007, 3008, 3009, 3010 },
    { 3011, 3012, 3013, 3014 }
};

/*
================
game_SndInit

Chooses the reverberation for the court. In Sony's libsd type 2 is the smallest studio, and 4, for halls, the largest
================
*/
void game_SndInit(Game *game)
{
    if (game->court_type == 3) {
        sound_SetEffectParam(0, 7, 0x3FFF, 0x3FFF, 17, 75);
        sound_SetEffectParam(1, 7, 0x4FFF, 0x6FFF, 34, 80);
    } else {
        sound_SetEffectParam(0, 7, 0x3FFF, 0x3FFF, 15, 55);
        sound_SetEffectParam(1, 7, 0x3FFF, 0x5FFF, 32, 60);
    }
}

/*
================
game_SndClear
================
*/
void game_SndClear(Game *game)
{
    Sound_ClearVagRequest();
    Sound_StopSe(1017);    // ETC_HANDCLAP_BIG
    Sound_StopSe(1016);    // ETC_HANDCLAP_SMALL
}

/*
================
game_PlaySe

Plays an effect at a fixed volume and pitch, from the centre. -1 is none
================
*/
void game_PlaySe(int index)
{
    if (index == -1) {
        return;
    }

    Sound_PlaySeParam(index, 120, 60, 64);
}

/*
================
game_PlaySeParam
================
*/
void game_PlaySeParam(int index, int vel, int key, int pan)
{
    if (index == -1) {
        return;
    }

    Sound_PlaySeParam(index, vel, key, pan);
}

/*
================
game_StopSe
================
*/
void game_StopSe(int index)
{
    Sound_StopSe(index);
}

/*
================
game_PlaySeq
================
*/
void game_PlaySeq(int index)
{
    Sound_PlaySeq(index);
}

/*
================
game_StopSeq
================
*/
void game_StopSeq(int index)
{
    Sound_StopSeq(index);
}

/*
================
game_PlayStream

Does nothing. Music goes through game_PlayBgm
================
*/
void game_PlayStream(int index)
{
}

/*
================
game_StopStream
================
*/
void game_StopStream(int index)
{
}

/*
================
game_SndExec
================
*/
void game_SndExec(void)
{
    Sound_Exec();
}

/*
================
game_SndSetBgmVolume

level is that of the options, 0 to 5
================
*/
void game_SndSetBgmVolume(int level)
{
    Sound_SetStreamVolume(game_snd_bgm_volume * level);
}

/*
================
game_PlayBgm

mode: 0 the menus, 1 the match, by court, 2 a lost match of the world tour, 3 the ending, 4 victory, 5 defeat,
6 growth and rankings, 7 the title
================
*/
void game_PlayBgm(Game *game, int mode)
{
    int i;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int vol;
    int index;

    Sound_StopStream(0);
    switch (mode) {
    case 0:
        sound_SetEffectParam(0, 7, 0x3FFF, 0x3FFF, 15, 55);
        sound_SetEffectParam(1, 7, 0x3FFF, 0x5FFF, 32, 60);
        Sound_PlayStream(10, 0);
        vol = 16127;
        break;
    case 1:
        if (game->court_type == 3) {
            sound_SetEffectParam(0, 7, 0x3FFF, 0x3FFF, 17, 75);
            sound_SetEffectParam(1, 7, 0x4FFF, 0x6FFF, 34, 80);
        } else {
            sound_SetEffectParam(0, 7, 0x3FFF, 0x3FFF, 15, 55);
            sound_SetEffectParam(1, 7, 0x3FFF, 0x5FFF, 32, 60);
        }
        i = game->game_mode == 1;

        index = game->plyr[i].save.face;
        Sound_PlayStream(index, 0);
        switch (game->plyr[i].save.face) {
        case 0:
        case 1:
        case 2:
        case 3:
        case 5:
        case 6:
        case 8:
        case 9:
            vol = 14847;
            break;
        case 7:
            vol = 12799;
            break;
        case 4:
            vol = 10239;
            break;
        }
        Sound_SetStreamVolume(vol);
        break;
    case 2:
        Sound_PlayStream(11, 1);
        vol = 0x3FFF;
        break;
    case 3:
        Sound_PlayStream(12, 1);
        vol = 0x3FFF;
        break;
    }

    game_snd_bgm_volume = vol / 5;

    Sound_SetStreamVolume(game_snd_bgm_volume * game->option.bgm_vol);
}

/*
================
game_StopBgm
================
*/
void game_StopBgm(Game *game)
{
    Sound_StopStream(0);
}

/*
================
game_SndPlayShot

The sound of a stroke, by shot, spin and power. Flat strokes and volleys only get theirs when the ball is powerful
================
*/
void game_SndPlayShot(Game *game)
{
    int index;
    int level;
    int vol;

    printf(" POWER [%f] !!!!!!\n", game->plyr[game->turn].power);
    if (!(game->plyr[game->turn].power <= 0.7)) {
        level = 0;
    } else if (!(game->plyr[game->turn].power <= 0.5)) {
        level = 1;
    } else {
        level = 2;
    }

    switch (game->plyr[game->turn].ball->shot_type) {
    case 0:
        switch (game->plyr[game->turn].ball->spin_type) {
        case 0:
            index = game_snd_shot_table[0][level];
            break;
        case 1:
            index = game_snd_shot_table[2][level];
            break;
        case 2:
            index = game_snd_shot_table[1][level];
            break;
        }
        break;
    case 1:
        switch (game->plyr[game->turn].ball->spin_type) {
        case 1:
            index = game_snd_shot_table[2][level];
            break;
        default:
            index = game_snd_shot_table[4][level];
            break;
        }
        break;
    case 2:
        index = game_snd_shot_table[3][level];
        break;
    case 3:
        switch (game->plyr[game->turn].ball->spin_type) {
        case 0:
            index = game_snd_shot_table[6][level];
            break;
        case 1:
            index = game_snd_shot_table[8][level];
            break;
        case 2:
            index = game_snd_shot_table[7][level];
            break;
        }
        break;
    }
    if (game->ball.p.z > 0.0f) {
        vol = 100;
        game_PlaySeParam(index, vol, game_snd_pitch, 64);
        game_PlaySeParam(index, vol / 2, game_snd_pitch + 2, 64);
    } else {
        vol = 60;
        game_PlaySeParam(index, vol, game_snd_pitch, 64);
        game_PlaySeParam(index, vol / 2, game_snd_pitch - 2, 64);
    }
}

/*
================
game_SndPlayBound

Each further bounce is quieter, and so is one on the far side
================
*/
void game_SndPlayBound(Game *game, BALL *ball)
{
    int index;
    int vol;

    index = game_snd_bound_table[game->court_type];

    if (ball->p.z > 0.0f) {
        vol = 127 - ball->bound_cnt * 15;
    } else {
        vol = 70 - ball->bound_cnt * 15;
    }

    game_PlaySeParam(index, vol, game_snd_pitch, 64);
}

/*
================
game_SndPlaySpike

Nothing is left of it: the squeaking of the shoes, by the names in game_snd_spike_table
================
*/
void game_SndPlaySpike(Game *game)
{
    int index;
    int i;
    int delta_vel;
    float dist;
    float vel;
    static float prev_vx[4] = { 0.0f };
    static float prev_vz[4] = { 0.0f };

    return;

    for (i = 0; i < game->plyr_num; i++) {
        dist = Magvec_GetDistance(&game->plyr[i].pp, &game->plyr[i].p);
        vel = Magvec_GetSizeVector(&game->plyr[i].v);

        if ((game->plyr[i].v.x > 0.0f && prev_vx[i] < 0.0f) || (game->plyr[i].v.x < 0.0f && prev_vx[i] > 0.0f)
                || (game->plyr[i].v.z > 0.0f && prev_vz[i] < 0.0f) || (game->plyr[i].v.z < 0.0f && prev_vz[i] > 0.0f)) {
            index = game_snd_spike_table[game->court_type][0];
            delta_vel = (int) (vel / 0.12f * 127.0f);
            if (delta_vel >= 128) {
                delta_vel = 127;
            }
            if (delta_vel < 0) {
                delta_vel = 0;
            }
            game_PlaySeParam(index, delta_vel / 2, 60, 64);
        }
        prev_vx[i] = game->plyr[i].v.x;
        prev_vz[i] = game->plyr[i].v.z;
    }
}

/*
================
game_SndPlayHit

The ball in the net or against the fence. A service that touches the net and flies on is called a let
================
*/
void game_SndPlayHit(Game *game)
{
    int index = -1;

    if (game->ball.net) {
        index = game_snd_hit_table[0];
        game_PlaySe(index);
        if (game->ball.shot_type == 3 && game->ball.let && game->ball.v.z * game->ball.v0.z > 0.0f
                && game->ball.v.y > 0.0f) {
            index = 3076;    // VOICE_B_LET
            Sound_RequestDelay(NULL, 30, index, 127, 60, 64);
            if (game->court_type == 3) {
                Sound_RequestDelay(NULL, 40, index, 70, 60, 64);
                Sound_RequestDelay(NULL, 50, index, 50, 60, 64);
                Sound_RequestDelay(NULL, 60, index, 40, 60, 64);
                Sound_RequestDelay(NULL, 70, index, 30, 60, 64);
                Sound_RequestDelay(NULL, 80, index, 25, 60, 64);
                Sound_RequestDelay(NULL, 90, index, 20, 60, 64);
            } else {
                Sound_RequestDelay(NULL, 38, index, 50, 60, 64);
                Sound_RequestDelay(NULL, 46, index, 30, 60, 64);
            }
        }
    }
    if (game->ball.wall_reflect) {
        index = game_snd_hit_table[2];
        game_PlaySe(index);
    }
}

/*
================
game_SndPlaySystem
================
*/
void game_SndPlaySystem(Game *game, int system)
{
    int index;

    switch (system) {
    case 0:
        index = 2000;    // SYS_DECIDE
        break;
    case 1:
        index = 2001;    // SYS_CHOICE
        break;
    case 2:
        index = 2002;    // SYS_CANSEL
        break;
    }
    game_PlaySeParam(index, 75, 60, 64);
}

/*
================
game_SndStopEnv2
================
*/
void game_SndStopEnv2(Game *game, int pattern)
{
    game_StopSe(1017);    // ETC_HANDCLAP_BIG
}

/*
================
game_SndPlayEnv2

The applause after a point, each effect from the left and the right: 3 after a game, 2 for a winner, 1 for a ball
out or in the net, 0 for a double fault. The parameter pattern is ignored. It is quieter for a player of the computer.
1016 is ETC_HANDCLAP_SMALL, 1017 ETC_HANDCLAP_BIG
================
*/
void game_SndPlayEnv2(Game *game, int pattern)
{
    int index;
    int index2;
    int is_cpu = 0;
    int vol;
    int vol2;
    int pitch;
    int pitch2;
    int pan;
    int pan2;

    if (game->phase_after_replay == 22) {
        pattern = 3;
    } else if (game->nlt.info.fault) {
        pattern = 0;
    } else if (game->nlt.info.out || game->nlt.info.net) {
        pattern = 1;
    } else {
        pattern = 2;
    }

    if (game->plyr[game->nlt.info.plyr_no].is_cpu) {
        is_cpu = 1;
    }

    switch (pattern) {
    case 3:
        index = 1017;
        index2 = 1016;
        vol = 77;
        vol2 = 127;
        pitch = 60;
        pitch2 = 62;
        pan = 25;
        pan2 = 63;
        break;
    case 2:
        index = 1017;
        index2 = 1016;
        vol = 50;
        vol2 = 100;
        pitch = 60;
        pitch2 = 62;
        pan = 25;
        pan2 = 63;
        break;
    case 1:
        index = 1016;
        index2 = 1016;
        vol = 0;
        vol2 = 90;
        pitch = 61;
        pitch2 = 61;
        pan = 20;
        pan2 = 60;
        break;
    case 0:
        index = 1016;
        index2 = 1016;
        vol = 0;
        vol2 = 70;
        pitch = 60;
        pitch2 = 60;
        pan = 20;
        pan2 = 60;
        break;
    }
    vol = MAX(0, vol - is_cpu * 40);
    vol2 = MAX(0, vol2 - is_cpu * 20);

    pitch2 -= is_cpu;

    game_PlaySeParam(index, vol, pitch, 64 - pan);
    game_PlaySeParam(index, vol, pitch, 64 + pan);
    game_PlaySeParam(index2, vol2, pitch2, 64 - pan2);
    game_PlaySeParam(index2, vol2, pitch2, 64 + pan2);
}

/*
================
game_SndPlayEnv

The crowd's "ahh" at a fault or a ball that goes out, at once or after some time.
BUG: is_cpu is 1 for a person here, the other way round from game_SndPlayEnv2, so the crowd is quieter for a person
================
*/
void game_SndPlayEnv(Game *game, int time)
{
    int index;
    int vol;
    int vol2;
    int pitch;
    int pitch2;
    int is_cpu;

    is_cpu = 0;

    index = 1018;
    if (!game->plyr[game->nlt.info.plyr_no].is_cpu) {
        is_cpu = 1;
    }

    if (game->nlt.info.fault) {
        vol = 70;
        vol2 = 40;
        pitch = 60;
        pitch2 = 64;
        is_cpu = 0;
    } else {
        vol = 127;
        vol2 = 67;
        pitch = 62;
        pitch2 = 60;
    }

    vol = MAX(0, vol - is_cpu * 20);
    vol2 = MAX(0, vol2 - is_cpu * 40);
    pitch -= is_cpu;
    pitch2 -= is_cpu;

    if (time == 0) {
        game_PlaySeParam(index, vol, pitch, 64);
        game_PlaySeParam(index, vol2, pitch2, 64);
    } else {
        Sound_RequestDelay(NULL, time, index, vol - 40, pitch, 64);
        Sound_RequestDelay(NULL, time, index, vol - 20, pitch2, 64);
    }
}

/*
================
game_SndPlayJudge

A line judge calls: 0 out, 1 let, 2 fault
================
*/
void game_SndPlayJudge(Game *game, int judge_type)
{
    int index;

    index = game_snd_judge_table[judge_type];

    game_PlaySeParam(index, 127, 60, 70);

    if (game->court_type == 3) {
        Sound_RequestDelay(NULL, 10, index, 70, 60, 70);
        Sound_RequestDelay(NULL, 20, index, 50, 60, 70);
        Sound_RequestDelay(NULL, 30, index, 40, 60, 70);
        Sound_RequestDelay(NULL, 40, index, 30, 60, 70);
        Sound_RequestDelay(NULL, 50, index, 25, 60, 70);
        Sound_RequestDelay(NULL, 60, index, 20, 60, 70);
    } else {
        Sound_RequestDelay(NULL, 8, index, 50, 60, 70);
        Sound_RequestDelay(NULL, 16, index, 30, 60, 70);
    }
}

/*
================
game_SndPlayCount

The umpire says the score after a point, and the crowd applauds. In a tie-break the higher number comes first.
3023 is VOICE_0. 3065 is VOICE_1 of another row, for equal scores. The second number comes from the row between them,
3044 to 3064, counted from its end: by the names that is 20 - n, so (guess) the bank has this row in reverse
================
*/
void game_SndPlayCount(Game *game)
{
    int index = -1;
    int index2 = -1;
    int index3 = -1;
    int cur_set;
    int game_cnt_1;
    int game_cnt_2;
    int set_cnt_1;
    int set_cnt_2;
    int delay_time_1;
    int delay_time_2;
    int server;
    int reciever;

    delay_time_1 = 20;
    delay_time_2 = 40;

    if (game->is_singles) {
        server = game->score.server;
    } else {
        if (game->score.server & 2) {
            server = 1;
        } else {
            server = 0;
        }
    }
    reciever = server ^ 1;
    switch (game->phase_after_replay) {
    case 21:
        index = 3019;
        cur_set = (&game->score)->set_cnt[0] + (&game->score)->set_cnt[1];
        set_cnt_1 = game->score.set_cnt[0];
        set_cnt_2 = game->score.set_cnt[1];

        if (set_cnt_1 == set_cnt_2) {
            if (set_cnt_1 >= 11) {
                index = -1;
            } else {
                index2 = set_cnt_1 + 3064;
            }
        } else {
            index2 = set_cnt_1 + 3023;
            index3 = 3064 - set_cnt_2;
            delay_time_1 = 50;
            delay_time_2 = 70;
        }
        break;
    case 22:
        index = 3015;
        cur_set = (&game->score)->set_cnt[0] + (&game->score)->set_cnt[1];
        game_cnt_1 = game->score.game_cnt[cur_set][0];
        game_cnt_2 = game->score.game_cnt[cur_set][1];

        if (game_cnt_1 == game_cnt_2) {
            if (game_cnt_1 >= 11) {
                index = -1;
            } else {
                index2 = game_cnt_1 + 3064;
            }
        } else {
            index2 = game_cnt_1 + 3023;
            index3 = 3064 - game_cnt_2;
        }
        break;
    case 29:
        index = 3020;
        break;
    default:
        if (game->score_result) {
            break;
        }
        if (game->score.tie_break) {
            if (game->score.point[server] >= game->score.point[reciever]) {
                game_cnt_1 = game->score.point[server];
                game_cnt_2 = game->score.point[reciever];
            } else {
                game_cnt_1 = game->score.point[reciever];
                game_cnt_2 = game->score.point[server];
            }
            if (game_cnt_1 == game_cnt_2) {
                if (game_cnt_1 >= 11) {
                    index = -1;
                    index2 = -1;
                    index3 = -1;
                } else {
                    index = game_cnt_1 + 3064;
                }
            } else {
                if (game_cnt_1 >= 21 || game_cnt_2 >= 21) {
                    index = -1;
                    index2 = -1;
                    index3 = -1;
                } else {
                    cur_set = (&game->score)->set_cnt[0] + (&game->score)->set_cnt[1];
                    index = game_cnt_1 + 3023;
                    index2 = 3064 - game_cnt_2;
                }
            }
            break;
        }
        if (game->score.point[server] >= 4 || game->score.point[reciever] >= 4) {
            if (game->score.point[server] == game->score.point[reciever]) {
                index = 3014;
            } else if (game->score.point[server] > game->score.point[reciever]) {
                index = 3016;
            } else {
                index = 3017;
            }
            break;
        }
        index = game_snd_count_table[game->score.point[server]][game->score.point[reciever]];
    }

    if (index >= 0) {
        game_PlaySeParam(index, 127, 59, 35);
    }

    if (index2 >= 0) {
        Sound_RequestDelay(NULL, delay_time_1, index2, 127, 59, 64);
    }
    if (index3 >= 0) {
        Sound_RequestDelay(NULL, delay_time_2, index3, 127, 59, 64);
    }

    game_SndPlayEnv2(game, 0);
}
