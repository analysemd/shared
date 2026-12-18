#include "analysis_catalog_scanner.hpp"

#include <fstream>
#include <stdexcept>
#include <string>

#include <gtest/gtest.h>

#include "analysis_catalog.hpp"

namespace streamer {
namespace {

void writeCatalogPy(const std::filesystem::path& dir, const std::string& contents) {
    std::filesystem::create_directories(dir);
    std::ofstream(dir / "catalog.py") << contents;
}

std::string minimalCatalog(const std::string& id) {
    return "CATALOG = {\"id\": \"" + id + "\", \"display_name\": \"" + id + "\", \"params\": []}\n";
}

class AnalysisCatalogScannerTest : public ::testing::Test {
protected:
    void SetUp() override {
        dir_ = std::filesystem::temp_directory_path() / "streamer_analysis_catalog_scanner_test";
        std::filesystem::remove_all(dir_);
        std::filesystem::create_directories(dir_);
    }
    void TearDown() override { std::filesystem::remove_all(dir_); }

    std::filesystem::path dir_;
};

TEST_F(AnalysisCatalogScannerTest, PicksUpARealCatalogPyFromTheDirectory) {
    writeCatalogPy(dir_ / "my_analysis", minimalCatalog("my_analysis"));
    reloadAnalysisCatalogFromDisk(dir_);
    EXPECT_NE(findAnalysisType("my_analysis"), nullptr);
}

TEST_F(AnalysisCatalogScannerTest, ExcludesADirectoryLiterallyNamedTemplate) {
    writeCatalogPy(dir_ / "template", minimalCatalog("should_never_appear"));
    reloadAnalysisCatalogFromDisk(dir_);
    EXPECT_EQ(findAnalysisType("should_never_appear"), nullptr);
}

TEST_F(AnalysisCatalogScannerTest, ADuplicateIdAgainstAHandWrittenTypeIsRejected) {
    writeCatalogPy(dir_ / "my_analysis", minimalCatalog("my_analysis"));
    reloadAnalysisCatalogFromDisk(dir_);
    ASSERT_NE(findAnalysisType("my_analysis"), nullptr);

    writeCatalogPy(dir_ / "my_analysis", minimalCatalog("rmsd")); // collides with the hand-written "rmsd"
    reloadAnalysisCatalogFromDisk(dir_); // logs and keeps the previous catalog; must not throw or crash
    EXPECT_NE(findAnalysisType("my_analysis"), nullptr) << "a rejected rescan must not drop the previous one";
}

// A scan that fails before any scan in this process has ever succeeded
// throws instead of logging and continuing (see
// reloadAnalysisCatalogFromDisk's own header comment). Not covered by
// its own test case here: "no scan has ever succeeded in this process"
// is true for at most one caller per process, but every test case in
// this file shares one process and runs after ADuplicateIdAgainstA...
// above has already forced a successful scan, so none of them can
// observe that state.

TEST_F(AnalysisCatalogScannerTest, AMissingPythonRuntimeDirectoryBehavesLikeAnEmptyOne) {
    std::filesystem::remove_all(dir_);
    reloadAnalysisCatalogFromDisk(dir_);
    // Every hand-written type is still there; nothing generated was added.
    EXPECT_NE(findAnalysisType("rmsd"), nullptr);
    EXPECT_EQ(findAnalysisType("my_analysis"), nullptr);
}

} // namespace
} // namespace streamer
