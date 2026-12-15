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
        const char *jm = getenv("PICAPAU_JUMP");      /* 0/1 = modern jump */
        if (jm) picapau_gameplay_set_jump(atoi(jm) != 0);
        const char *ap = getenv("PICAPAU_AUTOPECK");  /* 0/1 = hold to attack */
        if (ap) picapau_gameplay_set_autopeck(atoi(ap));
        const char *jp = getenv("PICAPAU_JUMPPRESS"); /* 0/1 = jump on press */
        if (jp) picapau_gameplay_set_jumppress(atoi(jp));
        const char *sp = getenv("PICAPAU_SPECIAL");   /* 0..4 = special button */
        if (sp) picapau_gameplay_set_special(atoi(sp));
        const char *rb = getenv("PICAPAU_RUN");       /* 0/1 = run button */
        if (rb) picapau_gameplay_set_run(atoi(rb) != 0);
    }
    if (every <= 0 || ++n % (unsigned)every) return;
    PicapauVideoStats s; picapau_video_stats(&s);
    fprintf(stderr, "[PICAPAU-VIDEO] frames=%llu wide=%llu checks=%llu errors=%llu slice_fail=%llu width=%d\n",
            (unsigned long long)s.frames, (unsigned long long)s.wide_frames,
            (unsigned long long)s.checks, (unsigned long long)s.errors,
            (unsigned long long)s.slice_failures, s.last_width);
}

/* ---- Save states ----
 * The host C stack of the recompiled game cannot be saved, so a state is
 * taken only at one known point and a load restarts the game there.
 *   $000352  mode dispatcher: loop at $00036E calls the handler of mode
 *            $FF0000 through the table at $010258 (JSR at $0003A4, returns
 *            to $0003A6).
 *   $001B70  stage handler (play): its per-frame loop ($001CF6) ends with
 *            the frame wait JSR $000508 at $001D3A (returns to $001D40).
 *   $0023AA  stage handler (demo): same loop shape, wait at $0024EE
 *            (returns to $0024F4).
 *   $000508  frame wait: LINK A6,#0, then polls $FF0002 (interrupt poll).
 * Boundary = the fiber parked in that poll with exactly this chain. A load
 * unwinds $000508's frame and resumes the stage loop after the wait; when the
 * stage ends, its RTS returns into the dispatcher loop at $00036E. */
#define SS_PLAY_RET   0x001D40u
#define SS_DEMO_RET   0x0024F4u
#define SS_MODE_RET   0x0003A6u
#define SS_DISPATCH   0x00036Eu

static uint32_t ram32(uint32_t a)
{
    a &= 0xFFFFu;
    return (uint32_t)g_ram[a] << 24 | (uint32_t)g_ram[(a + 1) & 0xFFFFu] << 16 |
           (uint32_t)g_ram[(a + 2) & 0xFFFFu] << 8 | g_ram[(a + 3) & 0xFFFFu];
}

/* A6 = $000508's frame: [A6] saved A6, [A6+4] return into the stage loop;
 * the stage handler's own frame returns into the dispatcher. */
static int at_stage_wait(void)
{
    uint32_t a6 = g_cpu.A[6] & 0xFFFFFFu;
    if ((a6 & 0xFF0000u) != 0xFF0000u || (g_cpu.A[7] & 0xFFFFFFu) != a6) return 0;
    uint32_t ret = ram32(a6 + 4) & 0xFFFFFFu;
    if (ret != SS_PLAY_RET && ret != SS_DEMO_RET) return 0;
    uint32_t up = ram32(a6) & 0xFFFFFFu;
    if ((up & 0xFF0000u) != 0xFF0000u || (ram32(up + 4) & 0xFFFFFFu) != SS_MODE_RET) return 0;
    return (int)ret;
}

static int state_at_boundary(void) { return at_stage_wait() != 0; }

static uint32_t save_resume_pc(uint8_t mode)
{
    (void)mode;   /* the restored stack, not the mode byte, says where we are */
    int ret = at_stage_wait();
    return ret ? (uint32_t)ret : GAME_RESUME_PC_UNSUPPORTED;
}

static void call_resume(uint32_t pc)
{
    if (pc == SS_PLAY_RET || pc == SS_DEMO_RET) {   /* finish $000508: UNLK A6, RTS */
        g_cpu.A[7] = g_cpu.A[6];
        g_cpu.A[6] = ram32(g_cpu.A[7]); g_cpu.A[7] += 4;
        g_cpu.A[7] += 4;
    }
    recomp_call_addr(pc);
}

/* The adapter's simulation state at the boundary: a tag, then the in-air
 * state of the modern jump (the gameplay hook's other per-call flag is clear
 * outside its routine). */
static const char s_state_tag[8] = "PICAPAU2";
static size_t state_size(void) { return sizeof s_state_tag + picapau_gameplay_state_size(); }
static int state_save(void *data, size_t size)
{
    if (size != state_size()) return 0;
    memcpy(data, s_state_tag, sizeof s_state_tag);
    picapau_gameplay_state_save((char *)data + sizeof s_state_tag);
    return 1;
}
static int state_load(const void *data, size_t size, int apply)
{
    if (size != state_size() || memcmp(data, s_state_tag, sizeof s_state_tag)) return 0;
    if (apply) picapau_gameplay_state_load((const char *)data + sizeof s_state_tag);
    return 1;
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
    .input_remap = picapau_gameplay_input_remap,
    .netplay_config_image = picapau_gameplay_netplay_image,
    .netplay_config_adopt = picapau_gameplay_netplay_adopt,
    .menu_items = picapau_menu_items,
    .menu_item_count = 19,
    .menu_save = picapau_options_menu_save,
    /* Save states: see the boundary notes above. Raw machine payloads are
     * only valid for the build that wrote them. */
    .state_build_id = "picapau " __DATE__ " " __TIME__,
    .state_size = state_size,
    .state_save = state_save,
    .state_load = state_load,
    .state_at_boundary = state_at_boundary,
    .save_resume_pc = save_resume_pc,
    .call_resume = call_resume,
    .dispatch_main_loop_pc = SS_DISPATCH,
};
