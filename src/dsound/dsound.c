// dsound.c -- the game's sound data by language, and a debug menu to try it out

#include "common.h"

static u_char sound_jam_vol_1[] = { 255, 255, 255, 255 };
static u_char sound_jam_vol_2[] = { 255 };
static int sound_jam_use_1[] = { 2, 2, 1, 1, 1, 1, 1, 1, 1 };
static int sound_jam_use_2[] = { 0, 0, 0 };
static u_int sound_bds_size_1[5] = { 1602016, 1193920, 888304, 814608 };
static u_int sound_hds_size_1[5] = { 19264, 13968, 10976, 10160 };
static u_int sound_sqs_size_1[5] = { 19264, 13968, 10976, 10160 };
static u_int sound_bds_size_2[5] = { 1602016, 1193920, 888304, 814608 };
static u_int sound_hds_size_2[5] = { 19264, 13968, 10976, 10160 };
static u_int sound_sqs_size_2[5] = { 19264, 13968, 10976, 10160 };
static int sound_vgs_size_1[447] = {
    13829600, 13807056, 13789104, 13762400, 13742768, 13721888, 13700592, 13680128, 13645088, 13612544, 13580000,
    13550784, 13529072, 0xCE2000, 13478144, 13449344, 13418048, 13388000, 13355872, 13323744, 13297232, 13273280,
    13253600, 13225808, 13193328, 13160416, 13132192, 13095440, 13068928, 13036864, 13006944, 12981280, 12946656,
    12913312, 12882528, 12856864, 12826512, 12798928, 12755040, 12717344, 12681328, 12643072, 12622800, 12600832,
    12578304, 12549040, 12504592, 12461264, 0xBD8000, 12376880, 12348176, 12320032, 12286832, 12253632, 12213120,
    12179920, 12150096, 12124192, 12094368, 12070720, 12034704, 11999808, 11957040, 11901920, 11849040, 11829920,
    11808464, 11785584, 11759840, 11733840, 11704992, 11687232, 11664400, 11634928, 11607664, 11576528, 11545408,
    11510000, 11478096, 11442688, 11406512, 11372672, 11338832, 11306928, 11290560, 11271472, 11248512, 11219616,
    11190416, 11156960, 11131712, 11100304, 11069488, 11029584, 10991152, 10956560, 10923648, 10869552, 10832176,
    10778640, 10741824, 10701664, 10660944, 10616320, 10569472, 10508144, 10461856, 10419472, 10365936, 10320768,
    10274480, 10245472, 10199184, 10162928, 10133920, 10088752, 10050272, 10004176, 9961920, 9914288, 9868960,
    9799824, 9737600, 9691760, 9631568, 9594816, 9559344, 9527280, 9503328, 9473408, 9442624, 9412272, 9370816,
    9340032, 9290032, 9236192, 9201136, 9175296, 9142384, 9119712, 9086368, 9059008, 9036336, 8997872, 8956416,
    8924352, 8891872, 8864512, 8837568, 8798256, 8745280, 8703424, 8662736, 8620880, 8576704, 8544720, 8519712,
    8464496, 8415680, 8366272, 8340688, 8315104, 8285440, 8257520, 8233664, 8209232, 8191776, 8168512, 8136528,
    8102224, 8077216, 8053360, 8019056, 7989392, 7960896, 7940528, 7919584, 7894000, 7871312, 7849200, 7831152,
    7811952, 7792160, 7772960, 7726288, 7693808, 7664736, 7642064, 7620672, 7579648, 7552288, 7515536, 7483472,
    7458240, 7429600, 7397968, 7367184, 7344096, 7315872, 7280816, 7253872, 7230352, 7204688, 7160672, 7114528,
    7084848, 7063776, 7026928, 6987200, 6947008, 6905376, 6863744, 6840272, 6812976, 6791424, 6767008, 6741152,
    6719600, 6689440, 6645424, 6609536, 6546384, 6499984, 6456384, 6430800, 6402880, 6361616, 6318016, 6285536,
    6250064, 6212448, 6178672, 6139776, 6114976, 6080784, 6050000, 6015376, 5988864, 5957664, 5930304, 5902944,
    5871552, 5839568, 5796560, 5751216, 5717488, 5675056, 5626240, 5583808, 5540208, 5504160, 5466368, 5431488,
    5396608, 5372752, 5346000, 5312272, 5280880, 5247744, 5198336, 5151264, 5112320, 5076864, 5047792, 5017552,
    4986160, 4952432, 4917568, 4889680, 4861792, 0x49D000, 4817600, 4795504, 4768384, 4731600, 4703312, 4677360,
    4650624, 4621264, 4590928, 4571888, 4554928, 4531120, 4507008, 4472528, 4454080, 4430688, 4410704, 4380144,
    4349248, 4334384, 4317472, 4298688, 4283984, 4264496, 4236944, 4205152, 4188336, 4170688, 4149520, 4130192,
    4102368, 4069024, 4031776, 4016800, 3991040, 3959072, 3934000, 3906624, 3879488, 3858688, 3835680, 3794432,
    3746144, 3691888, 3636352, 3589344, 3568032, 3541680, 3517920, 3493504, 3467200, 3445008, 3427872, 3401248,
    3373984, 3348304, 3326112, 3299168, 3276016, 3253184, 3231616, 3201088, 3179360, 3151760, 3119776, 3102448,
    3073392, 3041984, 3013808, 2986208, 2971504, 2955936, 2927760, 2900160, 2859664, 2822976, 2790992, 2762224,
    2732000, 2702064, 2680784, 2648608, 2616144, 2592912, 2560448, 2521552, 2500832, 2478704, 2447360, 2424128,
    2398928, 2371776, 2347424, 2320272, 2292560, 2261488, 2232656, 2203552, 2173040, 2162384, 2149200, 2120368,
    2089024, 2069984, 2050000, 2032544, 2005280, 1975168, 1953920, 1932992, 1920928, 1907280, 1891408, 1876496,
    1848288, 1821024, 1793760, 1765552, 1739872, 1713248, 1689152, 1662528, 1635264, 1607376, 1577264, 1554752,
    1507872, 1458768, 1428336, 1398864, 1379200, 1356368, 1336384, 1311648, 1288496, 1266608, 1245680, 1224752,
    1197808, 1171808, 1144544, 1118224, 1094768, 1069088, 1042784, 1018048, 970848, 922384, 902400, 880208, 854848,
    827584, 780432, 746128, 718256, 671824, 618960, 571088, 529552, 0x7B000, 476640, 439408, 402160, 362704,
    317248, 271488, 222976, 176512, 128000, 110576, 95440, 79344, 65440, 49568, 31056
};
static int sound_vgs_size_2[447] = {
    13829600, 13807056, 13789104, 13762400, 13742768, 13721888, 13700592, 13680128, 13645088, 13612544, 13580000,
    13550784, 13529072, 0xCE2000, 13478144, 13449344, 13418048, 13388000, 13355872, 13323744, 13297232, 13273280,
    13253600, 13225808, 13193328, 13160416, 13132192, 13095440, 13068928, 13036864, 13006944, 12981280, 12946656,
    12913312, 12882528, 12856864, 12826512, 12798928, 12755040, 12717344, 12681328, 12643072, 12622800, 12600832,
    12578304, 12549040, 12504592, 12461264, 0xBD8000, 12376880, 12348176, 12320032, 12286832, 12253632, 12213120,
    12179920, 12150096, 12124192, 12094368, 12070720, 12034704, 11999808, 11957040, 11901920, 11849040, 11829920,
    11808464, 11785584, 11759840, 11733840, 11704992, 11687232, 11664400, 11634928, 11607664, 11576528, 11545408,
    11510000, 11478096, 11442688, 11406512, 11372672, 11338832, 11306928, 11290560, 11271472, 11248512, 11219616,
    11190416, 11156960, 11131712, 11100304, 11069488, 11029584, 10991152, 10956560, 10923648, 10869552, 10832176,
    10778640, 10741824, 10701664, 10660944, 10616320, 10569472, 10508144, 10461856, 10419472, 10365936, 10320768,
    10274480, 10245472, 10199184, 10162928, 10133920, 10088752, 10050272, 10004176, 9961920, 9914288, 9868960,
    9799824, 9737600, 9691760, 9631568, 9594816, 9559344, 9527280, 9503328, 9473408, 9442624, 9412272, 9370816,
    9340032, 9290032, 9236192, 9201136, 9175296, 9142384, 9119712, 9086368, 9059008, 9036336, 8997872, 8956416,
    8924352, 8891872, 8864512, 8837568, 8798256, 8745280, 8703424, 8662736, 8620880, 8576704, 8544720, 8519712,
    8464496, 8415680, 8366272, 8340688, 8315104, 8285440, 8257520, 8233664, 8209232, 8191776, 8168512, 8136528,
    8102224, 8077216, 8053360, 8019056, 7989392, 7960896, 7940528, 7919584, 7894000, 7871312, 7849200, 7831152,
    7811952, 7792160, 7772960, 7726288, 7693808, 7664736, 7642064, 7620672, 7579648, 7552288, 7515536, 7483472,
    7458240, 7429600, 7397968, 7367184, 7344096, 7315872, 7280816, 7253872, 7230352, 7204688, 7160672, 7114528,
    7084848, 7063776, 7026928, 6987200, 6947008, 6905376, 6863744, 6840272, 6812976, 6791424, 6767008, 6741152,
    6719600, 6689440, 6645424, 6609536, 6546384, 6499984, 6456384, 6430800, 6402880, 6361616, 6318016, 6285536,
    6250064, 6212448, 6178672, 6139776, 6114976, 6080784, 6050000, 6015376, 5988864, 5957664, 5930304, 5902944,
    5871552, 5839568, 5796560, 5751216, 5717488, 5675056, 5626240, 5583808, 5540208, 5504160, 5466368, 5431488,
    5396608, 5372752, 5346000, 5312272, 5280880, 5247744, 5198336, 5151264, 5112320, 5076864, 5047792, 5017552,
    4986160, 4952432, 4917568, 4889680, 4861792, 0x49D000, 4817600, 4795504, 4768384, 4731600, 4703312, 4677360,
    4650624, 4621264, 4590928, 4571888, 4554928, 4531120, 4507008, 4472528, 4454080, 4430688, 4410704, 4380144,
    4349248, 4334384, 4317472, 4298688, 4283984, 4264496, 4236944, 4205152, 4188336, 4170688, 4149520, 4130192,
    4102368, 4069024, 4031776, 4016800, 3991040, 3959072, 3934000, 3906624, 3879488, 3858688, 3835680, 3794432,
    3746144, 3691888, 3636352, 3589344, 3568032, 3541680, 3517920, 3493504, 3467200, 3445008, 3427872, 3401248,
    3373984, 3348304, 3326112, 3299168, 3276016, 3253184, 3231616, 3201088, 3179360, 3151760, 3119776, 3102448,
    3073392, 3041984, 3013808, 2986208, 2971504, 2955936, 2927760, 2900160, 2859664, 2822976, 2790992, 2762224,
    2732000, 2702064, 2680784, 2648608, 2616144, 2592912, 2560448, 2521552, 2500832, 2478704, 2447360, 2424128,
    2398928, 2371776, 2347424, 2320272, 2292560, 2261488, 2232656, 2203552, 2173040, 2162384, 2149200, 2120368,
    2089024, 2069984, 2050000, 2032544, 2005280, 1975168, 1953920, 1932992, 1920928, 1907280, 1891408, 1876496,
    1848288, 1821024, 1793760, 1765552, 1739872, 1713248, 1689152, 1662528, 1635264, 1607376, 1577264, 1554752,
    1507872, 1458768, 1428336, 1398864, 1379200, 1356368, 1336384, 1311648, 1288496, 1266608, 1245680, 1224752,
    1197808, 1171808, 1144544, 1118224, 1094768, 1069088, 1042784, 1018048, 970848, 922384, 902400, 880208, 854848,
    827584, 780432, 746128, 718256, 671824, 618960, 571088, 529552, 0x7B000, 476640, 439408, 402160, 362704,
    317248, 271488, 222976, 176512, 128000, 110576, 95440, 79344, 65440, 49568, 31056
};
static SoundStrData sound_str_data[14] = {
    { "\\SOUND\\PRINCE.INT;1", 1 },
    { "\\SOUND\\POP.INT;1", 1 },
    { "\\SOUND\\AZIA.INT;1", 1 },
    { "\\SOUND\\TECNO.INT;1", 1 },
    { "\\SOUND\\TEKKEN.INT;1", 1 },
    { "\\SOUND\\CRAZY.INT;1", 1 },
    { "\\SOUND\\DORAMA.INT;1", 1 },
    { "\\SOUND\\LATIN.INT;1", 1 },
    { "\\SOUND\\TANGO.INT;1", 1 },
    { "\\SOUND\\WARUTSU.INT;1", 1 },
    { "\\SOUND\\SYUHEN.INT;1", 1 },
    { "\\SOUND\\GOVER.INT;1", 1 },
    { "\\SOUND\\ENDING.INT;1", 1 },
    { NULL, -1 }
};
static char *sound_file_name[2][3] = {
    { "cdrom0:/sound/tennis_h.vgs", "\\SOUND\\TENNIS_B.VGS;1", "cdrom0:/sound/golfplay.sqs" },
    { "cdrom0:/sound/golfplay.hds", "cdrom0:/sound/golfplay.bds", "cdrom0:/sound/golfplay.sqs" }
};
static SoundData sound_data[2] = {
    {
        "cdrom0:/sound/tennis_h.vgs", "\\SOUND\\TENNIS_B.VGS;1", "cdrom0:/sound/golfplay.sqs",
        "\\SOUND\\TEN_NRT.VGS;1", sound_jam_vol_1, (u_int *) sound_jam_use_1, sound_bds_size_1, sound_hds_size_1,
        sound_sqs_size_1, (u_int *) sound_vgs_size_1, 40960, 0x50000, sound_str_data
    },
    {
        "cdrom0:/sound/golfplay.hds", "cdrom0:/sound/golfplay.bds", "cdrom0:/sound/golfplay.sqs",
        "\\SOUND\\GOLFENG2.VGS;1", sound_jam_vol_2, (u_int *) sound_jam_use_2, sound_bds_size_2, sound_hds_size_2,
        sound_sqs_size_2, (u_int *) sound_vgs_size_2, 40960, 0x50000, sound_str_data
    }
};
static int dsound_jam_program_num[4] = { 14, 21, 3, -997 };
static char *dsound_se_name[4][128] = {
    {
        "DSOUND_SE_SHOT_FLAT_H", "DSOUND_SE_SHOT_FLAT_N", "DSOUND_SE_SHOT_SPIN", "DSOUND_SE_SHOT_SLICE",
        "DSOUND_SE_SMASH_H", "DSOUND_SE_SMASH_N", "DSOUND_SE_BORE_H", "DSOUND_SE_BORE_N", "DSOUND_SE_LOB",
        "DSOUND_SE_SERVE_FLAT_H", "DSOUND_SE_SERVE_FLAT_N", "DSOUND_SE_SERVE_SPIN", "DSOUND_SE_SERVE_SLICE",
        "DSOUND_SE_DAMMY_1"
    },
    {
        "DSOUND_SE_BOUND_HARD", "DSOUND_SE_BOUND_GRASS", "DSOUND_SE_BOUND_CLAY", "DSOUND_SE_BOUND_ROOM",
        "DSOUND_SE_DAMMY_2", "DSOUND_SE_HIT_NET", "DSOUND_SE_HIT_PAUL", "DSOUND_SE_HIT_FENCE", "DSOUND_SE_DAMMY_3",
        "DSOUND_SE_SPIKE_HARD", "DSOUND_SE_SPIKE_GRASS", "DSOUND_SE_SPIKE_CLAY_SHORT", "DSOUND_SE_SPIKE_CLAY_LONG",
        "DSOUND_SE_SPIKE_ROOM", "DSOUND_SE_DAMMY_4", "DSOUND_SE_ETC_HOISTLE", "DSOUND_SE_ETC_HANDCLUP_SMALL",
        "DSOUND_SE_ETC_HANDCLUP_BIG", "DSOUND_SE_ETC_AHH", "DSOUND_SE_ETC_OHH", "DSOUND_JAM_1_NUM"
    },
    { "DSOUND_SE_SYS_DECIDE", "DSOUND_SE_SYS_CHOICE", "DSOUND_SE_SYS_CANSEL", "DSOUND_JAM_2_NUM" },
    {
        "DSOUND_SE_VOICE_0_15", "DSOUND_SE_VOICE_0_30", "DSOUND_SE_VOICE_0_40", "DSOUND_SE_VOICE_15_0",
        "DSOUND_SE_VOICE_15_ALL", "DSOUND_SE_VOICE_15_30", "DSOUND_SE_VOICE_15_40", "DSOUND_SE_VOICE_30_0",
        "DSOUND_SE_VOICE_30_15", "DSOUND_SE_VOICE_30_30", "DSOUND_SE_VOICE_30_40", "DSOUND_SE_VOICE_40_0",
        "DSOUND_SE_VOICE_40_15", "DSOUND_SE_VOICE_40_30", "DSOUND_SE_VOICE_DUCE", "DSOUND_SE_VOICE_GAME",
        "DSOUND_SE_VOICE_AD_SERVER", "DSOUND_SE_VOICE_AD_RECIEVER", "DSOUND_SE_VOICE_GAMESET",
        "DSOUND_SE_VOICE_DAMMY_1", "DSOUND_SE_VOICE_B_OUT", "DSOUND_SE_VOICE_B_LET", "DSOUND_SE_VOICE_B_FAULT",
        "DSOUND_SE_VOICE_DAMMY_2", "DSOUND_SE_VOICE_0", "DSOUND_SE_VOICE_1", "DSOUND_SE_VOICE_2",
        "DSOUND_SE_VOICE_3", "DSOUND_SE_VOICE_4", "DSOUND_SE_VOICE_5", "DSOUND_SE_VOICE_6", "DSOUND_SE_VOICE_7",
        "DSOUND_SE_VOICE_8", "DSOUND_SE_VOICE_9", "DSOUND_SE_VOICE_10", "DSOUND_JAM_3_NUM"
    }
};
static int dsound_stage;
static char sound_file_name_buff[3][128];

