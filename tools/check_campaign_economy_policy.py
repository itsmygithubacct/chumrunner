#!/usr/bin/env python3
"""Validate recurring runner pay, upgrade sinks, and campaign economics."""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import re
import sys
from typing import Any

sys.path.insert(0, str(Path(__file__).resolve().parent))
from source_units import read_source  # noqa: E402


ROOT_KEYS = {
    "schema_version",
    "requirement_id",
    "income_routes",
    "expense_families",
    "runner_payroll",
    "upgrade_sinks",
    "cyberdeck_upgrade",
    "anti_profit",
    "soak",
    "acceptance",
    "native_test",
}
INCOME_ROUTES = [
    {
        "id": "authored-contracts",
        "records": 12,
        "settlement": "gross-reward-minus-active-companion-shares",
    },
    {
        "id": "repeatable-contracts",
        "records": 7,
        "settlement": "gross-reward-minus-active-companion-shares",
    },
]
EXPENSE_FAMILIES = [
    {"id": "ammunition", "resource": "credits-and-finite-rounds"},
    {"id": "consumables", "resource": "credits-and-owned-units"},
    {"id": "healing", "resource": "credits-time-condition"},
    {"id": "deck-repair", "resource": "credits-and-deck-condition"},
    {
        "id": "runner-hiring",
        "resource": "credits-loyalty-availability",
    },
    {
        "id": "runner-payroll",
        "resource": "credits-per-paid-settlement",
    },
    {"id": "transport", "resource": "credits-and-campaign-time"},
    {
        "id": "equipment-cyberware",
        "resource": "credits-capacity-ownership",
    },
    {
        "id": "spell-training",
        "resource": "credits-magic-prerequisite",
    },
    {
        "id": "program-licensing",
        "resource": "credits-tier-memory",
    },
    {
        "id": "cyberdeck-upgrade",
        "resource": "credits-and-higher-tier",
    },
]
RUNNER_PAYROLL = {
    "trigger": "positive-contract-settlement",
    "eligible": "active-companions-excluding-player",
    "quote": "max(5, loyalty-adjusted-contract-fee / 10)",
    "paid_result": "credits-minus-quote-loyalty-unchanged",
    "shortfall": (
        "credits-to-zero-contract-lapses-runner-available-"
        "loyalty-minus-one"
    ),
    "native_settlements": 3,
    "paid_runners": 3,
    "lapsed_runners": 2,
    "zero_credit_recovery": "repeatable-solo-work",
}
UPGRADE_SINKS = [
    {"id": "equipment", "purchase": "vendor-authored-price"},
    {
        "id": "cyberware",
        "purchase": "vendor-price-plus-install-service",
    },
    {"id": "spell", "purchase": "authored-training-price"},
    {"id": "program", "purchase": "authored-license-price"},
    {
        "id": "cyberdeck",
        "purchase": "authored-full-price-no-trade-in",
    },
]
CYBERDECK_UPGRADE = {
    "tiers": 3,
    "selection": "safehouse-service",
    "direction": "higher-tier-only",
    "price": "authored-full-price",
    "trade_in": False,
    "preserves": [
        "program-library",
        "active-programs",
        "matrix-files",
    ],
    "condition": "new-deck-maximum",
}
ANTI_PROFIT = {
    "families": ["consumables", "ammunition", "equipment"],
    "cycles_per_family": 256,
    "total_cycles": 768,
    "required_result": "strict-credit-loss",
}
SOAK = {
    "profiles": [
        {"id": "lean-trusted", "runner_payroll": 8, "risk": 25},
        {
            "id": "full-professional",
            "runner_payroll": 22,
            "risk": 45,
        },
        {"id": "full-strained", "runner_payroll": 33, "risk": 65},
    ],
    "campaigns_per_profile": 2048,
    "campaigns": 6144,
    "missions_per_campaign": 12,
    "constrained_campaigns": 3194,
    "lowest_credits": 0,
    "highest_credits": 2033,
    "bankruptcy_recoveries": 8340,
    "maximum_allowed_credits": 2500,
    "hash": "0c9af8d4",
}
ACCEPTANCE = {
    "income_routes": 2,
    "expense_families": 11,
    "payroll_settlements": 3,
    "payroll_paid_runners": 3,
    "payroll_lapses": 2,
    "upgrade_sinks": 5,
    "anti_profit_cycles": 768,
    "simulations": 6144,
    "constrained_campaigns": 3194,
    "bankruptcy_recoveries": 8340,
}
NATIVE_TEST = {
    "function": "game_economy_selftest",
    "command": "--economy-test",
    "make_target": "test-economy",
    **ACCEPTANCE,
}
PROFILE_EVIDENCE = {
    "content/campaign.json",
    "src/game.h",
    "src/game.c",
    "src/contracts.c",
    "src/main.c",
    "src/render.c",
    "packaging/campaign-economy-policy.json",
    "tools/check_campaign_economy_policy.py",
    "tests/test_campaign_economy_policy.py",
    "Makefile",
}


