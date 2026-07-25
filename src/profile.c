#include "game.h"

const game_profile GAME_PROFILE = {
    .id = "chumrunner",
    .title = "CHUMRUNNER",
    .tagline = "DISTRICT HEISTS // CONSEQUENCES",
    .resource_label = "EDGE",
    .currency_label = "CRED",
    .audio_paths = {
        "assets/audio/core/noir/interface/terminal_confirm.wav",
        "assets/audio/core/noir/combat/combat_start.wav",
        "assets/audio/core/noir/world/save_game.wav",
        "assets/audio/core/noir/combat/pistol_shot.wav",
        "assets/audio/core/noir/combat/melee_hit.wav",
        "assets/audio/core/noir/matrix/program_attack.wav",
        "assets/audio/core/noir/security/hack_success.wav",
        "assets/audio/core/noir/security/trace_warning.wav",
        "assets/audio/core/noir/world/credits_transfer.wav",
        "assets/audio/core/noir/interface/dialogue_blip.wav",
        "assets/audio/core/noir/stealth/alarm_raise.wav",
        "assets/audio/core/noir/stealth/alarm_clear.wav",
        "assets/audio/state/world-ambience/world_crowd.wav",
        "assets/audio/state/world-music/world_score.wav",
        "assets/audio/state/combat-music/combat_score.wav",
        "assets/audio/state/matrix-music/matrix_score.wav",
        "assets/audio/core/noir/combat/melee_swing.wav"
    },
    .encounter_stride = 96,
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
