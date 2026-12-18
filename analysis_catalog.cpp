#include "analysis_catalog.hpp"

#include <algorithm>
#include <mutex>
#include <optional>
#include <set>
#include <stdexcept>

#include "analysis_catalog_generated.hpp"

namespace streamer {

void to_json(nlohmann::json& json, const FileRoleSpec& spec) {
    json = {
        {"role", spec.role},
        {"display_name", spec.displayName},
        {"accepted_extensions", spec.acceptedExtensions},
        {"allows_multiple", spec.allowsMultiple},
    };
}

void from_json(const nlohmann::json& json, FileRoleSpec& spec) {
    spec.role = json.at("role").get<std::string>();
    spec.displayName = json.at("display_name").get<std::string>();
    spec.acceptedExtensions = json.at("accepted_extensions").get<std::vector<std::string>>();
    spec.allowsMultiple = json.value("allows_multiple", false);
}

void to_json(nlohmann::json& json, const AnalysisParamSpec& spec) {
    json = {
        {"name", spec.name},
        {"default", spec.defaultValue},
        {"requires_file_role_if_non_default", spec.requiresFileRoleIfNonDefault},
        {"normalize_when_default", spec.normalizeWhenDefault},
        {"type", spec.type},
        {"required_non_default", spec.requiredNonDefault},
        {"empty_meaning", spec.emptyMeaning},
        {"description", spec.description},
    };
}

void from_json(const nlohmann::json& json, AnalysisParamSpec& spec) {
    spec.name = json.at("name").get<std::string>();
    spec.defaultValue = json.at("default").get<std::string>();
    spec.requiresFileRoleIfNonDefault = json.value("requires_file_role_if_non_default", std::string());
    spec.normalizeWhenDefault = json.value("normalize_when_default", true);
    spec.type = json.value("type", AnalysisParamType::Text);
    spec.requiredNonDefault = json.value("required_non_default", false);
    spec.emptyMeaning = json.value("empty_meaning", std::string("every atom"));
    spec.description = json.value("description", std::string());
}

void to_json(nlohmann::json& json, const AnalysisTypeSpec& spec) {
    json = {
        {"id", spec.id},
        {"display_name", spec.displayName},
        {"params", spec.params},
        {"always_required_file_roles", spec.alwaysRequiredFileRoles},
        {"always_offered_file_roles", spec.alwaysOfferedFileRoles},
        {"auto_activates", spec.autoActivates},
        {"envelope_kind", spec.envelopeKind},
        {"result_files", spec.resultFiles},
        {"own_version", spec.ownVersion},
        {"fixed_depends_on", spec.fixedDependsOn},
        {"category", spec.category},
        {"cross_stride_reuse_safe", spec.crossStrideReuseSafe},
        {"requires_real_tpr", spec.requiresRealTpr},
        {"resumable", spec.resumable},
        {"description", spec.description},
    };
}

void from_json(const nlohmann::json& json, AnalysisTypeSpec& spec) {
    spec.id = json.at("id").get<std::string>();
    spec.displayName = json.at("display_name").get<std::string>();
    spec.params = json.at("params").get<std::vector<AnalysisParamSpec>>();
    spec.alwaysRequiredFileRoles = json.value("always_required_file_roles", std::vector<std::string>());
    spec.alwaysOfferedFileRoles = json.value("always_offered_file_roles", std::vector<std::string>());
    spec.autoActivates = json.value("auto_activates", std::vector<std::string>());
    spec.envelopeKind = json.value("envelope_kind", EnvelopeKind::LiveView);
    spec.resultFiles = json.value("result_files", std::vector<std::string>{"results.csv"});
    spec.ownVersion = json.value("own_version", 1);
    spec.fixedDependsOn = json.value("fixed_depends_on", std::vector<std::string>());
    spec.category = json.value("category", std::string("Standard"));
    spec.crossStrideReuseSafe = json.value("cross_stride_reuse_safe", false);
    spec.requiresRealTpr = json.value("requires_real_tpr", false);
    spec.resumable = json.value("resumable", false);
    spec.description = json.value("description", std::string());
}

namespace {

const std::vector<FileRoleSpec>& fileRoleTable() {
    static const std::vector<FileRoleSpec> kFileRoles = {
        // .tpr first: the only one of the three that carries bond
        // connectivity, so it can resolve selections .gro/.pdb can't;
        // see selection/README.md's "Topology file requirements". Order
        // here is the preference order a caller sending more than one
        // gets resolved by.
        {"topology", "Topology file", {".tpr", ".psf", ".gro", ".pdb"}},
        // GROMACS's own human-readable topology, needed for per-atom-type
        // vdW (and Coulomb) parameters (see redgewise's build_topology.py,
        // a dependency of sasa.py), which "topology" (.tpr/.psf/.gro/.pdb,
        // read by MDAnalysis) cannot provide on its own.
        {"force_field_topology", "GROMACS topology (.top)", {".top"}},
        // A .top's own #include chain typically needs several of these
        // (the force field's own definitions, plus anything
        // molecule-specific); see force_field_includes's own
        // allowsMultiple. Each one just has to be attached somehow;
        // every aux file lands in the same flat aux/ directory
        // regardless of role, so a bare-filename #include resolves
        // correctly without any path rewriting. A nested #include (e.g.
        // "files/martini3/protein2.itp") does not, and needs fixing in
        // the .top itself.
        {"force_field_includes", "Force field include files (.itp)", {".itp"}, /*allowsMultiple=*/true},
        // redgewise's own build step needs nonbonded cutoffs
        // (rcoulomb/rvdw) to know how far to search for interacting
        // pairs. GROMACS keeps these in the .mdp, not the .tpr/.top (see
        // redgewise's build_mdp.py). No other analysis today needs this
        // file type.
        {"mdp", "GROMACS run parameters (.mdp)", {".mdp"}},
    };
    return kFileRoles;
}

// The three analysis types that are real C++ classes, not a
// python_runtime/<id>/ directory: nothing to generate a catalog.py from,
// so they stay hand-written here.
const std::vector<AnalysisTypeSpec>& handWrittenAnalysisTypeTable() {
    static const std::vector<AnalysisTypeSpec> kHandWrittenAnalysisTypes = [] {
        std::vector<AnalysisTypeSpec> table = {
            {"radius_of_gyration",
             "Radius of Gyration",
             {{"selection", "", "topology"}},
             {},
             {},
             {}},
            {"rmsd",
             "RMSD",
             {{"selection", "", "topology"}},
             {},
             {},
             {}},
            {"free_energy_landscape",
             "Free Energy Landscape",
             // Not optional toggles: free_energy_landscape can't mean
             // anything without both, so neither carries a
             // requiresFileRoleIfNonDefault (it has no file need of its
             // own; whatever its sources need, they declare themselves)
             // or normalizeWhenDefault (dropping them would blind
             // effective_version's dependency tracking to which sources
             // this run depends on, even when they equal their default).
             {{"x", "radius_of_gyration", "", false}, {"y", "rmsd", "", false}},
             {},
             {},
             {"radius_of_gyration", "rmsd"},
             EnvelopeKind::LiveView,
             {"results.csv", "landscape.json"}},
        };
        // Cross-stride frame reuse (see AnalysisTypeSpec::crossStrideReuseSafe's
        // own comment): of every analysis type in this codebase, only
        // these two were found safe by reading their onFrame()
        // implementations directly. free_energy_landscape is deliberately
        // excluded: it's a dependent whose own output is a whole-run
        // aggregate over its sources' values, not a per-frame value at
        // all -- validateCatalog() below would refuse to start if this
        // were ever set on it (or on any Python-backed entry) by mistake.
        table[0].crossStrideReuseSafe = true; // radius_of_gyration
        table[1].crossStrideReuseSafe = true; // rmsd

        // AnalysisTypeSpec/AnalysisParamSpec::description -- set as
        // separate post-construction assignments, not inline in the
        // brace-init lists above, the same reasoning
        // crossStrideReuseSafe's own assignment already follows: both
        // description fields are near the end of their own struct, and
        // spelling out every intervening default just to reach a
        // trailing field would be far noisier than assigning it
        // directly by name.
        table[0].description =
            "How spread out a selection's atoms are around their own common center of mass, each frame -- a "
            "common compactness/unfolding indicator for a protein or polymer.";
        table[0].params[0].description =
            "Which atoms to include when computing the center of mass and the spread around it. Left empty, "
            "every atom in the trajectory counts.";

        table[1].description =
            "Deviation of a selection's atoms, each frame, from the trajectory's own first frame, after optimal "
            "(Kabsch) rigid-body superposition removes overall translation/rotation -- reflects real "
            "conformational change, not the molecule simply having moved or turned.";
        table[1].params[0].description =
            "Which atoms to align and measure deviation over; the same atoms are used both to fit the alignment "
            "and to measure the deviation. Left empty, every atom counts.";

        table[2].description =
            "A 2D free-energy landscape built from two other analyses' own per-frame scalar values, one per axis, "
            "histogrammed over the trajectory and converted to an energy via -kT ln(probability).";
        table[2].params[0].description =
            "Which analysis supplies this landscape's x-axis value, each frame. Defaults to radius_of_gyration; "
            "change only if you want a landscape over a different x observable.";
        table[2].params[1].description =
            "Which analysis supplies this landscape's y-axis value, each frame. Defaults to rmsd; change only if "
            "you want a landscape over a different y observable.";

        return table;
    }();
    return kHandWrittenAnalysisTypes;
}

// Guards generatedAnalysisTypeTableOverride() below: set by
// common/analysis_catalog_scanner.cpp (Receiver/Web only, after a
// successful rescan + validateCatalogTable), read by every
// analysisTypeTable() call. Sender/SenderGui never link the scanner, so
// for them this mutex is taken but the optional stays empty forever,
// same as not existing at all.
std::mutex& generatedAnalysisTypeTableOverrideMutex() {
    static std::mutex mutex;
    return mutex;
}

std::optional<std::vector<AnalysisTypeSpec>>& generatedAnalysisTypeTableOverride() {
    static std::optional<std::vector<AnalysisTypeSpec>> override_;
    return override_;
}

// Every analysis type this process knows about: the three hand-written
// entries above, plus either the override set by
// setGeneratedAnalysisTypesOverride (Receiver/Web, once they've scanned
// python_runtime/ at least once) or, failing that,
// generatedAnalysisTypeTable()'s own build-time snapshot (always true
// for SenderGui). Returned by value: unlike the all-hand-written and
// compiled-in-only cases, the override can change during the process's
// life, so a caller can no longer safely hold a reference across a
// later reload.
std::vector<AnalysisTypeSpec> analysisTypeTable() {
    std::vector<AnalysisTypeSpec> table = handWrittenAnalysisTypeTable();
    std::lock_guard<std::mutex> lock(generatedAnalysisTypeTableOverrideMutex());
    const std::optional<std::vector<AnalysisTypeSpec>>& override_ = generatedAnalysisTypeTableOverride();
    const std::vector<AnalysisTypeSpec>& generated = override_.has_value() ? *override_ : generatedAnalysisTypeTable();
    table.insert(table.end(), generated.begin(), generated.end());
    return table;
}

// A dependent analysis's own source analysis type(s), either
// param-driven (free_energy_landscape's "x"/"y", chosen per request) or
// fixed (any analysis type declaring AnalysisTypeSpec::fixedDependsOn,
// e.g. every one of redgewise's own plot types, always depending on
// redgewise_build, never a per-request choice). Empty for a
// non-dependent analysis type. Shared by ingest.cpp's negotiation-time
// "force sources live" pass and main.cpp's own post-completion dispatch
// for the fixed-source kind: one source of truth for "which analysis
// types need which other analysis types active alongside them".
//
// The param-driven case still needs its own code here (which params to
// read is itself type-specific, "x"/"y" today, nothing else yet), but
// the fixed case is pure data (fixedDependsOn), so a new analysis type
// never needs a new branch here just to declare one.
std::vector<std::string> dependentSourceTypesImpl(const std::string& analysisType, const nlohmann::json& params) {
    if (analysisType == "free_energy_landscape") {
        return {params.value("x", std::string()), params.value("y", std::string())};
    }
    // Set by ingest.cpp's own pre-pass expansion for a multi-candidate
    // fixedDependsOn (network_shortest_path and friends): this request
    // has already been resolved to one specific concrete source, so from
    // here on it behaves exactly like an ordinary single-fixed-source
    // dependent (redgewise_rave and friends), which never sets this key
    // at all and falls through to the catalog lookup below unchanged.
    if (params.contains("_source_type")) {
        return {params.at("_source_type").get<std::string>()};
    }
    const AnalysisTypeSpec* spec = findAnalysisType(analysisType);
    if (spec && !spec->fixedDependsOn.empty()) {
        return spec->fixedDependsOn;
    }
    return {};
}

} // namespace

const std::vector<FileRoleSpec>& knownFileRoles() { return fileRoleTable(); }
std::vector<AnalysisTypeSpec> knownAnalysisTypes() { return analysisTypeTable(); }

void setGeneratedAnalysisTypesOverride(std::vector<AnalysisTypeSpec> table) {
    std::lock_guard<std::mutex> lock(generatedAnalysisTypeTableOverrideMutex());
    generatedAnalysisTypeTableOverride() = std::move(table);
}

std::vector<AnalysisTypeSpec> combinedWithHandWrittenAnalysisTypes(std::vector<AnalysisTypeSpec> generated) {
    std::vector<AnalysisTypeSpec> table = handWrittenAnalysisTypeTable();
    table.insert(table.end(), generated.begin(), generated.end());
    return table;
}

std::vector<std::string> dependentSourceTypes(const std::string& analysisType, const nlohmann::json& params) {
    return dependentSourceTypesImpl(analysisType, params);
}

// True for a dependent analysis type that runs once, after its
// source(s) fully complete (reading their finished run directory),
// as opposed to free_energy_landscape's own live, one-round-behind
// per-frame IDependentAnalysis feed. See i_dependent_analysis.hpp's own
// comment for why redgewise's plots can't use that path: they need a
// finished parquet file to read, not a per-frame scalar to combine.
//
// Every fixedDependsOn analysis today is this kind. A live dependent
// (free_energy_landscape's own shape) needs custom C++
// (IDependentAnalysis, dependent_factory.cpp) that a pure-data catalog
// declaration can't express, so fixedDependsOn alone is a safe signal
// for "this one's a post-completion dependent" without needing its own
// separate per-type list to stay in sync.
bool isPostCompletionDependent(const std::string& analysisType) {
    const AnalysisTypeSpec* spec = findAnalysisType(analysisType);
    return spec && !spec->fixedDependsOn.empty();
}

bool isCrossStrideReuseSafe(const std::string& analysisType) {
    const AnalysisTypeSpec* spec = findAnalysisType(analysisType);
    return spec && spec->crossStrideReuseSafe;
}

bool canResumeFromNonzeroFrame(const std::string& analysisType) {
    const AnalysisTypeSpec* spec = findAnalysisType(analysisType);
    if (!spec) {
        return false;
    }
    if (spec->envelopeKind != EnvelopeKind::FinalView) {
        return true;
    }
    return spec->resumable;
}

void validateCrossStrideReuseSafety(const AnalysisTypeSpec& spec) {
    if (!spec.crossStrideReuseSafe) {
        return;
    }
    if (spec.envelopeKind != EnvelopeKind::LiveView) {
        throw std::logic_error("analysis_catalog: \"" + spec.id +
                                "\" is crossStrideReuseSafe but not LiveView -- no Python-backed/FinalView "
                                "analysis exposes a per-frame value the wire protocol can substitute");
    }
    // Empty params: this can run against a synthetic spec with no
    // specific request to draw params from. free_energy_landscape's own
    // dependentSourceTypesImpl branch still returns a (non-empty)
    // 2-element vector for empty params (its "x"/"y" simply resolve to
    // their own empty defaults), which is all this check needs: whether
    // this type is EVER a dependent, not which specific sources a
    // particular request would pick.
    if (!dependentSourceTypes(spec.id, nlohmann::json::object()).empty()) {
        throw std::logic_error("analysis_catalog: \"" + spec.id +
                                "\" is crossStrideReuseSafe but is a dependent analysis -- its own output is "
                                "not a pure function of its own frame data alone");
    }
}

void validateCatalogTable(const std::vector<AnalysisTypeSpec>& table) {
    std::set<std::string> seenIds;
    for (const AnalysisTypeSpec& spec : table) {
        if (!seenIds.insert(spec.id).second) {
            throw std::logic_error("analysis_catalog: duplicate analysis type id \"" + spec.id + "\"");
        }
        validateCrossStrideReuseSafety(spec);
    }
}

void validateCatalog() { validateCatalogTable(knownAnalysisTypes()); }

const AnalysisTypeSpec* findAnalysisType(const std::string& analysisType) {
    std::vector<AnalysisTypeSpec> types = analysisTypeTable();
    auto it = std::find_if(types.begin(), types.end(),
                            [&](const AnalysisTypeSpec& spec) { return spec.id == analysisType; });
    if (it == types.end()) {
        return nullptr;
    }
    // analysisTypeTable() is now by value (its generated portion can be
    // replaced at runtime; see setGeneratedAnalysisTypesOverride), so a
    // pointer into the local `types` above would dangle the moment this
    // function returns. thread_local, not a plain static: a pointer
    // returned from one thread must never alias a buffer another thread
    // could be mid-overwrite of. Safe for every caller in this codebase
    // today, all of which use the returned pointer immediately and
    // never hold two calls' results open at once on the same thread;
    // still, a caller must not call this again on the same thread while
    // still using a previous result, the one real behavior change from
    // this used to being a pointer into eternal static storage.
    thread_local AnalysisTypeSpec resultBuffer;
    resultBuffer = std::move(*it);
    return &resultBuffer;
}

const FileRoleSpec* findFileRole(const std::string& role) {
    const auto& roles = fileRoleTable();
    auto it = std::find_if(roles.begin(), roles.end(), [&](const FileRoleSpec& spec) { return spec.role == role; });
    return it == roles.end() ? nullptr : &(*it);
}

std::vector<std::string> requiredFileRolesFor(const std::string& analysisType, const nlohmann::json& params) {
    const AnalysisTypeSpec* spec = findAnalysisType(analysisType);
    if (!spec) {
        return {};
    }

    std::vector<std::string> roles = spec->alwaysRequiredFileRoles;
    for (const AnalysisParamSpec& param : spec->params) {
        if (param.requiresFileRoleIfNonDefault.empty()) {
            continue;
        }
        std::string value = params.value(param.name, param.defaultValue);
        if (value == param.defaultValue) {
            continue;
        }
        if (std::find(roles.begin(), roles.end(), param.requiresFileRoleIfNonDefault) == roles.end()) {
            roles.push_back(param.requiresFileRoleIfNonDefault);
        }
    }
    return roles;
}

std::vector<std::string> missingRequiredParams(const std::string& analysisType, const nlohmann::json& params) {
    const AnalysisTypeSpec* spec = findAnalysisType(analysisType);
    if (!spec) {
        return {};
    }

    std::vector<std::string> missing;
    for (const AnalysisParamSpec& param : spec->params) {
        if (!param.requiredNonDefault) {
            continue;
        }
        std::string value = params.value(param.name, param.defaultValue);
        if (value == param.defaultValue) {
            missing.push_back(param.name);
        }
    }
    return missing;
}

nlohmann::json normalizeParams(const std::string& analysisType, const nlohmann::json& params) {
    const AnalysisTypeSpec* spec = findAnalysisType(analysisType);
    if (!spec) {
        return params;
    }

    nlohmann::json normalized = nlohmann::json::object();
    for (const auto& [key, value] : params.items()) {
        auto paramSpecIt = std::find_if(spec->params.begin(), spec->params.end(),
                                         [&](const AnalysisParamSpec& p) { return p.name == key; });
        bool isNormalizable = paramSpecIt != spec->params.end() && paramSpecIt->normalizeWhenDefault;
        if (isNormalizable && value.is_string() && value.get<std::string>() == paramSpecIt->defaultValue) {
            continue;
        }
        normalized[key] = value;
    }
    return normalized;
}

} // namespace streamer
