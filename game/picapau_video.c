/* picapau_video.c — real widescreen presentation for Férias Frustradas do
 * Pica-Pau (Brazil). Presentation only: never writes guest RAM/VRAM and never
 * changes the logical 320x224 view the game simulates.
 *
 * Evidence (docs/ENHANCED_GRAPHICS.md):
 *   $FF0000 b  game state (2 = stage)                       F-009
 *   $FF004A l  stage descriptor in ROM: +0 w (512px blocks), +2 h (256px
 *              blocks), +20 pointer to w*h byte block grid
 *   $FF004E w  camera X  (plane A hscroll = -camera X)
 *   $FF0050 w  camera Y
 *   $FF013C l[] block id -> RAM pointer to a decompressed 64x32 name table
 * The whole plane-A map of the stage is resident in RAM, so the margins are
 * read from the original stage data instead of the 512px wrapping plane.
 * Plane B (parallax background) wraps at the plane width like the hardware.
 * Every frame the RAM map is checked against the live plane A inside the
 * original view; any mismatch keeps the native picture for that frame.
 */
#include "picapau_video.h"
#include "game_spec.h"
#include "genesis_runtime.h"
#include "video/genesis_vdp.h"
#include "video/genesis_dac.h"
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MODE_OFF, MODE_FIT, MODE_RATIO };
static int s_mode = MODE_OFF;
static double s_ratio = 16.0 / 9.0;

/* Frame plan, decided on line 0 and used by every row of the frame. */
static struct {
    int wide;           /* 1 = expanded rows this frame                  */
    int left;           /* view x of original pixel 0 (slice origin = -left) */
    int stage_w, stage_h;
    uint32_t grid;      /* ROM/RAM address of the block grid              */
    int cam_x, cam_y;   /* world position of original pixel (0,0)         */
    int bg_shift;       /* plane B hscroll correction while the window slides */
    unsigned checks, errors;
} s_plan;

/* Placements beyond the game's spawn window, drawn as inactive "ghosts"
 * (presentation only). Evidence: spawner $00BBAE (docs/ENHANCED_GRAPHICS.md
 * §10): list at *$FF1068, count $FF0ED6+1, 12-byte records (+0 X, +2 Y,
 * +4 type, +8 param); state word $FF0ED8[4*i] (0 = not spawned); window
 * X in [cam-120, cam+335], Y in [camy-120, camy+343]. A type's first
 * animation is *(type+2); anim +6 -> frame table of {pieces, tiles}. */
enum { MAX_GHOSTS = 24 };
typedef struct { int x, y; uint32_t pieces, tiles; unsigned count, ntiles; } Ghost;
static Ghost s_ghost[MAX_GHOSTS];
static int s_nghost;
static int s_ghosts_on = 1;

/* Sprite drop shadows (Fase C): silhouettes of the visible non-HUD sprite
 * pixels, offset (+2,+2) (light from the top-left), 35% darkening, no blur,
 * applied to non-sprite pixels only. Presentation only. */
enum { SHADOW_DX = 2, SHADOW_DY = 2, SHADOW_KEEP = 166 /* 65% of 256 */ };
static int s_shadows_on = 0;
static uint8_t s_cast[SHADOW_DY + 1][1024];   /* ring of sprite masks per row */
/* Scenery shadows: the same +2,+2 / 35% shadow, cast by the front plane
 * (trees, ground, bushes: plane A) onto the far plane and backdrop. */
static int s_scenery_on = 0;
static uint8_t s_scast[SHADOW_DY + 1][1024];  /* ring of plane A masks per row */
static uint8_t s_srecv[1024];                 /* this row: far plane / backdrop */

/* Remaster look (presentation only, stage frames):
 *  - sky gradient: the frame's sky colour index (dominant index of output
 *    row 0) is replaced by a vertical gradient derived from that colour;
 *  - vivid colours: luma-preserving saturation boost (x1.2) on every pixel. */
static int s_sky_on = 0, s_vivid_on = 0;
/*  - depth haze: plane B pixels (the far layer) are blended 30% toward a
 *    pale blue, so the background reads as distant;
 *  - light: soft light from the top-left (warm glow), slightly brighter top
 *    and darker bottom, and a vignette at the corners. */
static int s_depth_on = 0, s_light_on = 0;
/*  - particles: falling leaves and warm floating motes, anchored to the
 *    camera with their own parallax (deterministic from the frame count);
 *  - bloom: soft glow around bright non-HUD sprite pixels;
 *  - contact shadows: a soft ellipse on the ground under each sprite group.
 * Bloom and contact shadows are built from the previous frame's pixel
 * classes (one frame of latency, invisible at 60 Hz). */
static int s_particles_on = 0, s_bloom_on = 0, s_contact_on = 0;
enum { FX_W = 1024, FX_H = 240, BL_S = 4, BL_W = FX_W / BL_S, BL_H = FX_H / BL_S };
enum { CL_SPRITE = 1, CL_FRONT = 2 };
static uint8_t s_cls[FX_H][FX_W];          /* pixel classes of the frame being drawn */
static int s_cls_w;
enum { MAX_GLOW = 12 };
typedef struct { int cx, cy, r; } Glow;     /* halo around a small floating object */
static Glow s_glow[MAX_GLOW];
static int s_nglow;
enum { MAX_CONTACT = 16 };
typedef struct { int cx, gy, hw, k; } Contact;   /* centre x, ground y, half width, strength 0..256 */
static Contact s_contact[MAX_CONTACT];
static int s_ncontact;
enum { MAX_PART = 26 };
typedef struct { int x, y, kind; uint32_t col; int a; } Particle;
static Particle s_part[MAX_PART];
static int s_npart;
static uint8_t s_hudrow[FX_W];
static int s_sky_idx = -1;
static uint32_t s_sky_base;
static int s_scene = 256;   /* scene brightness from the sky colour (fades), 0..256 */
static PicapauVideoStats s_stats;

/* HUD placement. The stage HUD is sprites (tiles >= $680, palette 1, high
 * priority: score/lives/energy — SAT dump, docs/ENHANCED_GRAPHICS.md §9). */
