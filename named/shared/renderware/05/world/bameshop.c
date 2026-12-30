#include "rwprivate.h"

static MeshMethods MeshopStatic = { { 0 }, RpTriStripMeshDefaultGenerate, NULL };
static int SortPolygons(const void *, const void *);

enum {
    CORNERS = 3, BINS = 4, COMMIT = 4, CONSUMED = 0xffff,
    ALPHA_SORT_BIT = 2, OPAQUE = 255, DEBUG_FILL = 0xcd,
    JOIN_ALLOWANCE = 6, STRIP_BLOCK_MIN = 5, STRIP_BLOCK_DIVISOR = 10
};
#define MESH_GLOBALS RW_OFFSET(MeshGlobals, &ourGlobals, meshModule.globalsOffset)
#define MAP_BYTES(mask) (((mask) + 31) >> 3)
#define VERTEX_WORD(index) ((index) >> 5)
#define VERTEX_BIT(index) (1U << ((index) & 31))

/* Fill the mesh's temporary vertex usage map. */
static inline void FillMap(RwUInt8 *map, RwUInt32 mask, RwUInt32 value)
{
    RwUInt32 bytes = MAP_BYTES(mask);
    while (bytes--)
        *map++ = value;
}

/* Pack successive passes of triangles that share no vertices within a pass. */
static RpMesh *SortPolygonsInTriListMesh(RpMesh *mesh, RpMeshHeader *header, void *data)
{
    RwUInt32 triangles = mesh->numIndices / CORNERS;
    RxVertexIndex *out = mesh->indices;
    RwUInt32 mask = 0, i;
    RwUInt32 *seen;
    for (i = 0; i < mesh->numIndices; ++i)
        mask |= out[i];
    seen = MALLOC(MAP_BYTES(mask));
    if (seen) {
        RwUInt32 size = mesh->numIndices * sizeof(RxVertexIndex);
        RxVertexIndex *copy = MALLOC(size);
        if (copy) {
            RwUInt32 written;
            memcpy(copy, out, size);
            written = 0;
            while (written < triangles) {
                RxVertexIndex *tri;
                RwUInt32 j;
                FillMap((RwUInt8 *)seen, mask, 0);
                tri = copy;
                for (j = 0; j < triangles; ++j, tri += CORNERS) {
                    RxVertexIndex a = tri[0], b = tri[1], c = tri[2];
                    RwUInt32 bitA, bitB, bitC;
                    if ((a & b & c) == CONSUMED)
                        continue;
                    bitA = VERTEX_BIT(a);
                    if (seen[VERTEX_WORD(a)] & bitA)
                        continue;
                    bitB = VERTEX_BIT(b);
                    if (seen[VERTEX_WORD(b)] & bitB)
                        continue;
                    bitC = VERTEX_BIT(c);
                    if (seen[VERTEX_WORD(c)] & bitC)
                        continue;
                    *out++ = tri[0];
                    seen[VERTEX_WORD(a)] |= bitA;
                    *out++ = tri[1];
                    seen[VERTEX_WORD(b)] |= bitB;
                    *out++ = tri[2];
                    seen[VERTEX_WORD(c)] |= bitC;
                    tri[0] = tri[1] = tri[2] = CONSUMED;
                    ++written;
                }
            }
            FREE(copy);
        }
        FREE(seen);
    }
    return mesh;
}

/* Join oppositely directed triangle sides or create a new boundary edge. */
static inline StripEdge *FindOrAddEdge(RxVertexIndex first, RxVertexIndex second,
    RwUInt32 index, StripEntry **entries, StripEdge **edges, RwFreeList *pool)
{
    StripEdge *edge, *created;
    for (edge = *edges; edge; edge = edge->next) {
        if (first == edge->second && second == edge->first && edge->remaining < 2) {
            RwUInt32 j;
            for (j = 0; j < edge->count; ++j)
                ++entries[edge->triangle[j]]->live.neighbours;
            entries[index]->live.neighbours += edge->count;
            edge->triangle[edge->count] = index;
            ++edge->count;
            ++edge->remaining;
            return edge;
        }
    }
    created = ourGlobals.memoryAlloc(pool);
    created->first = first;
    created->second = second;
    created->triangle[0] = index;
    created->count = 1;
    created->remaining = 1;
    created->next = *edges;
    created->trialRemaining = 0;
    created->trialNext = NULL;
    *edges = created;
    return created;
}

