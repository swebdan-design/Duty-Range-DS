// DUTY RANGE - a law-enforcement range simulator for Nintendo DS. By Dan Schwebel.
// Top screen: first-person range (3D). Touch screen: stylus aiming pad / hands-on weapon handling.
#include <nds.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "assets.h"
#include "cars.h"
#include "world.h"

// ---------------------------------------------------------------- helpers
#define PI 3.14159265f
static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static u32 rs = 0x1234567;
static float rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (rs & 0xFFFF) / 65536.f; }
static float gauss(void) { float s = 0; for (int i = 0; i < 6; i++) s += rnd(); return (s - 3.f) * 1.41f; }
#define SND(n, vol, pan) soundPlaySample(snd_##n, SoundFormat_16Bit, sizeof(snd_##n), 22050, vol, pan, false, 0)
#define DT (1.f / 60.f)

// ---------------------------------------------------------------- weapon model
enum { G17, ACAR, M4, GOLD, NANA, ZAP, NWEP };
typedef struct {
    const char *name, *cal; int cap; bool pistol;
    float sway, disp, kick, damp, climb;   // rad, rad, rad/s, 1/s, rad
    const u8 *slide, *barrel, *frame, *mag; // touch-screen parts (rifles: frame = whole body)
    const u8 *fp, *fpPal, *fpBack, *fpBackPal; // first-person view
} WeaponDef;
#define PIST(k) s_##k##_slide, s_##k##_barrel, s_##k##_frame, s_##k##_mag, fp_##k, fp_##k##_pal
static const WeaponDef defs[NWEP] = {
    { "GLOCK 17", "9mm", 17, true, .0021f, .0013f, 1.05f, 14.f, .0040f, PIST(g17), fp_g17b, fp_g17b_pal },
    { "LITHGOW ACAR", "5.56mm", 30, false, .0010f, .0005f, .42f, 18.f, .0016f, 0, 0, s_acar_body, s_acar_mag, fp_acar, fp_acar_pal, 0, 0 },
    { "COLT M4", "5.56mm", 30, false, .0011f, .0006f, .46f, 17.f, .0018f, 0, 0, s_m4_body, s_acar_mag, fp_m4, fp_m4_pal, 0, 0 },
    { "THE GOLDEN ONE", "one round", 1, true, .0019f, .0009f, 1.9f, 10.f, .0060f, PIST(gold), 0, 0 },           // evidence locker from here on
    { "BANANA", "ripe", 6, true, .0030f, .0040f, .6f, 9.f, .0030f, PIST(nana), 0, 0 },
    { "MARTIAN ZAPPER", "pew", 24, true, .0016f, .0008f, .25f, 16.f, .0008f, PIST(zap), 0, 0 },
};
static bool lockerOpen; static int konami;
typedef struct { int travel, magx, magy; float ax, ay; int px[2], py[2]; } Handling; // travel of slide / charging handle, seated magazine position, well axis, pouch positions
static const Handling hand[2] = { { 46, 71, 55, 0.f, 1.f, { 2, 208 }, { 110, 110 } }, { 29, 151, 31, .207f, .978f, { 6, 52 }, { 100, 100 } } };
typedef struct {
    int type; bool chamber, dud, cocked, locked, magIn; int rounds, spare[2]; // spare = -1 when pouch is empty
    float slide; bool racked;
} Weapon;
Weapon W;                                  // not static: read by the automated tests
static const WeaponDef *D; static const Handling *Hd; static bool joke(void) { return W.type >= GOLD; }
static void loadWeaponTex(void);
bool weaponView; static int wepSel;
static bool forceDud;

static void chamberFromMag(void) {
    if (W.magIn && W.rounds > 0) { W.rounds--; W.chamber = true; W.dud = forceDud || rnd() < .012f; forceDud = false; }
}
static void freshWeapon(bool loaded) {
    memset(&W, 0, sizeof W); W.type = wepSel; D = &defs[wepSel]; Hd = &hand[D->pistol]; loadWeaponTex(); W.spare[0] = W.spare[1] = D->cap;
    if (loaded) { W.magIn = W.cocked = W.chamber = true; W.rounds = D->cap - 1; }
}
static bool wepReady(void) { return W.chamber && !W.locked && W.magIn && W.slide < 1; }

// ---------------------------------------------------------------- game state
enum { TITLE, MENU, PLAY, RESULT, CARPICK };
enum { M_QUAL, M_HOUSE, M_JUDGE, M_SPEED, M_RELOAD, M_LANE, M_DRIVE, M_COUNT };
enum { PH_LOAD, PH_STANDBY, PH_LIVE, PH_AWAY };
int state, mode, phase, stage, score, shots, hits, heads, penalties; float phT, clockT;
static bool paused;
static const char *modeName[] = { "QUALIFICATION", "SHOOT HOUSE", "JUDGEMENT", "SPEED 30", "RELOAD DRILL", "PRACTICE RANGE", "HIGHWAY PATROL" };
static const char *modeInfo[] = { "30 rounds, pass 240", "Clear it room by room", "Shoot / don't shoot", "30 sec of pop-ups", "Load it, fast", "Start here, no score", "Pursuit simulator" };
static const u8 order[] = { M_LANE, M_RELOAD, M_QUAL, M_SPEED, M_JUDGE, M_HOUSE };      // easiest first
static int best[3][M_COUNT];

static const struct { u8 dist[2], n, time, load; const char *t; } quals[6] = {
    { { 3, 10 }, 4, 6, 0, "4 ROUNDS / 6 SEC" },   { { 5, 10 }, 6, 8, 0, "6 ROUNDS / 8 SEC" },
    { { 7, 15 }, 6, 22, 3, "3, RELOAD, 3 / 22 SEC" }, { { 10, 20 }, 4, 10, 0, "4 ROUNDS / 10 SEC" },
    { { 15, 25 }, 4, 14, 0, "4 ROUNDS / 14 SEC" }, { { 25, 25 }, 6, 28, 0, "6 ROUNDS / 28 SEC" } };

#define MAXH 64
static struct { float x, y; } hole[MAXH]; static int nhole; static int lastPts = -1; static float lastPtsT;
float targetDist = 7, targetGoal = 7, targetTurn = 1; // turn: 0 facing, 1 edge-on
static bool targetFace; static int stageShots;

enum { P_PISTOL, P_KNIFE, P_ONEHAND, P_PHONE, P_HANDSUP, P_POLICE, P_HIDDEN, P_DINO, P_N };
// ---------------------------------------------------------------- shoot house: '#' wall, D door, c crate, t subject position, S start, X exit
#define HW 15
#define HH 17
#define CELL 1.4f
static const char house[HH][HW + 1] = { "###############", "#####..S..#####", "#####.....#####", "#######D#######", "#t....#.#....t#", "#.cc..D.D..c..#", "#....t#.#t....#", "#######.#######",
    "#t..c.#.#.....#", "#.....D...t.c.#", "#...t.#.#....t#", "###D###D#######", "#....#....c..t#", "#.t..D........#", "#..c.#..t..c..#", "#t...#.......X#", "###############" };
static float door[HH][HW]; static bool doorGo[HH][HW], seen[HH][HW];
float eyeX, eyeZ; static float bob, stepT, moveK; int taken; static float hurtT;
static inline int cellC(float x) { return (int)floorf(x / CELL + 7.5f); }
static inline int cellR(float z) { return (int)floorf(z / CELL); }
static inline float cx_(int c) { return (c - 7) * CELL; }
static inline float cz_(int r) { return (r + .5f) * CELL; }
static bool opaque(int r, int c) { return r < 0 || c < 0 || r >= HH || c >= HW || house[r][c] == '#' || (house[r][c] == 'D' && door[r][c] < .6f); }
static float wallDist(float x, float z, float yaw, float slope, float max, bool mark) { // march a ray through the plan
    float s = sinf(yaw) * .1f, c = cosf(yaw) * .1f, y = 1.62f;
    for (float d = 0; d < max; d += .1f, x += s, z += c, y += slope * .1f) { int R = cellR(z), C = cellC(x); if (mark && R >= 0 && C >= 0 && R < HH && C < HW) seen[R][C] = true;
        if (opaque(R, C)) return d; if (!mark && house[R][C] == 'c' && y < 1.f && fabsf(x - cx_(C)) < .55f && fabsf(z - cz_(R)) < .55f) return d; }
    return max; }
static bool blocked(float x, float z, bool push) { bool b = false;
    for (int i = 0; i < 4; i++) { int C = cellC(x + (i & 1 ? .3f : -.3f)), R = cellR(z + (i & 2 ? .3f : -.3f)); if (R < 0 || C < 0 || R >= HH || C >= HW) return true; char h = house[R][C];
        if (h == '#' || h == 'c') b = true; if (h == 'D' && door[R][C] < .7f) { b = true; if (push && !doorGo[R][C]) { doorGo[R][C] = true; SND(rackb, 60, 64); SND(turn, 90, 64); } } }
    return b; }

typedef struct { bool on, threat, done, shot; int kind, torso; float x, z, turn, t, life; bool leaving, los; } Fig;
#define NF 10
Fig fig[NF]; static bool challenged; static float challengeT;
static int judged, good, wrong, missed; static float reactSum; static int reactN;
static float spawnT;
static float relStart = -1, relSum, relBest, relLast; static int relN;
static const struct { float x, z; } barr[5] = { { -2.7f, 11 }, { -1.35f, 16 }, { .15f, 13 }, { 1.25f, 10.5f }, { 2.75f, 15 } };
#define BW .55f

static char msg[48]; static float msgT; static int msgCol;
static void say(const char *s, float t, int c) { snprintf(msg, sizeof msg, "%s", s); msgT = t; msgCol = c; }

// ---------------------------------------------------------------- aiming
float aimX, aimY; static float recP, recV, recYaw, recYV, raise_, fov = 46, flash, swayT, holdT, misX, misY, camX, camY, muzX, muzY;
bool pen; static float upT, trigQ; static bool penWas; static touchPosition tp; static int lastPx, lastPy; static float tgtX, tgtY, slideAnim, smokeT = 9, caseT = 9;

static int nearCar(void);
static bool walkCam(void);
static bool onTab; // the touch began on a button: ignore it until the stylus lifts
static float focusFov(void) { // narrowing the view stands in for visual focus on the front sight
    if (mode == M_HOUSE || moveK > .3f || eyeZ < -.5f || (walkCam() && cosf(aimX) < .8f)) return 42;
    float d = (mode == M_QUAL || mode == M_LANE || mode == M_RELOAD) ? targetDist - eyeZ : 9;
    float f = clampf(27 - (d - 7) * .72f, 14, 34); return !D->pistol ? f * .86f : f;
}
static bool isPaper(void) { return mode == M_QUAL || mode == M_LANE || mode == M_RELOAD; }
static bool walkCam(void) { return mode == M_HOUSE || mode == M_LANE; }
static void penalty(const char *w, int p) { penalties++; score -= p; if (score < 0 && mode != M_JUDGE) score = 0; say(w, 1.8f, 1); SND(bad, 90, 64); }

static int scorePaper(float x, float y) { // metres from target centre, same geometry as the artwork
    float hx = x / .082f, hy = (y - .285f) / .115f; float ex = x / .195f, ey = (y + .06f) / .27f, r = sqrtf(ex * ex + ey * ey);
    if (r < .48f) return r < .24f ? 11 : 10;   // 11 = X ring, worth 10
    if (r < .74f) return 9; if (r < 1.f) return 8;
    if (hx * hx + hy * hy < 1) return 9;
    if (fabsf(x) < .235f && y < .155f && y > -.40f) return 7;
    return 0;
}
static int figZone(float x, float y) { // 2 head, 1 upper torso, 3 elsewhere
    float a = x / .11f, b = (y - 1.68f) / .14f, c = x / .23f, e = (y - 1.22f) / .32f;
    return a * a + b * b < 1 ? 2 : c * c + e * e < 1 ? 1 : fabsf(x) < .20f && y > .05f && y < .95f ? 3 : 0; }
static const char *quip(void) {
    static const char *q[3][3] = { { "THE MAN WITH THE GOLDEN GLOCK", "ONE ROUND. NO PRESSURE.", "SHAKEN. ALSO STIRRED." }, { "THAT'S BANANAS", "APPEEL DISMISSED", "HE SPLIT" }, { "PEW PEW", "TAKE ME TO YOUR LEADER", "THESE WERE THE DROIDS" } };
    return q[W.type - GOLD][(int)(rnd() * 3)]; }
