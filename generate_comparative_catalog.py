#!/usr/bin/env python3
"""Prints every comparative_runtime/<id>/catalog.py, merged with
defaults, as a JSON array to stdout.

Invoked only at Receiver/Web runtime by
common/comparative_catalog_scanner.cpp, to pick up a comparative
analysis directory added or changed with no rebuild needed; see that
file's own comment. Unlike generate_analysis_catalog.py, there is no
build-time C++ emission mode here: nothing in SenderGui ever needs a
compiled-in comparative-catalog snapshot, so there is nothing for a
build step to produce.

Each catalog.py's CATALOG dict is read via ast.literal_eval on its own
assignment node, never by importing or otherwise executing the file,
the same discipline generate_analysis_catalog.py uses. A directory
named "template" is always skipped; see
Receiver/src/analysis/comparative_runtime/template/catalog.py.
"""

import ast
import json
import sys
from pathlib import Path

CATALOG_DEFAULTS = {
    "category": "Standard",
    "result_files": ["results.csv", "plot.png"],
    "own_version": 1,
    "description": "",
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


def findCatalogPaths(comparativeRuntimeDir):
    return sorted(p for p in comparativeRuntimeDir.glob("*/catalog.py") if p.parent.name != "template")


def mergedComparativeType(catalog, catalogPath):
    requiredKeys = {"id", "display_name"}
    missingKeys = requiredKeys - set(catalog)
    if missingKeys:
        raise SystemExit(f"{catalogPath}: missing required key(s): {sorted(missingKeys)}")
    merged = {**CATALOG_DEFAULTS, **catalog}
    unknownKeys = set(merged) - set(CATALOG_DEFAULTS) - requiredKeys
    if unknownKeys:
        raise SystemExit(f"{catalogPath}: unknown key(s): {sorted(unknownKeys)}")
    return merged


def loadMergedComparativeTypes(comparativeRuntimeDir):
    entries = []
    for catalogPath in findCatalogPaths(comparativeRuntimeDir):
        catalog = loadCatalogDict(catalogPath)
        if not isinstance(catalog, dict):
            raise SystemExit(f"{catalogPath}: CATALOG must be a dict literal")
        entries.append(mergedComparativeType(catalog, catalogPath))
    return entries


def main():
    if len(sys.argv) != 3 or sys.argv[2] != "--json":
        raise SystemExit(f"usage: {sys.argv[0]} <comparative_runtime_dir> --json")
    comparativeRuntimeDir = Path(sys.argv[1])
    merged = loadMergedComparativeTypes(comparativeRuntimeDir)
    json.dump(merged, sys.stdout)


if __name__ == "__main__":
    main()
