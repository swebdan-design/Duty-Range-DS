// Highway Patrol pursuit simulator. Included by main.c (shares its renderer, text and sound helpers).
#include "vehicle.h"
#define RN 1150          // road nodes
#define RS 8             // metres between nodes
#define SU 128           // render units per metre
#define VIEW 28          // nodes drawn ahead
typedef struct { s32 x, z; s16 y, rx, rz, gy; float X, Z, h, k, Y; u8 zone, obj; } Node;
static Node road[RN];
enum { Z_60, Z_SCHOOL, Z_80, Z_110 }; static const u8 limitOf[4] = { 60, 40, 80, 110 };
typedef struct { bool on; float s, lat, v, want, h; s8 dir; u8 col, kind; } Car;       // kind 0 traffic, 1 offender
#define NC 7
Vehicle car; Car tr_[NC], bad_; float pS, pLat; int pIdx;
enum { D_PATROL, D_FOLLOW, D_PURSUIT, D_TERMINATE, D_STOPPED };
int dPhase, dOutcome; float risk; static float dT, purT, hiT, termT, askT, offRoad, spikeS, nextAsk, stopT, crashT, camPitch, camRoll, lostT, followT, camP2;
static float dV0, spikeT; bool lights, siren, wet; static bool called, spiked, spikesOK, steerDrag; static float steerA; static int asks, answered, nears, bumps; static float topKmh, stopGap; static float spawnCar;
static float steerIn, wheelShow; static bool bendHelp;   // assisted driving: driver's steering request, what the drawn wheel shows
static int sEng = -1, sSir = -1, sSkid = -1, sRoad = -1;
enum { O_NONE, O_STOPPED, O_TERMINATED, O_POLAIR, O_LOST, O_CRASH, O_DISOBEY, O_OFFCRASH };
static const char *outName[] = { "", "OFFENDER STOPPED", "PURSUIT TERMINATED SAFELY", "POLAIR HAS TAKEN OVER", "LOST SIGHT - TERMINATED", "PATROL CAR CRASHED", "FAILED TO TERMINATE", "OFFENDER CRASHED" };

static float rlerp(float s, int what) { if (s < 0) s = 0; float f = s / RS; int i = (int)f; if (i > RN - 2) i = RN - 2; f -= i; const Node *a = &road[i], *b = a + 1;
    float p = what == 0 ? a->X : what == 1 ? a->Z : what == 2 ? a->Y : what == 3 ? a->h : a->k, q = what == 0 ? b->X : what == 1 ? b->Z : what == 2 ? b->Y : what == 3 ? b->h : b->k; return p + (q - p) * f; }
static int limitAt(float s) { int i = (int)(s / RS); return limitOf[road[i < 0 ? 0 : i >= RN ? RN - 1 : i].zone]; }
static void buildRoad(void) {
    float x = 0, z = 0, y = 0, h = 0, k = 0, tk = 0, g = 0, tg = 0; int left = 0;
    for (int i = 0; i < RN; i++) { Node *n = &road[i]; int zn = i < 70 ? Z_60 : i < 230 ? Z_80 : i < 800 ? Z_110 : i < 870 ? Z_80 : i < 900 ? Z_SCHOOL : i < 980 ? Z_60 : Z_110;
        if (left-- <= 0) { float m = zn == Z_110 ? .0085f : zn == Z_80 ? .012f : .016f; left = 8 + (int)(rnd() * 16); tk = i < 14 || rnd() < .3f ? 0 : (rnd() * 2 - 1) * m; if (h > .8f) tk = -fabsf(tk); if (h < -.8f) tk = fabsf(tk); tg = zn <= Z_SCHOOL ? 0 : (rnd() * 2 - 1) * .055f; if (y > 24) tg = -fabsf(tg); if (y < -8) tg = fabsf(tg); }
        k += (tk - k) * .3f; g += (tg - g) * .12f; n->X = x; n->Z = z; n->Y = y; n->h = h; n->k = k; n->zone = zn; n->x = x * SU; n->z = z * SU; n->y = y * SU; n->rx = cosf(h) * 4096; n->rz = -sinf(h) * 4096;
        n->obj = zn == Z_110 ? (rnd() < .7f ? 1 : 0) | (rnd() < .7f ? 2 : 0) : zn == Z_80 ? (rnd() < .4f ? 1 : 0) | (rnd() < .4f ? 2 : 0) | (rnd() < .15f ? 4 : 0) : (i % 3 == 0 ? 4 : 0) | (i % 3 == 1 ? 8 : 0) | (rnd() < .15f ? 1 : 0);
        if (i && road[i - 1].zone != zn) n->obj |= 16; if (i % 8 == 0) n->obj |= 32;
        h += k * RS; x += sinf(h) * RS; z += cosf(h) * RS; y += g * RS; }
}
static void vkg(const char *s) { say(s, 3.2f, 0); SND(radio, 110, 64); }
static void loopsOff(void) { int *a[4] = { &sEng, &sSir, &sSkid, &sRoad }; for (int i = 0; i < 4; i++) if (*a[i] >= 0) soundKill(*a[i]), *a[i] = -1; }
static void loopsOn(void) { if (sEng >= 0) return; sEng = soundPlaySample(snd_engine, SoundFormat_16Bit, sizeof snd_engine, 9000, 40, 64, true, 0); sSkid = soundPlaySample(snd_skid, SoundFormat_16Bit, sizeof snd_skid, 22050, 0, 64, true, 0); sRoad = soundPlaySample(snd_road, SoundFormat_16Bit, sizeof snd_road, 22050, 0, 64, true, 0); }
static void locate(void) { // project the car on to the road
    for (int k = 0; k < 6; k++) { const Node *n = &road[pIdx]; float a = (car.x - n->X) * sinf(n->h) + (car.z - n->Z) * cosf(n->h); if (a > RS && pIdx < RN - 3) pIdx++; else if (a < 0 && pIdx > 0) pIdx--; else break; }
    const Node *n = &road[pIdx]; float s = sinf(n->h), c = cosf(n->h), dx = car.x - n->X, dz = car.z - n->Z, a = dx * s + dz * c; pS = pIdx * RS + a; pLat = dx * c - dz * s - .5f * n->k * a * a; }
static void startDrive(void) { SND(door, 110, 64);
    mode = M_DRIVE; state = PLAY; paused = false; score = shots = hits = penalties = 0; clockT = 0; msgT = 0; weaponView = false; phase = PH_LIVE; penWas = pen = false;
    fpNow = fp_dash; swiWaitForVBlank(); fpTex(T_G17, fp_dash, fp_dash_pal); buildRoad(); vehInit(&car, carSel); wet = rnd() < .4f; car.mu = wet ? .68f : 1.f; car.z = 4; car.x = -1.75f; pIdx = 0; locate();
    memset(tr_, 0, sizeof tr_); memset(&bad_, 0, sizeof bad_); dPhase = D_PATROL; dOutcome = 0; risk = dT = purT = hiT = termT = askT = offRoad = spikeS = nextAsk = stopT = crashT = lostT = followT = topKmh = camPitch = camRoll = 0; stopGap = -1;
    steerIn = wheelShow = 0; lights = siren = called = spiked = spikesOK = steerDrag = false; asks = answered = nears = bumps = 0; spawnCar = 1; loopsOn(); vkg("VKG: Stolen white sedan, northbound. Locate.");
}
static void endDrive(int o) {
    if (dOutcome) return; dOutcome = o; loopsOff(); state = RESULT; phT = 0; lights = siren = false; int s = 0;
    if (o == O_STOPPED || o == O_OFFCRASH) s = o == O_STOPPED ? 500 : 250; else if (o == O_TERMINATED || o == O_POLAIR) s = 400; else if (o == O_LOST) s = 200;
    s += called ? 100 : 0; s += asks ? 150 * answered / asks : 0; s -= nears * 30 + bumps * 60; if (o == O_STOPPED && stopGap > 3.5f && stopGap < 14) s += 100;
    if (o == O_CRASH || o == O_DISOBEY) s = 0; score = s < 0 ? 0 : s; if (score > best[0][M_DRIVE]) best[0][M_DRIVE] = score; SND(beep, 90, 64); }