static void figHit(Fig *f, int zone) {
    hits++; SND(hit, 80, 64); f->shot = true;
    if (!f->threat) { f->done = f->leaving = true; wrong++; judged++; penalty(f->kind == P_POLICE ? "OFFICER HIT - CRITICAL FAIL" : "NO-THREAT HIT - CRITICAL FAIL", 300); return; }
    f->torso += zone == 2 || (zone && W.type == GOLD) ? 2 : zone == 1 ? 1 : 0;
    if (zone == 2) heads++;
    if (f->torso >= 2) {
        f->done = f->leaving = true;
        if (mode == M_SPEED) score++;
        else { good++; judged++; reactSum += f->t; reactN++; score += 100 + (int)clampf((2.6f - f->t) * 25, 0, 50); say(joke() ? quip() : "THREAT STOPPED", 1.4f, 2); }
    }
}
static void resolveShot(void) {
    float yaw = muzX + gauss() * D->disp, pit = muzY + gauss() * D->disp;
    float tx = tanf(yaw), ty = tanf(pit) / cosf(yaw);
    if (mode == M_HOUSE) {
        float slope = tanf(pit), wall = wallDist(eyeX, eyeZ, yaw, slope, 30, false), s = sinf(yaw), c = cosf(yaw), bz = wall; int bi = -1, zone = 0;
        for (int i = 0; i < NF; i++) if (fig[i].on && !fig[i].done) { float dx = fig[i].x - eyeX, dz = fig[i].z - eyeZ, fw = dx * s + dz * c, x = -(dx * c - dz * s); if (fw < .3f || fw > bz) continue; int zn = figZone(x, 1.62f + slope * fw); if (zn) { bi = i; bz = fw; zone = zn; } }
        if (bi >= 0) figHit(&fig[bi], zone);
        return;
    }
    if (isPaper()) {
        if (cosf(yaw) < .5f || eyeZ < -.4f) { penalty("MUZZLE OUTSIDE SAFE ARC  -20", 20); return; }
        float td = targetDist - eyeZ, x = eyeX + tx * td, y = 1.62f + ty * td - 1.38f; int p = 0;
        if (td > .2f && targetTurn < .5f && fabsf(x) < .30f && fabsf(y) < .45f) {
            p = scorePaper(x, y);
            if (nhole == MAXH) { memmove(hole, hole + 1, sizeof hole[0] * (MAXH - 1)); nhole--; }
            hole[nhole].x = x; hole[nhole++].y = y;
        }
        lastPts = p > 10 ? 10 : p; lastPtsT = 1.6f; stageShots++;
        if (mode == M_QUAL) { if (stageShots <= quals[stage].n) score += lastPts; else penalty("EXTRA ROUND  -10", 10); }
        else if (mode == M_LANE) score += lastPts;
        if (p) hits++;
        return;
    }
    int bi = -1; float bz = 99;
    for (int i = 0; i < 5; i++) { float bd = barr[i].z - eyeZ, x = eyeX + tx * bd, y = 1.62f + ty * bd; if (fabsf(x - barr[i].x) < BW && y > 0 && y < 2.1f && barr[i].z < bz) { bz = barr[i].z; } }
    int zone = 0;
    for (int i = 0; i < NF; i++) if (fig[i].on && !fig[i].done && fig[i].turn < .5f && fig[i].z < bz) {
        float fd = fig[i].z - eyeZ; int zn = figZone(eyeX + tx * fd - fig[i].x, 1.62f + ty * fd); if (zn) { bi = i; bz = fig[i].z; zone = zn; }
    }
    if (bi >= 0) figHit(&fig[bi], zone);
}
static void trigger(void) {
    if (weaponView) return; if (upT <= 0 || raise_ < .6f) { if (pen) trigQ = .25f; return; }   // finger off the trigger unless on sights; a press while the gun comes up counts as soon as it is there
    if (W.locked || W.slide > 1 || !W.cocked) { SND(tick, 60, 64); return; } // dead trigger
    if (!W.chamber || W.dud) { SND(dry, 110, 64); W.cocked = false; say(W.dud ? "CLICK - TAP, RACK, REASSESS" : "CLICK - CHAMBER EMPTY", 2.5f, 0);
        if (mode == M_RELOAD && relStart < 0) relStart = clockT; return; }
    bool live = phase == PH_LIVE;
    if (!D->pistol) SND(acar, 127, 64); else if (W.type == NANA) SND(nana, 127, 64); else if (W.type == ZAP) SND(zap, 110, 64); else SND(g17, 127, 64);
    shots++; W.chamber = false; caseT = smokeT = 0; flash = 1; slideAnim = 1;
    if (!live && mode != M_LANE) penalty("ROUND FIRED OUTSIDE COMMAND  -20", 20); else resolveShot();
    if (mode == M_RELOAD && relStart >= 0 && live) { relLast = clockT - relStart; relSum += relLast; if (!relN || relLast < relBest) relBest = relLast; relN++; relStart = -1; char b[40]; snprintf(b, sizeof b, "BACK IN THE FIGHT  %.2f s", relLast); say(b, 1.6f, 2); }
    recV += D->kick * (.9f + rnd() * .2f); recYV += D->kick * (rnd() - .42f) * .4f; tgtY += D->climb * (.6f + rnd() * .8f); tgtX += D->climb * (rnd() - .4f) * .6f;
    chamberFromMag();
    if (!W.chamber) { if (W.magIn) { W.locked = true; W.slide = 0; say(!D->pistol ? "BOLT LOCKED - RELOAD" : W.type == NANA ? "OUT OF FRUIT - RELOAD" : "SLIDE LOCKED - RELOAD", 2.5f, 0); if (mode == M_RELOAD) relStart = clockT; } }
}
static void doChallenge(void);
static bool arcade = true; static int menuPage, menuCur, helpPage; // arcade or simulator handling; front page / range page / help, and the D-pad cursor
static int carSel; // which patrol car
static const float YC[3] = { 3.2f, 7.4f, -4.6f };
#define YCZ -13.f
static int nearCar(void) { if (mode == M_LANE) for (int i = 0; i < 3; i++) if (fabsf(eyeX - YC[i]) < 2.35f && fabsf(eyeZ - YCZ) < 3.9f) return i + 1; return 0; }
static bool yardWall(float x, float z) { // the building, its back door, the yard fence and the parked patrol car
    if (z > -3.6f) return fabsf(x) > 3.5f || z > 27; if (z > -4.6f) return fabsf(x) > .62f; if (fabsf(x) > 11 || z < -27) return true; for (int i = 0; i < 3; i++) if (fabsf(x - YC[i]) < 1.35f && fabsf(z - YCZ) < 2.85f) return true; return false; }
static void updateMove(void) { // D-pad (right-handed) or ABXY (left-handed) walks, as on classic DS shooters
    u32 k = keysHeld(); float mx = ((k & (KEY_RIGHT | KEY_A)) != 0) - ((k & (KEY_LEFT | KEY_Y)) != 0), mz = ((k & (KEY_UP | KEY_X)) != 0) - ((k & (KEY_DOWN | KEY_B)) != 0);
    if (mode == M_QUAL || mode == M_RELOAD || paused) mx = mz = 0;
    bool mv = mx || mz; moveK += ((mv ? 1.f : 0.f) - moveK) * .15f; if (!mv) return;
    float sp = (pen ? 1.5f : 2.5f) * DT; if (mx && mz) sp *= .707f; float yw = walkCam() ? aimX : 0, s = sinf(yw), c = cosf(yw), dx = (mx * c + mz * s) * sp, dz = (mz * c - mx * s) * sp;
    if (mode == M_HOUSE) { if (!blocked(eyeX + dx, eyeZ, true)) eyeX += dx; if (!blocked(eyeX, eyeZ + dz, true)) eyeZ += dz; }
    else if (mode == M_LANE) { if (!yardWall(eyeX + dx, eyeZ)) eyeX += dx; if (!yardWall(eyeX, eyeZ + dz)) eyeZ += dz; }
    else { eyeX = clampf(eyeX + dx, -2, 2); eyeZ = clampf(eyeZ + dz, 0, 1.6f); }
    bob += sp * 4.6f; stepT += sp; if (stepT > .72f) { stepT = 0; SND(step, 60, 54 + (rs & 20)); }
}
static void updateAim(void) {
    pen = !weaponView && (keysHeld() & KEY_TOUCH);
    if (pen) touchRead(&tp);
    if (!pen) onTab = false;
    if (pen && !penWas && !onTab && tp.py > 175) { // tabs along the bottom edge
        if (tp.px > 98 && tp.px < 158) weaponView = onTab = true;
        else if (mode == M_LANE && (tp.px < 92 || tp.px > 164)) { onTab = true; int k = tp.px > 164; targetGoal = clampf(targetGoal + (k ? (targetGoal < 10 ? 2 : 5) : (targetGoal <= 11 ? -2 : -5)), 3, 25); SND(tick, 90, 64); }
        else if ((mode == M_JUDGE || mode == M_HOUSE) && tp.px < 92) { onTab = true; doChallenge(); }
    }
    if (onTab) pen = false;
    // 1:1 for fine work, further for quick flicks; a jump no hand can make is a bad sample, not a movement
    float s = .0021f * fov / 27, dx = 0, dy = 0; if (pen && penWas) { dx = tp.px - lastPx; dy = tp.py - lastPy; float d = sqrtf(dx * dx + dy * dy); s *= d > 90 ? 0 : 1 + clampf((d - 3) * .16f, 0, walkCam() ? 2.2f : 1.4f); tgtX += dx * s; tgtY -= dy * s; }
    if (pen) { lastPx = tp.px; lastPy = tp.py; }
    if (!walkCam()) tgtX = clampf(tgtX, -.42f, .42f); tgtY = clampf(tgtY, walkCam() ? -.6f : -.22f, walkCam() ? .4f : .16f);
    float ox = aimX, oy = aimY; float k = clampf(.55f + (fabsf(tgtX - aimX) + fabsf(tgtY - aimY)) * 25, 0, .9f); aimX += (tgtX - aimX) * k; aimY += (tgtY - aimY) * k;   // only smooths the last pixel or two of jitter
    float vx = aimX - ox, vy = aimY - oy, sp = fabsf(vx) + fabsf(vy);
    misX += (-vx * 90 - misX) * .3f; misY += (vy * 90 - misY) * .3f;   // sights lag behind fast movement
    upT = weaponView ? 0 : pen ? .5f : fmaxf(0, upT - DT); raise_ = clampf(raise_ + (upT > 0 ? 10 : -4.f) * DT, 0, 1);   // stays up between strokes
    float want = upT > 0 ? focusFov() : 46; fov += (want - fov) * .2f;
    recV -= (2 * D->damp * recV + D->damp * D->damp * recP) * DT; recP += recV * DT;
    recYV -= (2 * D->damp * recYV + D->damp * D->damp * recYaw) * DT; recYaw += recYV * DT;
    holdT = pen && sp < .0008f ? holdT + DT : 0; swayT += DT;
    float a = D->sway * (holdT > 7 ? 1.5f : holdT > .8f ? .65f : 1.1f) * (1 + moveK * 2.5f);     // settles, then fatigues
    float sx = a * (sinf(swayT * 1.7f) * .6f + sinf(swayT * 4.3f + 1) * .3f + sinf(swayT * 9.1f) * .12f), sy = a * (sinf(swayT * 1.3f + 2) * .7f + sinf(swayT * 3.7f) * .3f + sinf(swayT * 8.3f) * .12f);
    muzX = aimX + sx + recYaw; muzY = aimY + sy + recP;
    float ppr = 96 / tanf(fov * PI / 360);
    if (walkCam()) camX += (aimX - camX) * .7f; else camX = aimX * .8f + recYaw * .35f;
    camY = aimY * .8f + recP * .35f;
    if (D->pistol) { muzX += -misX * 1.2f / ppr; muzY += misY * 1.2f / ppr; } // misaligned irons throw the shot; a red dot does not care
    flash = clampf(flash - .34f, 0, 1); slideAnim = clampf(slideAnim - .22f, 0, 1); smokeT += DT; caseT += DT;
    if (penWas && !pen && !weaponView && (W.locked || !W.cocked || !W.chamber)) weaponView = true; // empty: bring the gun into the workspace
    penWas = pen; if (trigQ > 0) { trigQ -= DT; if (raise_ >= .6f && upT > 0) { trigQ = 0; trigger(); } }
}

