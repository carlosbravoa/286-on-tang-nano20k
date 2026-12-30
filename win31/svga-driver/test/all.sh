#!/bin/bash
# all.sh ORIGINAL NEW [SECONDS] [SEED]: every kind of test, 8 at a time
# ORIGINAL and NEW are work directories of build.py, the first one made with --original.
A=$(realpath $1); B=$(realpath $2); T=${3:-40}; N=${4:-1}; O=$(mktemp -d); cd "$(dirname "$0")"
python3 start.py $B > $O/start 2>&1 || { cat $O/start; exit 1; }
{ for k in bitblt text lines scans pixel,scanlr border stretch; do echo "fuzz.py $A $B $k $T $N"; done
  for k in dib rle update translated cursor switch setdib palette objects; do echo "screen.py $A $B $k $((T*3/4)) $N"; done; } |
xargs -P 8 -L 1 bash -c 'timeout 300 python3 "$0" "$@" > '$O'/$3 2>&1 || echo "$3: stopped" >> '$O'/$3'
grep -h -A6 '==\|Error\|stopped' $O/* | grep -v '^--' | cut -c1-600; rm -r $O
