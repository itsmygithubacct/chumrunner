"""Contracts for the measured world scroll extent and camera route."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import sys
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from source_units import unit_files  # noqa: E402
POLICY_PATH = ROOT / "packaging/world-scroll-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_world_scroll_policy",
    ROOT / "tools/check_world_scroll_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
SCROLL = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(SCROLL)

TREE_PATHS = (
    "src/game.h",
    "src/main.c",
    "src/render.c",
    "tools/compile_game_content.py",
    "Makefile",
    "docs/world-scroll.md",
    "tools/package_release.py",
    "packaging/release-provenance.json",
)


class WorldScrollPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.inputs = SCROLL.load_inputs(ROOT)

    def validate(
        self,
        policy: object | None = None,
        **changes: object,
    ) -> dict[str, int]:
        arguments = dict(self.inputs)
        arguments.update(changes)
        return SCROLL.validate(
            self.policy if policy is None else policy, **arguments
        )

    def copied_tree(
        self, directory: str, **edits: tuple[str, str]
    ) -> Path:
        root = Path(directory)
        for relative in TREE_PATHS:
            edit = edits.get(relative.replace("/", "_").replace(".", "_"))
            applied = edit is None
            for path in unit_files(relative):
                source = (ROOT / path).read_text(encoding="utf-8")
                if edit is not None and not applied and edit[0] in source:
                    source = source.replace(edit[0], edit[1], 1)
                    applied = True
                target = root / path
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_text(source, encoding="utf-8")
            self.assertTrue(applied, f"edit target is missing: {relative}")
        return root

    def test_current_policy_matches_the_measured_evidence(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "world": 640,
                "height": 512,
                "view": 258,
                "extent_x_centi": 248,
                "extent_y_centi": 228,
                "stops": 5,
                "travel_x": 382,
                "travel_y": 228,
                "subcell": 1,
                "support": 2,
            },
        )

    def test_copied_tree_validates_unmodified(self) -> None:
        with tempfile.TemporaryDirectory(
            prefix="chumrunner-world-scroll-tree-"
        ) as directory:
            root = self.copied_tree(directory)
            self.assertEqual(
                SCROLL.validate(
                    self.policy, **SCROLL.load_inputs(root)
                )["world"],
                640,
            )

    def test_native_process_replays_are_identical(self) -> None:
        SCROLL.verify_binary_replays(ROOT / "chumrunner")

    def test_rejects_extent_drift_in_the_policy(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["extent"]["world_rows"] = 12
        with self.assertRaisesRegex(ValueError, "extent contract differs"):
            self.validate(changed)

    def test_rejects_measured_travel_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["measured"]["travel_y"] = 240
        with self.assertRaisesRegex(
            ValueError, "measurement contract differs"
        ):
            self.validate(changed)

    def test_rejects_shrinking_the_world_in_a_copied_tree(self) -> None:
        with tempfile.TemporaryDirectory(
            prefix="chumrunner-world-scroll-rows-"
        ) as directory:
            root = self.copied_tree(
                directory,
                src_game_h=(
                    "#define GAME_WORLD_ROWS 16",
                    "#define GAME_WORLD_ROWS 12",
                ),
            )
            with self.assertRaisesRegex(
                ValueError, "GAME_WORLD_ROWS differs"
            ):
                SCROLL.validate(
                    self.policy, **SCROLL.load_inputs(root)
                )

    def test_rejects_a_viewport_that_swallows_the_extent(self) -> None:
        with tempfile.TemporaryDirectory(
            prefix="chumrunner-world-scroll-view-"
        ) as directory:
            root = self.copied_tree(
                directory,
                src_render_c=(
                    "#define WORLD_VIEW_HEIGHT 224",
                    "#define WORLD_VIEW_HEIGHT 256",
                ),
            )
            with self.assertRaisesRegex(
                ValueError, "WORLD_VIEW_HEIGHT differs"
            ):
                SCROLL.validate(
                    self.policy, **SCROLL.load_inputs(root)
                )

    def test_two_viewport_gate_rejects_an_exactly_double_world(
        self,
    ) -> None:
        expected = dict(SCROLL.EXPECTED_EXTENT)
        expected["world_rows"] = 14
        expected["world_height"] = 448
        expected["extent_y_centi"] = 200
        original = SCROLL.EXPECTED_EXTENT
        SCROLL.EXPECTED_EXTENT = expected
        try:
            with tempfile.TemporaryDirectory(
                prefix="chumrunner-world-scroll-double-"
            ) as directory:
                root = self.copied_tree(
                    directory,
                    src_game_h=(
                        "#define GAME_WORLD_ROWS 16",
                        "#define GAME_WORLD_ROWS 14",
                    ),
                )
                changed = copy.deepcopy(self.policy)
                changed["extent"] = expected
                with self.assertRaisesRegex(
                    ValueError, "does not exceed 2 viewports"
                ):
                    SCROLL.validate(
                        changed, **SCROLL.load_inputs(root)
                    )
        finally:
            SCROLL.EXPECTED_EXTENT = original

    def test_rejects_authored_areas_that_shrink(self) -> None:
        changed = self.inputs["authoring_source"].replace(
            "WORLD_H = 16\n", "WORLD_H = 12\n", 1
        )
        with self.assertRaisesRegex(
            ValueError, "authored area geometry"
        ):
            self.validate(authoring_source=changed)

    def test_rejects_dropping_the_whole_pixel_floor(self) -> None:
        changed = self.inputs["render_source"].replace(
            "    camera_x = floorf(camera_x);\n"
            "    camera_y = floorf(camera_y);\n",
            "",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "clamped integer camera"
        ):
            self.validate(render_source=changed)

    def test_rejects_dropping_the_far_clamp(self) -> None:
        changed = self.inputs["render_source"].replace(
            "    if (camera_x > max_x) camera_x = max_x;\n",
            "",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "clamped integer camera"
        ):
            self.validate(render_source=changed)

    def test_rejects_flooring_before_the_clamp(self) -> None:
        body = (
            "    if (camera_x < 0.0f) camera_x = 0.0f;\n"
            "    if (camera_y < 0.0f) camera_y = 0.0f;\n"
            "    if (camera_x > max_x) camera_x = max_x;\n"
            "    if (camera_y > max_y) camera_y = max_y;\n"
            "    /* CR-PRESENT-002 requires clamped integer camera "
            "tracking. Subcell\n"
        )
        self.assertIn(body, self.inputs["render_source"])
        moved = (
            "    camera_x = floorf(camera_x);\n"
            "    camera_y = floorf(camera_y);\n"
            + body
        )
        changed = self.inputs["render_source"].replace(body, moved, 1)
        with self.assertRaisesRegex(
            ValueError, "clamp must run before the floor"
        ):
            self.validate(render_source=changed)

    def test_rejects_a_camera_helper_nobody_calls(self) -> None:
        changed = self.inputs["render_source"].replace(
            "    scrolling_world_camera(game, &camera);",
            "    memset(&camera, 0, sizeof camera);",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "scrolling world view"
        ):
            self.validate(render_source=changed)

    def test_rejects_a_frame_that_stops_configuring_the_camera(
        self,
    ) -> None:
        marker = "bool game_render("
        offset = self.inputs["render_source"].index(marker)
        changed = (
            self.inputs["render_source"][:offset]
            + self.inputs["render_source"][offset:].replace(
                "configure_scrolling_world_view(\n"
                "            &world_view, game, shake_x, shake_y);",
                "(void)world_view;",
            )
        )
        with self.assertRaisesRegex(ValueError, "never configure"):
            self.validate(render_source=changed)

    def test_rejects_a_route_that_teleports_the_player(self) -> None:
        changed = self.inputs["main_source"].replace(
            "    if (!world_scroll_walk(&game, -1, 0, -1) ||",
            "    game.player_x = 1;\n"
            "    if (!world_scroll_walk(&game, -1, 0, -1) ||",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "walk the player, not teleport it"
        ):
            self.validate(main_source=changed)

    def test_rejects_a_walk_that_accepts_an_early_collision(self) -> None:
        marker = "(dx != 0 ? game->player_x : game->player_y) != target_cell)"
        self.assertIn(marker, self.inputs["main_source"])
        changed = self.inputs["main_source"].replace(marker, "false)", 1)
        with self.assertRaisesRegex(ValueError, "world scroll walk"):
            self.validate(main_source=changed)

    def test_requires_both_coordinates_at_the_centre_stop(self) -> None:
        for axis, target in (("x", "COLUMN"), ("y", "ROW")):
            with self.subTest(axis=axis):
                marker = f"game.player_{axis} != WORLD_SCROLL_CENTRE_{target} ||"
                self.assertIn(marker, self.inputs["main_source"])
                changed = self.inputs["main_source"].replace(marker, "", 1)
                with self.assertRaisesRegex(ValueError, "world scroll route"):
                    self.validate(main_source=changed)

    def test_rejects_dropping_the_diagonal_leg(self) -> None:
        changed = self.inputs["main_source"].replace(
            "        !world_scroll_walk_diagonal(\n"
            "            &game, 1, 1, WORLD_SCROLL_DIAGONAL_UPDATES) ||\n",
            "",
            1,
        )
        with self.assertRaisesRegex(ValueError, "world scroll route"):
            self.validate(main_source=changed)

    def test_rejects_dropping_the_subcell_requirement(self) -> None:
        changed = self.inputs["main_source"].replace(
            "    if (report->subcell_samples < 1)", "    if (false)", 1
        )
        with self.assertRaisesRegex(ValueError, "world scroll route"):
            self.validate(main_source=changed)

    def test_rejects_a_replay_after_graphics_init(self) -> None:
        branch = (
            '    if (argc == 2 && '
            'strcmp(argv[1], "--world-scroll-test") == 0)\n'
            "        return world_scroll_test();\n"
        )
        source = self.inputs["main_source"]
        self.assertIn(branch, source)
        moved = source.replace(branch, "", 1).replace(
            "    if (argc == 2 && strcmp(argv[1], \"--selftest\") == 0)",
            branch + "    if (argc == 2 && "
            "strcmp(argv[1], \"--selftest\") == 0)",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "before graphics init"
        ):
            self.validate(main_source=moved)

    def test_rejects_expected_output_drift(self) -> None:
        original = SCROLL.EXPECTED_OUTPUT
        SCROLL.EXPECTED_OUTPUT = original.replace(
            "subcell=1", "subcell=0"
        )
        try:
            with self.assertRaisesRegex(
                ValueError, "replay output differs"
            ):
                SCROLL.run_replay(ROOT / "chumrunner", "drift")
        finally:
            SCROLL.EXPECTED_OUTPUT = original

    def test_rejects_forged_binary_output(self) -> None:
        with tempfile.TemporaryDirectory(
            prefix=".world-scroll-fake-", dir=ROOT
        ) as directory:
            binary = Path(directory) / "fake-world-scroll"
            binary.write_text(
                "#!/bin/sh\n"
                "printf '%s\\n' 'PASS world-scroll forged'\n",
                encoding="utf-8",
            )
            binary.chmod(0o755)
            with self.assertRaisesRegex(
                ValueError, "replay output differs"
            ):
                SCROLL.run_replay(binary, "forged")

    def test_rejects_release_package_omission(self) -> None:
        changed = self.inputs["package_source"].replace(
            '    "packaging/world-scroll-policy.json",\n', "", 1
        )
        with self.assertRaisesRegex(ValueError, "release package omits"):
            self.validate(package_source=changed)

    def test_rejects_release_provenance_omission(self) -> None:
        changed = copy.deepcopy(self.inputs["provenance"])
        changed["required_archive_paths"].remove("docs/world-scroll.md")
        with self.assertRaisesRegex(ValueError, "release provenance omits"):
            self.validate(provenance=changed)

    def test_rejects_makefile_gate_omission(self) -> None:
        changed = self.inputs["makefile"].replace(
            "\t$(PYTHON) $(WORLD_SCROLL_CHECKER) \\\n"
            "\t\t$(WORLD_SCROLL_POLICY) --project-root . \\\n"
            "\t\t--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)\n",
            "",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "source and archive gates"
        ):
            self.validate(makefile=changed)

    def test_rejects_an_archive_gate_anchored_on_a_sibling(self) -> None:
        changed = self.inputs["makefile"].replace(
            "\t$(PYTHON) $(WORLD_SCROLL_CHECKER) \\\n"
            "\t\t$(WORLD_SCROLL_POLICY) --project-root . \\\n"
            "\t\t--binary ./$(RELEASE_BIN) --archive $(DIST_ARCHIVE)\n",
            "\t$(PYTHON) $(WORLD_SCROLL_CHECKER) \\\n"
            "\t\t$(WORLD_SCROLL_POLICY) --project-root .\n",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "does not pass --binary and --archive"
        ):
            self.validate(makefile=changed)

    def test_rejects_documentation_omission(self) -> None:
        changed = self.inputs["document"].replace(
            "clamped integer camera tracking", "camera tracking"
        )
        with self.assertRaisesRegex(
            ValueError, "world scroll documentation"
        ):
            self.validate(document=changed)

    def test_rejects_hiding_the_unreached_south_clamp(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["measured"]["south_clamp_reached"] = True
        with self.assertRaisesRegex(
            ValueError, "measurement contract differs"
        ):
            self.validate(changed)


if __name__ == "__main__":
    unittest.main()
