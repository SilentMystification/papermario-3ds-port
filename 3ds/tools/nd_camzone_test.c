/* BEHAVFIX host test: the real zone camera (src/cam_mode_zone_interp.c). Leaving all camera zones keeps the view of the last
 * zone and follows the player, as on the N64. It does not change to camera->controlSettings. */
#include <stdio.h>
float cosf(float), sinf(float), fabsf(float);
#include "common.h"
#include "camera.h"

CollisionData gZoneCollisionData;
static Collider zones[1];
static CameraControlSettings zoneSettings;
static int inZone;

s32 test_ray_zones(f32 sx, f32 sy, f32 sz, f32 dx, f32 dy, f32 dz, f32* hx, f32* hy, f32* hz, f32* depth, f32* nx, f32* ny, f32* nz) {
    return inZone ? 0 : -1;
}
f32 atan2(f32 sx, f32 sz, f32 ex, f32 ez) { return 0.0f; }
f32 cos_rad(f32 x) { return cosf(x); }
f32 sin_rad(f32 x) { return sinf(x); }
f32 cos_deg(f32 x) { return cosf(x * 0.017453292f); }
f32 sin_deg(f32 x) { return sinf(x * 0.017453292f); }
f32 dist2D(f32 ax, f32 ay, f32 bx, f32 by) { return __builtin_sqrtf((ax - bx) * (ax - bx) + (ay - by) * (ay - by)); }

void update_camera_zone_interp(Camera* camera);

static int bad;
#define NEAR(a, b) do { float x = (a), y = (b); if (fabsf(x - y) > 0.5f) { bad++; printf("camzone FAIL line %d: %f != %f\n", __LINE__, x, y); } } while (0)

int main(void) {
    static Camera cam;
    int i;

    zoneSettings.type = CAM_CONTROL_FIXED_ORIENTATION;
    zoneSettings.boomLength = 500.0f;
    zoneSettings.boomPitch = 15.0f;
    zoneSettings.viewPitch = -6.0f;
    zoneSettings.points.two.Bx = 50.0f;
    zones[0].camSettings = &zoneSettings;
    gZoneCollisionData.colliderList = zones;
    cam.controlSettings = zoneSettings;
    cam.controlSettings.boomLength = 130.0f; /* what a script left in the camera */
    cam.controlSettings.boomPitch = 40.0f;
    cam.moveSpeed = 1.0f;
    cam.params.world.zoomPercent = 100;
    cam.needsReinit = true;

    inZone = 1;
    for (i = 0; i < 60; i++) {
        cam.targetPos.x = i;
        update_camera_zone_interp(&cam);
    }
    NEAR(cam.curBoomLength, 500.0f);
    inZone = 0;
    for (i = 60; i < 200; i++) {
        cam.targetPos.x = i;
        update_camera_zone_interp(&cam);
        NEAR(cam.curBoomLength, 500.0f);
    }
    NEAR(cam.nextRig.boomPitch, 15.0f);
    NEAR(cam.nextRig.targetPos.x, 199.0f);
    if (cam.curSettings != NULL) {
        bad++;
        printf("camzone FAIL: curSettings is set outside all zones\n");
    }
    if (bad == 0) {
        printf("camzone ok\n");
    }
    return bad != 0;
}
