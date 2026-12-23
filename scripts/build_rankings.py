#!/usr/bin/env python3
"""Build a difficulty-first Geometry Dash rated-level index from the official GD server.

Within each difficulty tier, IDs are sorted ascending to provide a deterministic,
popularity-independent tie-break. The server itself does not publish a universal
rank order within a difficulty.
"""
import json
import os
import re
import sys
import time
import urllib.parse
import urllib.request
from datetime import datetime, timezone
from pathlib import Path

ENDPOINT = "https://www.boomlings.com/database/getGJLevels21.php"
SECRET = "Wmfd2893gb7"
# Geometry Dash 2.2081 on Android uses binaryVersion 48.
GAME_VERSION = "22"
BINARY_VERSION = "48"
PAGE_SIZE = 10
MAX_PAGES_PER_GROUP = int(os.environ.get("MAX_PAGES_PER_GROUP", "2500"))
DELAY_SECONDS = float(os.environ.get("REQUEST_DELAY_SECONDS", "0.35"))
OUT = Path("SimpleLevelRank/data/rankings.json")

GROUPS = [
    ("demon", "-2"),
    ("insane", "5"),
    ("harder", "4"),
    ("hard", "3"),
    ("normal", "2"),
    ("easy", "1"),
]

def request_page(diff: str, page: int) -> str:
    params = {
        "secret": SECRET,
        "gameVersion": GAME_VERSION,
        "binaryVersion": BINARY_VERSION,
        "type": "4",       # recent; NOT used as a ranking signal
        "diff": diff,
        "star": "1",       # rated levels only
        "page": str(page),
        "total": "0",
        "len": "-",
    }
    body = urllib.parse.urlencode(params).encode()
    req = urllib.request.Request(
        ENDPOINT,
        data=body,
        headers={
            "Content-Type": "application/x-www-form-urlencoded",
            "User-Agent": "UniversalLevelRankDataBuilder/1.0",
        },
        method="POST",
    )
    last_error = None
    for attempt in range(4):
        try:
            with urllib.request.urlopen(req, timeout=25) as response:
                payload = response.read().decode("utf-8", errors="replace").strip()
            if payload == "-1":
                raise RuntimeError(f"Geometry Dash server rejected query diff={diff} page={page}")
            if not payload:
                raise RuntimeError(f"Empty response for diff={diff} page={page}")
            return payload
        except Exception as exc:
            last_error = exc
            if attempt == 3:
                break
            time.sleep(2 ** attempt)
    raise RuntimeError(f"Could not fetch diff={diff} page={page}: {last_error}")

def extract_level_ids(payload: str) -> list[int]:
    # Response format: levels#creators#songs#page-info#hash.
    parts = payload.split("#")
    if len(parts) < 4:
        raise RuntimeError("Unexpected Geometry Dash level-search response format")
    levels_section = parts[0]
    ids = []
    for raw_level in levels_section.split("|"):
        if not raw_level:
            continue
        match = re.search(r"(?:^|:)1:(\d+):", raw_level)
        if not match:
            raise RuntimeError("A level object did not contain a valid level ID")
        level_id = int(match.group(1))
        if level_id > 0:
            ids.append(level_id)
    return ids

def collect_group(name: str, diff: str) -> tuple[list[int], bool]:
    found: set[int] = set()
    complete = False
    for page in range(MAX_PAGES_PER_GROUP):
        payload = request_page(diff, page)
        ids = extract_level_ids(payload)
        if not ids:
            complete = True
            break
        found.update(ids)
        if len(ids) < PAGE_SIZE:
            complete = True
            break
        time.sleep(DELAY_SECONDS)
    ordered = sorted(found)
    print(f"{name}: {len(ordered)} unique rated levels; complete={complete}", flush=True)
    return ordered, complete

def main() -> int:
    groups = {}
    completeness = {}
    try:
        for name, diff in GROUPS:
            groups[name], completeness[name] = collect_group(name, diff)
    except Exception as exc:
        print(f"Collection failed: {exc}", file=sys.stderr, flush=True)
        return 1

    if not all(completeness.values()):
        print("At least one tier hit the page safety limit; refusing to publish a partial ranking.", file=sys.stderr)
        return 2

    counts = {name: len(groups[name]) for name, _ in GROUPS}
    total = sum(counts.values())
    data = {
        "schemaVersion": 1,
        "source": "Geometry Dash official getGJLevels21 endpoint",
        "sourceQuery": "rated=1; type=recent for pagination only; sorted by level ID within tier",
        "withinTierOrder": "ascending level ID (stable tie-break, not an official skill ranking)",
        "gameVersion": int(GAME_VERSION),
        "binaryVersion": int(BINARY_VERSION),
        "generatedAt": datetime.now(timezone.utc).isoformat(),
        "complete": True,
        "counts": counts,
        "total": total,
        "groups": groups,
    }
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(json.dumps(data, separators=(",", ":"), sort_keys=True) + "\n")
    print(f"Published {total} rated levels across all tiers to {OUT}", flush=True)
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
