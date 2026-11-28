#include "findbig.hpp"

#include <algorithm>
#include <cctype>
#include <climits>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <limits>
#include <sstream>

namespace fs = std::filesystem;

std::string to_lower_ascii(std::string s) {
	for (char &c : s) {
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	}
	return s;
}

std::string format_human(uintmax_t size) {
	static const char *units[] = {"B", "K", "M", "G", "T"};
	double s = static_cast<double>(size);
	int unit = 0;
	while (s >= 1024.0 && unit < 4) {
		s /= 1024.0;
		unit++;
	}
	char buf[32];
	if (unit == 0) {
		std::snprintf(buf, sizeof(buf), "%llu%s", static_cast<unsigned long long>(size), units[unit]);
	} else {
		std::snprintf(buf, sizeof(buf), "%.1f%s", s, units[unit]);
	}
	return buf;
}

bool parse_nonneg_int(const std::string &input, int &out) {
	if (input.empty()) {
		return false;
	}
	uintmax_t val = 0;
	for (char ch : input) {
		if (!std::isdigit(static_cast<unsigned char>(ch))) {
			return false;
		}
		uintmax_t digit = static_cast<uintmax_t>(ch - '0');
		if (val > (static_cast<uintmax_t>(INT_MAX) - digit) / 10) {
			return false;
		}
		val = val * 10 + digit;
	}
	out = static_cast<int>(val);
	return true;
}

bool parse_size(const std::string &input, uintmax_t &out) {
	if (input.empty()) {
		return false;
	}

	size_t idx = 0;
	bool saw_digit = false;
	bool saw_dot = false;
	while (idx < input.size()) {
		unsigned char c = static_cast<unsigned char>(input[idx]);
		if (std::isdigit(c)) {
			saw_digit = true;
			idx++;
		} else if (c == '.' && !saw_dot) {
			saw_dot = true;
			idx++;
		} else {
			break;
		}
	}

	if (!saw_digit) {
		return false;
	}

	std::string num_str = input.substr(0, idx);
	std::string suffix = to_lower_ascii(input.substr(idx));

	uintmax_t multiplier = 1;
	if (suffix.empty() || suffix == "b") {
		multiplier = 1;
	} else if (suffix == "k" || suffix == "kb" || suffix == "kib") {
		multiplier = 1024ULL;
	} else if (suffix == "m" || suffix == "mb" || suffix == "mib") {
		multiplier = 1024ULL * 1024ULL;
	} else if (suffix == "g" || suffix == "gb" || suffix == "gib") {
		multiplier = 1024ULL * 1024ULL * 1024ULL;
	} else if (suffix == "t" || suffix == "tb" || suffix == "tib") {
		multiplier = 1024ULL * 1024ULL * 1024ULL * 1024ULL;
	} else {
		return false;
	}

	if (!saw_dot) {
		uintmax_t base = 0;
		for (char ch : num_str) {
			uintmax_t digit = static_cast<uintmax_t>(ch - '0');
			if (base > (std::numeric_limits<uintmax_t>::max() - digit) / 10) {
				return false;
			}
			base = base * 10 + digit;
		}
		if (multiplier > 1 && base > std::numeric_limits<uintmax_t>::max() / multiplier) {
			return false;
		}
		out = base * multiplier;
		return true;
	}

	// Fractional size (e.g. 1.5M)
	char *end_ptr = nullptr;
	double val = std::strtod(num_str.c_str(), &end_ptr);
	if (end_ptr == num_str.c_str() || *end_ptr != '\0' || !std::isfinite(val) || val < 0.0) {
		return false;
	}
	long double scaled = static_cast<long double>(val) * static_cast<long double>(multiplier);
	if (scaled > static_cast<long double>(std::numeric_limits<uintmax_t>::max())) {
		return false;
	}
	out = static_cast<uintmax_t>(scaled);
	return true;
}

std::string normalize_ext(std::string ext) {
	ext = to_lower_ascii(std::move(ext));
	if (!ext.empty() && ext[0] != '.') {
		ext.insert(ext.begin(), '.');
	}
	return ext;
}

