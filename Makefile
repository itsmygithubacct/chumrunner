CC ?= cc
PYTHON ?= python3
NM ?= nm
STRIP ?= strip
.DEFAULT_GOAL := all

KILIX_GAME_KIT_DIR ?= third_party/kilix-game-kit
KILIX_GAME_KIT_ROOT := $(abspath $(KILIX_GAME_KIT_DIR))
include $(KILIX_GAME_KIT_DIR)/mk/game-kit.mk

KILIX_TOP_DOWN_DIR ?= third_party/kilix-top-down-engine
include $(KILIX_TOP_DOWN_DIR)/mk/kilix-top-down.mk

KILIX_WORLD_DIR ?= third_party/kilix-world
include $(KILIX_WORLD_DIR)/mk/kilix-world.mk

KILIX_ASSETS_DIR ?= third_party/kilix-assets
include $(KILIX_ASSETS_DIR)/mk/kilix-assets.mk

KILIX_UI_DIR ?= third_party/kilix-ui
include $(KILIX_UI_DIR)/mk/kilix-ui.mk

KILIX_STORY_DIR ?= third_party/kilix-story
include $(KILIX_STORY_DIR)/mk/kilix-story.mk

KILIX_CONTENT_DIR ?= third_party/kilix-content
KILIX_GAME_TOOLS_DIR ?= third_party/kilix-game-tools
KILIX_GAME_TOOLS_ROOT := $(abspath $(KILIX_GAME_TOOLS_DIR))
KILIX_GAME_TOOLS_PYTHONPATH := $(KILIX_GAME_TOOLS_ROOT)/src:$(abspath $(KILIX_CONTENT_DIR))/src
SOUND_GENERATOR_DIR ?= ../../kilix-apps/python-sound-generator

override CPPFLAGS += -D_DEFAULT_SOURCE -D_POSIX_C_SOURCE=200809L \
	-Ibuild $(KILIX_GAME_KIT_CPPFLAGS) $(KILIX_TD_CPPFLAGS) \
	$(KILIX_WORLD_CPPFLAGS) $(KILIX_ASSETS_CPPFLAGS) \
	$(KILIX_UI_CPPFLAGS) $(KILIX_STORY_CPPFLAGS)
CFLAGS ?= -O2 -g -std=c11 -Wall -Wextra -Wpedantic
PATH_MAP_CFLAGS := -ffile-prefix-map=$(CURDIR)=.
# The SDK libraries are built by recursive makes. Hand them the same map, so
# their debug info, and with it the linker's build ID in the stripped
# release, does not depend on where the tree is checked out.
export EXTRA_CFLAGS += $(PATH_MAP_CFLAGS)
HARDEN_CFLAGS := -fPIE
HARDEN_LDFLAGS := -pie -Wl,-z,relro,-z,now
GLIBC_BASELINE_LDFLAGS := -Wl,--wrap=fmodf,--wrap=sqrtf
LDLIBS := $(KILIX_ASSETS_LDLIBS) $(KILIX_WORLD_LDLIBS) \
	$(KILIX_GAME_KIT_LDLIBS)
STRICT_CFLAGS := -O2 -g -std=c11 -Wall -Wextra -Wpedantic -Werror \
	-Wconversion -Wsign-conversion -Wshadow -Wformat=2
SANITIZE_CFLAGS := -O1 -g -std=c11 -Wall -Wextra -Wpedantic \
	-fsanitize=address,undefined -fno-omit-frame-pointer

BIN := chumrunner
RELEASE_BIN := build/chumrunner-release
GAME_SRC := src/game.c src/game_world.c src/game_crew.c src/game_economy.c \
	src/game_combat.c src/game_story.c src/game_matrix.c src/game_validate.c \
	src/game_save.c src/game_selftest.c src/game_selftest_economy.c \
	src/game_selftest_campaign.c src/game_selftest_combat.c \
	src/game_selftest_systems.c src/game_selftest_story.c \
	src/game_selftest_state.c src/game_selftest_roster.c \
	src/game_selftest_routes.c
MAIN_SRC := src/main.c src/main_tests.c src/main_render_tests.c \
	src/main_art_tests.c src/main_input_tests.c src/main_ui_tests.c \
	src/main_release_tests.c src/main_capture.c src/main_effect_tests.c
RENDER_SRC := src/render.c src/render_assets.c src/render_world.c \
	src/render_hud.c src/render_combat.c src/render_matrix.c \
	src/render_story.c src/render_workstation.c
SHELL_SRC := src/settings.c src/records.c src/shell.c src/render_shell.c \
	src/main_shell_tests.c
SRC := $(MAIN_SRC) $(SHELL_SRC) src/input.c src/accessibility.c $(GAME_SRC) \
	src/contracts.c $(RENDER_SRC) src/audio.c src/telemetry.c src/profile.c \
	src/content.c src/localization.c src/release.c src/save_corruption.c \
	src/glibc_baseline.c
OBJ := $(patsubst src/%.c,build/%.o,$(SRC))

CONTENT_SOURCE := content/campaign.json
CONTENT_COMPILER := tools/compile_game_content.py
CONTENT_GENERATED := build/content_generated.h
CINEMATIC_SOURCE := assets/graphics/cinematics/index.json
CINEMATIC_COMPILER := tools/compile_cinematic_index.py
CINEMATIC_GENERATED := build/cinematics_generated.h
LOCALE_SOURCE := locales/en-US.json
LOCALE_CATALOG_GENERATOR := tools/generate_locale_catalog.py
LOCALE_COMPILER := tools/compile_localization.py
LOCALE_GENERATED := build/localization_generated.h
LOCALE_INPUTS := $(CONTENT_SOURCE) $(CINEMATIC_SOURCE) $(RENDER_SRC) \
	src/render_internal.h $(GAME_SRC) src/game_internal.h src/input.c \
	src/profile.c src/accessibility.c src/shell.c src/render_shell.c \
	src/settings.c src/records.c
