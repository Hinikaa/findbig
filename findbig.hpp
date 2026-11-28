#pragma once

#include <cstdint>
#include <string>
#include <unordered_set>
#include <vector>

inline constexpr const char *FINDBIG_VERSION = "1.1.0";

struct Options {
	std::string dir = ".";
	int top_n = 20;
	uintmax_t min_size = 0;
	int max_depth = -1;  // -1 means unlimited
	std::unordered_set<std::string> extensions;
	bool dirs_mode = false;
	bool bytes_mode = false;
	bool json_mode = false;
	bool no_color = false;
	bool force_color = false;
	bool quiet = false;
	bool show_help = false;
	bool show_version = false;
};

struct Entry {
	uintmax_t size = 0;
	std::string path;
};

struct ScanResult {
	std::vector<Entry> entries;
	uintmax_t total_matched_bytes = 0;
	size_t files_scanned = 0;
	size_t skipped_entries = 0;
	std::vector<std::string> warnings;
};

// Formatting & parsing utilities
std::string format_human(uintmax_t size);
bool parse_size(const std::string &input, uintmax_t &out);
bool parse_nonneg_int(const std::string &input, int &out);
std::string normalize_ext(std::string ext);
bool parse_extensions(const std::string &csv, std::unordered_set<std::string> &out);
std::string to_lower_ascii(std::string s);
std::string json_escape(const std::string &s);
std::string render_bar(uintmax_t size, uintmax_t max_size, int width = 20);

// CLI parsing
bool parse_args(int argc, char **argv, Options &opts, std::string &error_msg);

// Directory scanning
bool scan_tree(const Options &opts, ScanResult &result, std::string &fatal_error);

// Output formatting
std::string format_json(const Options &opts, const ScanResult &result);
std::string format_text(const Options &opts, const ScanResult &result, bool use_color);
