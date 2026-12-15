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
 *   [gameplay]          changes game logic; everything off by default
 *   reach = 0 | 1           attack reach (picapau_gameplay.c)
 *   jump = 0 | 1            PULO MODERNO: Super Mario Bros. 3 style jump
 *   autopeck = 0 | 1        hold B to keep pecking
 *   jumppress = 0 | 1       jump only on a fresh press of C
 *   special = 0..4          button doing A+B: 0 off, 1 X, 2 Y, 3 Z, 4 Mode
 *   run = 0 | 1             run button: hold B (Genesis A) to run
 *   rumble = 0 | 1          vibrate on damage (default 1)
 *
 * Environment variables PICAPAU_HUD / PICAPAU_GHOSTS still override the file
 * (picapau_spec.c), so scripted tests keep working. Presentation only.
 */
#include "picapau_options.h"
#include "picapau_video.h"
#include "picapau_gameplay.h"
#include "input_map.h"
#include "app_config.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if RECOMP_LAUNCHER
#include "launcher_i18n.h"
#endif

static char s_ini[1024];

/* Language: the choice in the launcher's "Idioma / Language" box, saved as
 * [ui] language = auto | pt-BR | en in picapau.ini. Auto (the default) is
 * Brazilian Portuguese when Windows' display language is Portuguese, English
 * otherwise. The environment variable PICAPAU_LANG = en | pt overrides it. */
#ifdef _WIN32
__declspec(dllimport) unsigned short __stdcall GetUserDefaultUILanguage(void);
#endif
int picapau_lang_pt(void)
{
    const char *e = getenv("PICAPAU_LANG");
    if (e && *e) return e[0] == 'p' || e[0] == 'P';
#if RECOMP_LAUNCHER
    return strncmp(launcher_i18n_language(), "pt", 2) == 0;
#elif defined(_WIN32)
    return (GetUserDefaultUILanguage() & 0x3FF) == 0x16;   /* LANG_PORTUGUESE */
#else
    const char *l = getenv("LANG");
    return l && l[0] == 'p' && l[1] == 't';
#endif
}

