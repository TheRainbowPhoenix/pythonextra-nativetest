"""Score raw serial observations independently of the guest build."""

import argparse
import hashlib
import json
from pathlib import Path
import re
import xml.etree.ElementTree as ET

TARGETS = ("citron", "rush")
CATALOG = Path(__file__).with_name("cases.txt")


def catalog(path):
    cases = {}
    for line in path.read_text().splitlines():
        if not line.strip() or line.startswith("#"):
            continue
        key, c, r, mc, ui, title = line.split(maxsplit=5)
        if key in cases or not re.fullmatch("[a-z][a-z0-9_]*", key) or c == r == "-":
            raise ValueError(f"invalid or duplicate case {key}")
        row = dict(id=key, title=title)
        for t, value, source in zip(TARGETS, (c, r), (mc, ui)):
            if (value == "-") != (source == "-"):
                raise ValueError(f"inconsistent source for {key}")
            if value != "-":
                row[t] = dict(expected=int(value), source=source)
        cases[key] = row
    if not cases:
        raise ValueError("empty catalog")
    return cases


def parse(raw, target, cases):
    lines = raw.splitlines()
    problems, values = [], {}
    if not lines or lines[0] != f"BEGIN {target}":
        problems.append("missing or incorrect BEGIN")
    if not lines or lines[-1] != f"END {target}":
        problems.append("missing or incorrect END")
    for line in lines:
        if line in (f"BEGIN {target}", f"END {target}") and lines.count(line) == 1:
            continue
        match = re.fullmatch(r"K ([a-z0-9_]+) ([0-9a-f]{8})", line)
        if not match:
            problems.append(f"malformed record {line[:100]!r}")
            continue
        key, word = match.groups()
        if target not in cases.get(key, {}) or key in values:
            problems.append(f"unexpected or duplicate {key}")
            continue
        values[key] = int.from_bytes(bytes.fromhex(word), "big", signed=True)
    return values, problems


def evaluate(root, path=CATALOG):
    cases = catalog(path)
    report = dict(
        catalog_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
        targets={},
        cases=list(cases.values()),
    )
    for t in TARGETS:
        log = root / f"kit-{t}.serial"
        raw = log.read_bytes() if log.exists() else b""
        values, problems = parse(raw.decode("ascii", "replace"), t, cases)
        revision = root / f"{t}.sha"
        summary = dict(
            revision=revision.read_text().strip() if revision.exists() else "unknown",
            problems=problems,
            serial_sha256=hashlib.sha256(raw).hexdigest(),
            passed=0,
            failed=0,
            missing=0,
            shared=0,
            shared_passed=0,
        )
        for row in cases.values():
            if t not in row:
                continue
            result = row[t]
            actual = values.get(row["id"])
            status = (
                "missing"
                if actual is None
                else ("passed" if actual == result["expected"] else "failed")
            )
            result.update(actual=actual, status=status)
            summary[status] += 1
            if all(other in row for other in TARGETS):
                summary["shared"] += 1
                summary["shared_passed"] += status == "passed"
        report["targets"][t] = summary
    shared = [r for r in cases.values() if all(t in r for t in TARGETS)]
    report["paired"] = {
        "total": len(shared),
        "both_passed": sum(
            all(row[t]["status"] == "passed" for t in TARGETS) for row in shared
        ),
        "disagreements": [
            row["id"]
            for row in shared
            if row["rush"]["status"] != row["citron"]["status"]
        ],
    }
    # Count distinct primary anchors, never infer an entire service passed.
    anchors = {
        "citron": [f"M{i}" for i in range(1, 45)],
        "rush": "4.1 4.2 4.3 4.4.1 4.4.2 4.4.3 4.4.4 4.5.1 4.5.2 4.5.3 "
        "4.6.1 4.6.2 4.7.1 4.7.2 4.7.3 4.7.4 4.8 4.9 4.10 4.11".split(),
    }
    for t, scope in anchors.items():
        seen = {row[t]["source"] for row in cases.values() if t in row}
        report["targets"][t]["mapped"] = [s for s in scope if s in seen]
        report["targets"][t]["unmapped"] = [s for s in scope if s not in seen]
    return report


