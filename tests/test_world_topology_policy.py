"""Contracts for connected districts, interiors, gates, and traversal."""

from __future__ import annotations

import copy
import importlib.util
import json
import sys
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from source_units import read_source  # noqa: E402
POLICY_PATH = ROOT / "packaging/world-topology-policy.json"
SPEC = importlib.util.spec_from_file_location(
    "chumrunner_world_topology_policy",
    ROOT / "tools/check_world_topology_policy.py",
)
assert SPEC is not None and SPEC.loader is not None
WORLD_TOPOLOGY = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(WORLD_TOPOLOGY)


class WorldTopologyPolicyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.policy = json.loads(
            POLICY_PATH.read_text(encoding="utf-8")
        )
        cls.campaign = json.loads(
            (ROOT / "content/campaign.json").read_text(encoding="utf-8")
        )
        cls.header = (ROOT / "src/game.h").read_text(encoding="utf-8")
        cls.game_source = read_source(ROOT, "src/game.c")
        cls.main_source = read_source(ROOT, "src/main.c")
        cls.makefile = (ROOT / "Makefile").read_text(encoding="utf-8")
        cls.readme = (ROOT / "README.md").read_text(encoding="utf-8")

    def validate(
        self,
        policy: object | None = None,
        campaign: object | None = None,
        *,
        game_source: str | None = None,
    ) -> dict[str, int]:
        return WORLD_TOPOLOGY.validate(
            self.policy if policy is None else policy,
            self.campaign if campaign is None else campaign,
            header=self.header,
            game_source=(
                self.game_source
                if game_source is None
                else game_source
            ),
            main_source=self.main_source,
            makefile=self.makefile,
            readme=self.readme,
        )

    def test_current_policy_covers_every_acceptance_dimension(self) -> None:
        self.assertEqual(
            self.validate(),
            {
                "areas": 30,
                "directed_links": 58,
                "node_classes": 4,
                "gate_classes": 4,
                "early_rejections": 3,
                "roundtrips": 1,
            },
        )

    def test_rejects_stable_district_prefix_drift(self) -> None:
        changed = copy.deepcopy(self.policy)
        changed["stable_prefix"]["ids"][0] = "renamed-market"
        with self.assertRaisesRegex(
            ValueError, "stable exterior prefix differs"
        ):
            self.validate(policy=changed)

    def test_rejects_disconnected_authored_node(self) -> None:
        changed = copy.deepcopy(self.campaign)
        changed["areas"][8]["links"][0]["destination"] = "mara-back-room"
        with self.assertRaisesRegex(
            ValueError, "not bidirectional|disconnected"
        ):
            self.validate(campaign=changed)

    def test_rejects_missing_active_mission_gate(self) -> None:
        changed = copy.deepcopy(self.campaign)
        changed["areas"][9]["links"][1]["gate"] = "open"
        with self.assertRaisesRegex(
            ValueError, "gate-class coverage differs"
        ):
            self.validate(campaign=changed)

    def test_rejects_native_gate_replay_removal(self) -> None:
        marker = self.game_source.index(
            "bool game_world_topology_selftest("
        )
        changed = (
            self.game_source[:marker]
            + self.game_source[marker:].replace(
                "reject_area_link_for_test(",
                "missing_gate_replay(",
            )
        )
        with self.assertRaisesRegex(
            ValueError, "native traversal evidence is missing"
        ):
            self.validate(game_source=changed)


if __name__ == "__main__":
    unittest.main()
