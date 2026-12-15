#!/usr/bin/env bash
set -euo pipefail

if [[ $# -lt 1 || $# -gt 2 || ! ${1:-} =~ ^[0-9]{1,4}$ ]]; then
    echo "Usage: $0 RUN_NUMBER [--no-amax]" >&2
    exit 1
fi

use_amax=true
if [[ $# -eq 2 ]]; then
    if [[ $2 != --no-amax ]]; then
        echo "Unknown option: $2 (expected --no-amax)" >&2
        exit 1
    fi
    use_amax=false
fi

# Resolve data and calibration paths relative to this script.
cd "$(dirname "$0")"
printf -v run_name 'run%04d' "$((10#$1))"
input="ridf/$run_name.ridf"
output="root/$run_name.root"

if [[ ! -f $input || ! -r $input ]]; then
    echo "Cannot read $input" >&2
    exit 1
fi

make
mkdir -p root
echo "$input -> $output (Amax: $use_amax)"
exec ./deco.mpv "$input" "$output" "$use_amax"
