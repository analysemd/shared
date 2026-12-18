#include "analysis_result_files.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include <gtest/gtest.h>

namespace streamer {
namespace {

// Merged from several tests that each checked one analysis type's own
// exact resultFilesFor() list. Each row is still a real, distinct
// production fact; a new analysis type extends this table instead of
// adding another copy-pasted test.
TEST(AnalysisResultFilesTest, ResultFilesForMatchesEachAnalysisTypesOwnExactList) {
    struct Case {
        const char* id;
        std::vector<std::string> expected;
    };
    const std::vector<Case> cases = {
        {"rmsd", {"results.csv"}},
        {"radius_of_gyration", {"results.csv"}},
        {"some_future_analysis", {"results.csv"}},
        {"free_energy_landscape", {"results.csv", "landscape.json"}},
        {"rmsf", {"results.csv", "plot.png"}},
        // sasa also declares a per-residue breakdown alongside its
        // existing per-atom results.csv (see sasa.py's own
        // _write_per_residue_results).
        {"sasa", {"results.csv", "results_per_residue.csv", "plot.png"}},
        {"hydrogen_bonds", {"results.csv", "hbond_pairs.csv"}},
        {"redgewise_rave", {"rave.png", "rave.tsv"}},
        {"redgewise_neighbors", {"neighbors.png", "neighbors.tsv"}},
        {"redgewise_shortest_path", {"shortest_path.png", "shortest_path.tsv"}},
    };
    for (const Case& c : cases) {
        SCOPED_TRACE(c.id);
        EXPECT_EQ(resultFilesFor(c.id), c.expected);
    }
}

// Merged from several tests that each checked one FinalView analysis
// type's own fixed file set via "contains every expected name, and
// never results.csv" rather than exact-list equality (these result
// lists can carry a dynamic per-species/per-method suffix that an exact
// list would need to enumerate in full).
TEST(AnalysisResultFilesTest, ResultFilesForContainsEveryFixedFileAndNeverResultsCsv) {
    struct Case {
        const char* id;
        std::vector<std::string> expectedContains;
    };
    const std::vector<Case> cases = {
        {"distance_network_residue", {"vertices.parquet", "vertex_members.parquet", "edges.parquet", "metadata.json"}},
        {"ohm_network", {"vertices.parquet", "vertex_members.parquet", "edges.parquet", "metadata.json"}},
        {"redgewise_build", {"vertices.parquet", "vertex_members.parquet", "edges.parquet", "metadata.json"}},
        {"calm_full", {"Amn.npy", "qmn.npy", "dimensions.npy", "Z_fitted.npy", "thickness.npy", "mean_curvature.npy",
                        "gaussian_curvature.npy", "principal_curvatures.npy", "principal_dirs.npy",
                        "regularized.npy", "mean.png", "gaussian.png", "principal.png", "thickness.png",
                        "radial.png"}},
        {"calm_lipids",
         {"lipid_species.txt", "rotated.npy", "area_per_lipid.csv", "curvature_preference.csv", "lipids.png"}},
    };
    for (const Case& c : cases) {
        SCOPED_TRACE(c.id);
        std::vector<std::string> files = resultFilesFor(c.id);
        EXPECT_EQ(std::find(files.begin(), files.end(), "results.csv"), files.end());
        for (const std::string& expected : c.expectedContains) {
            EXPECT_NE(std::find(files.begin(), files.end(), expected), files.end()) << expected;
        }
    }
}

} // namespace
} // namespace streamer
