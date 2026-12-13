#!/usr/bin/env python3
"""Pivot results/raw/*.csv into a markdown comparison table."""

from __future__ import annotations

import csv
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
RAW_DIR = ROOT / "results" / "raw"


def load() -> tuple[list[str], dict[tuple[str, str], dict[str, float]],
                    dict[tuple[str, str], str]]:
    envs: list[str] = []
    table: dict[tuple[str, str], dict[str, float]] = defaultdict(dict)
    units: dict[tuple[str, str], str] = {}

    for path in sorted(RAW_DIR.glob("*.csv")):
        with path.open(newline="", encoding="utf-8") as fh:
            for row in csv.DictReader(fh):
                env = row["env"]
                if env not in envs:
                    envs.append(env)
                if row["kind"] != "RESULT":
                    continue
                key = (row["name"], row["metric"])
                table[key][env] = float(row["value"])
                units[key] = row["unit"]
    return envs, table, units


def main() -> int:
    envs, table, units = load()
    if not envs:
        print("no results in results/raw; run scripts/run_bench.py first")
        return 1

    keys = sorted(table)
    header = ["benchmark", "metric", "unit"] + envs
    lines = ["| " + " | ".join(header) + " |",
             "|" + "|".join(["---"] * len(header)) + "|"]
    for bench, metric in keys:
        cells = [bench, metric, units[(bench, metric)]]
        for env in envs:
            value = table[(bench, metric)].get(env)
            cells.append("-" if value is None else f"{value:.3f}")
        lines.append("| " + " | ".join(cells) + " |")

    text = "\n".join(lines) + "\n"
    print(text)
    out = ROOT / "results" / "summary.md"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(text, encoding="utf-8")
    print(f"written to {out.relative_to(ROOT)}", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
