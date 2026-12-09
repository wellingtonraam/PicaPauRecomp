#pragma once
#include "game_video.h"
#include <stdint.h>

typedef struct {
    uint64_t frames, wide_frames, checks, errors, slice_failures;
    int last_width;
} PicapauVideoStats;

extern const GameVideo picapau_video;
void picapau_video_stats(PicapauVideoStats *out);

enum { PICAPAU_HUD_ORIGINAL = 0, PICAPAU_HUD_EDGES = 1, PICAPAU_HUD_SAFE = 2 };
void picapau_video_set_hud(int mode);
int picapau_video_hud(void);
/* Inactive preview of objects beyond the game's spawn window (default on). */
void picapau_video_set_ghosts(int on);
int picapau_video_ghosts(void);
/* Sprite drop shadows: +2,+2 px, 35%, no blur; HUD excluded (default off). */
void picapau_video_set_shadows(int on);
int picapau_video_shadows(void);
/* Remaster look: sky gradient and vivid colours (default off). */
void picapau_video_set_sky(int on);
int picapau_video_sky(void);
void picapau_video_set_vivid(int on);
int picapau_video_vivid(void);
/* Remaster look: depth haze on the far layer and soft lighting/vignette. */
void picapau_video_set_depth(int on);
int picapau_video_depth(void);
void picapau_video_set_light(int on);
int picapau_video_light(void);
/* Remaster look: particles, bloom on bright sprites, contact shadows. */
void picapau_video_set_particles(int on);
int picapau_video_particles(void);
void picapau_video_set_bloom(int on);
int picapau_video_bloom(void);
void picapau_video_set_contact(int on);
int picapau_video_contact(void);
/* Scenery shadows: plane A (trees, ground) casts the sprite shadow onto the far plane. */
void picapau_video_set_scenery_shadows(int on);
int picapau_video_scenery_shadows(void);
/* Optional FPS counter in the top-right corner (default off). */
void picapau_video_set_fps(int on);
int picapau_video_fps(void);