// ---------------------------------------------------------------- touch-screen weapon handling
enum { DR_NONE, DR_SLIDE, DR_MAGIN, DR_NEW };
static int drag, dragI; static float dsx, dsy, mx, my, fallX, fallY, fallV, fallR; static bool falling, tapped; static float readyT, ejX, ejY = 999, ejVx, ejVy;
static bool tapMag;
static bool in(int x, int y, int x0, int y0, int x1, int y1) { return x >= x0 && x < x1 && y >= y0 && y < y1; }
static void closeAction(void) {
    if (W.magIn && W.rounds == 0 && W.racked) { W.locked = true; W.slide = 0; SND(rackb, 90, 64); }
    else { bool was = W.locked || W.racked; W.locked = false; W.slide = 0; if (was) { if (!W.chamber) chamberFromMag(); W.cocked = true; SND(rackf, 120, 64); } }
    W.racked = false;
}
static void dropMag(float x, float y) { falling = true; fallX = x; fallY = y; fallV = 40; fallR = W.rounds; W.magIn = false; W.rounds = 0; SND(magout, 110, 64); }
static void updateWeapon(void) {
    u32 dn = keysDown(), up = keysUp(); if (keysHeld() & KEY_TOUCH) touchRead(&tp);
    int x = tp.px, y = tp.py; bool g = D->pistol; int half = Hd->travel;
    if (dn & KEY_TOUCH) {
        dsx = x; dsy = y; tapped = true; drag = DR_NONE;
        bool sl = g ? in(x, y, 60 + (W.locked ? 27 : 0), 2, 250, 32) : in(x, y, 172, 28, 250, 60);
        if (in(x, y, 98, 175, 158, 192)) { weaponView = false; onTab = true; return; }
        if (W.locked && (g ? in(x, y, 128, 30, 164, 44) : in(x, y, 104, 44, 128, 72))) { closeAction(); return; }
        if (sl) { drag = DR_SLIDE; }
        else if (W.magIn && (g ? in(x, y, 138, 42, 160, 66) : in(x, y, 94, 64, 118, 84))) dropMag(Hd->magx, Hd->magy);
        else if (W.magIn && (g ? in(x, y, 144, 66, 216, 140) : in(x, y, 60, 84, 126, 170))) { drag = DR_MAGIN; }
        else for (int i = 0; i < 2; i++) if (W.spare[i] >= 0 && in(x, y, Hd->px[i] - 2, Hd->py[i] - 4, Hd->px[i] + 48, 192)) { drag = DR_NEW; dragI = i; mx = Hd->px[i]; my = Hd->py[i]; dsx = x - mx; dsy = y - my; }
    } else if (keysHeld() & KEY_TOUCH) {
        if (abs(x - (int)dsx) + abs(y - (int)dsy) > 6) tapped = false;
        if (drag == DR_SLIDE) {
            float t = clampf(x - dsx, 0, half); if (g && W.locked) t = clampf(27 + x - dsx, 27, half); W.slide = t;
            if (t >= half - 3 && !W.racked) { W.racked = true; SND(rackb, 110, 64);
                if (W.chamber) { W.chamber = false; W.dud = false; ejX = g ? 140 : 140; ejY = 20; ejVx = 60 + rnd() * 40; ejVy = -90; SND(case, 80, 90); } W.dud = false; tapMag = false; }
        } else if (drag == DR_MAGIN && y - dsy > 12 && !tapped) dropMag(Hd->magx + Hd->ax * 12, Hd->magy + 12), drag = DR_NONE;
        else if (drag == DR_NEW) {
            mx = x - dsx; my = y - dsy; float ox = mx - Hd->magx, oy = my - Hd->magy, t = ox * Hd->ax + oy * Hd->ay, s = ox * Hd->ay - oy * Hd->ax;
            if (!W.magIn && fabsf(s) < 17 && t < 90 && t > -40) { if (t < 0) t = 0; mx = Hd->magx + t * Hd->ax; my = Hd->magy + t * Hd->ay;
                if (t < 4) { W.magIn = true; W.rounds = W.spare[dragI]; W.spare[dragI] = -1; drag = DR_NONE; SND(magin, 127, 64); if (mode == M_RELOAD || mode == M_LANE) W.spare[dragI] = mode == M_RELOAD ? 2 + (rs & 1) : D->cap; } }
        }
    }
    if (up & KEY_TOUCH) {
        if (drag == DR_SLIDE) { if (W.racked || (W.locked && g && x - dsx > 1)) closeAction(); else W.slide = 0; }
        if (drag == DR_MAGIN && tapped) { SND(magin, 80, 64); tapMag = true; }
        drag = DR_NONE;
    }
    if (falling) { fallV += 900 * DT; fallY += fallV * DT; fallX += Hd->ax * fallV * DT; if (fallY > 200) { falling = false; SND(drop, 100, 64); } }
    if (ejY < 300) { ejVy += 700 * DT; ejX += ejVx * DT; ejY += ejVy * DT; }
    readyT = wepReady() && W.cocked && !W.dud && drag == DR_NONE && !(keysHeld() & KEY_TOUCH) ? readyT + DT : 0;
    if (readyT > .35f) { weaponView = false; readyT = 0; }
}
static const char *hint(void) {
    bool g = D->pistol;
    if (W.dud || (!W.cocked && W.chamber)) return tapMag ? "RACK IT: pull back, let go" : "Stoppage: TAP the mag base";
    if (falling) return "Magazine clear";
    if (!W.magIn) return drag == DR_NEW ? "Push it up into the well" : "Drag in a fresh magazine";
    if (W.rounds == 0 && !W.chamber) return "Pull the empty mag down";
    if (W.locked) return g ? "Rack slide back, release" : "Hit bolt catch, or rack";
    if (!W.chamber) return W.racked ? "Let go" : g ? "Rack: drag slide right" : "Rack: pull handle right";
    return "Ready";
}

// ---------------------------------------------------------------- game flow
static void setupHouse(void) {
    memset(door, 0, sizeof door); memset(doorGo, 0, sizeof doorGo); memset(seen, 0, sizeof seen); u8 sr[16], sc[16]; int n = 0;
    for (int i = 0; i < HH; i++) for (int j = 0; j < HW; j++) { if (house[i][j] == 't') sr[n] = i, sc[n++] = j; if (house[i][j] == 'S') eyeX = cx_(j), eyeZ = cz_(i); }
    static const u8 kinds[8] = { P_PISTOL, P_KNIFE, P_ONEHAND, P_PISTOL, P_HIDDEN, P_HIDDEN, P_PHONE, P_POLICE };
    for (int i = 0; i < 8; i++) { int j = i + (int)(rnd() * (n - i)); u8 a = sr[i], b = sc[i]; sr[i] = sr[j]; sc[i] = sc[j]; sr[j] = a; sc[j] = b;
        Fig *f = &fig[i]; f->on = true; f->kind = kinds[i]; f->threat = f->kind <= P_ONEHAND; if (joke() && f->kind == P_KNIFE) f->kind = P_DINO; f->x = cx_(sc[i]); f->z = cz_(sr[i]); f->life = f->kind == P_HIDDEN ? 2.4f : 2.6f + rnd() * .8f; }
}
static void clearFigs(void) { memset(fig, 0, sizeof fig); challenged = false; }
static void setPhase(int p) { phase = p; phT = 0; }
static void topUp(int load) { // between-stage administration by the range officer
    if (!W.magIn && !W.chamber) return;
    W.magIn = W.cocked = W.chamber = true; W.dud = W.locked = false; W.slide = 0; W.rounds = load ? load - 1 : D->cap - 1; W.spare[0] = W.spare[1] = D->cap; weaponView = false;
}
static void startMode(int m) {
    if (wepSel >= NWEP) wepSel = 0; mode = m; state = PLAY; stage = score = shots = hits = heads = penalties = nhole = stageShots = 0; clockT = 0; paused = false; lastPts = -1; msgT = 0;
    judged = good = wrong = missed = reactN = relN = 0; reactSum = relSum = relBest = relLast = 0; relStart = -1; forceDud = false; clearFigs(); falling = false; ejY = 999; drag = 0; tapMag = false;
    freshWeapon(false); if (m == M_RELOAD) W.spare[0] = 3, W.spare[1] = 2;
    aimX = aimY = tgtX = 0; tgtY = -.03f; weaponView = true; penWas = pen = false; upT = trigQ = 0; targetTurn = 1; targetFace = false; eyeX = eyeZ = camX = camY = moveK = 0; taken = 0; hurtT = 0; if (m == M_HOUSE) setupHouse(); targetDist = targetGoal = m == M_QUAL ? quals[0].dist[wepSel] : 7; setPhase(PH_LOAD);
    if (m == M_LANE) targetDist = targetGoal = 15; // the footage's default lane distance
}
static void finish(void) { state = RESULT; phT = 0; weaponView = false; targetFace = false; int v = mode == M_RELOAD ? (relN ? (int)(relSum / relN * 100) : 0) : score; if (joke()) return; int *b = &best[wepSel][mode];
    if (mode == M_RELOAD ? (v && (!*b || v < *b)) : v > *b) *b = v; targetFace = false; }
static bool inView(float x, float z) { // can the shooter see the middle of someone standing here, or is a barricade in the way?
    for (int i = 0; i < 5; i++) if (barr[i].z < z && fabsf(eyeX + (x - eyeX) * (barr[i].z - eyeZ) / (z - eyeZ) - barr[i].x) < BW + .03f) return false; return true; }
static void spawn(int kind, int b, float life) {
    for (int i = 0; i < NF; i++) if (!fig[i].on) { Fig *f = &fig[i]; memset(f, 0, sizeof *f); f->on = true; f->kind = kind; f->threat = kind <= P_ONEHAND; f->life = life; f->turn = 1;
        float side = barr[b].x > 1.5f ? -1 : barr[b].x < -1.5f ? 1 : rnd() < .5f ? -1 : 1; f->z = barr[b].z + .5f;
        float o = BW + .24f - (rnd() < .4f ? .18f : 0); const float off[6] = { side * o, side * (BW + .24f), -side * o, -side * (BW + .24f), side * 1.2f, -side * 1.2f };
        for (int j = 0; j < 6; j++) { f->x = barr[b].x + off[j]; if (fabsf(f->x) < 3.3f && inView(f->x, f->z)) break; }
        for (float t = 0; t < 3.2f && !inView(f->x, f->z); t += .2f) { f->x = side * t; if (!inView(f->x, f->z)) f->x = -side * t; } SND(turn, 90, 64); return; }   // no gap at this barricade: any gap at that distance
}
static bool freeB(int b) { for (int i = 0; i < NF; i++) if (fig[i].on && fabsf(fig[i].z - barr[b].z - .5f) < .1f) return false; return true; }
static int pickB(void) { for (int k = 0; k < 20; k++) { int b = (int)(rnd() * 5); if (freeB(b)) return b; } return -1; }
static void doChallenge(void) { if ((mode != M_JUDGE && mode != M_HOUSE) || phase != PH_LIVE) return; challenged = true; challengeT = 1.3f; for (int i = 0; i < NF; i++) if (fig[i].on && fig[i].kind == P_HIDDEN && (mode == M_JUDGE || fig[i].t > 0) && fig[i].life > fig[i].t + .9f) fig[i].life = fig[i].t + .5f + rnd() * .5f; }
static void updateFigs(void) {
    int active = 0;
    for (int i = 0; i < NF; i++) { Fig *f = &fig[i]; if (!f->on) continue; active++;
        f->turn = clampf(f->turn + (f->leaving ? 5.f : -5.f) * DT, 0, 1); if (f->leaving) { if (f->turn >= 1) f->on = false; continue; }
        f->t += DT;
        if (f->t > f->life) {
            if (f->kind == P_HIDDEN) { f->threat = rnd() < .5f; f->kind = f->threat ? P_PISTOL : P_HANDSUP; f->t = 0; f->life = f->threat ? 2.2f : 1.8f; SND(tick, 70, 64); continue; }
            f->leaving = f->done = true;
            if (mode == M_JUDGE) { judged++; if (f->threat) { missed++; penalty("THREAT NOT STOPPED - YOU WERE ENGAGED", 100); } else { good++; score += 100 + (challenged ? 25 : 0); say("CORRECT - HELD FIRE", 1.2f, 2); } }
        }
    }
    spawnT -= DT;
    if (mode == M_SPEED) { if (active < 3 && spawnT <= 0 && clockT < 29.5f) { int b = pickB(); if (b >= 0) spawn((int)(rnd() * 3), b, 3.2f); spawnT = .35f + rnd() * .7f; } }
    else if (!active && spawnT <= 0) {
        if (stage >= 12) { finish(); return; }
        if (stage) { static bool gap; if (!gap) { gap = true; spawnT = 1.f + rnd() * 1.6f; return; } gap = false; }
        static const u8 bag[12] = { P_PISTOL, P_PHONE, P_HIDDEN, P_KNIFE, P_POLICE, P_ONEHAND, P_HIDDEN, P_HANDSUP, P_PISTOL, P_PHONE, P_HIDDEN, P_ONEHAND };
        static u8 ord[12]; if (!stage) { memcpy(ord, bag, 12); for (int i = 11; i; i--) { int j = (int)(rnd() * (i + 1)); u8 t = ord[i]; ord[i] = ord[j]; ord[j] = t; } }
        challenged = false; int k = ord[stage++]; int b = pickB(); spawn(k, b < 0 ? 0 : b, k <= P_ONEHAND ? 2.8f : k == P_HIDDEN ? 2.f : 2.2f);
        if (k <= P_ONEHAND && rnd() < .35f) { b = pickB(); if (b >= 0) spawn(rnd() < .5f ? P_PHONE : P_HANDSUP, b, 2.6f); }
    }
}
static void officerHit(const char *w) { taken++; hurtT = .5f; penalty(w, 50); if (taken >= 3) finish(); }
static void updateHouse(void) {
    static int fr; fr++; int threats = 0;
    for (int i = 0; i < HH; i++) for (int j = 0; j < HW; j++) if (doorGo[i][j] && door[i][j] < 1) door[i][j] = clampf(door[i][j] + 3 * DT, 0, 1);
    wallDist(eyeX, eyeZ, camX + (rnd() - .5f) * 1.1f, 0, 24, true); seen[cellR(eyeZ)][cellC(eyeX)] = true;
    for (int i = 0; i < NF; i++) { Fig *f = &fig[i]; if (!f->on) continue;
        if (f->leaving) { f->turn = clampf(f->turn + 4 * DT, 0, 1); if (f->turn >= 1) f->on = false; continue; }
        if (f->threat || f->kind == P_HIDDEN) threats++;
        float dx = f->x - eyeX, dz = f->z - eyeZ, d = sqrtf(dx * dx + dz * dz), a = atan2f(dx, dz);
        if ((fr + i) % 6 == 0) { float o = a - camX; o -= 2 * PI * floorf(o / (2 * PI) + .5f); float e = .16f / (d + .3f); f->los = (fabsf(o) < .75f || d < 2) && wallDist(eyeX, eyeZ, a - e, 0, d, false) >= d - .15f && wallDist(eyeX, eyeZ, a + e, 0, d, false) >= d - .15f; }
        if (!f->los) continue;
        f->t += DT;
        if ((f->kind == P_KNIFE || f->kind == P_DINO) && f->t > .6f) { float s = 1.9f * DT / (d + .01f), nx = f->x - dx * s, nz = f->z - dz * s; if (d > .9f) { if (!blocked(nx, f->z, false)) f->x = nx; if (!blocked(f->x, nz, false)) f->z = nz; } if (d < 1.15f && f->t > 1.2f) { f->t = 0; officerHit(f->kind == P_DINO ? "CLEVER GIRL  -50" : "STABBED  -50"); if (state != PLAY) return; } }
        else if (f->t > f->life) {
            if (f->kind == P_HIDDEN) { f->threat = rnd() < .5f; f->kind = f->threat ? P_PISTOL : P_HANDSUP; f->t = .01f; f->life = 1.7f; SND(tick, 70, 64); }
            else if (f->threat) { f->t = f->life - 1.3f; SND(g17, 100, 64); officerHit("YOU WERE SHOT  -50"); if (state != PLAY) return; }
        }
    }
    if (house[cellR(eyeZ)][cellC(eyeX)] == 'X') { if (threats) { if (msgT <= 0) say("SUBJECTS REMAIN - KEEP CLEARING", 1.5f, 0); }
        else { for (int i = 0; i < NF; i++) if (fig[i].on && !fig[i].done) { good++; judged++; score += 50; } score += (int)clampf((150 - clockT) * 2, 0, 200); SND(beep, 110, 64); finish(); } }
    stage = threats;
}
extern bool siren; static void loopsOn(void); static void loopsOff(void); static void startDrive(void); static void updateDrive(void);
static void updatePlay(void) {
    u32 dn = keysDown();
    if (dn & KEY_START) { paused = !paused; if (mode == M_DRIVE) { if (paused) loopsOff(), siren = false; else loopsOn(); } return; }
    if (paused) { if (dn & KEY_TOUCH) { touchRead(&tp); if (in(tp.px, tp.py, 48, 70, 208, 100)) { paused = false; penWas = false; if (mode == M_DRIVE) loopsOn(); } else if (in(tp.px, tp.py, 48, 110, 208, 140)) { state = MENU; paused = false; } } return; }
    if (msgT > 0 && mode == M_DRIVE) msgT -= DT; if (mode == M_DRIVE) { updateDrive(); return; }
    if (dn & KEY_SELECT) doChallenge();
    updateMove(); if (hurtT > 0) hurtT -= DT;
    if (weaponView) { updateWeapon(); pen = false; bool p = penWas; updateAim(); if (!weaponView && p) penWas = false; } else updateAim();
    if (dn & (KEY_L | KEY_R)) trigger();
    phT += DT; if (msgT > 0) msgT -= DT; if (lastPtsT > 0) lastPtsT -= DT; if (challengeT > 0) challengeT -= DT;
    targetDist += clampf(targetGoal - targetDist, -9 * DT, 9 * DT); targetTurn = clampf(targetTurn + (targetFace ? -5.f : 5.f) * DT, 0, 1);
    if (phase == PH_LIVE) clockT += DT;
    bool ready = wepReady() && !weaponView;
    switch (mode) {
    case M_LANE: targetFace = true; phase = wepReady() || shots ? PH_LIVE : PH_LOAD;
        if (nearCar() && !weaponView && dn & KEY_TOUCH) { touchRead(&tp); if (in(tp.px, tp.py, 60, 136, 196, 160)) { SND(drop, 110, 64); carSel = nearCar() - 1; startDrive(); break; } }
        if (dn & KEY_SELECT) { nhole = score = shots = hits = 0; lastPts = -1; } break;
    case M_QUAL:
        if (phase == PH_LOAD && ready && fabsf(targetGoal - targetDist) < .05f && phT > .8f) { setPhase(PH_STANDBY); spawnT = 1.6f + rnd() * 1.6f; }
        else if (phase == PH_STANDBY && phT > spawnT) { targetFace = true; setPhase(PH_LIVE); clockT = 0; SND(beep, 110, 64); SND(turn, 80, 64); }
        else if (phase == PH_LIVE && (clockT > quals[stage].time || (stageShots >= quals[stage].n && relLast++ > 45))) { targetFace = false; SND(turn, 80, 64); setPhase(PH_AWAY); }
        else if (phase == PH_AWAY && phT > 1.5f) { relLast = 0; stageShots = 0; if (++stage >= 6) { finish(); break; } targetGoal = quals[stage].dist[wepSel]; topUp(quals[stage].load); setPhase(PH_LOAD); }
        break;
    case M_RELOAD:
        if (phase == PH_LOAD && ready && phT > .8f) { setPhase(PH_STANDBY); spawnT = 1.5f; }
        else if (phase == PH_STANDBY && phT > spawnT) { targetFace = true; setPhase(PH_LIVE); SND(beep, 110, 64); }
        else if (phase == PH_LIVE) { if (relN != stage) { stage = relN; if (stage == 2 || stage == 4) forceDud = true; } if (relN >= 6 && relStart < 0) finish(); }
        break;
    default:
        if (phase == PH_LOAD && ready && phT > .8f) { setPhase(PH_STANDBY); spawnT = 1.8f; }
        else if (phase == PH_STANDBY && phT > spawnT) { setPhase(PH_LIVE); clockT = 0; spawnT = .3f; SND(beep, 110, 64); }
        else if (phase == PH_LIVE) { if (mode == M_HOUSE) updateHouse(); else updateFigs(); if (mode == M_SPEED && clockT >= 30) { clockT = 30; SND(beep, 110, 64); finish(); } }
    }
}

