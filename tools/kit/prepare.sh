#!/bin/bash
set -euo pipefail
ref=${1:-$(cat tools/kit/rush.sha)}
sha=$(git rev-parse --verify --end-of-options "$ref^{commit}")
mkdir -p build/reference
git archive "$sha" uitron/kernel.c uitron/kernel.h uitron/start.S | tar -x -C build/reference
cp tools/kit/cases.txt tools/kit/report.py tools/kit/probe.c build/
git rev-parse HEAD > build/citron.sha
echo "$sha" > build/rush.sha
