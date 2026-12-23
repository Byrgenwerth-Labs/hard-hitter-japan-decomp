// game_cam.c -- the game's cameras: what each of them shows during play, replays and emotions
//
// A camera is known by its number, the place of its function in game_calg_tbl (game_CalgExec). The banners of 0 to 69 give it.
// Setting calg->next_alg_no chooses one, and calg.c starts it with mode 0 and timer 0. game->calg[0] to [3] are the views
// that the player can choose from, [4] is for everything else and [5] for the debug pad.
//
// Replays, at 30 frames a second. The cameras C1 to E12 show one shot, game->rply_event[game->rply_event_idx], and set mode
// to -1 when they are done. game_rpl.c chooses one of a group by chance. In relation to the hit and the bounce of the shot:
//   A   from 1 second before the hit to half a second after it
//   B   from half a second after the hit to 1 second after the bounce
//   C   from 2 seconds before the hit to 1 second after the bounce, when the server's side won within two shots
//   D   from 1 second before the hit to 1 second after the bounce
//   E   from 2 seconds before the hit to 1 second before the next hit
// Until 2001 each of them printed its name: "serve C-1" for C, and "ordinary winner A-1" and so on for the others.
//
// Emotions, also at 30 frames a second. game_Calg175 to game_Calg304 have the numbers of the animations they show (m175).
// emotion_anm_tbl in game_emt.c gives the camera and the occasion of each: a winner, an error, the end of the match.
//
// plyr->end is 0 at the near end, where z is positive. A player there has the net at lower z, and higher x is to the right;
// at the other end both are turned round. So END_SIGN(plyr) is the sign of "backwards" and of "to the right", and together
// with HAND_SIGN(plyr) that of "to the racket side". A zoom of 4.5 is the default. guess: save.height * 1.3 / 1.85 is the
// height of the chest.
//
// Locals marked "unused" are unused in the original as well: the debug info lists them and the stack frame has room for them.

#include "common.h"

// not used
float f0 = 0.05f;
float f1 = -0.0f;
float f2 = 0.0f;
float f3 = 0.0f;
float f4 = -0.0f;
float f5 = -0.07f;
float f6 = 1.0f;
int t1 = 0;
int t2 = 60;
static MagVec game_calg_boy_wall[5][2] = {
    {
        { -20.122107f, 11.539467f, 10.486301f },
        { 11.121583f, 136.31726f, -0.052339f }
    },
    {
        { 20.663818f, 27.400066f, 25.61982f },
        { 20.124111f, -148.73003f, 0.767448f }
    },
    {
        { -21.626291f, 21.559734f, 18.754267f },
        { 17.43084f, 143.94182f, -0.336882f }
    },
    {
        { -8.81972f, 7.150407f, 30.214334f },
        { -0.494184f, 166.3074f, 0.844183f }
    },
    {
        { -16.627535f, 6.407667f, 9.769788f },
        { 1.560338f, 139.33513f, -3.427312f }
    }
};
static MagVec game_calg_boy_net[5][2] = {
    {
        { -20.491947f, 5.829736f, 22.35674f },
        { 7.053588f, 142.77455f, 0.646798f }
    },
    {
        { 24.842009f, 9.440675f, 41.604332f },
        { 5.58572f, -144.99715f, -0.360452f }
    },
    {
        { 6.257904f, 0.665609f, 19.410406f },
        { -0.810231f, -151.86952f, 0.954291f }
    },
    {
        { 4.20491f, 8.489716f, 17.173656f },
        { 14.153099f, -154.99525f, -0.019782f }
    },
    {
        { 6.381719f, 2.134569f, 18.699915f },
        { -3.761253f, -147.1308f, -0.533759f }
    }
};
static GameCalgPr game_calg_pr[5][30] = {
    {
        { { -19.001183f, 4.000294f, 15.9109f }, { 3.787149f, 132.63686f, -0.019782f }, 1 },
        { { -19.001183f, 4.000294f, 15.9109f }, { 3.787149f, 132.63686f, -0.019782f }, 1 },
        { { -27.25602f, 6.995699f, 23.74885f }, { 7.07693f, 134.58194f, -0.259443f }, 0 },
        { { -20.229895f, 5.013641f, 27.116495f }, { 3.717913f, 145.57758f, 0.810841f }, 0 },
        { { -28.50185f, 7.301787f, 15.705955f }, { 6.900185f, 114.71968f, -0.317752f }, 0 },
        { { -13.967129f, 2.77156f, 11.990142f }, { 1.100532f, 123.776695f, -0.164325f }, 1 },
        { { 18.963911f, 4.00349f, 8.926078f }, { 8.813641f, -123.978294f, 0.315279f }, 0 },
        { { 37.50835f, 13.399081f, -12.160253f }, { 22.277235f, -75.11458f, 0.329838f }, 1 },
        { { 28.997713f, 8.765891f, 23.234295f }, { 8.312957f, -131.24188f, 0.193827f }, 1 },
        { { 4.610994f, 5.370071f, 27.94285f }, { 3.228001f, -158.08362f, -0.207479f }, 1 },
        { { -18.273726f, 7.126263f, 30.806183f }, { 6.069767f, 150.02495f, -0.967123f }, 0 },
        { { 10.701354f, 1.085978f, 15.518017f }, { 0.458442f, -150.95291f, 0.292083f }, 0 },
        { { 13.447877f, 2.07899f, 16.197409f }, { 2.306177f, -139.13704f, -0.234902f }, 1 },
        { { 13.929896f, 2.631967f, 7.909657f }, { 6.718649f, -129.23692f, 0.583498f }, 1 },
        { { -19.903126f, 4.356439f, 4.355445f }, { 8.333877f, 108.25496f, -0.460976f }, 1 },
        { { -12.842668f, 2.097806f, 5.082649f }, { 5.978137f, 115.23902f, -0.019782f }, 0 },
        { { -999.0f, -999.0f, -999.0f }, { 0.0f, 0.0f, 0.0f }, 0 }
    },
    {
        { { -25.021963f, 13.145206f, 29.11915f }, { 11.311655f, 148.32854f, 0.910212f }, 0 },
        { { 10.791462f, 9.260339f, 30.0098f }, { 6.513878f, -161.2343f, 0.884481f }, 1 },
        { { 12.07146f, 2.211776f, 26.738178f }, { -1.143915f, -157.89421f, -0.372203f }, 0 },
        { { -8.771421f, 7.536504f, 34.348015f }, { 6.611676f, 176.84969f, -0.0f }, 0 },
        { { 9.003842f, 0.141128f, 2.435692f }, { -7.858368f, -110.10461f, -0.260196f }, 0 },
        { { 20.24634f, 7.11728f, 8.46781f }, { 12.703515f, -129.46442f, 0.370623f }, 0 },
        { { 30.651913f, 10.060104f, 17.0356f }, { 8.243198f, -129.50143f, 0.755629f }, 0 },
        { { 29.523499f, 9.849999f, 16.054106f }, { 8.028847f, -129.29234f, -1.009882f }, 1 },
        { { -999.0f, -999.0f, -999.0f }, { 0.0f, 0.0f, 0.0f }, 0 }
    },
    {
        { { -23.810118f, 10.197476f, 21.555147f }, { 9.511616f, 140.45074f, 1.693504f }, 1 },
        { { -15.053611f, 3.925714f, 25.815985f }, { 3.175482f, 157.44594f, 0.359365f }, 1 },
        { { 13.595738f, 7.176706f, 28.58328f }, { 13.258146f, -152.2727f, -0.294751f }, 1 },
        { { -14.602001f, 2.663666f, 5.167797f }, { 5.336406f, 140.76775f, -0.0f }, 1 },
        { { -30.265354f, 11.816442f, -19.976614f }, { 18.646711f, 59.64278f, -2.812438f }, 0 },
        { { -32.04673f, 10.718105f, 18.597559f }, { 7.727471f, 124.67617f, -1.563104f }, 0 },
        { { -5.644916f, 10.345808f, 35.608658f }, { 9.345916f, 172.37912f, 0.027976f }, 0 },
        { { -18.721699f, 11.558129f, 35.835567f }, { 10.36525f, 151.78505f, -0.166689f }, 0 },
        { { -18.274843f, 11.006394f, 24.92879f }, { 17.919277f, 146.69218f, 1.271032f }, 0 },
        { { -7.169367f, 5.493328f, 15.013181f }, { 13.684559f, 166.98799f, -0.328053f }, 1 },
        { { 3.011878f, 8.945556f, 30.006586f }, { 10.61573f, 174.58061f, -0.106531f }, 1 },
        { { 12.241302f, 8.078256f, 26.929964f }, { 13.902849f, -153.94296f, 0.044235f }, 0 },
        { { -29.035475f, 7.876546f, 13.872712f }, { 11.522744f, 124.14489f, 0.14537f }, 1 },
        { { -12.14056f, 1.677034f, 9.746597f }, { 5.687141f, 135.2357f, 0.699975f }, 1 },
        { { -15.893593f, 2.810575f, 16.131233f }, { 0.211848f, 139.59908f, 1.903309f }, 1 },
        { { -13.974924f, 8.086743f, 19.265652f }, { 16.356003f, 152.44148f, 3.162607f }, 1 },
        { { 23.546816f, 5.881939f, 10.816473f }, { 6.285256f, -120.75648f, 0.034264f }, 1 },
        { { 31.129292f, 12.110126f, 17.125462f }, { 14.889709f, -124.40107f, 0.359365f }, 0 },
        { { 31.85673f, 12.289703f, 17.623983f }, { 11.509419f, -124.410736f, 0.35718f }, 0 },
        { { -999.0f, -999.0f, -999.0f }, { 0.0f, 0.0f, 0.0f }, 0 }
    },
    {
        { { -37.072227f, 14.04254f, 31.177599f }, { 9.087824f, 133.67903f, 1.274875f }, 1 },
        { { -30.081423f, 14.377465f, 33.44803f }, { 14.482085f, 140.11261f, -0.724427f }, 1 },
        { { -21.631268f, 15.152034f, 45.16795f }, { 12.714504f, 159.95609f, -0.039565f }, 1 },
        { { 29.592402f, 7.281749f, 20.25857f }, { 6.890562f, -125.90499f, -0.387654f }, 1 },
        { { 9.92619f, 0.984726f, 16.740948f }, { -1.03512f, -141.79881f, 0.068528f }, 0 },
        { { -999.0f, -999.0f, -999.0f }, { 0.0f, 0.0f, 0.0f }, 0 }
    },
    {
        { { -19.001183f, 4.000294f, 15.9109f }, { 3.787149f, 132.63686f, -0.019782f }, 1 },
        { { -19.001183f, 4.000294f, 15.9109f }, { 3.787149f, 132.63686f, -0.019782f }, 1 },
        { { -27.25602f, 6.995699f, 23.74885f }, { 7.07693f, 134.58194f, -0.259443f }, 0 },
        { { -20.229895f, 5.013641f, 27.116495f }, { 3.717913f, 145.57758f, 0.810841f }, 0 },
        { { -28.50185f, 7.301787f, 15.705955f }, { 6.900185f, 114.71968f, -0.317752f }, 0 },
        { { -13.967129f, 2.77156f, 11.990142f }, { 1.100532f, 123.776695f, -0.164325f }, 1 },
        { { 18.963911f, 4.00349f, 8.926078f }, { 8.813641f, -123.978294f, 0.315279f }, 0 },
        { { 37.50835f, 13.399081f, -12.160253f }, { 22.277235f, -75.11458f, 0.329838f }, 1 },
        { { 28.997713f, 8.765891f, 23.234295f }, { 8.312957f, -131.24188f, 0.193827f }, 1 },
        { { 4.610994f, 5.370071f, 27.94285f }, { 3.228001f, -158.08362f, -0.207479f }, 1 },
        { { -18.273726f, 7.126263f, 30.806183f }, { 6.069767f, 150.02495f, -0.967123f }, 0 },
        { { 10.701354f, 1.085978f, 15.518017f }, { 0.458442f, -150.95291f, 0.292083f }, 0 },
        { { 13.447877f, 2.07899f, 16.197409f }, { 2.306177f, -139.13704f, -0.234902f }, 1 },
        { { 13.929896f, 2.631967f, 7.909657f }, { 6.718649f, -129.23692f, 0.583498f }, 1 },
        { { -19.903126f, 4.356439f, 4.355445f }, { 8.333877f, 108.25496f, -0.460976f }, 1 },
        { { -12.842668f, 2.097806f, 5.082649f }, { 5.978137f, 115.23902f, -0.019782f }, 0 },
        { { -999.0f, -999.0f, -999.0f }, { 0.0f, 0.0f, 0.0f }, 0 }
    }
};

