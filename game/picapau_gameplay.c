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
 *   $00635A  update of the peck object Pica-Pau spawns at the beak tip:
 *            it shrinks the peck's box to 5x5 px (11x11 while $FF0034 is
 *            set) near the beak. At $00653E the box is final.
 * Enemy boxes are their whole sprite rectangle (typically 16-32 px), so the
 * 5x5 peck has to overlap the sprite itself: "you have to walk into them".
 *
 * Attack reach widens only the peck object's box, at $00653E. Pica-Pau's own
 * box (the one enemies hit) and every enemy box are left untouched.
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
 */
#include "picapau_gameplay.h"
#include "genesis_runtime.h"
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
#define SITE_INPUT_IN  0x00572Cu
#define SITE_INPUT_OUT 0x005A40u

static int s_reach = PICAPAU_REACH_ORIGINAL;
static int s_jump = PICAPAU_JUMP_ORIGINAL;
static int s_autopeck = 0;
static int s_jumppress = 0;

void picapau_gameplay_set_autopeck(int on) { s_autopeck = on ? 1 : 0; }
int picapau_gameplay_autopeck(void) { return s_autopeck; }
void picapau_gameplay_set_jumppress(int on) { s_jumppress = on ? 1 : 0; }
int picapau_gameplay_jumppress(void) { return s_jumppress; }

