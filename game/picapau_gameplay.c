/* picapau_gameplay.c — gameplay options for Férias Frustradas do Pica-Pau.
 * These change game logic (unlike picapau_video.c), so every one is off by
 * default and kept in its own [gameplay] section of picapau.ini.
 *
 * Evidence (generated code of the original program):
 *   Object table $FF019A, 30 slots of $6E bytes, active bytes at $FF0E80.
 *   Slot 0 is Pica-Pau.
 *   +$26/+$28 w  world X/Y
 *   +$46/+$48 w  collision box left/top (world)
 *   +$4C/+$4E w  collision box width-1/height-1
 *   $003D4A  every frame sets each object's box to its current sprite
 *            frame bounds ($00C082), then runs the object's update.
 *   $0046E0  box-vs-box test between Pica-Pau's objects and the others;
 *            the hit is resolved by the per-type handler table at $0104AA.
 *   $00635A  Pica-Pau's own state 9 (peck): it shrinks his box to 5x5 px
 *            (11x11 while $FF0034 is set) at the beak. At $00653E the box
 *            is final. There is no separate peck object.
 * Enemy boxes are their whole sprite rectangle (typically 16-32 px), so the
 * 5x5 peck has to overlap the sprite itself: "you have to walk into them".
 *
 * Attack reach widens that box at $00653E, only on frames where the peck can
 * hit. His normal box and every enemy box are left untouched.
 *
 *   $0041BE  Pica-Pau's physics. Each frame vy (+$34, 1/8 px) gets the ROM
 *            gravity word $010430 (= 3) at $00423E, then moves vy/8 px,
 *            clamped to 7 px. A jump starts at vy = -55 ($005A4C).
 *   $FFC88A  buttons held (bit 5 = C, the jump button).
 *
 * Jump feel changes only Pica-Pau's vy after the gravity step ($004242)
 * and rounds the vertical step ($004274). The rule depends only on vy and
 * the jump state, never on hidden host state, so save states, rewind and
 * netplay stay exact. Details at jump_net().
 *
 *   $00D66A  pad read (vertical blank): per pad, $FFC88A = buttons held,
 *            $FFC88B = buttons pressed this frame (held & ~previous).
 *   $005720  Pica-Pau's input -> next state (one exit, at $005A40, where
 *            the new state is stored). Held C (0x20) on the ground asks for
 *            a jump (states 5/7), so holding C jumps again on every landing.
 *            Held B (0x10) asks for a peck (state 9) once the word cooldown
 *            +56 is 0; +56 only counts down while B is held, so holding B
 *            pecks, waits about 20 frames, pecks again.
 * Jump on press hides C from the held byte for the length of $005720 only
 * (masked at $00572C, put back at $005A40), so nothing else, not even the
 * next pad read's pressed-bit computation, sees the change.
 * Hold to attack clears the cooldown at $00572C while B is held.
 *
 * Two-button special: in $005720, with B held and the peck cooldown +56 at
 * 0, A held too gives state 15 (the special attack) when the player word
 * +68 is non-zero, instead of the peck (state 9). It is the only
 * two-button combination the input routine has. +68 is set when Pica-Pau
 * is spawned ($004F94) from the stage's spawn list (stage table $01058E,
 * 18 bytes a stage, +10 = list of 8-byte entries): 1 in the second stage,
 * 2 in the third, 0 in the others, where A+B does nothing at all. The special button option
 * presses A+B from one extra pad button, at the host input (input_remap),
 * so scripts, replays and netplay see plain A+B and the game code is
 * untouched.
 */