def fail(message: str) -> None:
    raise ValueError(message)


def exact_object(
    value: object, keys: set[str], label: str
) -> dict[str, Any]:
    if not isinstance(value, dict):
        fail(f"{label} must be an object")
    if set(value) != keys:
        fail(
            f"{label} keys differ: "
            f"missing={sorted(keys - set(value))} "
            f"extra={sorted(set(value) - keys)}"
        )
    return value


def exact_list(
    value: object, expected: list[dict[str, object]], label: str
) -> list[object]:
    if not isinstance(value, list) or value != expected:
        fail(f"{label} differs from the locked campaign economy contract")
    return value


def record_by_id(
    content: object, collection: str, record_id: str
) -> dict[str, object]:
    if not isinstance(content, dict):
        fail("campaign content must be an object")
    records = content.get(collection)
    if not isinstance(records, list):
        fail(f"campaign content has no {collection} list")
    matches = [
        row
        for row in records
        if isinstance(row, dict) and row.get("id") == record_id
    ]
    if len(matches) != 1:
        fail(f"{collection} must contain exactly one {record_id}")
    return matches[0]


def function_body(source: str, marker: str) -> str:
    start = source.find(marker)
    if start < 0:
        fail(f"function is missing: {marker}")
    brace = source.find("{", start)
    if brace < 0:
        fail(f"function body is missing: {marker}")
    depth = 0
    quote = ""
    escaped = False
    for index in range(brace, len(source)):
        char = source[index]
        if quote:
            if escaped:
                escaped = False
            elif char == "\\":
                escaped = True
            elif char == quote:
                quote = ""
        elif char in {'"', "'"}:
            quote = char
        elif char == "{":
            depth += 1
        elif char == "}":
            depth -= 1
            if depth == 0:
                return source[start:index + 1]
    fail(f"function body is unterminated: {marker}")


