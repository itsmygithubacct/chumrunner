#!/usr/bin/env python3
"""Validate three cost/risk routes for one restricted supply item."""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import sys
from typing import Any


ROOT_KEYS = {
    "schema_version",
    "requirement_id",
    "target_item",
    "social_profiles",
    "routes",
    "availability_dimensions",
    "acceptance",
    "native_test",
}
TARGET_ITEM = {
    "id": "ap-ammo",
    "section": "items",
    "base_price": 22,
}
SOCIAL_PROFILES = [
    {"id": "low-social", "score": 1, "discount": 0},
    {"id": "high-social", "score": 24, "discount": 8},
]
ROUTES = [
    {
        "id": "public-retail",
        "vendor_id": "razor-counter",
        "store_class": "weapons",
        "markup": 110,
        "low_social_price": 25,
        "high_social_price": 17,
        "access": {
            "district_id": "azure-transit",
            "unlock_stage": 1,
            "qualification": "none",
            "required_contact_id": None,
            "minimum_faction_reputation": -3,
            "minimum_global_reputation": 0,
        },
        "cost": {
            "fulfillment_hours": 0,
            "faction_favor_cost": 0,
        },
        "risk": "public-cash",
    },
    {
        "id": "specialist-source",
        "vendor_id": "signal-house",
        "store_class": "technical",
        "markup": 105,
        "low_social_price": 24,
        "high_social_price": 16,
        "access": {
            "district_id": "kestrel-lab",
            "unlock_stage": 2,
            "qualification": "matrix-or-security-12",
            "required_contact_id": None,
            "minimum_faction_reputation": -4,
            "minimum_global_reputation": 0,
        },
        "cost": {
            "fulfillment_hours": 1,
            "faction_favor_cost": 0,
        },
        "risk": "specialist-time",
    },
    {
        "id": "underground-cache",
        "vendor_id": "undertow-cache",
        "store_class": "restricted",
        "markup": 125,
        "low_social_price": 28,
        "high_social_price": 20,
        "access": {
            "district_id": "sump-gardens",
            "unlock_stage": 4,
            "qualification": "contact-and-reputation",
            "required_contact_id": "edda-moss-contact",
            "minimum_faction_reputation": 0,
            "minimum_global_reputation": 4,
        },
        "cost": {
            "fulfillment_hours": 2,
            "faction_favor_cost": 1,
        },
        "risk": "underground-time-and-favor",
    },
]
AVAILABILITY_DIMENSIONS = [
    "district",
    "progression",
    "qualification",
    "contact",
    "faction",
    "global-reputation",
]
ACCEPTANCE = {
    "routes": 3,
    "purchases": 3,
    "price_points": 3,
    "social_discounts": 3,
    "availability_rejections": 6,
    "atomic_rejections": 3,
    "fulfillment_hours": 3,
    "faction_favors": 1,
    "route_closures": 1,
    "roundtrips": 3,
}
NATIVE_TEST = {
    "function": "game_acquisition_route_selftest",
    "command": "--acquisition-route-test",
    "make_target": "test-acquisition-routes",
    **ACCEPTANCE,
}
PROFILE_EVIDENCE = {
    "content/campaign.json",
    "tools/compile_game_content.py",
    "src/game.h",
    "src/game.c",
    "src/main.c",
    "src/render.c",
    "packaging/store-availability-policy.json",
    "tools/check_store_availability_policy.py",
    "packaging/acquisition-route-policy.json",
    "tools/check_acquisition_route_policy.py",
    "tests/test_acquisition_route_policy.py",
    "tests/test_content_compiler.py",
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


def function_body(source: str, marker: str) -> str:
    offset = source.find(marker)
    if offset < 0:
        fail(f"function is missing: {marker}")
    start = source.find("{", offset)
    if start < 0:
        fail(f"function body is missing: {marker}")
    depth = 0
    quote = ""
    escaped = False
    for index in range(start, len(source)):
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
                return source[offset:index + 1]
    fail(f"function body is unterminated: {marker}")


def require_tokens(
    source: str, tokens: tuple[str, ...], label: str
) -> None:
    for token in tokens:
        if token not in source:
            fail(f"{label} evidence is missing: {token}")


def record_by_id(
    records: object, record_id: str, label: str
) -> dict[str, Any]:
    if not isinstance(records, list):
        fail(f"{label} must be a list")
    matches = [
        row
        for row in records
        if isinstance(row, dict) and row.get("id") == record_id
    ]
    if len(matches) != 1:
        fail(f"{label} must contain exactly one {record_id}")
    return matches[0]


def validate(
    policy: object,
    *,
    campaign: object,
    compiler_source: str,
    header: str,
    game_source: str,
    main_source: str,
    render_source: str,
    makefile: str,
    readme: str,
    profile: object,
    store_policy: object,
    provenance: object,
    package_source: str,
) -> dict[str, int]:
    root = exact_object(policy, ROOT_KEYS, "acquisition route policy")
    if root["schema_version"] != 1:
        fail("schema_version must be 1")
    if root["requirement_id"] != "CR-ECO-006":
        fail("requirement_id must be CR-ECO-006")
    if root["target_item"] != TARGET_ITEM:
        fail("target_item differs from the locked acquisition target")
    if root["social_profiles"] != SOCIAL_PROFILES:
        fail("social_profiles differ from the locked discounts")
    if root["routes"] != ROUTES:
        fail("routes differ from the locked acquisition paths")
    if root["availability_dimensions"] != AVAILABILITY_DIMENSIONS:
        fail("availability_dimensions differ")
    acceptance = exact_object(
        root["acceptance"], set(ACCEPTANCE), "acceptance"
    )
    if acceptance != ACCEPTANCE:
        fail("acceptance differs from the locked acquisition report")
    native = exact_object(
        root["native_test"], set(NATIVE_TEST), "native_test"
    )
    if native != NATIVE_TEST:
        fail("native_test differs from the locked acquisition report")

    campaign_root = exact_object(
        campaign,
        set(campaign) if isinstance(campaign, dict) else set(),
        "campaign",
    )
    target = record_by_id(
        campaign_root.get("items"), TARGET_ITEM["id"], "campaign items"
    )
    if target.get("price") != TARGET_ITEM["base_price"]:
        fail("campaign acquisition target base price differs")
    areas = campaign_root.get("areas")
    vendors = campaign_root.get("vendors")
    if not isinstance(areas, list) or not isinstance(vendors, list):
        fail("campaign areas and vendors must be lists")
    area_ids = [
        row.get("id") if isinstance(row, dict) else None
        for row in areas
    ]
    target_vendors = {
        row.get("id")
        for row in vendors
        if isinstance(row, dict)
        and TARGET_ITEM["id"] in row.get("items", [])
    }
    if target_vendors != {route["vendor_id"] for route in ROUTES}:
        fail("campaign target must have exactly the three locked routes")
    for route in ROUTES:
        vendor = record_by_id(
            vendors, str(route["vendor_id"]), "campaign vendors"
        )
        area = vendor.get("area")
        if (
            not isinstance(area, int)
            or area < 0
            or area >= len(area_ids)
        ):
            fail(f"{route['vendor_id']} has an invalid district")
        access = route["access"]
        cost = route["cost"]
        if {
            "store_class": vendor.get("policy"),
            "markup": vendor.get("markup"),
            "district_id": area_ids[area],
            "unlock_stage": vendor.get("unlock_stage"),
            "required_contact_id": vendor.get("required_contact"),
            "minimum_faction_reputation":
                vendor.get("minimum_faction_reputation"),
            "minimum_global_reputation":
                vendor.get("minimum_global_reputation"),
            "fulfillment_hours": vendor.get("fulfillment_hours"),
            "faction_favor_cost": vendor.get("faction_favor_cost"),
        } != {
            "store_class": route["store_class"],
            "markup": route["markup"],
            "district_id": access["district_id"],
            "unlock_stage": access["unlock_stage"],
            "required_contact_id": access["required_contact_id"],
            "minimum_faction_reputation":
                access["minimum_faction_reputation"],
            "minimum_global_reputation":
                access["minimum_global_reputation"],
            "fulfillment_hours": cost["fulfillment_hours"],
            "faction_favor_cost": cost["faction_favor_cost"],
        }:
            fail(f"{route['vendor_id']} differs from its acquisition route")
        low = max(
            1,
            (
                TARGET_ITEM["base_price"] * int(route["markup"]) + 99
            ) // 100 - SOCIAL_PROFILES[0]["discount"],
        )
        high = max(
            1,
            (
                TARGET_ITEM["base_price"] * int(route["markup"]) + 99
            ) // 100 - SOCIAL_PROFILES[1]["discount"],
        )
        if (
            low != route["low_social_price"]
            or high != route["high_social_price"]
            or high >= low
        ):
            fail(f"{route['vendor_id']} social prices differ")
    profiles = {
        (
            route["low_social_price"],
            route["cost"]["fulfillment_hours"],
            route["cost"]["faction_favor_cost"],
            route["risk"],
        )
        for route in ROUTES
    }
    if len(profiles) != 3:
        fail("acquisition routes must expose three distinct cost/risk profiles")

    require_tokens(
        compiler_source,
        (
            '"fulfillment_hours", "faction_favor_cost"',
            'vendor.get("fulfillment_hours")',
            'vendor.get("faction_favor_cost")',
            "restricted policy requires",
            "vendor['fulfillment_hours']",
            "vendor['faction_favor_cost']",
        ),
        "content compiler",
    )
    require_tokens(
        header,
        (
            "int fulfillment_hours;",
            "int faction_favor_cost;",
            "typedef struct chum_acquisition_route_report",
            "game_vendor_quote(",
            "game_acquisition_route_selftest(",
        ),
        "header",
    )
    quote_body = function_body(game_source, "int game_vendor_quote(")
    require_tokens(
        quote_body,
        (
            "vendor_policy_accessible(game, vendor)",
            "vendor_stocked(vendor, section, record_id)",
            "vendor_price(game, vendor, owner, base, selling)",
        ),
        "vendor quote",
    )
    buy_body = function_body(game_source, "game_event game_vendor_buy(")
    require_tokens(
        buy_body,
        (
            "game_advance_campaign_time(game, vendor->fulfillment_hours)",
            "vendor->faction_favor_cost",
            "route_closed = !vendor_policy_accessible(game, vendor)",
            "game->vendor_id = -1",
        ),
        "vendor acquisition",
    )
    replay_body = function_body(
        game_source, "bool game_acquisition_route_selftest("
    )
    require_tokens(
        replay_body,
        (
            "route_vendor_ids[3] = {1, 2, 4}",
            "route_low_prices[3] = {25, 24, 28}",
            "route_high_prices[3] = {17, 16, 20}",
            "result.availability_rejections != 6",
            "result.atomic_rejections != 3",
            "result.roundtrips != 3",
        ),
        "native acquisition replay",
    )
    require_tokens(
        main_source,
        (
            "--acquisition-route-test",
            "PASS acquisition-routes routes=%d purchases=%d prices=%d",
            "game_acquisition_route_selftest(",
        ),
        "native test command",
    )
    require_tokens(
        render_source,
        (
            "game_vendor_quote(",
            "vendor->fulfillment_hours",
            "vendor->faction_favor_cost",
            "COSTS APPLY ONLY AFTER A VALID BUY",
        ),
        "vendor UI",
    )
    require_tokens(
        makefile,
        (
            "ACQUISITION_ROUTE_POLICY := "
            "packaging/acquisition-route-policy.json",
            "test-acquisition-routes:",
            "./$(BIN) --acquisition-route-test",
            "acquisition-route-policy:",
        ),
        "Makefile",
    )
    require_tokens(
        readme,
        (
            "AP AMMO has three supplier routes",
            "social discount",
            "faction favor",
            "make acquisition-route-policy",
            "make test-acquisition-routes",
        ),
        "README",
    )

    if not isinstance(store_policy, dict):
        fail("store availability policy must be an object")
    store_classes = store_policy.get("store_classes")
    if not isinstance(store_classes, list):
        fail("store availability policy has no store_classes")
    for route in ROUTES:
        store_class = next(
            (
                row
                for row in store_classes
                if isinstance(row, dict)
                and row.get("vendor_id") == route["vendor_id"]
            ),
            None,
        )
        if (
            not isinstance(store_class, dict)
            or store_class.get("fulfillment_hours")
            != route["cost"]["fulfillment_hours"]
            or store_class.get("faction_favor_cost")
            != route["cost"]["faction_favor_cost"]
        ):
            fail("store availability policy omits acquisition route costs")

    if not isinstance(profile, dict):
        fail("parity profile must be an object")
    requirements = profile.get("requirements")
    if not isinstance(requirements, list):
        fail("parity profile requirements must be a list")
    matches = [
        row
        for row in requirements
        if isinstance(row, dict) and row.get("id") == "CR-ECO-006"
    ]
    if len(matches) != 1 or matches[0].get("status") != "DONE":
        fail("CR-ECO-006 is not DONE in the parity profile")
    if set(matches[0].get("evidence", [])) != PROFILE_EVIDENCE:
        fail("CR-ECO-006 evidence differs from the locked set")

    policy_path = "packaging/acquisition-route-policy.json"
    if not isinstance(provenance, dict):
        fail("release provenance must be an object")
    required = provenance.get("required_archive_paths")
    if not isinstance(required, list) or policy_path not in required:
        fail("release provenance omits acquisition route policy")
    if policy_path not in package_source:
        fail("release package omits acquisition route policy")

    return {
        "routes": len(ROUTES),
        "purchases": ACCEPTANCE["purchases"],
        "prices": ACCEPTANCE["price_points"],
        "social": ACCEPTANCE["social_discounts"],
        "rejected": ACCEPTANCE["availability_rejections"],
        "atomic": ACCEPTANCE["atomic_rejections"],
        "hours": ACCEPTANCE["fulfillment_hours"],
        "favors": ACCEPTANCE["faction_favors"],
        "closures": ACCEPTANCE["route_closures"],
        "roundtrips": ACCEPTANCE["roundtrips"],
    }


def load_json(path: Path) -> object:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as error:
        fail(f"cannot read {path}: {error}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("policy", type=Path)
    parser.add_argument("--project-root", type=Path, required=True)
    args = parser.parse_args()
    project = args.project_root.resolve()
    try:
        report = validate(
            load_json(args.policy),
            campaign=load_json(project / "content/campaign.json"),
            compiler_source=(
                project / "tools/compile_game_content.py"
            ).read_text(encoding="utf-8"),
            header=(project / "src/game.h").read_text(encoding="utf-8"),
            game_source=(project / "src/game.c").read_text(
                encoding="utf-8"
            ),
            main_source=(project / "src/main.c").read_text(
                encoding="utf-8"
            ),
            render_source=(project / "src/render.c").read_text(
                encoding="utf-8"
            ),
            makefile=(project / "Makefile").read_text(encoding="utf-8"),
            readme=(project / "README.md").read_text(encoding="utf-8"),
            profile=load_json(
                project / "packaging/full-parity-profile.json"
            ),
            store_policy=load_json(
                project / "packaging/store-availability-policy.json"
            ),
            provenance=load_json(
                project / "packaging/release-provenance.json"
            ),
            package_source=(
                project / "tools/package_release.py"
            ).read_text(encoding="utf-8"),
        )
    except (OSError, ValueError) as error:
        print(f"FAIL acquisition-route-policy: {error}", file=sys.stderr)
        return 1
    print(
        "PASS acquisition-route-policy "
        f"routes={report['routes']} purchases={report['purchases']} "
        f"prices={report['prices']} social={report['social']} "
        f"rejected={report['rejected']} atomic={report['atomic']} "
        f"hours={report['hours']} "
        f"favors={report['favors']} closures={report['closures']} "
        f"roundtrips={report['roundtrips']}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
