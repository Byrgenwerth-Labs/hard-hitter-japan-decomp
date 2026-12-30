#include "rwprivate.h"

#define rpMATERIALLISTGROWTH 20

/* Initialize an empty material list without allocating slots. */
static inline RpMaterialList *MaterialListInitialize(RpMaterialList *list)
{
    list->space = 0;
    list->materials = NULL;
    list->numMaterials = 0;
    return list;
}

/* Release each reference and the storage for the list. */
static inline RpMaterialList *MaterialListDeinitialize(RpMaterialList *list)
{
    RpMaterial **materials = list->materials;

    if (materials) {
        RwInt32 i, count = list->numMaterials;
        for (i = 0; i < count; i++) {
            RpMaterialDestroy(materials[i]);
            materials[i] = NULL;
        }
        RwFree(materials);
        list->materials = NULL;
    }
    list->numMaterials = 0;
    list->space = 0;
    return list;
}

/* Look up the material in a list slot. */
static inline RpMaterial *MaterialListGet(const RpMaterialList *list, RwInt32 index)
{
    return list->materials[index];
}

/* Grow the array if necessary and return the new material's slot. */
static inline RwInt32 MaterialListAppend(RpMaterialList *list, RpMaterial *material)
{
    if (list->space > list->numMaterials) {
        list->materials[list->numMaterials] = material;
    } else {
        RwUInt32 bytes = (list->space + rpMATERIALLISTGROWTH) * sizeof(RpMaterial *);
        RpMaterial **materials;
        if (list->materials)
            materials = RwRealloc(list->materials, bytes);
        else
            materials = RwMalloc(bytes);
        if (!materials) {
            WORLDERROR(E_RW_NOMEM, bytes);
            return -1;
        }
        list->materials = materials;
        list->space += rpMATERIALLISTGROWTH;
        materials[list->numMaterials] = material;
    }
    RpMaterialAddRef(material);
    return list->numMaterials++;
}

/* Count one index per slot and one material chunk per distinct material. */
static inline RwUInt32 MaterialListSize(const RpMaterialList *list)
{
    RwInt32 i, j;
    RwUInt32 size = rwCHUNKHEADERSIZE + (list->numMaterials + 1) * sizeof(RwInt32);

    for (i = 0; i < list->numMaterials; i++) {
        j = i;
        while (j--)
            if (list->materials[j] == list->materials[i])
                break;
        if (j < 0)
            size += rwCHUNKHEADERSIZE + RpMaterialStreamGetSize(list->materials[i]);
    }
    return size;
}

/* Write backward references, followed by a chunk for each new material. */
const RpMaterialList *_rpMaterialListStreamWrite(const RpMaterialList *list, RwStream *stream)
{
    RwInt32 i, j;

    if (!WRITEHEADER(stream, rwID_MATLIST, MaterialListSize(list)))
        return NULL;
    if (!WRITEHEADER(stream, rwID_STRUCT, sizeof(RwInt32) + list->numMaterials * sizeof(RwInt32)))
        return NULL;
    if (!RwStreamWriteInt32(stream, &list->numMaterials, sizeof(RwInt32)))
        return NULL;

    for (i = 0; i < list->numMaterials; i++) {
        j = i;
        while (j--)
            if (list->materials[j] == list->materials[i])
                break;
        if (!RwStreamWriteInt32(stream, &j, sizeof(j)))
            return NULL;
    }
    for (i = 0; i < list->numMaterials; i++) {
        j = i;
        while (j--)
            if (list->materials[j] == list->materials[i])
                break;
        if (j < 0 && !RpMaterialStreamWrite(list->materials[i], stream))
            return NULL;
    }
    return list;
}

/* Rebuild shared references from the index table and the material chunks. */
RpMaterialList *_rpMaterialListStreamRead(RwStream *stream, RpMaterialList *list)
{
    RwUInt32 size, version;
    RwInt32 count, i;
    RwInt32 *indices;
    RpMaterial *material;

    if (RwStreamFindChunk(stream, rwID_STRUCT, &size, &version)) {
        if (VALIDVERSION(version)) {
            if (!RwStreamReadInt32(stream, &count, sizeof(count)))
                return NULL;
            MaterialListInitialize(list);
            indices = RwMalloc(count * sizeof(*indices));
            if (!RwStreamReadInt32(stream, indices, count * sizeof(*indices))) {
                RwFree(indices);
                MaterialListDeinitialize(list);
                return NULL;
            }

            for (i = 0; i < count; i++) {
                if (indices[i] < 0) {
                    if (!RwStreamFindChunk(stream, rwID_MATERIAL, NULL, &version)) {
                        RwFree(indices);
                        MaterialListDeinitialize(list);
                        return NULL;
                    }
                    if (VALIDVERSION(version)) {
                        material = RpMaterialStreamRead(stream);
                        if (!material) {
                            RwFree(indices);
                            MaterialListDeinitialize(list);
                            return NULL;
                        }
                    } else {
                        WORLDERROR(E_RW_BADVERSION);
                        RwFree(indices);
                        MaterialListDeinitialize(list);
                        return NULL;
                    }
                } else {
                    material = MaterialListGet(list, indices[i]);
                    RpMaterialAddRef(material);
                }
                MaterialListAppend(list, material);
                RpMaterialDestroy(material);
            }
            RwFree(indices);
            return list;
        } else {
            WORLDERROR(E_RW_BADVERSION);
            return NULL;
        }
    }
    return NULL;
}

/* Initialize an empty material list without allocating slots. */
RpMaterialList *_rpMaterialListInitialize(RpMaterialList *list)
{
    return MaterialListInitialize(list);
}

/* Release each reference and the storage for the list. */
RpMaterialList *_rpMaterialListDeinitialize(RpMaterialList *list)
{
    return MaterialListDeinitialize(list);
}

/* Look up the material in a list slot. */
RpMaterial *_rpMaterialListGetMaterial(const RpMaterialList *list, RwInt32 index)
{
    return MaterialListGet(list, index);
}

/* Copy a list, retaining the referenced materials and its spare capacity. */
RpMaterialList *_rpMaterialListCopy(RpMaterialList *dest, const RpMaterialList *source)
{
    RwInt32 i;

    dest->materials = NULL;
    dest->numMaterials = source->numMaterials;
    dest->space = source->space;
    if (source->materials) {
        RwUInt32 bytes = dest->space * sizeof(RpMaterial *);
        dest->materials = RwMalloc(bytes);
        if (!dest->materials) {
            WORLDERROR(E_RW_NOMEM, bytes);
            return NULL;
        }
        for (i = 0; i < dest->numMaterials; i++) {
            dest->materials[i] = source->materials[i];
            RpMaterialAddRef(dest->materials[i]);
        }
        for (; i < dest->space; i++)
            dest->materials[i] = NULL;
    }
    return dest;
}

/* Grow the array if necessary and return the new material's slot. */
RwInt32 _rpMaterialListAppendMaterial(RpMaterialList *list, RpMaterial *material)
{
    return MaterialListAppend(list, material);
}

/* Search backwards for the most recent reference to a material. */
RwInt32 _rpMaterialListFindMaterialIndex(const RpMaterialList *list, const RpMaterial *material)
{
    RwInt32 i = list->numMaterials;
    while (i-- > 0)
        if (list->materials[i] == material)
            break;
    return i;
}

/* Count one index per slot and one material chunk per distinct material. */
RwUInt32 _rpMaterialListStreamGetSize(const RpMaterialList *list)
{
    return MaterialListSize(list);
}
