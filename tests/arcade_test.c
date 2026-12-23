// Host-side check that the arcade car feels right. cc tests/arcade_test.c -lm && ./a.out
#include <stdio.h>
#include <stdlib.h>
#include "../source/vehicle.h"
#define DT (1.f/60)
static int bad, uns; static void chk(const char *n, float v, float lo, float hi) { int ok = v >= lo && v <= hi; bad += !ok; printf("%-52s %7.2f  [%g..%g] %s\n", n, v, lo, hi, ok ? "ok" : "FAIL"); }
// a thumb on the D-pad, 0.15 s behind events, on a road that swings left and right with the game's bends. Returns worst distance from lane centre.
static float thumb(int K, float mu, float kmax, float sp, float *used, int seed) {
    Vehicle v; vehInit(&v, K); v.mu = mu; v.vx = sp; v.gear = 5; float lat = 0, h = 0, k = 0, worst = 0, hl[64] = { 0 }; int press = 0, n = 0, on = 0; srand(seed); float tk = 0;
    for (int i = 0; i < 60 * 90; i++) { if (i % 130 == 0) tk = (rand() % 200 - 100) / 100.f * kmax; k += (tk - k) * .035f; h += k * v.vx * DT; float e = v.yaw - h; lat += (v.vx * sinf(e) + v.vy * cosf(e)) * DT;
        hl[n++ & 63] = lat; if (i % 6 == 0) { float o = hl[(n - 10) & 63], p = hl[(n - 22) & 63], w = o + (o - p) * 1.6f; press = i < 60 ? 0 : w > .8f ? -1 : w < -.8f ? 1 : 0; } on += press != 0;
        arcStep(&v, DT, v.vx < sp, false, press, k, e); if (fabsf(lat) > worst) worst = fabsf(lat); }
    *used = on / 5400.f; return worst;
}
// worst and average over twelve different roads
static float thumbs(int K, float mu, float kmax, float sp, float *used) { float w = 0, u; *used = 0; for (int s = 1; s <= 12; s++) { w = fmaxf(w, thumb(K, mu, kmax, sp, &u, s)); *used += u / 12; } return w; }
int main(void) {
    for (int K = 0; K < 3; K++) { printf("== %s\n", specs[K].name); Vehicle v; vehInit(&v, K); float t = 0, t1 = 0, t2 = 0; while (t < 40) { arcStep(&v, DT, 1, 0, 0, 0, 0); t += DT; if (!t1 && v.vx > 27.78f) t1 = t; if (!t2 && v.vx > 44.4f) t2 = t; }
        chk("0-100 km/h (s)", t1, 2.8, 4.6); chk("0-160 km/h (s)", t2, 5, 9.5); chk("top speed (km/h)", v.vx * 3.6f, 215, 255);
        v.vx = 27.78f; float z = v.z; while (v.vx > .5f) arcStep(&v, DT, 0, 1, 0, 0, 0); chk("100-0 (m)", v.z - z, 18, 30);
        for (int s = 0; s < 2; s++) { vehInit(&v, K); v.vx = s ? 40 : 16; int i = 0; while (v.x < 3.5f && i < 300) { arcStep(&v, DT, 1, 0, 1, 0, v.yaw); i++; } chk(s ? "one lane across at 144 km/h, button held (s)" : "one lane across at 58 km/h, button held (s)", i * DT, .4, 1.2); }
        vehInit(&v, K); v.vx = 30; for (int i = 0; i < 40; i++) arcStep(&v, DT, 1, 0, 1, 0, v.yaw); int n = 0; while (fabsf(v.yaw) > .03f && n < 200) { arcStep(&v, DT, 1, 0, 0, 0, v.yaw); n++; } chk("runs straight after letting go within (s)", n * DT, .1, .7);
        vehInit(&v, K); v.vx = 30; float sl = 0; for (int i = 0; i < 60; i++) { arcStep(&v, DT, 1, 1, 1, 0, 1); sl = fmaxf(sl, fabsf(atan2f(v.vy, v.vx)) * 57.3f); } chk("drift angle (deg)", sl, 12, 40); chk("speed kept through a 1 s drift (%)", hypotf(v.vx, v.vy) / .3f, 80, 110); for (int i = 0; i < 40; i++) arcStep(&v, DT, 1, 0, 0, 0, 1); chk("straight again after letting go (deg)", fabsf(atan2f(v.vy, v.vx)) * 57.3f, 0, 3);
        vehInit(&v, K); for (int i = 0; i < 120; i++) arcStep(&v, DT, 0, 1, 0, 0, 0); chk("brake held when stopped reverses (m/s)", v.vx, -9.5, -4); int j = 0; while (v.vx < 5 && j < 200) { arcStep(&v, DT, 1, 0, 0, 0, 0); j++; } chk("then gas drives off within (s)", j * DT, .3, 2);
        float u; chk("thumb, town bends at 80 km/h: worst drift off line (m)", thumbs(K, 1, .016f, 22, &u), 0, 2.2); chk("   share of the time steering", u, .02, .6); chk("thumb, highway bends at 160 km/h (m)", thumbs(K, 1, .0085f, 44, &u), 0, 2.6); chk("thumb, wet highway at 130 km/h (m)", thumbs(K, .68f, .0085f, 36, &u), 0, 2.6); chk("   share of the time steering", u, .02, .6);
        for (int s = 0; s < 400; s++) { vehInit(&v, K); srand(s); v.mu = .4f + .6f * (s % 5) / 4; float in = 0; for (int i = 0; i < 2400; i++) { if (i % 20 == 0) in = rand() % 3 - 1; arcStep(&v, DT, rand() % 3 > 0, rand() % 4 == 0, in, .01f, sinf(i * .01f)); if (!(fabsf(v.vx) < 80) || !(fabsf(v.vy) < 60) || !(fabsf(v.r) < 4)) { if (!uns++) printf("unstable: seed %d step %d vx %.1f vy %.1f r %.1f\n", s, i, v.vx, v.vy, v.r); bad++; break; } } } }
    printf(bad ? "FAILED %d\n" : "arcade model ok, 1200 random drives stable\n", bad); return bad;
}