/* Build edge adjacency and one bin entry per input triangle. */
static StripEntry **TriStripBinEntryArrayCreate(RwUInt32 count, StripPools *pools,
    StripEdge **edges, const RpBuildMeshTriangle *triangles)
{
    StripEntry **entries = MALLOC(count * sizeof(*entries));
    RwUInt32 i;
    pools->entries = RwFreeListCreate(sizeof(StripEntry), count, 0);
    pools->edges = RwFreeListCreate(sizeof(StripEdge), (count >> 1) + 1, 0);
    for (i = 0; i < count; ++i) {
        entries[i] = ourGlobals.memoryAlloc(pools->entries);
        entries[i]->live.neighbours = 0;
        entries[i]->index = i;
        entries[i]->live.prev = NULL;
        entries[i]->live.next = NULL;
        entries[i]->live.used = FALSE;
        entries[i]->live.edges[0] = FindOrAddEdge(triangles[i].vertIndex[0],
            triangles[i].vertIndex[1], i, entries, edges, pools->edges);
        entries[i]->live.edges[1] = FindOrAddEdge(triangles[i].vertIndex[1],
            triangles[i].vertIndex[2], i, entries, edges, pools->edges);
        entries[i]->live.edges[2] = FindOrAddEdge(triangles[i].vertIndex[2],
            triangles[i].vertIndex[0], i, entries, edges, pools->edges);
    }
    return entries;
}

#define EDGE_MATCH(edge, a, b) (((edge)->first == (a) && (edge)->second == (b)) || \
                                 ((edge)->first == (b) && (edge)->second == (a)))

/* Look up an undirected edge in the trial or committed triangle. */
static StripEdge *TriStripGetTriEdge(StripEntry *entry, RxVertexIndex a,
                                     RxVertexIndex b, RwInt32 pass)
{
    if (pass < COMMIT) {
        if (EDGE_MATCH(entry->trial.edges[0], a, b))
            return entry->trial.edges[0];
        if (EDGE_MATCH(entry->trial.edges[1], a, b))
            return entry->trial.edges[1];
        if (EDGE_MATCH(entry->trial.edges[2], a, b))
            return entry->trial.edges[2];
    } else {
        if (EDGE_MATCH(entry->live.edges[0], a, b))
            return entry->live.edges[0];
        if (EDGE_MATCH(entry->live.edges[1], a, b))
            return entry->live.edges[1];
        if (EDGE_MATCH(entry->live.edges[2], a, b))
            return entry->live.edges[2];
    }
    return NULL;
}

#define REMOVE_ENTRY(entry, state) { \
    if (bins[(entry)->state.neighbours].state == (entry)) { \
        bins[(entry)->state.neighbours].state = (entry)->state.next; \
        if (bins[(entry)->state.neighbours].state) \
            bins[(entry)->state.neighbours].state->state.prev = NULL; \
    } else { \
        if ((entry)->state.next) \
            (entry)->state.next->state.prev = (entry)->state.prev; \
        if ((entry)->state.prev) \
            (entry)->state.prev->state.next = (entry)->state.next; \
    } \
}
#define ADD_ENTRY(entry, state) { \
    (entry)->state.next = bins[(entry)->state.neighbours].state; \
    if ((entry)->state.next) \
        (entry)->state.next->state.prev = (entry); \
    bins[(entry)->state.neighbours].state = (entry); \
    (entry)->state.prev = NULL; \
}
#define MARK_USED(state, remaining) { \
    RwUInt8 i, j; \
    entry->state.used = TRUE; \
    REMOVE_ENTRY(entry, state) \
    for (i = 0; i < CORNERS; ++i) \
        --entry->state.edges[i]->remaining; \
    for (i = 0; i < CORNERS; ++i) { \
        for (j = 0; j < entry->state.edges[i]->count; ++j) { \
            StripEntry *other = entries[entry->state.edges[i]->triangle[j]]; \
            if (other != entry && !other->state.used) { \
                REMOVE_ENTRY(other, state) \
                --other->state.neighbours; \
                ADD_ENTRY(other, state) \
            } \
        } \
    } \
}

/* Consume a triangle and move its unused neighbours to lower degree bins. */
static void TriStripMarkTriUsed(StripEntry *entry, StripBin *bins, StripEdge *edges,
                                 StripEntry **entries, RwInt32 pass)
{
    if (pass < COMMIT)
        MARK_USED(trial, trialRemaining)
    else
        MARK_USED(live, remaining)
}

#define AVAILABLE(edge, pass) ((pass) < COMMIT ? (edge) && (edge)->trialRemaining : \
                                                   (edge) && (edge)->remaining)

#define OTHER_EDGE(e) ((e) != previous && (e) != edge)
#define FIND_ALTERNATIVE(sides) { \
    if (OTHER_EDGE((sides)[0])) \
        alternative = (sides)[0]; \
    else if (OTHER_EDGE((sides)[1])) \
        alternative = (sides)[1]; \
    else if (OTHER_EDGE((sides)[2])) \
        alternative = (sides)[2]; \
}

