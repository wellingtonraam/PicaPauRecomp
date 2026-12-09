#pragma once
/* Pica-Pau gameplay options. Unlike the presentation options these change
 * game logic, so they are kept apart and are off by default. */
#include <stddef.h>
#include <stdint.h>

/* Attack reach: 0 = original peck box, 1 = larger peck box. Bigger levels
 * were tried and are kept commented out in picapau_gameplay.c. */
enum { PICAPAU_REACH_ORIGINAL = 0, PICAPAU_REACH_MAX = 1 };
void picapau_gameplay_set_reach(int level);
int picapau_gameplay_reach(void);

/* Jump feel: 0 = original, 1 = modern: smooth arc whose height follows how
 * long the button is held (full jump = original height and airtime) and
 * Super Mario World style air control. */
enum { PICAPAU_JUMP_ORIGINAL = 0, PICAPAU_JUMP_MAX = 1 };
void picapau_gameplay_set_jump(int mode);
int picapau_gameplay_jump(void);

/* Hold to attack: holding B keeps pecking. Jump on press: holding C after
 * a landing does not jump again until C is released and pressed. */
void picapau_gameplay_set_autopeck(int on);
int picapau_gameplay_autopeck(void);
void picapau_gameplay_set_jumppress(int on);
int picapau_gameplay_jumppress(void);

/* GameSpec.instruction_hook (sites declared in game/game.toml). */
int picapau_gameplay_hook(uint32_t pc);

/* Netplay peers must agree on game-logic options. */
void picapau_gameplay_netplay_image(char *out, size_t cap);
int picapau_gameplay_netplay_adopt(const char *line);