static void doLights(void) { lights = !lights; SND(tick, 100, 64); if (!lights) siren = false; }
static void doRadio(void) {
    SND(radio, 110, 64);
    if (dPhase == D_FOLLOW) say("You: Behind the vehicle now, checking rego.", 2, 2);
    else if (dPhase == D_PURSUIT) { if (!called) { called = true; nextAsk = purT + 22; vkg("VKG: Copy pursuit. Primary unit, you have it."); }
        else if (askT > 0) { askT = 0; answered++; char b[48]; snprintf(b, sizeof b, "You: %d km/h, %s, traffic %s", (int)(car.vx * 3.6f), wet ? "wet" : "dry", risk > 45 ? "moderate" : "light"); say(b, 2.4f, 2); } }
    else say("You: VKG, patrolling.", 1.5f, 2); }
static void doTerminate(void) { if (dPhase != D_PURSUIT) return; dPhase = D_TERMINATE; termT = 0; vkg("Terminated. Lights off, slow to the limit."); }

static bool laneClear(float s, float lat, float back, float fwd, const Car *me) {
    for (int i = 0; i < NC; i++) if (tr_[i].on && &tr_[i] != me && fabsf(tr_[i].lat - lat) < 2 && tr_[i].s > s - back && tr_[i].s < s + fwd) return false; return true; }
static void npc(Car *c, float want, float acc, float brk) { c->v += clampf(want - c->v, -brk * DT, acc * DT); if (c->v < 0) c->v = 0; c->s += c->v * c->dir * DT; }
static bool hitTest(Car *c) { float ds = c->s - pS, dl = c->lat - pLat; if (fabsf(ds) > 4.7f || fabsf(dl) > 1.85f) return false;
    bool fresh = crashT <= 0; float along = car.vx * cosf(car.yaw - rlerp(pS, 3)), dv = fabsf(along - c->v * c->dir); if (fresh) SND(crash, 127, 64); crashT = .5f;
    float ease = assist ? 1.6f : 1; if (dv > (fabsf(dl) < 1.35f ? 9 : 17) * ease || fabsf(dl) < .3f && dv > 7 * ease) { endDrive(O_CRASH); return true; }
    bumps += fresh; if (dv > 1 && fresh) say("CONTACT", 1.4f, 1); if (fabsf(ds) > 3.6f || fabsf(dl) < 1.2f) { bool ahead = ds > 0; float shift = (4.8f - fabsf(ds)) * (ahead ? -1 : 1); car.x += sinf(car.yaw) * shift; car.z += cosf(car.yaw) * shift; car.vx = c->dir > 0 ? c->v * .92f : 0; if (ahead) c->v += dv * .4f; } else { float sh = (dl > 0 ? -1 : 1) * .5f; car.x += cosf(car.yaw) * sh; car.z -= sinf(car.yaw) * sh; car.vy *= -.3f; }
    return false; }
