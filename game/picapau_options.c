/* picapau_options.c — Pica-Pau presentation options in the launcher's Mods
 * page, persisted in picapau.ini next to settings.ini.
 *
 *   [presentation]
 *   hud = edges | safe | original
 *   ghosts = 1 | 0
 *   shadows = 0 | 1
 *   sky = 0 | 1
 *   vivid = 0 | 1
 *   depth = 0 | 1
 *   light = 0 | 1
 *   particles = 0 | 1
 *   bloom = 0 | 1
 *   contact = 0 | 1
 *   scenery = 0 | 1
 *   fps = 0 | 1
 *
 * Environment variables PICAPAU_HUD / PICAPAU_GHOSTS still override the file
 * (picapau_spec.c), so scripted tests keep working. Presentation only.
 */
#include "picapau_options.h"
#include "picapau_video.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char s_ini[1024];

static const char *hud_name(int m)
{
    return m == PICAPAU_HUD_ORIGINAL ? "original" : m == PICAPAU_HUD_SAFE ? "safe" : "edges";
}
static int hud_index(const char *v)
{
    if (!v) return -1;
    if (!strcmp(v, "edges")) return PICAPAU_HUD_EDGES;
    if (!strcmp(v, "safe")) return PICAPAU_HUD_SAFE;
    if (!strcmp(v, "original")) return PICAPAU_HUD_ORIGINAL;
    return -1;
}

static void trim(char *s)
{
    char *e = s + strlen(s);
    while (e > s && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' ' || e[-1] == '\t')) *--e = 0;
    char *b = s;
    while (*b == ' ' || *b == '\t') ++b;
    if (b != s) memmove(s, b, strlen(b) + 1);
}

void picapau_options_load(const char *settings_path)
{
    s_ini[0] = 0;
    if (settings_path && *settings_path) {
        const char *slash = strrchr(settings_path, '/');
        const char *bslash = strrchr(settings_path, '\\');
        if (bslash && (!slash || bslash > slash)) slash = bslash;
        size_t dir = slash ? (size_t)(slash - settings_path) + 1 : 0;
        if (dir + sizeof "picapau.ini" < sizeof s_ini) {
            memcpy(s_ini, settings_path, dir);
            memcpy(s_ini + dir, "picapau.ini", sizeof "picapau.ini");
        }
    } else {
        snprintf(s_ini, sizeof s_ini, "picapau.ini");
    }
    FILE *f = fopen(s_ini, "rb");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        trim(line);
        char *eq = strchr(line, '=');
        if (!eq || line[0] == '#' || line[0] == ';' || line[0] == '[') continue;
        *eq = 0;
        char *key = line, *val = eq + 1;
        trim(key); trim(val);
        if (!strcmp(key, "hud")) { int m = hud_index(val); if (m >= 0) picapau_video_set_hud(m); }
        else if (!strcmp(key, "ghosts")) picapau_video_set_ghosts(atoi(val) != 0);
        else if (!strcmp(key, "shadows")) picapau_video_set_shadows(atoi(val) != 0);
        else if (!strcmp(key, "sky")) picapau_video_set_sky(atoi(val) != 0);
        else if (!strcmp(key, "vivid")) picapau_video_set_vivid(atoi(val) != 0);
        else if (!strcmp(key, "depth")) picapau_video_set_depth(atoi(val) != 0);
        else if (!strcmp(key, "light")) picapau_video_set_light(atoi(val) != 0);
        else if (!strcmp(key, "particles")) picapau_video_set_particles(atoi(val) != 0);
        else if (!strcmp(key, "bloom")) picapau_video_set_bloom(atoi(val) != 0);
        else if (!strcmp(key, "contact")) picapau_video_set_contact(atoi(val) != 0);
        else if (!strcmp(key, "scenery")) picapau_video_set_scenery_shadows(atoi(val) != 0);
        else if (!strcmp(key, "fps")) picapau_video_set_fps(atoi(val) != 0);
    }
    fclose(f);
}

