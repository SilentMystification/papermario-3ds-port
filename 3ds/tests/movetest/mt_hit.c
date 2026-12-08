/* MOVETEST: byte order of the collision data that movement reads. For every map hit file: the port swap (swap_hit_file, extracted from
 * 3ds/src/pm_map.c by movetest.sh) and then the real load_hit_data (src/collision.c). Every loaded value is compared with a big endian read of
 * the file, the way the N64 reads it. Usage: mt_hit <hit file> ... */
#include "common.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void mt_swap_hit_file(u8* hit, u32 size);
struct HitFile;
void load_hit_data(s32 idx, struct HitFile* hit);
extern CollisionData gCollisionData;
extern CollisionData gZoneCollisionData;

static MapSettings settings;
MapSettings* get_current_map_settings(void) { return &settings; }
void* collision_heap_malloc(s32 size) { return calloc(1, size ? size : 1); }
s32 gOverrideFlags;

static u32 be32(const u8* p) { return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3]; }
static s16 be16(const u8* p) { return (s16)((p[0] << 8) | p[1]); }
static f32 bef(const u8* p) {
    union { u32 u; f32 f; } v;
    v.u = be32(p);
    return v.f;
}

#define CHECK(c, what) if (!(c)) { printf("movetest FAIL hit %s section %d collider %d: %s\n", name, idx, i, what); return 0; }

static int check(const char* name, s32 idx, const u8* be, u32 off, CollisionData* data) {
    const u8* h = be + off;
    const u8* coll = be + be32(h + 4);
    const u8* vert = be + be32(h + 0xC);
    const u8* box = be + be32(h + 0x14);
    s32 numColliders = be16(h);
    s32 numVerts = be16(h + 8);
    s32 numBoxWords = be16(h + 0x10);
    s32 i = -1, j, k;

    CHECK(data->numColliders == numColliders, "collider count");
    for (k = 0; k < numVerts; k++) {
        CHECK(data->vertices[k].x == be16(vert + 6 * k) && data->vertices[k].y == be16(vert + 6 * k + 2) && data->vertices[k].z == be16(vert + 6 * k + 4), "vertex");
    }
    for (i = 0; i < numColliders; i++) {
        const u8* c = coll + 12 * i;
        Collider* got = &data->colliderList[i];
        s32 boxAt = be16(c);
        s32 numTris = be16(c + 6);
        const u8* tris = be + be32(c + 8);

        CHECK(got->nextSibling == be16(c + 2) && got->firstChild == be16(c + 4) && got->numTriangles == numTris, "tree links");
        CHECK(got->nextSibling >= -1 && got->nextSibling < numColliders && got->firstChild >= -1 && got->firstChild < numColliders, "link range");
        for (j = 0; j < numTris; j++) {
            u32 t = be32(tris + 4 * j);
            ColliderTriangle* tri = &got->triangleTable[j];
            s32 v1 = t & 0x3FF, v2 = (t >> 10) & 0x3FF, v3 = (t >> 20) & 0x3FF;

            CHECK(v1 < numVerts && v2 < numVerts && v3 < numVerts, "vertex index past the vertex table");
            CHECK(tri->v1 == &data->vertices[v1] && tri->v2 == &data->vertices[v2] && tri->v3 == &data->vertices[v3], "triangle");
            CHECK(tri->oneSided == (s32)((t >> 30) & 1), "one sided bit");
        }
        if (numTris && boxAt >= 0 && idx == 0) { /* colliders: min, max (floats, grown by 1 per collider that names the box) and flags */
            CHECK(boxAt + 7 <= numBoxWords, "box past the box data");
            CHECK(got->flags == (s32)be32(box + 4 * boxAt + 24), "collider flags");
            for (k = 0; k < 3; k++) {
                f32 mn = ((f32*)&got->aabb->min)[k], mx = ((f32*)&got->aabb->max)[k];
                CHECK(mn <= bef(box + 4 * boxAt + 4 * k) - 1.0f && mx >= bef(box + 4 * boxAt + 12 + 4 * k) + 1.0f, "bounding box");
                CHECK(bef(box + 4 * boxAt + 4 * k) - mn < 64.0f && mx - bef(box + 4 * boxAt + 12 + 4 * k) < 64.0f, "bounding box range");
            }
        }
    }
    if (idx == 1) { /* zones: the box words are camera settings, all 32 bit */
        for (k = 0; k < numBoxWords; k++) {
            i = k;
            CHECK(((u32*)data->aabbs)[k] == be32(box + 4 * k), "camera setting word");
        }
    }
    return 1;
}

int main(int argc, char** argv) {
    static u8 le[0x100000], be[0x100000];
    int a, maps = 0, tris = 0;
    s32 i;

    for (a = 1; a < argc; a++) {
        FILE* f = fopen(argv[a], "rb");
        u32 size, off[2];
        s32 idx;

        if (f == NULL) {
            printf("movetest FAIL hit: no file %s\n", argv[a]);
            return 1;
        }
        size = fread(be, 1, sizeof be, f);
        fclose(f);
        memcpy(le, be, size);
        mt_swap_hit_file(le, size);
        off[0] = be32(be);
        off[1] = be32(be + 4);
        settings.hitAssetCollisionOffset = off[0];
        settings.hitAssetZoneOffset = off[1];
        for (idx = 0; idx < 2; idx++) {
            CollisionData* data = idx == 0 ? &gCollisionData : &gZoneCollisionData;
            if (off[idx] == 0) {
                continue;
            }
            load_hit_data(idx, (struct HitFile*)le);
            if (!check(argv[a], idx, be, off[idx], data)) {
                return 1;
            }
            for (i = 0; i < data->numColliders; i++) {
                tris += data->colliderList[i].numTriangles;
            }
        }
        maps++;
    }
    printf("movetest hit ok: %d maps, %d triangles\n", maps, tris);
    return 0;
}