/*
================
DSOUND_InitModule
================
*/
void DSOUND_InitModule(void)
{
    sceSifInitRpc(0);
    sceSifInitIopHeap();
    sound_LoadModule();

    Sound_Init();
}

/*
================
DSOUND_DebugPrint
================
*/
void DSOUND_DebugPrint(void)
{
    printf("DSOUND > -hds_name-[%s]\n", sound_data[dsound_stage].hds_name);
    printf("DSOUND > -bds_name-[%s]\n", sound_data[dsound_stage].bds_name);
    printf("DSOUND > -sqs_name-[%s]\n", sound_data[dsound_stage].sqs_name);
}

/*
================
DSOUND_InitData

Loads the sound data of a language: 0 Japanese, 1 English, 2 French, 3 German
================
*/
void DSOUND_InitData(int stage_no)
{
    int i;
    static int first = 1;
    SoundData tmp_sound_data;

    dsound_stage = stage_no;

    for (i = 0; i < 3; i++) {
        strcpy(sound_file_name_buff[i], sound_file_name[stage_no][i]);

        Cdrom_ConvCdFname(sound_file_name_buff[i], 1);

        printf("DSOUND > -name-[%s]\n", sound_file_name_buff[i]);
    }

    tmp_sound_data = sound_data[stage_no];
    tmp_sound_data.hds_name = sound_file_name_buff[0];
    tmp_sound_data.bds_name = sound_file_name_buff[1];
    tmp_sound_data.sqs_name = sound_file_name_buff[2];

    for (i = 0; i < 4; i++) {
        printf("DSOUND > -str_name-[%s] -str_type-[%d]\n", sound_data[stage_no].str_data[i].name,
                sound_data[stage_no].str_data[i].type);
    }

    Sound_InitData(&tmp_sound_data);

    if (first) {
        first = 0;
    }
}

