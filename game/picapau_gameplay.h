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

/* Hold to attack: holding B keeps pecking. Jump on press: holding C after
 * a landing does not jump again until C is released and pressed. */
void picapau_gameplay_set_autopeck(int on);
int picapau_gameplay_autopeck(void);
void picapau_gameplay_set_jumppress(int on);
int picapau_gameplay_jumppress(void);

/* Special button: one extra pad button presses A+B together, the
 * combination that starts the special attack. 0 = off, otherwise which
 * Genesis button does it (rebindable in the launcher's controls):
 * 1 = X (default: Y on an Xbox pad, triangle on PlayStation, key A),
 * 2 = Y, 3 = Z, 4 = Mode. */
enum { PICAPAU_SPECIAL_OFF = 0, PICAPAU_SPECIAL_X = 1, PICAPAU_SPECIAL_MAX = 4 };
void picapau_gameplay_set_special(int button);
int picapau_gameplay_special(void);
/* GameSpec.input_remap */
uint16_t picapau_gameplay_input_remap(int player, uint16_t mask);

/* Modern jump (PULO MODERNO): while Woody Woodpecker is in the air his jump
 * follows Super Mario Bros. 3 style physics instead of the original ones:
 * launch speed by running speed, slow gravity while the button is held and
 * the rise is fast, fast gravity otherwise, air steering and skid, coyote
 * time and a jump buffer. On the ground nothing changes. 0 off, 1 on. */
void picapau_gameplay_set_jump(int on);
int picapau_gameplay_jump(void);

/* Run button: Genesis A alone (pad B, key Z) held with a direction runs,
 * as the double tap forward does. */
void picapau_gameplay_set_run(int on);

/* Vibrate on damage: the controller rumbles when Pica-Pau is hit. Host
 * output only, on by default. */
void picapau_gameplay_set_rumble(int on);
int picapau_gameplay_rumble(void);
int picapau_gameplay_run(void);
/* Its in-air state, kept in save states. */
size_t picapau_gameplay_state_size(void);
void picapau_gameplay_state_save(void *out);
void picapau_gameplay_state_load(const void *in);

/* GameSpec.instruction_hook (sites declared in game/game.toml). */
int picapau_gameplay_hook(uint32_t pc);

/* Netplay peers must agree on game-logic options. */
void picapau_gameplay_netplay_image(char *out, size_t cap);
int picapau_gameplay_netplay_adopt(const char *line);
