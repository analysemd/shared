#!/usr/bin/env python3
"""Builds analysis_catalog_generated.cpp from every python_runtime/<id>/catalog.py,
or (with --json) prints the same, merged-with-defaults entries as a JSON
array to stdout instead.

The first mode is invoked by common/CMakeLists.txt at build time, giving
SenderGui its compiled-in catalog snapshot. The second is invoked at
Receiver/Web runtime by common/analysis_catalog_scanner.cpp, to pick up
a catalog.py added or changed after the last build with no rebuild
needed; see that file's own comment. Both read every catalog.py the same
way and apply the same defaults/validation; only what they do with the
result differs.

Each catalog.py's CATALOG dict is read via ast.literal_eval on its own
assignment node, never by importing or otherwise executing the file: a
catalog.py containing anything other than plain literals (a function
call, an f-string, a name lookup) fails loudly here instead of silently
running arbitrary code. A directory named "template" is always skipped:
see Receiver/src/analysis/python_runtime/template/catalog.py, the
documented starting point for a new analysis, never itself a real one.
"""

import ast
import json
import sys
from pathlib import Path

PARAM_DEFAULTS = {
    "requires_file_role_if_non_default": "",
    "normalize_when_default": True,
    "type": "text",
    "required_non_default": False,
    "empty_meaning": "every atom",
    "description": "",
}

CATALOG_DEFAULTS = {
    "always_required_file_roles": [],
    "always_offered_file_roles": [],
    "auto_activates": [],
    "envelope_kind": "live_view",
    "result_files": ["results.csv"],
    "own_version": 1,
    "fixed_depends_on": [],
    "category": "Standard",
    "requires_real_tpr": False,
    "resumable": False,
    "description": "",
}

PARAM_TYPE_CPP = {
    "text": "AnalysisParamType::Text",
    "boolean": "AnalysisParamType::Boolean",
}

ENVELOPE_KIND_CPP = {
    "live_view": "EnvelopeKind::LiveView",
    "final_view": "EnvelopeKind::FinalView",
}


def loadCatalogDict(catalogPath):
    source = catalogPath.read_text()
    tree = ast.parse(source, filename=str(catalogPath))
    for node in tree.body:
        isCatalogAssignment = (
            isinstance(node, ast.Assign)
            and len(node.targets) == 1
            and isinstance(node.targets[0], ast.Name)
            and node.targets[0].id == "CATALOG"
        )
        if isCatalogAssignment:
            try:
                return ast.literal_eval(node.value)
            except ValueError as error:
                raise SystemExit(f"{catalogPath}: CATALOG must be a plain literal (no calls, "
                                  f"names, or expressions): {error}") from None
    raise SystemExit(f"{catalogPath}: no top-level `CATALOG = {{...}}` assignment found")


def findCatalogPaths(pythonRuntimeDir):
    return sorted(p for p in pythonRuntimeDir.glob("*/catalog.py") if p.parent.name != "template")


def mergedParam(param, catalogPath):
    """param, with every default filled in, after validating it has no
    unknown keys and a recognized type. Shared by both emission modes;
    see emitParam/paramToJson, their own only remaining difference."""
    if "name" not in param or "default" not in param:
        raise SystemExit(f"{catalogPath}: every param needs at least \"name\" and \"default\"")
    merged = {**PARAM_DEFAULTS, **param}
    unknownKeys = set(merged) - set(PARAM_DEFAULTS) - {"name", "default"}
    if unknownKeys:
        raise SystemExit(f"{catalogPath}: param {param['name']!r} has unknown key(s): {sorted(unknownKeys)}")
    if merged["type"] not in PARAM_TYPE_CPP:
        raise SystemExit(f"{catalogPath}: param {param['name']!r} has unknown type {merged['type']!r}")
    return merged


def mergedAnalysisType(catalog, catalogPath):
    """catalog, with every default filled in (including each of its own
    params, via mergedParam), after validating it has every required key
    and no unknown ones. Shared by both emission modes."""
    requiredKeys = {"id", "display_name", "params"}
    missingKeys = requiredKeys - set(catalog)
    if missingKeys:
        raise SystemExit(f"{catalogPath}: missing required key(s): {sorted(missingKeys)}")
    merged = {**CATALOG_DEFAULTS, **catalog}
    unknownKeys = set(merged) - set(CATALOG_DEFAULTS) - requiredKeys
    if unknownKeys:
        raise SystemExit(f"{catalogPath}: unknown key(s): {sorted(unknownKeys)}")
    if merged["envelope_kind"] not in ENVELOPE_KIND_CPP:
        raise SystemExit(f"{catalogPath}: unknown envelope_kind {merged['envelope_kind']!r}")
    merged["params"] = [mergedParam(p, catalogPath) for p in merged["params"]]
    return merged


def cppString(value):
    escaped = value.replace("\\", "\\\\").replace('"', '\\"')
    return f'"{escaped}"'