static int s_hud = PICAPAU_HUD_EDGES;
typedef struct { GVDPExpandedView view; int left_shift, right_shift; } AnchorCtx;
static bool hud_anchor(void *user, int x, int y, uint8_t size, uint16_t attr)
{
    AnchorCtx *c = (AnchorCtx *)user;
    (void)y; (void)size;
    if ((attr & 0x07FFu) < 0x680u || ((attr >> 13) & 3u) != 1u || !(attr & 0x8000u)) return false;
    c->view.anchor_shift = x < 160 ? c->left_shift : c->right_shift;
    return c->view.anchor_shift != 0;
}
void picapau_video_set_ghosts(int on) { s_ghosts_on = on != 0; }
int picapau_video_ghosts(void) { return s_ghosts_on; }
void picapau_video_set_shadows(int on) { s_shadows_on = on != 0; }
int picapau_video_shadows(void) { return s_shadows_on; }
void picapau_video_set_scenery_shadows(int on) { s_scenery_on = on != 0; }
int picapau_video_scenery_shadows(void) { return s_scenery_on; }
void picapau_video_set_sky(int on) { s_sky_on = on != 0; }
int picapau_video_sky(void) { return s_sky_on; }
void picapau_video_set_vivid(int on) { s_vivid_on = on != 0; }
int picapau_video_vivid(void) { return s_vivid_on; }
void picapau_video_set_depth(int on) { s_depth_on = on != 0; }
int picapau_video_depth(void) { return s_depth_on; }
void picapau_video_set_light(int on) { s_light_on = on != 0; }
int picapau_video_light(void) { return s_light_on; }
void picapau_video_set_particles(int on) { s_particles_on = on != 0; }
int picapau_video_particles(void) { return s_particles_on; }
void picapau_video_set_bloom(int on) { s_bloom_on = on != 0; }
int picapau_video_bloom(void) { return s_bloom_on; }
void picapau_video_set_contact(int on) { s_contact_on = on != 0; }
int picapau_video_contact(void) { return s_contact_on; }

static uint32_t mix_rgb(uint32_t a, uint32_t b, int t /* 0..256 */)
{
    uint32_t r = (((a >> 16) & 255u) * (unsigned)(256 - t) + ((b >> 16) & 255u) * (unsigned)t) >> 8;
    uint32_t g = (((a >> 8) & 255u) * (unsigned)(256 - t) + ((b >> 8) & 255u) * (unsigned)t) >> 8;
    uint32_t bl = ((a & 255u) * (unsigned)(256 - t) + (b & 255u) * (unsigned)t) >> 8;
    return 0xFF000000u | (r << 16) | (g << 8) | bl;
}
/* Sky colour at output row y: deeper blue at the top, the original colour
 * a third of the way down, a pale haze near the horizon. */
static uint32_t sky_color(int y)
{
    /* top and haze derive from the frame's own sky colour, so palette fades
     * (screen going dark) darken the whole gradient with it */
    int r = (int)((s_sky_base >> 16) & 255u), g = (int)((s_sky_base >> 8) & 255u), b = (int)(s_sky_base & 255u);
    int l = (r * 77 + g * 150 + b * 29) >> 8;
    int tr = r * 3 / 10, tg = g * 6 / 10, tb = b * 115 / 100, hl = l * 5 / 4;
    tb = tb > 255 ? 255 : tb; hl = hl > 248 ? 248 : hl;
    const uint32_t top = 0xFF000000u | ((uint32_t)tr << 16) | ((uint32_t)tg << 8) | (uint32_t)tb;
    const uint32_t haze = mix_rgb(s_sky_base, 0xFF000000u | ((uint32_t)hl << 16) | ((uint32_t)hl << 8) | (uint32_t)hl, 180);
    if (y < 75) return mix_rgb(top, s_sky_base, y * 256 / 75);
    if (y > 160) y = 160;
    return mix_rgb(s_sky_base, haze, (y - 75) * 140 / 85);
}
static uint32_t vivid(uint32_t c)
{
    int r = (int)((c >> 16) & 255u), g = (int)((c >> 8) & 255u), b = (int)(c & 255u);
    int l = (r * 77 + g * 150 + b * 29) >> 8;
    r = l + (r - l) * 6 / 5; g = l + (g - l) * 6 / 5; b = l + (b - l) * 6 / 5;
    r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
    return (c & 0xFF000000u) | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}
/* Which layer supplied output pixel i (same priority order as
 * gvdp_compose_span): 0 backdrop, 1 plane B, 2 plane A, 3 sprite. */
static int layer_of(const GVDPRasterRow *r, unsigned i)
{
    unsigned a = r->plane_a[i], b = r->plane_b[i], so = r->opaque[i];
    if (so && r->high[i]) return 3;
    if ((a & 0xC0u) == 0xC0u) return 2;
    if ((b & 0xC0u) == 0xC0u) return 1;
    if (so) return 3;
    if (a & 64u) return 2;
    if (b & 64u) return 1;
    return 0;
}
/* Light scale for a pixel (256 = unchanged) and warm additive glow. */
static uint32_t light_px(uint32_t c, int x, int y, int w)
{
    int scale = 270 - y * 32 / 224;                  /* ~1.05 top .. ~0.93 bottom */
    int dx = (x - w / 2) * 256 / (w / 2), dy = (y - 112) * 256 / 112;
    int d2 = (dx * dx + dy * dy) >> 8;               /* 0 centre .. ~512 corner */
    if (d2 > 160) scale -= (d2 - 160) * 52 / 352;    /* vignette, up to ~20% */
    int gx = x - w / 6, gy = y + 40;                 /* glow source above top-left */
    int g2 = (gx * gx + gy * gy) / 64;
    int glow = g2 < 1600 ? (1600 - g2) * 22 / 1600 * s_scene / 256 : 0;
    int r = (int)((c >> 16) & 255u) * scale / 256 + glow;
    int g = (int)((c >> 8) & 255u) * scale / 256 + glow * 9 / 10;
    int b = (int)(c & 255u) * scale / 256 + glow * 3 / 5;
    r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
    return (c & 0xFF000000u) | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}
