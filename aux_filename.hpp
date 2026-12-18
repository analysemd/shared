#pragma once

#include <cstdint>
#include <string>

namespace streamer {

// Strict allowlist for AuxFile.filename: plain basename only, no path
// separators, no leading dot (which would also catch "." and "..",
// enabling path traversal even with no '/' character at all, since a
// filename of ".." resolves to the parent directory once appended to a
// path). filename is Sender-controlled and gets written straight into a
// filesystem path on the Receiver, so this must be checked on both ends
// independently; see architecture.md's "Input validation" section.
bool isValidAuxFilename(const std::string& filename);

// Size ceiling for one aux file, keyed by its own extension. 2GB for
// structural files (.tpr/.gro/.itp): these scale with system size (atom
// count, force field coverage) rather than with any one run, and a real
// solvated membrane system's .tpr can reach several hundred MB. 16MB for
// everything else (small, run-specific text like analysis.json).
std::uintmax_t maxAuxFileBytesFor(const std::string& filename);

// True if `size` is within maxAuxFileBytesFor(filename)'s ceiling.
// Checked on both ends independently, same reasoning as
// isValidAuxFilename above: the Sender's own check lets an oversized
// file fail immediately, locally, before any network transfer; the
// Receiver's check exists because a Sender that skips its own check
// (a bug, or one not following this reference implementation) must not
// be able to make the Receiver buffer an unbounded blob in memory.
bool isValidAuxFileSize(const std::string& filename, std::uintmax_t size);

// Threshold above which an aux file is declared by content hash
// (Handshake.large_aux_files) instead of sent inline (see
// AuxFileDecision in protocol.proto and db.hpp's auxBlobPathFor). Chosen
// well below maxAuxFileBytesFor's own ceiling: dedup only pays off once
// re-sending the file would otherwise cost real bandwidth, and 100MB is
// comfortably past where small run-specific text or a modest topology
// file would ever land.
constexpr std::uintmax_t kLargeAuxFileThreshold = 100ULL * 1024 * 1024;

bool isLargeAuxFile(std::uintmax_t size);

} // namespace streamer