static void updateTraffic(void) {
    static int fr; fr++; spawnCar -= DT; int zone = road[pIdx].zone;
    if (spawnCar <= 0) { spawnCar = (zone == Z_110 ? 2.6f : 1.5f) * (assist ? 1.5f : 1); for (int i = 0; i < NC; i++) if (!tr_[i].on) { Car *c = &tr_[i]; float s = pS + 235; if (s > (RN - 4) * RS || !laneClear(s, 1.75f, 25, 25, 0) || !laneClear(s, -1.75f, 25, 25, 0)) break;
            memset(c, 0, sizeof *c); c->on = true; c->s = s; c->dir = rnd() < .55f ? -1 : 1; c->lat = c->dir > 0 ? -1.75f : 1.75f; c->v = c->want = limitAt(s) / 3.6f * (.85f + rnd() * .15f); c->col = 1 + (int)(rnd() * 5); break; } }
    for (int i = 0; i < NC; i++) { Car *c = &tr_[i]; if (!c->on) continue; float w = limitAt(c->s) / 3.6f * .93f, home = c->dir > 0 ? -1.75f : 1.75f; float gap = 99;
        for (int j = 0; j < NC; j++) if (j != i && tr_[j].on && tr_[j].dir == c->dir) { float g = (tr_[j].s - c->s) * c->dir; if (g > 0 && g < gap) gap = g; }
        float me = (pS - c->s) * c->dir; if (me > 0 && fabsf(pLat - c->lat) < 1.9f && me < gap) gap = me; if (bad_.on) { float o = (bad_.s - c->s) * c->dir; if (o > 0 && fabsf(bad_.lat - c->lat) < 1.9f && o < gap) gap = o; }
        if (gap < 6 + c->v * 1.3f) w = c->v * clampf((gap - 6) / (c->v * 1.3f + .1f), 0, .95f);
        if (lights && fabsf(c->s - pS) < 95 && (c->dir > 0 ? c->s > pS - 5 : c->s > pS)) { home = c->dir > 0 ? -4.2f : 4.2f; w *= .45f; }     // motorists give way to lights
        else if (c->dir > 0 && c->lat < -2.4f && c->s > pS - 14 && c->s < pS + 45) home = c->lat;     // stay pulled over until the patrol car is clear
        npc(c, w, 2, 7); c->lat += clampf(home - c->lat, -1.6f * DT, 1.6f * DT); if (c->s < pS - 70 || c->s > pS + 260) c->on = false; else if (hitTest(c)) return;
        if (c->dir < 0 && fabsf(c->s - pS) < 4 && fabsf(c->lat - pLat) < 2.3f && !(fr % 30)) { nears++; say("NEAR MISS", 1, 1); } }
}
static void updateOffender(void) {
    Car *c = &bad_; if (!c->on) { if (dPhase == D_PATROL && dT > 5) { memset(c, 0, sizeof *c); c->on = true; c->kind = 1; c->dir = 1; c->s = pS + 130; c->lat = -1.75f; c->v = 14; } return; }
    float lim = limitAt(c->s) / 3.6f, want = lim * .97f, gap = c->s - pS, home = -1.75f;
    if (dPhase == D_PATROL && gap > 170) want = lim * .6f;
    if (dPhase == D_PURSUIT || dPhase == D_TERMINATE) { float press = clampf((90 - gap) / 90, 0, 1); want = lim * (1.28f + .22f * press) + 5; if (dPhase == D_TERMINATE) want = lim * 1.5f; if (purT > 60) want *= .95f; if (assist) want *= .94f; if (gap > 130) want = lim * 1.12f; } // eases off once it thinks it has lost you
    for (int d = 0; d < 90; d += 15) { float k = fabsf(rlerp(c->s + d, 4)); float vm = sqrtf((wet ? 5.0f : 6.9f) / (k + .0006f)); vm = sqrtf(vm * vm + 2 * 5.5f * d); if (vm < want) want = vm; }
    for (int i = 0; i < NC; i++) if (tr_[i].on && tr_[i].dir > 0) { float g = tr_[i].s - c->s; if (g > 0 && g < 10 + c->v * 1.6f && fabsf(tr_[i].lat - c->lat) < 2.2f) { bool clear = dPhase >= D_PURSUIT; for (int j = 0; j < NC; j++) if (tr_[j].on && tr_[j].dir < 0 && tr_[j].s > c->s && tr_[j].s < c->s + 130) clear = false; if (clear) home = 1.6f; else if (g < 7 + c->v * .9f) want = fminf(want, tr_[i].v); } else if (g > -9 && g <= 0 && c->lat > -.5f) home = 1.6f; }
    if (spikesOK && !spiked && c->s > spikeS) { spiked = true; spikeT = 0; vkg("VKG: Spikes deployed. Tyres are going down."); }
    if (dPhase == D_STOPPED) { want = 0; home = -3.4f; }
    if (spiked) { if (dPhase == D_PURSUIT) { spikeT += DT; want = clampf(26 - (spikeT - 1) * 2.1f, 0, 26); home = -3.4f; } }
    npc(c, want, dPhase >= D_PURSUIT ? 4.2f : 2, spiked ? 4 : 7.5f); c->lat += clampf(home - c->lat, -2.6f * DT, 2.6f * DT);
    if (hitTest(c)) return;
    if (c->s > (RN - 30) * RS && !dOutcome) endDrive(dPhase == D_PURSUIT ? O_POLAIR : O_TERMINATED);
}
static void updateDrive(void) {
    u32 kd = keysDown(), k = keysHeld(); dT += DT; clockT = dT;
    // ---- controls: stylus turns the wheel; D-pad/ABXY or L and R work the pedals
    bool t = k & KEY_TOUCH; if (t) touchRead(&tp); int x = tp.px, y = tp.py;
    if (kd & KEY_TOUCH) { if (x < 62 && y < 32) doLights(); else if (x < 62 && y < 62) { if (lights) siren = !siren; else say("Lights first", 1, 0); SND(tick, 100, 64); } else if (x > 194 && y < 32) doRadio(); else if (x > 194 && y < 62) doTerminate();
        else if (x < 46 && y > 166) { car.esc = !car.esc; SND(tick, 100, 64); } else if (x > 210 && y > 166) { if (fabsf(car.vx) < 1.5f) { car.reverse = !car.reverse; car.vx = 0; SND(tick, 100, 64); } } else { steerDrag = true; steerA = atan2f(x - 128, 116 - y); } }
    if (!t) steerDrag = false;
    if (dPhase == D_PATROL && dT > 6 && dT - DT <= 6) say("D-pad or wheel steers. R go, L brake", 4, 0);
    float sp = fabsf(car.vx);
    float mu = wet ? .68f : 1, K = car.c->a + car.c->b + .0024f * sp * sp, drg = 0;
    if (steerDrag) { float a = atan2f(x - 128, 116 - y), d = a - steerA; if (d > PI) d -= 2 * PI; if (d < -PI) d += 2 * PI; if ((x - 128) * (x - 128) + (y - 116) * (y - 116) > 150) drg = clampf(d, -.55f, .55f); steerA = a; }
    int dir = ((k & (KEY_RIGHT | KEY_A)) != 0) - ((k & (KEY_LEFT | KEY_Y)) != 0);
    float lock = clampf(14.5f * 7.2f * mu * K / (sp * sp + 1), .2f, 7);      // most lock a held button asks for: what the tyres can use at this speed
    bool go = k & (KEY_R | KEY_UP | KEY_X), br = k & (KEY_L | KEY_DOWN | KEY_B), aeb = false; float soft = 0; if (kd & KEY_SELECT) doRadio(); bendHelp = false;
    if (assist) {
        // Assisted: the driver picks a direction, the car holds the lane and looks after the bends
        if (steerDrag) steerIn = clampf(steerIn + drg / 1.3f, -1, 1); else steerIn += clampf(dir - steerIn, -6 * DT, 6 * DT);
        float e = car.yaw - rlerp(pS, 3) + (sp > 3 ? car.vy / sp : 0), want, rate = 12 * DT;
        float sq = fmaxf(sp, 2); if (!car.reverse && fabsf(e) < 1.1f) {
            float lv = steerIn * clampf(1.2f + sp * .16f, 0, 4.8f); if (fabsf(steerIn) < .05f) lv = clampf(((pLat > .6f ? 1.75f : -1.75f) - pLat) * .6f, -1.3f, 1.3f);   // hands off: settle in the nearest lane
            if (lv * pLat > 0 && fabsf(pLat) > 4.4f) lv *= clampf((7.5f - fabsf(pLat)) / 3.1f, 0, 1);
            float yr = rlerp(pS + sp * .2f, 4) * sp + 2.8f * (clampf(lv / sq, -.35f, .35f) - e), m = 8.6f * mu / sq; want = clampf(14.5f * clampf(yr, -m, m) * K / sq, -7, 7);
        } else want = steerIn * lock;
        car.wheel += clampf(want - car.wheel, -rate, rate); wheelShow = steerIn * 1.3f + car.wheel * .4f;
        static float bendV; static int tick4; if (!(tick4++ & 3)) { bendV = 99 * 99; for (int d = 0; d < 168; d += 12) { float q = 5.6f * mu / (fabsf(rlerp(pS + d, 4)) + .0006f) + 7 * mu * d; if (q < bendV) bendV = q; } bendV = sqrtf(bendV); }   // fastest speed the next bends allow
        if (sp > bendV) { go = false; bendHelp = true; } if (sp > bendV + 1) soft = .36f * mu;     // light enough to leave the tyres grip for turning
        for (int i = 0; i <= NC; i++) { const Car *c = i < NC ? &tr_[i] : &bad_; float q = c->s - pS - 6.5f, cv = sp - c->v; if (c->on && c->dir > 0 && q > -2 && cv > 0 && fabsf(c->lat - pLat) < 1.9f && q < cv * .25f + cv * cv / (12 * mu)) aeb = true; }   // autonomous emergency braking
        static float still; still = sp < .6f ? still + DT : 0; if (!car.reverse && br && !go && still > .6f && kd & (KEY_L | KEY_DOWN | KEY_B)) car.reverse = true;                                                // brake again at a standstill to back up
        if (car.reverse) { if (go && sp < .6f) car.reverse = false; else { bool q = go; go = br; br = q; aeb = false; soft = 0; } }
    } else {
        if (steerDrag) car.wheel += drg;
        else { float rate = (dir * car.wheel < 0 ? 13 : 7.5f) * DT; if (dir) car.wheel += clampf(dir * lock - car.wheel, -rate, rate); else car.wheel -= car.wheel * clampf(sp * .22f, .3f, 4.5f) * DT; } // caster self-centres
        wheelShow = car.wheel;
    }
    if (aeb) { go = false; br = true; }
    car.wheel = clampf(car.wheel, -8.2f, 8.2f);
    float g = (rlerp(pS + 6, 2) - rlerp(pS - 2, 2)) / 8 * cosf(car.yaw - rlerp(pS, 3)); car.grade = g;
    bool grass = fabsf(pLat) > 5.1f; car.mu = (wet ? .68f : 1.f) * (grass ? assist ? .75f : .55f : 1); if (grass) { car.vx -= car.vx * .22f * DT; offRoad += DT; }
    dV0 = car.vx; vehStep(&car, DT / 2, go ? 1 : 0, br ? 1 : soft); vehStep(&car, DT / 2, go ? 1 : 0, br ? 1 : soft); locate(); if (car.yaw > 100) car.yaw = 0;
    if (fabsf(pLat) > 9.2f) { float he = car.yaw - rlerp(pS, 3), im = fabsf(car.vx * sinf(he) + car.vy * cosf(he)); if (im > (assist ? 11 : 6) || !assist && sp > 24 && im > 2.5f) { SND(crash, 127, 64); endDrive(O_CRASH); return; } float push = (pLat > 0 ? 9.1f : -9.1f) - pLat, h = rlerp(pS, 3); car.x += cosf(h) * push; car.z -= sinf(h) * push; car.vx *= .97f; car.vy = 0; car.r *= .5f; if (im > 1.5f && crashT <= 0) { bumps++; crashT = .5f; SND(crash, 90, 64); } }
    if (pS < 1) { car.vx = fmaxf(car.vx, 0); car.z = fmaxf(car.z, 1); } if (pS > (RN - 34) * RS) { endDrive(dPhase == D_TERMINATE ? O_TERMINATED : dPhase == D_PURSUIT ? O_POLAIR : O_LOST); return; }
    camPitch += (-car.ax * .0035f - camPitch) * .12f; camRoll += (car.ay * .0038f - camRoll) * .12f; if (crashT > 0) crashT -= DT; float kmh = sp * 3.6f; if (kmh > topKmh) topKmh = kmh;
    updateTraffic(); if (dOutcome) return; updateOffender(); if (dOutcome) return;
    // ---- incident flow
    float gap = bad_.on ? bad_.s - pS : 999; int lim = limitAt(pS);
    if (dPhase == D_PATROL && gap < 55 && gap > 0) { dPhase = D_FOLLOW; followT = 0; vkg("VKG: Plates match. Lights and siren to stop it."); }
    if (dPhase == D_FOLLOW) { followT += DT; if (lights && gap < 75) { dPhase = D_PURSUIT; purT = 0; say("IT'S FAILED TO STOP - CALL IT IN", 3, 1); } }
    if (dPhase == D_PURSUIT) { purT += DT;
        float r = clampf((kmh / lim - 1) * 48, 0, 45) + (pLat > .4f ? 18 : 0) + (road[pIdx].zone == Z_SCHOOL ? 22 : 0) + (wet ? 8 : 0) + (gap < 9 && sp > 14 ? 16 : 0) + (bad_.lat > 0 ? 8 : 0) + (siren ? 0 : 12) + (called ? 0 : 10); for (int i = 0; i < NC; i++) if (tr_[i].on && fabsf(tr_[i].s - pS) < 60) r += 6;
        risk += (clampf(r, 0, 100) - risk) * .8f * DT; hiT = risk > 68 ? hiT + DT : fmaxf(0, hiT - DT * .5f);
        if (!called && purT > 12 && msgT <= 0) say("CALL THE PURSUIT IN: RADIO", 1.5f, 1); if (!called && purT > 28) { vkg("Supervisor: No call, no pursuit. Terminate."); dPhase = D_TERMINATE; termT = 0; }
        if (called && askT <= 0 && purT > nextAsk) { nextAsk = purT + 26; askT = 8; asks++; vkg("VKG: Speed and conditions? (RADIO)"); } if (askT > 0) askT -= DT;
        if (hiT > 5) { dPhase = D_TERMINATE; termT = 0; vkg("Supervisor: Risk too high. TERMINATE."); }
        if (called && !spikesOK && purT > 50 && road[pIdx].zone >= Z_80) { spikesOK = true; spikeS = bad_.s + 650; vkg("VKG: Road spikes ahead. Hang back."); }
        lostT = gap > 330 ? lostT + DT : 0; if (lostT > 5) { endDrive(O_LOST); return; }
        if (spiked && bad_.v < .3f) { dPhase = D_STOPPED; stopT = 0; say("STOP BEHIND IT. LEAVE A SAFE GAP", 4, 0); } }
    else if (dPhase == D_TERMINATE) { termT += DT; risk *= .995f; if (!lights && !siren && kmh < lim + 6) { hiT -= DT; if (hiT > 3) hiT = 3; if (hiT < 0) { endDrive(O_TERMINATED); return; } } else { hiT = 2; if (termT > 14) { endDrive(O_DISOBEY); return; } if (msgT <= 0) say(lights ? "LIGHTS AND SIREN OFF" : "SLOW TO THE LIMIT", 1, 1); } }
    else if (dPhase == D_STOPPED) { stopT += DT; if (sp < .5f && gap > 0 && gap < 40) { stopGap = gap - 4.8f; endDrive(O_STOPPED); return; } if (stopT > 30) endDrive(O_LOST); }
    // ---- sound
    soundSetFreq(sEng, 8200 + car.rpm * (carSel ? 4.1f : 4.9f)); soundSetVolume(sEng, dT < .9f ? 0 : 26 + car.thr * 40);
    if (dT >= .35f && dT - DT < .35f) SND(start, 90, 64); soundSetVolume(sRoad, clampf(sp * 1.5f, 0, 80)); float sl = fmaxf(car.useF, car.useR); soundSetVolume(sSkid, sp > 4 && !grass ? clampf((sl - .93f) * 260, 0, wet ? 35 : 80) : 0);
    if (siren && sSir < 0) sSir = soundPlaySample(snd_siren, SoundFormat_16Bit, sizeof snd_siren, 22050, 60, 64, true, 0); if (!siren && sSir >= 0) { soundKill(sSir); sSir = -1; }
}

