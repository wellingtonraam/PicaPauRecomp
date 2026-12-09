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