bool parse_extensions(const std::string &csv, std::unordered_set<std::string> &out) {
	if (csv.empty()) {
		return false;
	}
	std::stringstream ss(csv);
	std::string item;
	bool added = false;
	while (std::getline(ss, item, ',')) {
		// Trim spaces around commas
		size_t start = item.find_first_not_of(" \t");
		size_t end = item.find_last_not_of(" \t");
		if (start == std::string::npos) {
			continue;
		}
		item = item.substr(start, end - start + 1);
		std::string norm = normalize_ext(item);
		if (norm.size() <= 1) {
			return false;
		}
		out.insert(norm);
		added = true;
	}
	return added;
}

std::string json_escape(const std::string &s) {
	std::string out;
	out.reserve(s.size() + 8);
	for (unsigned char c : s) {
		switch (c) {
			case '"':  out += "\\\""; break;
			case '\\': out += "\\\\"; break;
			case '\b': out += "\\b"; break;
			case '\f': out += "\\f"; break;
			case '\n': out += "\\n"; break;
			case '\r': out += "\\r"; break;
			case '\t': out += "\\t"; break;
			default:
				if (c < 0x20) {
					char buf[8];
					std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(c));
					out += buf;
				} else {
					out.push_back(static_cast<char>(c));
				}
				break;
		}
	}
	return out;
}

std::string render_bar(uintmax_t size, uintmax_t max_size, int width) {
	if (width <= 0) {
		return "";
	}
	int filled = 0;
	if (max_size > 0 && size > 0) {
		long double ratio = static_cast<long double>(size) / static_cast<long double>(max_size);
		if (ratio > 1.0L) {
			ratio = 1.0L;
		}
		filled = static_cast<int>(std::llround(ratio * static_cast<long double>(width)));
		if (filled > width) {
			filled = width;
		}
	}
	std::string bar;
	bar.reserve(static_cast<size_t>(width) * 3);
	for (int i = 0; i < filled; i++) {
		bar += "\xe2\x96\x88";  // U+2588 FULL BLOCK █
	}
	for (int i = filled; i < width; i++) {
		bar += "\xe2\x96\x91";  // U+2591 LIGHT SHADE ░
	}
	return bar;
}

static bool require_arg(int &i, int argc, char **argv, const std::string &flag, std::string &val, std::string &err) {
	if (i + 1 >= argc) {
		err = "option '" + flag + "' requires an argument";
		return false;
	}
	val = argv[++i];
	return true;
}

bool parse_args(int argc, char **argv, Options &opts, std::string &error_msg) {
	bool saw_dir = false;
	bool end_of_flags = false;

	for (int i = 1; i < argc; i++) {
		std::string arg = argv[i];

		if (end_of_flags) {
			if (saw_dir) {
				error_msg = "unexpected extra directory argument '" + arg + "'";
				return false;
			}
			opts.dir = arg;
			saw_dir = true;
			continue;
		}

		if (arg == "--") {
			end_of_flags = true;
			continue;
		}
		if (arg == "-h" || arg == "--help") {
			opts.show_help = true;
			return true;
		}
		if (arg == "-V" || arg == "--version") {
			opts.show_version = true;
			return true;
		}
		if (arg == "--dirs") {
			opts.dirs_mode = true;
			continue;
		}
		if (arg == "--bytes") {
			opts.bytes_mode = true;
			continue;
		}
		if (arg == "--json") {
			opts.json_mode = true;
			continue;
		}
		if (arg == "--no-color") {
			opts.no_color = true;
			continue;
		}
		if (arg == "--color") {
			opts.force_color = true;
			continue;
		}
		if (arg == "-q" || arg == "--quiet") {
			opts.quiet = true;
			continue;
		}

		auto parse_kv = [&](const std::string &prefix, std::string &val_out) -> bool {
			if (arg.rfind(prefix + "=", 0) == 0) {
				val_out = arg.substr(prefix.size() + 1);
				return true;
			}
			return false;
		};

		std::string val;
		if (arg == "-n" || arg == "--top" || parse_kv("--top", val)) {
			if (val.empty() && arg != "--top=" && (arg == "-n" || arg == "--top")) {
				if (!require_arg(i, argc, argv, arg, val, error_msg)) {
					return false;
				}
			}
			if (!parse_nonneg_int(val, opts.top_n)) {
				error_msg = "invalid count for " + arg + ": '" + val + "'";
				return false;
			}
			continue;
		}

		if (arg == "--min-size" || parse_kv("--min-size", val)) {
			if (arg == "--min-size") {
				if (!require_arg(i, argc, argv, arg, val, error_msg)) {
					return false;
				}
			}
			if (!parse_size(val, opts.min_size)) {
				error_msg = "invalid size for --min-size: '" + val + "' (expected bytes or K/M/G/T suffix)";
				return false;
			}
			continue;
		}

		if (arg == "--ext" || parse_kv("--ext", val)) {
			if (arg == "--ext") {
				if (!require_arg(i, argc, argv, arg, val, error_msg)) {
					return false;
				}
			}
			if (!parse_extensions(val, opts.extensions)) {
				error_msg = "invalid extension list for --ext: '" + val + "'";
				return false;
			}
			continue;
		}

		if (arg == "--max-depth" || parse_kv("--max-depth", val)) {
			if (arg == "--max-depth") {
				if (!require_arg(i, argc, argv, arg, val, error_msg)) {
					return false;
				}
			}
			if (!parse_nonneg_int(val, opts.max_depth)) {
				error_msg = "invalid depth for --max-depth: '" + val + "'";
				return false;
			}
			continue;
		}

		if (arg.size() > 1 && arg[0] == '-') {
			error_msg = "unknown option '" + arg + "'";
			return false;
		}

		if (saw_dir) {
			error_msg = "unexpected extra directory argument '" + arg + "'";
			return false;
		}
		opts.dir = arg;
		saw_dir = true;
	}

	return true;
}