// ---------------------------------------------------------------- drawing
static inline void VI(int x, int y, int z) { glVertex3v16(x, y, -z); }
static void face(u16 c, int x0, int y0, int z0, int x1, int y1, int z1, int x2, int y2, int z2, int x3, int y3, int z3) { glColor(c); VI(x0, y0, z0); VI(x1, y1, z1); VI(x2, y2, z2); VI(x3, y3, z3); }
static u16 dim(u16 c, int k) { return RGB15((c & 31) * k >> 5, (c >> 5 & 31) * k >> 5, (c >> 10 & 31) * k >> 5); }

static void sideText(const char *t, int s, int x, int y, int z, int k, u16 col) { // lettering along the flank, reads correctly from each side
    bind(T_FONT); glColor(col); glBegin(GL_QUADS); int w = tw3(t, 1) * k; z += s < 0 ? w / 2 : -w / 2; for (; *t; t++) { int c = *t - 32, cw = fs_w[c], u = c % 16 * 16, v = c / 16 * 10, z1 = z + (s < 0 ? -cw * k : cw * k);
        if (c) { UV(u, v + 10); VI(x, y, z); UV(u + cw, v + 10); VI(x, y, z1); UV(u + cw, v); VI(x, y + 10 * k, z1); UV(u, v); VI(x, y + 10 * k, z); } z = z1; } glEnd(); }