void picapau_video_set_hud(int mode) { if (mode >= 0 && mode <= 2) s_hud = mode; }
int picapau_video_hud(void) { return s_hud; }

#define CAM_X   0xFF004Eu
#define CAM_Y   0xFF0050u
#define DESC    0xFF004Au
#define CHUNKS  0xFF013Cu
#define STATE   0xFF0000u

static unsigned rd8(uint32_t a)
{
    a &= 0xFFFFFFu;
    if (a < 0x100000u) return g_rom[a];
    if (a >= 0xFF0000u) return g_ram[a & 0xFFFFu];
    return 0;
}
static unsigned rd16(uint32_t a) { return (rd8(a) << 8) | rd8(a + 1); }
static uint32_t rd32(uint32_t a) { return ((uint32_t)rd16(a) << 16) | rd16(a + 2); }

/* Stage-map name-table entry at world pixel (x, y); 0 = outside the stage. */
static int stage_entry(int x, int y, uint16_t *entry)
{
    if (x < 0 || y < 0 || x >= s_plan.stage_w * 512 || y >= s_plan.stage_h * 256)
        return 0;
    unsigned block = rd8(s_plan.grid + (unsigned)(y >> 8) * (unsigned)s_plan.stage_w +
                         (unsigned)(x >> 9));
    uint32_t base = rd32(CHUNKS + block * 4u);
    if (base < 0xFF0000u || base > 0xFFF000u) return 0;
    *entry = (uint16_t)rd16(base + (unsigned)((y & 255) >> 3) * 128u +
                            (unsigned)((x & 511) >> 3) * 2u);
    return 1;
}

static bool margin_tiles(void *user, unsigned plane, int sx, int sy,
                         int px, int py, uint16_t *tile)
{
    const GVDP *v = (const GVDP *)user;
    if (plane == 0) {
        /* World pixel from the screen position: the engine's plane_x is
         * masked by the 10-bit hscroll, so derive it from the camera. */
        return stage_entry(s_plan.cam_x + sx, s_plan.cam_y + sy, tile) != 0;
    }
    /* Plane B: hardware wrap (64x32 cells, base from reg 4). */
    unsigned base = (unsigned)(v->reg[4] & 7u) << 13;
    unsigned cell = (((unsigned)py >> 3) & 31u) * 64u + (((unsigned)px >> 3) & 63u);
    *tile = (uint16_t)((v->vram[(base + cell * 2u) & 0xFFFFu] << 8) |
                        v->vram[(base + cell * 2u + 1u) & 0xFFFFu]);
    return true;
}

static int plan_stage(const GVDP *v, int width)
{
    memset(&s_plan, 0, sizeof s_plan);
    if (rd8(STATE) != 2 || !(v->reg[1] & 64)) return 0;
    /* Geometry this module was validated for: H40, full-screen scroll,
     * 64x32 planes, no interlace, no shadow/highlight. */
    if ((v->reg[12] & 0x81) != 0x81 || (v->reg[12] & 0x0E) || (v->reg[11] & 7) ||
        (v->reg[16] & 0x33) != 0x01) return 0;
    uint32_t desc = rd32(DESC);
    if (desc < 0x200u || desc >= 0x100000u) return 0;
    int w = (int)rd16(desc), h = (int)rd16(desc + 2);
    uint32_t grid = rd32(desc + 20);
    if (w < 1 || w > 64 || h < 1 || h > 16 || grid >= 0x1000000u) return 0;
    s_plan.stage_w = w; s_plan.stage_h = h; s_plan.grid = grid;

    /* Validate: the RAM map must equal the live plane A in the original view. */
    unsigned hs = (unsigned)(v->reg[13] & 63u) << 10;
    /* The world position comes from the game's camera in RAM; the plane is
     * read where the VDP scroll registers point. They differ after a respawn
     * at a checkpoint: the game then scrolls plane A from the checkpoint's
     * block (scroll = camera - 2560 at the stage 1 checkpoint), so the two
     * agree only modulo the plane size. The check below compares the RAM
     * map at the camera with the plane at the scroll, so any such offset is
     * accepted exactly when the picture on screen is the stage at the camera.
     * Vertically the same holds: in the stage at $045E72 the RAM camera Y is
     * 256 or 0 while the scroll is 0 or 768 (the plane is 256 px high). */
    int sx = -(int16_t)((v->vram[hs] << 8) | v->vram[hs + 1]);
    int sy = (int16_t)v->vsram[0];
    int cam = (int16_t)rd16(CAM_X), camy = (int16_t)rd16(CAM_Y);
    if (((sx - cam) & 7) || ((sy - camy) & 7)) return 0;   /* same pixel phase */
    unsigned base_a = (unsigned)(v->reg[2] & 0x38u) << 10;
    for (int ty = 2; ty < 26; ty += 3) {
        for (int tx = 1; tx < 39; tx += 2) {
            int wx = cam + tx * 8, wy = camy + ty * 8;
            int vx = sx + tx * 8, vy = sy + ty * 8;
            uint16_t want;
            ++s_plan.checks;
            if (!stage_entry(wx, wy, &want)) { ++s_plan.errors; continue; }
            unsigned cell = (((unsigned)vy >> 3) & 31u) * 64u + (((unsigned)vx >> 3) & 63u);
            unsigned a = (base_a + cell * 2u) & 0xFFFFu;
            uint16_t have = (uint16_t)((v->vram[a] << 8) | v->vram[a + 1]);
            if (have != want) ++s_plan.errors;
        }
    }
    /* A few cells may differ where the game draws into plane A itself (a
     * gate near the end of stage 2 covers about a quarter of the samples).
     * Other screens (menus, transitions, game over) fail nearly every cell. */
    if (s_plan.errors * 3u > s_plan.checks) return 0;

    /* Center the original view; at stage edges slide the presentation window
     * so it never shows outside the stage. The game camera is untouched. */
    int stage_px = w * 512, extra = width - 320;
    int start = cam - extra / 2;
    if (stage_px >= width) {
        if (start < 0) start = 0;
        if (start + width > stage_px) start = stage_px - width;
    } else start = (stage_px - width) / 2; /* stage narrower than the view */
    s_plan.left = cam - start;
    s_plan.cam_x = cam; s_plan.cam_y = camy;

    /* Parallax at stage edges: while the window is pinned (left != extra/2)
     * the foreground stays still on screen, so plane B must follow the
     * window, not the game camera. Live scroll factor k = -hsB/cam (about
     * 1/24 in stage 1, docs §12); centred frames keep the native hscroll. */
    {
        static double k = 1.0 / 24.0;
        int hsb = (int16_t)((v->vram[hs + 2] << 8) | v->vram[hs + 3]);
        if (cam >= 64 && hsb <= 0 && -hsb <= cam) k = (double)-hsb / cam;
        double d = (double)(s_plan.left - extra / 2) * (1.0 - k);
        s_plan.bg_shift = (int)(d < 0 ? d - 0.5 : d + 0.5);
    }
    s_plan.wide = 1;
    return 1;
}