static uintmax_t walk_dir(const fs::path &dir_path, int depth, const Options &opts, ScanResult &result) {
	uintmax_t subtotal = 0;
	std::error_code ec;
	fs::directory_iterator it(dir_path, ec);
	if (ec) {
		result.skipped_entries++;
		if (!opts.quiet) {
			result.warnings.push_back("warning: skipped '" + dir_path.string() + "': " + ec.message());
		}
		return 0;
	}

	for (fs::directory_iterator end; !ec && it != end; it.increment(ec)) {
		std::error_code entry_ec;
		const fs::directory_entry &entry = *it;
		fs::file_status st = entry.symlink_status(entry_ec);
		if (entry_ec) {
			result.skipped_entries++;
			if (!opts.quiet) {
				result.warnings.push_back("warning: skipped '" + entry.path().string() + "': " + entry_ec.message());
			}
			continue;
		}

		if (fs::is_symlink(st)) {
			continue;  // never follow symlinks into other trees or loops
		}

		if (fs::is_regular_file(st)) {
			if (!opts.extensions.empty()) {
				std::string ext = normalize_ext(entry.path().extension().string());
				if (opts.extensions.find(ext) == opts.extensions.end()) {
					continue;
				}
			}

			uintmax_t size = fs::file_size(entry.path(), entry_ec);
			if (entry_ec) {
				result.skipped_entries++;
				if (!opts.quiet) {
					result.warnings.push_back("warning: skipped '" + entry.path().string() + "': " + entry_ec.message());
				}
				continue;
			}

			result.files_scanned++;
			subtotal += size;

			if (!opts.dirs_mode && size >= opts.min_size) {
				result.total_matched_bytes += size;
				result.entries.push_back({size, entry.path().string()});
			}
		} else if (fs::is_directory(st)) {
			int child_depth = depth + 1;
			if (opts.dirs_mode || opts.max_depth < 0 || child_depth < opts.max_depth) {
				subtotal += walk_dir(entry.path(), child_depth, opts, result);
			}
		}
	}

	if (ec) {
		result.skipped_entries++;
		if (!opts.quiet) {
			result.warnings.push_back("warning: partial read of '" + dir_path.string() + "': " + ec.message());
		}
	}

	if (opts.dirs_mode && (opts.max_depth < 0 || depth <= opts.max_depth) && subtotal >= opts.min_size) {
		result.entries.push_back({subtotal, dir_path.string()});
	}

	return subtotal;
}

static std::string clean_root_path(std::string p) {
	while (p.size() > 1 && p.back() == '/') {
		p.pop_back();
	}
	return p;
}