def validate(
    policy: object,
    *,
    content: object,
    header: str,
    game_source: str,
    contracts_source: str,
    main_source: str,
    render_source: str,
    makefile: str,
    readme: str,
    profile: object,
    provenance: object,
    package_source: str,
) -> dict[str, int]:
    root = exact_object(policy, ROOT_KEYS, "campaign economy policy")
    if root["schema_version"] != 1:
        fail("schema_version must be 1")
    if root["requirement_id"] != "CR-ECO-005":
        fail("requirement_id must be CR-ECO-005")
    income = exact_list(
        root["income_routes"], INCOME_ROUTES, "income_routes"
    )
    expenses = exact_list(
        root["expense_families"], EXPENSE_FAMILIES, "expense_families"
    )
    payroll = exact_object(
        root["runner_payroll"], set(RUNNER_PAYROLL), "runner_payroll"
    )
    if payroll != RUNNER_PAYROLL:
        fail("runner_payroll differs from the locked recurring-pay contract")
    upgrades = exact_list(
        root["upgrade_sinks"], UPGRADE_SINKS, "upgrade_sinks"
    )
    deck_upgrade = exact_object(
        root["cyberdeck_upgrade"],
        set(CYBERDECK_UPGRADE),
        "cyberdeck_upgrade",
    )
    if deck_upgrade != CYBERDECK_UPGRADE:
        fail("cyberdeck_upgrade differs from the locked full-price route")
    anti_profit = exact_object(
        root["anti_profit"], set(ANTI_PROFIT), "anti_profit"
    )
    if anti_profit != ANTI_PROFIT:
        fail("anti_profit differs from the locked resale replay")
    soak = exact_object(root["soak"], set(SOAK), "soak")
    if soak != SOAK:
        fail("soak differs from the locked campaign profiles")
    acceptance = exact_object(
        root["acceptance"], set(ACCEPTANCE), "acceptance"
    )
    if acceptance != ACCEPTANCE:
        fail("acceptance differs from the locked report")
    native = exact_object(
        root["native_test"], set(NATIVE_TEST), "native_test"
    )
    if native != NATIVE_TEST:
        fail("native_test differs from the locked report")

    if not isinstance(content, dict):
        fail("campaign content must be an object")
    missions = content.get("missions")
    families = content.get("run_families")
    if not isinstance(missions, list) or len(missions) != 12:
        fail("authored income route must contain twelve missions")
    if not isinstance(families, list) or len(families) != 7:
        fail("repeatable income route must contain seven families")
    expected_decks = (
        ("minnow-four", 1, 90),
        ("glass-eel", 2, 180),
        ("black-orca", 3, 320),
    )
    for deck_id, tier, price in expected_decks:
        deck = record_by_id(content, "cyberdecks", deck_id)
        if deck.get("tier") != tier or deck.get("price") != price:
            fail(f"{deck_id} must retain its positive authored upgrade price")
    for collection in (
        "items",
        "ammunition",
        "equipment",
        "spells",
        "programs",
    ):
        records = content.get(collection)
        if not isinstance(records, list) or not records:
            fail(f"{collection} must expose priced campaign sinks")
        if not any(
            isinstance(row, dict)
            and isinstance(row.get("price"), int)
            and int(row["price"]) > 0
            for row in records
        ):
            fail(f"{collection} has no positive authored price")

    for token in (
        "CHUM_SERVICE_DECK_UPGRADE = 10",
        "CHUM_SERVICE_COUNT = 11",
        "CHUM_RUNNER_PAYROLL_DIVISOR = 10",
        "CHUM_RUNNER_PAYROLL_MINIMUM = 5",
        "typedef struct chum_runner_payroll",
        "game_runner_payroll_quote(",
        "game_settle_runner_payroll(",
        "game_deck_upgrade(",
        "GAME_EXPECTED_ECONOMY_CRC UINT32_C(0x0c9af8d4)",
        "GAME_EXPECTED_CAMPAIGN_CRC UINT32_C(0xeab42569)",
    ):
        if token not in header:
            fail(f"campaign economy header contract is missing: {token}")
    report_match = re.search(
        r"typedef\s+struct\s+chum_economy_report\s*\{"
        r"(.*?)\}\s*chum_economy_report\s*;",
        header,
        re.DOTALL,
    )
    if not report_match:
        fail("chum_economy_report declaration is missing")
    for field in ACCEPTANCE:
        if field in {"simulations", "constrained_campaigns"}:
            expected_field = field
        else:
            expected_field = field
        if re.search(rf"\bint\s+{re.escape(expected_field)}\s*;", report_match.group(1)) is None:
            fail(f"chum_economy_report is missing {expected_field}")

    quote_body = function_body(
        game_source, "int game_runner_payroll_quote("
    )
    for token in (
        "crew_index <= 0",
        "CHUM_RUNNER_ACTIVE",
        "game_runner_contract_cost(",
        "CHUM_RUNNER_PAYROLL_MINIMUM",
        "CHUM_RUNNER_PAYROLL_DIVISOR",
    ):
        if token not in quote_body:
            fail(f"runner-share quote is missing: {token}")
    payroll_body = function_body(
        game_source, "bool game_settle_runner_payroll("
    )
    for token in (
        "for (index = 1; index < CHUM_CREW_COUNT; ++index)",
        "game->credits -= quote",
        "result.paid_runners++",
        "game->credits = 0",
        "result.lapsed_runners++",
        "CHUM_LOYALTY_ABANDONMENT",
        "member->runner_state = CHUM_RUNNER_AVAILABLE",
    ):
        if token not in payroll_body:
            fail(f"runner-share settlement is missing: {token}")
    if "CHUM_LOYALTY_PAY" in payroll_body:
        fail("routine runner shares must preserve loyalty")

    settlement_body = function_body(
        contracts_source, "static int settle_contract("
    )
    for token in (
        "game_settle_runner_payroll(game, reward, &payroll)",
        "contract->settled_reward = reward",
        "reward - contract_minimum(reward, payroll.paid)",
    ):
        if token not in settlement_body:
            fail(f"contract settlement is missing recurring pay: {token}")
    if "after runner shares" not in contracts_source:
        fail("generated settlement does not disclose runner shares")
    if "after runner shares" not in game_source:
        fail("authored settlement does not disclose runner shares")

    deck_body = function_body(game_source, "game_event game_deck_upgrade(")
    for token in (
        "candidate->tier <= current->tier",
        "game->credits < candidate->price",
        "game->credits -= candidate->price",
        "member->deck_id = deck_id",
        "member->deck_condition = candidate->max_condition",
    ):
        if token not in deck_body:
            fail(f"cyberdeck upgrade is missing: {token}")
    service_body = function_body(
        game_source, "game_event game_service_purchase("
    )
    if (
        "service == CHUM_SERVICE_DECK_UPGRADE" not in service_body
        or "game_deck_upgrade(" not in service_body
    ):
        fail("deck upgrade is not wired through safehouse services")

    economy_body = function_body(
        game_source, "bool game_economy_selftest("
    )
    for token in (
        "CAMPAIGNS_PER_PROFILE = 2048",
        ".income_routes = 2",
        ".expense_families = 11",
        ".upgrade_sinks = 5",
        "cycle < 256",
        "result.anti_profit_cycles++",
        "result.bankruptcy_recoveries++",
        "result.payroll_settlements != 3",
        "result.payroll_paid_runners != 3",
        "result.payroll_lapses != 2",
        "result.anti_profit_cycles != 768",
        "game.crew[0].program_library_mask != library_before",
        "game.crew[0].active_program_mask != active_before",
        "game.crew[0].matrix_file_mask != files_before",
    ):
        if token not in economy_body:
            fail(f"native campaign economy replay is missing: {token}")
    if economy_body.count("result.anti_profit_cycles++") != 3:
        fail("native replay must cover exactly three resale families")
    if "profile == 0 ? 8" not in economy_body or "profile == 1 ? 22 : 33" not in economy_body:
        fail("native soak does not lock all three payroll profiles")

    for token in (
        "income=%d expenses=%d payroll=%d/%d/%d upgrades=%d",
        "anti-profit=%d bankruptcy-recoveries=%d",
        "0.65.0",
    ):
        if token not in main_source:
            fail(f"campaign economy CLI is missing: {token}")
    for token in (
        '"DECK UPGRADE"',
        "CHUM_SERVICE_DECK_UPGRADE",
        "FULL C%d",
        "GROSS C%03d",
    ):
        if token not in render_source:
            fail(f"campaign economy presentation is missing: {token}")

    for token in (
        "CAMPAIGN_ECONOMY_POLICY :=",
        "CAMPAIGN_ECONOMY_CHECKER :=",
        "campaign-economy-policy:",
        "$(CAMPAIGN_ECONOMY_CHECKER)",
        "./$(BIN) --economy-test",
    ):
        if token not in makefile:
            fail(f"campaign economy Make wiring is missing: {token}")
    for token in (
        "packaging/campaign-economy-policy.json",
        "runner shares",
        "cyberdeck upgrade",
        "make campaign-economy-policy",
        "make test-economy",
    ):
        if token not in readme:
            fail(f"campaign economy documentation is missing: {token}")

    if not isinstance(profile, dict):
        fail("full parity profile must be an object")
    rows = profile.get("requirements")
    if not isinstance(rows, list):
        fail("full parity profile has no requirements")
    matches = [
        row
        for row in rows
        if isinstance(row, dict) and row.get("id") == "CR-ECO-005"
    ]
    if len(matches) != 1 or matches[0].get("status") != "DONE":
        fail("CR-ECO-005 is not DONE in the full parity profile")
    evidence = matches[0].get("evidence")
    if not isinstance(evidence, list) or set(evidence) != PROFILE_EVIDENCE:
        fail("CR-ECO-005 evidence differs from the locked set")

    policy_path = "packaging/campaign-economy-policy.json"
    if not isinstance(provenance, dict):
        fail("release provenance must be an object")
    required = provenance.get("required_archive_paths")
    if not isinstance(required, list) or policy_path not in required:
        fail("release provenance does not require the campaign economy policy")
    if f'"{policy_path}"' not in package_source:
        fail("release package omits the campaign economy policy")

    return {
        "income": len(income),
        "expenses": len(expenses),
        "payroll_settlements": int(payroll["native_settlements"]),
        "paid_runners": int(payroll["paid_runners"]),
        "lapses": int(payroll["lapsed_runners"]),
        "upgrades": len(upgrades),
        "anti_profit": int(anti_profit["total_cycles"]),
        "simulations": int(soak["campaigns"]),
        "constrained": int(soak["constrained_campaigns"]),
        "bankruptcy_recoveries": int(soak["bankruptcy_recoveries"]),
    }