CONTENT_SCHEMA_CHECKER := tools/check_content_schema.py
PARITY_PROFILE := packaging/full-parity-profile.json
PARITY_CHECKER := tools/check_parity_profile.py
COMPATIBILITY_POLICY := packaging/compatibility-policy.json
COMPATIBILITY_CHECKER := tools/check_compatibility_policy.py
PROVENANCE_POLICY := packaging/release-provenance.json
PROVENANCE_CHECKER := tools/check_release_provenance.py
SAVE_BOUNDARY_POLICY := packaging/save-boundary-policy.json
SAVE_BOUNDARY_CHECKER := tools/check_save_boundary_policy.py
SAVE_CORRUPTION_POLICY := packaging/save-corruption-policy.json
SAVE_CORRUPTION_CHECKER := tools/check_save_corruption_policy.py
# Seconds each native replay may take. A sanitized build needs about 120
# CPU seconds for the 65,536 mutations, so `sanitize` raises the limit.
SAVE_CORRUPTION_TIMEOUT ?= 120
FAILURE_MATRIX := packaging/failure-recovery-matrix.json
FAILURE_MATRIX_CHECKER := tools/check_failure_recovery_matrix.py
ARCHETYPE_ROUTE_MATRIX := packaging/archetype-route-matrix.json
ARCHETYPE_ROUTE_MATRIX_CHECKER := tools/check_archetype_route_matrix.py
ADVANCEMENT_POLICY := packaging/advancement-policy.json
ADVANCEMENT_POLICY_CHECKER := tools/check_advancement_policy.py
WORLD_TOPOLOGY_POLICY := packaging/world-topology-policy.json
WORLD_TOPOLOGY_CHECKER := tools/check_world_topology_policy.py
AREA_ACTION_POLICY := packaging/area-action-policy.json
AREA_ACTION_CHECKER := tools/check_area_action_policy.py
AREA_REVISIT_POLICY := packaging/area-revisit-policy.json
AREA_REVISIT_CHECKER := tools/check_area_revisit_policy.py
LOYALTY_POLICY := packaging/loyalty-policy.json
LOYALTY_CHECKER := tools/check_loyalty_policy.py
ROSTER_CONSEQUENCE_POLICY := packaging/roster-consequence-policy.json
ROSTER_CONSEQUENCE_CHECKER := tools/check_roster_consequence_policy.py
RUNNER_LOADOUT_POLICY := packaging/runner-loadout-policy.json
RUNNER_LOADOUT_CHECKER := tools/check_runner_loadout_policy.py
COMBAT_CHOICE_POLICY := packaging/combat-choice-policy.json
COMBAT_CHOICE_CHECKER := tools/check_combat_choice_policy.py
RECOVERY_ECONOMY_POLICY := packaging/recovery-economy-policy.json
RECOVERY_ECONOMY_CHECKER := tools/check_recovery_economy_policy.py
CAMPAIGN_ECONOMY_POLICY := packaging/campaign-economy-policy.json
CAMPAIGN_ECONOMY_CHECKER := tools/check_campaign_economy_policy.py
INVENTORY_OWNERSHIP_POLICY := packaging/inventory-ownership-policy.json
INVENTORY_OWNERSHIP_CHECKER := tools/check_inventory_ownership_policy.py
INVENTORY_VERBS_POLICY := packaging/inventory-verbs-policy.json
INVENTORY_VERBS_CHECKER := tools/check_inventory_verbs_policy.py
STORE_AVAILABILITY_POLICY := packaging/store-availability-policy.json
STORE_AVAILABILITY_CHECKER := tools/check_store_availability_policy.py
ACQUISITION_ROUTE_POLICY := packaging/acquisition-route-policy.json
ACQUISITION_ROUTE_CHECKER := tools/check_acquisition_route_policy.py
STASH_LIFECYCLE_POLICY := packaging/stash-lifecycle-policy.json
STASH_LIFECYCLE_CHECKER := tools/check_stash_lifecycle_policy.py
CONTROLLER_INPUT_POLICY := packaging/controller-input-policy.json
CONTROLLER_INPUT_CHECKER := tools/check_controller_input_policy.py
ACCESSIBILITY_POLICY := packaging/accessibility-policy.json
ACCESSIBILITY_CHECKER := tools/check_accessibility_policy.py
AUDIO_STATE_POLICY := packaging/audio-state-policy.json
AUDIO_STATE_CHECKER := tools/check_audio_state_policy.py
AUDIO_PROVENANCE_POLICY := packaging/audio-provenance-policy.json
AUDIO_PROVENANCE_CHECKER := tools/check_audio_provenance.py
AUDIO_REVIEW_POLICY := packaging/audio-review-policy.json
AUDIO_REVIEW_CHECKER := tools/check_audio_review.py
ADAPTIVE_AUDIO_GENERATOR := tools/generate_adaptive_audio.py
ADAPTIVE_AUDIO_ROOT := assets/audio/adaptive
LOCAL_TELEMETRY_POLICY := packaging/local-telemetry-policy.json
LOCAL_TELEMETRY_SCHEMA := packaging/local-telemetry-schema.json
LOCAL_TELEMETRY_CHECKER := tools/check_local_telemetry_policy.py
CAMPAIGN_ROUTE_POLICY := packaging/campaign-route-policy.json
CAMPAIGN_ROUTE_CHECKER := tools/check_campaign_route_policy.py
CAMPAIGN_CADENCE_POLICY := packaging/campaign-cadence-policy.json
CAMPAIGN_CADENCE_CHECKER := tools/check_campaign_cadence_policy.py
COMBAT_CADENCE_POLICY := packaging/combat-cadence-policy.json
COMBAT_CADENCE_CHECKER := tools/check_combat_cadence_policy.py
ENCOUNTER_AWARENESS_POLICY := packaging/encounter-awareness-policy.json
ENCOUNTER_AWARENESS_CHECKER := tools/check_encounter_awareness_policy.py
PHYSICAL_MOVEMENT_POLICY := packaging/physical-movement-policy.json
PHYSICAL_MOVEMENT_CHECKER := tools/check_physical_movement_policy.py
PHYSICAL_ACTOR_POLICY := packaging/physical-actor-policy.json
PHYSICAL_ACTOR_CHECKER := tools/check_physical_actor_policy.py
DISTRICT_LANDMARK_POLICY := packaging/district-landmark-policy.json
DISTRICT_LANDMARK_CHECKER := tools/check_district_landmark_policy.py
MISSION_SITE_LANDMARK_POLICY := packaging/mission-site-landmark-policy.json
MISSION_SITE_LANDMARK_CHECKER := tools/check_mission_site_landmark_policy.py
SAME_WORLD_ENCOUNTER_POLICY := packaging/same-world-encounter-policy.json
SAME_WORLD_ENCOUNTER_CHECKER := tools/check_same_world_encounter_policy.py
RUN_RESOLUTION_POLICY := packaging/run-resolution-policy.json
RUN_RESOLUTION_CHECKER := tools/check_run_resolution_policy.py
RUNNER_AI_POLICY := packaging/runner-ai-policy.json
RUNNER_AI_CHECKER := tools/check_runner_ai_policy.py
CHARACTER_SHEET_POLICY := packaging/character-sheet-policy.json
CHARACTER_SHEET_CHECKER := tools/check_character_sheet_policy.py
SPECIAL_FEEDBACK_POLICY := packaging/special-feedback-policy.json
SPECIAL_FEEDBACK_CHECKER := tools/check_special_feedback_policy.py
FEEDBACK_LATENCY_POLICY := packaging/feedback-latency-policy.json
FEEDBACK_LATENCY_CHECKER := tools/check_feedback_latency_policy.py
CAPTURE_REPLAY_POLICY := packaging/capture-replay-policy.json
CAPTURE_REPLAY_CHECKER := tools/check_capture_replay_policy.py
EFFECT_INVENTORY_POLICY := packaging/effect-inventory-policy.json
EFFECT_INVENTORY_CHECKER := tools/check_effect_inventory_policy.py
STORE_CAPTURE_POLICY := packaging/store-capture-0.66.0.json
STORE_CAPTURE_CHECKER := tools/check_store_capture_policy.py
PRINCIPAL_CONTINUITY_POLICY := packaging/principal-continuity-policy.json
PRINCIPAL_CONTINUITY_CHECKER := tools/check_principal_continuity_policy.py
COLLISION_MATERIAL_POLICY := packaging/collision-material-policy.json
COLLISION_MATERIAL_CHECKER := tools/check_collision_material_policy.py
WORLD_SCROLL_POLICY := packaging/world-scroll-policy.json
WORLD_SCROLL_CHECKER := tools/check_world_scroll_policy.py
MATRIX_UI_POLICY := packaging/matrix-ui-policy.json
MATRIX_UI_CHECKER := tools/check_matrix_ui_policy.py
EQUIPMENT_PREVIEW_POLICY := packaging/equipment-preview-policy.json
EQUIPMENT_PREVIEW_CHECKER := tools/check_equipment_preview_policy.py
CONVERSATION_UI_POLICY := packaging/conversation-ui-policy.json
CONVERSATION_UI_CHECKER := tools/check_conversation_ui_policy.py
KNOWLEDGE_THREAD_POLICY := packaging/knowledge-thread-policy.json
KNOWLEDGE_THREAD_CHECKER := tools/check_knowledge_thread_policy.py
STORY_CONTEXT_POLICY := packaging/story-context-policy.json
STORY_CONTEXT_CHECKER := tools/check_story_context_policy.py
STORY_GOAL_POLICY := packaging/story-goal-policy.json
STORY_GOAL_CHECKER := tools/check_story_goal_policy.py
IDENTITY_OBJECT_ART_POLICY := packaging/identity-object-art-policy.json
IDENTITY_OBJECT_ART_CHECKER := tools/check_identity_object_art_policy.py
LOCALIZATION_POLICY := packaging/localization-policy.json
LOCALIZATION_CHECKER := tools/check_localization_policy.py
RELEASE_READINESS_POLICY := packaging/release-readiness-policy.json
RELEASE_READINESS_CHECKER := tools/check_release_readiness.py
MIXED_MODE_SOAK_POLICY := packaging/mixed-mode-soak-policy.json
MIXED_MODE_SOAK_CHECKER := tools/check_mixed_mode_soak_policy.py
CONTENT_BREADTH_POLICY := packaging/content-breadth-policy.json
CONTENT_BREADTH_CHECKER := tools/check_content_breadth_policy.py
PRESENTATION_PARITY_POLICY := packaging/presentation-parity-policy.json
PRESENTATION_PARITY_CHECKER := tools/check_presentation_parity_policy.py

