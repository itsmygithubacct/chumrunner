"""Contracts for clue provenance, compound gates, and derived use state."""

from __future__ import annotations

import copy
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_knowledge_thread_policy",
    ROOT / "tools/check_knowledge_thread_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
KNOWLEDGE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(KNOWLEDGE)


class KnowledgeThreadPolicyTests(unittest.TestCase):
    def setUp(self) -> None:
        self.policy = json.loads(
            (
                ROOT / "packaging/knowledge-thread-policy.json"
            ).read_text(encoding="utf-8")
        )
        self.sources = KNOWLEDGE.load_inputs(ROOT)

    def validate(
        self,
        policy: object | None = None,
        **changes: object,
    ) -> dict[str, int]:
        sources = dict(self.sources)
        sources.update(changes)
        return KNOWLEDGE.validate(
            self.policy if policy is None else policy,
            **sources,
        )

    def test_current_policy_covers_every_knowledge_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "clues": 14,
                "sources": 14,
                "routes": 6,
                "compound": 6,
                "states": 2,
                "persistent_fields": 0,
                "archive_support": 2,
            },
        )

    def test_rejects_catalog_contract_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["catalog_contract"]["clues"] = 13
        with self.assertRaisesRegex(ValueError, "catalog contract"):
            self.validate(changed)

    def test_rejects_missing_source_contact(self) -> None:
        content = copy.deepcopy(self.sources["content"])
        del content["clues"][0]["source_contact"]
        with self.assertRaisesRegex(ValueError, "provenance fields"):
            self.validate(content=content)

    def test_rejects_missing_use_text(self) -> None:
        content = copy.deepcopy(self.sources["content"])
        content["clues"][0]["use"] = ""
        with self.assertRaisesRegex(ValueError, "authored text"):
            self.validate(content=content)

    def test_rejects_required_clue_route_drift(self) -> None:
        content = copy.deepcopy(self.sources["content"])
        del content["dialogues"][6]["choices"][1]["required_clue"]
        with self.assertRaisesRegex(ValueError, "route inventory"):
            self.validate(content=content)

    def test_rejects_compound_requirement_drift(self) -> None:
        content = copy.deepcopy(self.sources["content"])
        del content["dialogues"][10]["choices"][2]["required_key_item"]
        with self.assertRaisesRegex(ValueError, "route inventory"):
            self.validate(content=content)

    def test_rejects_clue_consumption(self) -> None:
        content = copy.deepcopy(self.sources["content"])
        content["dialogues"][6]["choices"][1]["consume_clue"] = True
        with self.assertRaisesRegex(ValueError, "permanent"):
            self.validate(content=content)

    def test_rejects_missing_unconditional_recovery_route(self) -> None:
        content = copy.deepcopy(self.sources["content"])
        for choice in content["dialogues"][0]["choices"]:
            choice["required_clue"] = "payroll-ghost"
        with self.assertRaisesRegex(ValueError, "no recovery route"):
            self.validate(content=content)

    def test_rejects_persistent_resolution_mask(self) -> None:
        header = self.sources["header"].replace(
            "uint32_t clue_mask;",
            "uint32_t clue_mask;\n    uint32_t clue_resolved_mask;",
            1,
        )
        with self.assertRaisesRegex(ValueError, "persistent state"):
            self.validate(header=header)

    def test_rejects_missing_derived_resolution(self) -> None:
        source = self.sources["game_source"].replace(
            "dialogue->choices[choice_id].required_clue == clue_id",
            "choice_id == clue_id",
            1,
        )
        with self.assertRaisesRegex(ValueError, "derived clue resolution"):
            self.validate(game_source=source)

    def test_rejects_missing_terminal_status(self) -> None:
        source = self.sources["render_source"].replace(
            'resolved_dialogue >= 0 ? "USED" : "OPEN"',
            'resolved_dialogue >= 0 ? "DONE" : "TODO"',
        )
        with self.assertRaisesRegex(
            ValueError, "terminal knowledge presentation"
        ):
            self.validate(render_source=source)

    def test_rejects_missing_release_support(self) -> None:
        provenance = copy.deepcopy(self.sources["provenance"])
        provenance["required_archive_paths"].remove(
            "docs/knowledge-threads.md"
        )
        with self.assertRaisesRegex(ValueError, "provenance omits"):
            self.validate(provenance=provenance)

    def test_rejects_missing_release_package_entry(self) -> None:
        source = self.sources["package_source"].replace(
            '    "packaging/knowledge-thread-policy.json",\n',
            "",
            1,
        )
        self.assertNotEqual(source, self.sources["package_source"])
        with self.assertRaisesRegex(ValueError, "release package"):
            self.validate(package_source=source)

    def test_replay_rejects_forged_output(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / "forged"
            binary.write_text(
                "#!/bin/sh\nprintf '%s\\n' "
                "'PASS dialogue forged'\n",
                encoding="utf-8",
            )
            binary.chmod(0o755)
            with self.assertRaisesRegex(ValueError, "output differs"):
                KNOWLEDGE.run_replay(binary, "forged")


if __name__ == "__main__":
    unittest.main()
