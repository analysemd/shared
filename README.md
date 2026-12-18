# Streamer Shared

Shared code between [Streamer Sender](https://github.com/fabianschuhmann/MDStream-Sender)
and [Streamer Receiver](https://github.com/fabianschuhmann/MDStream-Receiver):
the wire protocol (`protocol.proto`, `auth_protocol.proto`), the
analysis catalog both sides agree on (`analysis_catalog.*`,
`comparative_catalog.*`), and small utilities neither side owns
exclusively (`logger.*`, `aux_filename.*`, `analysis_envelope.*`,
`analysis_result_files.*`).

This repo is not meant to be used standalone. It exists to be cloned as
a sibling directory named `common/` inside a Sender or Receiver
checkout, where that repo's own top-level `CMakeLists.txt` picks it up
via `add_subdirectory(common)` -- `configure.sh`/`configure_server.sh`
in those repos do this cloning automatically. It can still be configured
and tested on its own (`cmake -S . -B build && cmake --build build &&
ctest --test-dir build`) for quick iteration, but two of its generated
files (`analysis_catalog_generated.cpp`, driven by
`generate_analysis_catalog.py`) are only fully populated when a
`Receiver/` directory happens to sit next to this one -- exactly the
layout Receiver's own repo produces when it clones this repo in. Built
standalone with no such sibling, the generated catalog is simply empty;
this is expected, not an error (see `analysis_catalog.hpp`'s own
comment on `knownAnalysisTypes()`/`setGeneratedAnalysisTypesOverride`),
and is why SenderGui never needs a Receiver/ checkout of its own to
build or run -- it degrades to its 3 hand-written analysis types and
picks up the full catalog live, at runtime, from whichever Receiver it
actually connects to.

## Version pinning

Sender's and Receiver's own `configure.sh`/`configure_server.sh` accept
a `--shared-commit=<ref>` option, the same pattern already used for this
project's other external dependencies. Pin this when Sender and
Receiver need to agree on an exact protocol/catalog revision rather than
each tracking this repo's latest commit independently.

## License

GNU Affero General Public License v3 or later (AGPLv3+). See `LICENSE`.