int picapau_options_save(void)
{
    if (!s_ini[0]) return 0;
    FILE *f = fopen(s_ini, "wb");
    if (!f) return 0;
    fprintf(f, "# Pica-Pau Recomp: presentation options (edited by the launcher and the in-game menu)\n"
               "[presentation]\nhud = %s\nghosts = %d\nshadows = %d\nsky = %d\nvivid = %d\ndepth = %d\nlight = %d\nparticles = %d\nbloom = %d\ncontact = %d\nscenery = %d\nfps = %d\n",
            hud_name(picapau_video_hud()), picapau_video_ghosts(), picapau_video_shadows(),
            picapau_video_sky(), picapau_video_vivid(),
            picapau_video_depth(), picapau_video_light(),
            picapau_video_particles(), picapau_video_bloom(), picapau_video_contact(),
            picapau_video_scenery_shadows(), picapau_video_fps());
    return fclose(f) == 0;
}

/* In-game menu (Esc): the same options, applied immediately and saved to
 * picapau.ini when the menu saves. */
static int g_hud(void) { return picapau_video_hud(); }
static void s_hud(int v) { picapau_video_set_hud(v); }
#define BOOL_ROW(name) \
    static int g_##name(void) { return picapau_video_##name(); } \
    static void s_##name(int v) { picapau_video_set_##name(v); }
BOOL_ROW(ghosts) BOOL_ROW(shadows) BOOL_ROW(scenery_shadows) BOOL_ROW(contact)
BOOL_ROW(sky) BOOL_ROW(vivid) BOOL_ROW(depth) BOOL_ROW(light) BOOL_ROW(particles) BOOL_ROW(bloom) BOOL_ROW(fps)
static const char *const s_hud_choices[] = { "Original", "Screen edges", "16:9 safe area" };
#define SEC "Pica-Pau: remaster"
const GameMenuItem picapau_menu_items[] = {
    { "picapau.hud", SEC, "HUD", "HUD position on the wide screen.", 1, s_hud_choices, 3, g_hud, s_hud },
    { "picapau.ghosts", SEC, "Object preview in the margins", "Shows enemies and items the game has not spawned yet in the side margins.", 0, NULL, 0, g_ghosts, s_ghosts },
    { "picapau.shadows", SEC, "Sprite shadows", "Drop shadow for characters and objects (+2,+2, 35%).", 0, NULL, 0, g_shadows, s_shadows },
    { "picapau.scenery", SEC, "Scenery shadows", "Trees, ground and bushes cast the same shadow onto the background.", 0, NULL, 0, g_scenery_shadows, s_scenery_shadows },
    { "picapau.contact", SEC, "Ground contact shadows", "Oval shadow under characters.", 0, NULL, 0, g_contact, s_contact },
    { "picapau.sky", SEC, "Sky gradient", "Blue gradient in the stage sky.", 0, NULL, 0, g_sky, s_sky },
    { "picapau.vivid", SEC, "Vivid colours", "Saturation +20%, same brightness.", 0, NULL, 0, g_vivid, s_vivid },
    { "picapau.depth", SEC, "Background depth", "Light bluish haze on the far layer.", 0, NULL, 0, g_depth, s_depth },
    { "picapau.light", SEC, "Lighting and vignette", "Soft light from the top left and darkened corners.", 0, NULL, 0, g_light, s_light },
    { "picapau.particles", SEC, "Particles", "Falling leaves and floating sparkles.", 0, NULL, 0, g_particles, s_particles },
    { "picapau.bloom", SEC, "Bloom", "Soft glow on items and bright sprite parts.", 0, NULL, 0, g_bloom, s_bloom },
    { "picapau.fps", SEC, "FPS counter", "Shows the real frame rate in the top-right corner.", 0, NULL, 0, g_fps, s_fps },
};
const int picapau_menu_item_count = (int)(sizeof picapau_menu_items / sizeof picapau_menu_items[0]);
void picapau_options_menu_save(void) { picapau_options_save(); }

#if RECOMP_LAUNCHER
#include "app_launcher.h"

#define COPY(dst, src) snprintf((dst), sizeof(dst), "%s", (src))
#define PKG "picapau-presentation"

static RecompLauncherCModProvider s_base, s_wrap;
static int s_staged_hud = -1, s_staged_ghosts = -1, s_staged_shadows = -1, s_staged_sky = -1, s_staged_vivid = -1;
static int s_staged_depth = -1, s_staged_light = -1;
static int s_staged_particles = -1, s_staged_bloom = -1, s_staged_contact = -1;
static int s_staged_scenery = -1, s_staged_fps = -1;
static char s_err[256];