static const struct { const char *en, *pt; } k_pt[] = {
    { "Woody Woodpecker: remaster", "Pica-Pau: remaster" },
    { "Woody Woodpecker: gameplay", "Pica-Pau: jogabilidade" },
    { "Presentation", "Apresentação" },
    { "Gameplay", "Jogabilidade" },
    { "On", "Ligado" },
    { "Off", "Desligado" },
    { "Original", "Original" },
    { "Original position", "Posição original" },
    { "Screen edges", "Bordas da tela" },
    { "16:9 safe area", "Área segura 16:9" },
    { "HUD", "HUD" },
    { "HUD position", "Posição do HUD" },
    { "HUD position on the wide screen.", "Posição do HUD na tela larga." },
    { "HUD at the edges (widescreen)", "HUD nas bordas (widescreen)" },
    { "Moves score, money, lives and energy to the edges of the wide screen. Off keeps the HUD where the Mega Drive had it. Presentation only.",
      "Leva pontos, dinheiro, vidas e energia para as bordas da tela larga. Desligado, o HUD fica onde o Mega Drive o colocava. Só visual." },
    { "Screen edges, or limited to a centred 16:9 area.", "Nas bordas da tela ou dentro de uma área 16:9 centralizada." },
    { "Object preview in the margins", "Prévia de objetos nas margens" },
    { "Shows enemies and items the game has not spawned yet in the side margins.",
      "Mostra nas margens laterais inimigos e itens que o jogo ainda não criou." },
    { "Shows enemies and items the game has not spawned yet in the side margins, without activating them. The real object spawns at the same spot when it comes into range.",
      "Mostra nas margens laterais inimigos e itens que o jogo ainda não criou, sem ativá-los. O objeto de verdade aparece no mesmo lugar quando entra na tela." },
    { "Sprite shadows", "Sombra dos sprites" },
    { "Drop shadow for characters and objects (+2,+2, 35%).", "Sombra projetada de personagens e objetos (+2,+2, 35%)." },
    { "Drop shadow for characters and objects: 2 px down and right, 35% darker, no blur. The HUD gets no shadow. Presentation only.",
      "Sombra projetada de personagens e objetos: 2 px para baixo e para a direita, 35% mais escura, sem desfoque. O HUD não tem sombra. Só visual." },
    { "Scenery shadows", "Sombra do cenário" },
    { "Trees, ground and bushes cast the same shadow onto the background.",
      "Árvores, chão e arbustos projetam a mesma sombra no fundo." },
    { "Trees, ground and bushes (front layer) cast the same shadow as the characters onto the background: 2 px down and right, 35% darker. Presentation only.",
      "Árvores, chão e arbustos (camada da frente) projetam no fundo a mesma sombra dos personagens: 2 px para baixo e para a direita, 35% mais escura. Só visual." },
    { "Ground contact shadows", "Sombra no chão" },
    { "Oval shadow under characters.", "Sombra oval sob os personagens." },
    { "Oval shadow on the ground under characters that shrinks when they jump. Presentation only.",
      "Sombra oval no chão sob os personagens, que diminui quando eles pulam. Só visual." },
    { "Sky gradient", "Céu em degradê" },
    { "Blue gradient in the stage sky.", "Degradê azul no céu das fases." },
    { "Replaces the flat stage sky with a gradient: deeper blue at the top, pale near the horizon. Presentation only.",
      "Troca o céu chapado das fases por um degradê: azul mais forte no alto e claro perto do horizonte. Só visual." },
    { "Vivid colours", "Cores vivas" },
    { "Saturation +20%, same brightness.", "Saturação +20%, mesmo brilho." },
    { "Raises colour saturation by 20% while keeping brightness. Presentation only.",
      "Aumenta a saturação das cores em 20% sem mudar o brilho. Só visual." },
    { "Background depth", "Profundidade do fundo" },
    { "Light bluish haze on the far layer.", "Névoa azulada leve na camada do fundo." },
    { "Adds a light bluish haze to the far layer (mountains, distant trees) so it reads as distant. Presentation only.",
      "Coloca uma névoa azulada leve na camada do fundo (montanhas, árvores distantes) para ela parecer longe. Só visual." },
    { "Lighting and vignette", "Iluminação e vinheta" },
    { "Soft light from the top left and darkened corners.", "Luz suave vinda do alto à esquerda e cantos escurecidos." },
    { "Soft light from the top left, a slightly brighter top and gently darkened corners. Presentation only.",
      "Luz suave vinda do alto à esquerda, parte de cima um pouco mais clara e cantos levemente escurecidos. Só visual." },
    { "Particles", "Partículas" },
    { "Particles (leaves and sparkles)", "Partículas (folhas e brilhos)" },
    { "Falling leaves and floating sparkles.", "Folhas caindo e brilhos flutuando." },
    { "Falling leaves and small floating sparkles across the stage. Presentation only.",
      "Folhas caindo e pequenos brilhos flutuando pela fase. Só visual." },
    { "Bloom", "Bloom" },
    { "Soft glow on items and bright sprite parts.", "Brilho suave nos itens e nas partes claras dos sprites." },
    { "Soft glow around the brightest sprite pixels, such as items and coins. Presentation only.",
      "Brilho suave em volta dos pixels mais claros dos sprites, como itens e moedas. Só visual." },
    { "FPS counter", "Contador de FPS" },
    { "Shows the real frame rate in the top-right corner.", "Mostra a taxa de quadros real no canto superior direito." },
    { "Shows the real frame rate (half-second average) in the top-right corner on every screen. Presentation only.",
      "Mostra a taxa de quadros real (média de meio segundo) no canto superior direito, em todas as telas. Só visual." },
    { "Modern attack", "Ataque moderno" },
    { "On: fixes the collision mistakes of the old gameplay. The peck reaches enemies in front of the beak, so you no longer have to walk into them to hit. Off: the original peck. Changes gameplay.",
      "Ligado: corrige os erros de colisão da jogabilidade antiga. A bicada alcança os inimigos à frente do bico, sem precisar entrar neles para acertar. Desligado: a bicada original. Altera a jogabilidade." },
    { "Peck hit area", "Área da bicada" },
    { "Larger: about 15x15 px. The original peck is 5x5 px.", "Maior: cerca de 15x15 px. A bicada original tem 5x5 px." },
    { "Modern jump", "Pulo moderno" },
    { "On: adapts Woody Woodpecker's jump to modern gameplay. Hold the button to jump higher, steer in the air, and jump just after leaving a ledge. Off: the original jump. Changes gameplay.",
      "Ligado: adapta o pulo do Pica-Pau para uma jogabilidade moderna. Segure o botão para pular mais alto, controle a direção no ar e pule logo depois de sair de uma plataforma. Desligado: o pulo original. Altera a jogabilidade." },
    { "Hold to attack", "Segurar para atacar" },
    { "On: holding the attack button keeps Woody Woodpecker pecking with no pause between pecks. Off: the original, which stands still for about a third of a second between pecks. Changes gameplay.",
      "Ligado: segurando o botão de ataque, o Pica-Pau bica sem parar, sem pausa entre as bicadas. Desligado: o original, que fica parado cerca de um terço de segundo entre uma bicada e outra. Altera a jogabilidade." },
    { "Jump on press", "Pular só ao apertar" },
    { "On: holding the jump button after a landing does not jump again; release it and press it for the next jump. Off: the original, which keeps jumping while the button is held. Changes gameplay.",
      "Ligado: segurando o botão de pulo, o Pica-Pau não pula de novo ao pousar; solte e aperte para o próximo pulo. Desligado: o original, que continua pulando enquanto o botão está apertado. Altera a jogabilidade." },
    { "Special attack button", "Botão de ataque especial" },
    { "In the original game the special attack needs two buttons pressed together (A+B). Here you pick one button that does it alone. Off: the original, A+B. Changes the controls only.",
      "No jogo original, o ataque especial exige apertar dois botões juntos (A+B). Aqui você define um botão só para ele. Desligado: o original, A+B. Muda só os controles." },
    { "In the original game the special attack needs two buttons pressed together (A+B). Here you pick one button that does it alone: X, Y, Z or Mode (X is Y on an Xbox pad, triangle on PlayStation). Off: the original, A+B. Changes the controls only.",
      "No jogo original, o ataque especial exige apertar dois botões juntos (A+B). Aqui você define um botão só para ele: X, Y, Z ou Mode (X é o Y no controle de Xbox, o triângulo no PlayStation). Desligado: o original, A+B. Muda só os controles." },
    { "Button", "Botão" },
    { "Run button", "Botão para correr" },
    { "Vibrate on damage", "Vibrar ao levar dano" },
    { "On: the controller vibrates when Woody Woodpecker is hit. Off: no vibration.", "Ligado: o controle vibra quando o Pica-Pau leva dano. Desligado: sem vibração." },
    { "On: gives running its own button. Hold B on the controller (Z on the keyboard) while walking to run, instead of tapping forward twice. Off: only the double tap runs. Changes the controls only.",
      "Ligado: você tem um botão exclusivo para correr. Segure B no controle (Z no teclado) enquanto anda para correr, sem precisar tocar duas vezes para a frente. Desligado: só o toque duplo faz correr. Muda só os controles." },
    { "The controller button that does A+B. X is Y on an Xbox pad, triangle on PlayStation and the A key.",
      "O botão do controle que faz A+B. X é o Y no controle de Xbox, o triângulo no PlayStation e a tecla A." },
};