/* Extend a strip, turning through the other edge when parity permits. */
static RwUInt32 TriStripFollow(Strip *strip, StripEdge *edge, StripBin *bins,
    const RpBuildMeshTriangle *triangles, StripEntry **entries, StripEdge *edges, RwInt32 pass)
{
    StripEdge *alternative = NULL;
    RwUInt32 added = 0;
    while (edge) {
        RwInt32 best = -1;
        RwInt8 degree = -1;
        RxVertexIndex a, b, vertex = 0;
        RwUInt32 i;
        StripEdge *previous;
        RwBool blocked, canTurn;
        if (strip->count & 1) {
            a = strip->indices[strip->count - 2];
            b = strip->indices[strip->count - 1];
        } else {
            a = strip->indices[strip->count - 1];
            b = strip->indices[strip->count - 2];
        }
        for (i = 0; i < edge->count; ++i) {
            RwUInt32 index = edge->triangle[i];
            if (pass < COMMIT) {
                if (!entries[index]->trial.used && entries[index]->trial.neighbours >= degree) {
                    best = index;
                    degree = entries[index]->trial.neighbours;
                }
            } else if (!entries[index]->live.used && entries[index]->live.neighbours >= degree) {
                best = index;
                degree = entries[index]->live.neighbours;
            }
        }
        if (best == -1)
            break;
        TriStripMarkTriUsed(entries[best], bins, edges, entries, pass);
        ++added;
        for (i = 0; i < CORNERS; ++i) {
            if (triangles[best].vertIndex[i] != b && triangles[best].vertIndex[i] != a)
                vertex = triangles[best].vertIndex[i];
        }
        previous = edge;
        edge = TriStripGetTriEdge(entries[best], strip->indices[strip->count - 1], vertex, pass);
        blocked = !AVAILABLE(edge, pass);
        if (blocked) {
            if (pass < COMMIT)
                FIND_ALTERNATIVE(entries[best]->trial.edges)
            else
                FIND_ALTERNATIVE(entries[best]->live.edges)
            canTurn = AVAILABLE(alternative, pass);
            if (canTurn) {
                if (strip->count & 1)
                    edge = NULL;
                else {
                    strip->indices[strip->count] = strip->indices[strip->count - 2];
                    ++strip->count;
                    edge = alternative;
                }
            } else
                edge = NULL;
        }
        strip->indices[strip->count++] = vertex;
    }
    return added;
}

/* Temporary strips reserve a word per index, packed meshes use halfwords. */
#define STRIP_BYTES(n) ((n) * sizeof(RwUInt32))
#define NEW_STRIP() ((Strip *)ourGlobals.memoryAlloc(MESH_GLOBALS->strips))
#define DELETE_STRIP(strip) { \
    FREE((strip)->indices); \
    (strip)->indices = NULL; \
    ourGlobals.memoryFree(MESH_GLOBALS->strips, (strip)); \
}

/* Allocate one working strip with room for winding changes. */
static inline Strip *NewWorkStrip(RwUInt32 count)
{
    Strip *strip = NEW_STRIP();
    strip->count = 0;
    strip->capacity = 2 * count + 2;
    strip->indices = MALLOC(STRIP_BYTES(strip->capacity));
    return strip;
}

/* Save a disconnected triangle directly and pop it from the zero bin. */
static inline void EmitIsolated(StripBin *bins, const RpBuildMeshTriangle *triangles,
                                Strip **result, RwBool trial)
{
    RwUInt32 index = bins[0].live->index;
    Strip *strip = NEW_STRIP();
    strip->capacity = CORNERS;
    strip->next = *result;
    *result = strip;
    strip->count = CORNERS;
    strip->indices = MALLOC(STRIP_BYTES(CORNERS));
    strip->indices[0] = triangles[index].vertIndex[0];
    strip->indices[1] = triangles[index].vertIndex[1];
    strip->indices[2] = triangles[index].vertIndex[2];
    bins[0].live->live.used = TRUE;
    if (trial)
        bins[0].live->trial.used = TRUE;
    bins[0].live = bins[0].live->live.next;
    if (bins[0].live) {
        bins[0].live->live.prev = NULL;
        if (trial)
            bins[0].live->trial.prev = NULL;
    }
}

