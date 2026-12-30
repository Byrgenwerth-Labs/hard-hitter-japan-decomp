#include "rwprivate.h"

RwModuleInfo meshModule = { 0, 0 };
static RwFreeList *MeshStatic;
#define MESHGLOBALS MODULEGLOBALS(rpMeshGlobals, meshModule)

/* Allocate shared storage on the first open. */
static inline RwBool MeshStaticOpen(void)
{
    MeshStatic = RwFreeListCreate(sizeof(RpBuildMesh), rpMESHESPERBLOCK, 0);
    return MeshStatic != NULL;
}

/* Release the shared pool, including during an unsuccessful first open. */
static inline void MeshStaticClose(void)
{
    if (MeshStatic) {
        RwFreeListDestroy(MeshStatic);
        MeshStatic = NULL;
    }
}

/* Create the shared build pool and set up primitive conversions for this instance. */
void *_rpMeshOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    rpMeshGlobals *globals;

    meshModule.globalsOffset = offset;
    if (!meshModule.numInstances) {
        if (!MeshStaticOpen()) {
            MeshStaticClose();
            return NULL;
        }
    }
    meshModule.numInstances++;
    globals = MESHGLOBALS;
    globals->nextSerial = 1;
    globals->flagsToPrim[rpTRILIST] = rwPRIMTYPETRILIST;
    globals->flagsToPrim[rpMESHHEADERTRISTRIP] = rwPRIMTYPETRISTRIP;
    globals->flagsToPrim[rpMESHHEADERTRIFAN] = rwPRIMTYPETRIFAN;
    globals->flagsToPrim[rpMESHHEADERLINELIST] = rwPRIMTYPELINELIST;
    globals->flagsToPrim[rpMESHHEADERPOLYLINE] = rwPRIMTYPEPOLYLINE;
    globals->flagsToPrim[rpMESHHEADERPOINTLIST] = rwPRIMTYPEPOINTLIST;
    globals->primToFlags[rwPRIMTYPELINELIST] = rpMESHHEADERLINELIST;
    globals->primToFlags[rwPRIMTYPEPOLYLINE] = rpMESHHEADERPOLYLINE;
    globals->primToFlags[rwPRIMTYPETRILIST] = rpTRILIST;
    globals->primToFlags[rwPRIMTYPETRISTRIP] = rpMESHHEADERTRISTRIP;
    globals->primToFlags[rwPRIMTYPETRIFAN] = rpMESHHEADERTRIFAN;
    globals->primToFlags[rwPRIMTYPEPOINTLIST] = rpMESHHEADERPOINTLIST;
    return instance;
}

/* Read mesh records and narrow their streamed indices to the native vertex type. */
RpMeshHeader *_rpMeshRead(RwStream *stream, const void *object, const RpMaterialList *list)
{
    rpMeshChunkHeader info;
    rpMeshChunk record;
    RwInt32 buffer[rpINDEXBLOCK];
    RpMeshHeader *header;
    RwUInt32 bytes;

    if (!RwStreamReadInt32(stream, (RwInt32 *)&info, sizeof(info)))
        return NULL;
    /* The allocation reserves a header-sized slot per mesh, but the array is packed. */
    bytes = sizeof(RpMeshHeader) + info.numMeshes * sizeof(RpMeshHeader);
    bytes += info.totalIndices * sizeof(RxVertexIndex);
    header = RwMalloc(bytes);
    if (header) {
        RpMesh *mesh;
        RxVertexIndex *indices;
        RwInt32 count;
        RwBool ok = TRUE;

        header->flags = info.flags;
        header->numMeshes = info.numMeshes;
        header->totalIndicesInMesh = info.totalIndices;
        header->firstMeshOffset = 0;
        header->serialNum = MESHGLOBALS->nextSerial;
        MESHGLOBALS->nextSerial++;
        mesh = (RpMesh *)(header + 1);
        indices = (RxVertexIndex *)&mesh[info.numMeshes];
        count = header->numMeshes;
        while (count-- && (ok = RwStreamReadInt32(stream, (RwInt32 *)&record, sizeof(record)) != NULL)) {
            RwUInt32 remaining;
            mesh->numIndices = record.numIndices;
            mesh->material = _rpMaterialListGetMaterial(list, record.materialIndex);
            mesh->indices = indices;
            remaining = mesh->numIndices;
            while (remaining) {
                RwInt32 block = remaining > rpINDEXBLOCK ? rpINDEXBLOCK : remaining;
                RwInt32 *src = buffer;
                ok = RwStreamReadInt32(stream, buffer, block * sizeof(*buffer)) != NULL;
                if (!ok)
                    break;
                remaining -= block;
                while (block--)
                    *indices++ = *src++;
            }
            mesh++;
        }
        if (!ok)
            header = NULL;
    }
    return header;
}

/* Destroy the shared build pool when the last mesh instance closes. */
void *_rpMeshClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (--meshModule.numInstances == 0)
        MeshStaticClose();
    return instance;
}