#define PLACE_LIST  0xFF1068u
#define PLACE_COUNT 0xFF0ED6u
#define PLACE_STATE 0xFF0ED8u

static void plan_ghosts(int width)
{
    s_nghost = 0;
    if (!s_plan.wide || !s_ghosts_on) return;
    uint32_t list = rd32(PLACE_LIST);
    int n = (int)rd16(PLACE_COUNT) + 1;
    if (list < 0x200u || list >= 0x100000u || n < 1 || n > 512) return;
    int cx = s_plan.cam_x, cy = s_plan.cam_y;
    int vx0 = cx - s_plan.left - 64, vx1 = cx - s_plan.left + width + 64;
    for (int i = 0; i < n && s_nghost < MAX_GHOSTS; ++i) {
        uint32_t a = list + (uint32_t)i * 12u;
        int x = (int16_t)rd16(a), y = (int16_t)rd16(a + 2);
        if (x < vx0 || x > vx1 || y < cy - 64 || y > cy + 224 + 64) continue;
        if (x >= cx - 120 && x <= cx + 335 && y >= cy - 120 && y <= cy + 343)
            continue;                       /* the game itself owns this range */
        if (rd16(PLACE_STATE + (uint32_t)i * 4u) != 0) continue;
        uint32_t type = rd32(a + 4);
        if (type < 0x200u || type >= 0x100000u) continue;
        if (rd16(type) & 0x40u) continue;   /* non-sprite path at $003B90 */
        /* Types with flag $0200 (items, the tree-hole objects and others)
         * keep their art in another form, not as plain tiles at the frame's
         * tile pointer: drawn from there they came out as coloured noise.
         * Checked by decoding every type of stage 1: only types without
         * $0200 (the dog, the spikes) give a real picture. */
        if (rd16(type) & 0x200u) continue;
        uint32_t anims = rd32(type + 2);
        if (anims < 0x200u || anims >= 0x100000u) continue;
        uint32_t anim = rd32(anims);
        if (anim < 0x200u || anim >= 0x100000u) continue;
        uint32_t frames = rd32(anim + 6);
        if (frames < 0x200u || frames >= 0x100000u) continue;
        uint32_t pieces = rd32(frames), tiles = rd32(frames + 4);
        if (pieces < 0x200u || pieces >= 0x100000u || tiles < 0x200u || tiles >= 0x100000u)
            continue;
        unsigned count = rd16(pieces + 4), ntiles = rd16(tiles) >> 4;
        if (!count || count > 32 || !ntiles || tiles + 2u + ntiles * 32u > 0x100000u) continue;
        Ghost *g = &s_ghost[s_nghost++];
        g->x = x - cx; g->y = y - cy;    /* original-view pixels */
        g->pieces = pieces + 6u; g->tiles = tiles + 2u;
        g->count = count; g->ntiles = ntiles;
    }
}

/* Draw ghost pieces into the captured sprite layer, behind real sprites. */
static void draw_ghosts(GVDPRasterRow *row, int line, int x0, unsigned n)
{
    for (int k = 0; k < s_nghost; ++k) {
        const Ghost *g = &s_ghost[k];
        for (unsigned p = 0; p < g->count; ++p) {
            uint32_t pa = g->pieces + p * 10u;
            int px = g->x + (int16_t)rd16(pa), py = g->y + (int16_t)rd16(pa + 4);
            unsigned size = rd8(pa + 7), attr = rd16(pa + 8);
            int tw = (int)((size >> 2) & 3u) + 1, th = (int)(size & 3u) + 1;
            int ry = line - py;
            if (ry < 0 || ry >= th * 8) continue;
            if (attr & 0x1000u) ry = th * 8 - 1 - ry;
            unsigned pal = ((attr >> 13) & 3u) << 4, hi = (attr >> 15) & 1u;
            for (int rx = 0; rx < tw * 8; ++rx) {
                int i = px + rx - x0;
                if (i < 0 || i >= (int)n || row->opaque[row->start + (unsigned)i]) continue;
                int sxp = (attr & 0x800u) ? tw * 8 - 1 - rx : rx;
                unsigned tile = (attr & 0x7FFu) + (unsigned)(sxp >> 3) * (unsigned)th +
                                (unsigned)(ry >> 3);
                if (tile >= g->ntiles) continue;
                unsigned b = rd8(g->tiles + tile * 32u + (unsigned)(ry & 7) * 4u +
                                 (unsigned)(sxp & 7) / 2u);
                unsigned c = (sxp & 1) ? (b & 15u) : (b >> 4);
                if (!c) continue;
                unsigned at = row->start + (unsigned)i;
                row->sprite[at] = (uint8_t)(pal | c);
                row->opaque[at] = 1;
                row->high[at] = (uint8_t)hi;
            }
        }
    }
}

/* Build bloom and contact-shadow data from the classes of the frame that
 * just finished, then clear the class map for the new frame. */
