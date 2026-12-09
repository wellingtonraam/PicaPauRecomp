#pragma once
/* Pica-Pau presentation options (HUD anchors, object preview) for the
 * launcher's Mods page; persisted in picapau.ini beside settings.ini. */
struct RecompLauncherCModProvider;
void picapau_options_load(const char *settings_path);
int picapau_options_save(void);
const struct RecompLauncherCModProvider *picapau_options_mods(const struct RecompLauncherCModProvider *base);