/* Allocate a mesh builder and its initial triangle buffer. */
RpBuildMesh *_rpBuildMeshCreate(RwUInt32 capacity)
{
    RpBuildMesh *mesh = RwFreeListAlloc(MeshStatic);
    if (mesh) {
        mesh->numTriangles = 0;
        if (capacity) {
            RwUInt32 bytes = capacity * sizeof(RpBuildMeshTriangle);
            mesh->meshTriangles = RwMalloc(bytes);
            if (!mesh->meshTriangles) {
                RwFree(mesh);
                WORLDERROR(E_RW_NOMEM, bytes);
                return NULL;
            }
            mesh->triangleBufferSize = capacity;
        } else {
            mesh->meshTriangles = NULL;
            mesh->triangleBufferSize = 0;
        }
        return mesh;
    }
    WORLDERROR(E_RW_NOMEM, sizeof(RpBuildMesh));
    return NULL;
}

/* Release a builder's triangle array and return it to the pool. */
RwBool _rpBuildMeshDestroy(RpBuildMesh *mesh)
{
    if (mesh->meshTriangles) {
        RwFree(mesh->meshTriangles);
        mesh->meshTriangles = NULL;
    }
    RwFreeListFree(MeshStatic, mesh);
    return TRUE;
}

/* Leave the all-zero mesh header intact. */
RwBool _rpMeshDestroy(RpMeshHeader *header)
{
    if (header->flags || header->numMeshes || header->serialNum ||
        header->totalIndicesInMesh || header->firstMeshOffset)
        RwFree(header);
    return TRUE;
}

/* Append a triangle and its material, extending the buffer as needed. */
RpBuildMesh *_rpBuildMeshAddTriangle(RpBuildMesh *mesh, RpMaterial *material,
    RwInt32 first, RwInt32 second, RwInt32 third)
{
    RpBuildMeshTriangle *triangle;
    if (mesh->numTriangles >= mesh->triangleBufferSize) {
        RwUInt32 bytes = (mesh->numTriangles + 1) * sizeof(RpBuildMeshTriangle);
        RpBuildMeshTriangle *buffer;
        if (mesh->numTriangles)
            buffer = RwRealloc(mesh->meshTriangles, bytes);
        else
            buffer = RwMalloc(bytes);
        if (!buffer) {
            WORLDERROR(E_RW_NOMEM, bytes);
            return NULL;
        }
        mesh->meshTriangles = buffer;
        mesh->triangleBufferSize = mesh->numTriangles + 1;
    }
    triangle = &mesh->meshTriangles[mesh->numTriangles++];
    triangle->material = material;
    triangle->vertIndex[0] = first;
    triangle->vertIndex[1] = second;
    triangle->vertIndex[2] = third;
    return mesh;
}

/* Visit the packed meshes beginning at the header's relative offset. */
RpMeshHeader *_rpMeshHeaderForAllMeshes(RpMeshHeader *header, RpMeshCallBack callback, void *data)
{
    RpMesh *mesh = (RpMesh *)((RwUInt8 *)(header + 1) + header->firstMeshOffset);
    RwInt32 count = header->numMeshes;
    while (count--) {
        if (!callback(mesh, header, data))
            return header;
        mesh++;
    }
    return header;
}

/* Write mesh counts, material indices and blocks of expanded vertex indices. */
RwStream *_rpMeshWrite(const RpMeshHeader *header, const void *object, RwStream *stream,
                       const RpMaterialList *list)
{
    rpMeshChunkHeader info;
    rpMeshChunk record;
    RwInt32 buffer[rpINDEXBLOCK];
    const RpMesh *mesh;
    RwUInt32 count;

    info.flags = header->flags;
    info.numMeshes = header->numMeshes;
    info.totalIndices = header->totalIndicesInMesh;
    if (!RwStreamWriteInt32(stream, (const RwInt32 *)&info, sizeof(info)))
        return NULL;
    mesh = (const RpMesh *)(header + 1);
    count = header->numMeshes;
    while (count--) {
        RwUInt32 remaining;
        RxVertexIndex *indices;
        record.numIndices = mesh->numIndices;
        record.materialIndex = _rpMaterialListFindMaterialIndex(list, mesh->material);
        if (record.materialIndex < 0)
            record.materialIndex = 0;
        if (!RwStreamWriteInt32(stream, (const RwInt32 *)&record, sizeof(record)))
            return NULL;
        indices = mesh->indices;
        remaining = mesh->numIndices;
        while (remaining) {
            RwUInt32 i, block = remaining > rpINDEXBLOCK ? rpINDEXBLOCK : remaining;
            for (i = 0; i < block; i++)
                buffer[i] = *indices++;
            if (!RwStreamWriteInt32(stream, buffer, block * sizeof(*buffer)))
                return NULL;
            remaining -= block;
        }
        mesh++;
    }
    return stream;
}

/* Count the streamed header, mesh records and 32-bit indices. */
RwUInt32 _rpMeshSize(const RpMeshHeader *header, const void *object)
{
    return sizeof(rpMeshChunkHeader) + header->numMeshes * sizeof(rpMeshChunk) +
           header->totalIndicesInMesh * sizeof(RwInt32);
}