static void endText(const char *t, int dir, int y, int dy, int z, int dz, int k, u16 col) { // across the bonnet or tail
    bind(T_FONT); glColor(col); glBegin(GL_QUADS); int x = dir * tw3(t, 1) * k / 2; for (; *t; t++) { int c = *t - 32, cw = fs_w[c], u = c % 16 * 16, v = c / 16 * 10, x1 = x - dir * cw * k; if (c) { UV(u, v + 10); VI(x, y, z); UV(u + cw, v + 10); VI(x1, y, z); UV(u + cw, v); VI(x1, y + dy, z + dz); UV(u, v); VI(x, y + dy, z + dz); } x = x1; } glEnd(); }
// Low-poly body from the shape in CarSpec. Local space is 128 units per metre, +z forward.
static void carBody(int type, u16 c, bool pol, bool brake, bool flash) {
    const CarSpec *q_ = &specs[type]; const int w = q_->w, rw = w * 74 / 100, y0 = 38, y1 = q_->y1, y2 = q_->y2, f = q_->f, b = -f, zf = q_->zf, rf = q_->rf, rb = q_->rb, zb = q_->zb, wz = type == 2 ? 180 : 190; bool suv = type == 1, bmw = type < 2;
    const u16 g = RGB15(4, 6, 8), k = RGB15(3, 3, 3), blue = RGB15(4, 8, 24); bind(-1); glBegin(GL_QUADS);
    for (int s = -1; s <= 1; s += 2) {
        face(dim(c, s < 0 ? 28 : 24), s * w, y0, b, s * w, y0, f - 14, s * w, y1 - 8, f - 26, s * w, y1, b + 6);
        face(dim(c, s < 0 ? 27 : 23), s * w, y1, zb, s * w, y1, zf, s * rw, y2, rf, s * rw, y2, rb);                                      // cabin side, then the glass inside it
        int gm = (rf + rb) / 2 + 6, h0 = y1 + 5, h1 = y2 - 9, gx0 = w + 1 - (w - rw) * 5 / (y2 - y1), gx1 = rw + 1 + (w - rw) * 9 / (y2 - y1);
        face(g, s * gx0, h0, gm + 5, s * gx0, h0, zf - 20, s * gx1, h1, rf - 6, s * gx1, h1, gm + 5); face(g, s * gx0, h0, zb + (suv ? 26 : 34), s * gx0, h0, gm - 5, s * gx1, h1, gm - 5, s * gx1, h1, rb + (suv ? 12 : 8));
        face(dim(c, 25), s * w, y1 + 2, zf - 26, s * (w + 22), y1 + 2, zf - 30, s * (w + 22), y1 + 18, zf - 30, s * w, y1 + 18, zf - 26);     // mirror
        for (int q = -1; q <= 1; q += 2) { int z = q * wz + 4, R = suv ? 48 : 43, W = w + 2; face(k, s * W, 0, z - R * 2 / 5, s * W, 0, z + R * 2 / 5, s * W, R, z + R, s * W, R, z - R); face(k, s * W, R, z - R, s * W, R, z + R, s * W, R * 2 - 4, z + R * 3 / 5, s * W, R * 2 - 4, z - R * 3 / 5);
            int r = R * 6 / 10; face(RGB15(18, 18, 19), s * (W + 2), R - r, z, s * (W + 2), R, z + r, s * (W + 2), R + r, z, s * (W + 2), R, z - r); }
        if (pol) for (int i = 0; i < 14; i++) for (int rr = 0; rr < 2; rr++) { int dz = (2 * f - 60) / 14, z = b + 24 + i * dz, y = y1 - 30 + rr * 11; if ((i + rr) & 1) face(blue, s * (w + 1), y, z, s * (w + 1), y, z + dz, s * (w + 1), y + 11, z + dz, s * (w + 1), y + 11, z); } }
    face(dim(c, 31), -w, y1 - 8, f - 26, w, y1 - 8, f - 26, w, y1 + 3, zf, -w, y1 + 3, zf); face(dim(c, 30), -w, y1, b + 6, w, y1, b + 6, w, y1 + 2, zb, -w, y1 + 2, zb); face(c, -rw, y2, rf, rw, y2, rf, rw, y2, rb, -rw, y2, rb);
    face(RGB15(6, 9, 11), -w + 8, y1 + 4, zf, w - 8, y1 + 4, zf, rw - 3, y2, rf, -rw + 3, y2, rf); face(RGB15(5, 7, 9), -w + 10, y1 + 4, zb, w - 10, y1 + 4, zb, rw - 4, y2, rb, -rw + 4, y2, rb);
    face(dim(c, 23), -w, y0, b, w, y0, b, w, y1, b + 6, -w, y1, b + 6); face(dim(c, 27), -w, y0, f - 14, w, y0, f - 14, w, y1 - 8, f - 26, -w, y1 - 8, f - 26); face(k, -w, 8, b + 20, w, 8, b + 20, w, y0, b, -w, y0, b); face(k, -w, 14, f - 20, w, 14, f - 20, w, y0, f - 14, -w, y0, f - 14); face(RGB15(1, 1, 2), -w, 3, b + 30, w, 3, b + 30, w, 3, f - 20, -w, 3, f - 20);
    int ty = y1 - 30; u16 tl = brake ? RGB15(31, 6, 4) : RGB15(17, 2, 2), hl = RGB15(30, 31, 31);
    for (int s = -1; s <= 1; s += 2) { int a = s * (w - 2), m = s * (type == 2 ? 40 : 58), n = s * 60; face(tl, a, ty, b - 1, m, ty + 4, b - 1, m, ty + 17, b, a, ty + 19, b); face(hl, s * (w - 3), y1 - 34, f - 14, n, y1 - 36, f - 13, n, y1 - 24, f - 18, s * (w - 3), y1 - 20, f - 19); }
    face(RGB15(28, 28, 27), -26, y0 + 18, b - 2, 26, y0 + 18, b - 2, 26, y0 + 30, b - 1, -26, y0 + 30, b - 1); face(k, -70, y0 + 2, f - 11, 70, y0 + 2, f - 11, 62, y0 + 20, f - 13, -62, y0 + 20, f - 13);
    if (bmw) for (int s = -1; s <= 1; s += 2) { int gh = suv ? 40 : 30, yb = y1 - 14 - gh; face(RGB15(20, 20, 21), s * 3, yb, f - 9, s * 43, yb + 2, f - 9, s * 41, yb + gh, f - 18, s * 3, yb + gh, f - 18); face(k, s * 6, yb + 3, f - 7, s * 39, yb + 5, f - 7, s * 38, yb + gh - 3, f - 16, s * 6, yb + gh - 3, f - 16); } // twin-kidney grille
    else { face(RGB15(20, 20, 21), -56, y1 - 46, f - 9, 56, y1 - 46, f - 9, 40, y1 - 14, f - 18, -40, y1 - 14, f - 18); face(k, -51, y1 - 43, f - 7, 51, y1 - 43, f - 7, 37, y1 - 17, f - 16, -37, y1 - 17, f - 16); }
    if (pol) { bool a = frames & 8; int lz = (rf + rb) / 2 + 12; for (int i = 0; i < 8; i++) if (i & 1) { int x = -w + 8 + i * (w - 8) / 4; face(blue, x, y1 - 11, b + 4, x + (w - 8) / 4, y1 - 11, b + 4, x + (w - 8) / 4, y1 - 2, b + 5, x, y1 - 2, b + 5); }
        for (int s = -1; s <= 1; s += 2) { bool on = flash && (s < 0) == a; u16 q = s < 0 ? (on ? RGB15(31, 6, 5) : RGB15(19, 3, 3)) : (on ? RGB15(9, 15, 31) : RGB15(3, 6, 19)); int x0 = s < 0 ? -78 : 8, x1 = s < 0 ? -8 : 78, h0 = y2 + 3, h1 = y2 + 17; // blue over the kerb side, red over the driver when seen from behind
            face(q, x0, h0, lz + 15, x1, h0, lz + 15, x1, h1, lz + 12, x0, h1, lz + 12); face(q, x0, h0, lz - 15, x1, h0, lz - 15, x1, h1, lz - 12, x0, h1, lz - 12); face(dim(q, 28), x0, h1, lz + 12, x1, h1, lz + 12, x1, h1, lz - 12, x0, h1, lz - 12); face(dim(q, 24), s * 78, h0, lz + 15, s * 78, h0, lz - 15, s * 78, h1, lz - 12, s * 78, h1, lz + 12); }
        face(RGB15(29, 29, 29), -8, y2 + 3, lz - 16, 8, y2 + 3, lz - 16, 8, y2 + 18, lz - 13, -8, y2 + 18, lz - 13); }
    glEnd();
    if (pol) { u16 nb = RGB15(3, 6, 20); for (int s = -1; s <= 1; s += 2) { sideText("POLICE", s, s * (w + 1), y1 - 57, -4, 2, nb); if (bmw) sideText("HIGHWAY PATROL", s, s * (w + 1), y1 - 41, 0, 1, RGB15(20, 4, 4)); }
        endText("POLICE", 1, y1 - 3, 6, f - 74, -70 * 100 / 100, 3, nb); endText("POLICE", -1, y0 + 34, 20, b - 3, 2, 2, nb); if (bmw) endText("HIGHWAY PATROL", -1, y1 - 44 + 30, 10, b, 5, 1, RGB15(20, 4, 4)); } }