/* Copy the remaining graph before trying a different start. */
static inline void ResetTrial(StripBin *bins, StripEdge *edges,
                              StripEntry **entries, RwUInt32 count)
{
    RwUInt32 i;
    StripEdge *edge;
    for (edge = edges; edge; edge = edge->next) {
        edge->trialRemaining = edge->remaining;
        edge->trialNext = edge->next;
    }
    for (i = 0; i < BINS; ++i) {
        StripEntry *entry;
        bins[i].trial = bins[i].live;
        for (entry = bins[i].live; entry; entry = entry->live.next) {
            entry->trial.prev = entry->live.prev;
            entry->trial.neighbours = entry->live.neighbours;
            entry->trial.used = entry->live.used;
            entry->trial.edges[0] = entry->live.edges[0];
            entry->trial.edges[1] = entry->live.edges[1];
            entry->trial.edges[2] = entry->live.edges[2];
            entry->trial.next = entry->live.next;
        }
    }
    for (i = 0; i < count; ++i) {
        entries[i]->trial.neighbours = entries[i]->live.neighbours;
        entries[i]->trial.next = entries[i]->live.next;
        entries[i]->trial.prev = entries[i]->live.prev;
        entries[i]->trial.used = entries[i]->live.used;
    }
}

/* Choose a rotation with an adjacent triangle across the outgoing edge. */
static inline RwUInt32 FirstCorner(StripEntry *entry)
{
    StripEdge **edge = entry->live.edges;
    if (edge[2]->remaining >= 2 && edge[1]->remaining >= 2)
        return 1;
    if (edge[0]->remaining >= 2 && edge[2]->remaining >= 2)
        return 2;
    if (edge[1]->remaining >= 2 && edge[0]->remaining >= 2)
        return 0;
    if (edge[0]->remaining > edge[1]->remaining)
        return edge[0]->remaining > edge[2]->remaining ? 2 : 1;
    return edge[1]->remaining > edge[2]->remaining ? 0 : 1;
}

#define START_STRIP(entry, corner, pass) { \
    const RpBuildMeshTriangle *tri = &triangles[(entry)->index]; \
    switch (corner) { \
    case 0: reverse = (entry)->live.edges[0]; next = (entry)->live.edges[1]; break; \
    case 1: reverse = (entry)->live.edges[1]; next = (entry)->live.edges[2]; break; \
    case 2: reverse = (entry)->live.edges[2]; next = (entry)->live.edges[0]; break; \
    } \
    forward->indices[0] = tri->vertIndex[(corner) % CORNERS]; \
    forward->indices[1] = tri->vertIndex[((corner) + 1) % CORNERS]; \
    forward->indices[2] = tri->vertIndex[((corner) + 2) % CORNERS]; \
    forward->count = CORNERS; \
    TriStripMarkTriUsed(entry, bins, edges, entries, pass); \
    used = before + 1; \
    used += TriStripFollow(forward, next, bins, triangles, entries, edges, pass); \
}
#define FOLLOW_REVERSE(pass) { \
    backward->indices[0] = forward->indices[1]; \
    backward->indices[1] = forward->indices[0]; \
    backward->count = 2; \
    used += TriStripFollow(backward, reverse, bins, triangles, entries, edges, pass); \
    if (backward->count & 1) { \
        backward->indices[backward->count] = backward->indices[backward->count - 2]; \
        ++backward->count; \
    } \
}

/* Prepend the reversed half, omitting the shared starting edge. */
static inline void EmitStrip(Strip **result, Strip *forward, Strip *backward)
{
    Strip *strip = NEW_STRIP();
    strip->next = *result;
    *result = strip;
    if (backward) {
        strip->count = 0;
        strip->capacity = forward->count + backward->count - 2;
        strip->indices = MALLOC(STRIP_BYTES(strip->capacity));
        while (backward->count > 2) {
            strip->indices[strip->count++] = backward->indices[backward->count - 1];
            --backward->count;
        }
        memcpy(strip->indices + strip->count, forward->indices, STRIP_BYTES(forward->count));
        strip->count = strip->capacity;
    } else {
        strip->capacity = forward->count;
        strip->count = forward->count;
        strip->indices = MALLOC(STRIP_BYTES(forward->count));
        memcpy(strip->indices, forward->indices, STRIP_BYTES(forward->count));
    }
}

/* Release the adjacency graph once the output strips have been copied. */
static inline void FreeGraph(StripPools *pools, StripEdge *edges, StripEntry **entries, RwUInt32 count)
{
    RwUInt32 i;
    while (edges) {
        StripEdge *edge = edges;
        edges = edge->next;
        ourGlobals.memoryFree(pools->edges, edge);
    }
    RwFreeListDestroy(pools->edges);
    pools->edges = NULL;
    for (i = 0; i < count; ++i) {
        ourGlobals.memoryFree(pools->entries, entries[i]);
        entries[i] = NULL;
    }
    RwFreeListDestroy(pools->entries);
    pools->entries = NULL;
    FREE(entries);
}