const char *picapau_tr(const char *en)
{
    if (!en || !picapau_lang_pt()) return en;
    for (size_t i = 0; i < sizeof k_pt / sizeof k_pt[0]; ++i)
        if (!strcmp(k_pt[i].en, en)) return k_pt[i].pt;
    return en;
}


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

static void localize_menu(void);
#if RECOMP_LAUNCHER
/* The launcher's language box: save the choice and retranslate the rows. */
static void language_changed(const char *choice)
{
    (void)choice;
    picapau_options_save();
    localize_menu();
}
#endif
/* Controller layout, moved once per step (pad_layout in picapau.ini) on
 * settings that are still the old default, then settings.ini is saved, so
 * any later change in Controls is kept.
 *   1: the runner's default binds put the Genesis B button (peck) on the
 *      pad's A (Cross) and C (jump) on X (Square); for Pica-Pau jump goes on
 *      A and peck on X. SDL pad buttons: A 0, X 2.
 *   2: save/load state shortcuts move from LB/RB ("original") to LT/RT, so
 *      LB and RB are free to peck and jump (picapau_gameplay_input_remap). */
#define PAD_LAYOUT 2
static int s_pad_layout;
static void pad_layout_update(const char *settings_path)
{
    if (s_pad_layout >= PAD_LAYOUT) return;
    if (s_pad_layout < 2) {
        InputShortcuts *sc = &g_input_map.shortcuts;
        if (sc->save_button == INPUT_SHORTCUT_ORIGINAL) sc->save_button = INPUT_SHORTCUT_LEFT_TRIGGER;
        if (sc->load_button == INPUT_SHORTCUT_ORIGINAL) sc->load_button = INPUT_SHORTCUT_RIGHT_TRIGGER;
    }
    for (int p = 0; s_pad_layout < 1 && p < INPUT_MAX_PLAYERS; ++p) {
        GamepadBind *b = &g_input_map.p[p].pad[GB_B], *c = &g_input_map.p[p].pad[GB_C];
        if (b->kind == GP_BIND_BUTTON && b->code == 0 && c->kind == GP_BIND_BUTTON && c->code == 2) {
            b->code = 2;
            c->code = 0;
        }
    }
    s_pad_layout = PAD_LAYOUT;
    if (settings_path && *settings_path) app_config_save(settings_path);
    picapau_options_save();
}