#include "picapau_gameplay.h"
#include "genesis_runtime.h"
#include "input_map.h"
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define OBJ_PLAYER   0xFF019Au
#define OBJ_BOX_X    70
#define OBJ_BOX_Y    72
#define OBJ_BOX_W    76   /* width - 1 */
#define OBJ_BOX_H    78   /* height - 1 */
#define SITE_PECK_BOX 0x00653Eu
#define SITE_GRAVITY  0x004242u
#define SITE_STEP     0x004274u
#define OBJ_VX      50
#define OBJ_GROUND  90
#define OBJ_VY       52
#define OBJ_STATE    86
#define PAD_HELD     0xFFC88Au
#define PAD_C        0x20u
#define PAD_B        0x10u
#define PAD_PRESSED  0xFFC88Bu
#define OBJ_PECK_WAIT 56
#define OBJ_ACTION   85          /* byte: current action, 9 = peck, 12 = hurt */
#define ACTION_PECK  9
#define OBJ_CONTACT  94          /* byte: 1 = a harmful enemy touches him */
#define OBJ_HARM     97          /* byte: harmful this frame (peck or enemy) */
#define OBJ_FACING   82          /* byte: 0 right, 1 left */
#define OBJ_POSE     88          /* byte: animation, 14/15 = peck up/down */
#define OBJ_TOUCH    30          /* word: non-zero = touching another object */
#define OBJ_TOUCHED  10          /* long: that object */
#define OBJ_SIZE     0x6Eu
#define OBJ_ACTIVE   0xFF0E80u   /* byte per slot */
#define SITE_INPUT_IN  0x00572Cu
#define SITE_INPUT_OUT 0x005A40u
#define PAD_A        0x40u
#define RUN_FLAG     0xFF0EA8u   /* word: 1 = running (the double tap) */

static int s_reach = PICAPAU_REACH_ORIGINAL;
static int s_run = 0;
static int s_rumble = 1;
static int s_autopeck = 0;
static int s_jumppress = 0;
static int s_special = PICAPAU_SPECIAL_OFF;

void picapau_gameplay_set_special(int button)
{
    if (button >= PICAPAU_SPECIAL_OFF && button <= PICAPAU_SPECIAL_MAX) s_special = button;
}
int picapau_gameplay_special(void) { return s_special; }

/* GPAD bits (runner/video/genesis_bus.h): A 0x40, B 0x10; X 0x100, Y 0x200,
 * Z 0x400, Mode 0x800. The extra button reaches the live mask whatever the
 * pad type, so it works with the game's 3-button pad. */
uint16_t picapau_gameplay_input_remap(int player, uint16_t mask)
{
    (void)player;
    /* LB and RB (Genesis Y and Z by default) also peck and jump, unless the
     * special button option uses them. */
    if ((mask & 0x200u) && s_special != 2) mask |= 0x10u;
    if ((mask & 0x400u) && s_special != 3) mask |= 0x20u;
    /* Run button: Genesis A alone (pad B). Pecking while running would read
     * as A+B, the special, so A is dropped then; the special button still
     * gives A+B. */
    if (s_run && (mask & 0x40u) && (mask & 0x10u) &&
        !(s_special != PICAPAU_SPECIAL_OFF && (mask & (0x100u << (s_special - 1)))))
        mask &= ~0x40u;
    if (s_special != PICAPAU_SPECIAL_OFF && (mask & (0x100u << (s_special - 1))))
        mask |= 0x40u | 0x10u;
    return mask;
}

void picapau_gameplay_set_rumble(int on) { s_rumble = on ? 1 : 0; }
int picapau_gameplay_rumble(void) { return s_rumble; }

/* Vibrate on damage (host only, the game never sees it). Pica-Pau's +63
 * byte counts down by one on each hit (36 at the start of a stage) and is
 * reset upward on a new life or stage. A drop rumbles the first player's
 * controller, or every open controller when none is assigned yet. */
#define OBJ_HEALTH 63
/* Some pads have no rumble in the mode they are connected in (an 8BitDo
 * Ultimate 2C over Bluetooth, for one): say so once in the log. */
static void rumble_pad(SDL_GameController *gc)
{
    static SDL_JoystickID warned = -1;
    if (SDL_GameControllerRumble(gc, 0xC000, 0xFFFF, 250) == 0) return;
    SDL_JoystickID jid = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(gc));
    if (jid == warned) return;
    warned = jid;
    fprintf(stderr, "[PICAPAU-RUMBLE] %s: no rumble in this connection mode (%s)\n",
            SDL_GameControllerName(gc) ? SDL_GameControllerName(gc) : "controller", SDL_GetError());
}