/* Start with a low-degree triangle and optionally try all three rotations. */
static RwBool TriStripStripTris(const RpBuildMeshTriangle *triangles, RwUInt32 count,
                                Strip **result, RwBool preprocess)
{
    StripBin bins[BINS];
    StripPools pools;
    StripEdge *edges = NULL, *next = NULL, *reverse = NULL;
    StripEntry **entries;
    Strip *forward, *backward;
    RwUInt32 i, used = 0;
    for (i = 0; i < BINS; ++i)
        bins[i].live = NULL;
    pools.entries = pools.edges = NULL;
    entries = TriStripBinEntryArrayCreate(count, &pools, &edges, triangles);
    for (i = 0; i < count; ++i)
        ADD_ENTRY(entries[i], live)
    forward = NewWorkStrip(count);
    backward = NewWorkStrip(count);

    while (used < count) {
        RwInt32 pass = preprocess ? 0 : COMMIT - 1;
        RwUInt32 longest = 0, first, best, before;
        if (bins[0].live) {
            EmitIsolated(bins, triangles, result, TRUE);
            ++used;
            continue;
        }
        for (i = 1; !bins[i].live; ++i)
            ;
        first = best = FirstCorner(bins[i].live);
        before = used;
        do {
            RwUInt32 corner;
            ResetTrial(bins, edges, entries, count);
            switch (pass++) {
            case 0: corner = first % CORNERS; break;
            case 1: corner = (first + 1) % CORNERS; break;
            case 2: corner = (first + 2) % CORNERS; break;
            default: corner = best; break;
            }
            START_STRIP(bins[i].live, corner, pass)
            if (pass < COMMIT ? reverse->trialRemaining : reverse->remaining) {
                FOLLOW_REVERSE(pass)
                if (used > longest) {
                    best = corner;
                    longest = used;
                }
                if (pass == COMMIT)
                    EmitStrip(result, forward, backward);
            } else {
                if (used > longest) {
                    best = corner;
                    longest = used;
                }
                if (pass == COMMIT)
                    EmitStrip(result, forward, NULL);
            }
        } while (pass < COMMIT);
    }
    DELETE_STRIP(backward)
    DELETE_STRIP(forward)
    FreeGraph(&pools, edges, entries, count);
    return TRUE;
}

/* Score every available starting triangle and orientation before committing. */
static RwBool TriStripStripTrisExhaustive(const RpBuildMeshTriangle *triangles,
                                          RwUInt32 count, Strip **result)
{
    StripBin bins[BINS];
    StripPools pools;
    StripEdge *edges = NULL, *next = NULL, *reverse = NULL;
    StripEntry **entries;
    Strip *forward, *backward;
    RwUInt32 i, used = 0, bestCorner = 0;
    for (i = 0; i < BINS; ++i)
        bins[i].live = NULL;
    pools.entries = pools.edges = NULL;
    entries = TriStripBinEntryArrayCreate(count, &pools, &edges, triangles);
    for (i = 0; i < count; ++i)
        ADD_ENTRY(entries[i], live)
    forward = NewWorkStrip(count);
    backward = NewWorkStrip(count);
    while (used < count) {
        RwUInt32 before = used;
        RwInt32 bestScore = -1;
        StripEntry *best = NULL;
        if (bins[0].live) {
            EmitIsolated(bins, triangles, result, FALSE);
            ++used;
            continue;
        }
        for (i = 1; i < BINS; ++i) {
            StripEntry *entry;
            for (entry = bins[i].live; entry; entry = entry->live.next) {
                RwUInt32 corner;
                for (corner = 0; corner < CORNERS; ++corner) {
                    if (entry->live.edges[(corner + 1) % CORNERS]->remaining) {
                        RwInt32 added, score;
                        ResetTrial(bins, edges, entries, count);
                        START_STRIP(entry, corner, 1)
                        added = used - before;
                        score = added - (forward->count - added);
                        if (score > bestScore) {
                            bestScore = score;
                            best = entry;
                            bestCorner = corner;
                        }
                    }
                }
            }
        }
        START_STRIP(best, bestCorner, COMMIT)
        if (reverse->remaining) {
            FOLLOW_REVERSE(COMMIT)
            EmitStrip(result, forward, backward);
        } else
            EmitStrip(result, forward, NULL);
    }
    DELETE_STRIP(backward)
    DELETE_STRIP(forward)
    FreeGraph(&pools, edges, entries, count);
    return TRUE;
}

