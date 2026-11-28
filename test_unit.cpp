#include "findbig.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace fs = std::filesystem;

static int failures = 0;

#define CHECK(cond)                                                                                \
	do {                                                                                           \
		if (!(cond)) {                                                                             \
			std::cerr << "FAIL [" << __FILE__ << ":" << __LINE__ << "]: " #cond << "\n";           \
			failures++;                                                                            \
		}                                                                                          \
	} while (0)

#define CHECK_EQ(a, b)                                                                             \
	do {                                                                                           \
		auto _va = (a);                                                                            \
		auto _vb = (b);                                                                            \
		if (_va != _vb) {                                                                          \
			std::cerr << "FAIL [" << __FILE__ << ":" << __LINE__ << "]: " #a " (" << _va << ") != " \
			          << #b " (" << _vb << ")\n";                                                  \
			failures++;                                                                            \
		}                                                                                          \
	} while (0)

static void test_format_human() {
	CHECK_EQ(format_human(0), "0B");
	CHECK_EQ(format_human(512), "512B");
	CHECK_EQ(format_human(1023), "1023B");
	CHECK_EQ(format_human(1024), "1.0K");
	CHECK_EQ(format_human(1536), "1.5K");
	CHECK_EQ(format_human(1024ULL * 1024ULL), "1.0M");
	CHECK_EQ(format_human(5000000ULL), "4.8M");
	CHECK_EQ(format_human(1024ULL * 1024ULL * 1024ULL), "1.0G");
	CHECK_EQ(format_human(2ULL * 1024ULL * 1024ULL * 1024ULL * 1024ULL), "2.0T");
}

static void test_parse_size() {
	uintmax_t v = 0;

	CHECK(parse_size("0", v) && v == 0);
	CHECK(parse_size("42", v) && v == 42);
	CHECK(parse_size("2000000", v) && v == 2000000ULL);
	CHECK(parse_size("10B", v) && v == 10ULL);
	CHECK(parse_size("10b", v) && v == 10ULL);
	CHECK(parse_size("1K", v) && v == 1024ULL);
	CHECK(parse_size("1k", v) && v == 1024ULL);
	CHECK(parse_size("2KB", v) && v == 2048ULL);
	CHECK(parse_size("2KiB", v) && v == 2048ULL);
	CHECK(parse_size("5M", v) && v == 5ULL * 1024ULL * 1024ULL);
	CHECK(parse_size("1.5M", v) && v == 1572864ULL);
	CHECK(parse_size("2G", v) && v == 2ULL * 1024ULL * 1024ULL * 1024ULL);
	CHECK(parse_size("1T", v) && v == 1024ULL * 1024ULL * 1024ULL * 1024ULL);

	// Reject invalid inputs and overflows
	CHECK(!parse_size("", v));
	CHECK(!parse_size("M", v));
	CHECK(!parse_size(".M", v));
	CHECK(!parse_size("-10M", v));
	CHECK(!parse_size("10X", v));
	CHECK(!parse_size("1.2.3M", v));
	CHECK(!parse_size("10 M", v));
	CHECK(!parse_size("99999999999T", v));
}

static void test_parse_nonneg_int() {
	int n = -1;
	CHECK(parse_nonneg_int("0", n) && n == 0);
	CHECK(parse_nonneg_int("25", n) && n == 25);
	CHECK(!parse_nonneg_int("", n));
	CHECK(!parse_nonneg_int("-1", n));
	CHECK(!parse_nonneg_int("12a", n));
	CHECK(!parse_nonneg_int("999999999999999", n));
}

static void test_extensions() {
	std::unordered_set<std::string> exts;
	CHECK(parse_extensions(".cpp, .H, hpp", exts));
	CHECK(exts.count(".cpp") == 1);
	CHECK(exts.count(".h") == 1);
	CHECK(exts.count(".hpp") == 1);
	CHECK_EQ(exts.size(), size_t(3));

	std::unordered_set<std::string> bad;
	CHECK(!parse_extensions("", bad));
	CHECK(!parse_extensions(".", bad));
}

static void test_json_escape_and_bar() {
	CHECK_EQ(json_escape("a\"b\\c\nd\te"), "a\\\"b\\\\c\\nd\\te");
	std::string ctrl(1, '\x07');
	CHECK_EQ(json_escape(ctrl), "\\u0007");

	std::string full = render_bar(100, 100, 10);
	std::string empty = render_bar(0, 100, 10);
	std::string half = render_bar(50, 100, 10);
	std::string zero_max = render_bar(0, 0, 10);
	CHECK_EQ(full.size(), size_t(10 * 3));
	CHECK_EQ(empty.size(), size_t(10 * 3));
	CHECK_EQ(zero_max, empty);
	CHECK(half != full && half != empty);
}