AUDIO_PROVIDER := cyberpunk
AUDIO_GENERATOR_VERSION := 0.2.0
AUDIO_STYLE_FLAG := --style
AUDIO_STYLE := noir
AUDIO_CHECK_CUE := terminal_confirm
AUDIO_FOLEY_MIX ?= 0.92
AUDIO_OUTPUT_DIR := assets/audio/core/$(AUDIO_STYLE)
AUDIO_MANIFEST := $(AUDIO_OUTPUT_DIR)/manifest.json
AUDIO_LEDGER := assets/audio/source-provenance.json
GRAPHICS_MANIFEST := assets/graphics/manifest.json
NATIVE_ENVIRONMENT_GENERATOR := tools/generate_native_environment.py
NATIVE_MATRIX_GENERATOR := tools/generate_native_matrix.py
NATIVE_ACTOR_GENERATOR := tools/generate_native_actors.py
NATIVE_LANDMARK_GENERATOR := tools/generate_native_landmarks.py
NATIVE_MISSION_SITE_GENERATOR := tools/generate_native_mission_sites.py
NATIVE_IDENTITY_OBJECT_GENERATOR := tools/generate_native_identity_objects.py

all: $(BIN)

$(BIN): $(OBJ) $(KILIX_UI_LIB) $(KILIX_WORLD_LIBS) $(KILIX_TD_LIBS) \
	$(KILIX_ASSETS_LIB) $(KILIX_STORY_LIB) $(KILIX_GAME_KIT_LIB)
	$(CC) $(CFLAGS) $(HARDEN_LDFLAGS) $(GLIBC_BASELINE_LDFLAGS) \
		-o $@ $(OBJ) \
		$(KILIX_UI_LIB) $(KILIX_WORLD_LIBS) \
		$(KILIX_TD_LIBS) \
		$(KILIX_ASSETS_LIB) $(KILIX_STORY_LIB) $(KILIX_GAME_KIT_LIB) $(LDLIBS)

$(RELEASE_BIN): $(BIN) | build
	@set -eu; \
		if LC_ALL=C grep -qF "$(CURDIR)" "$<"; then \
			echo "FAIL release-build: $< records the checkout path;" \
				"rebuild its objects and the SDK libraries with" \
				"PATH_MAP_CFLAGS" >&2; \
			exit 1; \
		fi; \
		temporary="$@.tmp"; \
		cp "$<" "$$temporary"; \
		$(STRIP) --strip-all "$$temporary"; \
		chmod 0755 "$$temporary"; \
		mv -f "$$temporary" "$@"

build/%.o: src/%.c src/game.h src/game_internal.h src/main_internal.h \
	src/render_internal.h src/input.h src/accessibility.h src/audio.h \
	src/shell.h src/settings.h src/records.h \
	src/telemetry.h src/localization.h src/release.h src/save_corruption.h \
	$(KILIX_TD_PUBLIC_HEADERS) \
	$(KILIX_ASSETS_ROOT)/include/kilix_assets.h \
	$(KILIX_UI_ROOT)/include/kilix_ui.h \
	$(KILIX_STORY_ROOT)/include/kilix_story.h \
	$(KILIX_WORLD_ROOT)/include/kilix_world.h \
	$(KILIX_WORLD_ROOT)/include/kilix_world_top_down.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(PATH_MAP_CFLAGS) $(HARDEN_CFLAGS) -c -o $@ $<

build/content.o: $(CONTENT_GENERATED) $(CINEMATIC_GENERATED)
build/localization.o: $(LOCALE_GENERATED)

$(CONTENT_GENERATED): $(CONTENT_SOURCE) $(CONTENT_COMPILER) \
	$(CINEMATIC_SOURCE) $(CINEMATIC_COMPILER) $(CONTENT_SCHEMA_CHECKER) | build
	$(PYTHON) $(CONTENT_SCHEMA_CHECKER) $(CONTENT_SOURCE) \
		$(CINEMATIC_SOURCE) --project-root .
	$(PYTHON) $(CONTENT_COMPILER) $(CONTENT_SOURCE) $@

$(CINEMATIC_GENERATED): $(CINEMATIC_SOURCE) $(CINEMATIC_COMPILER) | build
	$(PYTHON) $(CINEMATIC_COMPILER) $(CINEMATIC_SOURCE) $@

$(LOCALE_GENERATED): $(LOCALE_SOURCE) $(LOCALE_COMPILER) \
	$(LOCALE_CATALOG_GENERATOR) $(LOCALE_INPUTS) | build
	$(PYTHON) $(LOCALE_CATALOG_GENERATOR) --project-root . --check
	$(PYTHON) $(LOCALE_COMPILER) $(LOCALE_SOURCE) $@

build:
	mkdir -p $@

test: $(BIN) test-shell test-headless test-campaign test-campaign-routes test-campaign-cadence test-combat-cadence test-encounter-awareness test-physical-movement test-physical-actors test-district-landmarks test-mission-sites test-same-world-encounters test-run-resolutions test-runner-ai test-character-sheet test-special-feedback test-feedback-latency test-capture-replay test-effect-inventory test-store-capture test-world-scroll test-economy test-store-availability test-acquisition-routes test-contracts test-infiltration test-content-breadth test-combat-choices test-recovery-economy test-special test-matrix test-matrix-ui test-equipment-preview test-conversation-ui test-knowledge-threads test-story-context test-story-goals test-identity-object-art test-principal-continuity test-collision-materials test-localization test-release-readiness test-mixed-mode-soak test-dialogue test-save-boundaries test-save-corruption test-failures test-archetype-routes test-advancement test-world-topology test-area-actions test-area-revisits test-loyalty test-roster-consequences test-runner-loadouts test-inventory-ownership test-stash-lifecycle test-inventory-verbs test-controller-input test-accessibility test-audio-state test-audio-provenance test-audio-review test-local-telemetry test-fixtures test-content test-audio \
	test-graphics test-provenance test-link

test-shell: $(BIN) | build
	./$(BIN) --shell-test
	mkdir -p build/shell-render
	./$(BIN) --shell-render-test build/shell-render

test-headless: $(BIN) | build
	./$(BIN) --selftest
	./$(BIN) --render-test build/skeleton.ppm
	./$(BIN) --cinematic-test build/cinematic
	mkdir -p build/state-test
	./$(BIN) --save-test "$(abspath build/state-test)"
	./$(BIN) --audio-test

test-campaign: $(BIN)
	./$(BIN) --campaign-test

test-campaign-routes: $(BIN)
	$(PYTHON) $(CAMPAIGN_ROUTE_CHECKER) \
		$(CAMPAIGN_ROUTE_POLICY) --project-root . --binary ./$(BIN)
	./$(BIN) --campaign-routes-test

test-campaign-cadence: $(BIN)
	$(PYTHON) $(CAMPAIGN_CADENCE_CHECKER) \
		$(CAMPAIGN_CADENCE_POLICY) --project-root . --binary ./$(BIN)
	./$(BIN) --campaign-cadence-test

test-combat-cadence: $(BIN)
	$(PYTHON) $(COMBAT_CADENCE_CHECKER) \
		$(COMBAT_CADENCE_POLICY) --project-root . --binary ./$(BIN)
	./$(BIN) --combat-cadence-test

test-encounter-awareness: $(BIN)
	./$(BIN) --encounter-awareness-test
	$(PYTHON) $(ENCOUNTER_AWARENESS_CHECKER) \
		$(ENCOUNTER_AWARENESS_POLICY) --project-root . --binary ./$(BIN)
	@if $(PYTHON) -c 'import pytest' >/dev/null 2>&1; then \
		$(PYTHON) -m pytest -q tests/test_encounter_awareness_policy.py; \
	else \
		$(PYTHON) -m unittest discover -s tests \
			-p 'test_encounter_awareness_policy.py' -v; \
	fi

test-physical-movement: $(BIN)
	$(PYTHON) $(PHYSICAL_MOVEMENT_CHECKER) \
		$(PHYSICAL_MOVEMENT_POLICY) --project-root . --binary ./$(BIN)
	./$(BIN) --physical-movement-test

test-physical-actors: $(BIN) | build
	$(PYTHON) $(PHYSICAL_ACTOR_CHECKER) \
		$(PHYSICAL_ACTOR_POLICY) --project-root . --binary ./$(BIN)
	./$(BIN) --physical-actors-test build/physical-actors