/* Connect strips with degenerate triangles, preserving the winding parity. */
static RwBool TriStripJoin(Strip **list)
{
    Strip *joined, *strip, *next;
    RwUInt32 i;
    if (!*list)
        return FALSE;
    joined = NEW_STRIP();
    joined->count = 0;
    joined->capacity = 0;
    for (strip = *list; strip; strip = strip->next)
        joined->capacity += strip->count + JOIN_ALLOWANCE;
    joined->indices = MALLOC(STRIP_BYTES(joined->capacity));
    strip = *list;
    for (i = 0; i < strip->count; ++i) {
        joined->indices[joined->count] = strip->indices[i];
        ++joined->count;
    }
    FREE(strip->indices);
    strip->indices = NULL;
    next = strip->next;
    ourGlobals.memoryFree(MESH_GLOBALS->strips, strip);
    strip = next;
    while (strip) {
        if (!(joined->count & 1)) {
            RxVertexIndex *out = joined->indices + joined->count;
            RxVertexIndex *in = strip->indices;
            joined->count += 5;
            out[0] = out[-1];
            out[1] = in[0];
            out[2] = in[0];
            out[3] = in[1];
            out[4] = in[2];
        } else {
            RxVertexIndex *out = joined->indices + joined->count;
            RxVertexIndex *in = strip->indices;
            joined->count += 6;
            out[0] = out[-1];
            out[1] = in[0];
            out[2] = in[0];
            out[3] = in[0];
            out[4] = in[1];
            out[5] = in[2];
        }
        for (i = CORNERS; i < strip->count; ++i) {
            joined->indices[joined->count] = strip->indices[i];
            ++joined->count;
        }
        FREE(strip->indices);
        strip->indices = NULL;
        next = strip->next;
        ourGlobals.memoryFree(MESH_GLOBALS->strips, strip);
        strip = next;
    }
    *list = joined;
    joined->next = NULL;
    return TRUE;
}

/* Sort triangle pointers by material and count the resulting runs. */
#define SORT_BY_MATERIAL(count) { \
    for (i = 0; i < build->numTriangles; ++i) \
        sorted[i] = &build->meshTriangles[i]; \
    qsort(sorted, build->numTriangles, sizeof(*sorted), SortPolygons); \
    count = 1; \
    if (build->numTriangles > 1) { \
        RpMaterial *material = sorted[0]->material; \
        for (i = 1; i < build->numTriangles; ++i) { \
            if (sorted[i]->material != material) { \
                material = sorted[i]->material; \
                ++count; \
            } \
        } \
    } \
}

