"""Contracts for persistent campaign cadence and its replay."""

from __future__ import annotations

import copy
import importlib.util
import json
import sys
from pathlib import Path
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from source_units import read_source  # noqa: E402
POLICY_PATH = ROOT / "packaging/campaign-cadence-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_campaign_cadence_policy",
    ROOT / "tools/check_campaign_cadence_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
CADENCE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CADENCE)


class CampaignCadencePolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.campaign = json.loads(
            (ROOT / "content/campaign.json").read_text(encoding="utf-8")
        )
        cls.compiler_source = (
            ROOT / "tools/compile_game_content.py"
        ).read_text(encoding="utf-8")
        cls.header = (ROOT / "src/game.h").read_text(encoding="utf-8")
        cls.game_source = read_source(ROOT, "src/game.c")
        cls.main_source = read_source(ROOT, "src/main.c")
        cls.render_source = read_source(ROOT, "src/render.c")
        cls.makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
        cls.ci_source = (ROOT / ".github/workflows/ci.yml").read_text(
            encoding="utf-8"
        )
        cls.readme = (ROOT / "README.md").read_text(encoding="utf-8")
        cls.document = (ROOT / "docs/campaign-cadence.md").read_text(
            encoding="utf-8"
        )
        cls.provenance = json.loads(
            (ROOT / "packaging/release-provenance.json").read_text(
                encoding="utf-8"
            )
        )
        cls.package_source = (
            ROOT / "tools/package_release.py"
        ).read_text(encoding="utf-8")

    def validate(
        self,
        policy: object | None = None,
        *,
        campaign: object | None = None,
        compiler_source: str | None = None,
        header: str | None = None,
        game_source: str | None = None,
        main_source: str | None = None,
        render_source: str | None = None,
        makefile: str | None = None,
        ci_source: str | None = None,
        readme: str | None = None,
        document: str | None = None,
        provenance: object | None = None,
        package_source: str | None = None,
    ) -> dict[str, int]:
        return CADENCE.validate(
            self.policy if policy is None else policy,
            campaign=self.campaign if campaign is None else campaign,
            compiler_source=(
                self.compiler_source
                if compiler_source is None
                else compiler_source
            ),
            header=self.header if header is None else header,
            game_source=(
                self.game_source if game_source is None else game_source
            ),
            main_source=(
                self.main_source if main_source is None else main_source
            ),
            render_source=(
                self.render_source if render_source is None else render_source
            ),
            makefile=self.makefile if makefile is None else makefile,
            ci_source=self.ci_source if ci_source is None else ci_source,
            readme=self.readme if readme is None else readme,
            document=self.document if document is None else document,
            provenance=(
                self.provenance if provenance is None else provenance
            ),
            package_source=(
                self.package_source
                if package_source is None
                else package_source
            ),
        )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "phases": 4,
                "suppliers": 5,
                "bounded_suppliers": 3,
                "boundary_checks": 8,
                "fare_checks": 8,
                "transactions": 2,
                "roundtrips": 4,
                "archive_support": 2,
            },
        )

    def test_native_process_replays_are_identical(self) -> None:
        CADENCE.verify_binary_replays(ROOT / "chumrunner")

    def test_rejects_phase_boundary_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["clock"]["phases"][2]["start_hour"] = 19
        with self.assertRaisesRegex(ValueError, "clock contract differs"):
            self.validate(changed)

    def test_rejects_supplier_window_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["suppliers"][4]["close_hour"] = 5
        with self.assertRaisesRegex(
            ValueError, "supplier cadence contract differs"
        ):
            self.validate(changed)

    def test_rejects_authored_supplier_window_drift(self) -> None:
        changed = copy.deepcopy(self.campaign)
        changed["vendors"][3]["open_hour"] = 17
        with self.assertRaisesRegex(
            ValueError, "authored campaign supplier cadence differs"
        ):
            self.validate(campaign=changed)

    def test_rejects_removed_ambient_scope(self) -> None:
        changed = self.game_source.replace(
            "game->encounter_origin == CHUM_ENCOUNTER_WORLD",
            "game->encounter_origin == CHUM_ENCOUNTER_SOCIAL",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "night encounter pressure evidence is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_removed_fare_presentation(self) -> None:
        changed = self.render_source.replace(
            "game_transit_fare(game, 1)",
            "12",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "presentation evidence is missing"
        ):
            self.validate(render_source=changed)

    def test_rejects_replay_after_graphics_initialization(self) -> None:
        branch = (
            "    if (argc == 2 &&\n"
            '        strcmp(argv[1], "--campaign-cadence-test") == 0)\n'
            "        return campaign_cadence_test();\n"
        )
        changed = self.main_source.replace(branch, "", 1)
        graphics = (
            "    graphics_ready = game_graphics_init();\n"
            "    if (graphics_ready) (void)atexit(game_graphics_shutdown);\n"
        )
        changed = changed.replace(graphics, graphics + branch, 1)
        with self.assertRaisesRegex(ValueError, "before graphics"):
            self.validate(main_source=changed)

    def test_rejects_release_provenance_omission(self) -> None:
        changed = copy.deepcopy(self.provenance)
        changed["required_archive_paths"].remove(
            "docs/campaign-cadence.md"
        )
        with self.assertRaisesRegex(ValueError, "omits campaign cadence"):
            self.validate(provenance=changed)

    def test_rejects_release_package_omission(self) -> None:
        changed = self.package_source.replace(
            '    "packaging/campaign-cadence-policy.json",\n', "", 1
        )
        with self.assertRaisesRegex(
            ValueError, "release package evidence is missing"
        ):
            self.validate(package_source=changed)

    def test_rejects_public_documentation_omission(self) -> None:
        changed = self.readme.replace(
            "`./chumrunner --campaign-cadence-test`",
            "`./chumrunner --cadence-test`",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "public documentation evidence is missing"
        ):
            self.validate(readme=changed)

    def test_rejects_forged_binary_output(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / "fake-cadence"
            binary.write_text(
                "#!/bin/sh\nprintf '%s\\n' 'PASS campaign-cadence forged'\n",
                encoding="utf-8",
            )
            binary.chmod(0o755)
            with self.assertRaisesRegex(ValueError, "output differs"):
                CADENCE.run_replay(binary, "forged")


if __name__ == "__main__":
    unittest.main()