static const u16 paint[6] = { RGB15(29, 29, 29), RGB15(20, 5, 4), RGB15(15, 17, 19), RGB15(5, 9, 18), RGB15(5, 5, 6), RGB15(22, 20, 13) };
static u16 haze(int r, int g, int b, int d) { int t = d * 26 / VIEW, hr = wet ? 19 : 20, hg = wet ? 21 : 25, hb = wet ? 23 : 30; return RGB15((r * (32 - t) + hr * t) >> 5, (g * (32 - t) + hg * t) >> 5, (b * (32 - t) + hb * t) >> 5); }
static void drawPick(void) { // car selection turntable
    glClearColor(3, 4, 7, 31); curTex = -2; const CarSpec *c = &specs[carSel]; glMatrixMode(GL_PROJECTION); glLoadIdentity(); gluPerspective(38, 256.f / 192, .06f, 2); glMatrixMode(GL_MODELVIEW); glLoadIdentity(); glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE);
    glTranslatef(0, -.012f, -.27f); glRotatef32i(degreesToAngle(14), inttof32(1), 0, 0); glRotatef32i((int)(swayT * 3400), 0, inttof32(1), 0);
    bind(-1); glBegin(GL_QUADS); glColor(RGB15(7, 8, 10)); VI(-420, 0, -420); VI(420, 0, -420); VI(420, 0, 420); VI(-420, 0, 420); glEnd(); carBody(carSel, RGB15(30, 30, 31), true, false, true);
    begin2D(); ctext3(8, c->name, CW, 2); ctext3(30, c->role, CY, 1); panel(0, 170, 256, 188, 22, RGB15(1, 2, 5)); ctext3(174, c->spec, RGB15(24, 25, 26), 1); }
static void drawPickBottom(void) { memcpy(fb, s_bench, sizeof fb); ctext(128, 4, "CHOOSE YOUR CAR", C_AMBER, false);
    for (int i = 0; i < 3; i++) button(20, 20 + i * 29, 236, 46 + i * 29, specs[i].name, i == carSel ? C_BLUE : C_DARK, true);
    text(20, 112, "DRIVING", C_GREY, false); button(76, 108, 156, 128, "ASSISTED", assist ? C_BLUE : C_DARK, false); button(156, 108, 236, 128, "SIMULATOR", assist ? C_DARK : C_BLUE, false);
    ctext(128, 132, assist ? "Holds the lane, helps with bends" : "No help: you control everything", C_GREY, false);
    button(20, 152, 120, 184, "BACK", C_DARK, true); button(128, 152, 236, 184, "DRIVE", C_DGREEN, true); }
static void drawWorld(void) {
    float ys = sinf(car.yaw), yc = cosf(car.yaw), ex = car.x + yc * .36f, ez = car.z - ys * .36f; float roadY = rlerp(pS, 2); s32 ox = ex * SU, oz = ez * SU; int oy = roadY * SU + specs[carSel].eye;
    camP2 += (atanf(car.grade) - camP2) * .1f; glMatrixMode(GL_PROJECTION); glLoadIdentity(); gluPerspective(50, 256.f / 192, .014f, 7.9f); glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glRotatef32i((int)(camRoll * 5215), 0, 0, inttof32(1)); glRotatef32i((int)((camPitch - camP2 + .02f + (crashT > 0 ? sinf(crashT * 60) * crashT * .04f : 0)) * 5215), inttof32(1), 0, 0);
    bind(-1); glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE); glBegin(GL_QUADS); u16 hz = wet ? RGB15(19, 21, 23) : RGB15(20, 25, 30), up = wet ? RGB15(12, 14, 17) : RGB15(8, 16, 28); glColor(hz); VI(-30000, 0, 31500); VI(30000, 0, 31500); glColor(up); VI(30000, 15000, 31500); VI(-30000, 15000, 31500); glEnd();
    glRotatef32i((int)(car.yaw * 5215), 0, inttof32(1), 0);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE); bind(-1); static struct { int x, y, z, rx, rz; } P[VIEW + 3]; int i0 = pIdx > 1 ? pIdx - 2 : 0, n = VIEW + 3; if (i0 + n > RN) n = RN - i0;
    for (int i = 0; i < n; i++) { const Node *q = &road[i0 + i]; P[i].x = q->x - ox; P[i].y = q->y - oy; P[i].z = q->z - oz; P[i].rx = q->rx; P[i].rz = q->rz; }
