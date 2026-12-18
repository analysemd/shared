#include "logger.hpp"

#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <system_error>

namespace streamer {

Logger::Logger(const std::filesystem::path& path) : path_(path) {
    // Touches/creates the file and fails fast if it isn't writable,
    // matching this class's original construction-time contract; log()
    // itself writes through a temporary file plus a rename (see
    // rewriteFile()), not through a handle kept open here.
    {
        std::ofstream probe(path, std::ios::app);
        if (!probe) {
            throw std::runtime_error("Logger: failed to open " + path.string());
        }
    }

    // Loads whatever this file already has, so a new Logger instance
    // over an existing file (a restart) appends rather than starting
    // over, and so a pre-existing file already past kMaxLines (from
    // before this cap existed, or hand-edited) is trimmed down right
    // away instead of only once the next log() call happens to notice.
    std::ifstream existing(path);
    std::string line;
    while (std::getline(existing, line)) {
        lines_.push_back(std::move(line));
    }
    bool trimmed = lines_.size() > kMaxLines;
    while (lines_.size() > kMaxLines) {
        lines_.pop_front();
    }
    if (trimmed) {
        rewriteFile(); // don't leave a stale oversized file on disk until the next log() call
    }

    // Owner-only (0600), not whatever the process's umask would
    // otherwise leave it at: this is an audit trail (see this class's
    // own comment), and a group- or world-readable/-writable log is an
    // easy target for tampering or disclosure by anything short of a
    // full compromise of this process's own user. Best-effort: a
    // failure here (e.g. a filesystem that doesn't support POSIX
    // permissions) shouldn't stop the server from starting just because
    // it couldn't additionally tighten a file it already successfully
    // opened.
    std::error_code ec;
    std::filesystem::permissions(path, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write,
                                  std::filesystem::perm_options::replace, ec);
}

void Logger::log(const std::string& message) {
    std::time_t now = std::time(nullptr);
    std::tm utc{};
    gmtime_r(&now, &utc); // POSIX; this project assumes a Linux host throughout
    std::ostringstream timestamp;
    timestamp << std::put_time(&utc, "%Y-%m-%dT%H:%M:%SZ");

    std::lock_guard<std::mutex> lock(mutex_);
    lines_.push_back(timestamp.str() + " " + message);
    if (lines_.size() > kMaxLines) {
        lines_.pop_front();
    }
    rewriteFile();
}

void Logger::rewriteFile() {
    std::filesystem::path tmpPath = path_;
    tmpPath += ".tmp";

    {
        std::ofstream tmpFile(tmpPath, std::ios::trunc);
        for (const std::string& line : lines_) {
            tmpFile << line << "\n";
        }
        tmpFile.flush();
    }

    // Owner-only permissions on the fresh temp file before it replaces
    // the real one, same reasoning as the constructor's own. A
    // permissions gap, even a brief one, defeats the whole point of
    // setting them on the original file.
    std::error_code ec;
    std::filesystem::permissions(tmpPath, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write,
                                  std::filesystem::perm_options::replace, ec);

    // Atomic on the same filesystem (both paths are always siblings
    // here): a crash between this and the write above leaves the prior
    // file exactly as it was, never half-written.
    std::filesystem::rename(tmpPath, path_);
}

} // namespace streamer
