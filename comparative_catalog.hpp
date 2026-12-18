#pragma once

#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace streamer {

// One pairwise comparison measure (see SIMBOLS_DESIGN.md), e.g.
// frechet_distance. Deliberately a much smaller struct than
// AnalysisTypeSpec: a comparative analysis has no selection/file-role
// params of its own (both sides' prepared selections already fixed
// that when prepare_for_simbols ran), no envelope kind (it's always a
// batch job, never a live per-frame stream), and no cross-stride
// concept (there is no stride here at all).
struct ComparativeAnalysisTypeSpec {
    std::string id; // the wire comparative_analysis_type value
    std::string displayName;
    std::string category = "Standard";
    std::vector<std::string> resultFiles = {"results.csv", "plot.png"};
    // Bumped by hand whenever this measure's own algorithm changes, the
    // same role AnalysisTypeSpec::ownVersion plays for an ordinary
    // analysis, but nothing here ever reads it against an
    // analysis_runs row's cache: a comparison job is never reused from
    // a previous run the way an ordinary analysis is, this field exists
    // only so the number is recorded somewhere alongside the measure
    // that owns it.
    int ownVersion = 1;
    std::string description;
};

void to_json(nlohmann::json& json, const ComparativeAnalysisTypeSpec& spec);
void from_json(const nlohmann::json& json, ComparativeAnalysisTypeSpec& spec);

// Every comparative analysis type this process currently knows about,
// scanned from Receiver/src/analysis/comparative_runtime/<id>/catalog.py
// (see common/comparative_catalog_scanner.hpp). Unlike
// knownAnalysisTypes(), there is no compiled-in fallback: nothing in
// SenderGui ever needs a comparative-catalog snapshot (SenderGui has no
// pairwise-comparison feature at all), so there is nothing for a
// build-time codegen step to produce here. Empty until the first scan
// completes, which happens at Receiver/Web startup before either
// accepts any connection.
std::vector<ComparativeAnalysisTypeSpec> knownComparativeAnalysisTypes();
const ComparativeAnalysisTypeSpec* findComparativeAnalysisType(const std::string& comparativeAnalysisType);

// Replaces the live table for the rest of this process's life.
// Mutex-protected, safe to call while other threads are mid-read of
// knownComparativeAnalysisTypes(). Called only by
// common/comparative_catalog_scanner.cpp, after it has already
// validated `table` with validateComparativeCatalogTable below.
void setComparativeAnalysisTypesOverride(std::vector<ComparativeAnalysisTypeSpec> table);

// Throws on the first duplicate id found in `table`. No
// cross-stride-safety or envelope-kind check exists here, unlike
// validateCatalogTable: neither concept applies to a comparative
// analysis.
void validateComparativeCatalogTable(const std::vector<ComparativeAnalysisTypeSpec>& table);

} // namespace streamer