def load_json(path: Path) -> object:
    return json.loads(path.read_text(encoding="utf-8"))


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("policy", type=Path)
    parser.add_argument("--project-root", type=Path, default=Path("."))
    args = parser.parse_args()
    root = args.project_root.resolve()
    try:
        report = validate(
            load_json(args.policy),
            content=load_json(root / "content/campaign.json"),
            header=(root / "src/game.h").read_text(encoding="utf-8"),
            game_source=read_source(root, "src/game.c"),
            contracts_source=(
                root / "src/contracts.c"
            ).read_text(encoding="utf-8"),
            main_source=read_source(root, "src/main.c"),
            render_source=read_source(root, "src/render.c"),
            makefile=(root / "Makefile").read_text(encoding="utf-8"),
            readme=(root / "README.md").read_text(encoding="utf-8"),
            profile=load_json(root / "packaging/full-parity-profile.json"),
            provenance=load_json(
                root / "packaging/release-provenance.json"
            ),
            package_source=(
                root / "tools/package_release.py"
            ).read_text(encoding="utf-8"),
        )
    except (OSError, json.JSONDecodeError, ValueError) as error:
        print(f"campaign economy policy error: {error}", file=sys.stderr)
        return 1
    print(
        "PASS campaign-economy-policy "
        f"income={report['income']} expenses={report['expenses']} "
        f"payroll={report['payroll_settlements']}/"
        f"{report['paid_runners']}/{report['lapses']} "
        f"upgrades={report['upgrades']} "
        f"anti-profit={report['anti_profit']} "
        f"simulations={report['simulations']} "
        f"constrained={report['constrained']} "
        f"bankruptcy-recoveries={report['bankruptcy_recoveries']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
