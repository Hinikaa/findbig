// Walks a directory tree and prints the N largest files. `du` and `dirsize`
// answer "which directory is big"; this answers "which individual file is
// big", which is the more useful question when one stray log or core dump
// is eating the disk.
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static std::string human(uintmax_t size) {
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

int main(int argc, char **argv) {
	std::string dir = ".";
	int top_n = 20;
	uintmax_t min_size = 0;

	for (int i = 1; i < argc; i++) {
		std::string arg = argv[i];
		if (arg == "-n" && i + 1 < argc) {
			top_n = std::stoi(argv[++i]);
		} else if (arg == "--min-size" && i + 1 < argc) {
			min_size = std::stoull(argv[++i]);
		} else {
			dir = arg;
		}
	}

	if (!fs::is_directory(dir)) {
		std::cerr << "error: '" << dir << "' is not a directory\n";
		return 1;
	}

	std::vector<std::pair<uintmax_t, std::string>> files;

	fs::recursive_directory_iterator it(
		dir, fs::directory_options::skip_permission_denied);
	fs::recursive_directory_iterator end;
	for (; it != end; ++it) {
		std::error_code ec;
		if (it->is_symlink(ec)) {
			continue;  // don't follow symlinks into other trees or loops
		}
		if (!it->is_regular_file(ec)) {
			continue;
		}
		uintmax_t size = it->file_size(ec);
		if (ec) {
			continue;  // vanished mid-walk, or unreadable -- skip, don't abort
		}
		if (size >= min_size) {
			files.emplace_back(size, it->path().string());
		}
	}

	std::sort(files.begin(), files.end(), [](const auto &a, const auto &b) { return a.first > b.first; });

	if (top_n > 0 && static_cast<size_t>(top_n) < files.size()) {
		files.resize(top_n);
	}

	for (const auto &[size, path] : files) {
		std::cout << human(size) << "\t" << path << "\n";
	}

	return 0;
}