// ---------------------------------------------------------------- 3D renderer
enum { T_FLOOR, T_WALL, T_CEIL, T_BACK, T_TARGET, T_CORR, T_BENCH, T_FONT, T_G17, T_G17B, T_CAR0, T_CIV0 = T_CAR0 + 3, T_TREE0 = T_CIV0 + 2, T_HOUSE0 = T_TREE0 + 3, T_ROAD = T_HOUSE0 + 4, T_GRASS, T_DRY, T_SKY, T_TURN0, T_TURN1, T_P0, T_N = T_P0 + P_N };
static int texId[T_N]; static int curTex;
int texErr = -1, palErr = -1; static void loadTex(int i, const void *d, const void *p, int n, int w, int h, int fl) {
    glBindTexture(0, texId[i]); if (!glTexImage2D(0, 0, GL_RGB256, w, h, 0, TEXGEN_TEXCOORD | fl, d)) texErr = i; if (!glColorTableEXT(0, 0, n, 0, 0, p)) palErr = i; }
static const u8 *fpNow;
static void fpTex(int slot, const u8 *t, const u8 *p) { loadTex(slot, t, p, 256, 256, 128, GL_TEXTURE_COLOR0_TRANSPARENT); }
static int scene; static void loadWeaponTex(void) { if (fpNow == D->fp || scene > 1 || scene < 0) return; fpNow = D->fp; swiWaitForVBlank(); fpTex(T_G17, D->fp, D->fpPal); if (D->fpBack) fpTex(T_G17B, D->fpBack, D->fpBackPal); }
enum { SC_RANGE, SC_LANE, SC_DRIVE, SC_PICK }; static int scene = -1; static bool turnOK, wetSky(void);
#define TEX(i, n, w, h, f) loadTex(i, n, n##_pal, sizeof(n##_pal) / 2, w, h, f)
static void setScene(int s) { // video memory only holds one place at a time
    if (s == scene) return; scene = s; swiWaitForVBlank(); glResetTextures(); glGenTextures(T_N, texId); curTex = -2; fpNow = 0; const int tr = GL_TEXTURE_COLOR0_TRANSPARENT, wr = GL_TEXTURE_WRAP_S | GL_TEXTURE_WRAP_T; static const u16 fpal[8] = { 0, 0x7FFF };
    loadTex(T_FONT, t_font, fpal, 8, 256, 64, tr); turnOK = false; if (s == SC_PICK) return;
    if (s == SC_DRIVE) { fpNow = w_dash; fpTex(T_G17, w_dash, w_dash_pal); TEX(T_CIV0, car_sonata_civ, 256, 256, 0); TEX(T_CIV0 + 1, car_x5_civ, 256, 256, 0); TEX(T_TREE0, w_tree0, 128, 128, tr); TEX(T_TREE0 + 1, w_tree1, 128, 128, tr); TEX(T_TREE0 + 2, w_tree2, 128, 128, tr);
        TEX(T_HOUSE0, w_house0, 256, 64, tr); TEX(T_HOUSE0 + 1, w_house1, 256, 64, tr); TEX(T_HOUSE0 + 2, w_house2, 256, 64, tr); TEX(T_HOUSE0 + 3, w_house3, 256, 64, tr); TEX(T_ROAD, w_road, 128, 128, wr); TEX(T_GRASS, w_grass, 64, 64, wr); TEX(T_DRY, w_dry, 64, 64, wr);
        if (wetSky()) TEX(T_SKY, w_skyw, 512, 64, GL_TEXTURE_WRAP_S); else TEX(T_SKY, w_sky, 512, 64, GL_TEXTURE_WRAP_S); return; }
    TEX(T_FLOOR, w_rfloor, 128, 128, wr); TEX(T_WALL, w_rwall, 128, 128, wr); TEX(T_CEIL, w_rceil, 128, 128, wr); TEX(T_BACK, w_rback, 128, 128, 0); TEX(T_TARGET, t_target, 128, 128, 0); TEX(T_CORR, w_corr, 64, 64, wr); TEX(T_BENCH, w_ply, 64, 64, wr); loadWeaponTex();
    if (s == SC_LANE) { TEX(T_CAR0, car_530d, 256, 256, 0); TEX(T_CAR0 + 1, car_x5, 256, 256, 0); TEX(T_CAR0 + 2, car_sonata, 256, 256, 0); TEX(T_SKY, w_skys, 256, 64, GL_TEXTURE_WRAP_S); TEX(T_GRASS, w_yard, 64, 64, wr); return; } // the car park is only reachable from the open lane
    TEX(T_P0 + 0, p_pistol, 64, 128, tr); TEX(T_P0 + 1, p_knife, 64, 128, tr); TEX(T_P0 + 2, p_onehand, 64, 128, tr); TEX(T_P0 + 3, p_phone, 64, 128, tr); TEX(T_P0 + 4, p_handsup, 64, 128, tr); TEX(T_P0 + 5, p_police, 64, 128, tr); TEX(T_P0 + 6, p_hidden, 64, 128, tr); TEX(T_P0 + 7, p_dino, 64, 128, tr); }
static void bind(int t) { if (t != curTex) { curTex = t; glBindTexture(0, t < 0 ? 0 : texId[t]); } }
#define WS 1024.f // 1 unit = 4 m
static inline void V(float x, float y, float z) { glVertex3v16((s16)(x * WS), (s16)(y * WS), (s16)(-z * WS)); }
static void shade(int c) { c = c < 0 ? 0 : c > 31 ? 31 : c; glColor(RGB15(c, c, c)); }
#define UV(u, v) glTexCoord2t16((u) * 16, (v) * 16)
static void bill(int t, float x, float y0, float y1, float hw, float z, float turn, int c, int tw, int th) { // upright panel rotated about its vertical axis
    bind(t); float a = turn * PI / 2, dx = hw * cosf(a), dz = hw * sinf(a); shade(c - (int)(turn * 14));
    glBegin(GL_QUADS); UV(0, th); V(x - dx, y0, z + dz); UV(tw, th); V(x + dx, y0, z - dz); UV(tw, 0); V(x + dx, y1, z - dz); UV(0, 0); V(x - dx, y1, z + dz); glEnd(); }