/*
================
game_CamSetCurIdx
================
*/
void game_CamSetCurIdx(Game *game, int idx)
{
    game->cam_idx = idx;
    game->cur_calg = &game->calg[idx];
    game->cur_cam = &game->cam[idx];
}

/*
================
game_GetPlyr2dPos

Sets dst to where a player at src is in the picture: the feet or the head, whichever is further from the middle. The head is
2.5 m up, 5 m for a server at the far end before the serve, and at the feet for game_CalgHighAll
================
*/
void game_GetPlyr2dPos(Cam *cam, PLYR *plyr, MagVec *dst, MagVec *src)
{
    MagVec foot;
    MagVec head;
    MagVec p = *src;
    MagVec p2;

    p.y += 0.0f;
    CAM_TransRWCoord(cam, &p2, &p);
    CAM_Trans2D(cam, &foot, &p2);
    if (plyr->is_server && plyr->end) {
        p.y += 3.0f;
    } else {
        p.y += 2.5f;
    }
    CAM_TransRWCoord(cam, &p2, &p);
    CAM_Trans2D(cam, &head, &p2);
    if (fabsf(foot.y) > fabsf(head.y)) {
        *dst = foot;
    } else {
        *dst = head;
    }
}

/*
================
game_CalcAllinView

Moves the camera so that all players and the place where the ball will be stay in the picture. It looks for the corners of
the area that they take up, brings the middle of that area to the middle of the picture, and goes away or comes nearer
when the area is too large or too small
================
*/
void game_CalcAllinView(Calg *calg)
{
    MagMtx mtx;
    float ofz;
    float d;
    float k;
    float w;
    static MagVec wk_v[5];
    MagVec max;
    MagVec min;
    MagVec p;
    MagVec q;
    Game *game;
    int i;

    game = calg->ptr[0];
    SET_VECTOR(&max, -1000.0f, -1000.0f, 0.0f);
    SET_VECTOR(&min, 1000.0f, 1000.0f, 0.0f);
    for (i = 0; i < game->plyr_num + 1; i++) {
        if (i < game->plyr_num) {
            p = game->plyr[i].p;
            p.x = MIN(9.0f, MAX(-9.0f, p.x));
            p.z = MIN(17.0f, MAX(-17.0f, p.z));
            d = game->plyr[i].end ? 9.0f : 7.0f;
            if (fabsf(p.z) < d) {
                p.z = d * END_SIGN(&game->plyr[i]);
            }
            game_GetPlyr2dPos(calg->cam, &game->plyr[i], &wk_v[i], &p);
        } else {
            if (game->ball.stat == 5 || game->ball.stat == 0 || game->ball.bound_cnt >= 3) {
                SET_VECTOR(&p, 0.0f, 0.0f, 0.0f);
            } else {
                p = game->ball.p;
                if (game->ball.top_p.y > 5.0f) {
                    k = 30.0f;
                } else {
                    k = 15.0f;
                }
                RwV3dScale(&q, &game->ball.v, k);
                if (q.y < 0.0f) {
                    q.y = 0.0f;
                }
                RwV3dAdd(&p, &p, &q);
                w = game->is_singles ? 7.0f : 9.0f;
                p.x = MIN(w, MAX(-w, p.x));
                p.y = MIN(20.0f, MAX(0.0f, p.y));
                p.z = MIN(14.0f, MAX(-14.0f, p.z));
            }
            CAM_TransRWCoord(calg->cam, &p, &p);
            CAM_Trans2D(calg->cam, &wk_v[i], &p);
        }
        max.x = MAX(max.x, wk_v[i].x);
        max.y = MAX(max.y, wk_v[i].y);
        min.x = MIN(min.x, wk_v[i].x);
        min.y = MIN(min.y, wk_v[i].y);
    }
    RwV3dAdd(&p, &min, &max);
    RwV3dScale(&p, &p, 0.5f);
    ofz = 0.0f;
    RwV3dSub(&q, &min, &p);
    if (fabsf(q.x) > 336.0f || fabsf(q.y) > 240.0f) {
        ofz = 10.0f;
    } else if (fabsf(q.x) > 316.0f || fabsf(q.y) > 220.0f) {
        ofz = 1.0f;
    } else if (ofz == 0.0f && fabsf(q.x) < 288.0f && fabsf(q.y) < 192.0f) {
        ofz = -5.0f;
    } else if (ofz == 0.0f && fabsf(q.x) < 300.0f && fabsf(q.y) < 204.0f) {
        ofz = -1.0f;
    }
    p.z = ofz;
    Magmtx_InitMatrix(&mtx);
    Magmtx_RotateZXY(&mtx, &calg->cam->r);
    if (p.x < -8.0f) {
        p.x += 8.0f;
    } else if (p.x > 8.0f) {
        p.x -= 8.0f;
    } else {
        p.x = 0.0f;
    }
    if (p.y < -8.0f) {
        p.y += 8.0f;
    } else if (p.y > 8.0f) {
        p.y -= 8.0f;
    } else {
        p.y = 0.0f;
    }
    p.x *= 0.001f;
    p.y *= 0.001f;
    p.z *= 0.04f;
    Magmtx_Transform(&mtx, &p, &p);
    RwV3dSub(&calg->cam->p, &calg->cam->p, &p);
}

