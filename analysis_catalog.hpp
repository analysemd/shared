#pragma once

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "analysis_envelope.hpp"

namespace streamer {

// A file an analysis may need beyond the trajectory itself (e.g. a
// topology, for selection resolution or a per-residue mapping). Roles
// are looked up by name so the Receiver's negotiation-time validation
// and SenderGui's file-picker panel agree on exactly the same catalog
// instead of each keeping its own copy that could drift.
struct FileRoleSpec {
    std::string role;                             // e.g. "topology"
    std::string displayName;                      // e.g. "Topology file"
    std::vector<std::string> acceptedExtensions;   // preference order, e.g. {".tpr", ".gro", ".pdb"}
    // True for a role whose count isn't one-and-only-one, e.g.
    // force_field_includes (.itp): a GROMACS .top can #include anywhere
    // from zero to a dozen or more of them, a count only knowable by
    // parsing the .top's own #include chain. SenderGui uses this to
    // offer an "Add files..." (multi-select) control instead of
    // "Choose..." (single-file, replaces on each pick) for that role's
    // row.
    bool allowsMultiple = false;
};

void to_json(nlohmann::json& json, const FileRoleSpec& spec);
void from_json(const nlohmann::json& json, FileRoleSpec& spec);

// One analysis parameter and the default value it takes when a caller
// (a hand-written sender_config.json, or SenderGui) doesn't set it.
// Every parameter today is string-typed: a selection expression,
// another analysis's type name, or a number/bool serialized as text.
//
// `requiresFileRoleIfNonDefault`, when non-empty, marks a param whose
// non-default value gates a file requirement (selection's "" needs no
// topology; a selection does); see requiredFileRolesFor.
//
// `normalizeWhenDefault` (independent of the above; a param can gate a
// file role, be normalizable, both, or neither) marks a param whose
// default is a meaningful "not requested" state, safe to strip from
// stored params entirely once a value matches it; see normalizeParams.
// True for nearly everything; false only for a param that's
// structurally required regardless of its value, where dropping it
// would lose information: free_energy_landscape's "x"/"y" are the one
// case today: they still have to be visible to effective_version's
// dependency tracking even when they happen to equal their default.
//
// Text: an arbitrary string (a selection expression, a number typed as
// text, a JSON-object-as-string like normalize_table). SenderGui gives
// it a plain line-edit field. Boolean: exactly "true" or "false".
// SenderGui gives it a checkbox instead of a text field, since input
// validation belongs in the param's own declared type, not left to
// whoever is filling in the field.
enum class AnalysisParamType { Text, Boolean };

// snake_case wire values ("text"/"boolean"), matching every catalog.py's
// own "type" key and the Web catalog endpoint's JSON.
NLOHMANN_JSON_SERIALIZE_ENUM(AnalysisParamType, {
    {AnalysisParamType::Text, "text"},
    {AnalysisParamType::Boolean, "boolean"},
})

struct AnalysisParamSpec {
    std::string name;
    std::string defaultValue;
    std::string requiresFileRoleIfNonDefault;
    bool normalizeWhenDefault = true;
    AnalysisParamType type = AnalysisParamType::Text;
    // True for a param with no meaningful "left at default"
    // interpretation, e.g. calm_full's own "selection" (the leaflet
    // fit): unlike rmsd/rmsf's own "selection", where "" means "every
    // atom", there is no sensible "every atom" leaflet fit, so an unset
    // value isn't a valid request, just an incomplete one. See
    // missingRequiredParams below; SenderGui's checklist and
    // ingest.cpp's negotiation-time validation both use it, the same
    // way both use requiredFileRolesFor for missing files.
    bool requiredNonDefault = false;
    // What leaving this param at its default (empty) means, in a few
    // words. SenderGui's own line-edit placeholder text for this param
    // when `defaultValue` is empty (never shown for a
    // requiredNonDefault param; SenderGui shows "(required)" instead,
    // since there is no meaningful default at all). Defaults to "every
    // atom", correct for every "selection"-shaped param this project
    // has today. A param without that interpretation (CALM's own
    // "lambda_x"/"center"/"rotation_direction"/"remove_tmd_selection")
    // needs its own explanation instead.
    std::string emptyMeaning = "every atom";

