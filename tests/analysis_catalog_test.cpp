#include "analysis_catalog.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <vector>

#include <gtest/gtest.h>

namespace streamer {
namespace {

// Merged from several near-identical per-analysis-type tests (one type,
// one assertion, copy-pasted per type) into one table: each row is
// still a real, distinct production rule, just no longer its own named
// test. A new analysis type extends this table instead of adding
// another copy-pasted test.
TEST(AnalysisCatalogTest, RequiredFileRolesForMatchesEachAnalysisTypesOwnRule) {
    struct Case {
        const char* id;
        nlohmann::json params;
        std::vector<std::string> expectedRoles;
    };
    const std::vector<Case> cases = {
        {"rmsd", nlohmann::json::object(), {}},
        {"rmsd", {{"selection", "name CA"}}, {"topology"}},
        {"radius_of_gyration", nlohmann::json::object(), {}},
        {"radius_of_gyration", {{"selection", "resid 1 to 10"}}, {"topology"}},
        {"rmsf", nlohmann::json::object(), {"topology"}},
        {"rmsf", {{"selection", "name BB"}}, {"topology"}},
        {"sasa", nlohmann::json::object(), {"topology", "force_field_topology"}},
        {"sasa", {{"selection", "name CA"}}, {"topology", "force_field_topology"}},
        {"redgewise_build", nlohmann::json::object(), {"topology", "force_field_topology", "mdp"}},
        {"calm_lipids", {{"selection", "name PO4"}, {"lipids", "POPC"}}, {"topology"}},
        {"calm_full", {{"selection", "name PO4"}}, {"topology"}},
        {"free_energy_landscape", nlohmann::json::object(), {}},
        {"redgewise_rave", nlohmann::json::object(), {}},
        {"redgewise_neighbors", nlohmann::json::object(), {}},
        {"redgewise_shortest_path", nlohmann::json::object(), {}},
    };
    for (const Case& c : cases) {
        SCOPED_TRACE(c.id);
        EXPECT_EQ(requiredFileRolesFor(c.id, c.params), c.expectedRoles);
    }
}

TEST(AnalysisCatalogTest, AnExplicitEmptySelectionBehavesLikeNoSelectionAtAll) {
    // The exact case SenderGui's "always send a full params object"
    // convention hits on every single request; must not be treated as
    // "a selection was requested".
    nlohmann::json params = {{"selection", ""}};
    EXPECT_TRUE(requiredFileRolesFor("rmsd", params).empty());
}

TEST(AnalysisCatalogTest, FreeEnergyLandscapeNeedsNoFileOfItsOwn) {
    EXPECT_TRUE(requiredFileRolesFor("free_energy_landscape", nlohmann::json::object()).empty());
}

TEST(AnalysisCatalogTest, UnknownAnalysisTypeRequiresNothing) {
    EXPECT_TRUE(requiredFileRolesFor("some_future_analysis", nlohmann::json::object()).empty());
}

TEST(AnalysisCatalogTest, NormalizeParamsDropsAnExplicitDefaultSelection) {
    nlohmann::json params = {{"selection", ""}};
    EXPECT_EQ(normalizeParams("rmsd", params), nlohmann::json::object());
}

// Merged from four tests that each fed normalizeParams one scenario
// that must come back unchanged (a non-default value, an already-empty
// object, an unknown type, another analysis type's own edited fields).
TEST(AnalysisCatalogTest, NormalizeParamsLeavesNonDefaultOrAlreadyNormalizedParamsUnchanged) {
    struct Case {
        const char* description;
        const char* id;
        nlohmann::json params;
    };
    const std::vector<Case> cases = {
        {"a non-default selection", "rmsd", {{"selection", "name CA"}}},
        {"an already-empty object", "rmsd", nlohmann::json::object()},
        {"an unknown analysis type", "some_future_analysis", {{"anything", "at all"}}},
        {"sasa's own edited fields", "sasa", {{"radius", "0.2"}, {"normalize", "true"}}},
    };
    for (const Case& c : cases) {
        SCOPED_TRACE(c.description);
        EXPECT_EQ(normalizeParams(c.id, c.params), c.params);
    }
}

TEST(AnalysisCatalogTest, NormalizeParamsNeverStripsFreeEnergyLandscapesXAndYEvenAtTheirDefaults) {
    // x/y are structurally required, not an optional toggle: dropping
    // them would break effective_version's dependency tracking, which
    // needs to see them regardless of whether they happen to equal their
    // default.
    nlohmann::json params = {{"x", "radius_of_gyration"}, {"y", "rmsd"}};
    EXPECT_EQ(normalizeParams("free_energy_landscape", params), params);
}

TEST(AnalysisCatalogTest, FindFileRoleReturnsTheTopologyRoleWithTprPreferredFirst) {
    const FileRoleSpec* role = findFileRole("topology");
    ASSERT_NE(role, nullptr);
    ASSERT_FALSE(role->acceptedExtensions.empty());
    EXPECT_EQ(role->acceptedExtensions.front(), ".tpr");
}

TEST(AnalysisCatalogTest, FindFileRoleTopologyAcceptsPsfForNamdCharmmTrajectories) {
    const FileRoleSpec* role = findFileRole("topology");
    ASSERT_NE(role, nullptr);
    EXPECT_NE(std::find(role->acceptedExtensions.begin(), role->acceptedExtensions.end(), ".psf"),
              role->acceptedExtensions.end());
}

TEST(AnalysisCatalogTest, KnownAnalysisTypesIncludesEveryRealAnalysis) {
    for (const char* id : {"rmsd", "radius_of_gyration", "rmsf", "free_energy_landscape", "sasa", "calm_full",
                            "calm_lipids", "redgewise_build", "redgewise_rave", "redgewise_neighbors",
                            "redgewise_shortest_path"}) {
        EXPECT_NE(findAnalysisType(id), nullptr) << id;
    }
}

TEST(AnalysisCatalogTest, NormalizeParamsDropsSasasUneditedRadiusAndNormalizeFields) {
    // The exact case SenderGui's "always send every declared param"
    // convention hits on every single SASA request; radius/normalize
    // left untouched by the user must normalize away just like an
    // unedited selection does, or a GUI-originated run and a hand
    // -written config's identical request would hash to different
    // analysis_runs rows.
    nlohmann::json params = {{"radius", "0.14"}, {"normalize", "false"}, {"normalize_table", "{}"}};
    EXPECT_EQ(normalizeParams("sasa", params), nlohmann::json::object());
}

TEST(AnalysisCatalogTest, SasaOffersForceFieldIncludesWithoutRequiringIt) {
    const AnalysisTypeSpec* spec = findAnalysisType("sasa");
    ASSERT_NE(spec, nullptr);
    EXPECT_EQ(spec->alwaysOfferedFileRoles, (std::vector<std::string>{"force_field_includes"}));

    // Never gated at negotiation time: the right count can only be
    // known by parsing the .top's own #include chain, at run time.
    std::vector<std::string> required = requiredFileRolesFor("sasa", nlohmann::json::object());
    EXPECT_EQ(std::find(required.begin(), required.end(), "force_field_includes"), required.end());
}

TEST(AnalysisCatalogTest, OtherAnalysisTypesOfferNoExtraFileRoles) {
    for (const char* id : {"rmsd", "radius_of_gyration", "rmsf", "free_energy_landscape", "redgewise_rave",
                            "redgewise_neighbors", "redgewise_shortest_path"}) {
        const AnalysisTypeSpec* spec = findAnalysisType(id);
        ASSERT_NE(spec, nullptr) << id;
        EXPECT_TRUE(spec->alwaysOfferedFileRoles.empty()) << id;
    }
}

TEST(AnalysisCatalogTest, MissingRequiredParamsIsEmptyForEveryOtherAnalysisType) {
    // None of the pre-existing analyses have any requiredNonDefault
    // params: every one of their own params has a meaningful "left at
    // default" interpretation (empty selection = every atom, etc.).
    for (const char* id : {"rmsd", "radius_of_gyration", "rmsf", "free_energy_landscape", "sasa", "redgewise_build",
                            "redgewise_rave", "redgewise_neighbors", "redgewise_shortest_path"}) {
        EXPECT_TRUE(missingRequiredParams(id, nlohmann::json::object()).empty()) << id;
    }
}

TEST(AnalysisCatalogTest, RedgewisePlotTypesAutoActivateRedgewiseBuild) {
    for (const char* id : {"redgewise_rave", "redgewise_neighbors", "redgewise_shortest_path"}) {
        const AnalysisTypeSpec* spec = findAnalysisType(id);
        ASSERT_NE(spec, nullptr) << id;
        EXPECT_EQ(spec->autoActivates, (std::vector<std::string>{"redgewise_build"})) << id;
    }
}

TEST(AnalysisCatalogTest, DependentSourceTypesForFreeEnergyLandscapeReadsXAndYFromItsOwnParams) {
    nlohmann::json params = {{"x", "radius_of_gyration"}, {"y", "rmsd"}};
    EXPECT_EQ(dependentSourceTypes("free_energy_landscape", params),
              (std::vector<std::string>{"radius_of_gyration", "rmsd"}));
}

TEST(AnalysisCatalogTest, DependentSourceTypesForRedgewisePlotTypesIsFixedToRedgewiseBuild) {
    // Unlike free_energy_landscape's own "x"/"y", this is never a
    // per-request choice: params is ignored entirely.
    for (const char* id : {"redgewise_rave", "redgewise_neighbors", "redgewise_shortest_path"}) {
        EXPECT_EQ(dependentSourceTypes(id, nlohmann::json::object()), (std::vector<std::string>{"redgewise_build"}))
            << id;
        EXPECT_EQ(dependentSourceTypes(id, nlohmann::json{{"unrelated", "value"}}),
                  (std::vector<std::string>{"redgewise_build"}))
            << id;
    }
}

TEST(AnalysisCatalogTest, IsPostCompletionDependentIsTrueOnlyForRedgewisesThreePlotTypes) {
    for (const char* id : {"redgewise_rave", "redgewise_neighbors", "redgewise_shortest_path"}) {
        EXPECT_TRUE(isPostCompletionDependent(id)) << id;
    }
    for (const char* id : {"rmsd", "radius_of_gyration", "rmsf", "sasa", "calm_full", "calm_lipids",
                            "redgewise_build", "free_energy_landscape"}) {
        EXPECT_FALSE(isPostCompletionDependent(id)) << id;
    }
}

TEST(AnalysisCatalogTest, NetworkAnalysesDeclareAllThreeNetworkBuildersAsFixedCandidates) {
    for (const char* id : {"network_shortest_path", "network_betweenness", "network_reach"}) {
        EXPECT_TRUE(isPostCompletionDependent(id)) << id;
        EXPECT_EQ(dependentSourceTypes(id, nlohmann::json::object()),
                  (std::vector<std::string>{"redgewise_build", "distance_network_residue", "ohm_network"}))
            << id;
    }
}

TEST(AnalysisCatalogTest, SourceTypeParamOverridesTheMultiCandidateListToExactlyOneResolvedSource) {
    // Set by ingest.cpp's own pre-pass expansion (see its own comment):
    // once a multi-candidate request has been resolved to one concrete
    // source, dependentSourceTypes must report exactly that one, not the
    // full candidate list, regardless of which of the three it was.
    for (const char* sourceType : {"redgewise_build", "distance_network_residue", "ohm_network"}) {
        nlohmann::json params = {{"_source_type", sourceType}};
        EXPECT_EQ(dependentSourceTypes("network_shortest_path", params), (std::vector<std::string>{sourceType}))
            << sourceType;
    }
}

TEST(AnalysisCatalogTest, DistanceNetworkResidueAndOhmNetworkAreNotThemselvesDependent) {
    // Both are ordinary (non-dependent) FinalView analyses in their own
    // right -- fixedDependsOn only ever describes what depends *on* them.
    for (const char* id : {"distance_network_residue", "ohm_network"}) {
        EXPECT_TRUE(dependentSourceTypes(id, nlohmann::json::object()).empty()) << id;
        EXPECT_FALSE(isPostCompletionDependent(id)) << id;
    }
}

TEST(AnalysisCatalogTest, CalmLipidsRequiresBothSelectionAndLipidsWithNoMeaningfulDefault) {
    std::vector<std::string> missing = missingRequiredParams("calm_lipids", nlohmann::json::object());
    EXPECT_NE(std::find(missing.begin(), missing.end(), "selection"), missing.end());
    EXPECT_NE(std::find(missing.begin(), missing.end(), "lipids"), missing.end());

    nlohmann::json onlySelection = {{"selection", "name PO4"}};
    EXPECT_EQ(missingRequiredParams("calm_lipids", onlySelection), (std::vector<std::string>{"lipids"}));

    nlohmann::json both = {{"selection", "name PO4"}, {"lipids", "POPC POPE"}};
    EXPECT_TRUE(missingRequiredParams("calm_lipids", both).empty());
}

TEST(AnalysisCatalogTest, CalmFullRequiresARealSelectionWithNoMeaningfulDefault) {
    EXPECT_EQ(missingRequiredParams("calm_full", nlohmann::json::object()),
              (std::vector<std::string>{"selection"}));
    EXPECT_EQ(missingRequiredParams("calm_full", nlohmann::json{{"selection", ""}}),
              (std::vector<std::string>{"selection"}));
    EXPECT_TRUE(missingRequiredParams("calm_full", nlohmann::json{{"selection", "name PO4"}}).empty());
}

// Merged from three tests that each checked one analysis type's own
// boolean params (and, for sasa, that everything else stayed Text).
TEST(AnalysisCatalogTest, BooleanParamsAreDeclaredAsBooleanAndEverythingElseAsText) {
    struct Case {
        const char* id;
        const char* param;
    };
    const std::vector<Case> cases = {
        {"calm_full", "regularization"},
        {"calm_full", "rotate"},
        {"calm_full", "remove_tmd"},
        {"sasa", "normalize"},
    };
    for (const Case& c : cases) {
        SCOPED_TRACE(std::string(c.id) + "." + c.param);
        const AnalysisTypeSpec* spec = findAnalysisType(c.id);
        ASSERT_NE(spec, nullptr);
        auto it = std::find_if(spec->params.begin(), spec->params.end(),
                                [&](const AnalysisParamSpec& p) { return p.name == c.param; });
        ASSERT_NE(it, spec->params.end());
        EXPECT_EQ(it->type, AnalysisParamType::Boolean);
    }

    const AnalysisTypeSpec* sasaSpec = findAnalysisType("sasa");
    ASSERT_NE(sasaSpec, nullptr);
    for (const AnalysisParamSpec& p : sasaSpec->params) {
        if (p.name == "normalize") {
            continue;
        }
        EXPECT_EQ(p.type, AnalysisParamType::Text) << p.name;
    }
}

// Each param's own emptyMeaning must describe what its empty default
// means; not every empty-default text param means "every atom" (CALM's
// non-selection params have their own distinct meanings).
TEST(AnalysisCatalogTest, CalmFullsAndCalmLipidsNonSelectionEmptyDefaultsAreNotEveryAtom) {
    for (const char* id : {"calm_full", "calm_lipids"}) {
        const AnalysisTypeSpec* spec = findAnalysisType(id);
        ASSERT_NE(spec, nullptr) << id;
        for (const char* paramName : {"lambda_x", "lambda_y", "center", "rotation_direction", "remove_tmd_selection"}) {
            auto it = std::find_if(spec->params.begin(), spec->params.end(),
                                    [&](const AnalysisParamSpec& p) { return p.name == paramName; });
            ASSERT_NE(it, spec->params.end()) << id << "." << paramName;
            EXPECT_TRUE(it->defaultValue.empty()) << id << "." << paramName;
            EXPECT_NE(it->emptyMeaning, "every atom") << id << "." << paramName;
        }
    }
}

// Round-trips every known analysis type and file role through JSON and
// back, field for field: the shape the Web catalog endpoint serves and
// `sender catalog`/SenderGui's runtime override deserialize.
TEST(AnalysisCatalogTest, EveryAnalysisTypeRoundTripsThroughJson) {
    for (const AnalysisTypeSpec& spec : knownAnalysisTypes()) {
        nlohmann::json json = spec;
        AnalysisTypeSpec roundTripped = json.get<AnalysisTypeSpec>();
        EXPECT_EQ(roundTripped.id, spec.id) << spec.id;
        EXPECT_EQ(roundTripped.displayName, spec.displayName) << spec.id;
        ASSERT_EQ(roundTripped.params.size(), spec.params.size()) << spec.id;
        for (std::size_t i = 0; i < spec.params.size(); ++i) {
            EXPECT_EQ(roundTripped.params[i].name, spec.params[i].name) << spec.id;
            EXPECT_EQ(roundTripped.params[i].defaultValue, spec.params[i].defaultValue) << spec.id;
            EXPECT_EQ(roundTripped.params[i].requiresFileRoleIfNonDefault,
                      spec.params[i].requiresFileRoleIfNonDefault)
                << spec.id;
            EXPECT_EQ(roundTripped.params[i].normalizeWhenDefault, spec.params[i].normalizeWhenDefault) << spec.id;
            EXPECT_EQ(roundTripped.params[i].type, spec.params[i].type) << spec.id;
            EXPECT_EQ(roundTripped.params[i].requiredNonDefault, spec.params[i].requiredNonDefault) << spec.id;
            EXPECT_EQ(roundTripped.params[i].emptyMeaning, spec.params[i].emptyMeaning) << spec.id;
        }
        EXPECT_EQ(roundTripped.alwaysRequiredFileRoles, spec.alwaysRequiredFileRoles) << spec.id;
        EXPECT_EQ(roundTripped.alwaysOfferedFileRoles, spec.alwaysOfferedFileRoles) << spec.id;
        EXPECT_EQ(roundTripped.autoActivates, spec.autoActivates) << spec.id;
        EXPECT_EQ(roundTripped.envelopeKind, spec.envelopeKind) << spec.id;
        EXPECT_EQ(roundTripped.resultFiles, spec.resultFiles) << spec.id;
        EXPECT_EQ(roundTripped.ownVersion, spec.ownVersion) << spec.id;
        EXPECT_EQ(roundTripped.fixedDependsOn, spec.fixedDependsOn) << spec.id;
        EXPECT_EQ(roundTripped.category, spec.category) << spec.id;
        EXPECT_EQ(roundTripped.crossStrideReuseSafe, spec.crossStrideReuseSafe) << spec.id;
    }
}

TEST(AnalysisCatalogTest, IsCrossStrideReuseSafeIsTrueOnlyForRmsdAndRadiusOfGyration) {
    for (const char* id : {"rmsd", "radius_of_gyration"}) {
        EXPECT_TRUE(isCrossStrideReuseSafe(id)) << id;
    }
    for (const char* id : {"free_energy_landscape", "rmsf", "sasa", "hydrogen_bonds", "calm_full", "calm_lipids",
                            "redgewise_build", "redgewise_rave", "network_shortest_path", "some_future_analysis"}) {
        EXPECT_FALSE(isCrossStrideReuseSafe(id)) << id;
    }
}

// calm_full/calm_lipids are the only FinalView types that checkpoint
// enough per-frame state to resume correctly (see their own module
// docstrings); every LiveView type resumes correctly by construction,
// with no catalog flag needed, and every other FinalView type must
// always restart from frame 0. This is exactly the distinction that
// matters for ingest.cpp's own resumeFromFrame computation.
TEST(AnalysisCatalogTest, CanResumeFromNonzeroFrameIsTrueForLiveViewAndOnlyTheResumableFinalViewTypes) {
    for (const char* id : {"rmsd", "radius_of_gyration", "calm_full", "calm_lipids", "redgewise_build", "rmsf",
                            "sasa", "distance_network_residue", "ohm_network"}) {
        EXPECT_TRUE(canResumeFromNonzeroFrame(id)) << id;
    }
    for (const char* id : {"hydrogen_bonds", "prepare_for_simbols", "some_future_analysis"}) {
        EXPECT_FALSE(canResumeFromNonzeroFrame(id)) << id;
    }
}

// validateCatalog() itself must pass against the real, current catalog
// -- if this ever throws, either a real analysis type was mismarked or
// the check below is stale, either of which is worth failing loudly on.
TEST(AnalysisCatalogTest, ValidateCatalogAcceptsTheRealCatalogAsIs) {
    EXPECT_NO_THROW(validateCatalog());
}

TEST(AnalysisCatalogTest, CrossStrideReuseSafeDefaultsToFalseOnDeserialization) {
    nlohmann::json json = {{"id", "x"}, {"display_name", "X"}, {"params", nlohmann::json::array()}};
    AnalysisTypeSpec spec = json.get<AnalysisTypeSpec>();
    EXPECT_FALSE(spec.crossStrideReuseSafe);
}

TEST(AnalysisCatalogTest, ValidateCrossStrideReuseSafetyRejectsAFinalViewEntry) {
    AnalysisTypeSpec spec;
    spec.id = "synthetic_final_view";
    spec.envelopeKind = EnvelopeKind::FinalView;
    spec.crossStrideReuseSafe = true;
    EXPECT_THROW(validateCrossStrideReuseSafety(spec), std::logic_error);
}

TEST(AnalysisCatalogTest, ValidateCrossStrideReuseSafetyRejectsADependentEntry) {
    // dependentSourceTypes looks its answer up by id in the real,
    // already-registered catalog, not from this synthetic spec's own
    // fields -- so this has to reuse a real dependent's id
    // (redgewise_rave, a fixedDependsOn dependent) to actually exercise
    // that lookup path, rather than an arbitrary made-up id.
    AnalysisTypeSpec spec;
    spec.id = "redgewise_rave";
    spec.envelopeKind = EnvelopeKind::LiveView;
    spec.crossStrideReuseSafe = true;
    EXPECT_THROW(validateCrossStrideReuseSafety(spec), std::logic_error);
}

TEST(AnalysisCatalogTest, ValidateCrossStrideReuseSafetyAcceptsAnEligibleEntry) {
    AnalysisTypeSpec spec;
    spec.id = "rmsd";
    spec.envelopeKind = EnvelopeKind::LiveView;
    spec.crossStrideReuseSafe = true;
    EXPECT_NO_THROW(validateCrossStrideReuseSafety(spec));
}

TEST(AnalysisCatalogTest, ValidateCrossStrideReuseSafetyIgnoresAnythingWithTheFlagUnset) {
    // Would otherwise throw for either reason above -- the flag being
    // false is what exempts a type from this check entirely.
    AnalysisTypeSpec spec;
    spec.id = "redgewise_rave";
    spec.envelopeKind = EnvelopeKind::FinalView;
    spec.crossStrideReuseSafe = false;
    EXPECT_NO_THROW(validateCrossStrideReuseSafety(spec));
}

TEST(AnalysisCatalogTest, EveryFileRoleRoundTripsThroughJson) {
    for (const FileRoleSpec& spec : knownFileRoles()) {
        nlohmann::json json = spec;
        FileRoleSpec roundTripped = json.get<FileRoleSpec>();
        EXPECT_EQ(roundTripped.role, spec.role) << spec.role;
        EXPECT_EQ(roundTripped.displayName, spec.displayName) << spec.role;
        EXPECT_EQ(roundTripped.acceptedExtensions, spec.acceptedExtensions) << spec.role;
        EXPECT_EQ(roundTripped.allowsMultiple, spec.allowsMultiple) << spec.role;
    }
}

} // namespace
} // namespace streamer
