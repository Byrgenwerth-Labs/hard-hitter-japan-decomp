// layobjsp.c -- draft

#include "common.h"

static int alpha_blend_tbl[6] = { 1, 2, 5, 6, 7, 8 };
Layobj *layobj_buf[512];
short layobj_disp_no_ary[512];
LayobjKF layobj_disp_kf_ary[512];

/*
================
Layobj_TermData
================
*/
void Layobj_TermData(void)
{
    int i;

    for (i = 0; i < 512; i++) {
        layobj_buf[i] = NULL;
    }
}

/*
================
Layobj_InitData
================
*/
int Layobj_InitData(void *data)
{
    int n;
    int m;
    int i;
    int j;
    int k;
    Layobj *obj;
    LayobjKF *kf;
    LayobjKF *prev;
    char str[64];

    n = *(int *) data;
    data = (void *) ((int) data + 8);
    obj = data;
    for (i = 0; i <= n; i++) {
        layobj_buf[i] = obj;
        if (obj->use) {
            kf = (LayobjKF *) (obj + 1);
            for (m = 0; m < 16; m++) {
                obj->kf_top[m] = NULL;
                prev = NULL;
                for (j = 0; j < obj->kf_num[m]; j++) {
                    if (!prev) {
                        obj->kf_top[m] = kf;
                    } else {
                        prev->next = kf;
                    }
                    kf->prev = prev;
                    kf->next = NULL;
                    strncpy(str, kf->name, 15);
                    str[15] = '\0';
                    for (k = 0; str[k]; k++) {
                        if (str[k] == '.') {
                            str[k] = '\0';
                            break;
                        }
                    }

                    kf->tex = (RwTexture *) Spr_GetSprInfoByName(str);
                    if (!kf->tex) {
                        // nothing under this test in the release
                    }

                    prev = kf;
                    kf++;
                }
            }
            obj->mode = 0;
            obj->time = 0;
            obj = (Layobj *) kf;
        } else {
            obj++;
        }
    }
    for (; i < 512; i++) {
        layobj_buf[i] = NULL;
    }
    return n;
}

/*
================
Layobj_Disp
================
*/
Layobj *Layobj_Disp(int no)
{
    int n;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int m;    // unused as well
    int i;    // unused as well
    int j;    // unused as well
    int k;    // unused as well
    Layobj *obj;
    LayobjKF tmp_kf;

    obj = layobj_buf[no];
    if (!obj) {
        return NULL;
    }
    if (!obj->use) {
        return NULL;
    }
    if (Layobj_MakeFrameInfo(obj, &tmp_kf) < 0) {
        return NULL;
    }
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *) alpha_blend_tbl[tmp_kf.dst_alpha]);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *) alpha_blend_tbl[tmp_kf.src_alpha]);
    ((SprInfo *) tmp_kf.tex)->col = tmp_kf.col;
    if (tmp_kf.kx == 1.0f && tmp_kf.ky == 1.0f && tmp_kf.rot == 0.0f) {
        Spr_NormSpr((SprInfo *) tmp_kf.tex, tmp_kf.p.x, tmp_kf.p.y, tmp_kf.p.z, tmp_kf.col.alpha);
    } else {
        Spr_RotScaleSpr((SprInfo *) tmp_kf.tex, tmp_kf.p.x, tmp_kf.p.y, tmp_kf.p.z, tmp_kf.cx, tmp_kf.cy, tmp_kf.kx,
                tmp_kf.ky, tmp_kf.rot_cx, tmp_kf.rot_cy, -tmp_kf.rot, 0, tmp_kf.col.alpha);
    }

    return obj;
}

/*
================
layobj_LayerCmpr
================
*/
int layobj_LayerCmpr(void *p1, void *p2)
{
    int layer1;
    int layer2;

    layer1 = layobj_disp_kf_ary[*(short *) p1].layer_no;
    layer2 = layobj_disp_kf_ary[*(short *) p2].layer_no;
    if (layer1 == layer2) {
        return 0;
    } else if (layer1 < layer2) {
        return 1;
    } else {
        return -1;
    }
}

