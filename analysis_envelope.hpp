#pragma once

#include <string>

#include <nlohmann/json.hpp>

namespace streamer {

// Which lifecycle an analysis type belongs to. See
// ANALYSIS_ENVELOPE_DESIGN.md's "Two envelope classes, not one". Decided
// here, at registration time (wherever an analysis_type string maps to a
// concrete implementation), never on IAnalysis/IDependentAnalysis
// themselves: both interfaces stay identical either way, and the
// concurrency machinery (FrameWorker/DependentWorker/Barrier) doesn't
// care which envelope it's driving.
//
// Lives in common/, not Receiver/src/analysis/, because Web needs this
// classification too (the WS route: tail results.jsonl for LiveView,
// progress-only for FinalView), the same "shared lookup, not duplicated"
// reasoning as analysis_result_files.hpp.
enum class EnvelopeKind {
    // Built-in-only, per-frame scalar, always exactly results.jsonl ->
    // results.csv on completion. Watchable live over WS as it streams.
    LiveView,
    // Arbitrary, expandable, pluggable (a persistent Python subprocess
    // today), any output shape, any number of files, registered via
    // run_files once at completion. No live tailing: partial output from
    // an arbitrary analysis can't be assumed meaningful.
    FinalView
};

// snake_case wire values ("live_view"/"final_view"), matching every
// other catalog JSON key's own convention (see analysis_catalog.hpp's
// to_json/from_json); shared by the Web catalog endpoint, the `sender
// catalog` subcommand, and every python_runtime/<id>/catalog.py's own
// "envelope_kind" key.
NLOHMANN_JSON_SERIALIZE_ENUM(EnvelopeKind, {
    {EnvelopeKind::LiveView, "live_view"},
    {EnvelopeKind::FinalView, "final_view"},
})

EnvelopeKind envelopeKindFor(const std::string& analysisType);

} // namespace streamer
