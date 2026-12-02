#!/usr/bin/env bash
set -euo pipefail
root=${1:-/mnt/disk}
out=${2:-experiments/bitmap_inventory.tsv}
[[ -d $root ]] || { echo "Directory not found: $root" >&2; exit 1; }
mkdir -p "$(dirname "$out")"
tmp=$(mktemp "${out}.XXXXXX")
list=$(mktemp)
trap 'rm -f "$tmp" "$list"' EXIT
find "$root" -type f \( -iname '*.mkv' -o -iname '*.mp4' -o -iname '*.m2ts' -o -iname '*.ts' -o -iname '*.vob' -o -iname '*.idx' -o -iname '*.sup' -o -iname '*.avi' -o -iname '*.mov' \) -print0 > "$list"
printf 'path\ttrack\tstream_index\tcodec\tlanguage\twidth\theight\ttitle\n' > "$tmp"
count=0
matches=0
failed=0
while IFS= read -r -d '' file; do
    count=$((count+1))
    if ! probe=$(ffprobe -v error -select_streams s -show_entries stream=index,codec_name,width,height:stream_tags=language,title -of compact=p=0:nk=0 "$file" 2>>"$out.errors"); then
        printf 'Probe failed: %s\n' "$file" >> "$out.errors"
        failed=$((failed+1))
        continue
    fi
    ordinal=0
    while IFS= read -r line; do
        [[ $line == *index=* ]] || continue
        ordinal=$((ordinal+1))
        codec= lang= index= width= height= title=
        IFS='|' read -ra fields <<< "$line"
        for field in "${fields[@]}"; do
            case "$field" in
                codec_name=*) codec=${field#*=};;
                tag:language=*) lang=${field#*=};;
                tag:title=*) title=${field#*=};;
                index=*) index=${field#*=};;
                width=*) width=${field#*=};;
                height=*) height=${field#*=};;
            esac
        done
        case "$codec" in dvd_subtitle|hdmv_pgs_subtitle|dvb_subtitle|xsub) ;; *) continue;; esac
        printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$file" "$ordinal" "$index" "$codec" "$lang" "$width" "$height" "$title" >> "$tmp"
        matches=$((matches+1))
    done <<< "$probe"
    if (( count % 100 == 0 )); then
        printf 'Scanned %s files; %s bitmap tracks; %s failed probes\n' "$count" "$matches" "$failed" >&2
    fi
done < "$list"
mv -- "$tmp" "$out"
printf 'Scanned %s files; %s bitmap tracks; %s failed probes\nInventory: %s\n' "$count" "$matches" "$failed" "$out"