def cppStringList(values):
    return "{" + ", ".join(cppString(v) for v in values) + "}"


def cppBool(value):
    return "true" if value else "false"


def emitParam(merged):
    return "{{{}}}".format(", ".join([
        cppString(merged["name"]),
        cppString(merged["default"]),
        cppString(merged["requires_file_role_if_non_default"]),
        cppBool(merged["normalize_when_default"]),
        PARAM_TYPE_CPP[merged["type"]],
        cppBool(merged["required_non_default"]),
        cppString(merged["empty_meaning"]),
        cppString(merged["description"]),
    ]))


def emitAnalysisType(merged):
    paramsCpp = "{" + ", ".join(emitParam(p) for p in merged["params"]) + "}"
    fields = [
        cppString(merged["id"]),
        cppString(merged["display_name"]),
        paramsCpp,
        cppStringList(merged["always_required_file_roles"]),
        cppStringList(merged["always_offered_file_roles"]),
        cppStringList(merged["auto_activates"]),
        ENVELOPE_KIND_CPP[merged["envelope_kind"]],
        cppStringList(merged["result_files"]),
        str(merged["own_version"]),
        cppStringList(merged["fixed_depends_on"]),
        cppString(merged["category"]),
        # cross_stride_reuse_safe (AnalysisTypeSpec's next member after
        # category) is never a catalog.py key -- see analysis_catalog.
        # hpp's own comment: it's set by hand, only for the two native
        # LiveView types, in handWrittenAnalysisTypeTable(). Always
        # explicitly false here, purely to hold this positional slot so
        # the next field below lands on requires_real_tpr, not this one.
        cppBool(False),
        cppBool(merged["requires_real_tpr"]),
        cppBool(merged["resumable"]),
        cppString(merged["description"]),
    ]
    return "{{{}}}".format(", ".join(fields))


def analysisTypeToJson(merged):
    # Field names match AnalysisTypeSpec's own to_json/from_json in
    # common/analysis_catalog.cpp exactly; cross_stride_reuse_safe is
    # always false here for the same reason emitAnalysisType's own
    # comment gives.
    return {
        "id": merged["id"],
        "display_name": merged["display_name"],
        "params": merged["params"],
        "always_required_file_roles": merged["always_required_file_roles"],
        "always_offered_file_roles": merged["always_offered_file_roles"],
        "auto_activates": merged["auto_activates"],
        "envelope_kind": merged["envelope_kind"],
        "result_files": merged["result_files"],
        "own_version": merged["own_version"],
        "fixed_depends_on": merged["fixed_depends_on"],
        "category": merged["category"],
        "cross_stride_reuse_safe": False,
        "requires_real_tpr": merged["requires_real_tpr"],
        "resumable": merged["resumable"],
        "description": merged["description"],
    }


def loadMergedAnalysisTypes(pythonRuntimeDir):
    entries = []
    for catalogPath in findCatalogPaths(pythonRuntimeDir):
        catalog = loadCatalogDict(catalogPath)
        if not isinstance(catalog, dict):
            raise SystemExit(f"{catalogPath}: CATALOG must be a dict literal")
        entries.append(mergedAnalysisType(catalog, catalogPath))
    return entries


def main():
    if len(sys.argv) == 3 and sys.argv[2] == "--json":
        pythonRuntimeDir = Path(sys.argv[1])
        merged = loadMergedAnalysisTypes(pythonRuntimeDir)
        json.dump([analysisTypeToJson(m) for m in merged], sys.stdout)
        return

    if len(sys.argv) != 3:
        raise SystemExit(f"usage: {sys.argv[0]} <python_runtime_dir> <output_cpp_path>\n"
                          f"   or: {sys.argv[0]} <python_runtime_dir> --json")
    pythonRuntimeDir = Path(sys.argv[1])
    outputPath = Path(sys.argv[2])

    merged = loadMergedAnalysisTypes(pythonRuntimeDir)
    entries = [emitAnalysisType(m) for m in merged]

    lines = [
        "// Generated by common/generate_analysis_catalog.py from every",
        "// Receiver/src/analysis/python_runtime/<id>/catalog.py. Do not edit by",
        "// hand: edit the source catalog.py files and rebuild instead.",
        "",
        '#include "analysis_catalog_generated.hpp"',
        "",
        "namespace streamer {",
        "",
        "const std::vector<AnalysisTypeSpec>& generatedAnalysisTypeTable() {",
        "    static const std::vector<AnalysisTypeSpec> kGeneratedAnalysisTypes = {",
    ]
    for entry in entries:
        lines.append(f"        {entry},")
    lines += [
        "    };",
        "    return kGeneratedAnalysisTypes;",
        "}",
        "",
        "} // namespace streamer",
        "",
    ]
    outputPath.write_text("\n".join(lines))


if __name__ == "__main__":
    main()