void picapau_options_load(const char *settings_path)
{
#if RECOMP_LAUNCHER
    launcher_i18n_set_change_callback(language_changed);
#endif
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
    s_pad_layout = 0;
    FILE *f = fopen(s_ini, "rb");
    if (!f) { pad_layout_update(settings_path); localize_menu(); return; }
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
        else if (!strcmp(key, "reach")) picapau_gameplay_set_reach(atoi(val));
        else if (!strcmp(key, "jump")) picapau_gameplay_set_jump(atoi(val) != 0);
        else if (!strcmp(key, "autopeck")) picapau_gameplay_set_autopeck(atoi(val) != 0);
        else if (!strcmp(key, "jumppress")) picapau_gameplay_set_jumppress(atoi(val) != 0);
        else if (!strcmp(key, "special")) picapau_gameplay_set_special(atoi(val));
        else if (!strcmp(key, "run")) picapau_gameplay_set_run(atoi(val) != 0);
        else if (!strcmp(key, "rumble")) picapau_gameplay_set_rumble(atoi(val) != 0);
        else if (!strcmp(key, "pad_layout")) s_pad_layout = atoi(val);
#if RECOMP_LAUNCHER
        else if (!strcmp(key, "language")) launcher_i18n_set_choice(val);
#endif
    }
    fclose(f);
    pad_layout_update(settings_path);
    localize_menu();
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
    fprintf(f, "\n# Gameplay: changes game logic (0 = original)\n[gameplay]\nreach = %d\njump = %d\nautopeck = %d\njumppress = %d\nspecial = %d\nrun = %d\nrumble = %d\n",
            picapau_gameplay_reach(), picapau_gameplay_jump(),
            picapau_gameplay_autopeck(), picapau_gameplay_jumppress(),
            picapau_gameplay_special(), picapau_gameplay_run(), picapau_gameplay_rumble());
    fprintf(f, "\n# Controller layout already moved to jump on A, peck on X\n[controls]\npad_layout = %d\n", s_pad_layout);
#if RECOMP_LAUNCHER
    fprintf(f, "\n# Language of the launcher and menus: auto (follow Windows), pt-BR or en\n[ui]\nlanguage = %s\n",
            launcher_i18n_choice());
#endif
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
static const char *s_hud_choices[] = { "Original", "Screen edges", "16:9 safe area" };
/* Gameplay rows: they change game logic, so they get their own section. */
static int g_reach(void) { return picapau_gameplay_reach(); }
static void s_reach(int v) { picapau_gameplay_set_reach(v); }
static int g_jump(void) { return picapau_gameplay_jump(); }
static void s_jump(int v) { picapau_gameplay_set_jump(v); }
static int g_autopeck(void) { return picapau_gameplay_autopeck(); }
static void s_autopeck(int v) { picapau_gameplay_set_autopeck(v); }
static int g_jumppress(void) { return picapau_gameplay_jumppress(); }
static void s_jumppress(int v) { picapau_gameplay_set_jumppress(v); }
static int g_special(void) { return picapau_gameplay_special(); }
static void s_special(int v) { picapau_gameplay_set_special(v); }
static int g_rumble(void) { return picapau_gameplay_rumble(); }
static void s_rumble(int v) { picapau_gameplay_set_rumble(v); }
static int g_run(void) { return picapau_gameplay_run(); }
static void s_run(int v) { picapau_gameplay_set_run(v); }
/* Button names stay as printed on the Mega Drive pad. */
static const char *s_special_choices[] = { "Off", "X", "Y", "Z", "Mode" };
#define SEC "Woody Woodpecker: remaster"
#define GSEC "Woody Woodpecker: gameplay"
GameMenuItem picapau_menu_items[] = {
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
    { "picapau.reach", GSEC, "Modern attack", "On: fixes the collision mistakes of the old gameplay. The peck reaches enemies in front of the beak, so you no longer have to walk into them to hit. Off: the original peck. Changes gameplay.", 0, NULL, 0, g_reach, s_reach },
    { "picapau.jump", GSEC, "Modern jump", "On: adapts Woody Woodpecker's jump to modern gameplay. Hold the button to jump higher, steer in the air, and jump just after leaving a ledge. Off: the original jump. Changes gameplay.", 0, NULL, 0, g_jump, s_jump },
    { "picapau.autopeck", GSEC, "Hold to attack", "On: holding the attack button keeps Woody Woodpecker pecking with no pause between pecks. Off: the original, which stands still for about a third of a second between pecks. Changes gameplay.", 0, NULL, 0, g_autopeck, s_autopeck },
    { "picapau.jumppress", GSEC, "Jump on press", "On: holding the jump button after a landing does not jump again; release it and press it for the next jump. Off: the original, which keeps jumping while the button is held. Changes gameplay.", 0, NULL, 0, g_jumppress, s_jumppress },
    { "picapau.special", GSEC, "Special attack button", "In the original game the special attack needs two buttons pressed together (A+B). Here you pick one button that does it alone: X, Y, Z or Mode (X is Y on an Xbox pad, triangle on PlayStation). Off: the original, A+B. Changes the controls only.", 1, s_special_choices, 5, g_special, s_special },
    { "picapau.run", GSEC, "Run button", "On: gives running its own button. Hold B on the controller (Z on the keyboard) while walking to run, instead of tapping forward twice. Off: only the double tap runs. Changes the controls only.", 0, NULL, 0, g_run, s_run },
    { "picapau.rumble", GSEC, "Vibrate on damage", "On: the controller vibrates when Woody Woodpecker is hit. Off: no vibration.", 0, NULL, 0, g_rumble, s_rumble },
};
const int picapau_menu_item_count = (int)(sizeof picapau_menu_items / sizeof picapau_menu_items[0]);
void picapau_options_menu_save(void) { picapau_options_save(); }

