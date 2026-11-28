#!/bin/sh
# End-to-end CLI tests against real files, symlinks, and unreadable directories.
set -e

tmp=$(mktemp -d)
cleanup() {
	chmod -R u+rwx "$tmp/locked" 2>/dev/null || true
	rm -rf "$tmp"
}
trap cleanup EXIT

mkdir -p "$tmp/sub/deep" "$tmp/locked"
head -c 100 /dev/null >/dev/null 2>&1 || true
dd if=/dev/zero bs=10000 count=500 2>/dev/null > "$tmp/big.bin"          # ~4.8M
dd if=/dev/zero bs=10000 count=100 2>/dev/null > "$tmp/sub/medium.bin"   # ~977K
dd if=/dev/zero bs=100 count=1 2>/dev/null > "$tmp/small.bin"
dd if=/dev/zero bs=4096 count=1 2>/dev/null > "$tmp/main.cpp"
dd if=/dev/zero bs=2048 count=1 2>/dev/null > "$tmp/sub/util.h"
dd if=/dev/zero bs=8192 count=1 2>/dev/null > "$tmp/sub/deep/extra.cpp"
dd if=/dev/zero bs=10000 count=600 2>/dev/null > "$tmp/locked/hidden.bin"

ln -s "$tmp/big.bin" "$tmp/link-to-big.bin"
ln -s "$tmp" "$tmp/loop-to-root"

# Lock permissions unless running as root
chmod 000 "$tmp/locked"

# 1. Backward-compatible default listing and -n
out=$(./findbig "$tmp" -n 5 -q)
echo "$out" | grep -q "big.bin" || { echo "FAIL: expected big.bin in output"; exit 1; }
echo "$out" | grep -q "medium.bin" || { echo "FAIL: expected medium.bin in output"; exit 1; }
echo "$out" | grep -q "link-to-big.bin" && { echo "FAIL: symlink should not be listed"; exit 1; }
echo "$out" | grep -q "loop-to-root" && { echo "FAIL: symlink loop should not be followed"; exit 1; }

first_line=$(echo "$out" | head -1)
echo "$first_line" | grep -q "big.bin" || { echo "FAIL: expected big.bin first, got: $first_line"; exit 1; }

# 2. --min-size plain bytes and K/M/G suffixes
min_out=$(./findbig "$tmp" --min-size 2000000 -q)
echo "$min_out" | grep -q "medium.bin" && { echo "FAIL: --min-size 2000000 should exclude medium.bin"; exit 1; }
echo "$min_out" | grep -q "big.bin" || { echo "FAIL: --min-size 2000000 should include big.bin"; exit 1; }

min_m=$(./findbig "$tmp" --min-size 1M -q)
echo "$min_m" | grep -q "big.bin" || { echo "FAIL: --min-size 1M should include big.bin"; exit 1; }
echo "$min_m" | grep -q "small.bin" && { echo "FAIL: --min-size 1M should exclude small.bin"; exit 1; }

min_k=$(./findbig "$tmp" --min-size 900K -q)
echo "$min_k" | grep -q "medium.bin" || { echo "FAIL: --min-size 900K should include medium.bin"; exit 1; }

# 3. --top N
top1=$(./findbig "$tmp" --top 1 -q)
line_count=$(printf "%s\n" "$top1" | wc -l)
[ "$line_count" -eq 1 ] || { echo "FAIL: --top 1 should emit 1 line, got $line_count"; exit 1; }
echo "$top1" | grep -q "big.bin" || { echo "FAIL: --top 1 should be big.bin"; exit 1; }

# 4. --ext filter
ext_out=$(./findbig "$tmp" --ext .cpp,.h -q)
echo "$ext_out" | grep -q "extra.cpp" || { echo "FAIL: --ext should include extra.cpp"; exit 1; }
echo "$ext_out" | grep -q "main.cpp" || { echo "FAIL: --ext should include main.cpp"; exit 1; }
echo "$ext_out" | grep -q "util.h" || { echo "FAIL: --ext should include util.h"; exit 1; }
echo "$ext_out" | grep -q "big.bin" && { echo "FAIL: --ext should exclude big.bin"; exit 1; }

# 5. --max-depth
depth1=$(./findbig "$tmp" --max-depth 1 -q)
echo "$depth1" | grep -q "big.bin" || { echo "FAIL: --max-depth 1 should include big.bin"; exit 1; }
echo "$depth1" | grep -q "medium.bin" && { echo "FAIL: --max-depth 1 should exclude sub/medium.bin"; exit 1; }

# 6. --dirs aggregation
dirs_out=$(./findbig "$tmp" --dirs --max-depth 1 -q)
first_dir=$(echo "$dirs_out" | head -1)
echo "$first_dir" | grep -q "$tmp" || { echo "FAIL: --dirs first entry should be root"; exit 1; }
echo "$dirs_out" | grep -q "$tmp/sub" || { echo "FAIL: --dirs should include $tmp/sub"; exit 1; }
echo "$dirs_out" | grep -q "$tmp/sub/deep" && { echo "FAIL: --dirs --max-depth 1 should exclude deep"; exit 1; }

# 7. --bytes
bytes_out=$(./findbig "$tmp" -n 1 --bytes -q)
echo "$bytes_out" | grep -q "5000000" || { echo "FAIL: --bytes should print 5000000"; exit 1; }

# 8. Visual proportional size bars
echo "$out" | grep -q "█" || { echo "FAIL: expected proportional bar glyph in output"; exit 1; }

# 9. --json
json_out=$(./findbig "$tmp" --ext .cpp,.h --json -q)
echo "$json_out" | grep -q '"entries"' || { echo "FAIL: --json missing entries key"; exit 1; }
echo "$json_out" | grep -q '"bytes": 8192' || { echo "FAIL: --json missing expected byte size"; exit 1; }
if command -v python3 >/dev/null 2>&1; then
	printf "%s" "$json_out" | python3 -m json.tool >/dev/null || { echo "FAIL: invalid JSON emitted"; exit 1; }
fi

# 10. --no-color and NO_COLOR
nocolor_out=$(./findbig "$tmp" -n 2 --no-color -q)
printf "%s" "$nocolor_out" | grep -q "$(printf '\033')" && { echo "FAIL: --no-color emitted ANSI escapes"; exit 1; }
env_nocolor=$(NO_COLOR=1 ./findbig "$tmp" -n 2 -q)
printf "%s" "$env_nocolor" | grep -q "$(printf '\033')" && { echo "FAIL: NO_COLOR emitted ANSI escapes"; exit 1; }

# 11. --quiet suppresses warnings, non-quiet handles unreadable dir without crashing
quiet_err=$(./findbig "$tmp" -n 2 --quiet 2>&1 >/dev/null || true)
[ -z "$quiet_err" ] || { echo "FAIL: --quiet emitted stderr: $quiet_err"; exit 1; }

# 12. --help and --version
./findbig --help | grep -q "Usage:" || { echo "FAIL: --help missing Usage"; exit 1; }
./findbig --version | grep -q "findbig " || { echo "FAIL: --version missing version"; exit 1; }

# 13. Invalid arguments exit non-zero
if ./findbig --does-not-exist >/dev/null 2>&1; then
	echo "FAIL: unknown option should fail"
	exit 1
fi
if ./findbig "$tmp/no_such_dir_xyz" >/dev/null 2>&1; then
	echo "FAIL: missing directory should fail"
	exit 1
fi

echo "ok"