/*
================
game_CalgAll

0: the normal view, from high up behind the near end. Follows the players and the ball
================
*/
void game_CalgAll(Calg *calg)
{
    Game *game;
    int i;    // unused

    game = calg->ptr[0];
    if (!game->disp) {
        return;
    }
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->cam->p, 0.0f, 10.0f, 29.0f);
        SET_VECTOR(&calg->cam->r, 21.0f, 180.0f, 0.0f);
        calg->mode++;
    } else {
        game_CalcAllinView(calg);
    }
    if (IPT_menu_pad->btn & 0x100) {
        if (IPT_menu_pad->btn & 0x1000) {
            calg->cam->r.x -= 0.15f;
        } else if (IPT_menu_pad->btn & 0x4000) {
            calg->cam->r.x += 0.15f;
        }
        if (IPT_menu_pad->btn & 0x2000) {
            calg->cam->r.y -= 0.15f;
        } else if (IPT_menu_pad->btn & 0x8000) {
            calg->cam->r.y += 0.15f;
        }
    }
}

/*
================
game_CalgBustShot

1, not used: the player's upper body, from the front
================
*/
void game_CalgBustShot(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    PANM *panm;
    MagVec v;
    MagVec p;
    MagVec p0;
    RwFrame *frame;
    RwMatrix *mtx;
    float d;    // unused
    static int bone_no = 12;

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    panm = &game->panm[game->rply_plyr_no];
    frame = RhSkinFrameGetFrame(panm->skin[0], bone_no);
    if (frame) {
        mtx = RwFrameGetMatrix(frame);
        Rwutl_LocalTransform(&p, &mtx->pos);
    }
    frame = RhSkinFrameGetFrame(panm->skin[0], 0);
    if (frame) {
        mtx = RwFrameGetMatrix(frame);
        Rwutl_LocalTransform(&p0, &mtx->pos);
    }
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        CALG_SetFocus(calg, 4.5f * 1.4f);
        SET_VECTOR(&v, 0.0f, 2.0f, plyr->end == 0 ? -4.5f : 4.5f);
        RwV3dAdd(&calg->watch.p, &plyr->p, &v);
        calg->watch.t = p;
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->wk_v0 = calg->watch.t;
        CALG_SetCamByView(calg);
        calg->mode++;
    } else {
        calg->watch.t.x = calg->wk_v0.x * 0.7f + p.x * 0.3f;
        calg->watch.t.z = calg->wk_v0.z * 0.7f + p.z * 0.3f;
        calg->watch.t.y = calg->wk_v0.y * 0.7f + p.y * 0.3f;
        calg->watch.p.x += 0.02f * END_SIGN(plyr);
        calg->watch.p.z += 0.02f * END_SIGN(plyr);
        RwV3dSub(&v, &calg->watch.p, &calg->watch.t);
        if (Magvec_GetSizeVector(&v) < 5.0f) {
            Magvec_ResizeVector(&v, &v, 5.0f);
            RwV3dAdd(&calg->watch.p, &v, &calg->watch.t);
        }
        calg->wk_v0 = calg->watch.t;
        CALG_SetCamByView(calg);
    }
}

/*
================
game_CalgMinamitaniA

2, not used: turns around the player, from the front, for 70 frames
================
*/
void game_CalgMinamitaniA(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;
    MagVec p;    // unused
    MagVec p0;    // unused
    RwFrame *frame;    // unused
    RwMatrix *mtx;    // unused
    float d;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&v, plyr->end == 0 ? -1.5f : 1.5f, 1.7f, plyr->end == 0 ? -4.5f : 4.5f);
        RwV3dAdd(&calg->watch.p, &plyr->p, &v);
        SET_VECTOR(&calg->watch.t, plyr->p.x, 1.7f, plyr->p.z - (plyr->end == 0 ? 0.5f : -0.5f));
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        CALG_SetCamByView(calg);
        calg->mode++;
    } else {
        if (calg->timer < 70) {
            RwV3dSub(&v, &calg->watch.t, &calg->watch.p);
            Magvec_RotateY(&v, &v, -0.6f * END_SIGN(plyr));
            RwV3dScale(&v, &v, 0.995f);
            RwV3dSub(&calg->watch.p, &calg->watch.t, &v);
        }
        CALG_SetCamByView(calg);
    }
}

/*
================
game_CalgMinamitaniB

3, not used: turns around the player, from behind, from frame 21 to 79
================
*/
void game_CalgMinamitaniB(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;
    MagVec p;    // unused
    MagVec p0;    // unused
    RwFrame *frame;    // unused
    RwMatrix *mtx;    // unused
    float d;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&v, plyr->end == 0 ? -1.5f : 1.5f, 1.7f, plyr->end == 0 ? 2.5f : -2.5f);
        RwV3dAdd(&calg->watch.p, &plyr->p, &v);
        SET_VECTOR(&calg->watch.t, plyr->p.x, 1.7f, plyr->p.z);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        CALG_SetCamByView(calg);
        calg->mode++;
    } else {
        if (calg->timer >= 21 && calg->timer < 80) {
            RwV3dSub(&v, &calg->watch.t, &calg->watch.p);
            Magvec_RotateY(&v, &v, 0.6f * END_SIGN(plyr));
            RwV3dScale(&v, &v, 1.01f);
            RwV3dSub(&calg->watch.p, &calg->watch.t, &v);
        }
        CALG_SetCamByView(calg);
    }
}

/*
================
game_CalgMinamitaniC

4, not used: the player from the front, coming nearer from frame 31 to 44
================
*/
void game_CalgMinamitaniC(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;
    MagVec p;    // unused
    MagVec p0;    // unused
    RwFrame *frame;    // unused
    RwMatrix *mtx;    // unused
    float d;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&v, plyr->end == 0 ? -1.5f : 1.5f, 1.8f, plyr->end == 0 ? -8.5f : 8.5f);
        RwV3dAdd(&calg->watch.p, &plyr->p, &v);
        SET_VECTOR(&calg->watch.t, plyr->p.x, 1.8f, plyr->p.z - (plyr->end == 0 ? 0.5f : -0.5f));
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        CALG_SetCamByView(calg);
        calg->mode++;
    } else {
        if (calg->timer >= 31 && calg->timer < 45) {
            RwV3dSub(&v, &calg->watch.t, &calg->watch.p);
            RwV3dScale(&v, &v, 0.92f);
            RwV3dSub(&calg->watch.p, &calg->watch.t, &v);
        }
        CALG_SetCamByView(calg);
    }
}