static void rumble_on_damage(uint32_t obj)
{
    static int last = -1;
    int h = m68k_read8(obj + OBJ_HEALTH);
    int hit = last >= 0 && h < last && last - h < 8;
    last = h;
    if (hit && getenv("PICAPAU_RUMBLE_LOG")) fprintf(stderr, "[PICAPAU-RUMBLE] hit, +63 = %d\n", h);
    if (!hit || !s_rumble || !SDL_WasInit(SDL_INIT_GAMECONTROLLER)) return;
    uint32_t inst = g_input_map.p[0].gamepad_instance;
    if (inst) {
        SDL_GameController *gc = SDL_GameControllerFromInstanceID((SDL_JoystickID)(inst - 1));
        if (gc) { rumble_pad(gc); return; }
    }
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        SDL_GameController *gc = SDL_GameControllerFromInstanceID(SDL_JoystickGetDeviceInstanceID(i));
        if (gc) rumble_pad(gc);
    }
}

void picapau_gameplay_set_run(int on) { s_run = on ? 1 : 0; }
int picapau_gameplay_run(void) { return s_run; }

void picapau_gameplay_set_autopeck(int on) { s_autopeck = on ? 1 : 0; }
int picapau_gameplay_autopeck(void) { return s_autopeck; }
void picapau_gameplay_set_jumppress(int on) { s_jumppress = on ? 1 : 0; }
int picapau_gameplay_jumppress(void) { return s_jumppress; }


void picapau_gameplay_set_reach(int level)
{
    if (level > PICAPAU_REACH_MAX) level = PICAPAU_REACH_MAX;   /* older tests */
    if (level >= PICAPAU_REACH_ORIGINAL) s_reach = level;
}
int picapau_gameplay_reach(void) { return s_reach; }

/* Extra pixels per level: forward (away from Pica-Pau), backward, and on
 * each side across the attack direction. Original peck: 5x5 (11x11). */
static const struct { int fwd, back, side; } k_reach[PICAPAU_REACH_MAX + 1] = {
    { 0, 0, 0 },
    { 8, 2, 5 },    /* 15x15: "Larger", chosen in play-testing */
    /* { 14, 3, 8 },   22x21 "Much larger", hidden */
    /* { 20, 4, 11 },  29x27 "Huge", hidden */
};

static int16_t rdw(uint32_t a) { return (int16_t)m68k_read16(a); }

static void widen_peck(uint32_t obj)
{
    int x = rdw(obj + OBJ_BOX_X), y = rdw(obj + OBJ_BOX_Y);
    int w = rdw(obj + OBJ_BOX_W), h = rdw(obj + OBJ_BOX_H);
    if (w < 0 || h < 0 || w > 64 || h > 64) return;   /* not a peck box */
    /* Attack direction, read the way $00646E places the box: pose +88 is
     * 14 = up, 15 = down, else sideways; +82 non-zero = facing left. (The
     * peck is Pica-Pau's own box in state 9, so it has no offset from him.) */
    int pose = m68k_read8(obj + OBJ_POSE), left = m68k_read8(obj + OBJ_FACING) != 0;
    int dx = 0, dy = 0;
    if (pose == 14) dy = -1; else if (pose == 15) dy = 1; else dx = left ? -1 : 1;
    int f = k_reach[s_reach].fwd, b = k_reach[s_reach].back, s = k_reach[s_reach].side;
    int x0 = x, y0 = y, x1 = x + w, y1 = y + h;
    if (dx) {                            /* sideways peck */
        if (dx > 0) { x0 -= b; x1 += f; } else { x0 -= f; x1 += b; }
        y0 -= s; y1 += s;
    } else {                             /* peck up or down */
        if (dy > 0) { y0 -= b; y1 += f; } else { y0 -= f; y1 += b; }
        x0 -= s; x1 += s;
    }
    m68k_write16(obj + OBJ_BOX_X, (uint16_t)x0);
    m68k_write16(obj + OBJ_BOX_Y, (uint16_t)y0);
    m68k_write16(obj + OBJ_BOX_W, (uint16_t)(x1 - x0));
    m68k_write16(obj + OBJ_BOX_H, (uint16_t)(y1 - y0));

    static int log = -1;
    if (log < 0) { const char *e = getenv("PICAPAU_HITBOX_LOG"); log = e && atoi(e); }
    if (log)
        fprintf(stderr, "[PICAPAU-HITBOX] peck %dx%d at (%d,%d) -> %dx%d at (%d,%d)\n",
                w + 1, h + 1, x, y, x1 - x0 + 1, y1 - y0 + 1, x0, y0);
}

