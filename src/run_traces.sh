#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 1 ]]; then
    echo "Usage: $0 {gshare|tournament|custom}" >&2
    exit 2
fi

predictor_type=$1
case "$predictor_type" in
    gshare) option=--gshare:13 ;;
    tournament) option=--tournament:9:10:10 ;;
    custom) option=--custom ;;
    *)
        echo "Usage: $0 {gshare|tournament|custom}" >&2
        exit 2
        ;;
esac

src_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
project_dir=$(dirname -- "$src_dir")
results_dir="$project_dir/results"
results_file="$results_dir/${predictor_type}_results.txt"

shopt -s nullglob
traces=("$project_dir"/traces/*.bz2)
if [[ ${#traces[@]} -ne 6 ]]; then
    printf 'Expected six compressed traces in %s, found %s.\n' \
        "$project_dir/traces" "${#traces[@]}" >&2
    exit 1
fi

make -C "$src_dir"

mkdir -p "$results_dir"
pending_results=$(mktemp "$results_dir/.${predictor_type}_results.XXXXXX")
trap 'rm -f -- "$pending_results"' EXIT

{
    printf 'Predictor: %s\n' "$option"
    for trace in "${traces[@]}"; do
        printf '\nTrace: %s\n' "${trace##*/}"
        bunzip2 -kc "$trace" | "$src_dir/predictor" "$option"
    done
} > "$pending_results"

mv -f -- "$pending_results" "$results_file"
printf 'Wrote %s\n' "$results_file"