/*
================
game_CalgMinamitaniD

5, not used: the player over the opponent's shoulder. From frame 10 to 54 it turns around the player, up and down again
================
*/
void game_CalgMinamitaniD(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    PLYR *opp;
    MagVec v;
    MagVec p;    // unused
    MagVec p0;    // unused
    RwFrame *frame;    // unused
    RwMatrix *mtx;    // unused
    float t;
    float k;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    opp = plyr->opp_plyr;
    if (calg->mode == 0) {
        SET_VECTOR(&calg->watch.t, plyr->p.x - 0.5f * END_SIGN(plyr), 1.7f, plyr->p.z);
        RwV3dSub(&v, &opp->p, &calg->watch.t);
        RwV3dScale(&v, &v, 1.2f);
        RwV3dAdd(&calg->watch.p, &opp->p, &v);
        calg->watch.p.y = 1.7f;
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);

        RwV3dSub(&v, &calg->watch.t, &calg->watch.p);
        Magvec_RotateY(&v, &v, -10.0f * END_SIGN(plyr));
        RwV3dSub(&calg->watch.p, &calg->watch.t, &v);
        calg->wk[0] = Magvec_GetSizeVectorXZ(&v);
        CALG_SetCamByView(calg);
        CAM_SetNearClip(calg->cam, 0.5f);
        calg->focus_x = 4.5f;
        calg->mode++;
    } else {
        if (calg->timer >= 10 && calg->timer < 55) {
            RwV3dSub(&v, &calg->watch.t, &calg->watch.p);
            Magvec_RotateY(&v, &v, -4.0f * END_SIGN(plyr));
            v.y = 0.0f;
            t = calg->timer - 10;
            if (t > 22.0f) {
                t = 44.0f - t;
            }
            RwV3dScale(&v, &v, 0.935f);
            v.y = -t / 3.0f;
            RwV3dSub(&calg->watch.p, &calg->watch.t, &v);
            CALG_SetFocus(calg, calg->focus_x * 0.99f);
        }
        CALG_SetCamByView(calg);
    }
}

/*
================
game_CalgWatchPlayer

6, not used: from just beyond the net, looks at a point between the player and the ball
================
*/
void game_CalgWatchPlayer(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    PANM *panm;
    MagVec v;    // unused
    MagVec p;
    MagVec p0;    // unused
    RwFrame *frame;    // unused
    RwMatrix *mtx;    // unused
    float d;
    static int bone_no = 12;

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    panm = &game->panm[game->rply_plyr_no];
    if (calg->mode == 0) {
        SET_VECTOR(&calg->watch.p, 0.0f, 2.5f, -2.0f * END_SIGN(plyr));
        Magvec_Blend(&calg->watch.t, &plyr->p, &game->ball.p, 0.8f);
        calg->watch.t.y = 1.4f;
        calg->wk_v0 = calg->watch.t;
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        d = Magvec_GetDistance(&calg->watch.t, &calg->watch.p);
        CALG_SetFocus(calg, d / 6.0f * 4.5f);
        CALG_SetCamByView(calg);
        CAM_SetNearClip(calg->cam, 0.5f);
        calg->mode++;
    } else {
        Magvec_Blend(&p, &plyr->p, &game->ball.p, 0.8f);
        calg->watch.t.x = calg->wk_v0.x * 0.8f + p.x * 0.2f;
        calg->watch.t.z = calg->wk_v0.z * 0.8f + p.z * 0.2f;
        calg->wk_v0 = calg->watch.t;
        d = Magvec_GetDistance(&calg->watch.t, &calg->watch.p);
        CALG_SetFocus(calg, d / 6.0f * 4.5f);
        CALG_SetCamByView(calg);
    }
}

/*
================
game_CalgService

7: from low behind the server, in singles against the computer when the server is at the near end. When the ball is tossed,
the camera goes over to the place of game_CalgAll. A player's own serve is shown by game_CalgService2
================
*/
void game_CalgService(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;
    static float k;

    game = calg->ptr[0];
    plyr = &game->plyr[game->score.server];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->cam->r, 8.1f, 180.0f, 0.0f);
        k = 0.99f;
        calg->mode++;
    }
    if (game->is_singles && game->cpu_num == 1 && !plyr->is_cpu && plyr->end == 0
            && game->score.point[0] + game->score.point[1] == 0 && !game->score.second_service) {
        if (plyr->stat == 1 && game->ball.stat == 0 && game->cur_calg == calg && game->toss_up_timer > 0
                && !plyr->drop_shot) {
            calg->next_alg_no = 8;
            return;
        }
    }

    if (plyr->stat == 4) {
        calg->next_alg_no = 0;
    } else {
        if (plyr->stat == 1 && plyr->ball->stat) {
            if (calg->mode == 1) {
                if (calg->cam->r.x < 21.0f) {
                    calg->cam->r.x += 0.2f;
                    calg->cam->p.y += 0.1f;
                    calg->cam->p.z += SIGN(calg->cam->p.z) * 0.1f;
                    calg->mode++;
                }
            } else if (calg->mode == 2) {
                SET_VECTOR(&v, 0.0f, 10.0f, 29.0f);
                Magvec_Blend(&calg->cam->p, &calg->cam->p, &v, k);
                SET_VECTOR(&v, 21.0f, 180.0f, 0.0f);
                Magvec_Blend(&calg->cam->r, &calg->cam->r, &v, k);
                k = MAX(0.0f, k - 0.01f);
                if (k < 0.7f) {
                    calg->mode++;
                }
            }
            if (calg->mode < 3) {
                game_CalcAllinView(calg);
            }
            if (calg->mode < 2) {
                calg->timer = 0;
            }
            return;
        }
        SET_VECTOR(&calg->cam->p, plyr->p.x * 0.5f, 2.3f, plyr->end == 0 ? 20.0f : -20.0f);
        calg->timer = 0;
    }
}

/*
================
game_CalgService2

8: a player's serve, from beyond the tossed ball. The ball is a false one, antcp_ball, until inchiki_ball_timer runs out
("inchiki": fake)
================
*/
void game_CalgService2(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;
    MagVec p;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    MagMtx mtx;    // unused as well
    float k;
    float d;
    float f;

    game = calg->ptr[0];
    plyr = &game->plyr[game->score.server];
    if (calg->mode == 0) {
        if (game->ball.stat == 0 && game->toss_up_timer >= 31) {
            calg->timer = 0;
            return;
        }

        calg->watch.p = calg->cam->p;

        SET_VECTOR(&v, 0.0f, 0.0f, 5.0f);
        CAM_DirectToCam(calg->cam, &v, &v);
        RwV3dAdd(&calg->wk_v0, &calg->cam->p, &v);
        calg->wk[0] = 0.0f;
        calg->mode++;
    }

    k = MIN(1.0f, calg->timer / 30.0f);
    Magvec_Blend(&calg->watch.t, (MagVec *) game->antcp_ball, &calg->wk_v0, k);

    RwV3dSub(&v, &calg->watch.p, &calg->watch.t);
    if (calg->wk[0] == 0.0f) {
        d = MAX(1.0f, Magvec_GetSizeVector(&v) - 0.01f);
        if (d == 1.0f) {
            calg->wk[0] = 1.0f;
        }
        Magvec_ResizeVector(&v, &v, d);
    }

    if (calg->wk[0] != 0.0f) {
        if (fabsf(calg->wk[0]) > 2.0f) {
            f = SIGN(calg->wk[0]) * 2.0f;
            Magvec_RotateY(&v, &v, f);
            calg->wk[0] -= f;
        } else {
            Magvec_RotateY(&v, &v, calg->wk[0]);
            calg->wk[0] = 0.0f;
        }
    }
    if (calg->timer < 60) {
        Magvec_RotateY(&v, &v, 2.0f);
    }
    if (calg->timer < 30) {
        CALG_SetFocus(calg, calg->focus_x * 1.02f);
    }
    if (calg->timer >= 91 && calg->timer < 150) {
        CALG_SetFocus(calg, calg->focus_x * 1.05f);
    }
    RwV3dAdd(&calg->watch.p, &calg->watch.t, &v);
    CALG_SetCamByView(calg);

    if (calg->timer >= 121 && game->inchiki_ball_timer == 0) {
        if (game->cur_calg == calg) {
            game->scene_change = 1;
        }
        calg->next_alg_no = 0;
    }
}