/* PICAPAU_HITBOX_LOG=1 also lists the boxes of the objects near each peck,
 * which is how the enemy sizes in this file's header were measured. */
static void log_targets(uint32_t peck)
{
    static int log = -1;
    if (log < 0) { const char *e = getenv("PICAPAU_HITBOX_LOG"); log = e && atoi(e); }
    if (!log) return;
    int x = rdw(peck + OBJ_BOX_X), y = rdw(peck + OBJ_BOX_Y);
    for (int i = 1; i < 30; ++i) {
        uint32_t o = OBJ_PLAYER + (uint32_t)i * 0x6Eu;
        if (o == peck || !m68k_read8(0xFF0E80u + (uint32_t)i)) continue;
        int ox = rdw(o + OBJ_BOX_X), oy = rdw(o + OBJ_BOX_Y);
        if (abs(ox - x) > 96 || abs(oy - y) > 96) continue;
        fprintf(stderr, "[PICAPAU-HITBOX]   slot %2d type %04X flags %04X box %dx%d at (%d,%d)\n",
                i, m68k_read16(o) & 0xFFu, m68k_read16(o),
                rdw(o + OBJ_BOX_W) + 1, rdw(o + OBJ_BOX_H) + 1, ox, oy);
    }
}

#define PAD_LEFT    0x04
#define PAD_RIGHT   0x08
#define JUMP_START  (-55)   /* vy the game gives a new jump ($005A4C) */

/* PICAPAU_JUMP_LOG=1: one line per frame of Pica-Pau's physics, at $004242. */
static void log_jump(uint32_t obj)
{
    static int log = -1;
    if (log < 0) { const char *e = getenv("PICAPAU_JUMP_LOG"); log = e && atoi(e); }
    if (!log) return;
    int cur = rdw(obj + OBJ_VY);
    fprintf(stderr, "[PICAPAU-JUMP] x=%d vx=%d y=%d vy=%d->%d state=%u pad=%02X pads=%08X%08X c31=%02X b88=%02X b90=%02X b92=%02X w68=%d b75=%u run=%u\n",
            rdw(obj + 38), rdw(obj + 50), rdw(obj + 40), cur, cur, m68k_read8(obj + OBJ_STATE), m68k_read8(PAD_HELD),
            m68k_read32(0xFFC888), m68k_read32(0xFFC88C), m68k_read8(obj + 31),
            m68k_read8(obj + 88), m68k_read8(obj + 90), m68k_read8(obj + 92),
            rdw(obj + 68), m68k_read8(obj + 75), m68k_read16(RUN_FLAG));
}

