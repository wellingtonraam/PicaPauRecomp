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
    fprintf(f, "# Pica-Pau Recomp: opcoes de apresentacao (editaveis pelo configurador)\n"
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
static const char *const s_hud_choices[] = { "Original", "Bordas da tela", "Area segura 16:9" };
#define SEC "Pica-Pau: remaster"
const GameMenuItem picapau_menu_items[] = {
    { "picapau.hud", SEC, "HUD", "Posicao do HUD na tela larga.", 1, s_hud_choices, 3, g_hud, s_hud },
    { "picapau.ghosts", SEC, "Previa de objetos nas margens", "Mostra nas margens inimigos e itens que o jogo ainda nao criou.", 0, NULL, 0, g_ghosts, s_ghosts },
    { "picapau.shadows", SEC, "Sombras dos sprites", "Sombra projetada dos personagens e objetos (+2,+2, 35%).", 0, NULL, 0, g_shadows, s_shadows },
    { "picapau.scenery", SEC, "Sombras do cenario", "Arvores, chao e arbustos projetam a mesma sombra sobre o fundo.", 0, NULL, 0, g_scenery_shadows, s_scenery_shadows },
    { "picapau.contact", SEC, "Sombra de contato no chao", "Sombra oval sob os personagens.", 0, NULL, 0, g_contact, s_contact },
    { "picapau.sky", SEC, "Ceu em gradiente", "Degrade azul no ceu das fases.", 0, NULL, 0, g_sky, s_sky },
    { "picapau.vivid", SEC, "Cores mais vivas", "Saturacao +20%, mesmo brilho.", 0, NULL, 0, g_vivid, s_vivid },
    { "picapau.depth", SEC, "Profundidade no fundo", "Nevoa azulada leve na camada de fundo.", 0, NULL, 0, g_depth, s_depth },
    { "picapau.light", SEC, "Iluminacao e vinheta", "Luz suave do alto a esquerda e cantos escurecidos.", 0, NULL, 0, g_light, s_light },
    { "picapau.particles", SEC, "Particulas", "Folhas caindo e brilhos flutuando.", 0, NULL, 0, g_particles, s_particles },
    { "picapau.bloom", SEC, "Brilho (bloom)", "Halo suave em itens e partes claras dos sprites.", 0, NULL, 0, g_bloom, s_bloom },
    { "picapau.fps", SEC, "Contador de FPS", "Mostra a taxa de quadros real no canto superior direito.", 0, NULL, 0, g_fps, s_fps },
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
    COPY(out->package_id, PKG); COPY(out->package_name, "Pica-Pau: widescreen");
    COPY(out->package_version, "1"); COPY(out->author, "PicaPauRecomp");
    COPY(out->group, "Presentation");
    if (i == n) {
        COPY(out->id, "hud"); COPY(out->name, "HUD nas bordas (widescreen)");
        COPY(out->description, "Leva pontos, dinheiro, vidas e energia para as bordas da tela larga. "
             "Desligado mantem o HUD na posicao original do Mega Drive. So muda a imagem.");
        out->enabled = staged_hud() != PICAPAU_HUD_ORIGINAL;
        out->option_count = 1;
        COPY(out->status, staged_hud() == PICAPAU_HUD_SAFE ? "Area segura 16:9" :
             staged_hud() == PICAPAU_HUD_EDGES ? "Bordas da tela" : "Posicao original");
    } else if (i == n + 3) {
        COPY(out->id, "sky"); COPY(out->name, "Ceu em gradiente");
        COPY(out->description, "Troca a cor lisa do ceu das fases por um degrade: azul mais forte no alto "
             "e claro perto do horizonte. So muda a imagem (widescreen).");
        out->enabled = staged_sky();
        COPY(out->status, out->enabled ? "Ligado" : "Desligado");
    } else if (i == n + 4) {
        COPY(out->id, "vivid"); COPY(out->name, "Cores mais vivas");
        COPY(out->description, "Aumenta a saturacao das cores em 20%, mantendo o brilho. "
             "So muda a imagem (widescreen).");
        out->enabled = staged_vivid();
        COPY(out->status, out->enabled ? "Ligado" : "Desligado");
    } else if (i == n + 5) {
        COPY(out->id, "depth"); COPY(out->name, "Profundidade no fundo");
        COPY(out->description, "Aplica uma nevoa azulada leve na camada de fundo (montanhas, arvores distantes) "
             "para dar sensacao de distancia. So muda a imagem (widescreen).");
        out->enabled = staged_depth();
        COPY(out->status, out->enabled ? "Ligada" : "Desligada");
    } else if (i == n + 6) {
        COPY(out->id, "light"); COPY(out->name, "Iluminacao e vinheta");
        COPY(out->description, "Luz suave vinda do alto a esquerda, topo um pouco mais claro e cantos "
             "levemente escurecidos. So muda a imagem (widescreen).");
        out->enabled = staged_light();
        COPY(out->status, out->enabled ? "Ligada" : "Desligada");
    } else if (i == n + 7) {
        COPY(out->id, "particles"); COPY(out->name, "Particulas (folhas e brilhos)");
        COPY(out->description, "Folhas caindo e pequenos brilhos flutuando pela fase. "
             "So muda a imagem (widescreen).");
        out->enabled = staged_particles();
        COPY(out->status, out->enabled ? "Ligadas" : "Desligadas");
    } else if (i == n + 8) {
        COPY(out->id, "bloom"); COPY(out->name, "Brilho (bloom)");
        COPY(out->description, "Halo suave em volta das partes mais claras dos sprites, como itens e moedas. "
             "So muda a imagem (widescreen).");
        out->enabled = staged_bloom();
        COPY(out->status, out->enabled ? "Ligado" : "Desligado");
    } else if (i == n + 9) {
        COPY(out->id, "contact"); COPY(out->name, "Sombra de contato no chao");
        COPY(out->description, "Sombra oval no chao embaixo dos personagens, que diminui quando pulam. "
             "So muda a imagem (widescreen).");
        out->enabled = staged_contact();
        COPY(out->status, out->enabled ? "Ligada" : "Desligada");
    } else if (i == n + 11) {
        COPY(out->id, "fps"); COPY(out->name, "Contador de FPS");
        COPY(out->description, "Mostra a taxa de quadros real (media de meio segundo) no canto superior "
             "direito, em todas as telas. So muda a imagem.");
        out->enabled = staged_fps();
        COPY(out->status, out->enabled ? "Ligado" : "Desligado");
    } else if (i == n + 10) {
        COPY(out->id, "scenery"); COPY(out->name, "Sombras do cenario");
        COPY(out->description, "Arvores, chao e arbustos (camada da frente) projetam a mesma sombra dos "
             "personagens sobre o fundo: 2 px para baixo e para a direita, 35% mais escura. "
             "So muda a imagem (widescreen).");
        out->enabled = staged_scenery();
        COPY(out->status, out->enabled ? "Ligadas" : "Desligadas");
    } else if (i == n + 2) {
        COPY(out->id, "shadows"); COPY(out->name, "Sombras dos sprites");
        COPY(out->description, "Sombra projetada dos personagens e objetos: 2 px para baixo e para a direita, "
             "35% mais escura, sem desfoque. O HUD nao recebe sombra. So muda a imagem (widescreen).");
        out->enabled = staged_shadows();
        COPY(out->status, out->enabled ? "Ligadas" : "Desligadas");
    } else {
        COPY(out->id, "ghosts"); COPY(out->name, "Previa de objetos nas margens");
        COPY(out->description, "Mostra nas margens os inimigos e itens que o jogo ainda nao criou, "
             "sem ativa-los. O objeto real nasce no mesmo ponto quando entra no alcance do jogo.");
        out->enabled = staged_ghosts();
        COPY(out->status, out->enabled ? "Ligada" : "Desligada");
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
    COPY(out->id, "mode"); COPY(out->label, "Posicao do HUD");
    COPY(out->description, "Bordas da tela, ou limitado a uma area 16:9 no centro.");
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
    COPY(out->label, i ? "Area segura 16:9" : "Bordas da tela");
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
    if (!picapau_options_save()) { COPY(s_err, "Nao foi possivel salvar picapau.ini"); ok = 0; }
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
