#include "aux_filename.hpp"

#include <filesystem>
#include <regex>

namespace streamer {

bool isValidAuxFilename(const std::string& filename) {
    static const std::regex kAllowed(R"(^[A-Za-z0-9._-]+$)");
    return !filename.empty() && filename.front() != '.' && std::regex_match(filename, kAllowed);
}

std::uintmax_t maxAuxFileBytesFor(const std::string& filename) {
    std::string extension = std::filesystem::path(filename).extension().string();
    if (extension == ".tpr" || extension == ".gro" || extension == ".itp") {
        return 2ULL * 1024 * 1024 * 1024;
    }
    return 16ULL * 1024 * 1024;
}

bool isValidAuxFileSize(const std::string& filename, std::uintmax_t size) {
    return size <= maxAuxFileBytesFor(filename);
}

bool isLargeAuxFile(std::uintmax_t size) { return size >= kLargeAuxFileThreshold; }

} // namespace streamer
