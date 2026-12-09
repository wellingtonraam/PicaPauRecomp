#pragma once
/* Pica-Pau presentation options (HUD anchors, object preview) for the
 * launcher's Mods page; persisted in picapau.ini beside settings.ini. */
#include "game_spec.h"
struct RecompLauncherCModProvider;
void picapau_options_load(const char *settings_path);
int picapau_options_save(void);
const struct RecompLauncherCModProvider *picapau_options_mods(const struct RecompLauncherCModProvider *base);
/* Rows for the in-game menu (GameSpec.menu_items). */
extern const GameMenuItem picapau_menu_items[];
extern const int picapau_menu_item_count;
void picapau_options_menu_save(void);
