#include "game_spec.h"
#include "genesis_runtime.h"

static void title_entry(void) { recomp_call_addr(0x00020Au); }
static void title_vblank(void) { recomp_call_addr(0x00032Eu); }
static void title_hblank(void) { recomp_call_addr(0x00032Au); }

const GameSpec g_game_spec = {
    .display_name = "Ferias Frustradas do Pica-Pau",
    .short_name = "PICAPAU",
    .boxart = "boxart.tga",
    .expected_rom_crc32 = 0x7B2E416Du,
    .expected_rom_size = 1048576u,
    .call_entry_point = title_entry,
    .call_vblank = title_vblank,
    .call_hblank = title_hblank,
};
