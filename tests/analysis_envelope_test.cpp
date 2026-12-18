#include "analysis_envelope.hpp"

#include <gtest/gtest.h>

namespace streamer {
namespace {

TEST(AnalysisEnvelopeTest, KnownBuiltInAnalysesAreLiveView) {
    EXPECT_EQ(envelopeKindFor("rmsd"), EnvelopeKind::LiveView);
    EXPECT_EQ(envelopeKindFor("radius_of_gyration"), EnvelopeKind::LiveView);
}

TEST(AnalysisEnvelopeTest, RmsfIsFinalView) {
    EXPECT_EQ(envelopeKindFor("rmsf"), EnvelopeKind::FinalView);
}

TEST(AnalysisEnvelopeTest, SasaIsFinalView) {
    // sasa.py writes its whole output (results.csv, plot.png) directly
    // into run_dir exactly like rmsf.py does, discoverable only via
    // registerFinalViewOutputFiles's directory scan (see main.cpp),
    // which only runs for a FinalView envelope kind. Any other envelope
    // kind would leave a completed SASA run's files unregistered in
    // run_files, so its result page would stay empty even though the
    // run itself succeeded and wrote output to disk.
    EXPECT_EQ(envelopeKindFor("sasa"), EnvelopeKind::FinalView);
}

TEST(AnalysisEnvelopeTest, CalmFullIsFinalView) {
    // Same reasoning as rmsf/sasa above: calm_full's whole output
    // (Amn/qmn plus the analysis methods run on them) only means anything
    // once the whole trajectory has been seen.
    EXPECT_EQ(envelopeKindFor("calm_full"), EnvelopeKind::FinalView);
}

TEST(AnalysisEnvelopeTest, CalmLipidsIsFinalView) {
    // Same reasoning as calm_full above: calm_lipids' whole output
    // (per-species composition/area/curvature-preference, averaged over
    // the trajectory) only means anything once the whole run is done.
    EXPECT_EQ(envelopeKindFor("calm_lipids"), EnvelopeKind::FinalView);
}

TEST(AnalysisEnvelopeTest, RedgewiseBuildAndItsThreePlotTypesAreAllFinalView) {
    // redgewise_build's own whole output (the built network) only means
    // anything once the whole trajectory has been seen, same reasoning
    // as calm_full/calm_lipids above. Its three plot types
    // (redgewise_rave/redgewise_neighbors/redgewise_shortest_path) are
    // post-completion dependents: they never stream per-frame results
    // either (see isPostCompletionDependent), just write image/table
    // files once, so they need the same FinalView treatment.
    for (const char* id :
         {"redgewise_build", "redgewise_rave", "redgewise_neighbors", "redgewise_shortest_path"}) {
        EXPECT_EQ(envelopeKindFor(id), EnvelopeKind::FinalView) << id;
    }
}

TEST(AnalysisEnvelopeTest, UnknownAnalysisTypeDefaultsToLiveView) {
    EXPECT_EQ(envelopeKindFor("some_future_analysis"), EnvelopeKind::LiveView);
}

} // namespace
} // namespace streamer