static void test_parse_args() {
	{
		const char *argv[] = {"findbig", "/tmp", "-n", "5", "--min-size", "10K", "--ext", ".cpp,.h",
		                      "--max-depth", "2", "--dirs", "--bytes", "--json", "--no-color", "--quiet"};
		Options opts;
		std::string err;
		CHECK(parse_args(15, const_cast<char **>(argv), opts, err));
		CHECK_EQ(opts.dir, "/tmp");
		CHECK_EQ(opts.top_n, 5);
		CHECK_EQ(opts.min_size, 10240ULL);
		CHECK(opts.extensions.count(".cpp") == 1 && opts.extensions.count(".h") == 1);
		CHECK_EQ(opts.max_depth, 2);
		CHECK(opts.dirs_mode);
		CHECK(opts.bytes_mode);
		CHECK(opts.json_mode);
		CHECK(opts.no_color);
		CHECK(opts.quiet);
	}
	{
		const char *argv[] = {"findbig", "--top=7", "--min-size=2M", "--max-depth=1", "."};
		Options opts;
		std::string err;
		CHECK(parse_args(5, const_cast<char **>(argv), opts, err));
		CHECK_EQ(opts.top_n, 7);
		CHECK_EQ(opts.min_size, 2ULL * 1024ULL * 1024ULL);
		CHECK_EQ(opts.max_depth, 1);
		CHECK_EQ(opts.dir, ".");
	}
	{
		const char *argv[] = {"findbig", "--unknown-flag"};
		Options opts;
		std::string err;
		CHECK(!parse_args(2, const_cast<char **>(argv), opts, err));
	}
	{
		const char *argv[] = {"findbig", "-n"};
		Options opts;
		std::string err;
		CHECK(!parse_args(2, const_cast<char **>(argv), opts, err));
	}
}

static void write_bytes(const fs::path &p, size_t n) {
	std::ofstream f(p, std::ios::binary);
	std::string buf(n, 'x');
	f.write(buf.data(), static_cast<std::streamsize>(buf.size()));
}

static void test_scan_tree() {
	std::string tmpl = "/tmp/findbig_unit_XXXXXX";
	std::vector<char> buf(tmpl.begin(), tmpl.end());
	buf.push_back('\0');
	char *created = mkdtemp(buf.data());
	CHECK(created != nullptr);
	if (!created) {
		return;
	}
	fs::path root(created);
	fs::create_directories(root / "sub" / "deep");
	fs::create_directories(root / "locked");
	write_bytes(root / "top.cpp", 2000);
	write_bytes(root / "sub" / "mid.h", 1500);
	write_bytes(root / "sub" / "deep" / "bot.cpp", 3000);
	write_bytes(root / "locked" / "secret.bin", 9000);
	fs::create_symlink(root / "top.cpp", root / "sym.cpp");

	// Make locked dir unreadable (note: root user in containers ignores chmod 000, so test gracefully)
	chmod((root / "locked").c_str(), 0000);
	bool is_root_uid = (geteuid() == 0);

	// 1. Default scan with max-depth 2 (excludes deep/bot.cpp at depth 3)
	{
		Options opts;
		opts.dir = root.string();
		opts.max_depth = 2;
		opts.quiet = true;
		ScanResult res;
		std::string fatal;
		CHECK(scan_tree(opts, res, fatal));
		bool saw_deep = false;
		bool saw_sym = false;
		bool saw_top = false;
		bool saw_mid = false;
		for (const auto &e : res.entries) {
			if (e.path.find("bot.cpp") != std::string::npos) saw_deep = true;
			if (e.path.find("sym.cpp") != std::string::npos) saw_sym = true;
			if (e.path.find("top.cpp") != std::string::npos) saw_top = true;
			if (e.path.find("mid.h") != std::string::npos) saw_mid = true;
		}
		CHECK(!saw_deep);
		CHECK(!saw_sym);
		CHECK(saw_top);
		CHECK(saw_mid);
		if (!is_root_uid) {
			CHECK(res.skipped_entries >= 1);
		}
	}

	// 2. Extension filter + unlimited depth
	{
		Options opts;
		opts.dir = root.string();
		opts.extensions.insert(".cpp");
		opts.quiet = true;
		ScanResult res;
		std::string fatal;
		CHECK(scan_tree(opts, res, fatal));
		CHECK_EQ(res.entries.size(), size_t(2));
		CHECK_EQ(res.entries[0].size, uintmax_t(3000));
		CHECK_EQ(res.entries[1].size, uintmax_t(2000));
	}

	// 3. --dirs mode with max-depth 1
	{
		Options opts;
		opts.dir = root.string();
		opts.dirs_mode = true;
		opts.max_depth = 1;
		opts.extensions.insert(".cpp");
		opts.extensions.insert(".h");
		opts.quiet = true;
		ScanResult res;
		std::string fatal;
		CHECK(scan_tree(opts, res, fatal));
		CHECK_EQ(res.entries.size(), is_root_uid ? size_t(3) : size_t(2));
		if (res.entries.size() >= 2) {
			CHECK_EQ(res.entries[0].size, uintmax_t(6500));
			CHECK_EQ(res.entries[1].size, uintmax_t(4500));
		}
	}

	chmod((root / "locked").c_str(), 0755);
	std::error_code ec;
	fs::remove_all(root, ec);
}

int main() {
	test_format_human();
	test_parse_size();
	test_parse_nonneg_int();
	test_extensions();
	test_json_escape_and_bar();
	test_parse_args();
	test_scan_tree();

	if (failures == 0) {
		std::cout << "unit tests: ok\n";
		return 0;
	}
	std::cerr << "unit tests: " << failures << " failure(s)\n";
	return 1;
}
