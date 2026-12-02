#!/bin/bash
# Regression check of the refactored core against the shipped benchmark (no IceTray needed).
set -e
cd "$(dirname "$0")"
./build.sh
tmp=$(mktemp -d); cp -r ../resources/data "$tmp/dat"
( cd "$tmp" && "$OLDPWD/mupage.exe" -i 1 -n 10 -s 12345678 -o out.txt live.txt -p dat/parameters.dat > /dev/null )
diff "$tmp/out.txt" benchmark/mupage.txt && echo "OK: output identical to benchmark/mupage.txt"
