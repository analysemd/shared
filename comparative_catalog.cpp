#include "comparative_catalog.hpp"

#include <algorithm>
#include <mutex>
#include <set>
#include <stdexcept>

namespace streamer {

void to_json(nlohmann::json& json, const ComparativeAnalysisTypeSpec& spec) {
    json = {
        {"id", spec.id},
        {"display_name", spec.displayName},
        {"category", spec.category},
        {"result_files", spec.resultFiles},
        {"own_version", spec.ownVersion},
        {"description", spec.description},
    };
}

void from_json(const nlohmann::json& json, ComparativeAnalysisTypeSpec& spec) {
    spec.id = json.at("id").get<std::string>();
    spec.displayName = json.at("display_name").get<std::string>();
    spec.category = json.value("category", std::string("Standard"));
    spec.resultFiles = json.value("result_files", std::vector<std::string>{"results.csv", "plot.png"});
    spec.ownVersion = json.value("own_version", 1);
    spec.description = json.value("description", std::string());
}

namespace {

std::mutex& comparativeAnalysisTypeTableMutex() {
    static std::mutex mutex;
    return mutex;
}

std::vector<ComparativeAnalysisTypeSpec>& comparativeAnalysisTypeTable() {
    static std::vector<ComparativeAnalysisTypeSpec> table;
    return table;
}

} // namespace

std::vector<ComparativeAnalysisTypeSpec> knownComparativeAnalysisTypes() {
    std::lock_guard<std::mutex> lock(comparativeAnalysisTypeTableMutex());
    return comparativeAnalysisTypeTable();
}

void setComparativeAnalysisTypesOverride(std::vector<ComparativeAnalysisTypeSpec> table) {
    std::lock_guard<std::mutex> lock(comparativeAnalysisTypeTableMutex());
    comparativeAnalysisTypeTable() = std::move(table);
}

void validateComparativeCatalogTable(const std::vector<ComparativeAnalysisTypeSpec>& table) {
    std::set<std::string> seenIds;
    for (const ComparativeAnalysisTypeSpec& spec : table) {
        if (!seenIds.insert(spec.id).second) {
            throw std::logic_error("comparative_catalog: duplicate comparative analysis type id \"" + spec.id + "\"");
        }
    }
}

const ComparativeAnalysisTypeSpec* findComparativeAnalysisType(const std::string& comparativeAnalysisType) {
    std::vector<ComparativeAnalysisTypeSpec> types = knownComparativeAnalysisTypes();
    auto it = std::find_if(types.begin(), types.end(), [&](const ComparativeAnalysisTypeSpec& spec) {
        return spec.id == comparativeAnalysisType;
    });
    if (it == types.end()) {
        return nullptr;
    }
    // Same dangling-pointer hazard, and the same thread_local fix, as
    // streamer::findAnalysisType: the vector returned by
    // knownComparativeAnalysisTypes() is a fresh copy, local to this
    // call, so a pointer into it would dangle the moment this function
    // returns.
    thread_local ComparativeAnalysisTypeSpec resultBuffer;
    resultBuffer = std::move(*it);
    return &resultBuffer;
}

} // namespace streamer