/* Put the menu rows in the current language. The English texts are kept,
 * so the language can change more than once. */
static void localize_menu(void)
{
    enum { N = sizeof picapau_menu_items / sizeof picapau_menu_items[0],
           H = sizeof s_hud_choices / sizeof s_hud_choices[0] };
    static const char *en[N][3], *en_hud[H];
    static int saved;
    if (!saved) {
        saved = 1;
        for (int i = 0; i < N; ++i) {
            en[i][0] = picapau_menu_items[i].section;
            en[i][1] = picapau_menu_items[i].label;
            en[i][2] = picapau_menu_items[i].description;
        }
        for (int i = 0; i < H; ++i) en_hud[i] = s_hud_choices[i];
    }
    for (int i = 0; i < N; ++i) {
        picapau_menu_items[i].section = picapau_tr(en[i][0]);
        picapau_menu_items[i].label = picapau_tr(en[i][1]);
        picapau_menu_items[i].description = picapau_tr(en[i][2]);
    }
    for (int i = 0; i < H; ++i) s_hud_choices[i] = picapau_tr(en_hud[i]);
    s_special_choices[0] = picapau_tr("Off");
}

#if RECOMP_LAUNCHER
#include "app_launcher.h"

#define COPY(dst, src) snprintf((dst), sizeof(dst), "%s", (src))
#define COPYT(dst, src) COPY(dst, picapau_tr(src))   /* shown to the player */
#define PKG "picapau-presentation"

static RecompLauncherCModProvider s_base, s_wrap;
static int s_staged_hud = -1, s_staged_ghosts = -1, s_staged_shadows = -1, s_staged_sky = -1, s_staged_vivid = -1;
static int s_staged_depth = -1, s_staged_light = -1;
static int s_staged_particles = -1, s_staged_bloom = -1, s_staged_contact = -1;
static int s_staged_scenery = -1, s_staged_fps = -1;
static int s_staged_reach = -1;
static int s_staged_jump = -1;
static int s_staged_autopeck = -1, s_staged_jumppress = -1;
static int s_staged_special = -1;
static int s_staged_run = -1, s_staged_rumble = -1;
static const char *const k_special_values[] = { "off", "x", "y", "z", "mode" };
#define PKG_GAMEPLAY "picapau-gameplay"
static const char *const k_reach_values[] = { "original", "larger", "much", "huge" };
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
static int staged_reach(void) { return s_staged_reach >= 0 ? s_staged_reach : picapau_gameplay_reach(); }
static int staged_jump(void) { return s_staged_jump >= 0 ? s_staged_jump : picapau_gameplay_jump(); }
static int staged_autopeck(void) { return s_staged_autopeck >= 0 ? s_staged_autopeck : picapau_gameplay_autopeck(); }
static int staged_jumppress(void) { return s_staged_jumppress >= 0 ? s_staged_jumppress : picapau_gameplay_jumppress(); }
static int staged_rumble(void) { return s_staged_rumble >= 0 ? s_staged_rumble : picapau_gameplay_rumble(); }
static int staged_run(void) { return s_staged_run >= 0 ? s_staged_run : picapau_gameplay_run(); }
static int staged_special(void) { return s_staged_special >= 0 ? s_staged_special : picapau_gameplay_special(); }
static int base_count(void *ctx) { return s_base.feature_count ? s_base.feature_count(ctx) : 0; }
static int own(const char *pkg) { return pkg && (!strcmp(pkg, PKG) || !strcmp(pkg, PKG_GAMEPLAY)); }

static int w_count(void *ctx) { return base_count(ctx) + 19; }