test-district-landmarks: $(BIN) | build
	$(PYTHON) $(DISTRICT_LANDMARK_CHECKER) \
		$(DISTRICT_LANDMARK_POLICY) --project-root . --binary ./$(BIN)
	./$(BIN) --district-landmarks-test build/district-landmarks

test-mission-sites: $(BIN) | build
	$(PYTHON) $(MISSION_SITE_LANDMARK_CHECKER) \
		$(MISSION_SITE_LANDMARK_POLICY) --project-root . --binary ./$(BIN)
	./$(BIN) --mission-sites-test build/mission-sites

test-same-world-encounters: $(BIN)
	$(PYTHON) $(SAME_WORLD_ENCOUNTER_CHECKER) \
		$(SAME_WORLD_ENCOUNTER_POLICY) --project-root . --binary ./$(BIN)
	./$(BIN) --same-world-encounter-test

test-run-resolutions: $(BIN)
	$(PYTHON) $(RUN_RESOLUTION_CHECKER) \
		$(RUN_RESOLUTION_POLICY) --project-root . --binary ./$(BIN)
	./$(BIN) --run-resolution-test

test-runner-ai: $(BIN)
	$(PYTHON) $(RUNNER_AI_CHECKER) \
		$(RUNNER_AI_POLICY) --project-root . --binary ./$(BIN)
	./$(BIN) --runner-ai-test

test-character-sheet: $(BIN)
	$(PYTHON) $(CHARACTER_SHEET_CHECKER) \
		$(CHARACTER_SHEET_POLICY) --project-root . --binary ./$(BIN)
	./$(BIN) --character-sheet-test

test-special-feedback: $(BIN)
	$(PYTHON) $(SPECIAL_FEEDBACK_CHECKER) \
		$(SPECIAL_FEEDBACK_POLICY) --project-root . --binary ./$(BIN)
	./$(BIN) --special-feedback-test

test-feedback-latency: $(BIN)
	$(PYTHON) $(FEEDBACK_LATENCY_CHECKER) \
		$(FEEDBACK_LATENCY_POLICY) --project-root . --binary ./$(BIN)
	./$(BIN) --feedback-latency-test

test-capture-replay: $(BIN)
	$(PYTHON) $(CAPTURE_REPLAY_CHECKER) \
		$(CAPTURE_REPLAY_POLICY) --project-root . --binary ./$(BIN)
	$(PYTHON) -m unittest discover -s tests \
		-p 'test_capture_replay_policy.py' -v

test-effect-inventory: $(BIN)
	$(PYTHON) $(EFFECT_INVENTORY_CHECKER) \
		$(EFFECT_INVENTORY_POLICY) --project-root . --binary ./$(BIN)
	./$(BIN) --effect-inventory-test
	$(PYTHON) -m unittest discover -s tests \
		-p 'test_effect_inventory_policy.py' -v

test-store-capture: $(BIN)
	$(PYTHON) $(STORE_CAPTURE_CHECKER) \
		$(STORE_CAPTURE_POLICY) --project-root . --binary ./$(BIN)
	$(PYTHON) -m unittest discover -s tests \
		-p 'test_store_capture_policy.py' -v

test-principal-continuity:
	$(PYTHON) $(PRINCIPAL_CONTINUITY_CHECKER) \
		$(PRINCIPAL_CONTINUITY_POLICY) --project-root .
	$(PYTHON) -m unittest discover -s tests \
		-p 'test_principal_continuity_policy.py' -v

test-collision-materials:
	$(PYTHON) $(COLLISION_MATERIAL_CHECKER) \
		$(COLLISION_MATERIAL_POLICY) --project-root .
	$(PYTHON) -m unittest discover -s tests \
		-p 'test_collision_material_policy.py' -v

test-world-scroll: $(BIN)
	$(PYTHON) $(WORLD_SCROLL_CHECKER) \
		$(WORLD_SCROLL_POLICY) --project-root . --binary ./$(BIN)
	./$(BIN) --world-scroll-test

test-economy: $(BIN)
	$(PYTHON) $(CAMPAIGN_ECONOMY_CHECKER) \
		$(CAMPAIGN_ECONOMY_POLICY) --project-root .
	./$(BIN) --economy-test

test-store-availability: $(BIN)
	$(PYTHON) $(STORE_AVAILABILITY_CHECKER) \
		$(STORE_AVAILABILITY_POLICY) --project-root .
	./$(BIN) --store-availability-test

test-acquisition-routes: $(BIN)
	$(PYTHON) $(ACQUISITION_ROUTE_CHECKER) \
		$(ACQUISITION_ROUTE_POLICY) --project-root .
	./$(BIN) --acquisition-route-test

test-contracts: $(BIN)
	./$(BIN) --contract-test

test-infiltration: $(BIN)
	./$(BIN) --infiltration-test

test-content-breadth: $(BIN)
	$(PYTHON) $(CONTENT_BREADTH_CHECKER) \
		$(CONTENT_BREADTH_POLICY) --project-root . --binary ./$(BIN)
	./$(BIN) --content-breadth-test

test-combat-choices: $(BIN)
	$(PYTHON) $(COMBAT_CHOICE_CHECKER) \
		$(COMBAT_CHOICE_POLICY) --project-root .
	./$(BIN) --combat-choice-test

test-recovery-economy: $(BIN)
	$(PYTHON) $(RECOVERY_ECONOMY_CHECKER) \
		$(RECOVERY_ECONOMY_POLICY) --project-root .
	./$(BIN) --recovery-economy-test

test-special: $(BIN)
	./$(BIN) --special-test

test-matrix: $(BIN)
	./$(BIN) --matrix-test

test-matrix-ui: $(BIN) | build
	$(PYTHON) $(MATRIX_UI_CHECKER) \
		$(MATRIX_UI_POLICY) --project-root . --binary ./$(BIN)
	./$(BIN) --matrix-ui-test build/matrix-ui

test-equipment-preview: $(BIN) | build
	$(PYTHON) $(EQUIPMENT_PREVIEW_CHECKER) \
		$(EQUIPMENT_PREVIEW_POLICY) --project-root . --binary ./$(BIN)
	./$(BIN) --equipment-preview-test build/equipment-preview

test-conversation-ui: $(BIN) | build
	$(PYTHON) $(CONVERSATION_UI_CHECKER) \
		$(CONVERSATION_UI_POLICY) --project-root . --binary ./$(BIN)
	./$(BIN) --conversation-ui-test build/conversation-ui

test-knowledge-threads: $(BIN)
	$(PYTHON) $(KNOWLEDGE_THREAD_CHECKER) \
		$(KNOWLEDGE_THREAD_POLICY) --project-root . --binary ./$(BIN)
	@if $(PYTHON) -c 'import pytest' >/dev/null 2>&1; then \
		$(PYTHON) -m pytest -q tests/test_knowledge_thread_policy.py; \
	else \
		$(PYTHON) -m unittest discover -s tests \
			-p 'test_knowledge_thread_policy.py' -v; \
	fi

test-story-context: $(BIN)
	$(PYTHON) $(STORY_CONTEXT_CHECKER) \
		$(STORY_CONTEXT_POLICY) --project-root . --binary ./$(BIN)
	@if $(PYTHON) -c 'import pytest' >/dev/null 2>&1; then \
		$(PYTHON) -m pytest -q tests/test_story_context_policy.py; \
	else \
		$(PYTHON) -m unittest discover -s tests \
			-p 'test_story_context_policy.py' -v; \
	fi

test-story-goals: $(BIN)
	$(PYTHON) $(STORY_GOAL_CHECKER) \
		$(STORY_GOAL_POLICY) --project-root . --binary ./$(BIN)
	./$(BIN) --goal-lifecycle-test
	@if $(PYTHON) -c 'import pytest' >/dev/null 2>&1; then \
		$(PYTHON) -m pytest -q tests/test_story_goal_policy.py; \
	else \
		$(PYTHON) -m unittest discover -s tests \
			-p 'test_story_goal_policy.py' -v; \
	fi

test-identity-object-art: $(BIN) | build
	$(PYTHON) $(IDENTITY_OBJECT_ART_CHECKER) \
		$(IDENTITY_OBJECT_ART_POLICY) --project-root . --binary ./$(BIN)
	./$(BIN) --identity-object-art-test build/identity-object-art

