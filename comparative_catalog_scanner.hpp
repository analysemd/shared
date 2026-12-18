#pragma once

#include <filesystem>

namespace streamer {

// Rescans Receiver/src/analysis/comparative_runtime/*/catalog.py from
// disk and, if the result is well-formed, installs it via
// setComparativeAnalysisTypesOverride. The comparative-catalog sibling
// of common/analysis_catalog_scanner.hpp's reloadAnalysisCatalogFromDisk;
// see that file's own comment for the linking boundary (Receiver/Web
// only) and why. Called alongside reloadAnalysisCatalogFromDisk at the
// same two points (Receiver/Web startup, and the same SIGHUP handler
// `user_admin reload-catalog` triggers), with the same failure handling:
// throws on a failure before the first-ever successful scan, logs and
// keeps the previous table afterward.
void reloadComparativeAnalysisCatalogFromDisk();

// The same, scanning `comparativeRuntimeDir` instead of the compiled-in
// default; exists separately so a test can point it at a throwaway
// directory of synthetic catalog.py files instead of the real one.
void reloadComparativeAnalysisCatalogFromDisk(const std::filesystem::path& comparativeRuntimeDir);

} // namespace streamer
