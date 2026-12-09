/* GameSpec for Férias Frustradas do Pica-Pau (Tec Toy, 1995), Brazil.
 * Entry/IRQ addresses: REVERSE_ENGINEERING.md F-005. */
#include "game_spec.h"
#include "genesis_runtime.h"
#include "picapau_video.h"
#include "picapau_options.h"
#include "picapau_gameplay.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void title_entry(void) { recomp_call_addr(0x00020Au); }
static void title_vblank(void) { recomp_call_addr(0x00032Eu); }
static void title_hblank(void) { recomp_call_addr(0x00032Au); }

/* PICAPAU_VIDEO_LOG=N prints widescreen statistics every N frames. */
static void frame_post(uint64_t frame_count)
{
    static int every = -1; static unsigned n; (void)frame_count;
    if (every < 0) {
        const char *e = getenv("PICAPAU_VIDEO_LOG"); every = e ? atoi(e) : 0;
        const char *h = getenv("PICAPAU_HUD"); /* original | edges | safe */
        if (h) picapau_video_set_hud(!strcmp(h, "original") ? PICAPAU_HUD_ORIGINAL :
                                     !strcmp(h, "safe") ? PICAPAU_HUD_SAFE : PICAPAU_HUD_EDGES);
        const char *g = getenv("PICAPAU_GHOSTS"); /* 0 = hide objects beyond the spawn window */
        if (g) picapau_video_set_ghosts(atoi(g) != 0);
        const char *sh = getenv("PICAPAU_SHADOWS"); /* 1 = sprite drop shadows */
        if (sh) picapau_video_set_shadows(atoi(sh) != 0);
        const char *sk = getenv("PICAPAU_SKY");   /* 1 = sky gradient */
        if (sk) picapau_video_set_sky(atoi(sk) != 0);
        const char *vv = getenv("PICAPAU_VIVID"); /* 1 = vivid colours */
        if (vv) picapau_video_set_vivid(atoi(vv) != 0);
        const char *dp = getenv("PICAPAU_DEPTH"); /* 1 = depth haze */
        if (dp) picapau_video_set_depth(atoi(dp) != 0);
        const char *lt = getenv("PICAPAU_LIGHT"); /* 1 = lighting/vignette */
        if (lt) picapau_video_set_light(atoi(lt) != 0);
        const char *pt = getenv("PICAPAU_PARTICLES"); /* 1 = leaves and motes */
        if (pt) picapau_video_set_particles(atoi(pt) != 0);
        const char *bl = getenv("PICAPAU_BLOOM");     /* 1 = glow on bright sprites */
        if (bl) picapau_video_set_bloom(atoi(bl) != 0);
        const char *ct = getenv("PICAPAU_CONTACT");   /* 1 = contact shadows */
        if (ct) picapau_video_set_contact(atoi(ct) != 0);
        const char *sc = getenv("PICAPAU_SCENERY");   /* 1 = scenery shadows */
        if (sc) picapau_video_set_scenery_shadows(atoi(sc) != 0);
        const char *fp = getenv("PICAPAU_FPS");       /* 1 = FPS counter */
        if (fp) picapau_video_set_fps(atoi(fp) != 0);
        const char *rc = getenv("PICAPAU_REACH");     /* 0..1 = attack reach */
        if (rc) picapau_gameplay_set_reach(atoi(rc));
        const char *jm = getenv("PICAPAU_JUMP");      /* 0..1 = jump feel */
        if (jm) picapau_gameplay_set_jump(atoi(jm));
        const char *ap = getenv("PICAPAU_AUTOPECK");  /* 0/1 = hold to attack */
        if (ap) picapau_gameplay_set_autopeck(atoi(ap));
        const char *jp = getenv("PICAPAU_JUMPPRESS"); /* 0/1 = jump on press */
        if (jp) picapau_gameplay_set_jumppress(atoi(jp));
    }
    if (every <= 0 || ++n % (unsigned)every) return;
    PicapauVideoStats s; picapau_video_stats(&s);
    fprintf(stderr, "[PICAPAU-VIDEO] frames=%llu wide=%llu checks=%llu errors=%llu slice_fail=%llu width=%d\n",
            (unsigned long long)s.frames, (unsigned long long)s.wide_frames,
            (unsigned long long)s.checks, (unsigned long long)s.errors,
            (unsigned long long)s.slice_failures, s.last_width);
}

const GameSpec g_game_spec = {
    .display_name = "Ferias Frustradas do Pica-Pau",
    .short_name = "PICAPAU",
    .boxart = "boxart.tga",
    .video = &picapau_video,
    .video_default = "off",
    .load_settings = picapau_options_load,
#if RECOMP_LAUNCHER
    .mods = picapau_options_mods,
#endif
    .expected_rom_crc32 = 0x7B2E416Du,
    .expected_rom_size = 1048576u,
    .call_entry_point = title_entry,
    .call_vblank = title_vblank,
    .call_hblank = title_hblank,
    .on_frame_post = frame_post,
    .instruction_hook = picapau_gameplay_hook,
    .netplay_config_image = picapau_gameplay_netplay_image,
    .netplay_config_adopt = picapau_gameplay_netplay_adopt,
    .menu_items = picapau_menu_items,
    .menu_item_count = 16,
    .menu_save = picapau_options_menu_save,
};