static int w_get(void *ctx, int i, RecompLauncherCModFeature *out)
{
    int n = base_count(ctx);
    if (i < n) return s_base.feature_get(ctx, i, out);
    if (!out || i > n + 18) return 0;
    memset(out, 0, sizeof *out);
    if (i == n + 18) {
        COPY(out->package_id, PKG_GAMEPLAY); COPYT(out->package_name, "Woody Woodpecker: gameplay");
        COPY(out->package_version, "1"); COPY(out->author, "PicaPauRecomp");
        COPYT(out->group, "Gameplay");
        COPY(out->id, "rumble"); COPYT(out->name, "Vibrate on damage");
        COPYT(out->description, "On: the controller vibrates when Woody Woodpecker is hit. Off: no vibration.");
        out->enabled = staged_rumble();
        COPYT(out->status, out->enabled ? "On" : "Off");
        out->quick = 1;
        return 1;
    }
    if (i == n + 17) {
        COPY(out->package_id, PKG_GAMEPLAY); COPYT(out->package_name, "Woody Woodpecker: gameplay");
        COPY(out->package_version, "1"); COPY(out->author, "PicaPauRecomp");
        COPYT(out->group, "Gameplay");
        COPY(out->id, "run"); COPYT(out->name, "Run button");
        COPYT(out->description, "On: gives running its own button. Hold B on the controller (Z on the keyboard) while walking to run, instead of tapping forward twice. Off: only the double tap runs. Changes the controls only.");
        out->enabled = staged_run();
        COPYT(out->status, out->enabled ? "On" : "Off");
        out->quick = 1;
        return 1;
    }
    if (i == n + 16) {
        COPY(out->package_id, PKG_GAMEPLAY); COPYT(out->package_name, "Woody Woodpecker: gameplay");
        COPY(out->package_version, "1"); COPY(out->author, "PicaPauRecomp");
        COPYT(out->group, "Gameplay");
        COPY(out->id, "special"); COPYT(out->name, "Special attack button");
        COPYT(out->description, "In the original game the special attack needs two buttons pressed together (A+B). Here you pick one button that does it alone. Off: the original, A+B. Changes the controls only.");
        int b = staged_special();
        out->enabled = b != PICAPAU_SPECIAL_OFF;
        out->option_count = 1;
        COPYT(out->status, b ? s_special_choices[b] : "Off");
        out->quick = 1;
        return 1;
    }
    if (i == n + 14 || i == n + 15) {
        int peck = i == n + 14;
        COPY(out->package_id, PKG_GAMEPLAY); COPYT(out->package_name, "Woody Woodpecker: gameplay");
        COPY(out->package_version, "1"); COPY(out->author, "PicaPauRecomp");
        COPYT(out->group, "Gameplay");
        if (peck) {
            COPY(out->id, "autopeck"); COPYT(out->name, "Hold to attack");
            COPYT(out->description, "On: holding the attack button keeps Woody Woodpecker pecking with no pause between pecks. Off: the original, which stands still for about a third of a second between pecks. Changes gameplay.");
            out->enabled = staged_autopeck();
        } else {
            COPY(out->id, "jumppress"); COPYT(out->name, "Jump on press");
            COPYT(out->description, "On: holding the jump button after a landing does not jump again; release it and press it for the next jump. Off: the original, which keeps jumping while the button is held. Changes gameplay.");
            out->enabled = staged_jumppress();
        }
        COPYT(out->status, out->enabled ? "On" : "Off");
        out->quick = 1;
        return 1;
    }
    if (i == n + 13) {
        COPY(out->package_id, PKG_GAMEPLAY); COPYT(out->package_name, "Woody Woodpecker: gameplay");
        COPY(out->package_version, "1"); COPY(out->author, "PicaPauRecomp");
        COPYT(out->group, "Gameplay");
        COPY(out->id, "jump"); COPYT(out->name, "Modern jump");
        COPYT(out->description, "On: adapts Woody Woodpecker's jump to modern gameplay. Hold the button to jump higher, steer in the air, and jump just after leaving a ledge. Off: the original jump. Changes gameplay.");
        int j = staged_jump();
        out->enabled = j != 0;
        out->option_count = 0;
        COPYT(out->status, j ? "On" : "Off");
        out->quick = 1;
        return 1;
    }
    if (i == n + 12) {
        /* Gameplay: a separate package, because it changes game logic. */
        COPY(out->package_id, PKG_GAMEPLAY); COPYT(out->package_name, "Woody Woodpecker: gameplay");
        COPY(out->package_version, "1"); COPY(out->author, "PicaPauRecomp");
        COPYT(out->group, "Gameplay");
        COPY(out->id, "reach"); COPYT(out->name, "Modern attack");
        COPYT(out->description, "On: fixes the collision mistakes of the old gameplay. The peck reaches enemies in front of the beak, so you no longer have to walk into them to hit. Off: the original peck. Changes gameplay.");
        int r = staged_reach();
        out->enabled = r != PICAPAU_REACH_ORIGINAL;
        out->option_count = 0;   /* one size: on = Larger */
        COPYT(out->status, r ? "On" : "Off");
        out->quick = 1;
        return 1;
    }
    COPY(out->package_id, PKG); COPYT(out->package_name, "Woody Woodpecker: remaster");
    COPY(out->package_version, "1"); COPY(out->author, "PicaPauRecomp");
    COPYT(out->group, "Presentation");
    if (i == n) {
        COPY(out->id, "hud"); COPYT(out->name, "HUD at the edges (widescreen)");
        COPYT(out->description, "Moves score, money, lives and energy to the edges of the wide screen. Off keeps the HUD where the Mega Drive had it. Presentation only.");
        out->enabled = staged_hud() != PICAPAU_HUD_ORIGINAL;
        out->option_count = 1;
        COPYT(out->status, staged_hud() == PICAPAU_HUD_SAFE ? "16:9 safe area" :
             staged_hud() == PICAPAU_HUD_EDGES ? "Screen edges" : "Original position");
    } else if (i == n + 3) {
        COPY(out->id, "sky"); COPYT(out->name, "Sky gradient");
        COPYT(out->description, "Replaces the flat stage sky with a gradient: deeper blue at the top, pale near the horizon. Presentation only.");
        out->enabled = staged_sky();
        COPYT(out->status, out->enabled ? "On" : "Off");
    } else if (i == n + 4) {
        COPY(out->id, "vivid"); COPYT(out->name, "Vivid colours");
        COPYT(out->description, "Raises colour saturation by 20% while keeping brightness. Presentation only.");
        out->enabled = staged_vivid();
        COPYT(out->status, out->enabled ? "On" : "Off");
    } else if (i == n + 5) {
        COPY(out->id, "depth"); COPYT(out->name, "Background depth");
        COPYT(out->description, "Adds a light bluish haze to the far layer (mountains, distant trees) so it reads as distant. Presentation only.");
        out->enabled = staged_depth();
        COPYT(out->status, out->enabled ? "On" : "Off");
    } else if (i == n + 6) {
        COPY(out->id, "light"); COPYT(out->name, "Lighting and vignette");
        COPYT(out->description, "Soft light from the top left, a slightly brighter top and gently darkened corners. Presentation only.");
        out->enabled = staged_light();
        COPYT(out->status, out->enabled ? "On" : "Off");
    } else if (i == n + 7) {
        COPY(out->id, "particles"); COPYT(out->name, "Particles (leaves and sparkles)");
        COPYT(out->description, "Falling leaves and small floating sparkles across the stage. Presentation only.");
        out->enabled = staged_particles();
        COPYT(out->status, out->enabled ? "On" : "Off");
    } else if (i == n + 8) {
        COPY(out->id, "bloom"); COPYT(out->name, "Bloom");
        COPYT(out->description, "Soft glow around the brightest sprite pixels, such as items and coins. Presentation only.");
        out->enabled = staged_bloom();
        COPYT(out->status, out->enabled ? "On" : "Off");
    } else if (i == n + 9) {
        COPY(out->id, "contact"); COPYT(out->name, "Ground contact shadows");
        COPYT(out->description, "Oval shadow on the ground under characters that shrinks when they jump. Presentation only.");
        out->enabled = staged_contact();
        COPYT(out->status, out->enabled ? "On" : "Off");
    } else if (i == n + 11) {
        COPY(out->id, "fps"); COPYT(out->name, "FPS counter");
        COPYT(out->description, "Shows the real frame rate (half-second average) in the top-right corner on every screen. Presentation only.");
        out->enabled = staged_fps();
        COPYT(out->status, out->enabled ? "On" : "Off");
    } else if (i == n + 10) {
        COPY(out->id, "scenery"); COPYT(out->name, "Scenery shadows");
        COPYT(out->description, "Trees, ground and bushes (front layer) cast the same shadow as the characters onto the background: 2 px down and right, 35% darker. Presentation only.");
        out->enabled = staged_scenery();
        COPYT(out->status, out->enabled ? "On" : "Off");
    } else if (i == n + 2) {
        COPY(out->id, "shadows"); COPYT(out->name, "Sprite shadows");
        COPYT(out->description, "Drop shadow for characters and objects: 2 px down and right, 35% darker, no blur. The HUD gets no shadow. Presentation only.");
        out->enabled = staged_shadows();
        COPYT(out->status, out->enabled ? "On" : "Off");
    } else {
        COPY(out->id, "ghosts"); COPYT(out->name, "Object preview in the margins");
        COPYT(out->description, "Shows enemies and items the game has not spawned yet in the side margins, without activating them. The real object spawns at the same spot when it comes into range.");
        out->enabled = staged_ghosts();
        COPYT(out->status, out->enabled ? "On" : "Off");
    }
    out->quick = 1;
    return 1;
}

