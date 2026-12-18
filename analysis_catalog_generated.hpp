#pragma once

#include <vector>

#include "analysis_catalog.hpp"

namespace streamer {

// Defined in the build-generated analysis_catalog_generated.cpp (see
// common/generate_analysis_catalog.py, which reads every
// Receiver/src/analysis/python_runtime/<id>/catalog.py). Not part of the
// public catalog API; only knownAnalysisTypes() consumes it directly,
// concatenating it with analysis_catalog.cpp's own hand-written entries
// for the analyses that aren't a python_runtime/ directory
// (radius_of_gyration, rmsd, free_energy_landscape).
const std::vector<AnalysisTypeSpec>& generatedAnalysisTypeTable();

} // namespace streamer
