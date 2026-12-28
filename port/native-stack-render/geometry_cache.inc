// Private to frontend.cpp. Shares the decoder state and vertex ABI.
/* ================= Display-list geometry cache =================
   The overworld re-sends the same static model shape lists every frame (BEGIN/TEXCOORD/
   NORMAL/VTX.../END, no matrix or material commands) from the same addresses: ~9,000
   vertices and ~17 ms of CPU decode+lighting+conversion per frame in the emulator. Their
   GE output (object-space raw vertices, GE transform) depends only on the list bytes and a
   small entry state, so it is recorded once and replayed by memcpy while (a) the bytes at
   that address are unchanged (full memcmp, no hashing) and (b) the entry state matches.
   The exit primitive-slot state is restored too, so the result is exact by construction.
   Lists with any other command, any CPU-path polygon, or a mid-list flush are never cached. */
#include "g3_listcache.h"
#include "field_bounds.h"
#include "geometry_lru.h"
extern "C" const float *FieldClipMatrix();
// Adapters bracket synchronous field submissions even in standard layout.
// Preserve the existing wide scene path for starters and other field passes.
static bool submittingField;
extern "C" void PSPNativeFieldGeometry(int active) { submittingField = active != 0; }
static bool FieldGeometryActive() {
#ifdef PSPOKE_FULLDEX
    extern bool fieldWide3D;
    return submittingField || fieldWide3D;
#else
    return submittingField;
#endif
}
#include <cstdlib>
#include <malloc.h>
#include <pspkernel.h>
#ifndef PSP_NATIVE_LIST_CACHE
#define PSP_NATIVE_LIST_CACHE 1
#endif
struct ListEntry {
    FieldBounds bounds;
    const void *ptr;
    unsigned size;
    u8 *src;
    GuVertex *verts;
    unsigned nverts, polys, lastUse, skipUntil, deps, impureSize, impureSig;
    u8 mismatches, impure;
    G3GeomEntryState entry;
    G3SlotState exit;
    xyz_s_t prevIn, prevOut;
};
/* signature of a list's first words: an 'uncacheable' mark is dropped when the bytes at that address change
 */
static inline unsigned ListSig(const void *p, unsigned size) {
    const unsigned *w = (const unsigned *)p;
    unsigned n = size / 4;
    if (n > 8)
        n = 8;
    unsigned s = size;
    for (unsigned i = 0; i < n; i++)
        s = s * 31u + w[i];
    return s;
}
enum { kListSlots = 512, kListMaxEntries = 384, kListMaxBytes = 1536 * 1024, kListMaxOne = 64 * 1024 };
static ListEntry listTable[kListSlots];
static unsigned listEntries, listBytes, listFrame, listHighBytes;
static unsigned listHits, listRecords, listHitVerts, listVolatile, listBroken, listMissBytes, listMissState,
    listMissNoSrc;
/* Content-keyed cache (experiment): NNS scratch buffers send many different vertex lists through one address
   in a frame, so the address cache marks them volatile. Pure lists seen at a volatile address are stored and
   found by (size, hash of words) instead; a hit is still verified byte-for-byte and against the same
   entry-state deps. */