static void flat(float x0, float y0, float x1, float y1, float z, u16 col) { bind(-1); glColor(col); glBegin(GL_QUADS); V(x0, y0, z); V(x1, y0, z); V(x1, y1, z); V(x0, y1, z); glEnd(); }
#define HWD 3.9f
#define HGT 2.95f
#define LEN 28
static void drawRange(void) {
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE);
    for (int i = 0; i < 7; i++) { float z0 = i ? i * 4 : -.6f, z1 = i * 4 + 4; int a = 26 - i, b = a - 1; // light falls off, then picks up on the backstop
        bind(T_FLOOR); glBegin(GL_QUADS); for (int s = -1; s < 1; s++) { float x0 = s * HWD, x1 = x0 + HWD; shade(a); UV(0, 128); V(x0, 0, z0); UV(128, 128); V(x1, 0, z0); shade(b); UV(128, 0); V(x1, 0, z1); UV(0, 0); V(x0, 0, z1); } glEnd();
        bind(T_CEIL); glBegin(GL_QUADS); for (int s = -1; s < 1; s++) { float x0 = s * HWD, x1 = x0 + HWD; shade(a + 3); UV(0, 128); V(x0, HGT, z0); UV(128, 128); V(x1, HGT, z0); shade(b + 3); UV(128, 0); V(x1, HGT, z1); UV(0, 0); V(x0, HGT, z1); } glEnd();
        bind(T_WALL); glBegin(GL_QUADS); for (int s = -1; s < 2; s += 2) { float x = s * HWD; shade(a - 2 + s); UV(0, 128); V(x, 0, z0); UV(0, 0); V(x, HGT, z0); shade(b - 2 + s); UV(128, 0); V(x, HGT, z1); UV(128, 128); V(x, 0, z1); } glEnd();
        if (i) { bind(T_CEIL); shade(a - 6); glBegin(GL_QUADS); UV(0, 126); V(-HWD, HGT - .32f, z0); UV(255, 126); V(HWD, HGT - .32f, z0); UV(255, 98); V(HWD, HGT, z0); UV(0, 98); V(-HWD, HGT, z0); glEnd(); } }
    bind(T_BACK); shade(30); glBegin(GL_QUADS); for (int s = -1; s < 1; s++) { float x0 = s * HWD, x1 = x0 + HWD; UV(0, 128); V(x0, 0, LEN); UV(128, 128); V(x1, 0, LEN); UV(128, 0); V(x1, HGT, LEN); UV(0, 0); V(x0, HGT, LEN); } glEnd();
    // painted lane lines and yellow/black distance dashes. Split by depth so perspective stays stable.
    bind(-1); glBegin(GL_QUADS);
    for (int l = -1; l <= 1; l += 2) for (int i = 0; i < 7; i++) { int c = 25 - i; glColor(RGB15(c, c, c)); float x = l * 1.3f, z0 = i ? i * 4 : .5f, z1 = i * 4 + 4; V(x - .05f, .015f, z0); V(x + .05f, .015f, z0); V(x + .05f, .015f, z1); V(x - .05f, .015f, z1); }
    static const u8 dz[5] = { 3, 7, 10, 15, 25 };
    for (int k = 0; k < 5; k++) for (int i = 0; i < 13; i++) { float x = -HWD + i * .6f; glColor(i & 1 ? RGB15(5, 5, 5) : RGB15(24, 15, 3)); float w = .035f + dz[k] * .004f; V(x, .015f, dz[k] - w); V(x + .6f, .015f, dz[k] - w); V(x + .6f, .015f, dz[k] + w); V(x, .015f, dz[k] + w); }
    glColor(RGB15(9, 9, 10)); for (int l = -1; l <= 1; l += 2) { float x = l * 1.3f; V(x - .05f, HGT - .4f, .5f); V(x + .05f, HGT - .4f, .5f); V(x + .05f, HGT - .4f, LEN); V(x - .05f, HGT - .4f, LEN); } // target rails
    glEnd();
}
static void billA(int t, float x, float z, float ang, float turn) { bind(t); float hw = .48f * cosf(turn * PI / 2), dx = hw * cosf(ang), dz = hw * sinf(ang); shade(28);
    glBegin(GL_QUADS); UV(0, 128); V(x - dx, 0, z + dz); UV(64, 128); V(x + dx, 0, z - dz); UV(64, 0); V(x + dx, 1.92f, z - dz); UV(0, 0); V(x - dx, 1.92f, z + dz); glEnd(); }
#define HC 2.6f
static int hshade(float x, float z) { float a = x - eyeX, b = z - eyeZ; return 30 - (int)(sqrtf(a * a + b * b) * 1.25f); }
static void wallQ(float x0, float z0, float x1, float z1, float h, int u, int v, int dim) { shade(hshade(x0, z0) - dim); UV(0, v); V(x0, 0, z0); UV(0, 0); V(x0, h, z0); shade(hshade(x1, z1) - dim); UV(u, 0); V(x1, h, z1); UV(u, v); V(x1, 0, z1); }
static bool vis(int r, int c) { float a = cx_(c) - eyeX, b = cz_(r) - eyeZ; return a * sinf(camX) + b * cosf(camX) > -1.5f; }
static void drawHouse(void) {
    static u8 lst[HH * HW][2]; int n = 0; for (int r = 0; r < HH; r++) for (int c = 0; c < HW; c++) if (house[r][c] != '#' && vis(r, c)) lst[n][0] = r, lst[n++][1] = c;
    const float H = CELL / 2; glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE);
#define CELLS for (int i = 0; i < n; i++) { int r = lst[i][0], c = lst[i][1]; float x = cx_(c), z = cz_(r);
    bind(T_FLOOR); glBegin(GL_QUADS); CELLS int u = (c & 1) * 64, v = (r & 1) * 64; shade(hshade(x, z - H)); UV(u, v); V(x - H, 0, z - H); UV(u + 64, v); V(x + H, 0, z - H); shade(hshade(x, z + H)); UV(u + 64, v + 64); V(x + H, 0, z + H); UV(u, v + 64); V(x - H, 0, z + H); } glEnd();
    bind(T_CEIL); glBegin(GL_QUADS); CELLS int u = (c & 1) * 64, v = (r % 3) * 32; shade(hshade(x, z - H) + 2); UV(u, v); V(x - H, HC, z - H); UV(u + 64, v); V(x + H, HC, z - H); shade(hshade(x, z + H) + 2); UV(u + 64, v + 32); V(x + H, HC, z + H); UV(u, v + 32); V(x - H, HC, z + H); } glEnd();
    bind(T_BENCH); glBegin(GL_QUADS); CELLS
        if (house[r - 1][c] == '#' && eyeZ > z - H) wallQ(x - H, z - H, x + H, z - H, HC, 64, 128, 3); if (house[r + 1][c] == '#' && eyeZ < z + H) wallQ(x - H, z + H, x + H, z + H, HC, 64, 128, 1);
        if (house[r][c - 1] == '#' && eyeX > x - H) wallQ(x - H, z - H, x - H, z + H, HC, 64, 128, 6); if (house[r][c + 1] == '#' && eyeX < x + H) wallQ(x + H, z - H, x + H, z + H, HC, 64, 128, 7); } glEnd();
    bind(T_CORR); glBegin(GL_QUADS); CELLS
        if (house[r][c] == 'c') { float q = .5f; wallQ(x - q, z - q, x + q, z - q, 1.f, 64, 64, 1); wallQ(x - q, z + q, x + q, z + q, 1.f, 64, 64, 1); wallQ(x - q, z - q, x - q, z + q, 1.f, 64, 64, 6); wallQ(x + q, z - q, x + q, z + q, 1.f, 64, 64, 6); shade(hshade(x, z)); UV(0, 0); V(x - q, 1, z - q); UV(4, 0); V(x + q, 1, z - q); UV(4, 4); V(x + q, 1, z + q); UV(0, 4); V(x - q, 1, z + q); }
        if (house[r][c] == 'D') { bool ns = house[r][c - 1] == '#'; float a = door[r][c] * 1.5f; if (ns) wallQ(x - H, z, x - H + CELL * cosf(a), z + CELL * sinf(a), 2.15f, 64, 64, 0); else { float s = eyeX < x ? 1 : -1; wallQ(x, z - H, x + s * CELL * sinf(a), z - H + CELL * cosf(a), 2.15f, 64, 64, 0); } } } glEnd();
    bind(T_BENCH); glBegin(GL_QUADS); CELLS if (house[r][c] == 'D') { bool ns = house[r][c - 1] == '#'; float a = ns ? H : 0, b = ns ? 0 : H; shade(hshade(x, z) - 4); UV(0, 0); V(x - a, HC, z - b); UV(64, 0); V(x + a, HC, z + b); UV(64, 20); V(x + a, 2.15f, z + b); UV(0, 20); V(x - a, 2.15f, z - b); } } glEnd();
    bind(-1); glBegin(GL_QUADS); CELLS if (house[r][c] == 'X') { glColor(stage ? RGB15(16, 4, 3) : RGB15(5, 24, 9)); V(x - .5f, .015f, z - .5f); V(x + .5f, .015f, z - .5f); V(x + .5f, .015f, z + .5f); V(x - .5f, .015f, z + .5f); } } glEnd();
    for (int i = 0; i < NF; i++) if (fig[i].on) billA(T_P0 + fig[i].kind, fig[i].x, fig[i].z, atan2f(fig[i].x - eyeX, fig[i].z - eyeZ), fig[i].turn);
}
extern u32 frames; static int z2d; static int polyId;
static inline void V2(float x, float y) { glVertex3v16((s16)(x * 64), (s16)(y * 64), (s16)z2d); }
ITCM_CODE ARM_CODE static void quad2(int t, float x0, float y0, float x1, float y1, int u0, int v0, int u1, int v1, u16 col) {
    bind(t); glColor(col); z2d += 4; glBegin(GL_QUADS); UV(u0, v0); V2(x0, y0); UV(u0, v1); V2(x0, y1); UV(u1, v1); V2(x1, y1); UV(u1, v0); V2(x1, y0); glEnd(); }
static int tw3(const char *s, int k) { int w = 0; for (; *s; s++) w += fs_w[*s - 32] * k; return w; }
ITCM_CODE ARM_CODE static void text3(int x, int y, const char *s, u16 col, int k) { // scale k
    for (; *s; s++) { int c = *s - 32, w = fs_w[c]; if (c) { quad2(T_FONT, x + k * .6f, y + k * .6f, x + w * k + k * .6f, y + 10 * k + k * .6f, c % 16 * 16, c / 16 * 10, c % 16 * 16 + w, c / 16 * 10 + 10, RGB15(1, 1, 2)); quad2(T_FONT, x, y, x + w * k, y + 10 * k, c % 16 * 16, c / 16 * 10, c % 16 * 16 + w, c / 16 * 10 + 10, col); } x += w * k; } }
