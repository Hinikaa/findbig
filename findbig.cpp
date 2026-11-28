// Walks a directory tree and prints the N largest files (or aggregated directories).
// `du` answers "which directory is big"; findbig answers "which individual file is big"
// — and with --dirs, handles quick top-level directory aggregation too.
#include "findbig.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <unistd.h>

static void print_help() {
	std::cout << "findbig " << FINDBIG_VERSION << " — find the largest files or directories in a tree\n\n"
	          << "Usage:\n"
	          << "  findbig [directory] [options]\n\n"
	          << "Options:\n"
	          << "  -n, --top N          Show top N entries (default: 20, 0 for all)\n"
	          << "  --min-size SIZE      Filter entries >= SIZE (supports B, K, M, G, T suffixes)\n"
	          << "  --ext EXT[,EXT...]   Filter by file extension(s), e.g. --ext .cpp,.h\n"
	          << "  --max-depth N        Limit traversal/reporting depth (0 = root only)\n"
	          << "  --dirs               Aggregate and rank directory subtrees instead of files\n"
	          << "  --bytes              Print raw byte counts instead of human-readable sizes\n"
	          << "  --json               Output machine-readable JSON\n"
	          << "  --no-color           Disable ANSI color output (also honors NO_COLOR)\n"
	          << "  -q, --quiet          Suppress non-fatal permission/read warnings\n"
	          << "  -h, --help           Show this help message and exit\n"
	          << "  -V, --version        Show version information and exit\n\n"
	          << "Examples:\n"
	          << "  findbig ~ -n 10 --min-size 50M\n"
	          << "  findbig . --ext .cpp,.h --json\n"
	          << "  findbig /var --dirs --max-depth 2 -n 10\n";
}

static bool should_use_color(const Options &opts) {
	if (opts.no_color || opts.json_mode) {
		return false;
	}
	const char *no_color_env = std::getenv("NO_COLOR");
	if (no_color_env != nullptr && no_color_env[0] != '\0') {
		return false;
	}
	if (opts.force_color) {
		return true;
	}
	const char *term = std::getenv("TERM");
	if (term != nullptr && std::string(term) == "dumb") {
		return false;
	}
	return isatty(STDOUT_FILENO) == 1;
}

int main(int argc, char **argv) {
	Options opts;
	std::string err;
	if (!parse_args(argc, argv, opts, err)) {
		std::cerr << "findbig: " << err << "\n"
		          << "Try 'findbig --help' for more information.\n";
		return 1;
	}

	if (opts.show_help) {
		print_help();
		return 0;
	}
	if (opts.show_version) {
		std::cout << "findbig " << FINDBIG_VERSION << "\n";
		return 0;
	}

	ScanResult result;
	std::string fatal_error;
	if (!scan_tree(opts, result, fatal_error)) {
		std::cerr << fatal_error << "\n";
		return 1;
	}

	for (const std::string &w : result.warnings) {
		std::cerr << w << "\n";
	}

	if (opts.json_mode) {
		std::cout << format_json(opts, result);
	} else {
		std::cout << format_text(opts, result, should_use_color(opts));
	}

	return 0;
}