/* Build one joined strip per material and pack the meshes and indices together. */
static inline RpMeshHeader *BuildStripMeshes(RpBuildMesh *build, RwBool preprocess,
                                             RwBool exhaustive)
{
    Strip *list;
    RwUInt16 numMeshes = 0;
    RpMesh **meshes, *groups, *mesh;
    RpBuildMeshTriangle **sorted, **source;
    RwUInt32 i, j, numGroups, bytes, total;
    RpMeshHeader *header;
    RxVertexIndex *indices;

    sorted = MALLOC(build->numTriangles * sizeof(*sorted));
    if (!sorted)
        return NULL;
    SORT_BY_MATERIAL(numGroups)
    meshes = MALLOC(numGroups * sizeof(*meshes));
    groups = MALLOC(numGroups * sizeof(*groups));
    numGroups = 1;
    groups[0].numIndices = 0;
    groups[0].material = sorted[0]->material;
    groups[0].indices = NULL;
    /* Each group holds its starting position until its length is known. */
    if (build->numTriangles > 1) {
        for (i = 0; i < build->numTriangles - 1; ++i) {
            if (sorted[i]->material != sorted[i + 1]->material) {
                groups[numGroups].material = sorted[i + 1]->material;
                groups[numGroups].numIndices = i + 1;
                groups[numGroups].indices = NULL;
                groups[numGroups - 1].numIndices = i + 1 - groups[numGroups - 1].numIndices;
                ++numGroups;
            }
        }
    }
    groups[numGroups - 1].numIndices = build->numTriangles - groups[numGroups - 1].numIndices;
    MESH_GLOBALS->strips = RwFreeListCreate(sizeof(Strip),
        build->numTriangles / STRIP_BLOCK_DIVISOR + STRIP_BLOCK_MIN, 0);
    source = sorted;
    list = NULL;
    for (i = 0; i < numGroups; ++i) {
        Strip *strip;
        RpBuildMeshTriangle *triangles = MALLOC(groups[i].numIndices * sizeof(*triangles));
        for (j = 0; j < groups[i].numIndices; ++j)
            triangles[j] = **source++;
        if (exhaustive)
            TriStripStripTrisExhaustive(triangles, groups[i].numIndices, &list);
        else
            TriStripStripTris(triangles, groups[i].numIndices, &list, preprocess);
        TriStripJoin(&list);
        for (strip = list; strip; strip = strip->next) {
            mesh = MALLOC(sizeof(*mesh) + strip->count * sizeof(RxVertexIndex));
            mesh->numIndices = strip->count;
            mesh->material = groups[i].material;
            mesh->indices = (RxVertexIndex *)(mesh + 1);
            for (j = 0; j < strip->count; ++j)
                mesh->indices[j] = strip->indices[j];
            meshes[numMeshes] = mesh;
            ++numMeshes;
        }
        while (list) {
            strip = list;
            list = strip->next;
            DELETE_STRIP(strip)
        }
        FREE(triangles);
    }
    RwFreeListDestroy(MESH_GLOBALS->strips);
    MESH_GLOBALS->strips = NULL;
    bytes = sizeof(RpMeshHeader);
    total = 0;
    for (i = 0; i < numMeshes; ++i) {
        total += meshes[i]->numIndices;
        bytes += sizeof(RpMesh) + meshes[i]->numIndices * sizeof(RxVertexIndex);
    }
    header = MALLOC(bytes);
    header->flags = rpMESHHEADERTRISTRIP;
    header->numMeshes = numMeshes;
    header->totalIndicesInMesh = total;
    header->firstMeshOffset = 0;
    header->serialNum = MESH_GLOBALS->serial;
    ++MESH_GLOBALS->serial;
    mesh = (RpMesh *)(header + 1);
    indices = (RxVertexIndex *)(mesh + numMeshes);
    for (i = 0; i < numMeshes; ++i, ++mesh) {
        mesh->indices = indices;
        mesh->numIndices = meshes[i]->numIndices;
        mesh->material = meshes[i]->material;
        memcpy(indices, meshes[i]->indices, meshes[i]->numIndices * sizeof(*indices));
        indices += mesh->numIndices;
        FREE(meshes[i]);
        meshes[i] = NULL;
    }
    FREE(sorted);
    FREE(meshes);
    FREE(groups);
    return header;
}

/* Generate strips with the requested amount of preprocessing. */
static RpMeshHeader *TriStripMeshGenerate(RpBuildMesh *build, RwBool preprocess)
{
    return BuildStripMeshes(build, preprocess, FALSE);
}

/* Use all possible starting triangles for each material. */
RpMeshHeader *RpTriStripMeshExhaustiveGenerate(RpBuildMesh *build, void *data)
{
    return BuildStripMeshes(build, FALSE, TRUE);
}

/* Generate triangle lists, grouping by material and sorting each list. */
RpMeshHeader *_rpTriListMeshGenerate(RpBuildMesh *build, void *data)
{
    RpBuildMeshTriangle **sorted = MALLOC(build->numTriangles * sizeof(*sorted));
    if (sorted) {
        RwUInt32 i, count, bytes;
        RpMeshHeader *header;
        RpMesh *mesh;
        RxVertexIndex *indices;
        SORT_BY_MATERIAL(count)
        bytes = sizeof(RpMeshHeader) + count * sizeof(RpMesh) +
                build->numTriangles * CORNERS * sizeof(RxVertexIndex);
        header = MALLOC(bytes);
        if (!header) {
            FREE(sorted);
            WORLD_ERROR((E_RW_NOMEM, bytes));
            return NULL;
        }
        header->flags = 0;
        header->numMeshes = 1;
        header->serialNum = MESH_GLOBALS->serial;
        header->firstMeshOffset = 0;
        mesh = (RpMesh *)(header + 1);
        indices = (RxVertexIndex *)(mesh + count);
        header->totalIndicesInMesh = build->numTriangles * CORNERS;
        mesh->material = sorted[0]->material;
        mesh->numIndices = 0;
        mesh->indices = indices;
        ++MESH_GLOBALS->serial;
        i = 0;
        do {
            RpBuildMeshTriangle *tri;
            if (sorted[i]->material != mesh->material) {
                ++mesh;
                ++header->numMeshes;
                mesh->material = sorted[i]->material;
                mesh->numIndices = 0;
                mesh->indices = indices;
            }
            tri = sorted[i];
            *indices++ = tri->vertIndex[0];
            *indices++ = tri->vertIndex[1];
            *indices++ = tri->vertIndex[2];
            mesh->numIndices += CORNERS;
        } while (++i < build->numTriangles);
        _rpMeshHeaderForAllMeshes(header, SortPolygonsInTriListMesh, NULL);
        FREE(sorted);
        return header;
    }
    WORLD_ERROR((E_RW_NOMEM, build->numTriangles * sizeof(*sorted)));
    return NULL;
}