    // Full help text for this one parameter, shown in SenderGui's help
    // panel when the user clicks into this specific field (see
    // AnalysisTypeSpec::description's own comment for the panel's
    // default, unfocused content). Distinct from emptyMeaning above:
    // emptyMeaning is a short placeholder fragment describing only what
    // an empty value means, shown inline in the field itself; this is
    // the real explanation of what the parameter does and how to use
    // it, drawn from the same content as the analysis's own manual.md
    // "## Parameters" entry for it. Empty means no help text has been
    // written yet for this param, not that it has none worth writing --
    // SenderGui shows nothing rather than a placeholder in that case.
    std::string description;
};

void to_json(nlohmann::json& json, const AnalysisParamSpec& spec);
void from_json(const nlohmann::json& json, AnalysisParamSpec& spec);

struct AnalysisTypeSpec {
    std::string id;            // the wire "analysis" value
    std::string displayName;
    std::vector<AnalysisParamSpec> params;
    std::vector<std::string> alwaysRequiredFileRoles;  // e.g. rmsf -> {"topology"}; missing -> negotiation rejects
    // Shown in SenderGui's file panel whenever this analysis is active,
    // exactly like alwaysRequiredFileRoles, but never validated or
    // rejected at negotiation time, e.g. sasa's force_field_includes: a
    // useful place to attach .itp files, but the right count is only
    // knowable by parsing the .top's own #include chain (sasa.py's own
    // job, at run time), not something ingest.cpp can check upfront the
    // way "is there a topology file" can be.
    std::vector<std::string> alwaysOfferedFileRoles;
    std::vector<std::string> autoActivates;            // e.g. free_energy_landscape -> {radius_of_gyration, rmsd}

    // Which lifecycle this analysis belongs to; see
    // analysis_envelope.hpp's own comment.
    EnvelopeKind envelopeKind = EnvelopeKind::LiveView;

    // Every file this analysis type's own script/class writes, beyond
    // whatever's already generic (results.csv for a LiveView analysis).
    // See resultFilesFor's own comment for why this exists at all
    // (download_all.cpp's ZIP bundle) and why it's necessarily
    // incomplete for a param-dependent file count (e.g. calm_lipids'
    // own per-species plots).
    std::vector<std::string> resultFiles = {"results.csv"};

    // This analysis's own version, bumped by hand whenever its
    // math/algorithm changes, so an old cached analysis_runs row (see
    // effective_version.cpp) becomes correctly stale instead of being
    // served forever. Defaults to 1, not 0, so a Python-backed analysis
    // with no explicit version history still gets version invalidation
    // instead of pinning at effective_version.cpp's "unregistered"
    // fallback forever. radius_of_gyration/rmsd/free_energy_landscape
    // keep their own separately-tracked version history in versions.hpp
    // instead of this field; effective_version.cpp checks that
    // hand-maintained map first and only falls back to this field for
    // anything not in it.
    int ownVersion = 1;

    // A fixed dependent analysis's own candidate source(s), e.g. every
    // one of redgewise's own plot types always depends on
    // "redgewise_build", never a per-request choice (contrast
    // free_energy_landscape's own "x"/"y", which are chosen per request;
    // see dependentSourceTypes's own params-based branch for that case
    // instead). A single-element list is the common case (exactly one
    // fixed source); more than one means "depend on whichever of these
    // are actually present in this session, run once per one that is"
    // (network_shortest_path/network_betweenness/network_reach's own
    // shape: any of redgewise_build/distance_network_residue/ohm_network
    // qualifies as a source). Empty means this analysis type isn't a
    // fixed dependent at all. Sets both dependentSourceTypes's own
    // return value and isPostCompletionDependent's own true/false for
    // this type in one place, instead of a separate per-type check in
    // each.
    std::vector<std::string> fixedDependsOn;

