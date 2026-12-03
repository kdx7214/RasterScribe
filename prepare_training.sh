#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
export LC_ALL=C
root="$PWD/experiments/training_batch_01"
inventory=experiments/bitmap_inventory.tsv
titles=experiments/training_titles_01.txt
model="$PWD/experiments/word_run_04/best.pt"
mkdir -p "$root"
if [[ ! -f "$root/selection.tsv" ]]; then
    awk -F '\t' '
    NR==FNR {wanted[$0]=++n; next}
    $4=="dvd_subtitle" && $5=="eng" {
        path=$1
        if(path ~ /\/Series\//){sub(/^.*\/Series\//,"",path);split(path,p,"/");title="Series: " p[1]}
        else {sub(/^.*\//,"",path);title="Film: " path}
        if(title in wanted) print wanted[title] "\t" title "\t" $0
    }' "$titles" "$inventory" | sort -t $'\t' -k1,1n -k3,3 -k4,4n |
    awk -F '\t' '!seen[$1 SUBSEP $3]++' > "$root/candidates.tsv"
    : > "$root/selection.tmp"
    for id in $(seq 1 50); do
        mapfile -t rows < <(awk -F '\t' -v id="$id" '$1==id' "$root/candidates.tsv")
        n=${#rows[@]}
        (( n > 0 )) || { echo "No source for title $id" >&2; exit 1; }
        if [[ ${rows[0]} == *$'\tSeries: '* ]]; then
            (( n >= 2 )) || { echo "Need two episodes for title $id" >&2; exit 1; }
            printf '%s\n' "${rows[n/4]}" "${rows[3*n/4]}" >> "$root/selection.tmp"
        else
            printf '%s\n' "${rows[0]}" >> "$root/selection.tmp"
        fi
    done
    mv "$root/selection.tmp" "$root/selection.tsv"
fi
if [[ ${1:-} == --plan ]]; then
    cut -f1-4 "$root/selection.tsv"
    exit 0
fi
[[ $# == 0 ]] || { echo "Usage: bash prepare_training.sh [--plan]" >&2; exit 1; }
make -s rsdecode
[[ -x experiments/rswordpredict && -f "$model" ]] || { echo "Missing predictor or model" >&2; exit 1; }
declare -a buckets
for q in $(seq 1 10); do buckets[q]=""; done
row=0
while IFS=$'\t' read -r id title video track rest; do
    row=$((row+1))
    dest=$(printf '%s/source_%03d' "$root" "$row")
    count=20
    [[ $title != "Series: "* ]] || count=10
    # Validate cached samples before reuse.
    if [[ -f "$dest/samples.tsv" ]]; then
        valid=1
        [[ $(wc -l < "$dest/samples.tsv") == "$count" && $(sort -u "$dest/samples.tsv" | wc -l) == "$count" ]] || valid=0
        while IFS= read -r sample; do
            [[ "$sample" == "$dest/export/"*.pam && -f "$sample" ]] || valid=0
        done < "$dest/samples.tsv"
        if (( ! valid )); then
            mv "$dest/samples.tsv" "$dest/samples.invalid.tsv"
        fi
    fi
    # Keep successful samples, and reserve all originally selected videos.
    if [[ ! -f "$dest/samples.tsv" ]]; then
        while :; do
            if [[ ! -f "$dest/.complete" && ! -f "$dest/.decoded" ]]; then
                [[ ! -e "$dest" ]] || { echo "Incomplete extraction preserved: $dest" >&2; exit 1; }
                mkdir "$dest"
                printf '%s\t%s\t%s\n' "$title" "$video" "$track" > "$dest/source.tsv"
                printf 'Extracting %s: %s\n' "$title" "$video"
                ./rsdecode --track "$track" --export "$dest/export" "$video" > "$dest/decode.txt" 2> "$dest/decode.errors"
                touch "$dest/.decoded"
            else
                IFS=$'\t' read -r saved_title video track < "$dest/source.tsv"
                [[ $saved_title == "$title" ]] || exit 1
            fi
            awk -F '\t' '$1=="rect"{n[$2]++;p[$2]=$10} END{for(i in n)if(n[i]==1)print p[i]}' "$dest/export/cues.tsv" |
                sort -V > "$dest/eligible.txt"
            mapfile -t images < "$dest/eligible.txt"
            n=${#images[@]}
            [[ $(sort -u "$dest/eligible.txt" | wc -l) == "$n" ]] || { echo "Duplicate eligible filenames: $dest" >&2; exit 1; }
            if (( n >= count )); then
                : > "$dest/samples.tmp"
                for ((i=0;i<count;i++)); do
                    j=$(( (2*i+1)*n/(2*count) ))
                    [[ -f "$dest/export/${images[j]}" ]] || exit 1
                    printf '%s\n' "$dest/export/${images[j]}" >> "$dest/samples.tmp"
                done
                mv "$dest/samples.tmp" "$dest/samples.tsv"
                touch "$dest/.complete"
                break
            fi
            echo "Too few eligible captions ($n): $video" >&2
            rm -f "$dest/.complete"
            mkdir -p "$root/rejected"
            rejected=$(mktemp -d "$root/rejected/source_${row}_XXXXXX")
            mv "$dest" "$rejected/attempt"
            replacement=""
            while IFS=$'\t' read -r cid ctitle candidate ctrack extra; do
                [[ $cid == "$id" ]] || continue
                if awk -F '\t' -v p="$candidate" '$3==p{found=1} END{exit !found}' "$root/selection.tsv"; then continue; fi
                used=0
                for record in "$root"/source_*/source.tsv "$root"/rejected/*/attempt/source.tsv; do
                    [[ -f "$record" ]] || continue
                    if awk -F '\t' -v p="$candidate" '$2==p{found=1} END{exit !found}' "$record"; then used=1; break; fi
                done
                (( used == 0 )) || continue
                replacement="$candidate"
                track="$ctrack"
                break
            done < "$root/candidates.tsv"
            [[ -n "$replacement" ]] || { echo "No unused replacement for $title" >&2; exit 1; }
            video="$replacement"
        done
    fi
    q=$(( (id-1)%10+1 ))
    buckets[q]+="$(cat "$dest/samples.tsv")"$'\n'
done < "$root/selection.tsv"
: > "$root/queues.tmp"
for q in $(seq 1 10); do
    queue=$(printf '%s/review_%02d' "$root" "$q")
    mapfile -t images < <(printf '%s' "${buckets[q]}")
    [[ ${#images[@]} == 100 ]] || { echo "Unexpected queue size: $q" >&2; exit 1; }
    if [[ ! -f "$queue/.complete" ]]; then
        [[ ! -e "$queue" ]] || { echo "Incomplete queue preserved: $queue" >&2; exit 1; }
        printf 'Preparing review queue %02d\n' "$q"
        env RS_OCR_SCALE=2 RS_OCR_BLACKLIST='|' RS_OCR_LINES=0 experiments/rswordpredict "$model" --review "$queue" "${images[@]}" > "$root/review_$(printf '%02d' "$q").log"
    fi
    printf '%s\n' "$queue" >> "$root/queues.tmp"
done
mv "$root/queues.tmp" "$root/queues.txt"
if [[ ! -e review_queues.txt ]]; then
    cp "$root/queues.txt" review_queues.txt
else
    echo "Existing review_queues.txt preserved; new list: $root/queues.txt"
fi
echo "Prepared 10 queues of 100 captions."
