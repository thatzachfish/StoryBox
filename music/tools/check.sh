#!/bin/sh
# check.sh - the instrument check: build the engine on the host, record every sound, measure it.
# From the repo root (base/ submodule initialised):  sh music/tools/check.sh [OUTDIR]
# Recordings land in OUTDIR (default build/check): wet/ for ears, dry/ for measuring. Not committed.
set -e
OUT=${1:-build/check}
mkdir -p "$OUT"
gcc -O2 -std=gnu99 -DEN_HOST -Iapp/dsp -Ibase/include -o "$OUT/check" music/tools/storybox_check.c app/dsp/amb.c -lm
"$OUT/check" "$OUT" > "$OUT/manifest.tsv"
python3 music/tools/measure.py "$OUT"
python3 music/tools/measure.py "$OUT" --kits
