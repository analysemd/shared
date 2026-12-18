#pragma once

#include <string>
#include <vector>

namespace streamer {

// Which files, if present in a run's directory, make up that analysis
// type's downloadable "results": what the Web frontend's "Download
// results" button bundles into a zip (see Web/src/download_all.hpp's
// handleDownloadRunResults). A small static declaration per analysis
// type, not a SQL registry: ANALYSIS_ENVELOPE_DESIGN.md's run_files
// table is for FinalView's arbitrary/pluggable Python-subprocess output,
// discovered at runtime; every analysis today is LiveView, with a
// small, known-in-advance set of files, so a plain lookup is enough.
// Lives in common/ (not Receiver/src/analysis/) because Web needs it
// too, and Web doesn't link the analysis framework itself (Eigen, the
// Python subprocess machinery, ...) just to know a handful of
// filenames.
//
// Usually just {"results.csv"}; the zip wrapper is what lets a future
// analysis declare more than one file (e.g. a rendered plot alongside
// its CSV) without the frontend or the download route needing to change.
// A filename this lists but that doesn't exist yet (a still-running or
// partially-failed run) is silently skipped by the caller, not an error.
std::vector<std::string> resultFilesFor(const std::string& analysisType);

} // namespace streamer