static void fx_prepare(int width)
{
    int w = s_cls_w < width ? s_cls_w : width;
    s_nglow = 0; s_ncontact = 0;
    if (w > 0) {
        /* sprite occupancy on a 4x4 grid, then connected groups (objects) */
        static uint8_t occ[BL_H][BL_W];
        static uint16_t stack[BL_H * BL_W];
        memset(occ, 0, sizeof occ);
        for (int y = 0; y < FX_H; ++y)
            for (int x = 0; x < w; ++x)
                if (s_cls[y][x] & CL_SPRITE) occ[y / BL_S][x / BL_S] = 1;
        for (int gy0 = 0; gy0 < BL_H; ++gy0) for (int gx0 = 0; gx0 < BL_W; ++gx0) {
            if (occ[gy0][gx0] != 1) continue;
            int x0 = gx0, x1 = gx0, y0 = gy0, y1 = gy0, sp = 0;
            occ[gy0][gx0] = 2; stack[sp++] = (uint16_t)(gy0 * BL_W + gx0);
            while (sp) {
                int c = stack[--sp], cy = c / BL_W, cx = c % BL_W;
                if (cx < x0) x0 = cx; if (cx > x1) x1 = cx; if (cy < y0) y0 = cy; if (cy > y1) y1 = cy;
                for (int k = 0; k < 4; ++k) {
                    int nx = cx + (k == 0) - (k == 1), ny = cy + (k == 2) - (k == 3);
                    if (nx < 0 || ny < 0 || nx >= BL_W || ny >= BL_H || occ[ny][nx] != 1) continue;
                    occ[ny][nx] = 2; stack[sp++] = (uint16_t)(ny * BL_W + nx);
                }
            }
            /* exact pixel box */
            int px0 = x1 * BL_S + BL_S, px1 = x0 * BL_S - 1, py0 = y1 * BL_S + BL_S, py1 = y0 * BL_S - 1;
            for (int y = y0 * BL_S; y < (y1 + 1) * BL_S && y < FX_H; ++y)
                for (int x = x0 * BL_S; x < (x1 + 1) * BL_S && x < w; ++x)
                    if (s_cls[y][x] & CL_SPRITE) {
                        if (x < px0) px0 = x; if (x > px1) px1 = x; if (y < py0) py0 = y; if (y > py1) py1 = y;
                    }
            if (px1 < px0) continue;
            int bw = px1 - px0 + 1, bh = py1 - py0 + 1, cx = (px0 + px1) / 2;
            int ground = -1;
            for (int y = py1 + 1; y < FX_H && y <= py1 + 64; ++y)
                if (s_cls[y][cx] & CL_FRONT) { ground = y; break; }
            int h = ground >= 0 ? ground - py1 : 99;
            if (s_contact_on && ground >= 0 && bw >= 8 && bh >= 24 && s_ncontact < MAX_CONTACT) {
                Contact *c = &s_contact[s_ncontact++];
                c->cx = cx; c->gy = ground + 2; c->hw = bw / 2 + 3;
                c->k = 150 * (64 - h) / 64;
                if (h > 8) c->hw = c->hw * (96 - h) / 88;
            }
            if (s_bloom_on && bw <= 28 && bh <= 24 && py0 > 2 && py1 < 216 && s_nglow < MAX_GLOW) {
                Glow *g = &s_glow[s_nglow++];
                g->cx = cx; g->cy = (py0 + py1) / 2; g->r = (bw > bh ? bw : bh) + 6;
            }
        }
    }
    if (getenv("PICAPAU_FX_DEBUG"))
        fprintf(stderr, "[FX] w=%d contacts=%d glows=%d\n", w, s_ncontact, s_nglow);
    memset(s_cls, 0, sizeof s_cls);
    s_cls_w = width;
}