enum { kContentSlots = 1024, kContentProbe = 32, kContentMaxBytes = 1024 * 1024 };
static ListEntry contentTable[kContentSlots];
static unsigned contentBytes, contentHits, contentStores;
// This key only selects candidates. ContentFind checks all bytes, even
// on collisions between models that differ only at unsampled positions.
static inline unsigned ContentHash(const void *p, unsigned size) {
    const unsigned *w = (const unsigned *)p;
    unsigned h = 2166136261u ^ size, n = size >> 2;
    if (n <= 16) {
        for (unsigned i = 0; i < n; i++)
            h = (h ^ w[i]) * 16777619u;
    } else {
        for (unsigned i = 0; i < 16; i++)
            h = (h ^ w[(i * n) >> 4]) * 16777619u;
        h = (h ^ w[n - 1]) * 16777619u;
    }
    h ^= h >> 16;
    return h ? h : 1;
}
extern "C" void PSPNativeG3ListCacheStats(unsigned *hits, unsigned *records, unsigned *entries,
                                          unsigned *bytes, unsigned *hitVerts, unsigned *highBytes,
                                          unsigned *vol) {
    if (hits)
        *hits = listHits;
    if (records)
        *records = listRecords;
    if (entries)
        *entries = listEntries;
    if (bytes)
        *bytes = listBytes;
    if (hitVerts)
        *hitVerts = listHitVerts;
    if (highBytes)
        *highBytes = listHighBytes;
    if (vol)
        *vol = listVolatile | (listBroken << 16);
    listHits = listRecords = listHitVerts = 0;
}
static inline unsigned ListHash(const void *p) {
    uintptr_t v = (uintptr_t)p;
    return (unsigned)((v >> 2) * 2654435761u) >> 23;
} /* 9 bits */
enum { kListProbe = 64 };
static ListEntry *ListFind(const void *p) {
    unsigned i = ListHash(p);
    for (unsigned n = 0; n < kListProbe; n++) {
        ListEntry *e = &listTable[(i + n) & (kListSlots - 1)];
        if (e->ptr == p)
            return e;
        if (!e->ptr)
            return nullptr;
    }
    return nullptr;
}
static GeometryLRU<kListSlots> listLRU;
static GeometryLRU<kContentSlots> contentLRU;
// Keep the probe keys contiguous instead of fetching 32 large records on a miss.
static unsigned contentKeys[kContentSlots];
// A second map buffer can hold the same model at a different address.
// This index owns no data. Revalidate the slot after every lookup.
static unsigned short geometryHint[2048];
static unsigned sharedHits, geometryMisses, failedRecords, overflowRecords, probeEvictions;
extern "C" void FullDexRecordCounts(unsigned *failed, unsigned *overflow, unsigned *probes) {
    *failed = failedRecords;
    *overflow = overflowRecords;
    *probes = probeEvictions;
    failedRecords = overflowRecords = probeEvictions = 0;
}
extern "C" void FullDexGeometryCounts(unsigned *shared, unsigned *misses) {
    *shared = sharedHits;
    *misses = geometryMisses;
    sharedHits = geometryMisses = 0;
}
static unsigned budgetEvictions;
static void ContentInsert(ListEntry *e, unsigned hash) {
    unsigned slot = e - contentTable;
    contentKeys[slot] = hash;
    contentLRU.append(slot);
    contentBytes += e->size + e->nverts * sizeof(GuVertex);
}
static void ListDetach(ListEntry *e) {
    listLRU.remove(e - listTable);
    listBytes -= e->size + e->nverts * sizeof(GuVertex);
    listEntries--;
    e->src = nullptr;
    e->verts = nullptr;
    e->nverts = 0;
}
static void ListRelease(ListEntry *e) {
    free(e->src);
    G3ListDeferFree(e->verts);
    ListDetach(e);
}
static void ContentRelease(ListEntry *e) {
    unsigned slot = e - contentTable;
    contentLRU.remove(slot);
    contentKeys[slot] = 0;
    contentBytes -= e->size + e->nverts * sizeof(GuVertex);
    free(e->src);
    G3ListDeferFree(e->verts);
    e->src = nullptr;
    e->verts = nullptr;
    e->nverts = 0;
}
static unsigned boundsBudget, fieldCulled, fieldReused;
extern "C" void FullDexFieldStats(unsigned *culled, unsigned *reused, unsigned *evictions) {
    *evictions = budgetEvictions;
    budgetEvictions = 0;
    *culled = fieldCulled;
    *reused = fieldReused;
    fieldCulled = fieldReused = 0;
}
static void ReplayGeometry(ListEntry *e) {
    if (!e->nverts)
        return;
    G3SIM_ReplayRawBegin();
    if (FieldGeometryActive() && e->nverts >= 48) {
        e->bounds.extend(e->verts, e->nverts, boundsBudget);
        if (e->bounds.scanned == e->nverts && e->bounds.outside(FieldClipMatrix())) {
            // Keep the flush and the caller's slot and command-state updates.
            G3SIM_FlushArray();
            fieldCulled++;
            return;
        }
    }
    G3ListDrawDirect(e->verts, e->nverts);
}
static ListEntry *ContentFind(const void *src, unsigned size, unsigned h) {
    unsigned i = h & (kContentSlots - 1);
    for (unsigned n = 0; n < kContentProbe; n++) {
        unsigned slot = (i + n) & (kContentSlots - 1);
        if (contentKeys[slot] != h)
            continue;
        ListEntry *e = &contentTable[slot];
        if (e->size == size &&
            (!(e->deps & G3DEP_PREV) ||
             (prevXYZ.x == e->prevIn.x && prevXYZ.y == e->prevIn.y && prevXYZ.z == e->prevIn.z)) &&
            G3SIM_EntryStateMatches(&e->entry, e->deps) && G3FastEqual(e->src, src, size))
            return e;
    }
    return nullptr;
}
static ListEntry *ContentSlotFor(unsigned h) {
    unsigned i = h & (kContentSlots - 1);
    ListEntry *best = nullptr;
    for (unsigned n = 0; n < kContentProbe; n++) {
        ListEntry *e = &contentTable[(i + n) & (kContentSlots - 1)];
        if (!e->src)
            return e;
        if (!best || e->lastUse < best->lastUse)
            best = e;
    }
    probeEvictions++;
    ContentRelease(best);
    return best;
}
static void ContentMakeRoom(unsigned need) {
    while (contentBytes + need > kContentMaxBytes && contentLRU.oldest() != kContentSlots) {
        ContentRelease(&contentTable[contentLRU.oldest()]);
        budgetEvictions++;
    }
}
/* Linear probing, bounded. Dead keys (released entries, uncacheable marks) idle for 120 frames
   are reused as tombstones so a table of reused buffer addresses never fills up. */
static ListEntry *ListSlotFor(const void *p) {
    unsigned i = ListHash(p);
    ListEntry *tomb = nullptr;
    for (unsigned n = 0; n < kListProbe; n++) {
        ListEntry *e = &listTable[(i + n) & (kListSlots - 1)];
        if (e->ptr == p)
            return e;
        if (!e->ptr) {
            if (tomb)
                break;
            memset(e, 0, sizeof *e);
            e->ptr = p;
            return e;
        }
        if (!tomb && !e->src && e->lastUse + 120 < listFrame)
            tomb = e;
    }
    if (tomb) {
        memset(tomb, 0, sizeof *tomb);
        tomb->ptr = p;
        return tomb;
    }
    return nullptr;
}
static void ListMakeRoom(unsigned need) {
    while (listEntries && (listEntries >= kListMaxEntries || listBytes + need > kListMaxBytes)) {
        ListRelease(&listTable[listLRU.oldest()]);
        budgetEvictions++;
    }
}