/*
================
DSOUND_DebugMenuSe

Sound effects. Right and left choose the bank, up and down the effect, triangle and cross the pitch, and circle plays
it. flgFirst starts the menu afresh
================
*/
void DSOUND_DebugMenuSe(int flgFirst)
{
    static int prev_jam_no;
    static int prev_se_no;
    static int prev_pitch;
    static int se_no;
    static int jam_no;
    static int pitch;

    if (flgFirst) {
        prev_jam_no = -1;
        prev_se_no = -1;
        prev_pitch = -1;

        se_no = 0;
        jam_no = 0;
        pitch = 60;
    }

    if (IPT_dbg_pad->btn_r & 0x2000) {
        if (++jam_no >= 4) {
            jam_no = 0;
        }
        pitch = 60;
        se_no = 0;
    } else if (IPT_dbg_pad->btn_r & 0x8000) {
        if (--jam_no < 0) {
            jam_no = 3;
        }
        pitch = 60;
        se_no = 0;
    }

    if (IPT_dbg_pad->btn_r & 0x1000) {
        if (++se_no == dsound_jam_program_num[jam_no]) {
            se_no = 0;
        }
    } else if (IPT_dbg_pad->btn_r & 0x4000) {
        if (--se_no < 0) {
            se_no = dsound_jam_program_num[jam_no] - 1;
        }
    }

    if (IPT_dbg_pad->btn_r & 0x10) {
        if (++pitch == 128) {
            pitch = 0;
        }
    } else if (IPT_dbg_pad->btn_r & 0x40) {
        if (--pitch < 0) {
            pitch = 127;
        }
    }

    if (IPT_dbg_pad->btn_r & 0x20) {
        Sound_PlaySeParam(jam_no * 1000 + se_no, 127, pitch, 64);
    }

    if (prev_jam_no != jam_no || prev_se_no != se_no || prev_pitch != pitch) {
        printf("dsound_se_name[ %s ] pitch[ %d ]\n", dsound_se_name[jam_no][se_no], pitch);
    }

    prev_jam_no = jam_no;
    prev_se_no = se_no;
    prev_pitch = pitch;
}

