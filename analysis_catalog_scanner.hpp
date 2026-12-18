#pragma once

#include <filesystem>

namespace streamer {

// Rescans Receiver/src/analysis/python_runtime/*/catalog.py from disk
// and, if the result is well-formed, installs it via
// setGeneratedAnalysisTypesOverride. This is the live-reload half of
// the catalog; see common/analysis_catalog.hpp's own comment on that
// setter. The generate_analysis_catalog.py --json invocation and JSON
// parse live in this file's own .cpp.
//
// Linked only by Receiver and Web (see their own CMakeLists.txt), never
// by Sender/SenderGui: Sender's own machine may not have Python3 at
// runtime, and rescanning its own local checkout would be the wrong
// source of truth for what a remote Receiver actually supports anyway.
// SenderGui already has its own, correct mechanism for that:
// catalog_provider.hpp's runtime override, fetched from the real
// Receiver it's talking to.
//
// Called at two points only, both explicit, never from a request
// handler or negotiation path:
//   1. Once at Receiver/Web startup, before accepting any connections.
//      A failure here throws (see implementation), matching
//      validateCatalog()'s existing startup strictness: a broken
//      catalog.py should be caught immediately and loudly while
//      nothing is serving yet.
//   2. From a SIGHUP handler (see main.cpp in both Receiver and Web),
//      triggered by `user_admin reload-catalog`. A failure here is
//      logged and the previous, still-good catalog keeps serving. An
//      already-running server must not go down over a catalog.py
//      someone is mid-editing.
void reloadAnalysisCatalogFromDisk();

// The same, scanning `pythonRuntimeDir` instead of the compiled-in
// default; reloadAnalysisCatalogFromDisk() above is just this called
// with that default. Exists separately so
// common/tests/analysis_catalog_scanner_test.cpp can point it at a
// throwaway directory of synthetic catalog.py files instead of the
// real one.
void reloadAnalysisCatalogFromDisk(const std::filesystem::path& pythonRuntimeDir);

} // namespace streamer