    // Presentation-only grouping for SenderGui's dropdown and the Web
    // app's tabs/nav (app.js's own categoryFor, docs.js's own nav
    // grouping) -- never read by negotiation/validation, purely "which
    // section does this show up under". Free-form, deliberately not an
    // enum: a future category needs nothing more than a new string value
    // in a catalog.py, not a new branch anywhere. Defaults to "Standard".
    std::string category = "Standard";

    // True only for an analysis type whose per-frame output is a pure
    // function of that one frame's own data plus a fixed reference (or
    // nothing at all) -- never of which other frames were processed
    // before it in a given run. See db.hpp's findCompleteRunsAtOtherStrides
    // and dispatch/cross_stride_substitution.hpp: a NEEDS_FRAMES run of
    // this type may substitute an already-known value from another
    // COMPLETE run at a different stride instead of recomputing it,
    // whenever the original trajectory frame is one both strides share.
    // Defaults to false, the same default-unsafe stance as everywhere
    // else cache-related in this project: an analysis type must be
    // individually audited (its onFrame()/equivalent read directly, not
    // guessed from a similar-sounding name) before it can opt in.
    // Structurally can never be true for a dependent analysis (its
    // output isn't a per-frame value at all, live or post-completion) or
    // a FinalView/Python-backed one (no per-frame LiveView output exists
    // on that side, and the wire protocol has no "here's a cached value"
    // message even if one did) -- validateCatalog() below refuses to let
    // the Receiver start if either is ever set by mistake, rather than
    // silently ignoring it.
    bool crossStrideReuseSafe = false;

    // True only for an analysis type whose "topology" role (see
    // alwaysRequiredFileRoles above) needs a real .tpr specifically, not
    // any of the role's own generally-accepted extensions (.tpr/.gro/
    // .pdb) -- e.g. redgewise_build/sasa/hydrogen_bonds/ohm_network/
    // distance_network_residue, all of which cross-validate atom order
    // or need real bonded/force-field information a .gro/.pdb can't
    // carry. Before this field existed, that stricter requirement was
    // only enforced by each Python script itself at run time (a plain
    // "topology" role admits any of the three extensions), so choosing
    // the wrong one showed "ready to start" right up until the analysis
    // actually failed, mid-stream, with no earlier warning anywhere.
    // Lets SenderGui's checklist (and ingest.cpp's own negotiation-time
    // validation) catch it upfront instead. Defaults to false, matching
    // this project's other default-unsafe catalog flags. Deliberately
    // not expressive enough for a *conditional* requirement (e.g.
    // calm_lipids' own "only when a lipids token uses bare-resname
    // auto-detection" case, decided per param value, not per analysis
    // type) -- that needs its own, separate mechanism; this field only
    // covers a type whose requirement is unconditional.
    bool requiresRealTpr = false;

    // True only for a FinalView analysis type whose own script
    // checkpoints enough per-frame state to pick back up correctly from
    // a nonzero frame, rather than needing the whole trajectory replayed
    // from frame 0 every time (calm_full/calm_lipids; see their own
    // module docstrings for the checkpoint mechanism). ingest.cpp's own
    // resumeFromFrame computation (see its own comment) otherwise forces
    // every FinalView entry in a session to contribute 0 regardless of
    // its own stored frames_received, which this field lets a specific
    // type opt out of. Meaningless (never consulted) for a LiveView
    // type, which already resumes correctly by construction. Defaults
    // to false, matching this project's other default-unsafe catalog
    // flags: a FinalView type that doesn't set this is assumed unable to
    // resume, the safe default.
    bool resumable = false;