/* ---- Modern jump (PULO MODERNO) ----
 * While Woody Woodpecker is in the air, the original jump (vy -55, the 160
 * running burst, the hold assist of $006262, the gravity of $00423E and the
 * input routine's air steering) is ignored and this code runs the jump the
 * way the Super Mario Bros. 3 player physics do (behaviour of the reference
 * the user gave, re-implemented here). Every airborne frame it computes
 * speed and step itself, writes them to +$32/+$34 for the rest of the game
 * to read and sets this frame's steps (D7 here at $004242, D6 at $004274).
 * Collision stays the game's; on the ground nothing changes.
 *
 * Units: 1/256 px a frame (Woody's vx is 1/32 px, vy 1/8 px).
 *   Variable height: launch speed by running speed (-3.5, -3.625, -3.75 or
 *     -4 px a frame for |speed| < 1, < 2, < 3, >= 3 px); while the button is
 *     held and the rise is faster than 2 px a frame gravity is 1/16 px,
 *     otherwise 5/16 px (asymmetric gravity: slow rise, fast fall).
 *     The step is capped at 4 px a frame.
 *   Air control: holding the way he moves accelerates by 14/256 up to
 *     1.5 px a frame (a faster take-off speed is kept, up to the 4 px step
 *     cap, there is no air drag); holding the other way brakes by 32/256
 *     (skid) plus 1/6 of any speed above 1.5 px, so a running jump turns
 *     too; no direction keeps the speed.
 *   Coyote time: a jump still starts up to COYOTE frames after walking off
 *     a ledge. Jump buffer: a press up to BUFFER frames before landing
 *     jumps on the landing frame.
 *   Each jump needs a new press. Head bump: speed 1/16 px down. Wall: x
 *   speed 0. Being hit (the game kicks vy up, to -40 or -55, and vx to about
 *   120 away from the enemy) is not a jump: the game's own physics run that
 *   knockback until Woody Woodpecker lands.
 */
#define OBJ_X 38
#define OBJ_Y 40
#define MJ_GRAV_SLOW   16      /* 1/16 px */
#define MJ_GRAV_FAST   80      /* 5/16 px */
#define MJ_SLOW_UNTIL (-512)   /* slow gravity only while faster than -2 px */
#define MJ_MAX_FALL   1024     /* 4 px */
#define MJ_TOP_SPEED   384     /* 1.5 px */
#define MJ_MAX_STEP_X 1024     /* 4 px */
#define MJ_ACCEL        14
#define MJ_SKID         32
#define MJ_COYOTE        6
#define MJ_BUFFER        6
static const int16_t k_jump_force[4] = { -896, -928, -960, -1024 };
static int s_jump = 0;

typedef struct {
    uint8_t active;      /* 0 ground, 1 ours in the air, 2 knockback (game's) */
    uint8_t jumped;      /* 0 walked off (coyote time still open), 1 jumping */
    uint8_t coyote, buffer, ystep_ok, fx, fy;
    uint8_t run;         /* the run button set the run flag */
    int16_t dx, dy, ystep, exp_x, exp_y, last_vy, ground_vx;
} ModernJump;
static ModernJump s_mj;

void picapau_gameplay_set_jump(int on) { s_jump = on ? 1 : 0; }
int picapau_gameplay_jump(void) { return s_jump; }
size_t picapau_gameplay_state_size(void) { return sizeof s_mj; }
void picapau_gameplay_state_save(void *out) { memcpy(out, &s_mj, sizeof s_mj); }
void picapau_gameplay_state_load(const void *in) { memcpy(&s_mj, in, sizeof s_mj); }

static void mj_launch(ModernJump *m, int y)
{
    int i = abs(m->dx) >> 8;
    m->dy = k_jump_force[i > 3 ? 3 : i];
    m->active = 1; m->jumped = 1; m->buffer = 0; m->coyote = 0;
    m->fy = 0;
    (void)y;
}

/* $00572C helper: the jump buffer presses C for the input routine on the
 * landing frame (put back at $005A40 like the jump-on-press mask). */
static int mj_buffered_jump(void) { return s_jump && s_mj.buffer > 0; }