#define RP(i, lat, h) VI(P[i].x + (P[i].rx * (lat) >> 12), P[i].y + (h), P[i].z + (P[i].rz * (lat) >> 12))
#define STRIP(a, b, h, c0, c1) do { glColor(c0); RP(i, a, h); RP(i, b, h); glColor(c1); RP(i + 1, b, h); RP(i + 1, a, h); } while (0)
    glBegin(GL_QUADS); // ground, tarmac, paint
    for (int i = n - 2; i >= 0; i--) { int id = i0 + i, z = road[id].zone, d = i; int e = (id & 1) * 1; int gr = z == Z_110 ? 17 : 12, gg = z == Z_110 ? 17 : 17, gb = 7; u16 c0 = haze(gr - e, gg - e, gb, d), c1 = haze(gr - e, gg - e, gb, d + 1);
        STRIP(-90 * SU, -5 * SU, -14, c0, c1); STRIP(5 * SU, 90 * SU, -14, c0, c1); int a = wet ? 7 : 11; c0 = haze(a, a, a + 1, d); c1 = haze(a, a, a + 1, d + 1); STRIP(-5 * SU, 5 * SU, -6, c0, c1); }
    for (int i = n - 2; i >= 0; i--) { int id = i0 + i, z = road[id].zone; u16 w = haze(27, 27, 26, i); STRIP(-456, -442, i > 14 ? 6 : 0, w, w); STRIP(442, 456, i > 14 ? 6 : 0, w, w); if (id & 1 || fabsf(road[id].k) > .007f) STRIP(-8, 8, i > 14 ? 6 : 0, w, w); if (z == Z_SCHOOL && (id & 7) == 4) { u16 y = haze(19, 7, 6, i); STRIP(-380, -70, 1, y, y); } }
    if (spikesOK && !spiked) { int i = (int)(spikeS / RS) - i0; if (i >= 0 && i < n - 1) STRIP(-440, 100, 8, RGB15(28, 26, 4), RGB15(6, 6, 6)); }
    glEnd();
    // roadside
    for (int i = n - 2; i >= 1; i--) { const Node *q = &road[i0 + i]; int o = q->obj, sh = 30 - i * 14 / VIEW;
        if (o & 3) { bind(T_TREE); glColor(RGB15(sh, sh, sh)); glBegin(GL_QUADS); for (int s = 0; s < 2; s++) if (o & (1 << s)) { int l = (s ? 1 : -1) * (12 + (i0 + i) * 7 % 9) * SU, w = 3 * SU, h = (6 + (i0 + i) * 5 % 3) * SU, cx = P[i].x + (P[i].rx * l >> 12), cz = P[i].z + (P[i].rz * l >> 12), dx = yc * w, dz = -ys * w; UV(0, 64); VI(cx - dx, P[i].y - 16, cz - dz); UV(64, 64); VI(cx + dx, P[i].y - 16, cz + dz); UV(64, 0); VI(cx + dx, P[i].y + h, cz + dz); UV(0, 0); VI(cx - dx, P[i].y + h, cz - dz); } glEnd(); }
        if (o & 12) { bind(-1); glBegin(GL_QUADS); for (int s = 0; s < 2; s++) if (o & (4 << s)) { int g = s ? 1 : -1, a = g * 13 * SU, b = g * 21 * SU, h = (i0 + i) % 5 == 0 ? 6 * SU : 7 * SU / 2, t = (i0 + i) % 4; int r = 20 + t, gg = 15 + t * 2, bb = 12 + t * 2;
                glColor(haze(r - 4, gg - 4, bb - 3, i)); RP(i, a, -16); RP(i, b, -16); RP(i, b, h); RP(i, a, h); glColor(haze(r, gg, bb, i)); RP(i, a, -16); RP(i + 1, a, -16); RP(i + 1, a, h); RP(i, a, h);
                glColor(haze(5, 7, 10, i)); for (int k = 0; k < 2; k++) { int y = k ? h * 5 / 8 : SU / 2; if (k && h < 5 * SU) break; RP(i, a + g * SU * 2, y); RP(i, a + g * SU * 6, y); RP(i, a + g * SU * 6, y + SU); RP(i, a + g * SU * 2, y + SU); }
                glColor(haze(13, 7, 6, i)); RP(i, a - g * 40, h); RP(i, b, h); RP(i + 1, b, h + SU); RP(i + 1, a - g * 40, h + SU); } glEnd(); }
        if (o & 32) { bind(-1); glBegin(GL_QUADS); glColor(haze(12, 10, 8, i)); int l = -9 * SU; RP(i, l - 14, 0); RP(i, l + 14, 0); RP(i, l + 14, 7 * SU); RP(i, l - 14, 7 * SU); RP(i, l - 110, 6 * SU); RP(i, l + 110, 6 * SU); RP(i, l + 110, 6 * SU + 16); RP(i, l - 110, 6 * SU + 16); glEnd(); }
        if (o & 16) { bind(-1); glBegin(GL_QUADS); int l = -7 * SU; glColor(RGB15(14, 14, 14)); RP(i, l - 5, 0); RP(i, l + 5, 0); RP(i, l + 5, 230); RP(i, l - 5, 230); glColor(RGB15(27, 4, 3)); RP(i, l - 62, 230); RP(i, l + 62, 230); RP(i, l + 62, 370); RP(i, l - 62, 370); glColor(RGB15(30, 30, 30)); for (int k = 0; k < 1; k++) { int e = -4; VI(P[i].x + (P[i].rx * (l - 50) >> 12) - (int)(ys * -e), P[i].y + 242, P[i].z + (P[i].rz * (l - 50) >> 12) - 6); VI(P[i].x + (P[i].rx * (l + 50) >> 12), P[i].y + 242, P[i].z + (P[i].rz * (l + 50) >> 12) - 6); VI(P[i].x + (P[i].rx * (l + 50) >> 12), P[i].y + 358, P[i].z + (P[i].rz * (l + 50) >> 12) - 6); VI(P[i].x + (P[i].rx * (l - 50) >> 12), P[i].y + 358, P[i].z + (P[i].rz * (l - 50) >> 12) - 6); } glEnd();
            char b[4]; snprintf(b, 4, "%d", limitOf[q->zone]); bind(T_FONT); glColor(RGB15(1, 1, 1)); int w = tw3(b, 1), u0 = l - w * 3; glBegin(GL_QUADS); for (char *s = b; *s; s++) { int c = *s - 32, cw = fs_w[c], u = c % 16 * 16, v = c / 16 * 10, u1 = u0 + cw * 6;
#define SV(L, H) VI(P[i].x + (P[i].rx * (L) >> 12), P[i].y + (H), P[i].z + (P[i].rz * (L) >> 12) - 12)
                UV(u, v + 10); SV(u0, 262); UV(u + cw, v + 10); SV(u1, 262); UV(u + cw, v); SV(u1, 340); UV(u, v); SV(u0, 340); u0 = u1; } glEnd(); } }
    for (int i = 0; i <= NC; i++) { Car *c = i < NC ? &tr_[i] : &bad_; if (!c->on || c->s < pS - 20 || c->s > pS + 215) continue; float h = rlerp(c->s, 3) + (c->dir < 0 ? PI : 0), ch = cosf(rlerp(c->s, 3)), sh = sinf(rlerp(c->s, 3)); glPushMatrix();
        glTranslatef32((int)((rlerp(c->s, 0) + ch * c->lat) * SU) - ox, (int)(rlerp(c->s, 2) * SU) - oy, -((int)((rlerp(c->s, 1) - sh * c->lat) * SU) - oz)); glRotatef32i((int)(-h * 5215), 0, inttof32(1), 0); carBody(c->kind ? 2 : c->col == 2 || c->col == 5 ? 1 : 2, paint[c->col], false, c->kind ? spiked : c->v < limitAt(c->s) / 3.6f * .8f, false); glPopMatrix(1); }
}
static void drawCockpit(void) {
    char b[48]; begin2D(); glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE); int j = (int)(camPitch * 300);
    // bonnet, seen from the right-hand seat
    bind(-1); z2d += 4; glBegin(GL_QUADS); glColor(RGB15(27, 27, 28)); V2(-6, 136 + j); V2(150, 136 + j); glColor(RGB15(20, 21, 22)); V2(120, 121 + j); V2(16, 121 + j); glEnd(); if (lights) { bool a = frames & 8; glPolyFmt(POLY_ALPHA(7) | POLY_ID(9) | POLY_CULL_NONE); quad2(-1, a ? 0 : 70, 122 + j, a ? 70 : 140, 136 + j, 0, 0, 0, 0, a ? RGB15(4, 10, 31) : RGB15(31, 4, 3)); glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE); }
    if (wet) { glPolyFmt(POLY_ALPHA(9) | POLY_ID(11) | POLY_CULL_NONE); for (int i = 0; i < 14; i++) { int x = (i * 71 + frames * 3) % 256, y = (i * 47 + frames * (5 + i % 4)) % 125; quad2(-1, x, y, x + .8f, y + 6, 0, 0, 0, 0, RGB15(26, 28, 31)); } glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE); float a = sinf(dT * 3.2f) * 1.15f; bind(-1); glColor(RGB15(2, 2, 2)); z2d += 4; glBegin(GL_QUADS); float s = sinf(a), c = cosf(a); V2(90 - c * 1.6f, 132 - s); V2(90 + c * 1.6f, 132 + s); V2(90 + s * 100 + c, 132 - c * 100 + s); V2(90 + s * 100 - c, 132 - c * 100 - s); glEnd(); }
    quad2(T_G17, 0, 88, 256, 216, 0, 0, 256, 128, RGB15(31, 31, 31)); // cockpit shares the weapon texture slot
    snprintf(b, sizeof b, "%d", (int)(fabsf(car.vx) * 3.6f)); text3(118 - tw3(b, 2), 139, b, CW, 2); text3(120, 147, "km/h", RGB15(18, 20, 22), 1); const char *gr = car.reverse ? "R" : "D"; snprintf(b, sizeof b, "%s%d", gr, car.reverse ? 1 : car.gear + 1); text3(150, 138, b, CY, 1);
    float rp = clampf(car.rpm / car.c->redline, 0, 1); quad2(-1, 88, 158, 168, 160, 0, 0, 0, 0, RGB15(5, 6, 8)); quad2(-1, 88, 158, 88 + 80 * rp, 160, 0, 0, 0, 0, car.rpm > car.c->redline * .88f ? CR : RGB15(10, 22, 30)); if (car.absOn) text3(88, 138, "ABS", CY, 1); if (car.escOn || car.tcOn) text3(150, 147, "ESC", (frames & 4) ? CY : CR, 1);
    // MDT screen
    int lim = limitAt(pS); snprintf(b, sizeof b, "ZONE %d", lim); text3(8, 134, b, fabsf(car.vx) * 3.6f > lim + 3 ? CR : CG, 1); if (bad_.on && dPhase >= D_FOLLOW) { snprintf(b, sizeof b, "GAP %dm", (int)(bad_.s - pS)); text3(8, 145, b, CW, 1); } else text3(8, 145, "PATROL", CW, 1); snprintf(b, sizeof b, "%s", wet ? "WET" : "DRY"); text3(8, 155, b, RGB15(16, 20, 24), 1);
    static const char *pn[] = { "ON PATROL", "FOLLOW THE VEHICLE", "PURSUIT", "TERMINATE", "VEHICLE STOPPED" }; panel(0, 0, 256, 13, 18, RGB15(1, 2, 4)); text3(4, 1, pn[dPhase], dPhase == D_TERMINATE ? CR : CW, 1); snprintf(b, sizeof b, "%d:%02d", (int)dT / 60, (int)dT % 60); text3(252 - tw3(b, 1), 1, b, CY, 1);
    if (msgT > 0) { int w = tw3(msg, 1) / 2 + 5; panel(128 - w, 16, 128 + w, 31, 24, msgCol == 1 ? RGB15(14, 1, 1) : msgCol == 2 ? RGB15(1, 8, 4) : RGB15(2, 3, 8)); ctext3(18, msg, CW, 1); }
    if (paused) { panel(50, 60, 206, 96, 28, RGB15(1, 2, 4)); ctext3(72, "PAUSED", CW, 1); }
}
ITCM_CODE ARM_CODE static void wheelBlit(float a) { int s = sinf(a) * 4096, c = cosf(a) * 4096; for (int y = -64; y < 64; y++) { u8 *d = fb + (116 + y) * 256 + 64; int u = (-64 * c + y * s) + (64 << 12), v = (64 * s + y * c) + (64 << 12); for (int x = 0; x < 128; x++, u += c, v -= s) { unsigned U = u >> 12, V_ = v >> 12; if (U < 128 && V_ < 128) { u8 p = s_wheel[V_ * 128 + U]; if (p) d[x] = p; } } } }
static void drawDriveBottom(void) {
    memcpy(fb, s_bench, sizeof fb); wheelBlit(wheelShow); bool bl = frames & 16;
    button(4, 4, 62, 31, "LIGHTS", lights ? (bl ? C_BLUE : C_RED) : C_DARK, false); button(4, 34, 62, 61, "SIREN", siren ? C_BLUE : C_DARK, false); button(194, 4, 252, 31, "RADIO", askT > 0 || (dPhase == D_PURSUIT && !called) ? (bl ? C_DGREEN : C_GREEN) : C_DARK, false); button(194, 34, 252, 61, "END IT", dPhase == D_PURSUIT ? C_DRED : C_DARK, false);
    button(4, 168, 46, 188, car.esc ? "ESC ON" : "ESC OFF", car.esc ? C_NAVYL : C_DRED, false); button(210, 168, 252, 188, car.reverse ? "REV" : "DRIVE", C_NAVYL, false);
    ctext(128, 4, "RISK", C_GREY, false);
    const char *o = dPhase == D_PATROL ? "Find the white sedan" : dPhase == D_FOLLOW ? "Tap LIGHTS" : dPhase == D_STOPPED ? "Stop behind it" : dPhase == D_TERMINATE ? (lights ? "Tap LIGHTS off" : "Slow to the limit") : !called ? "Tap RADIO: call it in" : askT > 0 ? "Tap RADIO: answer" : risk > 60 ? "Risk high: ease off" : spikesOK ? "Hang back: spikes" : bendHelp ? "Slowing for bend" : "Follow, stay safe"; ctext(128, 34, o, C_AMBER, false); rect(72, 18, 184, 28, C_BLACK); int w = (int)(risk * 1.1f); rect(73, 19, 73 + w, 27, risk > 68 ? C_RED : risk > 45 ? C_AMBER : C_GREEN); rect(73 + 75, 17, 74 + 75, 29, C_WHITE);
    int gh = car.thr * 60, bh = car.brk * 60; rect(222, 90, 234, 152, C_BLACK); rect(223, 151 - gh, 233, 151, C_GREEN); rect(22, 90, 34, 152, C_BLACK); rect(23, 151 - bh, 33, 151, C_RED); ctext(228, 153, "GO", C_GREY, false); ctext(28, 153, "STOP", C_GREY, false); }
