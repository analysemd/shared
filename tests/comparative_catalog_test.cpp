#include "comparative_catalog.hpp"

#include <stdexcept>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

namespace streamer {
namespace {

ComparativeAnalysisTypeSpec makeSpec(const std::string& id) {
    ComparativeAnalysisTypeSpec spec;
    spec.id = id;
    spec.displayName = id;
    return spec;
}

TEST(ComparativeCatalogTest, KnownTypesStartsEmptyUntilAnOverrideIsSet) {
    setComparativeAnalysisTypesOverride({});
    EXPECT_TRUE(knownComparativeAnalysisTypes().empty());
    EXPECT_EQ(findComparativeAnalysisType("anything"), nullptr);
}

TEST(ComparativeCatalogTest, SetOverrideReplacesTheLiveTableEntirely) {
    setComparativeAnalysisTypesOverride({makeSpec("frechet_distance")});
    EXPECT_NE(findComparativeAnalysisType("frechet_distance"), nullptr);

    setComparativeAnalysisTypesOverride({makeSpec("wasserstein_distance")});
    EXPECT_EQ(findComparativeAnalysisType("frechet_distance"), nullptr)
        << "the previous override's entries must not linger after a new one replaces it";
    EXPECT_NE(findComparativeAnalysisType("wasserstein_distance"), nullptr);
}

TEST(ComparativeCatalogTest, FindReturnsNullptrForAnUnregisteredId) {
    setComparativeAnalysisTypesOverride({makeSpec("frechet_distance")});
    EXPECT_EQ(findComparativeAnalysisType("not_a_real_measure"), nullptr);
}

TEST(ComparativeCatalogTest, ValidateRejectsADuplicateId) {
    std::vector<ComparativeAnalysisTypeSpec> table = {makeSpec("frechet_distance"), makeSpec("frechet_distance")};
    EXPECT_THROW(validateComparativeCatalogTable(table), std::logic_error);
}

TEST(ComparativeCatalogTest, ValidateAcceptsDistinctIds) {
    std::vector<ComparativeAnalysisTypeSpec> table = {makeSpec("frechet_distance"), makeSpec("wasserstein_distance")};
    EXPECT_NO_THROW(validateComparativeCatalogTable(table));
}

TEST(ComparativeCatalogTest, RoundTripsThroughJsonFieldForField) {
    ComparativeAnalysisTypeSpec spec;
    spec.id = "kl_divergence";
    spec.displayName = "KL divergence";
    spec.category = "Simbols";
    spec.resultFiles = {"results.csv", "plot.png"};
    spec.ownVersion = 3;
    spec.description = "Per-residue KL divergence.";

    nlohmann::json json = spec;
    ComparativeAnalysisTypeSpec roundTripped = json.get<ComparativeAnalysisTypeSpec>();

    EXPECT_EQ(roundTripped.id, spec.id);
    EXPECT_EQ(roundTripped.displayName, spec.displayName);
    EXPECT_EQ(roundTripped.category, spec.category);
    EXPECT_EQ(roundTripped.resultFiles, spec.resultFiles);
    EXPECT_EQ(roundTripped.ownVersion, spec.ownVersion);
    EXPECT_EQ(roundTripped.description, spec.description);
}

TEST(ComparativeCatalogTest, FromJsonFillsInDefaultsForOmittedKeys) {
    nlohmann::json json = {{"id", "frechet_distance"}, {"display_name", "Fréchet distance"}};
    ComparativeAnalysisTypeSpec spec = json.get<ComparativeAnalysisTypeSpec>();

    EXPECT_EQ(spec.category, "Standard");
    EXPECT_EQ(spec.resultFiles, (std::vector<std::string>{"results.csv", "plot.png"}));
    EXPECT_EQ(spec.ownVersion, 1);
    EXPECT_EQ(spec.description, "");
}

} // namespace
} // namespace streamer