test-localization: $(BIN) | build
	$(PYTHON) $(LOCALE_CATALOG_GENERATOR) --project-root . --check
	$(PYTHON) $(LOCALE_COMPILER) $(LOCALE_SOURCE) \
		$(LOCALE_GENERATED) --check
	$(PYTHON) $(LOCALIZATION_CHECKER) \
		$(LOCALIZATION_POLICY) --project-root . --binary ./$(BIN) \
		--capture-base build/localization

test-release-readiness: $(BIN) | build
	$(RM) -r build/release-readiness
	$(PYTHON) $(RELEASE_READINESS_CHECKER) \
		$(RELEASE_READINESS_POLICY) --project-root . \
		--binary ./$(BIN) --state-root build/release-readiness

test-mixed-mode-soak: $(BIN) | build
	$(RM) -r build/mixed-mode-soak
	$(PYTHON) $(MIXED_MODE_SOAK_CHECKER) \
		$(MIXED_MODE_SOAK_POLICY) --project-root . \
		--binary ./$(BIN) --state-root build/mixed-mode-soak

test-dialogue: $(BIN)
	./$(BIN) --dialogue-test

test-save-boundaries: $(BIN)
	$(PYTHON) $(SAVE_BOUNDARY_CHECKER) $(SAVE_BOUNDARY_POLICY) \
		--project-root .
	./$(BIN) --save-boundary-test

test-save-corruption: $(BIN) | build
	$(RM) -r build/save-corruption
	$(PYTHON) $(SAVE_CORRUPTION_CHECKER) \
		$(SAVE_CORRUPTION_POLICY) --project-root . \
		--binary ./$(BIN) --state-root build/save-corruption \
		--timeout $(SAVE_CORRUPTION_TIMEOUT)

test-failures: $(BIN)
	$(PYTHON) $(FAILURE_MATRIX_CHECKER) $(FAILURE_MATRIX) \
		--project-root .
	./$(BIN) --failure-test

test-archetype-routes: $(BIN)
	$(PYTHON) $(ARCHETYPE_ROUTE_MATRIX_CHECKER) \
		$(ARCHETYPE_ROUTE_MATRIX) --project-root .
	./$(BIN) --archetype-route-test

test-advancement: $(BIN)
	$(PYTHON) $(ADVANCEMENT_POLICY_CHECKER) \
		$(ADVANCEMENT_POLICY) --project-root .
	./$(BIN) --advancement-test

test-world-topology: $(BIN)
	$(PYTHON) $(WORLD_TOPOLOGY_CHECKER) \
		$(WORLD_TOPOLOGY_POLICY) --project-root .
	./$(BIN) --world-topology-test

test-area-actions: $(BIN)
	$(PYTHON) $(AREA_ACTION_CHECKER) \
		$(AREA_ACTION_POLICY) --project-root .
	./$(BIN) --area-action-test

test-area-revisits: $(BIN) | build
	$(PYTHON) $(AREA_REVISIT_CHECKER) \
		$(AREA_REVISIT_POLICY) --project-root . --binary ./$(BIN)
	@if $(PYTHON) -c 'import pytest' >/dev/null 2>&1; then \
		$(PYTHON) -m pytest -q tests/test_area_revisit_policy.py; \
	else \
		$(PYTHON) -m unittest discover -s tests \
			-p 'test_area_revisit_policy.py' -v; \
	fi
	./$(BIN) --area-revisit-test build/area-revisits

test-loyalty: $(BIN)
	$(PYTHON) $(LOYALTY_CHECKER) \
		$(LOYALTY_POLICY) --project-root .
	./$(BIN) --loyalty-test

test-roster-consequences: $(BIN)
	$(PYTHON) $(ROSTER_CONSEQUENCE_CHECKER) \
		$(ROSTER_CONSEQUENCE_POLICY) --project-root .
	./$(BIN) --roster-consequence-test

test-runner-loadouts: $(BIN)
	$(PYTHON) $(RUNNER_LOADOUT_CHECKER) \
		$(RUNNER_LOADOUT_POLICY) --project-root .
	./$(BIN) --runner-loadout-test

test-inventory-ownership: $(BIN)
	$(PYTHON) $(INVENTORY_OWNERSHIP_CHECKER) \
		$(INVENTORY_OWNERSHIP_POLICY) --project-root .
	./$(BIN) --inventory-ownership-test

test-stash-lifecycle: $(BIN)
	$(PYTHON) $(STASH_LIFECYCLE_CHECKER) \
		$(STASH_LIFECYCLE_POLICY) --project-root .
	./$(BIN) --stash-lifecycle-test

test-inventory-verbs: $(BIN)
	$(PYTHON) $(INVENTORY_VERBS_CHECKER) \
		$(INVENTORY_VERBS_POLICY) --project-root .
	./$(BIN) --inventory-verbs-test

test-controller-input: $(BIN)
	$(PYTHON) $(CONTROLLER_INPUT_CHECKER) \
		$(CONTROLLER_INPUT_POLICY) --project-root .
	./$(BIN) --controller-input-test
	./$(BIN) --controls-check controls.cfg

test-accessibility: $(BIN) | build
	$(PYTHON) $(ACCESSIBILITY_CHECKER) \
		$(ACCESSIBILITY_POLICY) --project-root .
	./$(BIN) --accessibility-check accessibility.cfg
	./$(BIN) --accessibility-test build/accessibility

test-audio-state: $(BIN)
	$(PYTHON) $(ADAPTIVE_AUDIO_GENERATOR) \
		--output $(ADAPTIVE_AUDIO_ROOT) --check
	$(PYTHON) $(AUDIO_STATE_CHECKER) \
		$(AUDIO_STATE_POLICY) --project-root .
	./$(BIN) --audio-check audio.cfg
	./$(BIN) --audio-state-test audio.cfg

test-audio-provenance:
	$(PYTHON) $(ADAPTIVE_AUDIO_GENERATOR) \
		--output $(ADAPTIVE_AUDIO_ROOT) --check
	$(PYTHON) $(AUDIO_PROVENANCE_CHECKER) \
		$(AUDIO_PROVENANCE_POLICY) --project-root .

test-audio-review:
	$(PYTHON) $(AUDIO_REVIEW_CHECKER) \
		$(AUDIO_REVIEW_POLICY) --project-root .

test-local-telemetry: $(BIN) | build
	./$(BIN) --telemetry-report build/local-telemetry.json
	$(PYTHON) $(LOCAL_TELEMETRY_CHECKER) \
		$(LOCAL_TELEMETRY_POLICY) --project-root . \
		--binary ./$(BIN) --report build/local-telemetry.json

test-fixtures: $(BIN)
	./$(BIN) --fixture-test tests/fixtures

test-content: $(BIN) $(CONTENT_GENERATED) $(CINEMATIC_GENERATED)
	$(PYTHON) $(CONTENT_SCHEMA_CHECKER) $(CONTENT_SOURCE) \
		$(CINEMATIC_SOURCE) --project-root .
	$(PYTHON) $(CONTENT_COMPILER) $(CONTENT_SOURCE) $(CONTENT_GENERATED) --check
	$(PYTHON) $(CINEMATIC_COMPILER) $(CINEMATIC_SOURCE) \
		$(CINEMATIC_GENERATED) --check
	$(PYTHON) $(PARITY_CHECKER) $(PARITY_PROFILE) --details
	$(PYTHON) $(COMPATIBILITY_CHECKER) $(COMPATIBILITY_POLICY)
	$(PYTHON) -m unittest discover -s tests -p 'test_*.py' -v
	PYTHONPATH="$(KILIX_GAME_TOOLS_PYTHONPATH)" $(PYTHON) \
		-m kilix_game_tools validate-catalog packaging/kilix-content.json $(BIN)

test-audio:
	PYTHONPATH="$(KILIX_GAME_TOOLS_PYTHONPATH)" $(PYTHON) \
		-m kilix_game_tools validate-audio $(AUDIO_MANIFEST) $(AUDIO_LEDGER)

test-graphics:
	$(PYTHON) $(NATIVE_ENVIRONMENT_GENERATOR) --check
	$(PYTHON) $(NATIVE_MATRIX_GENERATOR) --check
	$(PYTHON) $(NATIVE_ACTOR_GENERATOR) --check
	$(PYTHON) $(NATIVE_LANDMARK_GENERATOR) --check
	$(PYTHON) $(NATIVE_MISSION_SITE_GENERATOR) --check
	$(PYTHON) $(NATIVE_IDENTITY_OBJECT_GENERATOR) --check
	PYTHONPATH="$(KILIX_GAME_TOOLS_PYTHONPATH)" $(PYTHON) \
		-m kilix_game_tools validate-graphics $(GRAPHICS_MANIFEST)

