#!/usr/bin/env bash
set -euo pipefail
if (( $# < 2 || $# > 4 )); then
    echo "Usage: bash collect_rasters.sh source_directory output_directory [episode_limit] [language]" >&2
    exit 1
fi
source_dir=$1
output=$2
limit=${3:-5}
language=${4:-eng}
[[ $limit =~ ^[1-9][0-9]*$ ]] || { echo "Invalid episode limit" >&2; exit 1; }
[[ -d $source_dir ]] || { echo "Source directory not found" >&2; exit 1; }
shopt -s nullglob
export LC_ALL=C
files=("$source_dir"/S[0-9][0-9]E[0-9][0-9].mkv)
(( ${#files[@]} )) || { echo "No matching episodes" >&2; exit 1; }
make -s rsdecode rsfontdiag
mkdir -p "$output"
count=0
for file in "${files[@]}"; do
    (( count < limit )) || break
    count=$((count+1))
    episode=${file##*/}
    episode=${episode%.mkv}
    printf '\n========== %s ==========\n' "$episode"
    probe=$(ffprobe -v error -select_streams s -show_entries stream=index,codec_name:stream_tags=language -of compact=p=0:nk=0 "$file")
    ordinal=0
    while IFS= read -r line; do
        [[ $line == *index=* ]] || continue
        ordinal=$((ordinal+1))
        codec= lang= index=
        IFS='|' read -ra fields <<< "$line"
        for field in "${fields[@]}"; do
            case "$field" in
                codec_name=*) codec=${field#*=};;
                tag:language=*) lang=${field#*=};;
                index=*) index=${field#*=};;
            esac
        done
        case "$codec" in dvd_subtitle|hdmv_pgs_subtitle) ;; *) continue;; esac
        if [[ $language != all && $lang != "$language" ]]; then
            printf 'Skipping track %s (%s, language=%s)\n' "$ordinal" "$codec" "${lang:-unknown}"
            continue
        fi
        dest="$output/$episode/track_${ordinal}_$codec"
        if [[ -f "$dest/.complete" ]]; then
            printf 'Already collected: %s\n' "$dest"
            continue
        fi
        if [[ -e $dest ]]; then
            printf 'Incomplete directory exists; inspect or move it before retrying: %s\n' "$dest" >&2
            continue
        fi
        mkdir -p "$dest"
        printf 'source=%s\ntrack=%s\nstream_index=%s\ncodec=%s\nlanguage=%s\n' "$file" "$ordinal" "$index" "$codec" "$lang" > "$dest/source.txt"
        if ./rsdecode --track "$ordinal" --export "$dest/export" "$file" &&
           ./rsfontdiag --raster "$dest/export" > "$dest/raster.txt"; then
            touch "$dest/.complete"
            cat "$dest/raster.txt"
        else
            printf 'Collection failed: %s\n' "$dest" >&2
        fi
    done <<< "$probe"
done
