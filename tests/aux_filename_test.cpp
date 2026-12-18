#include "aux_filename.hpp"

#include <gtest/gtest.h>

namespace streamer {
namespace {

TEST(AuxFilenameTest, RejectsPathTraversalAndSeparators) {
    EXPECT_FALSE(isValidAuxFilename(""));
    EXPECT_FALSE(isValidAuxFilename("."));
    EXPECT_FALSE(isValidAuxFilename(".."));
    EXPECT_FALSE(isValidAuxFilename(".hidden"));
    EXPECT_FALSE(isValidAuxFilename("a/b.tpr"));
    EXPECT_FALSE(isValidAuxFilename("../escape.tpr"));
}

TEST(AuxFilenameTest, AcceptsPlainBasenames) {
    EXPECT_TRUE(isValidAuxFilename("analysis.json"));
    EXPECT_TRUE(isValidAuxFilename("topology.tpr"));
    EXPECT_TRUE(isValidAuxFilename("martini_v3.0.4.itp"));
}

TEST(AuxFileSizeTest, StructuralExtensionsGetTheLargeCeiling) {
    constexpr std::uintmax_t kTwoGiB = 2ULL * 1024 * 1024 * 1024;
    EXPECT_EQ(maxAuxFileBytesFor("topology.tpr"), kTwoGiB);
    EXPECT_EQ(maxAuxFileBytesFor("coords.gro"), kTwoGiB);
    EXPECT_EQ(maxAuxFileBytesFor("forcefield.itp"), kTwoGiB);
}

TEST(AuxFileSizeTest, OtherExtensionsGetTheSmallCeiling) {
    constexpr std::uintmax_t kSixteenMiB = 16ULL * 1024 * 1024;
    EXPECT_EQ(maxAuxFileBytesFor("analysis.json"), kSixteenMiB);
    EXPECT_EQ(maxAuxFileBytesFor("run.mdp"), kSixteenMiB);
    EXPECT_EQ(maxAuxFileBytesFor("no_extension"), kSixteenMiB);
}

TEST(AuxFileSizeTest, AcceptsAFileThatWasPreviouslyRejected) {
    // A real 600MB .tpr exceeded the old 512MB cap; confirms the new
    // ceiling actually covers it.
    constexpr std::uintmax_t k600MiB = 600ULL * 1024 * 1024;
    EXPECT_TRUE(isValidAuxFileSize("topology.tpr", k600MiB));
}

TEST(AuxFileSizeTest, RejectsAFileOverTheCeilingForItsExtension) {
    constexpr std::uintmax_t kJustOverTwoGiB = 2ULL * 1024 * 1024 * 1024 + 1;
    EXPECT_FALSE(isValidAuxFileSize("topology.tpr", kJustOverTwoGiB));

    constexpr std::uintmax_t kJustOverSixteenMiB = 16ULL * 1024 * 1024 + 1;
    EXPECT_FALSE(isValidAuxFileSize("analysis.json", kJustOverSixteenMiB));
}

} // namespace
} // namespace streamer