static void mj_frame(uint32_t o)
{
    ModernJump *m = &s_mj;
    int cur = rdw(o + OBJ_VY), vx = rdw(o + OBJ_VX);
    int ground = m68k_read8(o + OBJ_GROUND);
    unsigned st = m68k_read8(o + OBJ_STATE), pad = m68k_read8(PAD_HELD);
    int c = (pad & PAD_C) != 0;
    int press = (m68k_read8(PAD_PRESSED) & PAD_C) != 0;
    int dir = (pad & PAD_LEFT) ? -1 : (pad & PAD_RIGHT) ? 1 : 0;
    int x = rdw(o + OBJ_X), y = rdw(o + OBJ_Y);
    int takeoff = ground && (st == 5 || st == 7) && cur == JUMP_START + 3;
    m->ystep_ok = 0;
    if (m->buffer) m->buffer--;

    if (ground && !takeoff) {              /* on the ground: the game's */
        m->active = 0; m->jumped = 0;
        m->ground_vx = (int16_t)vx;
        return;
    }
    int launch_now = 0;
    if (takeoff) {                         /* new jump from the ground */
        m->dx = (int16_t)(m->ground_vx * 8); m->fx = 0;
        /* the step is capped at 4 px anyway; a larger speed only hid the
         * first frames of braking */
        if (m->dx > MJ_MAX_STEP_X) m->dx = MJ_MAX_STEP_X;
        if (m->dx < -MJ_MAX_STEP_X) m->dx = -MJ_MAX_STEP_X;
        mj_launch(m, y);
        launch_now = 1;
    } else if (m->active == 2) {           /* knockback: the game's */
        return;
    } else if (!m->active) {               /* walked off, or knocked back */
        if (cur < 0) { m->active = 2; return; }
        m->active = 1; m->jumped = 0; m->coyote = MJ_COYOTE;
        m->dx = (int16_t)(m->ground_vx * 8); m->fx = 0;
        m->dy = 0; m->fy = 0;
    } else {                               /* in the air: what did the game do? */
        if (x != m->exp_x) m->dx = 0;                           /* wall */
        if (m->dy < 0 && y > m->exp_y) m->dy = MJ_GRAV_SLOW;    /* head bump */
        else if (cur < m->last_vy + 1) { m->active = 2; return; } /* knocked back */
    }
    if (!launch_now && press) {
        if (!m->jumped && m->coyote) { mj_launch(m, y); launch_now = 1; }
        else m->buffer = MJ_BUFFER + 1;    /* this frame's decrement comes first next time */
    }
    if (m->coyote) m->coyote--;

    /* advance by the current speed (a new jump moves at once) */
    int vstep_speed = m->dy;
    int t = m->fx + (m->dx > MJ_MAX_STEP_X ? MJ_MAX_STEP_X : m->dx < -MJ_MAX_STEP_X ? -MJ_MAX_STEP_X : m->dx);
    int xstep = t >> 8; m->fx = (uint8_t)t;

    /* air control */
    if (dir) {
        int ad = abs(m->dx);
        if ((m->dx > 0 && dir < 0) || (m->dx < 0 && dir > 0)) {
            /* A running take-off is far above the top speed: brake that
             * excess hard, so holding back turns a running jump too. */
            int excess = ad > MJ_TOP_SPEED ? ad - MJ_TOP_SPEED : 0;
            m->dx += dir * (MJ_SKID + excess / 6);
        }
        else if (ad < MJ_TOP_SPEED) m->dx += dir * MJ_ACCEL;
    }
    /* gravity: slow while held and still rising fast */
    m->dy += (m->dy < MJ_SLOW_UNTIL && c) ? MJ_GRAV_SLOW : MJ_GRAV_FAST;
    if (m->dy > MJ_MAX_FALL) m->dy = MJ_MAX_FALL;
    if (launch_now) vstep_speed = m->dy;
    if (vstep_speed > MJ_MAX_FALL) vstep_speed = MJ_MAX_FALL;
    t = m->fy + vstep_speed;
    int ystep = t >> 8; m->fy = (uint8_t)t;

    int nvy = m->dy / 32, nvx = m->dx / 8;
    m68k_write16(o + OBJ_VX, (uint16_t)nvx);
    m68k_write16(o + OBJ_VY, (uint16_t)nvy);
    g_cpu.D[7] = (g_cpu.D[7] & 0xFFFF0000u) | (uint16_t)xstep;
    m->ystep = (int16_t)ystep; m->ystep_ok = 1;
    m->exp_x = (int16_t)(x + xstep); m->exp_y = (int16_t)(y + ystep);
    m->last_vy = (int16_t)nvy;

    static int log = -1;
    if (log < 0) { const char *e = getenv("PICAPAU_MODERN_LOG"); log = e && atoi(e); }
    if (log)
        fprintf(stderr, "[PICAPAU-MODERN] x=%d y=%d st=%u pad=%02X dx=%d dy=%d sx=%d sy=%d cur=%d vx=%d j=%u co=%u bu=%u%s\n",
                x, y, st, pad, m->dx, m->dy, xstep, ystep, cur, vx, m->jumped, m->coyote, m->buffer,
                launch_now ? " JUMP" : "");
}