/*
================
DSOUND_DebugMenuStream

Music. Up and down choose the stream, circle plays it, cross stops it
================
*/
void DSOUND_DebugMenuStream(int flgFirst)
{
    static int prev_stream_no;
    static int stream_no;

    if (flgFirst) {
        prev_stream_no = -1;
        stream_no = 0;
    }

    if (IPT_dbg_pad->btn_r & 0x1000) {
        if (++stream_no >= 13) {
            stream_no = 0;
        }
    } else if (IPT_dbg_pad->btn_r & 0x4000) {
        if (--stream_no < 0) {
            stream_no = 12;
        }
    }

    if (IPT_dbg_pad->btn_r & 0x20) {
        Sound_PlayStream(stream_no, 0);
    }

    if (IPT_dbg_pad->btn_r & 0x40) {
        Sound_StopStream(stream_no);
    }

    if (prev_stream_no != stream_no) {
        printf("stream_no[ %d ]\n", stream_no);
    }

    prev_stream_no = stream_no;
}

/*
================
DSOUND_DebugMenuVag

Voice clips. Up and down choose the clip, circle plays it, cross stops it
================
*/
void DSOUND_DebugMenuVag(int flgFirst)
{
    static int prev_vag_no;
    static int vag_no;

    if (flgFirst) {
        prev_vag_no = -1;
        vag_no = 0;
    }

    if (IPT_dbg_pad->btn_r & 0x1000) {
        if (++vag_no >= 446) {
            vag_no = 0;
        }
    } else if (IPT_dbg_pad->btn_r & 0x4000) {
        if (--vag_no < 0) {
            vag_no = 445;
        }
    }

    if (IPT_dbg_pad->btn_r & 0x20) {
        Sound_RequestVagPlay(vag_no);
    }

    if (IPT_dbg_pad->btn_r & 0x40) {
        Sound_ClearVagRequest();
    }

    if (prev_vag_no != vag_no) {
        printf("vag_no[ %d ]\n", vag_no);
    }

    prev_vag_no = vag_no;
}

/*
================
DSOUND_DebugMenu

Shows the three menus in turn: select goes on to the next, start leaves. Nobody calls it in this release
================
*/
void DSOUND_DebugMenu(void)
{
    int mode = 0;
    int first = 1;

    while (1) {
        IPT_Exec();
        Sound_Exec();

        if (IPT_dbg_pad->btn_r & 0x100) {
            DSOUND_InitData(0);
            mode++;
            mode %= 3;
            first = 1;

            printf("DEBUG_MODE[ %d ]\n", mode);
        }

        if (IPT_dbg_pad->btn_r & 0x800) {
            break;
        }

        switch (mode) {
        case 0:
            DSOUND_DebugMenuSe(first);
            break;
        case 1:
            DSOUND_DebugMenuStream(first);
            break;
        case 2:
            DSOUND_DebugMenuVag(first);
            break;
        case 3:
            break;
        }

        if (first) {
            first = 0;
        }
        MAIN_WaitVSync(1);
    }
}

/*
================
DSOUND_Exec
================
*/
void DSOUND_Exec(void)
{
    Sound_Exec();
}

/*
================
DSOUND_Quit
================
*/
void DSOUND_Quit(void)
{
}