    // Shown in SenderGui's help panel by default -- when this analysis
    // type is first shown, and again whenever the user clicks somewhere
    // that isn't a specific parameter field -- as a short summary of
    // what this analysis computes. Replaced by a specific param's own
    // AnalysisParamSpec::description while a field is focused; see that
    // field's own comment. Empty means no summary has been written yet.
    std::string description;
};

// Wire shape mirrors catalog.py's own CATALOG dict keys (snake_case),
// see common/generate_analysis_catalog.py; shared by the Web catalog
// endpoint (GET /api/analysis-catalog, serializing) and the `sender
// catalog` subcommand / SenderGui's runtime override (deserializing).
void to_json(nlohmann::json& json, const AnalysisTypeSpec& spec);
void from_json(const nlohmann::json& json, AnalysisTypeSpec& spec);

const std::vector<FileRoleSpec>& knownFileRoles();

// Every analysis type this process currently knows about: the three
// hand-written entries (radius_of_gyration/rmsd/free_energy_landscape)
// plus every python_runtime/<id>/catalog.py entry. By value, not a
// reference: on Receiver/Web, the generated portion can change during
// the process's life (see setGeneratedAnalysisTypesOverride and
// common/analysis_catalog_scanner.hpp); a long-lived reference into
// that mutable state wouldn't be safe for a caller to hold across a
// later reload. SenderGui never calls the scanner, so for it this is
// always exactly today's compiled-in snapshot
// (generatedAnalysisTypeTable(), from the build-time codegen step).
std::vector<AnalysisTypeSpec> knownAnalysisTypes();
const AnalysisTypeSpec* findAnalysisType(const std::string& analysisType);
const FileRoleSpec* findFileRole(const std::string& role);

// Replaces the generated portion of knownAnalysisTypes() with `table`
// for the rest of this process's life, in place of the compiled-in
// generatedAnalysisTypeTable(). Mutex-protected; safe to call while
// other threads are mid-read of knownAnalysisTypes(). Called only by
// common/analysis_catalog_scanner.cpp, after it has already validated
// `table` with validateCatalogTable below. Never called at all from
// Sender/SenderGui, which link neither the scanner nor this setter's
// caller.
void setGeneratedAnalysisTypesOverride(std::vector<AnalysisTypeSpec> table);

// `generated` (a candidate for setGeneratedAnalysisTypesOverride, not
// yet committed) combined with the three hand-written entries, exactly
// the way knownAnalysisTypes() combines the live ones. Lets a caller
// run validateCatalogTable against the whole prospective table
// (catching, for example, a new python_runtime/<id>/ directory whose id
// collides with "rmsd") before ever calling the setter above. Used by
// common/analysis_catalog_scanner.cpp; exposed here since the
// hand-written table itself is private to analysis_catalog.cpp.
std::vector<AnalysisTypeSpec> combinedWithHandWrittenAnalysisTypes(std::vector<AnalysisTypeSpec> generated);

// Every file role `analysisType` needs given `params` (already-parsed,
// e.g. from analysis.json): this analysis type's always-required roles,
// plus any param-gated role whose current value differs from its spec
// default. A missing/absent param is treated as its default (an old
// hand-written config that omits "selection" entirely means exactly the
// same thing as one that writes "selection": "" explicitly).
//
// Shared by ingest.cpp's negotiation-time validation and SenderGui's
// live file-panel/checklist, so both are driven by the same rules
// instead of two hand-maintained copies.
std::vector<std::string> requiredFileRolesFor(const std::string& analysisType, const nlohmann::json& params);

// Every param name whose spec marks it requiredNonDefault and whose
// current value in `params` still equals its own spec default (or is
// absent entirely, same "absent means default" convention
// requiredFileRolesFor uses). This analysis type's own version of
// requiredFileRolesFor, but for params rather than files: a param with
// no meaningful "unset" value (see AnalysisParamSpec::requiredNonDefault)
// left at its default means the request is incomplete, not that it
// defaulted to something valid.
std::vector<std::string> missingRequiredParams(const std::string& analysisType, const nlohmann::json& params);

// Drops any param whose spec marks it normalizeWhenDefault and whose
// current value still equals its own spec default, so {} and
// {"selection": ""} (the old omit-it convention and SenderGui's
// always-send-every-param convention) normalize to the same JSON.
// Without this, the two conventions would hash to different
// analysis_runs rows (different params_json) for what is semantically
// the same request. Params marked normalizeWhenDefault = false
// (free_energy_landscape's "x"/"y") are always kept verbatim, even when
// they equal their default: they are structurally required, not an
// optional toggle, and effective_version's dependency tracking needs to
// see them regardless.
//
// Unknown analysis types pass through unchanged: this never invents
// behavior for a type it doesn't recognize (matches LoggingAnalysis's
// own "unregistered type" fallback elsewhere).
nlohmann::json normalizeParams(const std::string& analysisType, const nlohmann::json& params);

// A dependent analysis's own source analysis type(s), either
// param-driven (free_energy_landscape's own "x"/"y", chosen per
// request) or fixed (redgewise's own plot types always depend on
// redgewise_build, never a per-request choice). Empty for a
// non-dependent analysis type: this is what "is this analysis type
// dependent at all" means (ingest.cpp computes its own per-request
// isDependent flag as !dependentSourceTypes(...).empty()). Shared by
// ingest.cpp's negotiation-time "force sources live" pass and
// main.cpp's own post-completion dispatch for the fixed-source kind.
std::vector<std::string> dependentSourceTypes(const std::string& analysisType, const nlohmann::json& params);

// True for a dependent analysis type that runs once, after its
// source(s) fully complete (reading their finished run directory)
// instead of free_energy_landscape's own live, one-round-behind
// per-frame IDependentAnalysis feed; see i_dependent_analysis.hpp's
// own comment on why redgewise's plots need this instead: a finished
// parquet file to read, not a per-frame scalar to combine. Both kinds
// look identical from a catalog/SenderGui/negotiation perspective (see
// dependentSourceTypes above); this only decides how main.cpp drives
// it, an internal dispatch-layer detail with no user-visible surface.
bool isPostCompletionDependent(const std::string& analysisType);

// AnalysisTypeSpec::crossStrideReuseSafe for this type, false for an
// unrecognized one (the same default-unsafe fallback as everywhere else
// here). See that field's own comment for what "safe" means.
bool isCrossStrideReuseSafe(const std::string& analysisType);

// Whether this analysis type's own stored frames_received is safe for
// ingest.cpp's own resumeFromFrame computation to use. True for every
// LiveView type (stateless per frame by construction) and for a
// FinalView type whose own AnalysisTypeSpec::resumable is set; false
// for an unrecognized type or any other FinalView one, the same
// default-unsafe fallback as everywhere else here.
bool canResumeFromNonzeroFrame(const std::string& analysisType);

// Throws if `spec` sets crossStrideReuseSafe but isn't actually
// eligible: LiveView (never a Python-backed/FinalView type, which has no
// per-frame value the wire protocol can substitute) and not a dependent
// of any kind (neither a fixed post-completion dependent nor a
// param-driven live one like free_energy_landscape, whose own output
// isn't a per-frame value at all). Split out from validateCatalog()
// below so it's unit-testable against a synthetic spec, not only the
// real catalog's own (already correctly-marked) entries.
void validateCrossStrideReuseSafety(const AnalysisTypeSpec& spec);

// Runs validateCrossStrideReuseSafety over every entry of `table`, plus
// a duplicate-id check across the whole table (the same check
// SenderGui/src/catalog_provider.cpp's own applyCatalogOverride already
// makes for its own JSON override, mirrored here since a
// python_runtime/<id>/ directory's id is now also something someone can
// get wrong by hand, not just reviewed code). Throws on the first
// violation. Split out from validateCatalog() below so
// common/analysis_catalog_scanner.cpp can validate a freshly-scanned
// candidate table before committing it via
// setGeneratedAnalysisTypesOverride, not only the live, already-active
// one.
void validateCatalogTable(const std::vector<AnalysisTypeSpec>& table);

// validateCatalogTable(knownAnalysisTypes()). Called once at Receiver
// startup (see main.cpp); pure catalog data, no Db needed.
void validateCatalog();

} // namespace streamer
