#include "game.h"

const game_profile GAME_PROFILE = {
    .id = "chumrunner",
    .title = "CHUMRUNNER",
    .tagline = "NIGHT HEISTS // TACTICAL CREW",
    .location = "NULL MARKET",
    .resource_label = "EDGE",
    .currency_label = "CRED",
    .enemy_name = "ICE SENTINEL",
    .objective = "Find the cyan contact and press Enter.",
    .world = {
        "####################",
        "#....N.............#",
        "#..####.....~~~....#",
        "#...........~~~....#",
        "#.....####.........#",
        "#..................#",
        "#..~~~.......####..#",
        "#..~~~.............#",
        "#........N.........#",
        "#.....######.......#",
        "#..................#",
        "####################"
    },
    .audio_paths = {
        "assets/audio/core/noir/interface/terminal_confirm.wav",
        "assets/audio/core/noir/security/hack_start.wav",
        "assets/audio/core/noir/world/objective_update.wav"
    },
    .start_x = 2,
    .start_y = 2,
    .encounter_stride = 18,
    .background = UINT32_C(0x061018),
    .panel = UINT32_C(0x102536),
    .ground = UINT32_C(0x18384a),
    .wall = UINT32_C(0x385a70),
    .hazard = UINT32_C(0x8c255f),
    .accent = UINT32_C(0x32f5d2),
    .player = UINT32_C(0xffd166),
    .enemy = UINT32_C(0xff477e),
    .text = UINT32_C(0xe6fbff)
};