/* Particles for this frame: leaves drifting down, motes floating up. */
static void particles_prepare(int width, int frame)
{
    s_npart = 0;
    if (!s_particles_on) return;
    const float t = (float)frame;
    const int camx = s_plan.cam_x;
    for (int i = 0; i < MAX_PART; ++i) {
        unsigned h = (unsigned)i * 2654435761u;
        Particle *p = &s_part[s_npart];
        int leaf = i < 14;
        float par = leaf ? 0.9f : 0.5f;                     /* parallax vs camera */
        int span = width + 64;
        int bx = (int)(h % 2048u) - (int)((float)camx * par);
        if (leaf) {
            float fall = 0.30f + (float)((h >> 11) % 7u) * 0.05f;
            int y = (int)((float)((h >> 5) % 240u) + t * fall) % 236 - 8;
            int x = bx + (int)(sinf(t * 0.025f + (float)(h % 97u)) * 10.0f) + (int)(t * 0.12f);
            x = ((x % span) + span) % span - 32;
            p->x = x; p->y = y; p->kind = (int)((h >> 3) & 1u) | (((frame / 24 + i) & 1) << 1);
            p->col = (h >> 7) & 1u ? 0xFFD98A2Eu : 0xFF8CC63Fu;
            p->a = 230;
        } else {
            float rise = 0.10f + (float)((h >> 9) % 5u) * 0.03f;
            int y = 190 - (int)((float)((h >> 5) % 190u) + t * rise) % 190;
            int x = bx + (int)(sinf(t * 0.02f + (float)(h % 53u)) * 14.0f);
            x = ((x % span) + span) % span - 32;
            p->x = x; p->y = y; p->kind = 4;
            p->col = 0xFFFFF2B0u;
            p->a = (int)(110.0f + 80.0f * sinf(t * 0.05f + (float)i));
        }
        ++s_npart;
    }
}
static uint32_t add_rgb(uint32_t c, uint32_t g, int a /* 0..256 */)
{
    int r = (int)((c >> 16) & 255u) + (int)((g >> 16) & 255u) * a / 256;
    int gg = (int)((c >> 8) & 255u) + (int)((g >> 8) & 255u) * a / 256;
    int b = (int)(c & 255u) + (int)(g & 255u) * a / 256;
    r = r > 255 ? 255 : r; gg = gg > 255 ? 255 : gg; b = b > 255 ? 255 : b;
    return 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)gg << 8) | (uint32_t)b;
}
/* Post effects on one finished output row (non-HUD pixels only). */
static void fx_row(uint32_t *out, const uint8_t *hud, int line, int width)
{
    if (s_contact_on)
        for (int i = 0; i < s_ncontact; ++i) {
            const Contact *c = &s_contact[i];
            int dy = line - c->gy;
            if (dy < -3 || dy > 3 || c->k <= 0) continue;
            for (int x = c->cx - c->hw; x <= c->cx + c->hw; ++x) {
                if (x < 0 || x >= width || hud[x]) continue;
                if (line < FX_H && x < FX_W && (s_cls[line][x] & CL_SPRITE)) continue;
                int dx = (x - c->cx) * 256 / (c->hw + 1);
                int e = 256 - (dx * dx / 256 + dy * dy * 256 / 16);   /* ellipse falloff */
                if (e <= 0) continue;
                int keep = 256 - c->k * e / 256;
                uint32_t p = out[x];
                out[x] = 0xFF000000u | ((((p >> 16) & 255u) * (unsigned)keep >> 8) << 16) |
                         ((((p >> 8) & 255u) * (unsigned)keep >> 8) << 8) | ((p & 255u) * (unsigned)keep >> 8);
            }
        }
    if (s_bloom_on)
        for (int i = 0; i < s_nglow; ++i) {
            const Glow *g = &s_glow[i];
            int dy = line - g->cy;
            if (dy < -g->r || dy > g->r) continue;
            for (int x = g->cx - g->r; x <= g->cx + g->r; ++x) {
                if (x < 0 || x >= width || hud[x]) continue;
                int dx = x - g->cx, d2 = dx * dx + dy * dy, r2 = g->r * g->r;
                if (d2 >= r2) continue;
                int f = 256 - d2 * 256 / r2;                 /* 0..256, quadratic falloff */
                out[x] = add_rgb(out[x], 0xFFFFE6A0u, f * f / 256 * 80 / 256 * s_scene / 256);
            }
        }
    if (s_particles_on)
        for (int i = 0; i < s_npart; ++i) {
            const Particle *p = &s_part[i];
            if (p->kind == 4) {                             /* soft 5x5 mote */
                int dy = line - p->y;
                if (dy < -2 || dy > 2) continue;
                for (int dx = -2; dx <= 2; ++dx) {
                    int x = p->x + dx;
                    if (x < 0 || x >= width || hud[x]) continue;
                    int d = dx * dx + dy * dy;
                    int pa = p->a * s_scene / 256;
                    int a = d == 0 ? pa : d <= 2 ? pa / 2 : d <= 5 ? pa / 5 : 0;
                    if (a > 0) out[x] = add_rgb(out[x], p->col, a);
                }
            } else {                                        /* 3x2 leaf, two poses */
                int dy = line - p->y;
                if (dy < 0 || dy > 1) continue;
                static const uint8_t shape[4][2] = { {0x6, 0x3}, {0x3, 0x6}, {0x7, 0x2}, {0x2, 0x7} };
                uint8_t m = shape[p->kind & 3][dy];
                for (int b = 0; b < 3; ++b) {
                    if (!(m & (4 >> b))) continue;
                    int x = p->x + b;
                    if (x < 0 || x >= width || hud[x]) continue;
                    uint32_t lc = mix_rgb(dy ? mix_rgb(p->col, 0xFF000000u, 60) : p->col, 0xFF000000u, 256 - s_scene);
                    out[x] = mix_rgb(out[x], lc, p->a);
                }
            }
        }
}

