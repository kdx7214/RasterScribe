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
    # Prefer English within each title/category, then rank titles by a stable hash.
    awk -F '\t' 'NR>1 && ($4=="dvd_subtitle" || $4=="hdmv_pgs_subtitle") {
        print ($5=="eng"?0:1) "\t" $0
    }' "$inventory" | sort -t $'\t' -k1,1n -k2,2 -k3,3n |
    awk -F '\t' '
    BEGIN {OFS="\t"; for(i=32;i<127;i++) ord[sprintf("%c",i)]=i}
    {
        category=$5 ":" $7 "x" $8
        title=$2
        group=(title ~ /\/Series\// ? "series" : "other")
        sub(/\/Season [^/]+\/[^/]+$/, "", title)
        key=category SUBSEP title
        if(seen[key]++) next
        hash=42
        for(i=1;i<=length(key);i++) hash=(hash*131+ord[substr(key,i,1)])%2147483647
        printf "%s\t%s\t%010d",category,group,hash
        for(i=2;i<=NF;i++) printf "\t%s",$i
        printf "\n"
    }' | sort -t $'\t' -k1,1 -k2,2 -k3,3n -k4,4 |
    awk -F '\t' '
    BEGIN {print "id\tpath\ttrack\tstream_index\tcodec\tlanguage\twidth\theight\ttitle"}
    {
        category=$1
        if ($7=="dvd_subtitle") {
            if ($9==720 && $10==480) cap=10
            else if ($9==720 && $10==576) cap=5
            else if ($9==1920 && $10==1080) cap=10
            else cap=3
        } else cap=($9=="1920" && $10=="1080"?10:5)
        if(counts[category SUBSEP $2]++>=cap) next
        printf "%04d", ++id
        for(i=4;i<=NF;i++) printf "\t%s",$i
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
