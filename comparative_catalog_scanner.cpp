#include "comparative_catalog_scanner.hpp"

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

#include "comparative_catalog.hpp"

#ifndef STREAMER_CATALOG_SCAN_PYTHON
#error "STREAMER_CATALOG_SCAN_PYTHON must be defined; see common/CMakeLists.txt"
#endif
#ifndef STREAMER_COMPARATIVE_CATALOG_SCAN_SCRIPT
#error "STREAMER_COMPARATIVE_CATALOG_SCAN_SCRIPT must be defined; see common/CMakeLists.txt"
#endif
#ifndef STREAMER_COMPARATIVE_RUNTIME_DIR
#error "STREAMER_COMPARATIVE_RUNTIME_DIR must be defined; see common/CMakeLists.txt"
#endif

namespace streamer {
namespace {

namespace bp = boost::process::v2;
namespace asio = boost::asio;

// Same shape as analysis_catalog_scanner.cpp's own runScanScript, for
// generate_comparative_catalog.py instead.
std::string runScanScript(const std::filesystem::path& comparativeRuntimeDir) {
    asio::io_context ioContext;
    asio::readable_pipe stdoutPipe(ioContext);
    asio::readable_pipe stderrPipe(ioContext);
    bp::process process(ioContext, STREAMER_CATALOG_SCAN_PYTHON,
                         {STREAMER_COMPARATIVE_CATALOG_SCAN_SCRIPT, comparativeRuntimeDir.string(), "--json"},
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
        message << "generate_comparative_catalog.py --json (" << comparativeRuntimeDir.string()
                << ") exited with code " << exitCode;
        if (!stderrContent.empty()) {
            message << ": " << stderrContent;
        }
        throw std::runtime_error(message.str());
    }
    return stdoutContent;
}

std::vector<ComparativeAnalysisTypeSpec> parseAndValidate(const std::string& json) {
    std::vector<ComparativeAnalysisTypeSpec> table =
        nlohmann::json::parse(json).get<std::vector<ComparativeAnalysisTypeSpec>>();
    validateComparativeCatalogTable(table);
    return table;
}

bool& everSucceeded() {
    static bool succeeded = false;
    return succeeded;
}

} // namespace

void reloadComparativeAnalysisCatalogFromDisk() {
    reloadComparativeAnalysisCatalogFromDisk(STREAMER_COMPARATIVE_RUNTIME_DIR);
}

void reloadComparativeAnalysisCatalogFromDisk(const std::filesystem::path& comparativeRuntimeDir) {
    std::vector<ComparativeAnalysisTypeSpec> table;
    try {
        table = parseAndValidate(runScanScript(comparativeRuntimeDir));
    } catch (const std::exception& error) {
        // Same before-first-success-throws, after-first-success-logs-
        // and-keeps-serving split as analysis_catalog_scanner.cpp's own
        // reloadAnalysisCatalogFromDisk; see its comment for why.
        if (!everSucceeded()) {
            throw;
        }
        std::cerr << "comparative analysis catalog reload failed, keeping the previous catalog: " << error.what()
                  << "\n";
        return;
    }
    setComparativeAnalysisTypesOverride(std::move(table));
    everSucceeded() = true;
}

} // namespace streamer