native-environment:
	$(PYTHON) $(NATIVE_ENVIRONMENT_GENERATOR)

native-matrix:
	$(PYTHON) $(NATIVE_MATRIX_GENERATOR)

native-actors:
	$(PYTHON) $(NATIVE_ACTOR_GENERATOR)

native-landmarks:
	$(PYTHON) $(NATIVE_LANDMARK_GENERATOR)

native-mission-sites:
	$(PYTHON) $(NATIVE_MISSION_SITE_GENERATOR)

native-identity-objects:
	$(PYTHON) $(NATIVE_IDENTITY_OBJECT_GENERATOR)

test-provenance:
	$(PYTHON) $(PROVENANCE_CHECKER) $(PROVENANCE_POLICY) --source-root .

test-link: $(BIN)
	NM=$(NM) tools/verify_shared_link.sh ./$(BIN)

audio-check:
	test -d "$(SOUND_GENERATOR_DIR)/python_sound_generator"
	test "$$(PYTHONPATH="$(SOUND_GENERATOR_DIR)" $(PYTHON) \
		-m python_sound_generator --version)" = "$(AUDIO_GENERATOR_VERSION)"
	PYTHONPATH="$(SOUND_GENERATOR_DIR)" $(PYTHON) -m python_sound_generator \
		$(AUDIO_PROVIDER) info $(AUDIO_CHECK_CUE) \
		$(AUDIO_STYLE_FLAG) $(AUDIO_STYLE) >/dev/null
	PYTHONPATH="$(SOUND_GENERATOR_DIR)" $(PYTHON) -m python_sound_generator \
		$(AUDIO_PROVIDER) sources >/dev/null
	$(PYTHON) $(AUDIO_PROVENANCE_CHECKER) \
		$(AUDIO_PROVENANCE_POLICY) --project-root . \
		--generator-root "$(SOUND_GENERATOR_DIR)"
	@echo "PASS: $(AUDIO_PROVIDER) audio provider ($(AUDIO_STYLE))"

adaptive-audio:
	$(PYTHON) $(ADAPTIVE_AUDIO_GENERATOR) \
		--output $(ADAPTIVE_AUDIO_ROOT)

adaptive-audio-check:
	$(PYTHON) $(ADAPTIVE_AUDIO_GENERATOR) \
		--output $(ADAPTIVE_AUDIO_ROOT) --check

authoring-gate: audio-check audio-provenance-policy audio-review-policy \
	local-telemetry-policy \
	campaign-route-policy campaign-cadence-policy combat-cadence-policy \
	encounter-awareness-policy \
	physical-movement-policy physical-actor-policy district-landmark-policy \
	mission-site-landmark-policy \
	area-revisit-policy \
	same-world-encounter-policy \
	run-resolution-policy \
	runner-ai-policy character-sheet-policy special-feedback-policy \
	feedback-latency-policy capture-replay-policy effect-inventory-policy \
	store-capture-policy \
	world-scroll-policy \
	matrix-ui-policy equipment-preview-policy conversation-ui-policy \
	knowledge-thread-policy story-context-policy story-goal-policy \
	identity-object-art-policy principal-continuity-policy \
	collision-material-policy \
	localization-policy release-readiness-policy mixed-mode-soak-policy \
	save-corruption-policy content-breadth-policy \
	presentation-parity-policy

profile:
	$(PYTHON) $(PARITY_CHECKER) $(PARITY_PROFILE) --details

profile-complete:
	$(PYTHON) $(PARITY_CHECKER) $(PARITY_PROFILE) --require-complete

compatibility:
	$(PYTHON) $(COMPATIBILITY_CHECKER) $(COMPATIBILITY_POLICY)

content-schema:
	$(PYTHON) $(CONTENT_SCHEMA_CHECKER) $(CONTENT_SOURCE) \
		$(CINEMATIC_SOURCE) --project-root .

save-boundary-policy:
	$(PYTHON) $(SAVE_BOUNDARY_CHECKER) $(SAVE_BOUNDARY_POLICY) \
		--project-root .

save-corruption-policy:
	$(PYTHON) $(SAVE_CORRUPTION_CHECKER) \
		$(SAVE_CORRUPTION_POLICY) --project-root .

failure-recovery-matrix:
	$(PYTHON) $(FAILURE_MATRIX_CHECKER) $(FAILURE_MATRIX) \
		--project-root .

archetype-route-matrix:
	$(PYTHON) $(ARCHETYPE_ROUTE_MATRIX_CHECKER) \
		$(ARCHETYPE_ROUTE_MATRIX) --project-root .

advancement-policy:
	$(PYTHON) $(ADVANCEMENT_POLICY_CHECKER) \
		$(ADVANCEMENT_POLICY) --project-root .

world-topology-policy:
	$(PYTHON) $(WORLD_TOPOLOGY_CHECKER) \
		$(WORLD_TOPOLOGY_POLICY) --project-root .

area-action-policy:
	$(PYTHON) $(AREA_ACTION_CHECKER) \
		$(AREA_ACTION_POLICY) --project-root .

area-revisit-policy:
	$(PYTHON) $(AREA_REVISIT_CHECKER) \
		$(AREA_REVISIT_POLICY) --project-root .

loyalty-policy:
	$(PYTHON) $(LOYALTY_CHECKER) \
		$(LOYALTY_POLICY) --project-root .

roster-consequence-policy:
	$(PYTHON) $(ROSTER_CONSEQUENCE_CHECKER) \
		$(ROSTER_CONSEQUENCE_POLICY) --project-root .

runner-loadout-policy:
	$(PYTHON) $(RUNNER_LOADOUT_CHECKER) \
		$(RUNNER_LOADOUT_POLICY) --project-root .

combat-choice-policy:
	$(PYTHON) $(COMBAT_CHOICE_CHECKER) \
		$(COMBAT_CHOICE_POLICY) --project-root .

recovery-economy-policy:
	$(PYTHON) $(RECOVERY_ECONOMY_CHECKER) \
		$(RECOVERY_ECONOMY_POLICY) --project-root .

campaign-economy-policy:
	$(PYTHON) $(CAMPAIGN_ECONOMY_CHECKER) \
		$(CAMPAIGN_ECONOMY_POLICY) --project-root .

inventory-ownership-policy:
	$(PYTHON) $(INVENTORY_OWNERSHIP_CHECKER) \
		$(INVENTORY_OWNERSHIP_POLICY) --project-root .

inventory-verbs-policy:
	$(PYTHON) $(INVENTORY_VERBS_CHECKER) \
		$(INVENTORY_VERBS_POLICY) --project-root .

store-availability-policy:
	$(PYTHON) $(STORE_AVAILABILITY_CHECKER) \
		$(STORE_AVAILABILITY_POLICY) --project-root .

acquisition-route-policy:
	$(PYTHON) $(ACQUISITION_ROUTE_CHECKER) \
		$(ACQUISITION_ROUTE_POLICY) --project-root .

stash-lifecycle-policy:
	$(PYTHON) $(STASH_LIFECYCLE_CHECKER) \
		$(STASH_LIFECYCLE_POLICY) --project-root .

controller-input-policy:
	$(PYTHON) $(CONTROLLER_INPUT_CHECKER) \
		$(CONTROLLER_INPUT_POLICY) --project-root .

accessibility-policy:
	$(PYTHON) $(ACCESSIBILITY_CHECKER) \
		$(ACCESSIBILITY_POLICY) --project-root .

audio-state-policy:
	$(PYTHON) $(AUDIO_STATE_CHECKER) \
		$(AUDIO_STATE_POLICY) --project-root .

audio-provenance-policy:
	$(PYTHON) $(AUDIO_PROVENANCE_CHECKER) \
		$(AUDIO_PROVENANCE_POLICY) --project-root .

audio-review-policy:
	$(PYTHON) $(AUDIO_REVIEW_CHECKER) \
		$(AUDIO_REVIEW_POLICY) --project-root .

