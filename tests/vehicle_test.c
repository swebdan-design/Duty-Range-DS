// Host-side check of the car against real-world expectations. cc tests/vehicle_test.c -lm && ./a.out
#include <stdio.h>
#include <stdlib.h>
#include "../source/vehicle.h"
#define DT (1.f/120)
static int bad, K; static void chk(const char *n, float v, float lo, float hi) { int ok = v >= lo && v <= hi; bad += !ok; printf("%-46s %7.2f  [%g..%g] %s\n", n, v, lo, hi, ok ? "ok" : "FAIL"); }
static void hold(Vehicle *v, float sp) { for (int i = 0; i < 120; i++) vehStep(v, DT, v->vx < sp ? .8f : 0, 0); }
static float stop(float mu, float v0) { Vehicle v; vehInit(&v, K); v.mu = mu; v.vx = v0; v.gear = 6; for (int i = 0; i < 30; i++) vehStep(&v, DT, 0, 0); v.vx = v0; float x = v.z; while (v.vx > .5f) vehStep(&v, DT, 0, 1); return v.z - x; }
static float skid(float mu, float sp, float wheel, bool esc, float *beta) { Vehicle v; vehInit(&v, K); v.mu = mu; v.esc = esc; v.vx = sp; v.gear = 4; float m = 0; *beta = 0; for (int i = 0; i < 120 * 6; i++) { v.wheel += vclamp(wheel - v.wheel, -4 * DT, 4 * DT); vehStep(&v, DT, v.vx < sp ? .5f : 0, 0); if (i > 360) { float a = fabsf(v.vx * v.r) / G_; if (a > m) m = a; } float b = fabsf(atan2f(v.vy, v.vx)); if (b > *beta) *beta = b; } return m; }
int main(void) {
    static const float e0[3][2] = { { 5.6, 7.2 }, { 5.2, 6.8 }, { 6.8, 8.8 } }, ts[3][2] = { { 225, 262 }, { 225, 262 }, { 210, 250 } };
    for (K = 0; K < 3; K++) { printf("== %s\n", specs[K].name);
    Vehicle v; vehInit(&v, K); float t = 0, t60 = 0, t100 = 0, t160 = 0; while (t < 90) { vehStep(&v, DT, 1, 0); t += DT; if (!t60 && v.vx > 16.67f) t60 = t; if (!t100 && v.vx > 27.78f) t100 = t; if (!t160 && v.vx > 44.4f) t160 = t; }
    chk("0-60 km/h (s)", t60, K == 2 ? 3.4f : 2.4f, K == 2 ? 4.8f : 3.6f); chk("0-100 km/h (s), loaded", t100, e0[K][0], e0[K][1]); chk("0-160 km/h (s)", t160, 12, 21); chk("top speed (km/h)", v.vx * 3.6f, ts[K][0], ts[K][1]);
    chk("100-0 dry (m)", stop(1, 27.78f), 35, 47); chk("100-0 wet (m)", stop(.68f, 27.78f), 52, 70); chk("60-0 dry (m)", stop(1, 16.67f), 12, 18);
    float b; chk("steady cornering, dry (g)", skid(1, 22, 2.4f, true, &b), .8, 1.02); chk("steady cornering, wet (g)", skid(.68f, 22, 2.4f, true, &b), .52, .72);
    chk("ESC on: peak body slip, hard turn 100 km/h (deg)", (skid(1, 28, 3.f, true, &b), b * 57.3f), 0, 9);
    // lift-off + flick with ESC off must be able to slide; ESC on must stay tidy
    float bb[2]; for (int e = 0; e < 2; e++) { vehInit(&v, K); v.esc = e; v.mu = .6f; v.vx = 27; v.gear = 4; bb[e] = 0; for (int i = 0; i < 480; i++) { float w = i < 60 ? -2.6f : i < 180 ? 3.2f : 0; v.wheel += vclamp(w - v.wheel, -12 * DT, 12 * DT); vehStep(&v, DT, 0, i > 50 && i < 90 ? .5f : 0); float q = fabsf(atan2f(v.vy, fabsf(v.vx) + 1)); if (q > bb[e]) bb[e] = q; } }
    chk("wet flick, ESC off: body slip (deg)", bb[0] * 57.3f, 6, 180); chk("wet flick, ESC on: body slip (deg)", bb[1] * 57.3f, 0, 10);
    vehInit(&v, K); for (int i = 0; i < 600; i++) vehStep(&v, DT, 0, 0); chk("idle creep (km/h)", v.vx * 3.6f, 3, 9); v.reverse = true; v.vx = 0; for (int i = 0; i < 240; i++) vehStep(&v, DT, .3f, 0); chk("reverse gear goes backwards (m/s)", v.vx, -12, -1);
    vehInit(&v, K); hold(&v, 3.5f); v.wheel = 8; for (int i = 0; i < 1200; i++) vehStep(&v, DT, v.vx < 3 ? .3f : 0, 0); chk("turning radius at walking pace (m)", v.vx / fabsf(v.r), 4, 6.9);
    for (int s = 0; s < 400; s++) { vehInit(&v, K); srand(s); v.mu = .4f + .6f * (s % 5) / 4; v.esc = s & 1; for (int i = 0; i < 2400; i++) { if (i % 40 == 0) v.wheel = (rand() % 1500 - 750) / 100.f; vehStep(&v, 1.f / 60, rand() % 2, rand() % 5 == 0); if (!(fabsf(v.vx) < 90 && fabsf(v.vy) < 60 && fabsf(v.r) < 12)) { printf("unstable seed %d\n", s); bad++; break; } } }
    }
    printf(bad ? "FAILED %d\n" : "vehicle model ok, 400 random drives stable\n", bad); return bad;
}