def clean(report):
    return not any(
        s["problems"] or s["failed"] or s["missing"] for s in report["targets"].values()
    )


def markdown(report):
    lines = [
        "# SH4 kernel comparison",
        "",
        "Counts describe this catalog only. A passing row checks one observation.",
        "A dash means outside this adapter's scope. Different expected codes can both pass.",
        "",
        "Kernel | Shared passed | All applicable passed | Failed | Missing | Trace errors",
        "---|---|---|---|---|---",
    ]
    for t, s in report["targets"].items():
        total = sum(s[k] for k in ("passed", "failed", "missing"))
        lines.append(
            f"{t} `{s['revision'][:12]}` | {s['shared_passed']}/{s['shared']} | "
            f"{s['passed']}/{total} | {s['failed']} | {s['missing']} | {len(s['problems'])}"
        )
    for t, s in report["targets"].items():
        lines.extend(f"\n- {t} trace error — {p}" for p in s["problems"])
    pair = report["paired"]
    lines += [
        "",
        f"Both passed {pair['both_passed']}/{pair['total']} shared observations.",
        "",
        "## Reference coverage",
        "",
        "Primary references in the catalog, including any failed or missing checks. "
        "A call and a chapter section are different units. Neither count measures full conformance.",
        "",
    ]
    for t, unit in (
        ("citron", "M6809 manual calls"),
        ("rush", "µITRON chapter 4 leaf sections"),
    ):
        s = report["targets"][t]
        n = len(s["mapped"])
        lines.append(
            f"- {t} maps to {n}/{n + len(s['unmapped'])} {unit}. "
            f"Unmapped — {', '.join(s['unmapped']) or 'none'}"
        )
    lines += [
        "",
        "M = M6809 manual call number, X = COSMOPOLITAN interface, "
        "P = port policy, numeric = µITRON 4.0 section.",
        "",
        "Case | Observation | cITRON actual / expected | Rush actual / expected",
        "---|---|---|---",
    ]
    for row in report["cases"]:
        cells = [f"`{row['id']}`", row["title"]]
        for t in TARGETS:
            if t not in row:
                cells.append("—")
                continue
            r = row[t]
            cells.append(
                f"{r['status'].upper()} {r['actual']} / {r['expected']} ({r['source']})"
            )
        lines.append(" | ".join(cells))
    return "\n".join(lines) + "\n"


def write(root, report):
    (root / "comparison.json").write_text(json.dumps(report, indent=2) + "\n")
    (root / "comparison.md").write_text(markdown(report))
    suites = ET.Element("testsuites")
    for t, s in report["targets"].items():
        suite = ET.SubElement(suites, "testsuite", name=t)
        for row in report["cases"]:
            if t not in row:
                continue
            case = ET.SubElement(suite, "testcase", classname=t, name=row["id"])
            r = row[t]
            if r["status"] != "passed":
                ET.SubElement(
                    case,
                    "error" if r["status"] == "missing" else "failure",
                    message=f"{r['source']} expected {r['expected']}, got {r['actual']}",
                )
        for i, problem in enumerate(s["problems"]):
            case = ET.SubElement(suite, "testcase", classname=t, name=f"trace_{i}")
            ET.SubElement(case, "error", message=problem)
        suite.set("tests", str(len(suite)))
        for key in ("failure", "error"):
            suite.set(key + "s", str(len(suite.findall("testcase/" + key))))
    ET.ElementTree(suites).write(
        root / "comparison.xml", encoding="utf-8", xml_declaration=True
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", type=Path, default=Path("build"))
    parser.add_argument("--catalog", type=Path, default=CATALOG)
    args = parser.parse_args()
    result = evaluate(args.root, args.catalog)
    write(args.root, result)
    print(markdown(result))
    raise SystemExit(0 if clean(result) else 1)