/*
================
game_CalgBirdView

9, not used: the whole court from straight above
================
*/
void game_CalgBirdView(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    PANM *panm;
    MagVec v;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    MagVec p;    // unused as well
    MagVec p0;    // unused as well
    RwFrame *frame;    // unused as well
    RwMatrix *mtx;    // unused as well
    float d;    // unused as well
    static int bone_no = 12;

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    panm = &game->panm[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetFocus(calg, 0.6f * 4.5f);
        SET_VECTOR(&calg->cam->p, 0.0f, 50.0f, 0.0f);
        SET_VECTOR(&calg->cam->r, 90.0f, 180.0f, 0.0f);
        calg->mode++;
    } else {
        SET_VECTOR(&calg->cam->p, 0.0f, 50.0f, 0.0f);
        SET_VECTOR(&calg->cam->r, 90.0f, 180.0f, 0.0f);
    }
}

/*
================
game_CalgWideAll

10: the second view the player can choose, lower and wider than game_CalgAll
================
*/
void game_CalgWideAll(Calg *calg)
{
    Game *game;
    int i;    // unused

    game = calg->ptr[0];
    if (!game->disp) {
        return;
    }
    if (calg->mode == 0) {
        CALG_SetFocus(calg, 4.5f * 0.8f);
        SET_VECTOR(&calg->cam->p, 0.0f, 10.0f, 29.0f);
        SET_VECTOR(&calg->cam->r, 16.0f, 180.0f, 0.0f);
        calg->mode++;
    }
    game_CalcAllinView(calg);
}

/*
================
game_CalgChaseBall

13, not used: from beside the last bounce, looks at the ball
================
*/
void game_CalgChaseBall(Calg *calg)
{
    Game *game;
    BALL *ball;
    MagVec v;
    float d;
    float min_y;    // unused
    int i;    // unused
    int t;    // unused

    game = calg->ptr[0];
    ball = &game->ball;
    if (calg->mode == 0) {
        CAM_SetNearClip(calg->cam, 0.1f);

        SET_VECTOR(&v, 0.2f, 0.3f, 0.5f);
        if (game->plyr[game->rply_plyr_no].end) {
            v.z *= -1.0f;
        }
        RwV3dAdd(&calg->watch.p, &game->last_drop_p, &v);

        calg->watch.t = ball->p;
        calg->mode++;
    } else {
        calg->watch.t = ball->p;
    }
    d = Magvec_GetDistance(&calg->watch.t, &calg->watch.p) / 5.0f;
    d = sqrtf(d);
    CALG_SetFocus(calg, d * 4.5f);
    CALG_SetCamByView(calg);
}

/*
================
game_CalgBehindPlayer

14, not used: from behind the player, looks at the middle of the net
================
*/
void game_CalgBehindPlayer(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetFocus(calg, 0.8f * 4.5f);
        SET_VECTOR(&calg->watch.t, 0.0f, 1.0f, 0.0f);
        calg->mode++;
    }
    SET_VECTOR(&calg->watch.p, 0.0f, 2.0f, 20.0f * END_SIGN(plyr));
    calg->watch.p.x = plyr->p.x;
    CALG_SetCamByView(calg);
}

/*
================
game_CalgIntroVs

15: the court from one corner, while the names of the players are shown before a match
================
*/
void game_CalgIntroVs(Calg *calg)
{
    Game *game;
    static MagVec pr[5][2] = {
        {
            { -19.001183f, 4.000294f, 15.9109f },
            { 3.787149f, 132.63686f, -0.019782f }
        },
        {
            { -25.021963f, 13.145206f, 29.11915f },
            { 11.311655f, 148.32854f, 0.910212f }
        },
        {
            { -23.810118f, 10.197476f, 21.555147f },
            { 9.511616f, 140.45074f, 1.693504f }
        },
        {
            { -37.072227f, 14.04254f, 31.177599f },
            { 9.087824f, 133.67903f, 1.274875f }
        },
        {
            { -19.001183f, 4.000294f, 15.9109f },
            { 3.787149f, 132.63686f, -0.019782f }
        },
        {
            { -19.001183f, 4.000294f, 15.9109f },
            { 3.787149f, 132.63686f, -0.019782f }
        },
        {
            { -25.021963f, 13.145206f, 29.11915f },
            { 11.311655f, 148.32854f, 0.910212f }
        },
        {
            { -23.810118f, 10.197476f, 21.555147f },
            { 9.511616f, 140.45074f, 1.693504f }
        },
        {
            { -37.072227f, 14.04254f, 31.177599f },
            { 9.087824f, 133.67903f, 1.274875f }
        },
        {
            { -23.810118f, 10.197476f, 21.555147f },
            { 9.511616f, 140.45074f, 1.693504f }
        },
        {
            { -23.810118f, 10.197476f, 21.555147f },
            { 9.511616f, 140.45074f, 1.693504f }
        },
        {
            { -23.810118f, 10.197476f, 21.555147f },
            { 9.511616f, 140.45074f, 1.693504f }
        },
        {
            { -23.810118f, 10.197476f, 21.555147f },
            { 9.511616f, 140.45074f, 1.693504f }
        }
    };

    game = calg->ptr[0];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        calg->cam->p = pr[game->court_type][0];
        calg->cam->r = pr[game->court_type][1];
        calg->mode++;
    }
}

/*
================
game_CalgRplyFixed

16, not used: a fixed camera of the court, another one each time
================
*/
void game_CalgRplyFixed(Calg *calg)
{
    Game *game;
    GameCalgPr *pr;

    game = calg->ptr[0];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        pr = &game_calg_pr[game->court_type][game->rply_fixed_cam_idx];
        calg->cam->p = pr->p;
        calg->cam->r = pr->r;

        calg->wk[0] = pr->pan_ok;

        calg->watch.p = calg->cam->p;
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        SET_VECTOR(&calg->wk_v0, 0.0f, 1.0f, 0.0f);
        game->rply_fixed_cam_idx++;
        if (pr[1].p.y < -100.0f) {
            game->rply_fixed_cam_idx = 0;
        }
        calg->mode++;
    }
    if (calg->wk[0] != 0.0f) {
        Magvec_Blend(&calg->watch.t, &game->ball.p, &calg->wk_v0, 0.7f);
        CALG_SetCamByView(calg);
    }
}

/*
================
game_CalgLookDown

17, not used: looks at the ball from above the place where it crosses the net
================
*/
void game_CalgLookDown(Calg *calg)
{
    Game *game;
    int i;

    game = calg->ptr[0];
    if (calg->mode == 0) {
        CALG_SetFocus(calg, 0.8f * 4.5f);
        CAM_SetNearClip(calg->cam, 0.5f);
        calg->watch.p = game->ball.top_p;
        for (i = 0; i < game->antcp_time; i++) {
            if (fabsf(game->antcp_ball[i].p.z) < 1.0f) {
                calg->watch.p = game->antcp_ball[i].p;
                break;
            }
        }

        calg->watch.p.y += 0.6f;
        calg->watch.p.x *= 0.9f;
        calg->watch.t = game->ball.p;
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->mode++;
    }
    // wk_v0 is not set here: 1% of what another camera left there
    Magvec_Blend(&calg->watch.t, &game->ball.p, &calg->wk_v0, 0.99f);
    CALG_SetCamByView(calg);
}