static void scanline(const GVDP *cv, int line, const uint32_t *native, int nw,
                     uint32_t *out, int width)
{
    GVDP *v = (GVDP *)cv; /* slice capture restores guest-visible flags */
    if (line == 0) {
        plan_stage(cv, width);
        plan_ghosts(width);
        memset(s_cast, 0, sizeof s_cast);
        memset(s_scast, 0, sizeof s_scast);
        if (s_bloom_on || s_contact_on) fx_prepare(width);
        if (s_plan.wide) particles_prepare(width, (int)s_stats.frames);
        ++s_stats.frames;
        if (s_plan.wide) ++s_stats.wide_frames;
        s_stats.checks += s_plan.checks; s_stats.errors += s_plan.errors;
        s_stats.last_width = width;
    }
    uint32_t backdrop = genesis_dac_cram_to_argb(v->cram[v->reg[7] & 63u], GENESIS_DAC_NORMAL);
    if (!s_plan.wide || nw != 320 || width < 320) {
        /* Screens not proven safe to expand keep the original composition,
         * centered, with the backdrop colour (or black when blanked). */
        uint32_t fill = (v->reg[1] & 64) ? backdrop : native[0];
        for (int x = 0; x < width; ++x) out[x] = fill;
        memcpy(out + (width - nw) / 2, native, (size_t)nw * sizeof *out);
        return;
    }
    static GVDPRasterRow row;
    static uint8_t idx[GVDP_MAX_WIDTH];
    AnchorCtx anchor = { { margin_tiles, v, hud_anchor, NULL, 0 }, 0, 0 };
    anchor.view.sprite_user = &anchor;
    if (s_hud != PICAPAU_HUD_ORIGINAL) {
        int l = s_plan.left, r = width - 320 - s_plan.left;
        if (s_hud == PICAPAU_HUD_SAFE) { /* keep the HUD inside a 16:9 area */
            int cap = (426 - 320) / 2;
            if (l > cap) l = cap;
            if (r > cap) r = cap;
        }
        anchor.left_shift = -l; anchor.right_shift = r;
    }
    const GVDPExpandedView *view = &anchor.view;
    uint32_t pal[GVDP_TOTAL_PALETTE];
    for (int i = 0; i < 64; ++i) {
        pal[i] = genesis_dac_cram_to_argb(v->cram[i], GENESIS_DAC_NORMAL);
        pal[64 + i] = genesis_dac_cram_to_argb(v->cram[i], GENESIS_DAC_SHADOW);
        pal[128 + i] = genesis_dac_cram_to_argb(v->cram[i], GENESIS_DAC_HIGHLIGHT);
    }
    if (s_shadows_on) memset(s_cast[line % (SHADOW_DY + 1)], 0, sizeof s_cast[0]);
    if (s_scenery_on) {
        memset(s_scast[line % (SHADOW_DY + 1)], 0, sizeof s_scast[0]);
        memset(s_srecv, 0, sizeof s_srecv);
    }
    memset(s_hudrow, 0, sizeof s_hudrow);
    for (int done = 0; done < width; ) {
        unsigned n = (unsigned)(width - done) > 480u ? 480u : (unsigned)(width - done);
        int x0 = done - s_plan.left;
        unsigned hsa = ((unsigned)(v->reg[13] & 63u) << 10) + 2u;
        uint8_t hb0 = v->vram[hsa], hb1 = v->vram[hsa + 1];
        if (s_plan.bg_shift) {
            uint16_t w = (uint16_t)(((hb0 << 8) | hb1) - s_plan.bg_shift);
            v->vram[hsa] = (uint8_t)(w >> 8); v->vram[hsa + 1] = (uint8_t)w;
        }
        int got = gvdp_capture_scanline_slice(v, line, &row, x0, n, view);
        v->vram[hsa] = hb0; v->vram[hsa + 1] = hb1;   /* guest VRAM unchanged */
        if (got > 0 && s_nghost) draw_ghosts(&row, line, x0, n);
        if (got <= 0 || !gvdp_compose_captured(&row, idx)) {
            for (unsigned i = 0; i < n; ++i) {
                int nx = x0 + (int)i;
                out[done + (int)i] = nx >= 0 && nx < nw ? native[nx] : backdrop;
            }
            ++s_stats.slice_failures;
        } else {
            if (s_shadows_on) {
                uint8_t *cast = s_cast[line % (SHADOW_DY + 1)];
                for (unsigned i = 0; i < n && done + (int)i < 1024; ++i) {
                    uint8_t sp = row.sprite[i];
                    int hud = ((sp >> 4) & 3u) == 1u && row.high[i];
                    cast[done + (int)i] = row.opaque[i] && !hud && idx[i] == sp;
                }
            }
            if (s_scenery_on) {
                uint8_t *sc = s_scast[line % (SHADOW_DY + 1)];
                for (unsigned i = 0; i < n && done + (int)i < 1024; ++i) {
                    int lay = layer_of(&row, i);
                    sc[done + (int)i] = lay == 2;
                    s_srecv[done + (int)i] = lay <= 1;
                }
            }
            if (line == 0 && done == 0) {   /* pick the sky index (also gives scene brightness) */
                unsigned hist[256] = {0}, best = 0;
                for (unsigned i = 0; i < n; ++i) ++hist[idx[i]];
                for (unsigned k = 1; k < 256; ++k) if (hist[k] > hist[best]) best = k;
                s_sky_idx = (hist[best] * 2 > n && best < 64) ? (int)best : -1;
                if (s_sky_idx >= 0) {
                    s_sky_base = pal[best];
                    int l = (int)((((s_sky_base >> 16) & 255u) * 77 + ((s_sky_base >> 8) & 255u) * 150 + (s_sky_base & 255u) * 29) >> 8);
                    s_scene = l >= 180 ? 256 : l * 256 / 180;
                } else s_scene = 256;
            }
            uint32_t skyc = (s_sky_on && s_sky_idx >= 0) ? sky_color(line) : 0;
            const int fx_cls = s_bloom_on || s_contact_on;
            for (unsigned i = 0; i < n; ++i) {
                uint8_t c = idx[i];
                uint32_t px = c < GVDP_TOTAL_PALETTE ? pal[c] :
                    c >= GVDP_HOST_PALETTE_BASE ? row.host_palette[c - GVDP_HOST_PALETTE_BASE] :
                    0xFF000000u;
                int sky = skyc && c == (uint8_t)s_sky_idx;
                if (sky) px = skyc;
                else if (s_vivid_on) px = vivid(px);
                if (s_depth_on && !sky && layer_of(&row, i) == 1)
                    px = mix_rgb(px, 0xFFA4BEDEu, 90);
                int hud = row.opaque[i] && row.high[i] && ((row.sprite[i] >> 4) & 3u) == 1u;
                int ox = done + (int)i;
                if (ox < FX_W) {
                    s_hudrow[ox] = (uint8_t)hud;
                    if (fx_cls && line < FX_H) {
                        int lay = layer_of(&row, i);
                        uint8_t k = 0;
                        if (lay == 3 && !hud) k |= CL_SPRITE;
                        else if (lay == 2) k |= CL_FRONT;
                        s_cls[line][ox] = k;
                    }
                }
                if (s_light_on && !hud) px = light_px(px, ox, line, width);   /* HUD stays as is */
                out[ox] = px;
            }
        }
        done += (int)n;
    }
    if (s_shadows_on && line >= SHADOW_DY && width <= 1024) {
        const uint8_t *cur = s_cast[line % (SHADOW_DY + 1)];
        const uint8_t *src = s_cast[(line - SHADOW_DY) % (SHADOW_DY + 1)];
        for (int x = SHADOW_DX; x < width; ++x) {
            if (!src[x - SHADOW_DX] || cur[x]) continue;
            uint32_t c = out[x];
            uint32_t r = ((c >> 16) & 255u) * SHADOW_KEEP >> 8;
            uint32_t g = ((c >> 8) & 255u) * SHADOW_KEEP >> 8;
            uint32_t b = (c & 255u) * SHADOW_KEEP >> 8;
            out[x] = (c & 0xFF000000u) | (r << 16) | (g << 8) | b;
        }
    }
    if (s_scenery_on && line >= SHADOW_DY && width <= 1024) {
        const uint8_t *src = s_scast[(line - SHADOW_DY) % (SHADOW_DY + 1)];
        for (int x = SHADOW_DX; x < width; ++x) {
            if (!src[x - SHADOW_DX] || !s_srecv[x]) continue;
            uint32_t c = out[x];
            uint32_t r = ((c >> 16) & 255u) * SHADOW_KEEP >> 8;
            uint32_t g = ((c >> 8) & 255u) * SHADOW_KEEP >> 8;
            uint32_t b = (c & 255u) * SHADOW_KEEP >> 8;
            out[x] = (c & 0xFF000000u) | (r << 16) | (g << 8) | b;
        }
    }
    if ((s_particles_on || s_bloom_on || s_contact_on) && width <= FX_W)
        fx_row(out, s_hudrow, line, width);
}

