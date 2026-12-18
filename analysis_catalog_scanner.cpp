#include "analysis_catalog_scanner.hpp"

#include <filesystem>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <boost/asio/io_context.hpp>
#include <boost/asio/read.hpp>
#include <boost/asio/readable_pipe.hpp>
#include <boost/process/v2/process.hpp>
#include <boost/process/v2/stdio.hpp>
#include <nlohmann/json.hpp>

#include "analysis_catalog.hpp"

#ifndef STREAMER_CATALOG_SCAN_PYTHON
#error "STREAMER_CATALOG_SCAN_PYTHON must be defined; see common/CMakeLists.txt"
#endif
#ifndef STREAMER_CATALOG_SCAN_SCRIPT
#error "STREAMER_CATALOG_SCAN_SCRIPT must be defined; see common/CMakeLists.txt"
#endif
#ifndef STREAMER_PYTHON_RUNTIME_DIR
#error "STREAMER_PYTHON_RUNTIME_DIR must be defined; see common/CMakeLists.txt"
#endif

namespace streamer {
namespace {

namespace bp = boost::process::v2;
namespace asio = boost::asio;

// Runs `generate_analysis_catalog.py <pythonRuntimeDir> --json` and
// returns its stdout, or throws with its stderr folded into the message
// on a nonzero exit. The script already gives a specific, actionable
// message for every validation failure it catches itself (see
// loadCatalogDict/mergedAnalysisType there), so there's nothing to add
// here beyond surfacing it.
std::string runScanScript(const std::filesystem::path& pythonRuntimeDir) {
    asio::io_context ioContext;
    asio::readable_pipe stdoutPipe(ioContext);
    asio::readable_pipe stderrPipe(ioContext);
    bp::process process(ioContext, STREAMER_CATALOG_SCAN_PYTHON,
                         {STREAMER_CATALOG_SCAN_SCRIPT, pythonRuntimeDir.string(), "--json"},
                         bp::process_stdio{nullptr, stdoutPipe, stderrPipe});

    std::string stdoutContent;
    std::string stderrContent;
    boost::system::error_code outError;
    boost::system::error_code errError;
    asio::read(stdoutPipe, asio::dynamic_buffer(stdoutContent), outError);
    asio::read(stderrPipe, asio::dynamic_buffer(stderrContent), errError);
    int exitCode = process.wait();

    if (exitCode != 0) {
        std::ostringstream message;
        message << "generate_analysis_catalog.py --json (" << pythonRuntimeDir.string() << ") exited with code "
                << exitCode;
        if (!stderrContent.empty()) {
            message << ": " << stderrContent;
        }
        throw std::runtime_error(message.str());
    }
    return stdoutContent;
}

// Parses `json` and checks it, combined with the hand-written entries,
// against validateCatalogTable. This is the same check the live
// catalog gets at startup, run here against a candidate before it's
// ever installed.
std::vector<AnalysisTypeSpec> parseAndValidate(const std::string& json) {
    std::vector<AnalysisTypeSpec> generated = nlohmann::json::parse(json).get<std::vector<AnalysisTypeSpec>>();
    validateCatalogTable(combinedWithHandWrittenAnalysisTypes(generated));
    return generated;
}

bool& everSucceeded() {
    static bool succeeded = false;
    return succeeded;
}

} // namespace

void reloadAnalysisCatalogFromDisk() { reloadAnalysisCatalogFromDisk(STREAMER_PYTHON_RUNTIME_DIR); }

void reloadAnalysisCatalogFromDisk(const std::filesystem::path& pythonRuntimeDir) {
    std::vector<AnalysisTypeSpec> generated;
    try {
        generated = parseAndValidate(runScanScript(pythonRuntimeDir));
    } catch (const std::exception& error) {
        // Before the first-ever successful scan (always still inside
        // Receiver/Web's own startup, before anything is being served),
        // propagate: a broken catalog.py should be caught immediately
        // and loudly, the same way validateCatalog() already refuses to
        // let the Receiver start on a bad catalog. After that first
        // success, a later rescan (from the SIGHUP handler; see this
        // file's own header comment) that fails must not take an
        // already-running server down over a catalog.py someone is
        // mid-editing. Log it and keep serving whatever was already
        // active.
        if (!everSucceeded()) {
            throw;
        }
        std::cerr << "analysis catalog reload failed, keeping the previous catalog: " << error.what() << "\n";
        return;
    }
    setGeneratedAnalysisTypesOverride(std::move(generated));
    everSucceeded() = true;
}

} // namespace streamer
