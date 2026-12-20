#!/usr/bin/env python3
"""Validate the UE-RESOURCE-01 resource catalog using only the Python standard library."""
import json
import sys
from pathlib import Path
from urllib.parse import urlparse

ROOT = Path(__file__).resolve().parents[1]
CATALOG = ROOT / "docs" / "resources" / "resources.json"
REQUIRED = {
    "resource_id", "name", "url", "upstream_repository", "purpose",
    "technical_category", "license", "supported_languages", "cxx_standard",
    "platform_compatibility", "dependency_requirements", "integration_complexity",
    "architectural_relevance", "potential_performance_benefits",
    "known_limitations", "recommended_adoption_status", "license_evidence",
}
STATUSES = {
    "REFERENCE_ONLY", "RESEARCH_REQUIRED", "OPTIONAL_DEPENDENCY",
    "APPROVED_FOR_INTEGRATION", "INTEGRATED", "REJECTED",
    "INSUFFICIENT_EVIDENCE",
}
COMPLEXITIES = {"LOW", "MEDIUM", "HIGH"}

def fail(message):
    print(f"RESOURCE VALIDATION: FAIL: {message}", file=sys.stderr)
    return 1

def main():
    try:
        data = json.loads(CATALOG.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        return fail(f"cannot read valid JSON: {exc}")
    if data.get("catalog_version") != 1 or not isinstance(data.get("resources"), list):
        return fail("catalog_version must be 1 and resources must be an array")
    resources = data["resources"]
    if not resources:
        return fail("resource catalog must not be empty")
    seen = set()
    for index, item in enumerate(resources):
        where = f"resources[{index}]"
        if not isinstance(item, dict):
            return fail(f"{where} must be an object")
        missing = sorted(REQUIRED - item.keys())
        if missing:
            return fail(f"{where} missing fields: {', '.join(missing)}")
        rid = item["resource_id"]
        if not isinstance(rid, str) or not rid.strip() or rid in seen:
            return fail(f"{where} has empty or duplicate resource_id: {rid!r}")
        seen.add(rid)
        for key in REQUIRED - {"supported_languages"}:
            if not isinstance(item[key], str) or not item[key].strip():
                return fail(f"{where}.{key} must be a non-empty string")
        parsed = urlparse(item["url"])
        if parsed.scheme != "https" or not parsed.netloc:
            return fail(f"{where}.url must be an absolute HTTPS URL")
        if item["recommended_adoption_status"] not in STATUSES:
            return fail(f"{where} has unknown adoption status")
        if item["integration_complexity"] not in COMPLEXITIES:
            return fail(f"{where} has unknown integration complexity")
        if not isinstance(item["supported_languages"], list) or not item["supported_languages"]:
            return fail(f"{where}.supported_languages must be a non-empty array")
        if any(not isinstance(x, str) or not x.strip() for x in item["supported_languages"]):
            return fail(f"{where}.supported_languages contains an invalid entry")
    print(f"RESOURCE VALIDATION: PASS ({len(resources)} resources; {len(REQUIRED)} required fields)")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
