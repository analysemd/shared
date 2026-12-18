#include "analysis_result_files.hpp"

#include "analysis_catalog.hpp"

namespace streamer {

// Delegates to the catalog's own AnalysisTypeSpec::resultFiles. An
// unregistered analysis type gets the same default every entry's own
// resultFiles field defaults to ({"results.csv"}).
std::vector<std::string> resultFilesFor(const std::string& analysisType) {
    const AnalysisTypeSpec* spec = findAnalysisType(analysisType);
    return spec ? spec->resultFiles : std::vector<std::string>{"results.csv"};
}

} // namespace streamer