static int w_option(void *ctx, const char *pkg, const char *feat, int i, RecompLauncherCModOption *out)
{
    if (!own(pkg)) return s_base.feature_option_get ? s_base.feature_option_get(ctx, pkg, feat, i, out) : 0;
    if (out && i == 0 && feat && !strcmp(feat, "special")) {
        memset(out, 0, sizeof *out);
        out->type = RECOMP_MOD_OPTION_CHOICE; out->step = 1; out->choice_count = PICAPAU_SPECIAL_MAX;
        COPY(out->id, "button"); COPYT(out->label, "Button");
        COPYT(out->description, "The controller button that does A+B. X is Y on an Xbox pad, triangle on PlayStation and the A key.");
        int b = staged_special();
        COPY(out->value, k_special_values[b ? b : PICAPAU_SPECIAL_X]);
        COPY(out->default_value, "x");
        return 1;
    }
    if (out && i == 0 && feat && !strcmp(feat, "reach")) {
        memset(out, 0, sizeof *out);
        out->type = RECOMP_MOD_OPTION_CHOICE; out->step = 1; out->choice_count = 3;
        COPY(out->id, "size"); COPYT(out->label, "Peck hit area");
        COPYT(out->description, "Larger: about 15x15 px. The original peck is 5x5 px.");
        int r = staged_reach();
        COPY(out->value, k_reach_values[r ? r : 1]);
        COPY(out->default_value, "larger");
        return 1;
    }
    if (!out || i != 0 || !feat || strcmp(feat, "hud")) return 0;
    memset(out, 0, sizeof *out);
    out->type = RECOMP_MOD_OPTION_CHOICE; out->step = 1; out->choice_count = 2;
    COPY(out->id, "mode"); COPYT(out->label, "HUD position");
    COPYT(out->description, "Screen edges, or limited to a centred 16:9 area.");
    COPY(out->value, staged_hud() == PICAPAU_HUD_SAFE ? "safe" : "edges");
    COPY(out->default_value, "edges");
    return 1;
}