static int staged_hud(void) { return s_staged_hud >= 0 ? s_staged_hud : picapau_video_hud(); }
static int staged_ghosts(void) { return s_staged_ghosts >= 0 ? s_staged_ghosts : picapau_video_ghosts(); }
static int staged_shadows(void) { return s_staged_shadows >= 0 ? s_staged_shadows : picapau_video_shadows(); }
static int staged_sky(void) { return s_staged_sky >= 0 ? s_staged_sky : picapau_video_sky(); }
static int staged_vivid(void) { return s_staged_vivid >= 0 ? s_staged_vivid : picapau_video_vivid(); }
static int staged_depth(void) { return s_staged_depth >= 0 ? s_staged_depth : picapau_video_depth(); }
static int staged_light(void) { return s_staged_light >= 0 ? s_staged_light : picapau_video_light(); }
static int staged_particles(void) { return s_staged_particles >= 0 ? s_staged_particles : picapau_video_particles(); }
static int staged_bloom(void) { return s_staged_bloom >= 0 ? s_staged_bloom : picapau_video_bloom(); }
static int staged_contact(void) { return s_staged_contact >= 0 ? s_staged_contact : picapau_video_contact(); }

static int staged_scenery(void) { return s_staged_scenery >= 0 ? s_staged_scenery : picapau_video_scenery_shadows(); }

static int staged_fps(void) { return s_staged_fps >= 0 ? s_staged_fps : picapau_video_fps(); }
static int base_count(void *ctx) { return s_base.feature_count ? s_base.feature_count(ctx) : 0; }
static int own(const char *pkg) { return pkg && !strcmp(pkg, PKG); }

static int w_count(void *ctx) { return base_count(ctx) + 12; }

static int w_get(void *ctx, int i, RecompLauncherCModFeature *out)
{
    int n = base_count(ctx);
    if (i < n) return s_base.feature_get(ctx, i, out);
    if (!out || i > n + 11) return 0;
    memset(out, 0, sizeof *out);
    COPY(out->package_id, PKG); COPY(out->package_name, "Pica-Pau: remaster");
    COPY(out->package_version, "1"); COPY(out->author, "PicaPauRecomp");
    COPY(out->group, "Presentation");
    if (i == n) {
        COPY(out->id, "hud"); COPY(out->name, "HUD at the edges (widescreen)");
        COPY(out->description, "Moves score, money, lives and energy to the edges of the wide screen. Off keeps the HUD where the Mega Drive had it. Presentation only.");
        out->enabled = staged_hud() != PICAPAU_HUD_ORIGINAL;
        out->option_count = 1;
        COPY(out->status, staged_hud() == PICAPAU_HUD_SAFE ? "16:9 safe area" :
             staged_hud() == PICAPAU_HUD_EDGES ? "Screen edges" : "Original position");
    } else if (i == n + 3) {
        COPY(out->id, "sky"); COPY(out->name, "Sky gradient");
        COPY(out->description, "Replaces the flat stage sky with a gradient: deeper blue at the top, pale near the horizon. Presentation only (widescreen).");
        out->enabled = staged_sky();
        COPY(out->status, out->enabled ? "On" : "Off");
    } else if (i == n + 4) {
        COPY(out->id, "vivid"); COPY(out->name, "Vivid colours");
        COPY(out->description, "Raises colour saturation by 20% while keeping brightness. Presentation only (widescreen).");
        out->enabled = staged_vivid();
        COPY(out->status, out->enabled ? "On" : "Off");
    } else if (i == n + 5) {
        COPY(out->id, "depth"); COPY(out->name, "Background depth");
        COPY(out->description, "Adds a light bluish haze to the far layer (mountains, distant trees) so it reads as distant. Presentation only (widescreen).");
        out->enabled = staged_depth();
        COPY(out->status, out->enabled ? "On" : "Off");
    } else if (i == n + 6) {
        COPY(out->id, "light"); COPY(out->name, "Lighting and vignette");
        COPY(out->description, "Soft light from the top left, a slightly brighter top and gently darkened corners. Presentation only (widescreen).");
        out->enabled = staged_light();
        COPY(out->status, out->enabled ? "On" : "Off");
    } else if (i == n + 7) {
        COPY(out->id, "particles"); COPY(out->name, "Particles (leaves and sparkles)");
        COPY(out->description, "Falling leaves and small floating sparkles across the stage. Presentation only (widescreen).");
        out->enabled = staged_particles();
        COPY(out->status, out->enabled ? "On" : "Off");
    } else if (i == n + 8) {
        COPY(out->id, "bloom"); COPY(out->name, "Bloom");
        COPY(out->description, "Soft glow around the brightest sprite pixels, such as items and coins. Presentation only (widescreen).");
        out->enabled = staged_bloom();
        COPY(out->status, out->enabled ? "On" : "Off");
    } else if (i == n + 9) {
        COPY(out->id, "contact"); COPY(out->name, "Ground contact shadows");
        COPY(out->description, "Oval shadow on the ground under characters that shrinks when they jump. Presentation only (widescreen).");
        out->enabled = staged_contact();
        COPY(out->status, out->enabled ? "On" : "Off");
    } else if (i == n + 11) {
        COPY(out->id, "fps"); COPY(out->name, "FPS counter");
        COPY(out->description, "Shows the real frame rate (half-second average) in the top-right corner on every screen. Presentation only.");
        out->enabled = staged_fps();
        COPY(out->status, out->enabled ? "On" : "Off");
    } else if (i == n + 10) {
        COPY(out->id, "scenery"); COPY(out->name, "Scenery shadows");
        COPY(out->description, "Trees, ground and bushes (front layer) cast the same shadow as the characters onto the background: 2 px down and right, 35% darker. Presentation only (widescreen).");
        out->enabled = staged_scenery();
        COPY(out->status, out->enabled ? "On" : "Off");
    } else if (i == n + 2) {
        COPY(out->id, "shadows"); COPY(out->name, "Sprite shadows");
        COPY(out->description, "Drop shadow for characters and objects: 2 px down and right, 35% darker, no blur. The HUD gets no shadow. Presentation only (widescreen).");
        out->enabled = staged_shadows();
        COPY(out->status, out->enabled ? "On" : "Off");
    } else {
        COPY(out->id, "ghosts"); COPY(out->name, "Object preview in the margins");
        COPY(out->description, "Shows enemies and items the game has not spawned yet in the side margins, without activating them. The real object spawns at the same spot when it comes into range.");
        out->enabled = staged_ghosts();
        COPY(out->status, out->enabled ? "On" : "Off");
    }
    out->quick = 1;
    return 1;
}