bool scan_tree(const Options &opts, ScanResult &result, std::string &fatal_error) {
	result = ScanResult{};
	std::string root_str = clean_root_path(opts.dir);
	fs::path root(root_str);

	std::error_code ec;
	if (!fs::exists(root, ec) || ec) {
		fatal_error = "error: '" + opts.dir + "' does not exist" + (ec ? " (" + ec.message() + ")" : "");
		return false;
	}
	if (!fs::is_directory(root, ec) || ec) {
		fatal_error = "error: '" + opts.dir + "' is not a directory";
		return false;
	}

	// Verify root itself can be opened before walking.
	fs::directory_iterator probe(root, ec);
	if (ec) {
		fatal_error = "error: cannot open '" + opts.dir + "': " + ec.message();
		return false;
	}

	if (opts.max_depth == 0 && !opts.dirs_mode) {
		return true;
	}

	uintmax_t root_total = walk_dir(root, 0, opts, result);
	if (opts.dirs_mode) {
		result.total_matched_bytes = root_total;
	}

	std::sort(result.entries.begin(), result.entries.end(), [](const Entry &a, const Entry &b) {
		if (a.size != b.size) {
			return a.size > b.size;
		}
		return a.path < b.path;
	});

	if (opts.top_n > 0 && static_cast<size_t>(opts.top_n) < result.entries.size()) {
		result.entries.resize(static_cast<size_t>(opts.top_n));
	}

	return true;
}

std::string format_json(const Options &opts, const ScanResult &result) {
	std::string out;
	out += "{\n";
	out += "  \"root\": \"" + json_escape(clean_root_path(opts.dir)) + "\",\n";
	out += std::string("  \"mode\": \"") + (opts.dirs_mode ? "dirs" : "files") + "\",\n";
	out += "  \"total_bytes\": " + std::to_string(result.total_matched_bytes) + ",\n";
	out += "  \"count\": " + std::to_string(result.entries.size()) + ",\n";
	out += "  \"entries\": [";
	if (!result.entries.empty()) {
		out += "\n";
		for (size_t i = 0; i < result.entries.size(); i++) {
			const Entry &e = result.entries[i];
			out += "    {\"path\": \"" + json_escape(e.path) + "\", \"bytes\": " +
			       std::to_string(e.size) + ", \"human\": \"" + format_human(e.size) + "\"}";
			if (i + 1 < result.entries.size()) {
				out += ",";
			}
			out += "\n";
		}
		out += "  ]\n";
	} else {
		out += "]\n";
	}
	out += "}\n";
	return out;
}

static std::string colorize_path(const std::string &path) {
	size_t slash = path.find_last_of('/');
	if (slash == std::string::npos) {
		return "\033[97m" + path + "\033[0m";
	}
	std::string dir_part = path.substr(0, slash + 1);
	std::string file_part = path.substr(slash + 1);
	return "\033[36m" + dir_part + "\033[97m" + file_part + "\033[0m";
}

std::string format_text(const Options &opts, const ScanResult &result, bool use_color) {
	if (result.entries.empty()) {
		return "";
	}

	constexpr int kBarWidth = 20;
	uintmax_t max_size = result.entries.front().size;

	std::vector<std::string> size_strs;
	size_strs.reserve(result.entries.size());
	size_t max_len = 5;
	for (const Entry &e : result.entries) {
		std::string s = opts.bytes_mode ? std::to_string(e.size) : format_human(e.size);
		if (s.size() > max_len) {
			max_len = s.size();
		}
		size_strs.push_back(std::move(s));
	}

	std::string out;
	for (size_t i = 0; i < result.entries.size(); i++) {
		const Entry &e = result.entries[i];
		const std::string &sz = size_strs[i];
		std::string padded(max_len - sz.size(), ' ');
		padded += sz;

		int filled = 0;
		if (max_size > 0 && e.size > 0) {
			long double ratio = static_cast<long double>(e.size) / static_cast<long double>(max_size);
			if (ratio > 1.0L) {
				ratio = 1.0L;
			}
			filled = static_cast<int>(std::llround(ratio * static_cast<long double>(kBarWidth)));
			if (filled > kBarWidth) {
				filled = kBarWidth;
			}
		}

		if (use_color) {
			out += "\033[1;93m" + padded + "\033[0m  ";
			if (filled > 0) {
				out += "\033[93m";
				for (int b = 0; b < filled; b++) {
					out += "\xe2\x96\x88";
				}
			}
			if (filled < kBarWidth) {
				out += "\033[90m";
				for (int b = filled; b < kBarWidth; b++) {
					out += "\xe2\x96\x91";
				}
			}
			out += "\033[0m  " + colorize_path(e.path) + "\n";
		} else {
			out += padded + "  " + render_bar(e.size, max_size, kBarWidth) + "  " + e.path + "\n";
		}
	}

	return out;
}
