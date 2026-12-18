#pragma once

#include <cstddef>
#include <deque>
#include <filesystem>
#include <mutex>
#include <string>

namespace streamer {

// A minimal, thread-safe file logger: one timestamped line per log()
// call. Every connection thread (Receiver's ingest and auth server,
// Web's own server) writes through the same instance, so writes are
// serialized via a mutex, meaning one log() call's line is never
// interleaved with another thread's. Serves as an audit trail (accepted
// connections, authentication attempts, both success and failure,
// rejections), not just a debugging convenience. Plain text, one line
// per event, not structured (JSON) logging, easy to grep/tail by hand;
// revisit if this ever needs to feed a SIEM/log-aggregation tool.
//
// Capped at kMaxLines: once at that cap, every new log() call drops the
// current oldest line, so the file never grows without bound and never
// needs an external logrotate/cron job. This means log() rewrites the
// whole file on every call once the cap is reached (there is no cheap
// way to drop just a text file's first line otherwise), not just
// appends; fine here since every call site is a per-connection/per-run
// event or a multi-minute heartbeat, never a per-frame hot path.
class Logger {
public:
    static constexpr std::size_t kMaxLines = 5000;

    explicit Logger(const std::filesystem::path& path);

    // Writes one line: "<ISO-8601 UTC timestamp> <message>\n". Thread
    // safe; callers don't need their own locking. Flushed immediately,
    // not buffered: durability matters more than throughput for an
    // audit log, since a crash right after a security-relevant event
    // must not lose that event. Written via a temporary file plus an
    // atomic rename, so a crash mid-write loses at most the new line
    // being added, never the file's prior contents.
    void log(const std::string& message);

private:
    void rewriteFile();

    std::filesystem::path path_;
    std::deque<std::string> lines_;
    std::mutex mutex_;
};

} // namespace streamer
