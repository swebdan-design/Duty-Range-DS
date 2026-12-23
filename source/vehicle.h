// Vehicle dynamics for the patrol car: bicycle model with load transfer, combined-slip tyres, diesel torque curve,
// torque converter, 8-speed auto, all-wheel drive, ABS, traction control and stability control. SI units. Pure C, host-testable.
#pragma once
#include <math.h>
#include <stdbool.h>
// Mass includes crew and police equipment. Power and torque follow published figures for each model; the curves between are modelled.
typedef struct {
    const char *name, *role, *spec; float m, iz, a, b, h, rw, fd, fSplit, grip, cda; float redline, vmax, upK, dnK; short tq[14]; // torque every 500 rpm from 500
    short w, y1, y2, f, zf, rf, rb, zb, eye;       // body shape in 1/128 m: half width, belt, roof, half length, windscreen base/top, rear glass top/base, eye height
} CarSpec;
static const CarSpec specs[3] = {
    { "BMW 530d", "Highway Patrol sedan", "3.0 turbo diesel  195 kW  620 Nm  AWD", 2060, 3500, 1.46f, 1.51f, .54f, .335f, 2.65f, .38f, 1.f, .39f, 4900, 69.4f, 2650, 1350,
      { 160, 330, 560, 620, 620, 610, 560, 465, 385, 0 }, 118, 108, 186, 316, 118, 14, -138, -218, 156 },
    { "BMW X5 xDrive40i", "Highway Patrol SUV", "3.0 turbo petrol  280 kW  540 Nm  AWD", 2480, 4700, 1.47f, 1.505f, .68f, .37f, 3.39f, .40f, .95f, .52f, 6700, 67.5f, 4400, 2100,
      { 150, 280, 460, 540, 540, 540, 540, 540, 540, 535, 510, 450, 385, 0 }, 128, 132, 222, 315, 112, 20, -230, -296, 190 },
    { "Hyundai Sonata", "General duties sedan", "2.0 turbo petrol  180 kW  353 Nm  FWD", 1790, 3050, 1.20f, 1.605f, .54f, .33f, 3.2f, 1.f, .93f, .40f, 6500, 66.f, 4300, 2100,
      { 110, 200, 330, 353, 353, 353, 353, 353, 340, 330, 310, 285, 250, 0 }, 119, 110, 188, 310, 124, 22, -134, -214, 156 },
};
#define G_ 9.81f
typedef struct {
    const CarSpec *c; float x, z, yaw, vx, vy, r, steer, wheel;          // steering-wheel angle in rad, + is right
    float thr, brk, rpm, shiftT, ax, ay, mu, grade;
    float useF, useR;                                   // share of available grip in use, front and rear
    int gear; bool reverse, esc, absOn, escOn, tcOn; float absPh; float in, holdT; bool drift; // in: smoothed steering request of the arcade model
} Vehicle;
static const float gearR[8] = { 5.0f, 3.2f, 2.143f, 1.72f, 1.314f, 1.f, .822f, .64f };
static float vclamp(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float engTorque(const CarSpec *c, float rpm) {
    const short *t = c->tq;
    float f = (rpm - 500) / 500; if (f < 0) f = 0; if (f >= 13) return 0; int i = (int)f; f -= i; return t[i] + (t[i + 1] - t[i]) * f;
}
static float tyre(float alpha) { return sinf(1.45f * atanf(11.5f * alpha)); } // simplified Pacejka, normalised
static void vehInit(Vehicle *v, int which) { *v = (Vehicle){ 0 }; v->c = &specs[which]; v->rpm = 750; v->mu = 1.f; v->esc = true; }
static void vehStep(Vehicle *v, float dt, float thr, float brk) {
    const CarSpec *c_ = v->c; const float L_ = c_->a + c_->b;
    // pedals have travel: they are not switches
    v->thr += vclamp(thr - v->thr, -6 * dt, 2.6f * dt); v->brk += vclamp(brk - v->brk, -8 * dt, 3.4f * dt);
    float sp = fabsf(v->vx), dir = v->vx >= 0 ? 1 : -1;
    v->steer = vclamp(v->wheel / 14.5f, -.6f, .6f);
    // engine, converter, gearbox
    float ratio = (v->reverse ? 3.7f : gearR[v->gear]) * c_->fd, wrpm = sp / c_->rw * ratio * 9.549f;
    float stall = 800 + v->thr * 1500, tr = 1; if (wrpm < stall) { tr = 1 + .75f * (1 - wrpm / stall); }
    float want = wrpm > stall ? wrpm : stall; v->rpm += (want - v->rpm) * vclamp(dt * 9, 0, 1);
    if (v->shiftT > 0) v->shiftT -= dt;
    else if (!v->reverse) {
        float up = 1650 + v->thr * c_->upK, dn = 1000 + v->thr * c_->dnK;
        if (v->gear < 7 && wrpm > up) { v->gear++; v->shiftT = .22f; }
        else if (v->gear > 0 && wrpm < dn && wrpm * gearR[v->gear - 1] / gearR[v->gear] < up - 250) { v->gear--; v->shiftT = .16f; }
    } else v->gear = 0;
    float drive = engTorque(c_, v->rpm) * v->thr * tr * ratio * .90f / c_->rw * (v->shiftT > 0 ? .35f : 1); if (v->rpm > c_->redline || sp > (v->reverse ? 8 : c_->vmax)) drive = 0;   // rev and road-speed limiters
    if (v->thr < .05f && sp > 2) drive = -260 - 26 * ratio;                      // engine braking
    if (v->thr < .05f && sp < 1.8f && v->brk < .05f) drive = 900;              // creep
    if (v->reverse) drive = -drive;
    // axle loads with longitudinal transfer
    float W = c_->m * G_, Fzf = W * c_->b / L_ - c_->m * v->ax * c_->h / L_, Fzr = W - Fzf; Fzf = vclamp(Fzf, 1500, W); Fzr = vclamp(Fzr, 1200, W);
    float mu = v->mu * c_->grip, capF = mu * Fzf, capR = mu * Fzr;
    // longitudinal demand: per drivetrain, brakes 64/36
    float Fxf = drive * c_->fSplit, Fxr = drive * (1 - c_->fSplit); v->tcOn = false;
    if (v->esc) { if (fabsf(Fxf) > capF * .88f) { Fxf = copysignf(capF * .88f, Fxf); v->tcOn = true; } if (fabsf(Fxr) > capR * .85f) { Fxr = copysignf(capR * .85f, Fxr); v->tcOn = true; } }
    float B = v->brk * c_->m * G_ * 1.25f; float bf = B * .64f, br = B * .36f; v->absOn = false; v->absPh += dt * 14; if (v->absPh > 1) v->absPh -= 1;
    float cyc = .93f + .05f * (v->absPh < .5f);                                  // ABS hunts just below lock-up
    if (sp > 1.5f) { if (bf > capF * cyc) { bf = capF * cyc; v->absOn = true; } if (br > capR * cyc) { br = capR * cyc; v->absOn = true; } }
    if (sp < .4f && v->brk > .1f) { v->vx = v->vy = v->r = 0; v->ax = v->ay = 0; v->useF = v->useR = 0; return; }
    Fxf -= dir * bf; Fxr -= dir * br;
    // lateral: slip angles, then friction ellipse
    float vxs = sp > 3 ? sp : 3, af = v->steer * dir - atan2f(v->vy + c_->a * v->r, vxs), ar = -atan2f(v->vy - c_->b * v->r, vxs);
    float lonF = vclamp(Fxf / capF, -1, 1), lonR = vclamp(Fxr / capR, -1, 1), sF = sqrtf(1.02f - lonF * lonF), sR = sqrtf(1.02f - lonR * lonR);
    float tf = tyre(af), tR = tyre(ar * 1.12f), Fyf = capF * tf * sF, Fyr = capR * 1.04f * tR * sR;
    v->useF = sqrtf(tf * tf + lonF * lonF); v->useR = sqrtf(tR * tR + lonR * lonR); if (fabsf(af) < .02f) v->useF *= .7f;
    // stability control: brake individual wheels towards the yaw rate the driver is asking for
    float Mz = 0; v->escOn = false;
    if (v->esc && sp > 7) { float rr = v->vx * v->steer / (L_ + .0024f * sp * sp), lim = .92f * mu * G_ / sp; rr = vclamp(rr, -lim, lim); float e = rr - v->r, beta = atan2f(v->vy, sp);
        if (fabsf(e) > .06f || fabsf(beta) > .09f) { v->escOn = true; Mz = vclamp(e * 52000 + beta * 30000, -11500, 11500); Fxr -= dir * fabsf(Mz) * .16f; } }
    float drag = c_->cda * sp * v->vx * 1.05f + dir * (sp > .2f ? .013f * W : 0), c = cosf(v->steer), s = sinf(v->steer);
    float ax = (Fxf * c - Fyf * s + Fxr - drag) / c_->m - G_ * v->grade, ay = (Fyf * c + Fxf * s + Fyr) / c_->m;
    if (sp < 3) { // low speed: roll geometrically instead of on slip angles, which blow up near zero
        v->vx += ax * dt; float r = v->vx * tanf(v->steer) / L_, k = vclamp(dt * 12, 0, 1); v->r += (r - v->r) * k; v->vy += (v->r * c_->b - v->vy) * k; ay = v->vx * v->r;
    } else { v->vx += (ax + v->vy * v->r) * dt; v->vy += (ay - v->vx * v->r) * dt; v->r += (c_->a * (Fyf * c + Fxf * s) - c_->b * Fyr + Mz) / c_->iz * dt; }
    v->ax += (ax - v->ax) * vclamp(dt * 10, 0, 1); v->ay += (ay - v->ay) * vclamp(dt * 10, 0, 1);  // body takes time to load the tyres
    v->yaw += v->r * dt; float sn = sinf(v->yaw), cs = cosf(v->yaw); v->x += (v->vx * sn + v->vy * cs) * dt; v->z += (v->vx * cs - v->vy * sn) * dt;
}
// Arcade model: the car goes where it is pointed. Yaw rate follows the steering directly, sideways speed bleeds off, gas and brake together in a bend starts a drift.
// in: steering -1..1, roadK: curvature under the car, e: heading error to the road. The road pulls gently on the nose so a D-pad is enough.
static const struct { float acc, vmax, grip; } arc[3] = { { 9.2f, 69, 1 }, { 9.6f, 66, .92f }, { 8.2f, 65, 1.04f } };
#ifndef SIDE
#define SIDE 6.f    // fastest sideways move in a held turn, m/s
#define RA .24f    // seconds to turn the wheel, and how much that grows with speed
#define RB .001f
#define SLOW .25f  // how quickly a held button goes from a nudge to full lock
#define BACK 7.f    // how eagerly the nose straightens when you let go
#endif
static void arcStep(Vehicle *v, float dt, bool go, bool br, float in, float roadK, float e) {
    const int w_ = v->c - specs; float sp = fabsf(v->vx), rate = in == 0 || in * v->in < 0 ? 9 : 1 / (RA + RB * sp), vx0 = v->vx; bool both = go && br; if (fabsf(in) > .995f && in * v->in > 0 && fabsf(v->in) > .4f && sp > 9 && !both) rate *= SLOW; if (in != 0 && fabsf(in) <= .995f) rate = 9;   // a tap nudges, a held button builds to full lock (the stylus is already proportional, so it answers at once)
    v->in += vclamp(in - v->in, -rate * dt, rate * dt);
    float hold = .5f + .5f * v->mu, grip = 22 * hold * arc[w_].grip, a = 0;                                                       // rain costs a little, not the car
    if (v->reverse && go && v->vx > -.5f) v->reverse = false;
    if (!v->drift) v->drift = both && !v->reverse && fabsf(v->in) > .35f && sp > 13; else if (fabsf(v->in) < .15f || sp < 9 || !go) v->drift = false;
    // steering
    float w = fminf(fminf(sp / 5.5f, 1.05f), grip / (sp + .1f)); if (v->drift) w *= 1.45f; float want = v->in * w * (v->vx < 0 ? -1 : 1);
    if (v->vx > 3 && fabsf(e) < 1.f) {
        float far = fminf(SIDE / (sp + .1f), .3f) * fabsf(v->in) + .001f, fade = vclamp((sp - 5) / 5, 0, 1), lim_ = fminf(1.4f, grip / sp); if (v->drift) far = .55f * fabsf(v->in); if (v->in * e > 0) want *= 1 - fade * vclamp(fabsf(e) / far, 0, 1);   // the faster you go, the less the nose may swing off the road
        want += roadK * v->vx * (v->drift ? .3f : .8f) - vclamp(e * BACK, -lim_, lim_) * (v->in * e < 0 ? .8f : vclamp(1 - fabsf(v->in) * 2, 0, 1));   // steering back the other way is quicker still
                                                                   // let go and it straightens up
    }
    v->r += (want - v->r) * vclamp(dt * (v->drift ? 8 : 13), 0, 1); float d = v->r * dt; v->yaw += d;
    // the old direction of travel, seen from the new heading; tyres then pull it back into line without costing much speed
    float vy = v->vy - v->vx * d, tot = sqrtf(v->vx * v->vx + v->vy * v->vy); vy -= vy * vclamp((v->drift ? 2.3f : 10 * hold) * dt, 0, 1); if (fabsf(vy) > tot) vy = 0; v->vy = vy; v->vx = copysignf(sqrtf(tot * tot - vy * vy), v->vx);
    // pedals
    float q = v->vx / arc[w_].vmax, lim = 1 - q * q; if (lim < 0) lim = 0;
    if (v->reverse) { if (br) a = v->vx > -9 ? -6 : 0; else if (go) a = 16; else a = v->vx < -.1f ? 3 : 0; }
    else if (v->drift) a = arc[w_].acc * lim * .7f - 2.2f;
    else if (br) a = -16 * hold;
    else if (go) a = arc[w_].acc * lim * (.6f + .4f * hold);
    else a = -1.6f - .035f * sp;
    a -= G_ * v->grade * .35f; float n = v->vx + a * dt;
    if (!v->reverse && n < 0) { n = 0; } if (v->reverse && !br && n > 0) n = 0;
    v->holdT = !v->reverse && br && !go && n < .3f ? v->holdT + dt : 0; if (v->holdT > .25f) v->reverse = true;                                        // keep braking at a standstill to back up
    v->vx = n; float sn = sinf(v->yaw), cs = cosf(v->yaw); v->x += (v->vx * sn + v->vy * cs) * dt; v->z += (v->vx * cs - v->vy * sn) * dt;
    // what the gauges, sounds and camera read
    bool gas = v->reverse ? br : go; v->thr += vclamp((gas && (v->reverse || v->drift || !br)) - v->thr, -7 * dt, 7 * dt); v->brk += vclamp((v->reverse ? go : br) - v->brk, -9 * dt, 9 * dt);
    float ratio = (v->reverse ? 3.7f : gearR[v->gear]) * v->c->fd, rpm = fabsf(v->vx) / v->c->rw * ratio * 9.549f, up = v->c->redline * (.62f + .3f * v->thr), dn = v->c->redline * (.26f + .2f * v->thr);
    if (v->shiftT > 0) v->shiftT -= dt; else if (!v->reverse) { if (v->gear < 7 && rpm > up) v->gear++, v->shiftT = .18f; else if (v->gear > 0 && rpm < dn) v->gear--, v->shiftT = .12f; }
    float idle = 800 + v->thr * 1400; if (rpm < idle) rpm = idle; v->rpm += (rpm - v->rpm) * vclamp(dt * 12, 0, 1);
    float slip = fabsf(v->vy) / (sp + 3); v->useF = br && sp > 8 && !v->reverse ? .98f : .5f; v->useR = v->drift ? 1.2f : slip > .09f ? 1.f : .5f; v->absOn = v->escOn = v->tcOn = false; v->wheel = v->in * 1.5f + v->r * .6f; v->steer = v->wheel / 14.5f;
    v->ax += ((v->vx - vx0) / dt - v->ax) * vclamp(dt * 10, 0, 1); v->ay += (v->vx * v->r - v->ay) * vclamp(dt * 10, 0, 1);
}
