#include "analysis_envelope.hpp"

#include "analysis_catalog.hpp"

namespace streamer {

// Delegates to the catalog's own AnalysisTypeSpec::envelopeKind, the
// single place an analysis type's lifecycle is declared. An
// unregistered analysis type defaults to LiveView, the same as every
// catalog entry's own default (radius_of_gyration/rmsd never set it
// explicitly either).
EnvelopeKind envelopeKindFor(const std::string& analysisType) {
    const AnalysisTypeSpec* spec = findAnalysisType(analysisType);
    return spec ? spec->envelopeKind : EnvelopeKind::LiveView;
}

} // namespace streamer
