#!/usr/bin/env bash
set -euo pipefail
inventory=${1:-experiments/bitmap_inventory.tsv}
out=${2:-experiments/raster_survey_01}
limit=${3:-50}
[[ $limit =~ ^[1-9][0-9]*$ ]] || exit 1
export LC_ALL=C
mkdir -p "$out"
manifest="$out/selection.tsv"
if [[ ! -f $manifest ]]; then
    [[ -f $inventory ]] || { echo "Inventory not found" >&2; exit 1; }
    # One track per title per resolution category, preferring English.
    awk -F '\t' 'NR==1 {next} $4=="dvd_subtitle" || $4=="hdmv_pgs_subtitle" {
        priority=($5=="eng"?0:1)
        print priority "\t" $0
    }' "$inventory" | sort -t $'\t' -k1,1n -k2,2 -k3,3n |
    awk -F '\t' '
    BEGIN {OFS="\t"; print "id","path","track","stream_index","codec","language","width","height","title"}
    {
        category=$5 ":" $7 "x" $8
        if ($5=="dvd_subtitle") {
            if ($7==720 && $8==480) cap=20
            else if ($7==720 && $8==576) cap=10
            else if ($7==1920 && $8==1080) cap=20
            else cap=5
        } else cap=($7=="1920" && $8=="1080"?20:10)
        title=$2
        sub(/\/Season [^/]+\/[^/]+$/, "", title)
        key=category SUBSEP title
        if (seen[key] || counts[category]>=cap) next
        seen[key]=1; counts[category]++
        printf "%04d", ++id
        for(i=2;i<=NF;i++) printf "\t%s",$i
        printf "\n"
    }' > "$manifest.tmp"
    mv "$manifest.tmp" "$manifest"
fi
if [[ -f "$out/max_cues.txt" ]]; then
    [[ $(cat "$out/max_cues.txt") == "$limit" ]] || { echo "Cue limit differs from existing survey" >&2; exit 1; }
else
    printf '%s\n' "$limit" > "$out/max_cues.txt"
fi
make -s rsdecode rsfontdiag
while IFS= read -r row; do
    id=$(cut -f1 <<< "$row")
    [[ $id != id ]] || continue
    file=$(cut -f2 <<< "$row")
    track=$(cut -f3 <<< "$row")
    dest="$out/$id"
    [[ ! -f "$dest/.complete" ]] || continue
    if [[ -e $dest ]]; then
        echo "Incomplete sample preserved: $dest" >&2
        continue
    fi
    mkdir -p "$dest"
    printf '%s\n' "$row" > "$dest/source.tsv"
    printf 'Survey %s: %s (track %s)\n' "$id" "$file" "$track"
    if ./rsdecode --track "$track" --max-cues "$limit" --export "$dest/export" "$file" > "$dest/decode.txt" 2> "$dest/decode.errors" &&
       ./rsfontdiag --raster "$dest/export" > "$dest/raster.txt"; then
        touch "$dest/.complete"
    else
        echo "Failed: $dest" >&2
    fi
done < "$manifest"
printf 'id\timages\tforeground_image\tforeground_visible\tpartial_alpha\tmid_luminance\tboundary\tcolors\n' > "$out/summary.tsv"
for marker in "$out"/*/.complete; do
    [[ -f $marker ]] || continue
    dest=${marker%/.complete}
    awk -F ': ' -v id="${dest##*/}" '
    /^Images:/ {n=$2}
    /^Foreground \/ image/ {fi=$2}
    /^Foreground \/ visible/ {fv=$2}
    /^Partial alpha/ {a=$2}
    /^Mid luminance/ {m=$2}
    /^Boundary \/ foreground/ {b=$2}
    /^Distinct visible RGBA/ {c=$2}
    END {OFS="\t"; print id,n,fi,fv,a,m,b,c}
    ' "$dest/raster.txt" >> "$out/summary.tsv"
done
printf 'Selected: %s; completed: %s\n' "$(( $(wc -l < "$manifest") - 1 ))" "$(( $(wc -l < "$out/summary.tsv") - 1 ))"