/*
================
game_Calg175

After a winner, or the match won: from the front, coming nearer
================
*/
void game_Calg175(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.z += plyr->end == 0 ? -5.0f : 5.0f;
        calg->mode++;
    } else if (calg->timer < 30) {
        calg->watch.p.x += (plyr->end == 0 ? 1 : -1) * (plyr->save.lefty ? -1 : 1) * -0.03f;
        calg->watch.p.z += plyr->end == 0 ? 0.08f : -0.08f;
        calg->watch.t.y += 0.015f;
        calg->watch.t.z += -0.03f * END_SIGN(plyr);
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg176

After a winner: a tilted picture that comes down from above, from frame 10 on
================
*/
void game_Calg176(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.2f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.x += (plyr->end == 0 ? 1 : -1) * (plyr->save.lefty ? -1 : 1);
        calg->watch.p.y += 2.0f;
        calg->watch.p.z += plyr->end == 0 ? -15.0f : 15.0f;
        calg->mode++;
    } else if (calg->timer < 10) {
        // nothing under this test in the release
    } else if (calg->timer < 40) {
        calg->watch.p.y += -0.08f;
        calg->watch.p.z += plyr->end == 0 ? 0.4f : -0.4f;
        calg->watch.t.y += -0.004f;
        calg->watch.t.z += plyr->end == 0 ? -0.06f : 0.06f;
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg177

After a winner, for face 1 only: once around the player, coming down from above
================
*/
void game_Calg177(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused as well

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.z += plyr->end == 0 ? -5.0f : 5.0f;
        calg->mode++;
    } else if (calg->timer < 30) {
        calg->watch.p.x += (plyr->end == 0 ? -0.03f : 0.03f) * (plyr->save.lefty ? -1.0f : 1.0f);
        calg->watch.t.y += -0.017f;
        calg->watch.t.z += plyr->end == 0 ? -0.03f : 0.03f;
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg178

After a point won, or the match lost: from behind on the right, going past the player
================
*/
void game_Calg178(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.z += plyr->end == 0 ? 5.0f : -5.0f;
        calg->mode++;
    } else if (calg->timer < 30) {
        calg->watch.t.x += (plyr->end == 0 ? 0.01f : -0.01f) * (plyr->save.lefty ? -1.0f : 1.0f);
    } else if (calg->timer < 45) {
        // nothing under this test in the release
    } else if (calg->timer < 90) {
        calg->watch.t.y += 0.01f;
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg179

After a winner, or the match won: from the front, then up to a place above the player
================
*/
void game_Calg179(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.z += plyr->end == 0 ? -5.0f : 5.0f;
        calg->mode++;
    } else if (calg->timer < 30) {
        // nothing under this test in the release
    } else if (calg->timer < 60) {
        calg->watch.t.x += (plyr->end == 0 ? 0.001f : -0.001f) * (plyr->save.lefty ? -1.0f : 1.0f);
        calg->watch.t.y += 0.001f;
    }

    CALG_SetCamByView(calg);
}

/*
================
game_Calg180

Not used, as there is no animation m180: from the front, moving to the racket side
================
*/
void game_Calg180(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.z += -5.0f * END_SIGN(plyr);
        calg->mode++;
    } else if (calg->timer < 120) {
        calg->watch.p.x += 0.03f * END_SIGN(plyr) * HAND_SIGN(plyr);
        calg->watch.t.y += 0.01f;
        calg->watch.t.z += -0.07f * END_SIGN(plyr);
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg181

After a winner, or the match won: from the front on the left, nearly still
================
*/
void game_Calg181(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetFocus(calg, 4.5f * 0.8f);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 1.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.y += 10.0f;
        calg->watch.p.z += plyr->end == 0 ? 10.0f : -10.0f;
        calg->mode++;
    } else if (calg->timer < 20) {
        // nothing under this test in the release
    } else if (calg->timer < 80) {
        calg->watch.p.x += (plyr->end == 0 ? -0.1f : 0.1f) * (plyr->save.lefty ? -1.0f : 1.0f);
        calg->watch.p.y += -0.1f;
        calg->watch.t.y += 0.01f;
        calg->watch.t.z += plyr->end == 0 ? -0.1f : 0.1f;
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg182

The match won: from far behind and high up, moving to the racket side
================
*/
void game_Calg182(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.z += plyr->end == 0 ? -5.0f : 5.0f;
        calg->mode++;
    } else if (calg->timer < 60) {
        calg->watch.p.x += (plyr->end == 0 ? 0.05f : -0.05f) * (plyr->save.lefty ? -1.0f : 1.0f);
        calg->watch.p.y += 0.0f;
        calg->watch.p.z += plyr->end == 0 ? 0.02f : -0.02f;
        calg->watch.t.x += 0.0f;
        calg->watch.t.y += 0.0f;
        calg->watch.t.z += 0.0f;
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg183

After a point lost, or the match lost: a tilted picture that turns around the player
================
*/
void game_Calg183(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused as well

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.y += 5.0f;
        calg->watch.p.z += plyr->end == 0 ? 5.0f : -5.0f;
        calg->mode++;
    } else if (calg->timer < 90) {
        calg->watch.p.x += (plyr->end == 0 ? 0.1f : -0.1f) * (plyr->save.lefty ? -1.0f : 1.0f);
        calg->watch.p.y += 0.1f;
        calg->watch.t.x += (plyr->end == 0 ? 0.01f : -0.01f) * (plyr->save.lefty ? -1.0f : 1.0f);
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg184

After a point lost, or the match lost: from behind, rising while the view opens
================
*/
void game_Calg184(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.x += (plyr->end == 0 ? 1 : -1) * (plyr->save.lefty ? -1 : 1) * -0.5f;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.y += 1.2f;
        calg->watch.p.z += plyr->end == 0 ? -6.5f : 6.5f;
        calg->mode++;
    } else if (calg->timer < 80) {
        calg->watch.p.y += -0.03f;
        calg->watch.p.z += plyr->end == 0 ? 0.03f : -0.03f;
        calg->watch.t.y += -0.005f;
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg185

After a point lost, or the match lost: from the front, near the ground, coming nearer
================
*/
void game_Calg185(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.z += plyr->end == 0 ? -5.0f : 5.0f;
        calg->mode++;
    } else if (calg->timer < 90) {
        calg->watch.p.x += (plyr->end == 0 ? -0.1f : 0.1f) * (plyr->save.lefty ? -1.0f : 1.0f);
        calg->watch.p.y += 0.05f;
        calg->watch.p.z += plyr->end == 0 ? -0.1f : 0.1f;
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg186

After a winner: from behind. From frame 48 on it looks up, to the racket side
================
*/
void game_Calg186(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.0f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.y += -0.2f;
        calg->watch.p.z += plyr->end == 0 ? -2.0f : 2.0f;
        calg->mode++;
    } else if (calg->timer < 60) {
        calg->watch.p.x += (plyr->end == 0 ? -0.005f : 0.005f) * (plyr->save.lefty ? -1.0f : 1.0f);
        calg->watch.p.z += plyr->end == 0 ? 0.005f : -0.005f;
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg187

After an error of the player's own: turns around the player, and nods at frames 31, 45 and 56
================
*/
void game_Calg187(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused as well

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.3f;
        calg->watch.t.z += plyr->end == 0 ? -0.5f : 0.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.x += (plyr->end == 0 ? 1 : -1) * (plyr->save.lefty ? -1 : 1) * -4.0f;
        calg->watch.p.y += 0.5f;
        calg->watch.p.z += plyr->end == 0 ? *(float *) "" : 0.0f;
        calg->mode++;
    } else if (calg->timer < 60) {
        calg->watch.p.z += plyr->end == 0 ? -0.05f : 0.05f;
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg188

After an error of the player's own: from the front, going away from frame 30 on
================
*/
void game_Calg188(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.z += plyr->end == 0 ? -5.0f : 5.0f;
        calg->mode++;
    } else if (calg->timer < 30) {
        // nothing under this test in the release
    } else if (calg->timer < 90) {
        calg->watch.p.x += (plyr->end == 0 ? 0.05f : -0.05f) * (plyr->save.lefty ? -1.0f : 1.0f);
        calg->watch.p.z += plyr->end == 0 ? -0.05f : 0.05f;
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg189

After a point lost, or the match lost: from high up behind, coming nearer from frame 40 on
================
*/
void game_Calg189(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.x += (plyr->end == 0 ? 1 : -1) * (plyr->save.lefty ? -1 : 1) * -0.5f;
        calg->watch.p.z += plyr->end == 0 ? -5.0f : 5.0f;
        calg->mode++;
    } else if (calg->timer < 20) {
        // nothing under this test in the release
    } else if (calg->timer < 80) {
        calg->watch.p.x += (plyr->end == 0 ? 0.1f : -0.1f) * (plyr->save.lefty ? -1.0f : 1.0f);
        calg->watch.p.y += 0.3f;
        RwV3dSub(&v, &calg->watch.t, &calg->watch.p);
        Magvec_RotateY(&v, &v, plyr->end == 0 ? -2.0f : 2.0f);
        RwV3dScale(&v, &v, 1.01f);
        RwV3dSub(&calg->watch.p, &calg->watch.t, &v);
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg192

Before the server's next point: from the front, moving along with the player for 90 frames
================
*/
void game_Calg192(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.x += END_SIGN(plyr) * HAND_SIGN(plyr) * -3.0f;
        calg->watch.p.z += -8.0f * END_SIGN(plyr);
        calg->mode++;
    } else if (calg->timer < 90) {
        calg->watch.p.x += 0.05f * END_SIGN(plyr) * HAND_SIGN(plyr);
        calg->watch.p.z -= 0.05f * END_SIGN(plyr);
        calg->watch.t.z -= 0.05f * END_SIGN(plyr);
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg193

When the players change ends: the same for 80 frames
================
*/
void game_Calg193(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.x += END_SIGN(plyr) * HAND_SIGN(plyr) * -3.0f;
        calg->watch.p.z += -8.0f * END_SIGN(plyr);
        calg->mode++;
    } else if (calg->timer < 80) {
        calg->watch.p.x += 0.05f * END_SIGN(plyr) * HAND_SIGN(plyr);
        calg->watch.p.z -= 0.05f * END_SIGN(plyr);
        calg->watch.t.z -= 0.05f * END_SIGN(plyr);
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg194

After an error of the player's own: from close behind, for face 11 from the front
================
*/
void game_Calg194(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused as well

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.z += plyr->end == 0 ? -5.0f : 5.0f;
        calg->mode++;
    } else if (calg->timer < 90) {
        calg->watch.p.z += plyr->end == 0 ? 0.02f : -0.02f;
        calg->watch.t.y += 0.005f;
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg195

After the opponent's winner, for face 4 only: from the front, rising 12 m
================
*/
void game_Calg195(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.z += -5.0f * END_SIGN(plyr);
        calg->mode++;
    } else if (calg->timer < 80) {
        calg->watch.p.x += (plyr->end == 0 ? -0.01f : 0.01f) * (plyr->save.lefty ? -1.0f : 1.0f);
        calg->watch.p.z += plyr->end == 0 ? -0.05f : 0.05f;
        calg->watch.t.z += plyr->end == 0 ? -0.03f : 0.03f;
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg196

After anything but the opponent's winner: from the front and above, coming nearer from frame 20 on
================
*/
void game_Calg196(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.z += plyr->end == 0 ? -5.0f : 5.0f;
        calg->mode++;
    } else if (calg->timer < 60) {
        calg->watch.p.x += (plyr->end == 0 ? 0.02f : -0.02f) * (plyr->save.lefty ? -1.0f : 1.0f);
        calg->watch.p.z += plyr->end == 0 ? 0.05f : -0.05f;
        calg->watch.t.y += 0.007f;
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg197

After an error of either side, only on court 1, a clay court: from behind, passing from the racket side to the other
================
*/
void game_Calg197(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.x += (plyr->end == 0 ? 1 : -1) * (plyr->save.lefty ? -1 : 1) * -3.0f;
        calg->watch.p.z += plyr->end == 0 ? -8.0f : 8.0f;
        calg->mode++;
    } else if (calg->timer < 70) {
        calg->watch.p.x += (plyr->end == 0 ? 0.05f : -0.05f) * (plyr->save.lefty ? -1.0f : 1.0f);
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg199

When the players change ends: the same as game_Calg192
================
*/
void game_Calg199(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.x += END_SIGN(plyr) * HAND_SIGN(plyr) * -3.0f;
        calg->watch.p.z += -8.0f * END_SIGN(plyr);
        calg->mode++;
    } else if (calg->timer < 90) {
        calg->watch.p.x += 0.05f * END_SIGN(plyr) * HAND_SIGN(plyr);
        calg->watch.p.z -= 0.05f * END_SIGN(plyr);
        calg->watch.t.z -= 0.05f * END_SIGN(plyr);
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg200

Before the server's next point: the same as game_Calg192, but 6 m away, not 8
================
*/
void game_Calg200(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.x += END_SIGN(plyr) * HAND_SIGN(plyr) * -3.0f;
        calg->watch.p.z += -6.0f * END_SIGN(plyr);
        calg->mode++;
    } else if (calg->timer < 90) {
        calg->watch.p.x += 0.05f * END_SIGN(plyr) * HAND_SIGN(plyr);
        calg->watch.p.z -= 0.05f * END_SIGN(plyr);
        calg->watch.t.z -= 0.05f * END_SIGN(plyr);
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg201

After a winner or an error of the player's own: from very near in front, moving to the racket side from frame 20 on
================
*/
void game_Calg201(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.z += plyr->end == 0 ? -5.0f : 5.0f;
        calg->mode++;
    } else if (calg->timer < 60) {
        calg->watch.p.z += plyr->end == 0 ? 0.05f : -0.05f;
        calg->watch.t.x += (plyr->end == 0 ? 0.01f : -0.01f) * (plyr->save.lefty ? -1.0f : 1.0f);
        calg->watch.t.y += 0.01f;
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg202

After an error of the player's own: from low in front, on the right
================
*/
void game_Calg202(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.z += plyr->end == 0 ? -5.0f : 5.0f;
        calg->mode++;
    } else if (calg->timer < 90) {
        calg->watch.p.x += (plyr->end == 0 ? -0.006f : 0.006f) * (plyr->save.lefty ? -1.0f : 1.0f);
        calg->watch.p.z += plyr->end == 0 ? 0.006f : -0.006f;
        calg->watch.t.y += 0.003f;
        calg->watch.t.z += plyr->end == 0 ? -0.012f : 0.012f;
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg203

After an error of either side: from high up behind, moving forward
================
*/
void game_Calg203(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetFocus(calg, 4.5f * 0.7f);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.y = 0.2f;
        calg->watch.p.z += plyr->end == 0 ? 5.0f : -5.0f;
        calg->mode++;
    } else if (calg->timer < 60) {
        calg->watch.p.x += (plyr->end == 0 ? 0.012f : -0.012f) * (plyr->save.lefty ? -1.0f : 1.0f);
        calg->watch.p.z += plyr->end == 0 ? -0.05f : 0.05f;
        calg->watch.t.y += -0.005f;
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg204

After an error of the player's own: from behind, looking at a point 1 m in front of the player, whom it follows
================
*/
void game_Calg204(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused
    RwFrame *frame;
    MagMtx *mtx;

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.x += (plyr->end == 0 ? 1 : -1) * (plyr->save.lefty ? -1 : 1) * -0.5f;
        calg->watch.p.z += plyr->end == 0 ? 4.0f : -4.0f;
        calg->mode++;
    }
    frame = RhSkinFrameGetFrame(game->panm[game->rply_plyr_no].skin[0], 0);
    if (frame) {
        mtx = RwFrameGetMatrix(frame);
        Rwutl_LocalTransform(&calg->watch.t, &mtx->pos);
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg205

After an error of the player's own: from low in front, moving to the left
================
*/
void game_Calg205(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.5f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.z += plyr->end == 0 ? -5.0f : 5.0f;
        calg->mode++;
    } else if (calg->timer < 90) {
        calg->watch.p.x += plyr->end == 0 ? -0.05f : 0.05f;
        calg->watch.p.y += 0.1f;
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg210

After a winner, or the match won: from in front and above, coming down
================
*/
void game_Calg210(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.3f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.z += plyr->end == 0 ? -4.0f : 4.0f;
        calg->mode++;
    } else if (calg->timer < 90) {
        calg->watch.p.x += (plyr->end == 0 ? 0.01f : -0.01f) * (plyr->save.lefty ? -1.0f : 1.0f);
        calg->watch.p.z += plyr->end == 0 ? 0.03f : -0.03f;
        calg->watch.t.y += 0.006f;
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg211

After a winner: from the front, turning around the player from frame 10 on. How far depends on the player's angle
================
*/
void game_Calg211(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused as well

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->watch.t = plyr->p;
        calg->watch.t.y = MAX(1.75f, plyr->save.height) - 0.2f;
        calg->watch.p = calg->watch.t;
        calg->watch.p.y += 0.3f;
        calg->watch.p.z += plyr->end == 0 ? -5.0f : 5.0f;
        calg->mode++;
    } else if (calg->timer < 30) {
        // nothing under this test in the release
    } else if (calg->timer < 60) {
        calg->watch.p.z += plyr->end == 0 ? 0.04f : -0.04f;
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg207A

The table has animations for these three, but nothing chooses them
================
*/
void game_Calg207A(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    MagVec tmp;
    MagMtx tmp_mtx;
    MagVec tmp_vec;
    MagVec target_vec;
    int cur;

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 0.0f, 0.0f);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->cam->p = game_calg_boy_wall[game->court_type][0];
        calg->cam->r = game_calg_boy_wall[game->court_type][1];

        SET_VECTOR(&tmp_vec, 0.0f, 0.0f, 1.0f);
        Magmtx_InitMatrix(&tmp_mtx);
        Magmtx_Translate(&tmp_mtx, &calg->cam->p);
        Magmtx_RotateZXY(&tmp_mtx, &calg->cam->r);
        Magmtx_Transform(&tmp_mtx, &target_vec, &tmp_vec);

        tmp = game_GetBoy3Pos(game);
        calg->watch.p = calg->cam->p;
        calg->watch.t = target_vec;
        RhSkinAnimDirectStartAnim(game->boy_skin[2], "m207a", 0.0f, 1000.0f, 2.2f, 1.0f, 0, 1);
        RhSkinAnimAddTime(game->boy_skin[2], 1000.0f / 60.0f);

        SET_VECTOR(&game->ball.p, tmp.x, 3.73f, tmp.z + 20.0f);
        SET_VECTOR(&game->ball.p0, tmp.x, 3.73f, tmp.z + 20.0f);
        SET_VECTOR(&game->ball.v, 0.0f, 0.0f, -0.46f);
        SET_VECTOR(&game->ball.r, 0.0f, 0.0f, 0.0f);
        game->ball.rs = 0.0f;
        BALL_InitShot(&game->ball);
        game->ball.stat = 4;

        calg->mode++;
    } else if (calg->timer < 22) {
        // nothing under this test in the release
    } else if (RhSkinAnimIsPlaying(game->boy_skin[2])) {
        RhSkinAnimAddTime(game->boy_skin[2], 1000.0f / 60.0f);
    }

    cur = RhSkinAnimGetCurrentAnimFrame(game->boy_skin[2]);
    if (cur >= 54 || !RhSkinAnimIsPlaying(game->boy_skin[2])) {
        game_SetBallInHandBoy(game, 2);
    } else {
        BALL_Move(&game->ball, 0.0f, 1);
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg207B
================
*/
void game_Calg207B(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    MagVec tmp;
    MagMtx tmp_mtx;
    MagVec tmp_vec;
    MagVec target_vec;
    int cur;

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 0.0f, 0.0f);
        SET_VECTOR(&calg->watch.yd, 0.0f, 1.0f, 0.0f);
        calg->cam->p = game_calg_boy_wall[game->court_type][0];
        calg->cam->r = game_calg_boy_wall[game->court_type][1];

        SET_VECTOR(&tmp_vec, 0.0f, 0.0f, 1.0f);
        Magmtx_InitMatrix(&tmp_mtx);
        Magmtx_Translate(&tmp_mtx, &calg->cam->p);
        Magmtx_RotateZXY(&tmp_mtx, &calg->cam->r);
        Magmtx_Transform(&tmp_mtx, &target_vec, &tmp_vec);

        tmp = game_GetBoy3Pos(game);
        calg->watch.p = calg->cam->p;
        calg->watch.t = target_vec;
        RhSkinAnimDirectStartAnim(game->boy_skin[2], "m207b", 0.0f, 1000.0f, 1.9f, 1.0f, 0, 1);

        SET_VECTOR(&game->ball.p, tmp.x, tmp.y, tmp.z);

        SET_VECTOR(&game->ball.v, -SIGN(tmp.x) * 0.3f, 0.08f, 0.26f);
        game->ball.stat = 4;
        BALL_InitShot(&game->ball);

        calg->mode++;
    } else if (calg->timer < 30) {
        // nothing under this test in the release
    } else if (calg->timer < 60) {
        // nothing under this test in the release
    }

    if (RhSkinAnimIsPlaying(game->boy_skin[2])) {
        RhSkinAnimAddTime(game->boy_skin[2], 1000.0f / 60.0f);
    }
    cur = RhSkinAnimGetCurrentAnimFrame(game->boy_skin[2]);
    if (cur >= 120) {
        BALL_Move(&game->ball, 0.0f, 1);
    } else {
        game_SetBallInHandBoy(game, 2);
    }
    CALG_SetCamByView(calg);
}

/*
================
game_Calg207C
================
*/
void game_Calg207C(Calg *calg)
{
    Game *game;
    PLYR *plyr;
    MagVec v;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    MagVec tmp;
    MagMtx tmp_mtx;
    MagVec tmp_vec;
    MagVec target_vec;
    int cur;

    game = calg->ptr[0];
    plyr = &game->plyr[game->rply_plyr_no];
    if (calg->mode == 0) {
        CALG_SetDefaultFocus(calg);
        SET_VECTOR(&calg->watch.yd, 0.0f, 0.0f, 0.0f);
        calg->cam->p = game_calg_boy_net[game->court_type][0];
        calg->cam->r = game_calg_boy_net[game->court_type][1];

        SET_VECTOR(&tmp_vec, 0.0f, 0.0f, 1.0f);
        Magmtx_InitMatrix(&tmp_mtx);
        Magmtx_Translate(&tmp_mtx, &calg->cam->p);
        Magmtx_RotateZXY(&tmp_mtx, &calg->cam->r);
        Magmtx_Transform(&tmp_mtx, &target_vec, &tmp_vec);

        tmp = game_GetBoyPos(game);
        calg->watch.p = calg->cam->p;
        calg->watch.t = target_vec;

        SET_VECTOR(&game->ball.p, tmp.x + SIGN(tmp.x) * 0.2f, 0.1f, tmp.z);
        SET_VECTOR(&game->ball.v, 0.0f, 0.012f, 0.3f);
        game->ball.stat = 4;
        BALL_InitShot(&game->ball);
        calg->mode++;
    } else if (calg->timer < 5) {
        // nothing under this test in the release
    } else if (RhSkinAnimIsPlaying(game->boy_skin[0])) {
        RhSkinAnimAddTime(game->boy_skin[0], 1000.0f / 60.0f);
    }

    cur = RhSkinAnimGetCurrentAnimFrame(game->boy_skin[0]);
    if (cur >= 94) {
        BALL_Move(&game->ball, 0.0f, 1);
    } else {
        game_SetBallInHandBoy(game, 0);
    }
    CALG_SetCamByView(calg);
}

/*
================
game_CalgExec

Runs all cameras, and gives a new one the default settings first. When the game is paused, only the debug pad's camera moves
(-3, CALG_PadControl). -2 is CALG_Keep
================
*/
void game_CalgExec(Game *game)
{
    int i;
    static CalgFunc *game_calg_tbl[49] = {
        game_CalgAll, game_CalgBustShot, game_CalgMinamitaniA, game_CalgMinamitaniB, game_CalgMinamitaniC,
        game_CalgMinamitaniD, game_CalgWatchPlayer, game_CalgService, game_CalgService2, game_CalgBirdView,
        game_CalgWideAll, game_CalgChaseBall, game_CalgBehindPlayer, game_CalgIntroVs, game_CalgRplyFixed,
        game_CalgLookDown, game_Calg175, game_Calg176, game_Calg177, game_Calg178, game_Calg179, game_Calg180,
        game_Calg181, game_Calg182, game_Calg183, game_Calg184, game_Calg185, game_Calg186, game_Calg187,
        game_Calg188, game_Calg189, game_Calg192, game_Calg193, game_Calg194, game_Calg195, game_Calg196,
        game_Calg197, game_Calg199, game_Calg200, game_Calg201, game_Calg202, game_Calg203, game_Calg204,
        game_Calg205, game_Calg210, game_Calg211, game_Calg207A, game_Calg207B, game_Calg207C
    };

    for (i = 0; i < 4; i++) {
        if (game->calg[i].alg_no == -3) {
            if (game->cam_idx != i) {
                continue;
            }
        } else if (game->pause_mode & 1) {
            continue;
        }

        CALG_Exec(&game->calg[i], game_calg_tbl);
        CAM_SetRwCamera(game->calg[i].cam);
    }
}