/*
================
Layobj_DispAll
================
*/
void Layobj_DispAll(void)
{
    Layobj *obj;
    LayobjKF *kf;
    SprInfo *spr;
    int i;
    int n;
    int layer;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int dst_alpha;
    int src_alpha;

    for (i = 0;; i++) {
        if (!layobj_buf[i]) {
            break;
        }
        layobj_disp_no_ary[i] = i;
        obj = layobj_buf[i];
        layobj_disp_kf_ary[i].tex = NULL;
        layobj_disp_kf_ary[i].layer_no = 16;
        if (obj) {
            if (obj->use) {
                Layobj_MakeFrameInfo(obj, &layobj_disp_kf_ary[i]);
            }
        }
    }
    n = i;
    qsort(layobj_disp_no_ary, n, 2, layobj_LayerCmpr);

    dst_alpha = src_alpha = -1;
    for (i = 0; i < n; i++) {
        kf = &layobj_disp_kf_ary[layobj_disp_no_ary[i]];
        spr = (SprInfo *) kf->tex;
        if (spr) {
            if (dst_alpha != kf->dst_alpha) {
                dst_alpha = kf->dst_alpha;
                RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *) alpha_blend_tbl[dst_alpha]);
            }
            if (src_alpha != kf->src_alpha) {
                src_alpha = kf->src_alpha;
                RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *) alpha_blend_tbl[src_alpha]);
            }
            spr->col = kf->col;
            if (kf->kx == 1.0f && kf->ky == 1.0f && kf->rot == 0.0f) {
                Spr_NormSpr(spr, kf->p.x - kf->cx, kf->p.y - kf->cy, kf->p.z, kf->col.alpha);
            } else {
                Spr_RotScaleSpr(spr, kf->p.x, kf->p.y, kf->p.z, kf->cx, kf->cy, kf->kx, kf->ky, kf->rot_cx, kf->rot_cy,
                        -kf->rot, 0, kf->col.alpha);
            }
        }
    }
}

/*
================
Layobj_Exec
================
*/
void Layobj_Exec(void)
{
    int n;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    int m;    // unused as well
    int i;
    int j;    // unused as well
    int k;    // unused as well
    Layobj *obj;

    for (i = 0;; i++) {
        obj = layobj_buf[i];
        if (!obj) {
            break;
        }
        if (obj->use) {
            obj->time++;
        }
    }
}

/*
================
Layobj_SetMode
================
*/
int Layobj_SetMode(int no, int mode, int time)
{
    Layobj *obj;
    int old;

    obj = layobj_buf[no];
    if (!obj) {
        return -1;
    }
    if (!obj->use) {
        return -1;
    }
    if (!obj->kf_top[mode]) {
        return -1;
    }
    old = obj->mode;
    obj->mode = mode;
    if (time >= 0) {
        obj->time = time;
    }

    return old;
}

/*
================
Layobj_SetModeAll
================
*/
void Layobj_SetModeAll(int mode, int time)
{
    Layobj *obj;
    int i;

    for (i = 0;; i++) {
        obj = layobj_buf[i];
        if (!obj) {
            break;
        }
        if (obj->use) {
            if (obj->kf_top[mode]) {
                obj->mode = mode;
                if (time >= 0) {
                    obj->time = time;
                }
            }
        }
    }
}

/*
================
Layobj_ChangeModeAll
================
*/
void Layobj_ChangeModeAll(int old_mode, int new_mode, int time)
{
    Layobj *obj;
    int i;

    for (i = 0;; i++) {
        obj = layobj_buf[i];
        if (!obj) {
            break;
        }
        if (obj->use && obj->mode == old_mode) {
            if (obj->kf_top[new_mode]) {
                obj->mode = new_mode;
                if (time >= 0) {
                    obj->time = time;
                }
            }
        }
    }
}

/*
================
Layobj_SetModeByName
================
*/
int Layobj_SetModeByName(char *name, int mode)
{
    Layobj *obj;
    LayobjKF *kf;
    int i;
    int j;

    for (i = 0;; i++) {
        obj = layobj_buf[i];
        if (!obj) {
            return -1;
        }
        if (obj->use) {
            kf = obj->kf_top[1];
            if (kf) {
                for (j = 0;; j++) {
                    if ((kf->name[j] == '\0' || kf->name[j] == '.') && (name[j] == '\0' || name[j] == '.')) {
                        break;
                    } else if (kf->name[j] != name[j]) {
                        j = -1;
                        break;
                    }
                }
            }
            if (j > 0) {
                j = obj->mode;
                obj->mode = mode;
                return j;
            }
        }
    }
}

/*
================
Layobj_GetObjPtr
================
*/
Layobj *Layobj_GetObjPtr(int no)
{
    return layobj_buf[no];
}

/*
================
Layobj_ChangeTex
================
*/
int Layobj_ChangeTex(int no, char *name)
{
    Layobj *obj;
    LayobjKF *kf;
    RwTexture *tex;
    int m;
    int n;

    obj = layobj_buf[no];
    if (!obj->use) {
        return -1;
    }
    tex = (RwTexture *) Spr_GetSprInfoByName(name);
    if (!tex) {
        // nothing under this test in the release
    }

    m = 0;
    for (n = 0; m < 16; m++) {
        kf = obj->kf_top[m];
        while (kf) {
            strncpy(kf->name, name, 15);
            kf->tex = tex;
            n++;

            kf = kf->next;
        }
    }
    return n;
}