/* Make one three-index strip for each input triangle. */
RpMeshHeader *RpTriStripMeshTrivialGenerate(RpBuildMesh *build, void *data)
{
    RwInt32 count = build->numTriangles;
    RpBuildMeshTriangle *tri = build->meshTriangles;
    RwInt32 total = CORNERS * count;
    RwUInt32 bytes = sizeof(RpMeshHeader) + count * sizeof(RpMesh) + total * sizeof(RxVertexIndex);
    RpMeshHeader *header = MALLOC(bytes);
    RpMesh *mesh;
    RxVertexIndex *indices;
    memset(header, DEBUG_FILL, bytes);
    header->flags = rpMESHHEADERTRISTRIP;
    header->numMeshes = count;
    header->serialNum = 0;
    header->totalIndicesInMesh = total;
    header->firstMeshOffset = 0;
    mesh = (RpMesh *)(header + 1);
    indices = (RxVertexIndex *)(mesh + count);
    while (--count >= 0) {
        mesh->indices = indices;
        mesh->material = tri->material;
        mesh->numIndices = CORNERS;
        *indices++ = tri->vertIndex[0];
        *indices++ = tri->vertIndex[1];
        *indices++ = tri->vertIndex[2];
        ++tri;
        ++mesh;
    }
    return header;
}

/* Generate strips using the first preferred rotation. */
RpMeshHeader *RpTriStripMeshDefaultGenerate(RpBuildMesh *build, void *data)
{
    return TriStripMeshGenerate(build, FALSE);
}

/* Compare the three initial rotations for each strip. */
RpMeshHeader *RpTriStripMeshPreprocessGenerate(RpBuildMesh *build, void *data)
{
    return TriStripMeshGenerate(build, TRUE);
}

/* Install a custom strip generator or restore the default. */
RwBool RpMeshSetTriStripMethod(RpTriStripMeshCallBack callback, void *data)
{
    if (callback) {
        MeshopStatic.generate = callback;
        MeshopStatic.data = data;
    } else {
        MeshopStatic.generate = RpTriStripMeshDefaultGenerate;
        MeshopStatic.data = NULL;
    }
    return TRUE;
}

/* Return the active generator and its user data. */
RwBool RpMeshGetTriStripMethod(RpTriStripMeshCallBack *callback, void **data)
{
    if (callback)
        *callback = MeshopStatic.generate;
    if (data)
        *data = MeshopStatic.data;
    return TRUE;
}

/* Dispatch mesh generation and release the build mesh on success. */
RpMeshHeader *_rpMeshOptimise(RpBuildMesh *build, RwUInt32 flags)
{
    void *data = NULL;
    if (build) {
        RpTriStripMeshCallBack generate;
        RpMeshHeader *header;
        if (!build->numTriangles) {
            _rpBuildMeshDestroy(build);
            return &MeshopStatic.empty;
        }
        if (flags & rpMESHHEADERTRISTRIP) {
            generate = MeshopStatic.generate;
            data = MeshopStatic.data;
        } else
            generate = _rpTriListMeshGenerate;
        header = generate(build, data);
        if (!header)
            return NULL;
        _rpBuildMeshDestroy(build);
        return header;
    }
    return NULL;
}

#define PIXEL_FORMAT(raster) (RwRasterGetFormat(raster) & rwRASTERFORMATPIXELFORMATMASK)
#define SORT_ALPHA(material, key) { \
    if (material) { \
        if ((material)->texture) { \
            RwRaster *raster = (material)->texture->raster; \
            if (PIXEL_FORMAT(raster) == rwRASTERFORMAT1555 || \
                PIXEL_FORMAT(raster) == rwRASTERFORMAT4444 || \
                PIXEL_FORMAT(raster) == rwRASTERFORMAT8888) \
                (key) |= ALPHA_SORT_BIT; \
        } \
        if ((material)->color.alpha != OPAQUE) \
            (key) |= ALPHA_SORT_BIT; \
    } \
}

/* Order material groups by alpha use and then by material address. */
static int SortPolygons(const void *left, const void *right)
{
    RpMaterial *a = (*(RpBuildMeshTriangle *const *)left)->material;
    RpMaterial *b = (*(RpBuildMeshTriangle *const *)right)->material;
    RwInt32 first, second;
    if (a == b)
        return 0;
    first = a > b;
    second = first ^ 1;
    SORT_ALPHA(a, first)
    SORT_ALPHA(b, second)
    return first - second;
}