/* $00572C, start of Pica-Pau's input decision. Whatever is changed in the
 * pad bytes here is put back at $005A40, so only this routine sees it. */
static int s_masked;                 /* only between $00572C and $005A40 */
static uint8_t s_saved_held, s_saved_pressed;
static void input_in(void)
{
    unsigned held = m68k_read8(PAD_HELD), pressed = m68k_read8(PAD_PRESSED);
    unsigned nh = held, np = pressed;
    if (s_autopeck && (held & PAD_B) && m68k_read16(OBJ_PLAYER + OBJ_PECK_WAIT))
        m68k_write16(OBJ_PLAYER + OBJ_PECK_WAIT, 0);
    if (s_run) {
        /* Run button: A without B. Held with a direction it sets the flag the
         * double tap sets ($00575C); released, it clears the flag it set. */
        int run = (held & PAD_A) && !(held & PAD_B);
        if (run) { nh &= ~PAD_A; np &= ~PAD_A; }
        if (run && (held & (PAD_LEFT | PAD_RIGHT))) {
            m68k_write16(RUN_FLAG, 1);
            s_mj.run = 1;
        } else if (s_mj.run && !run) {
            m68k_write16(RUN_FLAG, 0);
            s_mj.run = 0;
        } else if (!(held & (PAD_LEFT | PAD_RIGHT))) s_mj.run = 0;
    }
    if (mj_buffered_jump() && !(held & PAD_C) && m68k_read8(OBJ_PLAYER + OBJ_GROUND))
        nh |= PAD_C;                                   /* jump buffer */
    else if (mj_buffered_jump() && (held & PAD_C))
        ;                                              /* buffered: let it jump */
    else if ((s_jumppress || s_jump) && (held & PAD_C) && !(pressed & PAD_C) &&
             m68k_read8(OBJ_PLAYER + OBJ_GROUND) && rdw(OBJ_PLAYER + OBJ_VY) >= 0)
        nh &= ~PAD_C;
    s_masked = nh != held || np != pressed;
    if (!s_masked) return;
    s_saved_held = (uint8_t)held; s_saved_pressed = (uint8_t)pressed;
    m68k_write8(PAD_HELD, (uint8_t)nh);
    m68k_write8(PAD_PRESSED, (uint8_t)np);
}

/* $005A40, its only exit: put the pad bytes back. */
static void input_out(void)
{
    if (!s_masked) return;
    m68k_write8(PAD_HELD, s_saved_held);
    m68k_write8(PAD_PRESSED, s_saved_pressed);
    s_masked = 0;
}

/* 1 when last frame's peck beat the enemy it touched. The collision copies
 * the enemy's +97 into +94 before the enemy's own update sees the peck and
 * clears +97, so on the frame of the hit +94 is 1 for a beaten enemy too. */
static int peck_beat_enemy(void)
{
    if (!m68k_read8(OBJ_PLAYER + OBJ_HARM) || !m68k_read16(OBJ_PLAYER + OBJ_TOUCH)) return 0;
    uint32_t e = m68k_read32(OBJ_PLAYER + OBJ_TOUCHED) & 0xFFFFFFu;
    if (e <= OBJ_PLAYER || e >= OBJ_PLAYER + 30 * OBJ_SIZE) return 0;
    return !m68k_read8(OBJ_ACTIVE + (e - OBJ_PLAYER) / OBJ_SIZE) || !m68k_read8(e + OBJ_HARM);
}

