"""Contracts for data-driven authored and generated runner AI."""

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
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_runner_ai_policy",
    ROOT / "tools/check_runner_ai_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
RUNNER_AI = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(RUNNER_AI)


class RunnerAiPolicyTests(unittest.TestCase):
    def setUp(self) -> None:
        self.policy = json.loads(
            (ROOT / "packaging/runner-ai-policy.json").read_text(
                encoding="utf-8"
            )
        )
        self.campaign = json.loads(
            (ROOT / "content/campaign.json").read_text(encoding="utf-8")
        )
        self.sources = {
            "compiler_source": (
                ROOT / "tools/compile_game_content.py"
            ).read_text(encoding="utf-8"),
            "header": (ROOT / "src/game.h").read_text(encoding="utf-8"),
            "content_source": (
                ROOT / "src/content.c"
            ).read_text(encoding="utf-8"),
            "game_source": read_source(ROOT, "src/game.c"),
            "main_source": read_source(ROOT, "src/main.c"),
            "makefile": (ROOT / "Makefile").read_text(encoding="utf-8"),
            "readme": (ROOT / "README.md").read_text(encoding="utf-8"),
            "document": (
                ROOT / "docs/runner-ai.md"
            ).read_text(encoding="utf-8"),
            "package_source": (
                ROOT / "tools/package_release.py"
            ).read_text(encoding="utf-8"),
            "provenance": json.loads(
                (ROOT / "packaging/release-provenance.json").read_text(
                    encoding="utf-8"
                )
            ),
            "ci_source": (
                ROOT / ".github/workflows/ci.yml"
            ).read_text(encoding="utf-8"),
        }

    def validate(
        self,
        policy: object | None = None,
        campaign: object | None = None,
        **changes: object,
    ) -> dict[str, int]:
        sources = dict(self.sources)
        sources.update(changes)
        return RUNNER_AI.validate(
            self.policy if policy is None else policy,
            self.campaign if campaign is None else campaign,
            **sources,
        )

    def test_current_policy_covers_three_distinct_specialties(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "profiles": 3,
                "fields": 5,
                "authored": 10,
                "generated": 3,
                "behaviors": 3,
                "risk": 3,
                "retreats": 3,
                "roundtrips": 1,
                "archive_support": 2,
            },
        )

    def test_rejects_profile_drift(self) -> None:
        policy = copy.deepcopy(self.policy)
        policy["profiles"][0]["preferred_range"] = 3
        with self.assertRaisesRegex(ValueError, "profiles contract differs"):
            self.validate(policy=policy)

    def test_rejects_authored_binding_drift(self) -> None:
        campaign = copy.deepcopy(self.campaign)
        campaign["contacts"][8]["ai_profile"] = "support-runner-ai"
        with self.assertRaisesRegex(
            ValueError, "campaign authored runner bindings differ"
        ):
            self.validate(campaign=campaign)

    def test_rejects_generated_selector_drift(self) -> None:
        policy = copy.deepcopy(self.policy)
        policy["sources"]["generated"]["selector"] = "random-choice"
        with self.assertRaisesRegex(
            ValueError, "generated runner source differs"
        ):
            self.validate(policy=policy)

    def test_rejects_missing_compiler_evidence(self) -> None:
        source = self.sources["compiler_source"].replace(
            "CHUM_GENERATED_RUNNER_AI_PROFILES",
            "REMOVED_RUNNER_AI_PROFILES",
        )
        with self.assertRaisesRegex(
            ValueError, "content compiler.*missing"
        ):
            self.validate(compiler_source=source)

    def test_rejects_missing_retreat_runtime(self) -> None:
        source = self.sources["game_source"].replace(
            "profile->retreat_hp_percent",
            "profile->risk_tolerance",
        )
        with self.assertRaisesRegex(
            ValueError, "retreat policy.*missing"
        ):
            self.validate(game_source=source)

    def test_rejects_replay_after_graphics_initialization(self) -> None:
        source = self.sources["main_source"]
        branch = (
            '    if (argc == 2 && '
            'strcmp(argv[1], "--runner-ai-test") == 0)\n'
            "        return runner_ai_test();\n"
        )
        source = source.replace(branch, "")
        source += "\n" + branch
        with self.assertRaisesRegex(
            ValueError, "before graphics initialization"
        ):
            self.validate(main_source=source)

    def test_rejects_missing_release_support(self) -> None:
        provenance = copy.deepcopy(self.sources["provenance"])
        provenance["required_archive_paths"].remove(
            "docs/runner-ai.md"
        )
        with self.assertRaisesRegex(
            ValueError, "provenance omits runner AI"
        ):
            self.validate(provenance=provenance)

    def test_replay_rejects_forged_output(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / "forged"
            binary.write_text(
                "#!/bin/sh\n"
                "printf '%s\\n' 'PASS runner-ai forged'\n",
                encoding="utf-8",
            )
            binary.chmod(0o755)
            with self.assertRaisesRegex(
                ValueError, "replay output differs"
            ):
                RUNNER_AI.run_replay(binary, "forged")


if __name__ == "__main__":
    unittest.main()