static int w_choice(void *ctx, const char *pkg, const char *feat, const char *opt, int i,
                    RecompLauncherCModChoice *out)
{
    if (!own(pkg))
        return s_base.feature_choice_get ? s_base.feature_choice_get(ctx, pkg, feat, opt, i, out) : 0;
    if (out && opt && !strcmp(opt, "button") && i >= 0 && i < PICAPAU_SPECIAL_MAX) {
        memset(out, 0, sizeof *out);
        COPY(out->value, k_special_values[i + 1]);
        COPY(out->label, s_special_choices[i + 1]);
        return 1;
    }
    if (out && opt && !strcmp(opt, "size") && i >= 0 && i < 3) {
        static const char *const labels[] = { "Larger", "Much larger", "Huge" };
        memset(out, 0, sizeof *out);
        COPY(out->value, k_reach_values[i + 1]);
        COPYT(out->label, labels[i]);
        return 1;
    }
    if (!out || !opt || strcmp(opt, "mode") || i < 0 || i > 1) return 0;
    memset(out, 0, sizeof *out);
    COPY(out->value, i ? "safe" : "edges");
    COPYT(out->label, i ? "16:9 safe area" : "Screen edges");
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
    if (feat && !strcmp(feat, "autopeck")) { s_staged_autopeck = on != 0; return 1; }
    if (feat && !strcmp(feat, "jumppress")) { s_staged_jumppress = on != 0; return 1; }
    if (feat && !strcmp(feat, "run")) { s_staged_run = on != 0; return 1; }
    if (feat && !strcmp(feat, "rumble")) { s_staged_rumble = on != 0; return 1; }
    if (feat && !strcmp(feat, "special")) {
        if (!on) s_staged_special = PICAPAU_SPECIAL_OFF;
        else if (staged_special() == PICAPAU_SPECIAL_OFF) s_staged_special = PICAPAU_SPECIAL_X;
        return 1;
    }
    if (feat && !strcmp(feat, "jump")) {
        s_staged_jump = on != 0;
        return 1;
    }
    if (feat && !strcmp(feat, "reach")) {
        if (!on) s_staged_reach = PICAPAU_REACH_ORIGINAL;
        else if (staged_reach() == PICAPAU_REACH_ORIGINAL) s_staged_reach = 1;
        return 1;
    }
    return 0;
}

static int w_set(void *ctx, const char *pkg, const char *feat, const char *opt, const char *val)
{
    if (!own(pkg)) return s_base.feature_set_option ? s_base.feature_set_option(ctx, pkg, feat, opt, val) : 0;
    if (feat && !strcmp(feat, "special") && opt && !strcmp(opt, "button")) {
        for (int k = 1; k <= PICAPAU_SPECIAL_MAX; ++k)
            if (val && !strcmp(val, k_special_values[k])) { s_staged_special = k; return 1; }
        return 0;
    }
    if (feat && !strcmp(feat, "reach") && opt && !strcmp(opt, "size")) {
        for (int k = 1; k <= PICAPAU_REACH_MAX; ++k)
            if (val && !strcmp(val, k_reach_values[k])) { s_staged_reach = k; return 1; }
        return 0;
    }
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
    if (s_staged_reach >= 0) picapau_gameplay_set_reach(s_staged_reach);
    s_staged_reach = -1;
    if (s_staged_jump >= 0) picapau_gameplay_set_jump(s_staged_jump);
    s_staged_jump = -1;
    if (s_staged_autopeck >= 0) picapau_gameplay_set_autopeck(s_staged_autopeck);
    if (s_staged_jumppress >= 0) picapau_gameplay_set_jumppress(s_staged_jumppress);
    s_staged_autopeck = s_staged_jumppress = -1;
    if (s_staged_special >= 0) picapau_gameplay_set_special(s_staged_special);
    s_staged_special = -1;
    if (s_staged_run >= 0) picapau_gameplay_set_run(s_staged_run);
    s_staged_run = -1;
    if (s_staged_rumble >= 0) picapau_gameplay_set_rumble(s_staged_rumble);
    s_staged_rumble = -1;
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