local-telemetry-policy:
	$(PYTHON) $(LOCAL_TELEMETRY_CHECKER) \
		$(LOCAL_TELEMETRY_POLICY) --project-root .

campaign-route-policy:
	$(PYTHON) $(CAMPAIGN_ROUTE_CHECKER) \
		$(CAMPAIGN_ROUTE_POLICY) --project-root .

campaign-cadence-policy:
	$(PYTHON) $(CAMPAIGN_CADENCE_CHECKER) \
		$(CAMPAIGN_CADENCE_POLICY) --project-root .

combat-cadence-policy:
	$(PYTHON) $(COMBAT_CADENCE_CHECKER) \
		$(COMBAT_CADENCE_POLICY) --project-root .

encounter-awareness-policy:
	$(PYTHON) $(ENCOUNTER_AWARENESS_CHECKER) \
		$(ENCOUNTER_AWARENESS_POLICY) --project-root .

physical-movement-policy:
	$(PYTHON) $(PHYSICAL_MOVEMENT_CHECKER) \
		$(PHYSICAL_MOVEMENT_POLICY) --project-root .

physical-actor-policy:
	$(PYTHON) $(PHYSICAL_ACTOR_CHECKER) \
		$(PHYSICAL_ACTOR_POLICY) --project-root .

district-landmark-policy:
	$(PYTHON) $(DISTRICT_LANDMARK_CHECKER) \
		$(DISTRICT_LANDMARK_POLICY) --project-root .

mission-site-landmark-policy:
	$(PYTHON) $(MISSION_SITE_LANDMARK_CHECKER) \
		$(MISSION_SITE_LANDMARK_POLICY) --project-root .

same-world-encounter-policy:
	$(PYTHON) $(SAME_WORLD_ENCOUNTER_CHECKER) \
		$(SAME_WORLD_ENCOUNTER_POLICY) --project-root .

run-resolution-policy:
	$(PYTHON) $(RUN_RESOLUTION_CHECKER) \
		$(RUN_RESOLUTION_POLICY) --project-root .

runner-ai-policy:
	$(PYTHON) $(RUNNER_AI_CHECKER) \
		$(RUNNER_AI_POLICY) --project-root .

character-sheet-policy:
	$(PYTHON) $(CHARACTER_SHEET_CHECKER) \
		$(CHARACTER_SHEET_POLICY) --project-root .

special-feedback-policy:
	$(PYTHON) $(SPECIAL_FEEDBACK_CHECKER) \
		$(SPECIAL_FEEDBACK_POLICY) --project-root .

feedback-latency-policy:
	$(PYTHON) $(FEEDBACK_LATENCY_CHECKER) \
		$(FEEDBACK_LATENCY_POLICY) --project-root .

capture-replay-policy:
	$(PYTHON) $(CAPTURE_REPLAY_CHECKER) \
		$(CAPTURE_REPLAY_POLICY) --project-root .

effect-inventory-policy:
	$(PYTHON) $(EFFECT_INVENTORY_CHECKER) \
		$(EFFECT_INVENTORY_POLICY) --project-root .

store-capture-policy:
	$(PYTHON) $(STORE_CAPTURE_CHECKER) \
		$(STORE_CAPTURE_POLICY) --project-root .

principal-continuity-policy:
	$(PYTHON) $(PRINCIPAL_CONTINUITY_CHECKER) \
		$(PRINCIPAL_CONTINUITY_POLICY) --project-root .

collision-material-policy:
	$(PYTHON) $(COLLISION_MATERIAL_CHECKER) \
		$(COLLISION_MATERIAL_POLICY) --project-root .

world-scroll-policy:
	$(PYTHON) $(WORLD_SCROLL_CHECKER) \
		$(WORLD_SCROLL_POLICY) --project-root .

matrix-ui-policy:
	$(PYTHON) $(MATRIX_UI_CHECKER) \
		$(MATRIX_UI_POLICY) --project-root .

equipment-preview-policy:
	$(PYTHON) $(EQUIPMENT_PREVIEW_CHECKER) \
		$(EQUIPMENT_PREVIEW_POLICY) --project-root .

conversation-ui-policy:
	$(PYTHON) $(CONVERSATION_UI_CHECKER) \
		$(CONVERSATION_UI_POLICY) --project-root .

knowledge-thread-policy:
	$(PYTHON) $(KNOWLEDGE_THREAD_CHECKER) \
		$(KNOWLEDGE_THREAD_POLICY) --project-root .

story-context-policy:
	$(PYTHON) $(STORY_CONTEXT_CHECKER) \
		$(STORY_CONTEXT_POLICY) --project-root .

story-goal-policy:
	$(PYTHON) $(STORY_GOAL_CHECKER) \
		$(STORY_GOAL_POLICY) --project-root .

identity-object-art-policy:
	$(PYTHON) $(IDENTITY_OBJECT_ART_CHECKER) \
		$(IDENTITY_OBJECT_ART_POLICY) --project-root .

localization-policy:
	$(PYTHON) $(LOCALE_CATALOG_GENERATOR) --project-root . --check
	$(PYTHON) $(LOCALIZATION_CHECKER) \
		$(LOCALIZATION_POLICY) --project-root .

release-readiness-policy:
	$(PYTHON) $(RELEASE_READINESS_CHECKER) \
		$(RELEASE_READINESS_POLICY) --project-root .

mixed-mode-soak-policy:
	$(PYTHON) $(MIXED_MODE_SOAK_CHECKER) \
		$(MIXED_MODE_SOAK_POLICY) --project-root .

content-breadth-policy:
	$(PYTHON) $(CONTENT_BREADTH_CHECKER) \
		$(CONTENT_BREADTH_POLICY) --project-root .

presentation-parity-policy:
	$(PYTHON) $(PRESENTATION_PARITY_CHECKER) \
		$(PRESENTATION_PARITY_POLICY) --project-root . --details

presentation-parity-complete:
	$(PYTHON) $(PRESENTATION_PARITY_CHECKER) \
		$(PRESENTATION_PARITY_POLICY) --project-root . \
		--require-complete

provenance: test-provenance

audio:
	test -d "$(SOUND_GENERATOR_DIR)/python_sound_generator"
	PYTHONPATH="$(SOUND_GENERATOR_DIR)" $(PYTHON) -m python_sound_generator \
		$(AUDIO_PROVIDER) pack core $(AUDIO_STYLE_FLAG) $(AUDIO_STYLE) \
		--foley-mix $(AUDIO_FOLEY_MIX) --out assets/audio
	PYTHONPATH="$(SOUND_GENERATOR_DIR)" $(PYTHON) -m python_sound_generator \
		$(AUDIO_PROVIDER) sources --json > $(AUDIO_LEDGER)

test-shared:
	$(MAKE) -C $(KILIX_GAME_KIT_ROOT) test
	$(MAKE) -C $(KILIX_TOP_DOWN_ROOT) \
		SOFT_RASTER_DIR="$(SOFT_RASTER_DIR)" test
	$(MAKE) -C $(KILIX_WORLD_ROOT) test
	$(MAKE) -C $(KILIX_ASSETS_ROOT) test
	$(MAKE) -C $(KILIX_UI_ROOT) \
		KILIX_TOP_DOWN_DIR="$(KILIX_TOP_DOWN_ROOT)" \
		SOFT_RASTER_DIR="$(SOFT_RASTER_DIR)" test
	$(MAKE) -C $(KILIX_STORY_ROOT) test
	$(MAKE) -C $(KILIX_GAME_TOOLS_ROOT) test
	$(MAKE) -C $(KILIX_CONTENT_DIR) PYTHON=$(PYTHON) test

test-clang:
	$(MAKE) clean
	$(MAKE) test CC=clang CFLAGS="$(STRICT_CFLAGS)"

sanitize:
	$(MAKE) clean
	ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 \
	UBSAN_OPTIONS=halt_on_error=1 \
		$(MAKE) test CC=clang CFLAGS="$(SANITIZE_CFLAGS)" \
		SAVE_CORRUPTION_TIMEOUT=600

release-gate:
	$(MAKE) test
	$(MAKE) audio-check
	$(MAKE) test-shared
	$(MAKE) test-clang
	$(MAKE) sanitize
	$(MAKE) clean
	$(MAKE) all
	$(MAKE) dist

DIST_DIR := dist
DIST_ARCHIVE := $(DIST_DIR)/chumrunner-0.66.0.tar.gz

