#!/bin/sh
# Real files of known sizes in a temp tree, checked against real output.
set -e

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

mkdir -p "$tmp/sub"
head -c 5000000 /dev/zero > "$tmp/big.bin"       # ~4.8M
head -c 1000000 /dev/zero > "$tmp/sub/medium.bin"  # ~977K
head -c 100 /dev/zero > "$tmp/small.bin"
ln -s "$tmp/big.bin" "$tmp/link-to-big.bin"

out=$(./findbig "$tmp" -n 5)

echo "$out" | grep -q "big.bin" || { echo "FAIL: expected big.bin in output"; exit 1; }
echo "$out" | grep -q "medium.bin" || { echo "FAIL: expected medium.bin in output"; exit 1; }
echo "$out" | grep -q "link-to-big.bin" && { echo "FAIL: symlink should not be listed"; exit 1; }

first_line=$(echo "$out" | head -1)
echo "$first_line" | grep -q "big.bin" || { echo "FAIL: expected big.bin to be the largest (first) entry, got: $first_line"; exit 1; }

min_out=$(./findbig "$tmp" --min-size 2000000)
echo "$min_out" | grep -q "medium.bin" && { echo "FAIL: --min-size should have excluded medium.bin"; exit 1; }
echo "$min_out" | grep -q "big.bin" || { echo "FAIL: --min-size should still include big.bin"; exit 1; }

echo "ok"