static void ctext3(int y, const char *s, u16 col, int k) { text3(128 - tw3(s, k) / 2, y, s, col, k); }
static void panel(int x0, int y0, int x1, int y1, int alpha, u16 c) { glPolyFmt(POLY_ALPHA(alpha) | POLY_ID(40 + (polyId++ & 15)) | POLY_CULL_NONE); quad2(-1, x0, y0, x1, y1, 0, 0, 0, 0, c); glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE); }
#define CY RGB15(31, 27, 14)
#define CW RGB15(30, 30, 29)
#define CR RGB15(31, 9, 7)
#define CG RGB15(11, 28, 14)
static void begin2D(void) { glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, 4, 3, 0, -1, 1); glMatrixMode(GL_MODELVIEW); glLoadIdentity(); z2d = 1800; polyId = 0; curTex = -2; }
static void drawPick(void); static bool wetSky(void); static void drawYard(void);
ITCM_CODE ARM_CODE static void drawWorld(void); static void drawCockpit(void);
extern int dOutcome; static const char *outText(void); static bool outOK(void); static void driveRows(int y);
static void drawTop(void) {
    setScene(state == CARPICK ? SC_PICK : state == PLAY && mode == M_DRIVE ? SC_DRIVE : state == PLAY && mode == M_LANE ? SC_LANE : SC_RANGE);
    if (state == PLAY && mode == M_DRIVE) { curTex = -2; glClearColor(wetSky() ? 19 : 20, wetSky() ? 21 : 25, wetSky() ? 23 : 30, 31); drawWorld(); drawCockpit(); glFlush(0); return; }
    if (state == CARPICK) { drawPick(); glFlush(0); return; }
    glClearColor(2, 2, 3, 31); char b[64]; curTex = -2; bool play = state == PLAY, paper = play ? isPaper() : 1, hs = play && mode == M_HOUSE;
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); gluPerspective(fov, 256.f / 192, .035f, 9); glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    float cx = play ? camX : sinf(swayT * .25f) * .05f, cy = play ? camY : 0;
    glRotatef32i(degreesToAngle(0) + (int)(-cy * 32768 / (2 * PI)), inttof32(1), 0, 0); glRotatef32i((int)(cx * 32768 / (2 * PI)), 0, inttof32(1), 0); glTranslatef(play ? -eyeX / 4 : 0, -(1.62f + sinf(bob * 2) * .018f * moveK) / 4, play ? eyeZ / 4 : 0);
    if (hs) drawHouse(); else { if (!play || eyeZ > -4.1f || cosf(camX) > 0) drawRange(); if (play && mode == M_LANE) drawYard(); }
    if (hs) ;
    else if (play && !paper) {
        for (int i = 0; i < 5; i++) bill(T_CORR, barr[i].x, 0, 2.1f, BW, barr[i].z, 0, 27 - (int)(barr[i].z * .4f), 64, 64);
        for (int i = 0; i < NF; i++) if (fig[i].on) { bill(T_P0 + fig[i].kind, fig[i].x, 0, 1.92f, .48f, fig[i].z, fig[i].turn, 29, 64, 128); flat(fig[i].x - .3f, .0f, fig[i].x + .3f, .05f, fig[i].z + .02f, RGB15(5, 5, 6)); }
    } else {
        float d = targetDist, t = play ? targetTurn : 0, ca = cosf(t * PI / 2), sa = sinf(t * PI / 2); bill(T_TARGET, 0, .93f, 1.83f, .30f, d, t, 30, 128, 128);
        flat(-.02f, 1.83f, .02f, HGT - .4f, d + .01f, RGB15(8, 8, 9)); flat(-.3f * ca - .01f, 1.82f, .3f * ca + .01f, 1.86f, d - .01f, RGB15(12, 12, 13));
        if (d > 6) flat(-1.3f, HGT - .42f, 1.3f, HGT - .38f, d + .02f, RGB15(8, 8, 9));
        bind(-1); glColor(RGB15(2, 2, 2)); float r = .006f + d * .0009f; glBegin(GL_QUADS);
        for (int i = play && targetDist > eyeZ ? 0 : nhole; i < nhole; i++) { float x = hole[i].x, y = hole[i].y + 1.38f, e = .012f + d * .003f; V((x - r) * ca, y, d - (x - r) * sa - e); V(x * ca, y - r * 1.2f, d - x * sa - e); V((x + r) * ca, y, d - (x + r) * sa - e); V(x * ca, y + r * 1.2f, d - x * sa - e); } glEnd();
    }
    // electronic scoreboard on the right wall, like the reference footage
    if (!hs) { bind(-1); glColor(RGB15(5, 5, 6)); glBegin(GL_QUADS); V(2.2f, 1.2f, 12.05f); V(3.9f, 1.2f, 10.35f); V(3.9f, 2.42f, 10.35f); V(2.2f, 2.42f, 12.05f); glColor(RGB15(9, 9, 3)); V(2.25f, 1.25f, 11.9f); V(3.85f, 1.25f, 10.3f); V(3.85f, 2.37f, 10.3f); V(2.25f, 2.37f, 11.9f); glEnd(); }
    if (play && !hs) { glPushMatrix(); 
        for (int l = 0; l < 3; l++) { if (l == 0) { float t = mode == M_SPEED ? 30 - clockT : clockT; if (t < 0) t = 0; snprintf(b, sizeof b, "TIME %02d.%d", (int)t, (int)(t * 10) % 10); } else snprintf(b, sizeof b, l == 1 ? "SCORE %d" : "HITS %d", l == 1 ? score : hits);
            bind(T_FONT); glColor(RGB15(30, 27, 10)); float z = 2.36f; glBegin(GL_QUADS);
            for (char *s = b; *s; s++) { int c = *s - 32, w = fs_w[c], u = c % 16 * 16, v = c / 16 * 10; float zw = w * .0165f, y = 2.3f - l * .35f; if (c) { UV(u, v + 10); V(z, y - .33f, 14.05f - z); UV(u, v); V(z, y, 14.05f - z); UV(u + w, v); V(z + zw, y, 14.05f - z - zw); UV(u + w, v + 10); V(z + zw, y - .33f, 14.05f - z - zw); } z += zw; } glEnd(); }
        glPopMatrix(1); }
    begin2D();
    if (play) {
        float ppr = 96 / tanf(fov * PI / 360), sx = 128 + (muzX - camX) * ppr, sy = 96 - (muzY - camY) * ppr, low = (1 - raise_) * (1 - raise_) * 120;
        if (D->pistol) { sx += misX * 1.2f; sy += misY * 1.2f; }
        float bx = sinf(bob) * 3 * moveK, by = fabsf(cosf(bob)) * 3 * moveK; sx += bx * .3f; sy += by * .3f; float gx = sx + misX + bx * .3f, gy = sy + misY + low + by * .3f, kk = slideAnim * 3; sy += low;
        if (raise_ > .02f) {
            if (D->pistol) {
                bool back = W.locked || slideAnim > .3f;
                if (!back && W.type != NANA && W.type != ZAP) { quad2(-1, sx - 2.5f, sy, sx + 2.5f, sy + 8, 0, 0, 0, 0, RGB15(3, 3, 4)); quad2(-1, sx - 1.2f, sy + 1.4f, sx + 1.2f, sy + 3.8f, 0, 0, 0, 0, RGB15(17, 31, 12)); }
                quad2(back && D->fpBack ? T_G17B : T_G17, gx - 128, gy - 8 + kk, gx + 128, gy + 120 + kk, 0, 0, 256, 128, RGB15(31, 31, 31));
            } else {
                if (raise_ > .9f) { quad2(-1, sx - 1.f, sy - 1.f, sx + 1.f, sy + 1.f, 0, 0, 0, 0, RGB15(31, 5, 3)); }
                quad2(T_G17, gx - 128, gy - 30 + kk, gx + 128, gy + 98 + kk, 0, 0, 256, 128, RGB15(31, 31, 31));
            }
            // dark stock/forearm fill when the gun rides high
            if (flash > 0) { float r = 9 + rnd() * 6, fy = !D->pistol ? sy + 10 : sy + 3; for (int k = 0; k < 2; k++) { float q = k ? r * .5f : r; glPolyFmt(POLY_ALPHA(k ? 28 : 14) | POLY_ID(20 + k) | POLY_CULL_NONE); bind(-1); glColor(k ? RGB15(31, 30, 20) : W.type == ZAP ? RGB15(8, 31, 12) : RGB15(31, 20, 6)); z2d += 4; glBegin(GL_TRIANGLES);
                    for (int j = 0; j < 5; j++) { float a = j * 1.2566f + rnd() * .5f; V2(sx, fy - q * .2f); V2(sx + cosf(a) * q * 1.3f, fy + sinf(a) * q); V2(sx + cosf(a + .9f) * q * .5f, fy + sinf(a + .9f) * q * .5f); } glEnd(); } }
            if (smokeT < .9f) for (int k = 0; k < 3; k++) { float a = smokeT * 26 + k * 7, r = 3 + smokeT * 9 + k; glPolyFmt(POLY_ALPHA(1 + (int)((.9f - smokeT) * 6)) | POLY_ID(24 + k) | POLY_CULL_NONE); quad2(-1, sx - r + sinf(a * .2f) * 4, sy - a - r, sx + r + sinf(a * .2f) * 4, sy - a + r * .6f, 0, 0, 0, 0, RGB15(24, 24, 25)); }
            if (caseT < .5f) { glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE); float x = sx + 12 + caseT * 230, y = sy + 14 - caseT * 210 + caseT * caseT * 620; quad2(-1, x, y, x + 5, y + 2.5f, 0, 0, 0, 0, RGB15(28, 21, 8)); }
            glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE);
        }
        if (hurtT > 0) panel(0, 0, 256, 192, 1 + (int)(hurtT * 30), RGB15(26, 2, 1));
        panel(0, 0, 256, 13, 18, RGB15(1, 2, 4));
        if (mode == M_QUAL) snprintf(b, sizeof b, "STAGE %d/6   %dm   %s", stage + 1 > 6 ? 6 : stage + 1, quals[stage > 5 ? 5 : stage].dist[wepSel], quals[stage > 5 ? 5 : stage].t);
        else if (mode == M_LANE) snprintf(b, sizeof b, "OPEN LANE   %.0fm", targetDist); else if (mode == M_SPEED) snprintf(b, sizeof b, "TIME %.1f   DOWN %d   HEAD %d", 30 - clockT > 0 ? 30 - clockT : 0, score, heads);
        else if (mode == M_HOUSE) snprintf(b, sizeof b, "%s   %d:%02d   HITS TAKEN %d/3", stage || phase != PH_LIVE ? "CLEAR THE HOUSE" : "CLEAR: GO TO EXIT", (int)clockT / 60, (int)clockT % 60, taken); else if (mode == M_JUDGE) snprintf(b, sizeof b, "SUBJECT %d/12", stage); else snprintf(b, sizeof b, "RELOAD DRILL  %d/6", relN);
        text3(4, 1, b, CW, 1); snprintf(b, sizeof b, "%d", score); if (mode != M_RELOAD && mode != M_SPEED) text3(252 - tw3(b, 1), 1, b, CY, 1);
        if (mode == M_QUAL && phase == PH_LIVE) { snprintf(b, sizeof b, "%.1f", clampf(quals[stage].time - clockT, 0, 99)); text3(6, 16, b, CY, 2); }
        const char *cmd = phase == PH_LOAD ? (wepReady() ? 0 : "LOAD AND MAKE READY") : phase == PH_STANDBY ? "STAND BY" : 0;
        if (cmd) { panel(40, 20, 216, 42, 20, RGB15(1, 2, 4)); ctext3(26, cmd, CY, 1); }
        else if (challengeT > 0) { panel(30, 20, 226, 38, 22, RGB15(3, 6, 14)); ctext3(24, joke() ? "\"THAT'S NOT A KNIFE...\"" : "\"POLICE! DON'T MOVE!\"", CW, 1); }
        if (msgT > 0) { int w = tw3(msg, 1) / 2 + 6; panel(128 - w, 170, 128 + w, 185, 24, msgCol == 1 ? RGB15(14, 1, 1) : msgCol == 2 ? RGB15(1, 10, 4) : RGB15(2, 3, 6)); ctext3(172, msg, CW, 1); }
        if (lastPtsT > 0 && paper) { snprintf(b, sizeof b, lastPts ? "%d" : "MISS", lastPts); text3(214, 16, b, lastPts >= 9 ? CG : lastPts ? CY : CR, lastPts ? 2 : 1); }
        if (paused) { panel(50, 70, 206, 110, 28, RGB15(1, 2, 4)); ctext3(84, "PAUSED", CW, 1); }
    } else if (state == RESULT) {
        panel(18, 14, 238, 178, 25, RGB15(1, 2, 4)); ctext3(20, modeName[mode], CY, mode == M_DRIVE ? 1 : 2); const char *v = 0; u16 vc = CG; int y = 50;
#define ROW(l, ...) do { text3(34, y, l, CW, 1); snprintf(b, sizeof b, __VA_ARGS__); text3(222 - tw3(b, 1), y, b, CY, 1); y += 15; } while (0)
        if (mode == M_DRIVE) { driveRows(38); v = outText(); vc = outOK() ? CG : CR; } else {
        ROW("Weapon", "%s", D->name);
        if (mode == M_RELOAD) { ROW("Average", "%.2f s", relN ? relSum / relN : 0); ROW("Fastest", "%.2f s", relBest); } else ROW("Score", mode == M_QUAL ? "%d / 300" : "%d", score);
        ROW("Rounds fired", "%d", shots); ROW("Hits", "%d  (%d%%)", hits, shots ? hits * 100 / shots : 0);
        if (mode == M_HOUSE) { ROW("Time", "%d:%02d", (int)clockT / 60, (int)clockT % 60); ROW("Hits taken", "%d", taken); ROW("Average response", "%.2f s", reactN ? reactSum / reactN : 0); bool ok = !wrong && taken < 3; v = ok ? "HOUSE CLEAR" : wrong ? "NOT YET COMPETENT: CRITICAL FAIL" : "OFFICER DOWN"; vc = ok ? CG : CR; }
        if (mode == M_JUDGE) { ROW("Correct decisions", "%d / %d", good, judged); ROW("Threats missed", "%d", missed); ROW("Average response", "%.2f s", reactN ? reactSum / reactN : 0); bool ok = !wrong && missed <= 1; v = ok ? "COMPETENT" : wrong ? "NOT YET COMPETENT: CRITICAL FAIL" : "NOT YET COMPETENT"; vc = ok ? CG : CR; }
        if (mode == M_SPEED) ROW("Head shots", "%d", heads);
        if (mode == M_QUAL) { ROW("Penalties", "%d", penalties); bool ok = score >= 240; v = ok ? "QUALIFIED" : "NOT YET QUALIFIED"; vc = ok ? CG : CR; } }
        if (joke() && mode != M_DRIVE) { v = "NOT ADMISSIBLE IN COURT"; vc = CY; }
        if (v) ctext3(162, v, vc, 1);
    } else {
        panel(0, 24, 256, 82, 24, RGB15(1, 2, 5)); ctext3(30, "DUTY RANGE", CW, 3); ctext3(64, "by Dan Schwebel", CY, 1);
        panel(0, 172, 256, 192, 24, RGB15(1, 2, 5)); ctext3(176, "Unofficial. Not endorsed by any police force.", RGB15(20, 21, 22), 1);
    }
    glFlush(0);
}