/* $005A40, Pica-Pau's next state is in D7: contact with an enemy (+94 == 1)
 * while he pecks.
 *   The peck beat the enemy: no damage, the contact is dropped.
 *   Hold to attack chains pecks with no pause, and the game applies a hit
 * only outside a peck ($005206 skips it while the state is 9), so Pica-Pau
 * took no damage until B was released. The peck is dropped for this frame:
 * the hit lands at once and the next frame pecks again. The first two frames
 * of a peck cannot hit yet (+97 is 0), so the choice waits for them. */
static void peck_contact(void)
{
    if (m68k_read8(OBJ_PLAYER + OBJ_CONTACT) != 1) return;
    int pecking = m68k_read8(OBJ_PLAYER + OBJ_ACTION) == ACTION_PECK;
    if (pecking && peck_beat_enemy()) {
        m68k_write8(OBJ_PLAYER + OBJ_CONTACT, 0);
        return;
    }
    if (!s_autopeck || (g_cpu.D[7] & 0xFF) != ACTION_PECK) return;
    if (pecking && !m68k_read8(OBJ_PLAYER + OBJ_HARM)) return;
    g_cpu.D[7] &= ~0xFFu;
}

int picapau_gameplay_hook(uint32_t pc)
{
    if (pc == SITE_INPUT_IN) {
        if (g_cpu.A[5] == OBJ_PLAYER && (s_autopeck || s_jumppress || s_jump || s_run)) input_in();
        return 0;
    }
    if (pc == SITE_INPUT_OUT) {
        if (g_cpu.A[5] == OBJ_PLAYER && (s_autopeck || s_reach != PICAPAU_REACH_ORIGINAL)) peck_contact();
        input_out();
        return 0;
    }
    if (pc == SITE_GRAVITY) {
        if (g_cpu.A[5] == OBJ_PLAYER) {
            log_jump(OBJ_PLAYER);
            rumble_on_damage(OBJ_PLAYER);
            if (s_jump) mj_frame(OBJ_PLAYER);
        }
        return 0;
    }
    if (pc == SITE_STEP) {
        if (g_cpu.A[5] != OBJ_PLAYER) return 0;
        if (s_jump && s_mj.ystep_ok)
            g_cpu.D[6] = (g_cpu.D[6] & 0xFFFF0000u) | (uint16_t)s_mj.ystep;
        return 0;
    }
    if (pc == SITE_PECK_BOX) {
        uint32_t peck = g_cpu.A[5];
        log_targets(peck);
        /* Not in the first two frames: that box cannot hit yet, it can only
         * be touched, so a wider one just got Pica-Pau hurt. */
        if (s_reach != PICAPAU_REACH_ORIGINAL && m68k_read8(peck + OBJ_HARM)) widen_peck(peck);
    }
    return 0;   /* the original instruction still runs */
}

void picapau_gameplay_netplay_image(char *out, size_t cap)
{
    if (out && cap) snprintf(out, cap, "picapau-gameplay reach=%d jump=%d autopeck=%d jumppress=%d run=%d",
                            s_reach, s_jump, s_autopeck, s_jumppress, s_run);
    /* The special button is left out on purpose: each player's own button
     * becomes plain A+B before netplay publishes the pad. The run button is in
     * because it reaches the game as A alone. */
}

int picapau_gameplay_netplay_adopt(const char *line)
{
    const char *r = line ? strstr(line, "reach=") : NULL;
    if (!r) return 0;
    int v = atoi(r + 6);
    if (v < PICAPAU_REACH_ORIGINAL || v > PICAPAU_REACH_MAX) return 1;
    const char *j = strstr(line, "jump=");
    int jm = j ? atoi(j + 5) : 0;
    if (jm < 0 || jm > 1) return 1;
    const char *a = strstr(line, "autopeck="), *q = strstr(line, "jumppress=");
    const char *rn = strstr(line, "run=");
    s_reach = v;
    s_jump = jm != 0;
    s_autopeck = a ? atoi(a + 9) != 0 : 0;
    s_jumppress = q ? atoi(q + 10) != 0 : 0;
    s_run = rn ? atoi(rn + 4) != 0 : 0;
    return 0;
}
