"""Contracts for deterministic low-, median-, and high-content replays."""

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
POLICY_PATH = ROOT / "packaging/campaign-route-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_campaign_route_policy",
    ROOT / "tools/check_campaign_route_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
ROUTES = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(ROUTES)


class CampaignRoutePolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(POLICY_PATH.read_text(encoding="utf-8"))
        cls.header = (ROOT / "src/game.h").read_text(encoding="utf-8")
        cls.game_source = read_source(ROOT, "src/game.c")
        cls.main_source = read_source(ROOT, "src/main.c")
        cls.makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
        cls.ci_source = (ROOT / ".github/workflows/ci.yml").read_text(
            encoding="utf-8"
        )
        cls.readme = (ROOT / "README.md").read_text(encoding="utf-8")
        cls.document = (ROOT / "docs/campaign-route-replays.md").read_text(
            encoding="utf-8"
        )
        cls.profile = json.loads(
            (ROOT / "packaging/full-parity-profile.json").read_text(
                encoding="utf-8"
            )
        )
        cls.provenance = json.loads(
            (ROOT / "packaging/release-provenance.json").read_text(
                encoding="utf-8"
            )
        )
        cls.package_source = (ROOT / "tools/package_release.py").read_text(
            encoding="utf-8"
        )

    def validate(
        self,
        policy: object | None = None,
        *,
        header: str | None = None,
        game_source: str | None = None,
        main_source: str | None = None,
        makefile: str | None = None,
        ci_source: str | None = None,
        readme: str | None = None,
        document: str | None = None,
        profile: object | None = None,
        provenance: object | None = None,
        package_source: str | None = None,
    ) -> dict[str, int]:
        return ROUTES.validate(
            self.policy if policy is None else policy,
            header=self.header if header is None else header,
            game_source=(
                self.game_source if game_source is None else game_source
            ),
            main_source=(
                self.main_source if main_source is None else main_source
            ),
            makefile=self.makefile if makefile is None else makefile,
            ci_source=self.ci_source if ci_source is None else ci_source,
            readme=self.readme if readme is None else readme,
            document=self.document if document is None else document,
            profile=self.profile if profile is None else profile,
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
                "routes": 3,
                "story_missions": 36,
                "optional_contracts": 28,
                "family_profiles": 2,
                "ending_variants": 3,
                "deterministic_pairs": 3,
                "roundtrips": 6,
                "soak_ticks": 12288,
                "archive_support": 2,
            },
        )

    def test_native_process_replays_are_identical(self) -> None:
        ROUTES.verify_binary_replays(ROOT / "chumrunner")

    def test_rejects_profile_count_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["profiles"].pop()
        with self.assertRaisesRegex(ValueError, "exactly three profiles"):
            self.validate(changed)

    def test_rejects_optional_route_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["profiles"][1]["optional_contracts"] = 6
        with self.assertRaisesRegex(ValueError, "campaign profile differs"):
            self.validate(changed)

    def test_rejects_family_coverage_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["profiles"][2]["family_mask"] = "3f"
        with self.assertRaisesRegex(ValueError, "campaign profile differs"):
            self.validate(changed)

    def test_rejects_seed_search_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["optional_work"]["seed_attempts"] = 63
        with self.assertRaisesRegex(ValueError, "optional-work contract differs"):
            self.validate(changed)

    def test_rejects_replay_hash_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["replay"]["high_hash"] = "00000000"
        with self.assertRaisesRegex(ValueError, "replay contract differs"):
            self.validate(changed)

    def test_rejects_missing_contract_lifecycle_call(self) -> None:
        marker = "static bool run_campaign_optional_contract("
        prefix, route = self.game_source.split(marker, 1)
        changed_route = route.replace(
            "game_contract_accept(game)",
            "game_contract_accept_removed(game)",
            1,
        )
        changed = prefix + marker + changed_route
        self.assertNotEqual(changed, self.game_source)
        with self.assertRaisesRegex(ValueError, "lifecycle evidence is missing"):
            self.validate(game_source=changed)

    def test_rejects_missing_byte_comparison(self) -> None:
        marker = "bool game_campaign_route_selftest("
        prefix, replay = self.game_source.split(marker, 1)
        changed_replay = replay.replace(
            "first_payload, second_payload,",
            "first_payload, first_payload,",
            1,
        )
        changed = prefix + marker + changed_replay
        self.assertNotEqual(changed, self.game_source)
        with self.assertRaisesRegex(
            ValueError, "deterministic comparison evidence is missing"
        ):
            self.validate(game_source=changed)

    def test_rejects_route_after_graphics_initialization(self) -> None:
        branch = (
            "    if (argc == 2 &&\n"
            '        strcmp(argv[1], "--campaign-routes-test") == 0)\n'
            "        return campaign_routes_test();\n"
        )
        changed = self.main_source.replace(branch, "", 1)
        graphics = (
            "    graphics_ready = game_graphics_init();\n"
            "    if (graphics_ready) (void)atexit(game_graphics_shutdown);\n"
        )
        changed = changed.replace(graphics, graphics + branch, 1)
        with self.assertRaisesRegex(ValueError, "before graphics"):
            self.validate(main_source=changed)

    def test_rejects_unsealed_parity_status(self) -> None:
        changed = copy.deepcopy(self.profile)
        requirement = next(
            item
            for item in changed["requirements"]
            if item["id"] == "CR-PROD-009"
        )
        requirement["status"] = "MISSING"
        requirement["evidence"] = []
        with self.assertRaisesRegex(ValueError, "not sealed DONE"):
            self.validate(profile=changed)

    def test_rejects_stale_ci_archive_version(self) -> None:
        changed = self.ci_source.replace(
            "dist/chumrunner-0.66.0.tar.gz",
            "dist/chumrunner-0.11.0.tar.gz",
        )
        self.assertNotEqual(changed, self.ci_source)
        with self.assertRaisesRegex(ValueError, "CI wiring evidence is missing"):
            self.validate(ci_source=changed)

    def test_rejects_release_provenance_omission(self) -> None:
        changed = copy.deepcopy(self.provenance)
        changed["required_archive_paths"].remove(
            "docs/campaign-route-replays.md"
        )
        with self.assertRaisesRegex(ValueError, "omits campaign route"):
            self.validate(provenance=changed)

    def test_rejects_release_package_omission(self) -> None:
        changed = self.package_source.replace(
            '    "packaging/campaign-route-policy.json",\n', "", 1
        )
        with self.assertRaisesRegex(ValueError, "package evidence is missing"):
            self.validate(package_source=changed)

    def test_rejects_public_documentation_omission(self) -> None:
        changed = self.readme.replace(
            "`./chumrunner --campaign-routes-test`",
            "`./chumrunner --route-test`",
            1,
        )
        with self.assertRaisesRegex(
            ValueError, "public documentation evidence is missing"
        ):
            self.validate(readme=changed)

    def test_rejects_forged_binary_output(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / "fake-route"
            binary.write_text(
                "#!/bin/sh\nprintf '%s\\n' 'PASS campaign-routes forged'\n",
                encoding="utf-8",
            )
            binary.chmod(0o755)
            with self.assertRaisesRegex(ValueError, "output differs"):
                ROUTES.run_replay(binary, "forged")


if __name__ == "__main__":
    unittest.main()