static void carBody(int type, u16 c, bool pol, bool brake, bool flash, bool far);
static void drawYard(void) { // only drawn when you turn around or walk out
    if (cosf(camX) > .75f && eyeZ > -.8f) return; const float B = -4.1f; bool out = eyeZ < B;
    bind(T_FLOOR); glBegin(GL_QUADS); shade(24); UV(0, 0); V(-HWD, 0, B); UV(256, 0); V(HWD, 0, B); UV(256, 128); V(HWD, 0, -.6f); UV(0, 128); V(-HWD, 0, -.6f); glEnd();
    bind(T_CEIL); glBegin(GL_QUADS); shade(27); UV(0, 0); V(-HWD, HGT, B); UV(256, 0); V(HWD, HGT, B); UV(256, 128); V(HWD, HGT, -.6f); UV(0, 128); V(-HWD, HGT, -.6f); glEnd();
    bind(T_WALL); glBegin(GL_QUADS); for (int s = -1; s < 2; s += 2) { shade(22 + s); UV(0, 128); V(s * HWD, 0, B); UV(0, 0); V(s * HWD, HGT, B); UV(128, 0); V(s * HWD, HGT, -.6f); UV(128, 128); V(s * HWD, 0, -.6f);
        shade(24); float a = s * 1.f, b = s * HWD; UV(0, 128); V(a, 0, B); UV(100, 128); V(b, 0, B); UV(100, 0); V(b, HGT, B); UV(0, 0); V(a, HGT, B); } UV(0, 20); V(-1, 2.15f, B); UV(64, 20); V(1, 2.15f, B); UV(64, 0); V(1, HGT, B); UV(0, 0); V(-1, HGT, B); glEnd();
    // outside
    bind(T_GRASS); glBegin(GL_QUADS); shade(29); for (int i = 0; i < 6; i++) for (int j = 0; j < 4; j++) { float x = -12 + i * 4, z = -28 + j * 5.975f; UV(0, 0); V(x, -.01f, z); UV(64, 0); V(x + 4, -.01f, z); UV(64, 96); V(x + 4, -.01f, z + 5.975f); UV(0, 96); V(x, -.01f, z + 5.975f); } glEnd();
    bind(-1); glBegin(GL_QUADS); glColor(RGB15(27, 27, 25)); for (int i = 0; i < 4; i++) { float x = i == 0 ? -6.9f : i == 1 ? -2.4f : i == 2 ? 1.1f : 5.3f; V(x - .05f, .01f, -16); V(x + .05f, .01f, -16); V(x + .05f, .01f, -10); V(x - .05f, .01f, -10); }
    glEnd(); bind(T_SKY); shade(31); glBegin(GL_QUADS); UV(0, 63); V(-12.3f, 1.6f, -28.4f); UV(256, 63); V(12.3f, 1.6f, -28.4f); UV(256, 0); V(12.3f, 12, -28.4f); UV(0, 0); V(-12.3f, 12, -28.4f); for (int s = -1; s < 2; s += 2) { UV(s < 0 ? 256 : 0, 63); V(s * 12.3f, 1.6f, -28.4f); UV(s < 0 ? 0 : 256, 63); V(s * 12.3f, 1.6f, B); UV(s < 0 ? 0 : 256, 0); V(s * 12.3f, 12, B); UV(s < 0 ? 256 : 0, 0); V(s * 12.3f, 12, -28.4f); } glEnd(); bind(-1); glBegin(GL_QUADS);
    if (out) { glColor(RGB15(7, 15, 25)); V(-12.3f, 12, -28.4f); V(12.3f, 12, -28.4f); V(12.3f, 12, B); V(-12.3f, 12, B); glColor(RGB15(18, 14, 11)); for (int s = -1; s < 2; s += 2) { V(s, 0, B - .05f); V(s * 12, 0, B - .05f); V(s * 12, 4.4f, B - .05f); V(s, 4.4f, B - .05f); } V(-1, 2.15f, B - .05f); V(1, 2.15f, B - .05f); V(1, 4.4f, B - .05f); V(-1, 4.4f, B - .05f); glColor(RGB15(4, 8, 19)); V(-3.2f, 2.6f, B - .1f); V(3.2f, 2.6f, B - .1f); V(3.2f, 3.4f, B - .1f); V(-3.2f, 3.4f, B - .1f); } glEnd();
    if (out) { bind(T_FONT); glColor(RGB15(30, 30, 30)); glBegin(GL_QUADS); const char *t = "RANGE & DRIVER TRAINING"; float x = 2.95f; for (; *t; t++) { int c = *t - 32, w = fs_w[c], u = c % 16 * 16, v = c / 16 * 10; float q = w * .036f; if (c) { UV(u, v + 10); V(x, 2.75f, B - .13f); UV(u + w, v + 10); V(x - q, 2.75f, B - .13f); UV(u + w, v); V(x - q, 3.3f, B - .13f); UV(u, v); V(x, 3.3f, B - .13f); } x -= q; } glEnd(); }
    bind(T_CORR); glBegin(GL_QUADS); shade(25); UV(0, 64); V(-12, 0, -28); UV(1000, 64); V(12, 0, -28); UV(1000, 0); V(12, 2.3f, -28); UV(0, 0); V(-12, 2.3f, -28); for (int s = -1; s < 2; s += 2) { shade(22 + s); UV(0, 64); V(s * 12, 0, -28); UV(1000, 64); V(s * 12, 0, B); UV(1000, 0); V(s * 12, 2.3f, B); UV(0, 0); V(s * 12, 2.3f, -28); } glEnd();
    for (int i = 0; i < 3; i++) { glPushMatrix(); glTranslatef32((int)(YC[i] * WS), 0, (int)(-YCZ * WS)); glScalef32(inttof32(8), inttof32(8), inttof32(8)); carBody(i, RGB15(31, 31, 31), true, false, nearCar() == i + 1, false); glPopMatrix(1); }
}
// ---------------------------------------------------------------- touch-screen renderer (software, 8bpp, page flipped)
u32 frames;
static u8 fb[256 * 192] __attribute__((aligned(32))); static int subBg, page;
enum { C_BLACK = 1, C_WHITE, C_GREY, C_MID, C_DARK, C_AMBER, C_RED, C_GREEN, C_BLUE, C_NAVY, C_NAVYL, C_DRED, C_DGREEN, C_SILVER };
static void rect(int x0, int y0, int x1, int y1, int c) { if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > 256) x1 = 256; if (y1 > 192) y1 = 192; for (int y = y0; y < y1; y++) if (x1 > x0) memset(fb + y * 256 + x0, c, x1 - x0); }
ITCM_CODE ARM_CODE static void blit(const u8 *s, int w, int h, int x, int y) { for (int j = y < 0 ? -y : 0; j < h && y + j < 192; j++) { u8 *d = fb + (y + j) * 256; const u8 *q = s + j * w; for (int i = x < 0 ? -x : 0; i < w && x + i < 256; i++) if (q[i]) d[x + i] = q[i]; } }
#define SPR(n, N, x, y) blit(s_##n, S_##N##_W, S_##N##_H, x, y)
static int tw(const char *s, bool big) { int w = 0; for (; *s; s++) w += (big ? fb_w : fs_w)[*s - 32]; return w; }
ITCM_CODE ARM_CODE static void text(int x, int y, const char *s, int c, bool big) { int h = big ? FB_H : FS_H; const u8 *bits = big ? fb_bits : fs_bits, *ws = big ? fb_w : fs_w;
    for (; *s; s++) { int k = *s - 32; for (int j = 0; j < h; j++) { int r = bits[(k * h + j) * 2] | bits[(k * h + j) * 2 + 1] << 8, yy = y + j; if (yy >= 0 && yy < 192) for (int i = 0; r; i++, r >>= 1) if ((r & 1) && x + i >= 0 && x + i < 256) fb[yy * 256 + x + i] = c; } x += ws[k]; } }
static void ctext(int cx, int y, const char *s, int c, bool big) { text(cx - tw(s, big) / 2, y, s, c, big); }
static void button(int x0, int y0, int x1, int y1, const char *s, int bg, bool big) { rect(x0, y0, x1, y1, C_BLACK); rect(x0 + 1, y0 + 1, x1 - 1, y1 - 1, bg); ctext((x0 + x1) / 2, (y0 + y1) / 2 - (big ? 9 : 6), s, C_WHITE, big); }
static void drawMag(int x, int y, int rounds) { if (D->pistol) blit(D->mag, S_G17_MAG_W, S_G17_MAG_H, x, y); else blit(D->mag, S_ACAR_MAG_W, S_ACAR_MAG_H, x, y); if (W.type == NANA || W.type == ZAP) return;
    if (rounds <= 0) { int h = D->pistol ? 7 : 6; for (int j = y < 0 ? -y : 0; j < h && y + j < 192; j++) for (int i = 0; i < 46; i++) { int X = x + i; if (X >= 0 && X < 256) fb[(y + j) * 256 + X] = s_bench[(y + j) * 256 + X]; } } }
static void drawBullets(int x, int y) { char b[24]; snprintf(b, sizeof b, "%d+%d", W.magIn ? W.rounds : 0, W.chamber); text(x, y, b, W.chamber ? C_WHITE : C_RED, true); }
static void drawWeaponView(void) {
    memcpy(fb, s_bench, sizeof fb); bool g = D->pistol;
    for (int i = 0; i < 2; i++) if (W.spare[i] >= 0 && !(drag == DR_NEW && dragI == i)) drawMag(Hd->px[i], Hd->py[i], W.spare[i]);
    if (falling) drawMag(fallX, fallY, fallR);
    if (drag == DR_NEW) drawMag(mx, my, W.spare[dragI]);
    if (W.magIn) drawMag(Hd->magx, Hd->magy, W.rounds);
    if (g) { int s = W.locked && W.slide < 27 ? 27 : (int)W.slide; if (s > 2) blit(D->barrel, S_G17_BARREL_W, S_G17_BARREL_H, 56, 17); blit(D->frame, S_G17_FRAME_W, S_G17_FRAME_H, 56, 29); blit(D->slide, S_G17_SLIDE_W, S_G17_SLIDE_H, 56 + s, 10); }
    else { SPR(acar_ch, ACAR_CH, 180 + (int)W.slide, 39); blit(D->frame, S_ACAR_BODY_W, S_ACAR_BODY_H, 0, 26); SPR(acar_optic, ACAR_OPTIC, 110, 3); }
    if (ejY < 192) SPR(round9, ROUND9, (int)ejX, (int)ejY);
    int cx = g ? 180 : 156, y = g ? 146 : 150; const char *h = hint(); int w = tw(h, false) / 2 + 5; rect(cx - w, y, cx + w, y + 15, C_NAVY); ctext(cx, y + 1, h, C_AMBER, false);
    button(98, 176, 158, 191, "SIGHTS", C_NAVYL, false); drawBullets(g ? 202 : 4, 170 - (g ? 0 : 82));
    if (mode == M_RELOAD && relStart >= 0) { char b[16]; snprintf(b, sizeof b, "%.1f", clockT - relStart); text(g ? 4 : 220, g ? 60 : 4, b, C_RED, true); }
}
static void drawTargetMap(int x, int y) { blit(s_target, 128, 128, x, y); for (int i = 0; i < nhole; i++) { int hx = x + (int)((hole[i].x / .6f + .5f) * 128), hy = y + (int)((.5f - hole[i].y / .9f) * 128); rect(hx - 1, hy - 1, hx + 2, hy + 2, i == nhole - 1 ? C_RED : C_AMBER); } }
static void groupStats(float *grp, float *mxx, float *myy) { float m = 0, sx = 0, sy = 0; for (int i = 0; i < nhole; i++) { sx += hole[i].x; sy += hole[i].y; for (int j = 0; j < i; j++) { float a = hole[i].x - hole[j].x, b = hole[i].y - hole[j].y, q = a * a + b * b; if (q > m) m = q; } } *grp = sqrtf(m); *mxx = nhole ? sx / nhole : 0; *myy = nhole ? sy / nhole + .06f : 0; }
static void drawAim(void) {
    memcpy(fb, s_bench, sizeof fb); char b[40]; bool paper = mode == M_QUAL || mode == M_LANE || mode == M_RELOAD;
    text(6, 4, D->name, C_SILVER, false); int w = tw(D->name, false); text(12 + w, 4, D->cal, C_GREY, false); int x = 150; if (!paper) x = 16;
    if (mode == M_HOUSE) { x = 150; for (int i = 0; i < HH; i++) for (int j = 0; j < HW; j++) if (seen[i][j]) { int X = 10 + j * 8, Y = 20 + (HH - 1 - i) * 8; char h = house[i][j]; rect(X, Y, X + 8, Y + 8, h == '#' ? C_SILVER : h == 'D' ? C_AMBER : h == 'c' ? C_MID : h == 'X' ? C_GREEN : C_NAVY); }
        float px = 10 + (eyeX / CELL + 7.5f) * 8, py = 20 + (HH - eyeZ / CELL) * 8; for (int k = 0; k < 9; k++) { int X = px + sinf(camX) * k, Y = py - cosf(camX) * k; rect(X, Y, X + 1, Y + 1, C_AMBER); } rect(px - 2, py - 2, px + 2, py + 2, C_RED);
        text(150, 22, "FLOOR PLAN", C_GREY, false); text(150, 38, "Push doors", C_WHITE, false); text(150, 50, "to open them", C_WHITE, false); }
    else if (paper) { drawTargetMap(8, 22); text(150, 22, "SPOTTING SCOPE", C_GREY, false); if (nhole > 1) { float g, a, c; groupStats(&g, &a, &c); snprintf(b, sizeof b, "Group %d mm", (int)(g * 1000)); text(150, 36, b, C_WHITE, false); } }
    else { text(16, 30, mode == M_JUDGE ? "Only stop an imminent threat." : "Two to the body, or one to the head.", C_WHITE, false);
        if (mode == M_JUDGE) { text(16, 46, "Challenge: tab below, or SELECT", C_AMBER, false); text(16, 62, "Watch the hands.", C_GREY, false); } }
    drawBullets(x, 88); text(x, 108, "mag + chamber", C_GREY, false); int n = (W.spare[0] >= 0) + (W.spare[1] >= 0); snprintf(b, sizeof b, "%d spare mags", n); text(x, 122, b, n ? C_WHITE : C_RED, false);
    if (mode != M_HOUSE || !pen) text(8, 159, pen ? mode == M_LANE ? "D-pad walks. SELECT: new target" : "" : mode == M_QUAL || mode == M_RELOAD ? "Hold stylus to aim, L or R to fire" : "Stylus aims, L/R fires, D-pad walks", pen ? C_GREY : C_AMBER, false);
    if (pen) { for (int i = 0; i < 9; i++) { int a = i - 4; if (tp.px + a < 256 && tp.px + a >= 0) rect(tp.px + a, tp.py, tp.px + a + 1, tp.py + 1, C_AMBER); rect(tp.px, tp.py + a, tp.px + 1, tp.py + a + 1, C_AMBER); } }
    if (mode == M_LANE) { button(4, 176, 92, 191, "TARGET NEARER", C_DARK, false); button(164, 176, 252, 191, "FARTHER", C_DARK, false); } if (mode == M_JUDGE || mode == M_HOUSE) button(4, 176, 92, 191, "CHALLENGE", C_DRED, false);
    button(98, 176, 158, 191, "WEAPON", C_NAVYL, false); if (nearCar()) { static const char *n[] = { "GET IN: BMW 530d", "GET IN: BMW X5", "GET IN: SONATA" }; button(60, 136, 196, 160, n[nearCar() - 1], C_BLUE, false); }
}
static void item(int y, int h, bool on, int bg) { rect(6, y, 250, y + h, on ? C_AMBER : C_BLACK); rect(8, y + 2, 248, y + h - 2, bg); }
static void drawMenu(void) {
    memcpy(fb, s_bench, sizeof fb); char b[40];
    if (menuPage == 0) {
        static const char *n[] = { "SHOOTING RANGE", "HIGHWAY PATROL", "HOW TO PLAY" }, *d[] = { "Practise, reload, qualify", "Drive a patrol car, run a pursuit", "Controls for shooting and driving" };
        for (int i = 0; i < 3; i++) { int y = 8 + i * 54; item(y, 48, i == menuCur, i == 2 ? C_DARK : C_NAVYL); text(18, y + 7, n[i], C_WHITE, true); text(18, y + 29, d[i], C_SILVER, false); text(232, y + 15, ">", C_AMBER, true); }
        ctext(128, 175, "Touch one, or D-pad and A", C_GREY, false);
    } else if (menuPage == 1) {
        button(6, 4, 50, 32, "BACK", C_DARK, false); button(56, 4, 84, 32, "<", C_DARK, true); button(222, 4, 250, 32, ">", C_DARK, true); rect(86, 4, 220, 32, C_BLACK); rect(87, 5, 219, 31, wepSel >= GOLD ? C_DRED : C_MID);
        ctext(153, 6, defs[wepSel].name, C_WHITE, false); if (wepSel >= GOLD) ctext(153, 18, "Locker: no score", C_SILVER, false); else { snprintf(b, sizeof b, "%s, %d rounds", defs[wepSel].cal, defs[wepSel].cap); ctext(153, 18, b, C_SILVER, false); }
        for (int k = 0; k < 6; k++) { int i = order[k], y = 36 + k * 26; item(y, 24, k == menuCur, C_NAVYL); text(14, y + 6, modeName[i], C_WHITE, false); int bs = wepSel < GOLD ? best[wepSel][i] : 0; const char *v = modeInfo[i];
            if (bs && i != M_LANE) { if (i == M_RELOAD) snprintf(b, sizeof b, "Best %d.%02ds", bs / 100, bs % 100); else snprintf(b, sizeof b, "Best %d", bs); v = b; } text(242 - tw(v, false), y + 6, v, v == b ? C_AMBER : C_SILVER, false); }
    } else {
        static const char *t[] = { "SHOOT", "RELOAD", "DRIVE" }, *l[3][8] = {
            { "Hold the stylus down to aim", "L or R: fire", "D-pad (or A B X Y): walk", "SELECT: challenge / new target", "START: pause", "", "Practice Range: walk out the side", "door to reach the patrol cars" },
            { "Tap WEAPON to look at the gun", "1. Drag the old magazine out", "2. Drag a fresh one up into it", "3. Pull the slide back, let go", "Then tap SIGHTS to aim again", "", "3+1 means 3 in the magazine and", "1 ready to fire" },
            { "R: accelerate     L: brake", "D-pad or stylus: steer", "R + L in a bend: drift", "Hold L when stopped: reverse", "Follow the orange tip on screen", "Keep the RISK bar low", "END IT is a good result too", "Simulator mode: real physics" } };
        for (int i = 0; i < 3; i++) button(6 + i * 82, 4, 86 + i * 82, 28, t[i], i == helpPage ? C_BLUE : C_DARK, false);
        for (int i = 0; i < 8; i++) text(14, 38 + i * 14, l[helpPage][i], C_WHITE, false);
        button(68, 160, 188, 186, "BACK", C_DARK, true);
    }
}
static void drawPickBottom(void); static void drawDriveBottom(void); static const char *driveTip(int l);
static void drawResult(void) {
    memcpy(fb, s_bench, sizeof fb); char b[40];
    if (mode == M_QUAL || mode == M_RELOAD || mode == M_LANE) { drawTargetMap(8, 8); float g, a, c; groupStats(&g, &a, &c); text(146, 10, "COACH", C_AMBER, false); snprintf(b, sizeof b, "Spread %d mm", (int)(g * 1000)); text(146, 26, b, C_WHITE, false);
        const char *l1 = "Well centred.", *l2 = "Keep that hold."; if (nhole < 3) l1 = "Not enough", l2 = "hits to read."; else if (c < -.05f) l1 = "Grouping low:", l2 = "don't dip early."; else if (c > .06f) l1 = "Grouping high:", l2 = "let sights settle."; else if (a < -.04f) l1 = "Grouping left.", l2 = "Check front sight."; else if (a > .04f) l1 = "Grouping right.", l2 = "Check front sight."; else if (g > .28f) l1 = "Centred but wide:", l2 = "steady, then fire.";
        text(146, 44, l1, C_WHITE, false); text(146, 58, l2, C_WHITE, false); }
    else if (mode == M_DRIVE) { text(16, 14, "DEBRIEF", C_AMBER, true); const char *a = driveTip(0), *c = driveTip(1); text(16, 42, a, C_WHITE, false); text(16, 58, c, C_WHITE, false); text(16, 86, "No arrest is worth a life.", C_GREY, false); }
    else { text(16, 14, "DEBRIEF", C_AMBER, true); text(16, 40, wrong ? "You fired on someone who posed no threat." : mode == M_JUDGE || mode == M_HOUSE ? "No unlawful shots." : "Accuracy first. Speed follows.", C_WHITE, false); text(16, 56, wrong ? "Identify hands and object, then decide." : missed || taken ? "Get on sights sooner when a weapon shows." : "Good weapon handling.", C_GREY, false); }
    button(10, 150, 124, 184, "AGAIN", C_BLUE, true); button(132, 150, 246, 184, "MENU", C_DARK, true);
}
static void drawBottom(void) {
    if (state == PLAY && !paused && !weaponView && (frames & 1)) return; // the pad refreshes at 30 Hz, leaving the CPU to the simulation
    if (state == TITLE) { memcpy(fb, s_bench, sizeof fb); SPR(g17_mag, G17_MAG, 151, 31); SPR(g17_frame, G17_FRAME, 56, 29); SPR(g17_slide, G17_SLIDE, 56, 10); ctext(128, 128, "TOUCH TO START", C_WHITE, true); ctext(128, 156, "Stylus aims. L or R fires.", C_AMBER, false); ctext(128, 172, "Treat every firearm as if it is loaded.", C_GREY, false); }
    else if (state == MENU) drawMenu(); else if (state == CARPICK) drawPickBottom(); else if (state == RESULT) drawResult();
    else if (paused) { memcpy(fb, s_bench, sizeof fb); button(48, 70, 208, 100, "RESUME", C_BLUE, true); button(48, 110, 208, 140, "QUIT TO MENU", C_DARK, true); }
    else if (mode == M_DRIVE) drawDriveBottom(); else if (weaponView) drawWeaponView(); else drawAim();
    page ^= 1; DC_FlushRange(fb, sizeof fb); dmaCopyWords(3, fb, (u8 *)BG_GFX_SUB + page * 0x10000, sizeof fb);
}

