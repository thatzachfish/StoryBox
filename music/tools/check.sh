#!/bin/sh
# check.sh - the instrument check: build the engine on the host, record every sound, measure it.
# From the repo root (base/ submodule initialised):  sh music/tools/check.sh [OUTDIR]
# Recordings land in OUTDIR (default build/check): wet/ for ears, dry/ for measuring. Not committed.
set -e
OUT=${1:-build/check}
mkdir -p "$OUT"
gcc -O2 -std=gnu99 -DEN_HOST -Iapp/dsp -Ibase/include -o "$OUT/check" music/tools/storybox_check.c app/dsp/amb.c -lm
"$OUT/check" "$OUT" > "$OUT/manifest.tsv"
if python3 -c "import librosa, soundfile" 2>/dev/null; then
    python3 music/tools/measure.py "$OUT"
    python3 music/tools/measure.py "$OUT" --kits
else
    echo "(librosa or soundfile missing: the per-sound table skipped; the kit matrix below needs numpy only)"
fi
python3 music/tools/kitmatrix.py "$OUT" --brief      # brief 001's acceptance (numpy only)
