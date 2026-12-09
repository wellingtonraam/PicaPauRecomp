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

/* Remaster look (presentation only, stage frames):
 *  - sky gradient: the frame's sky colour index (dominant index of output
 *    row 0) is replaced by a vertical gradient derived from that colour;
 *  - vivid colours: luma-preserving saturation boost (x1.2) on every pixel. */
static int s_sky_on = 0, s_vivid_on = 0;
static int s_sky_idx = -1;
static uint32_t s_sky_base;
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
void picapau_video_set_sky(int on) { s_sky_on = on != 0; }
int picapau_video_sky(void) { return s_sky_on; }
void picapau_video_set_vivid(int on) { s_vivid_on = on != 0; }
int picapau_video_vivid(void) { return s_vivid_on; }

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
    const uint32_t top = 0xFF2F6FD8u, haze = 0xFFE8F1F6u;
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
    int cam = -(int16_t)((v->vram[hs] << 8) | v->vram[hs + 1]);
    int camy = (int16_t)v->vsram[0];
    if ((cam & 0xFFFF) != (int)rd16(CAM_X)) return 0;
    unsigned base_a = (unsigned)(v->reg[2] & 0x38u) << 10;
    for (int ty = 2; ty < 26; ty += 3) {
        for (int tx = 1; tx < 39; tx += 2) {
            int wx = cam + tx * 8, wy = camy + ty * 8;
            uint16_t want;
            ++s_plan.checks;
            if (!stage_entry(wx, wy, &want)) { ++s_plan.errors; continue; }
            unsigned cell = (((unsigned)wy >> 3) & 31u) * 64u + (((unsigned)wx >> 3) & 63u);
            unsigned a = (base_a + cell * 2u) & 0xFFFFu;
            uint16_t have = (uint16_t)((v->vram[a] << 8) | v->vram[a + 1]);
            if (have != want) ++s_plan.errors;
        }
    }
    if (s_plan.errors) return 0;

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

static void scanline(const GVDP *cv, int line, const uint32_t *native, int nw,
                     uint32_t *out, int width)
{
    GVDP *v = (GVDP *)cv; /* slice capture restores guest-visible flags */
    if (line == 0) {
        plan_stage(cv, width);
        plan_ghosts(width);
        memset(s_cast, 0, sizeof s_cast);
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
            if (s_sky_on && line == 0 && done == 0) {   /* pick the sky index */
                unsigned hist[256] = {0}, best = 0;
                for (unsigned i = 0; i < n; ++i) ++hist[idx[i]];
                for (unsigned k = 1; k < 256; ++k) if (hist[k] > hist[best]) best = k;
                s_sky_idx = (hist[best] * 2 > n && best < 64) ? (int)best : -1;
                if (s_sky_idx >= 0) s_sky_base = pal[best];
            }
            uint32_t skyc = (s_sky_on && s_sky_idx >= 0) ? sky_color(line) : 0;
            for (unsigned i = 0; i < n; ++i) {
                uint8_t c = idx[i];
                uint32_t px = c < GVDP_TOTAL_PALETTE ? pal[c] :
                    c >= GVDP_HOST_PALETTE_BASE ? row.host_palette[c - GVDP_HOST_PALETTE_BASE] :
                    0xFF000000u;
                if (skyc && c == (uint8_t)s_sky_idx) px = skyc;
                else if (s_vivid_on) px = vivid(px);
                out[done + (int)i] = px;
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

const GameVideo picapau_video = { configure, enabled, width_for, scanline };