#include "drive.h"
static bool wetSky(void) { return wet; }
static const char *outText(void) { return outName[dOutcome]; }
static bool outOK(void) { return dOutcome == O_STOPPED || dOutcome == O_TERMINATED || dOutcome == O_POLAIR || dOutcome == O_LOST; }
static void driveRows(int y) { char b[40];
    ROW("Score", "%d", score); ROW("Pursuit time", "%d:%02d", (int)purT / 60, (int)purT % 60); ROW("Top speed", "%d km/h", (int)topKmh); ROW("Called in", "%s", called ? "Yes" : "No"); ROW("Sitreps answered", "%d / %d", answered, asks); ROW("Near misses", "%d", nears); ROW("Contacts", "%d", bumps); if (stopGap > 0) ROW("Stopping gap", "%d m", (int)stopGap); }
static const char *driveTip(int l) {
    static const char *t[][2] = { { "", "" }, { "Good result. Offender in custody,", "nobody hurt." }, { "The right call. Knowing when to stop", "is the job." }, { "The air crew can follow quietly.", "You brought the risk down." }, { "You lost sight, so it ends there.", "Close the gap earlier next time." }, { "Brake in a straight line, then turn.", "Look further up the road." }, { "When you are told to terminate:", "lights off, siren off, slow down." }, { "Pressure causes crashes.", "Hang back and let the plan work." } }; return t[dOutcome][l]; }
static volatile u32 vbl; static void onVbl(void) { vbl++; }
static void step(void) {
    scanKeys(); u32 dn = keysDown(); rs += dn * 2654435761u + 1; if (!rs) rs = 1;
    if (state == MENU && menuPage == 0 && !lockerOpen && dn & ~KEY_TOUCH) { static const u16 code[10] = { KEY_UP, KEY_UP, KEY_DOWN, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_LEFT, KEY_RIGHT, KEY_B, KEY_A }; // you know the one
        konami = dn & code[konami] ? konami + 1 : dn & KEY_UP ? 1 : 0; if (konami == 10) { lockerOpen = true; wepSel = GOLD; freshWeapon(false); SND(rackf, 127, 64); menuPage = 1; menuCur = 0; dn = 0; } }
    if (state != PLAY) { swayT += DT; fov = 46; phT += DT; bool t = dn & KEY_TOUCH, ok = dn & (KEY_A | KEY_START), bk = dn & KEY_B; int x = -1, y = -1; if (t) { touchRead(&tp); x = tp.px; y = tp.py; }
        int v = (dn & KEY_DOWN ? 1 : 0) - (dn & KEY_UP ? 1 : 0), h = (dn & KEY_RIGHT ? 1 : 0) - (dn & KEY_LEFT ? 1 : 0);
        if (state == TITLE) { if (t || ok) { state = MENU; menuPage = menuCur = 0; SND(rackf, 110, 64); } }
        else if (state == MENU && menuPage == 0) { int go = ok ? menuCur : -1; if (v) menuCur = (menuCur + v + 3) % 3, SND(tick, 80, 64); for (int i = 0; i < 3; i++) if (in(x, y, 6, 8 + i * 54, 250, 56 + i * 54)) go = i;
            if (go >= 0) { SND(tick, 100, 64); if (go == 1) state = CARPICK; else { menuPage = go ? 2 : 1; menuCur = helpPage = 0; } } }
        else if (state == MENU && menuPage == 1) { int go = ok ? menuCur : -1; if (v) menuCur = (menuCur + v + 6) % 6, SND(tick, 80, 64); if (t && y < 34 && x > 53) h = x > 153 ? 1 : -1;
            for (int i = 0; i < 6; i++) if (in(x, y, 6, 36 + i * 26, 250, 61 + i * 26)) go = i;
            if (bk || in(x, y, 0, 0, 53, 34)) { menuPage = menuCur = 0; SND(tick, 100, 64); }
            else if (h) { int n = lockerOpen ? NWEP : GOLD; wepSel = (wepSel + h + n) % n; freshWeapon(false); SND(rackb, 90, 64); }
            else if (go >= 0) { menuCur = go; SND(tick, 100, 64); startMode(order[go]); } }
        else if (state == MENU) { if (h) helpPage = (helpPage + h + 3) % 3; if (t && y < 32) helpPage = x < 87 ? 0 : x < 169 ? 1 : 2; if (t || h) SND(tick, 100, 64); if (bk || ok || y > 154) { menuPage = 0; menuCur = 2; } }
        else if (state == CARPICK) { if (v) carSel = (carSel + v + 3) % 3; for (int i = 0; i < 3; i++) if (in(x, y, 20, 20 + i * 29, 236, 48 + i * 29)) carSel = i; if (h) arcade = !arcade; if (in(x, y, 76, 106, 236, 130)) arcade = x < 156; if (t || v || h) SND(tick, 100, 64);
            if (bk || in(x, y, 0, 150, 124, 192)) { state = MENU; menuPage = 0; menuCur = 1; } else if (ok || y > 150) startDrive(); }
        else if (state == RESULT && phT > 1.2f) { bool l = y > 148; if (ok || l && x < 128) { SND(tick, 100, 64); if (mode == M_DRIVE) startDrive(); else startMode(mode); } else if (bk || l) { SND(tick, 100, 64); state = MENU; if (mode == M_DRIVE) menuPage = 0, menuCur = 1; } } }
    else updatePlay();
}
int main(void) {
    powerOn(POWER_ALL); lcdMainOnTop();
    videoSetMode(MODE_0_3D); videoSetModeSub(MODE_5_2D);
    vramSetBankA(VRAM_A_TEXTURE_SLOT0); vramSetBankB(VRAM_B_TEXTURE_SLOT1); vramSetBankD(VRAM_D_TEXTURE_SLOT3); vramSetBankC(VRAM_C_SUB_BG); vramSetBankE(VRAM_E_TEX_PALETTE);
    subBg = bgInitSub(3, BgType_Bmp8, BgSize_B8_256x256, 0, 0); dmaCopy(sub_pal, BG_PALETTE_SUB, 512);
    glInit(); glEnable(GL_TEXTURE_2D | GL_ANTIALIAS | GL_BLEND); glClearColor(2, 2, 3, 31); glClearPolyID(63); glClearDepth(GL_MAX_DEPTH); glViewport(0, 0, 255, 191);
    soundEnable(); irqSet(IRQ_VBLANK, onVbl); irqEnable(IRQ_VBLANK); freshWeapon(false);
    u32 last = vbl;
    while (1) {
        int n = vbl - last; last = vbl; if (n < 1) n = 1; if (n > 4) n = 4; for (int i = 0; i < n; i++) step(); // simulation always runs at 60 Hz, whatever the renderer manages
        drawTop(); drawBottom(); swiWaitForVBlank(); bgSetMapBase(subBg, page * 4); frames++;
    }
}
