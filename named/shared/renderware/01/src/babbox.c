#include "rwprivate.h"

#define INIT_BOX(box, point) ((box)->inf = *(point), (box)->sup = *(point))
#define EXTEND_BOX(box, point) do { \
    if ((box)->inf.x > (point)->x) (box)->inf.x = (point)->x; \
    if ((box)->inf.y > (point)->y) (box)->inf.y = (point)->y; \
    if ((box)->inf.z > (point)->z) (box)->inf.z = (point)->z; \
    if ((box)->sup.x < (point)->x) (box)->sup.x = (point)->x; \
    if ((box)->sup.y < (point)->y) (box)->sup.y = (point)->y; \
    if ((box)->sup.z < (point)->z) (box)->sup.z = (point)->z; \
} while (0)

/* Find the bounds of a nonempty array of points. */
RwBBox *RwBBoxCalculate(RwBBox *box, const RwV3d *points, RwInt32 count)
{
    INIT_BOX(box, points);
    --count;
    ++points;
    while (count--) {
        EXTEND_BOX(box, points);
        ++points;
    }
    return box;
}

/* Start a box with both corners at the supplied point. */
RwBBox *RwBBoxInitialize(RwBBox *box, const RwV3d *point)
{
    INIT_BOX(box, point);
    return box;
}

/* Extend each bound that the new point exceeds. */
RwBBox *RwBBoxAddPoint(RwBBox *box, const RwV3d *point)
{
    if (box->inf.x > point->x) box->inf.x = point->x;
    if (box->inf.y > point->y) box->inf.y = point->y;
    if (box->inf.z > point->z) box->inf.z = point->z;
    if (box->sup.x < point->x) box->sup.x = point->x;
    if (box->sup.y < point->y) box->sup.y = point->y;
    if (box->sup.z < point->z) box->sup.z = point->z;
    return box;
}

/* Test containment including points on the faces. */
RwBool RwBBoxContainsPoint(const RwBBox *box, const RwV3d *point)
{
    if (box->inf.x > point->x) return FALSE;
    if (box->inf.y > point->y) return FALSE;
    if (box->inf.z > point->z) return FALSE;
    if (box->sup.x < point->x) return FALSE;
    if (box->sup.y < point->y) return FALSE;
    if (box->sup.z < point->z) return FALSE;
    return TRUE;
}