dist: $(RELEASE_BIN) test-package

test-package: $(RELEASE_BIN) test-graphics test-provenance
	$(PYTHON) tools/package_release.py --binary ./$(RELEASE_BIN) \
		--output $(DIST_ARCHIVE) --source-root .
	$(PYTHON) $(PROVENANCE_CHECKER) $(PROVENANCE_POLICY) --source-root . \
		--archive $(DIST_ARCHIVE)
	$(PYTHON) $(AUDIO_PROVENANCE_CHECKER) \
		$(AUDIO_PROVENANCE_POLICY) --project-root . \
		--archive $(DIST_ARCHIVE)
	$(PYTHON) $(AUDIO_REVIEW_CHECKER) \
		$(AUDIO_REVIEW_POLICY) --project-root . \
		--archive $(DIST_ARCHIVE)
	$(PYTHON) $(LOCAL_TELEMETRY_CHECKER) \
		$(LOCAL_TELEMETRY_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)
	$(PYTHON) $(CAMPAIGN_ROUTE_CHECKER) \
		$(CAMPAIGN_ROUTE_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)
	$(PYTHON) $(CAMPAIGN_CADENCE_CHECKER) \
		$(CAMPAIGN_CADENCE_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)
	$(PYTHON) $(COMBAT_CADENCE_CHECKER) \
		$(COMBAT_CADENCE_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)
	$(PYTHON) $(PHYSICAL_MOVEMENT_CHECKER) \
		$(PHYSICAL_MOVEMENT_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)
	$(PYTHON) $(PHYSICAL_ACTOR_CHECKER) \
		$(PHYSICAL_ACTOR_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)
	$(PYTHON) $(DISTRICT_LANDMARK_CHECKER) \
		$(DISTRICT_LANDMARK_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)
	$(PYTHON) $(MISSION_SITE_LANDMARK_CHECKER) \
		$(MISSION_SITE_LANDMARK_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)
	$(PYTHON) $(AREA_REVISIT_CHECKER) \
		$(AREA_REVISIT_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)
	$(PYTHON) $(SAME_WORLD_ENCOUNTER_CHECKER) \
		$(SAME_WORLD_ENCOUNTER_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)
	$(PYTHON) $(RUN_RESOLUTION_CHECKER) \
		$(RUN_RESOLUTION_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)
	$(PYTHON) $(RUNNER_AI_CHECKER) \
		$(RUNNER_AI_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)
	$(PYTHON) $(CHARACTER_SHEET_CHECKER) \
		$(CHARACTER_SHEET_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)
	$(PYTHON) $(SPECIAL_FEEDBACK_CHECKER) \
		$(SPECIAL_FEEDBACK_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)
	$(PYTHON) $(FEEDBACK_LATENCY_CHECKER) \
		$(FEEDBACK_LATENCY_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)
	$(PYTHON) $(CAPTURE_REPLAY_CHECKER) \
		$(CAPTURE_REPLAY_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)
	$(PYTHON) $(EFFECT_INVENTORY_CHECKER) \
		$(EFFECT_INVENTORY_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)
	$(PYTHON) $(STORE_CAPTURE_CHECKER) \
		$(STORE_CAPTURE_POLICY) --project-root . \
		--archive $(DIST_ARCHIVE)
	$(PYTHON) $(PRINCIPAL_CONTINUITY_CHECKER) \
		$(PRINCIPAL_CONTINUITY_POLICY) --project-root . \
		--archive $(DIST_ARCHIVE)
	$(PYTHON) $(COLLISION_MATERIAL_CHECKER) \
		$(COLLISION_MATERIAL_POLICY) --project-root . \
		--archive $(DIST_ARCHIVE)
	$(PYTHON) $(WORLD_SCROLL_CHECKER) \
		$(WORLD_SCROLL_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)
	$(PYTHON) $(MATRIX_UI_CHECKER) \
		$(MATRIX_UI_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)
	$(PYTHON) $(EQUIPMENT_PREVIEW_CHECKER) \
		$(EQUIPMENT_PREVIEW_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)
	$(PYTHON) $(CONVERSATION_UI_CHECKER) \
		$(CONVERSATION_UI_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)
	$(PYTHON) $(KNOWLEDGE_THREAD_CHECKER) \
		$(KNOWLEDGE_THREAD_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN)
	$(PYTHON) $(STORY_CONTEXT_CHECKER) \
		$(STORY_CONTEXT_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)
	$(PYTHON) $(STORY_GOAL_CHECKER) \
		$(STORY_GOAL_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN)
	$(PYTHON) $(IDENTITY_OBJECT_ART_CHECKER) \
		$(IDENTITY_OBJECT_ART_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)
	$(PYTHON) $(LOCALIZATION_CHECKER) \
		$(LOCALIZATION_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)
	$(PYTHON) $(RELEASE_READINESS_CHECKER) \
		$(RELEASE_READINESS_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)
	$(RM) -r build/mixed-mode-soak-package
	$(PYTHON) $(MIXED_MODE_SOAK_CHECKER) \
		$(MIXED_MODE_SOAK_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --state-root build/mixed-mode-soak-package \
		--archive $(DIST_ARCHIVE)
	$(RM) -r build/save-corruption-package
	$(PYTHON) $(SAVE_CORRUPTION_CHECKER) \
		$(SAVE_CORRUPTION_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --state-root build/save-corruption-package \
		--archive $(DIST_ARCHIVE)
	$(PYTHON) $(CONTENT_BREADTH_CHECKER) \
		$(CONTENT_BREADTH_POLICY) --project-root . \
		--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)

clean:
	$(RM) -r build $(BIN) $(DIST_DIR)


.PHONY: all test test-shell test-headless test-campaign test-campaign-routes test-campaign-cadence test-combat-cadence test-encounter-awareness test-physical-movement test-physical-actors test-district-landmarks test-mission-sites test-same-world-encounters test-run-resolutions test-runner-ai test-character-sheet test-special-feedback test-feedback-latency test-capture-replay test-effect-inventory test-store-capture test-world-scroll test-economy test-store-availability test-acquisition-routes test-contracts test-infiltration test-content-breadth test-combat-choices test-recovery-economy test-special test-matrix test-matrix-ui test-equipment-preview test-conversation-ui test-knowledge-threads test-story-context test-story-goals test-identity-object-art test-principal-continuity test-collision-materials test-localization test-release-readiness test-mixed-mode-soak test-dialogue test-save-boundaries test-save-corruption test-failures test-archetype-routes test-advancement test-world-topology test-area-actions test-area-revisits test-loyalty test-roster-consequences test-runner-loadouts test-inventory-ownership test-stash-lifecycle test-inventory-verbs test-controller-input test-accessibility test-audio-state test-audio-provenance test-audio-review test-local-telemetry test-fixtures test-content \
	test-audio test-graphics test-link audio audio-check adaptive-audio adaptive-audio-check native-environment native-matrix native-actors native-landmarks native-mission-sites native-identity-objects test-shared test-clang sanitize \
	test-provenance authoring-gate profile profile-complete compatibility \
	content-schema save-boundary-policy save-corruption-policy failure-recovery-matrix \
	archetype-route-matrix advancement-policy world-topology-policy area-action-policy area-revisit-policy loyalty-policy roster-consequence-policy runner-loadout-policy combat-choice-policy recovery-economy-policy campaign-economy-policy inventory-ownership-policy inventory-verbs-policy store-availability-policy acquisition-route-policy stash-lifecycle-policy controller-input-policy accessibility-policy audio-state-policy audio-provenance-policy audio-review-policy local-telemetry-policy campaign-route-policy campaign-cadence-policy combat-cadence-policy encounter-awareness-policy physical-movement-policy physical-actor-policy district-landmark-policy mission-site-landmark-policy same-world-encounter-policy run-resolution-policy runner-ai-policy character-sheet-policy special-feedback-policy feedback-latency-policy capture-replay-policy effect-inventory-policy store-capture-policy principal-continuity-policy collision-material-policy world-scroll-policy matrix-ui-policy equipment-preview-policy conversation-ui-policy knowledge-thread-policy story-context-policy story-goal-policy identity-object-art-policy localization-policy release-readiness-policy mixed-mode-soak-policy content-breadth-policy presentation-parity-policy presentation-parity-complete provenance release-gate dist test-package clean
