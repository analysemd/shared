#include "comparative_catalog_scanner.hpp"

#include <fstream>
#include <string>

#include <gtest/gtest.h>

#include "comparative_catalog.hpp"

namespace streamer {
namespace {

void writeCatalogPy(const std::filesystem::path& dir, const std::string& contents) {
    std::filesystem::create_directories(dir);
    std::ofstream(dir / "catalog.py") << contents;
}

std::string minimalComparativeCatalog(const std::string& id) {
    return "CATALOG = {\"id\": \"" + id + "\", \"display_name\": \"" + id + "\"}\n";
}

class ComparativeCatalogScannerTest : public ::testing::Test {
protected:
    void SetUp() override {
        dir_ = std::filesystem::temp_directory_path() / "streamer_comparative_catalog_scanner_test";
        std::filesystem::remove_all(dir_);
        std::filesystem::create_directories(dir_);
    }
    void TearDown() override { std::filesystem::remove_all(dir_); }

    std::filesystem::path dir_;
};

TEST_F(ComparativeCatalogScannerTest, PicksUpARealComparativeCatalogPyFromTheDirectory) {
    writeCatalogPy(dir_ / "my_measure", minimalComparativeCatalog("my_measure"));
    reloadComparativeAnalysisCatalogFromDisk(dir_);
    EXPECT_NE(findComparativeAnalysisType("my_measure"), nullptr);
}

TEST_F(ComparativeCatalogScannerTest, ExcludesADirectoryLiterallyNamedTemplate) {
    writeCatalogPy(dir_ / "template", minimalComparativeCatalog("should_never_appear"));
    reloadComparativeAnalysisCatalogFromDisk(dir_);
    EXPECT_EQ(findComparativeAnalysisType("should_never_appear"), nullptr);
}

TEST_F(ComparativeCatalogScannerTest, ADuplicateIdAcrossTwoDirectoriesIsRejected) {
    writeCatalogPy(dir_ / "my_measure", minimalComparativeCatalog("my_measure"));
    reloadComparativeAnalysisCatalogFromDisk(dir_);
    ASSERT_NE(findComparativeAnalysisType("my_measure"), nullptr);

    // A second directory declaring the same id as an existing one.
    // Unlike the ordinary catalog (which always has hand-written entries
    // to collide against), there's nothing hand-written here, so this
    // collision has to be between two scanned directories instead.
    writeCatalogPy(dir_ / "my_measure_again", minimalComparativeCatalog("my_measure"));
    reloadComparativeAnalysisCatalogFromDisk(dir_); // logs and keeps the previous catalog; must not throw or crash
    EXPECT_NE(findComparativeAnalysisType("my_measure"), nullptr)
        << "a rejected rescan must not drop the previous one";
}

// A scan that fails before any scan in this process has ever succeeded
// throws instead of logging and continuing (see
// reloadComparativeAnalysisCatalogFromDisk's own header comment, mirroring
// reloadAnalysisCatalogFromDisk's). Not covered by its own test case
// here, for the same reason analysis_catalog_scanner_test.cpp's own
// comment gives: every test in this file shares one process and runs
// after PicksUpARealComparativeCatalogPyFromTheDirectory above has
// already forced a successful scan, so none of them can observe that
// state.

TEST_F(ComparativeCatalogScannerTest, AMissingComparativeRuntimeDirectoryBehavesLikeAnEmptyOne) {
    writeCatalogPy(dir_ / "my_measure", minimalComparativeCatalog("my_measure"));
    reloadComparativeAnalysisCatalogFromDisk(dir_); // forces a success first, same reasoning as above
    ASSERT_NE(findComparativeAnalysisType("my_measure"), nullptr);

    std::filesystem::remove_all(dir_);
    reloadComparativeAnalysisCatalogFromDisk(dir_);
    EXPECT_EQ(findComparativeAnalysisType("my_measure"), nullptr)
        << "a missing directory scans as empty, replacing whatever was there before";
}

} // namespace
} // namespace streamer