static int w_option(void *ctx, const char *pkg, const char *feat, int i, RecompLauncherCModOption *out)
{
    if (!own(pkg)) return s_base.feature_option_get ? s_base.feature_option_get(ctx, pkg, feat, i, out) : 0;
    if (!out || i != 0 || !feat || strcmp(feat, "hud")) return 0;
    memset(out, 0, sizeof *out);
    out->type = RECOMP_MOD_OPTION_CHOICE; out->step = 1; out->choice_count = 2;
    COPY(out->id, "mode"); COPY(out->label, "HUD position");
    COPY(out->description, "Screen edges, or limited to a centred 16:9 area.");
    COPY(out->value, staged_hud() == PICAPAU_HUD_SAFE ? "safe" : "edges");
    COPY(out->default_value, "edges");
    return 1;
}

static int w_choice(void *ctx, const char *pkg, const char *feat, const char *opt, int i,
                    RecompLauncherCModChoice *out)
{
    if (!own(pkg))
        return s_base.feature_choice_get ? s_base.feature_choice_get(ctx, pkg, feat, opt, i, out) : 0;
    if (!out || !opt || strcmp(opt, "mode") || i < 0 || i > 1) return 0;
    memset(out, 0, sizeof *out);
    COPY(out->value, i ? "safe" : "edges");
    COPY(out->label, i ? "16:9 safe area" : "Screen edges");
    return 1;
}

