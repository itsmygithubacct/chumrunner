"""Contracts for optional objectives and alternate run extraction."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
POLICY_PATH = ROOT / "packaging/run-resolution-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_run_resolution_policy",
    ROOT / "tools/check_run_resolution_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
RUN_RESOLUTIONS = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(RUN_RESOLUTIONS)


class RunResolutionPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(
            POLICY_PATH.read_text(encoding="utf-8")
        )
        cls.campaign = json.loads(
            (ROOT / "content/campaign.json").read_text(encoding="utf-8")
        )
        cls.compiler_source = (
            ROOT / "tools/compile_game_content.py"
        ).read_text(encoding="utf-8")
        cls.header = (ROOT / "src/game.h").read_text(encoding="utf-8")
        cls.content_source = (
            ROOT / "src/content.c"
        ).read_text(encoding="utf-8")
        cls.contracts_source = (
            ROOT / "src/contracts.c"
        ).read_text(encoding="utf-8")
        cls.game_source = (
            ROOT / "src/game.c"
        ).read_text(encoding="utf-8")
        cls.render_source = (
            ROOT / "src/render.c"
        ).read_text(encoding="utf-8")
        cls.main_source = (
            ROOT / "src/main.c"
        ).read_text(encoding="utf-8")
        cls.makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
        cls.readme = (ROOT / "README.md").read_text(encoding="utf-8")
        cls.document = (
            ROOT / "docs/run-resolutions.md"
        ).read_text(encoding="utf-8")
        cls.package_source = (
            ROOT / "tools/package_release.py"
        ).read_text(encoding="utf-8")
        cls.provenance = json.loads(
            (ROOT / "packaging/release-provenance.json").read_text(
                encoding="utf-8"
            )
        )
        cls.ci_source = (
            ROOT / ".github/workflows/ci.yml"
        ).read_text(encoding="utf-8")

    def validate(
        self,
        policy: object | None = None,
        campaign: object | None = None,
        *,
        contracts_source: str | None = None,
        render_source: str | None = None,
        main_source: str | None = None,
        package_source: str | None = None,
        provenance: object | None = None,
    ) -> dict[str, int]:
        return RUN_RESOLUTIONS.validate(
            self.policy if policy is None else policy,
            self.campaign if campaign is None else campaign,
            compiler_source=self.compiler_source,
            header=self.header,
            content_source=self.content_source,
            contracts_source=(
                self.contracts_source
                if contracts_source is None
                else contracts_source
            ),
            game_source=self.game_source,
            render_source=(
                self.render_source
                if render_source is None
                else render_source
            ),
            main_source=(
                self.main_source
                if main_source is None
                else main_source
            ),
            makefile=self.makefile,
            readme=self.readme,
            document=self.document,
            package_source=(
                self.package_source
                if package_source is None
                else package_source
            ),
            provenance=(
                self.provenance
                if provenance is None
                else provenance
            ),
            ci_source=self.ci_source,
        )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "families": 7,
                "hotspots": 8,
                "eligible_alternate": 4,
                "routes": 4,
                "outcomes": 4,
                "records": 4,
                "rejections": 3,
                "roundtrips": 4,
                "archive_support": 2,
            },
        )

    def test_rejects_policy_count_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["replay"]["distinct_records"] = 3
        with self.assertRaisesRegex(
            ValueError, "replay contract differs"
        ):
            self.validate(policy=changed)

    def test_rejects_family_optional_objective_removal(self) -> None:
        changed = copy.deepcopy(self.campaign)
        changed["run_families"][0]["optional_objectives"] = []
        with self.assertRaisesRegex(
            ValueError, "run family 0 optional contract differs"
        ):
            self.validate(campaign=changed)

    def test_rejects_hotspot_removal(self) -> None:
        changed = copy.deepcopy(self.campaign)
        changed["areas"][0]["actions"][0][
            "contract_opportunity"
        ] = False
        with self.assertRaisesRegex(
            ValueError, "hotspot count differs"
        ):
            self.validate(campaign=changed)

    def test_rejects_settlement_bonus_removal(self) -> None:
        changed = self.contracts_source.replace(
            "CHUM_OPTIONAL_OBJECTIVE_BONUS_MINIMUM",
            "CHUM_MISSING_OPTIONAL_BONUS",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "settlement evidence is missing"
        ):
            self.validate(contracts_source=changed)

    def test_rejects_hex_mask_terminal_regression(self) -> None:
        changed = self.render_source.replace(
            '"%s %-7s"',
            '"REQ %02x/%02x // OPT %s"',
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "presentation evidence is missing"
        ):
            self.validate(render_source=changed)

    def test_rejects_replay_after_graphics_initialization(self) -> None:
        branch = (
            "    if (argc == 2 &&\n"
            '        strcmp(argv[1], "--run-resolution-test") == 0)\n'
            "        return run_resolution_test();\n"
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
            "docs/run-resolutions.md"
        )
        with self.assertRaisesRegex(
            ValueError, "omits run-resolution"
        ):
            self.validate(provenance=changed)

    def test_rejects_release_package_omission(self) -> None:
        changed = self.package_source.replace(
            '    "packaging/run-resolution-policy.json",\n',
            "",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "release package evidence is missing"
        ):
            self.validate(package_source=changed)

    def test_rejects_forged_binary_output(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / "fake-resolution"
            binary.write_text(
                "#!/bin/sh\n"
                "printf '%s\\n' 'PASS run-resolutions forged'\n",
                encoding="utf-8",
            )
            binary.chmod(0o755)
            with self.assertRaisesRegex(ValueError, "output differs"):
                RUN_RESOLUTIONS.run_replay(binary, "forged")


if __name__ == "__main__":
    unittest.main()
