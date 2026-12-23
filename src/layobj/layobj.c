// layobj.c -- draft

#include "common.h"

/*
================
Layobj_InitKF
================
*/
void Layobj_InitKF(Layobj *layobj)
{
    int i;

    layobj->use = 0;
    layobj->time = -1;
    for (i = 0; i < 16; i++) {
        layobj->kf_num[i] = 0;
        layobj->kf_top[i] = NULL;
        layobj->loop_time[i] = 0;
    }
}

/*
================
Layobj_CreateKF
================
*/
LayobjKF *Layobj_CreateKF(Layobj *obj, int mode, int time)
{
    LayobjKF *kf;
    LayobjKF *prev;
    LayobjKF *next;    // unused in the original as well: the debug info lists it and the stack frame has room for it
    LayobjKF *src;
    LayobjKF tmp_kf;
    LayobjKF *top;
    int i;
    int tmp_mode;

    tmp_mode = obj->mode;
    obj->mode = mode;
    kf = malloc(192);
    kf->time = time;
    SET_VECTOR(&kf->p, 999.0f, 999.0f, 1.0f);
    SET_COLOR(&kf->col, 255, 255, 255, 255);
    kf->layer_no = 7;
    kf->dst_alpha = 3;
    kf->src_alpha = 2;
    kf->name[0] = '\0';
    kf->type = 1;
    kf->tex = NULL;
    kf->kx = kf->ky = 1.0f;
    kf->rot = 0.0f;
    kf->cx = 0.0f;
    kf->cy = 0.0f;
    kf->rot_cx = 0.0f;
    kf->rot_cy = 0.0f;
    kf->flag = 0;
    kf->lock = 0;
    kf->prev = kf->next = NULL;
    top = obj->kf_top[obj->mode];
    if (top) {
        prev = top;
        if (prev->time > time) {
            kf->next = obj->kf_top[obj->mode];
            obj->kf_top[obj->mode] = kf;
            kf->next->prev = kf;
        } else {
            while (prev->next) {
                if (prev->next->time > time) {
                    break;
                }
                prev = prev->next;
            }
            Layobj_MakeFrameInfo(obj, &tmp_kf);
            if (prev) {
                kf->prev = prev;
                kf->next = prev->next;
                if (kf->prev) {
                    kf->prev->next = kf;
                }
                if (kf->next) {
                    kf->next->prev = kf;
                }
            }
        }
        if (kf->prev && kf->next) {
            src = &tmp_kf;
        } else {
            src = kf->prev;
            if (!src) {
                src = kf->next;
            }
        }
        if (src) {
            kf->layer_no = src->layer_no;
            kf->dst_alpha = src->dst_alpha;
            kf->src_alpha = src->src_alpha;
            kf->p = src->p;
            kf->col = src->col;
            strcpy(kf->name, src->name);
            kf->type = src->type;
            kf->tex = src->tex;
            kf->kx = src->kx;
            kf->ky = src->ky;
            kf->rot = src->rot;
            kf->cx = src->cx;
            kf->cy = src->cy;
            kf->flag = src->flag;
            for (i = 0; i < 4; i++) {
                kf->vc[i] = src->vc[i];
            }
            kf->rot_cx = src->rot_cx;
            kf->rot_cy = src->rot_cy;
        }
    } else {
        obj->kf_top[obj->mode] = kf;
    }
    obj->mode = tmp_mode;

    return kf;
}

/*
================
Layobj_MakeFrameInfo
================
*/
int Layobj_MakeFrameInfo(Layobj *obj, LayobjKF *kf)
{
    int mode;
    int time;
    LayobjKF *prev;
    LayobjKF *next;
    float k;

    mode = obj->mode;
    prev = obj->kf_top[mode];
    if (!prev) {
        return -1;
    }
    if (obj->loop_time[mode] > 0) {
        time = obj->time % obj->loop_time[mode];
    } else {
        time = obj->time;
    }

    while (prev->next) {
        if (prev->next->time > time) {
            break;
        }
        prev = prev->next;
    }
    if (!prev->next) {
        *kf = *prev;
        if (time == kf->time) {
            kf->flag &= ~1;
        } else {
            kf->flag |= 1;
        }
    } else {
        *kf = *prev;
        if (time == kf->time) {
            kf->flag &= ~1;
        } else {
            next = prev->next;
            k = (float) (time - prev->time) / (next->time - prev->time);
            RwV3dSub(&kf->p, &next->p, &prev->p);
            RwV3dScale(&kf->p, &kf->p, k);
            RwV3dAdd(&kf->p, &kf->p, &prev->p);
            kf->col.red = (int) ((next->col.red - prev->col.red) * k + prev->col.red);
            kf->col.green = (int) ((next->col.green - prev->col.green) * k + prev->col.green);
            kf->col.blue = (int) ((next->col.blue - prev->col.blue) * k + prev->col.blue);
            kf->col.alpha = (int) ((next->col.alpha - prev->col.alpha) * k + prev->col.alpha);
            kf->kx = (next->kx - prev->kx) * k + prev->kx;
            kf->ky = (next->ky - prev->ky) * k + prev->ky;
            kf->cx = (next->cx - prev->cx) * k + prev->cx;
            kf->cy = (next->cy - prev->cy) * k + prev->cy;
            kf->rot = (next->rot - prev->rot) * k + prev->rot;
            kf->rot_cx = (next->rot_cx - prev->rot_cx) * k + prev->rot_cx;
            kf->rot_cy = (next->rot_cy - prev->rot_cy) * k + prev->rot_cy;
            kf->flag |= 1;
        }
    }
    kf->time = time;

    return 0;
}

/*
================
Layobj_GetCurKF
================
*/
LayobjKF *Layobj_GetCurKF(Layobj *obj)
{
    LayobjKF *p;

    p = obj->kf_top[obj->mode];
    if (!p) {
        return NULL;
    }
    while (p->next) {
        if (p->next->time > obj->time) {
            break;
        }
        p = p->next;
    }
    return p;
}