static int w_enable(void *ctx, const char *pkg, const char *feat, int on)
{
    if (!own(pkg)) return s_base.feature_enable ? s_base.feature_enable(ctx, pkg, feat, on) : 0;
    if (feat && !strcmp(feat, "hud")) {
        if (!on) s_staged_hud = PICAPAU_HUD_ORIGINAL;
        else if (staged_hud() == PICAPAU_HUD_ORIGINAL) s_staged_hud = PICAPAU_HUD_EDGES;
        return 1;
    }
    if (feat && !strcmp(feat, "ghosts")) { s_staged_ghosts = on != 0; return 1; }
    if (feat && !strcmp(feat, "shadows")) { s_staged_shadows = on != 0; return 1; }
    if (feat && !strcmp(feat, "sky")) { s_staged_sky = on != 0; return 1; }
    if (feat && !strcmp(feat, "vivid")) { s_staged_vivid = on != 0; return 1; }
    if (feat && !strcmp(feat, "depth")) { s_staged_depth = on != 0; return 1; }
    if (feat && !strcmp(feat, "light")) { s_staged_light = on != 0; return 1; }
    if (feat && !strcmp(feat, "particles")) { s_staged_particles = on != 0; return 1; }
    if (feat && !strcmp(feat, "bloom")) { s_staged_bloom = on != 0; return 1; }
    if (feat && !strcmp(feat, "contact")) { s_staged_contact = on != 0; return 1; }
    if (feat && !strcmp(feat, "scenery")) { s_staged_scenery = on != 0; return 1; }
    if (feat && !strcmp(feat, "fps")) { s_staged_fps = on != 0; return 1; }
    return 0;
}

static int w_set(void *ctx, const char *pkg, const char *feat, const char *opt, const char *val)
{
    if (!own(pkg)) return s_base.feature_set_option ? s_base.feature_set_option(ctx, pkg, feat, opt, val) : 0;
    if (!feat || strcmp(feat, "hud") || !opt || strcmp(opt, "mode")) return 0;
    int m = hud_index(val);
    if (m != PICAPAU_HUD_EDGES && m != PICAPAU_HUD_SAFE) return 0;
    s_staged_hud = m;
    return 1;
}

static int w_commit(void *ctx, const char *image)
{
    s_err[0] = 0;
    int ok = s_base.commit ? s_base.commit(ctx, image) : 1;
    if (s_staged_hud >= 0) picapau_video_set_hud(s_staged_hud);
    if (s_staged_ghosts >= 0) picapau_video_set_ghosts(s_staged_ghosts);
    if (s_staged_shadows >= 0) picapau_video_set_shadows(s_staged_shadows);
    if (s_staged_sky >= 0) picapau_video_set_sky(s_staged_sky);
    if (s_staged_vivid >= 0) picapau_video_set_vivid(s_staged_vivid);
    if (s_staged_depth >= 0) picapau_video_set_depth(s_staged_depth);
    if (s_staged_light >= 0) picapau_video_set_light(s_staged_light);
    s_staged_hud = s_staged_ghosts = s_staged_shadows = s_staged_sky = s_staged_vivid = -1;
    if (s_staged_particles >= 0) picapau_video_set_particles(s_staged_particles);
    if (s_staged_bloom >= 0) picapau_video_set_bloom(s_staged_bloom);
    if (s_staged_contact >= 0) picapau_video_set_contact(s_staged_contact);
    if (s_staged_scenery >= 0) picapau_video_set_scenery_shadows(s_staged_scenery);
    s_staged_scenery = -1;
    if (s_staged_fps >= 0) picapau_video_set_fps(s_staged_fps);
    s_staged_fps = -1;
    s_staged_depth = s_staged_light = -1;
    s_staged_particles = s_staged_bloom = s_staged_contact = -1;
    if (!picapau_options_save()) { COPY(s_err, "Could not save picapau.ini"); ok = 0; }
    return ok;
}

static const char *w_error(void *ctx)
{
    if (s_err[0]) return s_err;
    return s_base.last_error ? s_base.last_error(ctx) : "";
}

const struct RecompLauncherCModProvider *picapau_options_mods(const struct RecompLauncherCModProvider *base)
{
    if (!base) return NULL;
    s_base = *base;
    s_wrap = *base;
    s_wrap.feature_count = w_count;
    s_wrap.feature_get = w_get;
    s_wrap.feature_option_get = w_option;
    s_wrap.feature_choice_get = w_choice;
    s_wrap.feature_enable = w_enable;
    s_wrap.feature_set_option = w_set;
    s_wrap.commit = w_commit;
    s_wrap.last_error = w_error;
    return &s_wrap;
}
#endif