void picapau_gameplay_set_jump(int mode)
{
    if (mode > PICAPAU_JUMP_MAX) mode = PICAPAU_JUMP_MAX;   /* old "2" */
    if (mode >= PICAPAU_JUMP_ORIGINAL) s_jump = mode;
}
int picapau_gameplay_jump(void) { return s_jump; }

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
    /* Attack direction: from the centre of Pica-Pau's box to the peck. */
    int px = rdw(OBJ_PLAYER + OBJ_BOX_X) + rdw(OBJ_PLAYER + OBJ_BOX_W) / 2;
    int py = rdw(OBJ_PLAYER + OBJ_BOX_Y) + rdw(OBJ_PLAYER + OBJ_BOX_H) / 2;
    int dx = x + w / 2 - px, dy = y + h / 2 - py;
    int f = k_reach[s_reach].fwd, b = k_reach[s_reach].back, s = k_reach[s_reach].side;
    int x0 = x, y0 = y, x1 = x + w, y1 = y + h;
    if (abs(dx) >= abs(dy)) {            /* sideways peck */
        if (dx >= 0) { x0 -= b; x1 += f; } else { x0 -= f; x1 += b; }
        y0 -= s; y1 += s;
    } else {                             /* peck up or down */
        if (dy >= 0) { y0 -= b; y1 += f; } else { y0 -= f; y1 += b; }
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

/* Jump feel. Measured original:
 *   start vy = -55; every frame +3, except that while C is held (states 5
 *   and 7) $006262 also subtracts 1 once vy > -40. Step = vy/8 truncated.
 *   Held to the end: 63 px high, 49 frames in the air, about 10 of them
 *   frozen at the top (|vy| < 8 moves 0 px), then the same slow fall.
 * Replacement (net change of vy per frame, after undoing the hold assist):
 *   start vy = -47, rising while held: 4 down to vy -24, then 1;
 *   rising after release: the rise ends at vy -16 (short hop), then 2;
 *   falling: 3, held or not.
 *   Step = vy/8 rounded, so the top lasts about 5 frames instead of 10.
 * A full jump still takes 49 frames and reaches 63 px, so it covers the
 * same distance; it rises a little faster and falls more firmly. */
#define JUMP_START  (-55)
static int jump_net(int vy, int held)
{
    if (vy == JUMP_START) return -47 - JUMP_START;   /* launch speed */
    if (vy < 0) {
        if (held) return vy < -24 ? 4 : 1;
        if (vy < -16) return -16 - vy + 3;
        return vy < -24 ? 3 : 2;
    }
    return 3;
}

/* Jump, horizontal. The original sets vx = 160 when a running jump starts
 * ($005AD8, state 7: about 5 px a frame, more than twice the walking 2 px)
 * and then only lets it bleed off, so Pica-Pau is flung forward like a
 * slingshot and the pad barely matters in the air. x moves vx/32 truncated,
 * computed into D7 by $004216/$004222 just before this hook. A held running
 * jump covers 142 px in about 47 frames.
 * Replacement, Super Mario World style air control, while airborne in a
 * jump (states 5 and 7; +90 is the on-ground flag, still set on the take-off
 * frame):
 *   holding a direction: speed moves toward 3 px a frame (vx 104) that way;
 *   no direction: speed moves toward 0, so he stops;
 *   the other direction: he slows down and turns around.
 * The speed changes by at most AIR_ACCEL a frame, so there is no jolt. The
 * take-off starts from walking speed instead of the 160 burst. A held
 * running jump still covers about the original 142 px. D7 is rewritten so
 * this frame already moves by the new speed. On landing the speed is
 * capped at 60, what the original lands with. */
#define AIR_SPEED   104
#define AIR_ACCEL   8
#define WALK_SPEED  72
#define LAND_SPEED  60
#define PAD_LEFT    0x04
#define PAD_RIGHT   0x08
static void adjust_air_speed(uint32_t obj, int cur)
{
    unsigned state = m68k_read8(obj + OBJ_STATE);
    if (state != 5 && state != 7) return;
    int vx = rdw(obj + OBJ_VX);
    int ground = m68k_read8(obj + OBJ_GROUND);
    if (ground && cur >= 0) {              /* landed */
        int nv = vx > LAND_SPEED ? LAND_SPEED : vx < -LAND_SPEED ? -LAND_SPEED : vx;
        if (nv != vx) m68k_write16(obj + OBJ_VX, (uint16_t)nv);
        return;
    }
    if (vx > AIR_SPEED + 8 || vx < -AIR_SPEED - 8)  /* the 160 take-off burst */
        vx = vx > 0 ? WALK_SPEED : -WALK_SPEED;
    unsigned pad = m68k_read8(PAD_HELD);
    int target = (pad & PAD_RIGHT) ? AIR_SPEED : (pad & PAD_LEFT) ? -AIR_SPEED : 0;
    int nv = vx < target ? (vx + AIR_ACCEL > target ? target : vx + AIR_ACCEL)
                         : (vx - AIR_ACCEL < target ? target : vx - AIR_ACCEL);
    m68k_write16(obj + OBJ_VX, (uint16_t)nv);
    int step = nv < 0 ? -((-nv) >> 5) : nv >> 5;      /* as $004216/$004222 */
    g_cpu.D[7] = (g_cpu.D[7] & 0xFFFF0000u) | (uint16_t)step;
}

static void adjust_jump(uint32_t obj)
{
    int cur = rdw(obj + OBJ_VY);           /* after the game's +3 */
    int vs = cur - 3;                      /* after the hold assist */
    unsigned state = m68k_read8(obj + OBJ_STATE);
    int held = state == 5 || state == 7;
    int nv = cur;
    if (s_jump != PICAPAU_JUMP_ORIGINAL) {
        int assist = held && vs >= -40;    /* the -1 of $006262 */
        nv = vs + jump_net(vs, held) + assist;
        if (nv != cur) m68k_write16(obj + OBJ_VY, (uint16_t)nv);
        adjust_air_speed(obj, cur);
    }
    static int log = -1;
    if (log < 0) { const char *e = getenv("PICAPAU_JUMP_LOG"); log = e && atoi(e); }
    if (log)
        fprintf(stderr, "[PICAPAU-JUMP] x=%d vx=%d y=%d vy=%d->%d state=%u pad=%02X pads=%08X%08X c31=%02X b88=%02X b90=%02X b92=%02X\n",
                rdw(obj + 38), rdw(obj + 50), rdw(obj + 40), cur, nv, state, m68k_read8(PAD_HELD),
                m68k_read32(0xFFC888), m68k_read32(0xFFC88C), m68k_read8(obj + 31),
                m68k_read8(obj + 88), m68k_read8(obj + 90), m68k_read8(obj + 92));
}

/* $004274: D6 holds this frame's vertical step; round it instead of
 * truncating, so slow speeds near the top still move. */
static void round_step(uint32_t obj)
{
    int vy = rdw(obj + OBJ_VY);
    int dy = vy < 0 ? -((-vy + 4) >> 3) : (vy + 4) >> 3;
    if (dy > 7) dy = 7;
    if (dy < -7) dy = -7;
    g_cpu.D[6] = (g_cpu.D[6] & 0xFFFF0000u) | (uint16_t)dy;
}

/* $00572C, start of Pica-Pau's input decision. */
static int s_c_masked;   /* only between $00572C and $005A40 of one call */
static void input_in(void)
{
    unsigned held = m68k_read8(PAD_HELD);
    if (s_autopeck && (held & PAD_B) && m68k_read16(OBJ_PLAYER + OBJ_PECK_WAIT))
        m68k_write16(OBJ_PLAYER + OBJ_PECK_WAIT, 0);
    s_c_masked = 0;
    if (s_jumppress && (held & PAD_C) && !(m68k_read8(PAD_PRESSED) & PAD_C) &&
        m68k_read8(OBJ_PLAYER + OBJ_GROUND) && rdw(OBJ_PLAYER + OBJ_VY) >= 0) {
        m68k_write8(PAD_HELD, (uint8_t)(held & ~PAD_C));
        s_c_masked = 1;
    }
}

/* $005A40, its only exit: put C back. */
static void input_out(void)
{
    if (!s_c_masked) return;
    s_c_masked = 0;
    m68k_write8(PAD_HELD, (uint8_t)(m68k_read8(PAD_HELD) | PAD_C));
}

int picapau_gameplay_hook(uint32_t pc)
{
    if (pc == SITE_INPUT_IN) {
        if (g_cpu.A[5] == OBJ_PLAYER && (s_autopeck || s_jumppress)) input_in();
        return 0;
    }
    if (pc == SITE_INPUT_OUT) {
        input_out();
        return 0;
    }
    if (pc == SITE_GRAVITY) {
        if (g_cpu.A[5] == OBJ_PLAYER) adjust_jump(OBJ_PLAYER);
        return 0;
    }
    if (pc == SITE_STEP) {
        if (g_cpu.A[5] == OBJ_PLAYER && s_jump != PICAPAU_JUMP_ORIGINAL)
            round_step(OBJ_PLAYER);
        return 0;
    }
    if (pc == SITE_PECK_BOX) {
        uint32_t peck = g_cpu.A[5];
        log_targets(peck);
        if (s_reach != PICAPAU_REACH_ORIGINAL) widen_peck(peck);
    }
    return 0;   /* the original instruction still runs */
}

void picapau_gameplay_netplay_image(char *out, size_t cap)
{
    if (out && cap) snprintf(out, cap, "picapau-gameplay reach=%d jump=%d autopeck=%d jumppress=%d",
                            s_reach, s_jump, s_autopeck, s_jumppress);
}

int picapau_gameplay_netplay_adopt(const char *line)
{
    const char *r = line ? strstr(line, "reach=") : NULL;
    if (!r) return 0;
    int v = atoi(r + 6);
    if (v < PICAPAU_REACH_ORIGINAL || v > PICAPAU_REACH_MAX) return 1;
    const char *j = strstr(line, "jump=");
    int jm = j ? atoi(j + 5) : PICAPAU_JUMP_ORIGINAL;
    if (jm < PICAPAU_JUMP_ORIGINAL || jm > PICAPAU_JUMP_MAX) return 1;
    const char *a = strstr(line, "autopeck="), *q = strstr(line, "jumppress=");
    s_reach = v;
    s_jump = jm;
    s_autopeck = a ? atoi(a + 9) != 0 : 0;
    s_jumppress = q ? atoi(q + 10) != 0 : 0;
    return 0;
}