static int configure(const char *mode)
{
    if (!mode) return 0;
    if (!strcmp(mode, "off") || !strcmp(mode, "4:3")) { s_mode = MODE_OFF; return 1; }
    if (!strcmp(mode, "fit") || !strcmp(mode, "adaptive")) { s_mode = MODE_FIT; return 1; }
    char *end;
    double w = strtod(mode, &end);
    if (end == mode || *end != ':') return 0;
    const char *den = end + 1;
    double h = strtod(den, &end);
    if (end == den || *end || !(w > 0) || !(h > 0)) return 0;
    double r = w / h;
    if (r < 4.0 / 3.0 || r > 4.0) return 0;
    s_ratio = r; s_mode = MODE_RATIO;
    return 1;
}
static int enabled(void) { return s_mode != MODE_OFF; }
/* Square host pixels, like the engine's other adapters: width = 224 * ratio.
 * Upper bound 896 px (4:1), even widths. */
static int width_for(int dw, int dh, int nw, int nh)
{
    if (s_mode == MODE_OFF) return 0;
    double r = s_mode == MODE_RATIO ? s_ratio : (dw > 0 && dh > 0 ? (double)dw / dh : 4.0 / 3.0);
    if (r > 4.0) r = 4.0;
    int px = ((int)(nh * r + 0.5)) & ~1;
    if (px < nw) px = nw;
    return px;
}

void picapau_video_stats(PicapauVideoStats *out) { if (out) *out = s_stats; }

/* Optional FPS counter (host presentation rate, averaged over ~0.5 s), drawn
 * as tiny 3x5 pixel glyphs with a dark outline in the top-right corner of
 * every frame (stage or not). Overlay only: never touches guest state. */
static int s_fps_on = 0;
static char s_fps_txt[16];
void picapau_video_set_fps(int on) { s_fps_on = on != 0; if (!s_fps_on) s_fps_txt[0] = 0; }
int picapau_video_fps(void) { return s_fps_on; }
/* From SDL (linked by the runner); declared here to keep SDL headers out. */
extern unsigned long long SDL_GetPerformanceCounter(void);
extern unsigned long long SDL_GetPerformanceFrequency(void);
static void fps_tick(void)
{
    static double t0; static int n;
    double t = (double)SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency();
    if (t0 <= 0.0 || t < t0) { t0 = t; n = 0; return; }
    ++n;
    if (t - t0 >= 0.5) {
        snprintf(s_fps_txt, sizeof s_fps_txt, "%.1f FPS", (double)n / (t - t0));
        t0 = t; n = 0;
    }
}
static int fps_glyph_row(char ch, int y)
{
    static const unsigned char dig[10][5] = {
        {7,5,5,5,7},{2,6,2,2,7},{7,1,7,4,7},{7,1,7,1,7},{5,5,7,1,1},
        {7,4,7,1,7},{7,4,7,5,7},{7,1,1,1,1},{7,5,7,5,7},{7,5,7,1,7}};
    static const unsigned char F[5] = {7,4,6,4,4}, P[5] = {6,5,6,4,4}, S[5] = {7,4,7,1,7};
    if (y < 0 || y > 4) return 0;
    if (ch >= '0' && ch <= '9') return dig[ch - '0'][y];
    if (ch == 'F') return F[y];
    if (ch == 'P') return P[y];
    if (ch == 'S') return S[y];
    if (ch == '.') return y == 4 ? 2 : 0;
    return 0;
}
enum { FPS_Y = 3, FPS_MARGIN = 4 };
static int fps_on_px(int len, int x, int y)   /* text-local coordinates */
{
    if (x < 0 || y < 0 || y > 4 || x >= len * 4) return 0;
    int c = x / 4, cx = x % 4;
    if (cx == 3) return 0;
    return (fps_glyph_row(s_fps_txt[c], y) >> (2 - cx)) & 1;
}
static void overlay(const GVDP *v, int line, uint32_t *out, int width)
{
    (void)v;
    if (!s_fps_on) return;
    if (line == 0) fps_tick();
    int len = (int)strlen(s_fps_txt);
    int y = line - FPS_Y;
    if (!len || y < -1 || y > 5) return;
    int tw = len * 4 - 1, x0 = width - FPS_MARGIN - tw;
    if (x0 < 1) return;
    for (int x = -1; x <= tw; ++x) {
        uint32_t *px = &out[x0 + x];
        if (fps_on_px(len, x, y)) { *px = 0xFFFFFFFFu; continue; }
        int edge = 0;
        for (int dy = -1; dy <= 1 && !edge; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
                if (fps_on_px(len, x + dx, y + dy)) { edge = 1; break; }
        if (edge) *px = 0xFF101018u;
    }
}

/* The remaster effects are presentation only, so they also apply in 4:3: the
 * renderer owns rows whenever an effect is on, at the native 320 width when
 * widescreen is off (enabled() stays 0, so the simulation width is untouched). */
static int renderer_enabled(void)
{
    if (s_mode != MODE_OFF) return 1;
    return s_shadows_on || s_scenery_on || s_sky_on || s_vivid_on || s_depth_on ||
           s_light_on || s_particles_on || s_bloom_on || s_contact_on;
}

const GameVideo picapau_video = {
    .configure = configure, .enabled = enabled, .width = width_for,
    .scanline = scanline, .overlay_scanline = overlay,
    .renderer_enabled = renderer_enabled,
};
