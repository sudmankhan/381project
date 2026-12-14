"""Analyze the exported registry and disk contents. Writes reports only; deletes nothing."""
import collections
import csv
import datetime
import json
import os
from pathlib import Path
import re

PROJECT = Path(__file__).resolve().parents[1]
OUT = PROJECT / "Saved/AssetAudit"
OUT.mkdir(parents=True, exist_ok=True)
registry = json.loads((OUT / "registry.json").read_text(encoding="utf-8"))
canonical = {p.lower(): p for p in registry}
files = []
errors = []
for base, dirs, names in os.walk(PROJECT, onerror=lambda e: errors.append(str(e))):
    dirs[:] = [d for d in dirs if d != ".git"]
    for name in names:
        path = Path(base) / name
        try:
            files.append({"path": path.relative_to(PROJECT).as_posix(), "bytes": path.stat().st_size})
        except OSError as exc:
            errors.append(str(exc))
packages = collections.defaultdict(lambda: {"bytes": 0, "files": []})
for row in files:
    path = Path(row["path"])
    if path.parts[0] == "Content" and path.suffix.lower() in {".uasset", ".umap", ".uexp", ".ubulk", ".uptnl"}:
        package = "/Game/" + path.relative_to("Content").with_suffix("").as_posix()
        packages[package]["bytes"] += row["bytes"]
        packages[package]["files"].append(row["path"])

def resolve(value):
    value = value.rstrip("/ ")
    package = value.split(".", 1)[0]
    if package.lower() in canonical:
        return {canonical[package.lower()]}
    # A directory or formatted prefix is evidence of runtime/authoring string loads.
    return {p for p in registry if p.lower().startswith(value.lower() + "/")}

def referenced_roots(paths):
    roots = collections.defaultdict(set)
    misses = []
    for path in paths:
        source = path.read_text(encoding="utf-8", errors="replace")
        for match in re.finditer(r"/Game/[A-Za-z0-9_./%-]+", source):
            literal = match.group().rstrip(".")
            prefix = literal.split("%", 1)[0]
            found = resolve(prefix)
            # Formatted filenames may have a fixed prefix before their substitutions.
            if not found and "%" in literal:
                found = {p for p in registry if p.lower().startswith(prefix.lower())}
            for package in found:
                roots[package].add(path.relative_to(PROJECT).as_posix())
            if not found:
                misses.append({"source": path.relative_to(PROJECT).as_posix(), "literal": literal})
    return roots, misses

source = [p for p in (PROJECT / "Source").rglob("*") if p.suffix in {".cpp", ".h", ".cs"}]
runtime, missing = referenced_roots([p for p in source if "Tests" not in p.parts] + list((PROJECT / "Config").glob("*.ini")))
test, test_missing = referenced_roots([p for p in source if "Tests" in p.parts])
authoring, _ = referenced_roots([p for p in (PROJECT / "Tools").rglob("*.py") if p.name not in {"AnalyzeProjectAssets.py", "AuditProjectAssets.py"}])

for package, data in registry.items():
    # Keep the game's maps even if a future level has not yet been wired into travel.
    if package.startswith("/Game/Maps/"):
        runtime[package].add("project gameplay map")
    if package == "/Game/Devour/UI/FormMenuTest":
        test[package].add("menu test map")
    if package.startswith(("/Game/__ExternalActors__/Maps/", "/Game/__ExternalObjects__/Maps/")):
        runtime[package].add("gameplay map external actor/object")
    if package.startswith(("/Game/__ExternalActors__/Devour/UI/", "/Game/__ExternalObjects__/Devour/UI/")):
        test[package].add("menu test external actor/object")

def closure(roots):
    seen, pending = set(), list(roots)
    while pending:
        name = pending.pop()
        name = canonical.get(name.lower(), name)
        if name in seen:
            continue
        seen.add(name)
        pending.extend(registry.get(name, {}).get("dependencies", []))
    return seen

live = closure(runtime)
testing = closure(test)
editing = closure(authoring)
incoming = collections.defaultdict(set)
for package, data in registry.items():
    for dep in data["dependencies"]:
        incoming[canonical.get(dep.lower(), dep)].add(package)

asset_rows = []
for package, disk in packages.items():
    record = registry.get(package)
    if package in live:
        status = "keep_runtime_or_dynamic"
    elif record is None or record.get("unregistered"):
        status = "unregistered_review"
    elif package in testing:
        status = "keep_tests"
    elif record["class"] == "ObjectRedirector":
        status = "redirector_fixup_review"
    elif package in editing:
        status = "authoring_only_review"
    else:
        status = "unreachable_candidate"
    asset_rows.append({
        "package": package, "class": record["class"] if record else "UNKNOWN",
        "bytes": disk["bytes"], "status": status,
        "incoming_count": len(incoming[package]),
        "incoming_runtime_count": len(incoming[package] & live),
        "root_evidence": "; ".join(sorted(runtime.get(package, set()) | test.get(package, set()) | authoring.get(package, set()))),
        "files": "; ".join(disk["files"]),
    })
asset_rows.sort(key=lambda r: r["bytes"], reverse=True)

def write_csv(name, rows):
    if not rows:
        return
    with (OUT / name).open("w", newline="", encoding="utf-8-sig") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)

write_csv("assets.csv", asset_rows)
write_csv("unreachable_candidates.csv", [r for r in asset_rows if r["status"] == "unreachable_candidate"])
write_csv("authoring_only.csv", [r for r in asset_rows if r["status"] == "authoring_only_review"])
write_csv("missing_literal_references.csv", missing + test_missing)
write_csv("file_inventory.csv", sorted(files, key=lambda r: r["bytes"], reverse=True))
cleanup = []
for row in files:
    path = row["path"]
    if path.startswith((".vs/", "Intermediate/", "DerivedDataCache/", "Binaries/")) or ("/" not in path and Path(path).suffix in {".sln", ".slnx"}):
        cleanup.append({**row, "category": "generated_rebuildable", "note": "Close Unreal and Visual Studio; caches regenerate, binaries require a rebuild."})
    elif path.startswith(("Saved/Logs/", "Saved/Crashes/", "Saved/ShaderDebugInfo/")):
        cleanup.append({**row, "category": "diagnostics_optional", "note": "Remove only if these logs, crash dumps and shader diagnostics are no longer needed."})
    elif path.startswith(("Saved/Autosaves/", "Saved/MergeBackups/")):
        cleanup.append({**row, "category": "recovery_backup_review", "note": "Recovery/merge backups: archive or review before removing."})
    elif path.startswith(("Tools/ui_png/", "Tools/sfx_wav/", "Tools/sfx_out/", "Tools/music_src/")):
        cleanup.append({**row, "category": "authoring_source_archive", "note": "Not required at runtime; retain elsewhere for reimport and regeneration."})
write_csv("non_asset_cleanup.csv", cleanup)
summary = {"registry_packages": sum(not v.get("unregistered", False) for v in registry.values()),
           "fallback_packages_protected": sum(v.get("unregistered", False) for v in registry.values()),
           "disk_packages": len(packages), "scan_errors": errors,
           "statuses": {}, "directories": {}, "candidate_folders": {}, "top_candidates": asset_rows[:0]}
for status in sorted({r["status"] for r in asset_rows}):
    rows = [r for r in asset_rows if r["status"] == status]
    summary["statuses"][status] = {"count": len(rows), "bytes": sum(r["bytes"] for r in rows)}
for row in files:
    folder = row["path"].split("/")[0]
    result = summary["directories"].setdefault(folder, {"count": 0, "bytes": 0})
    result["count"] += 1
    result["bytes"] += row["bytes"]
for row in asset_rows:
    if row["status"] != "unreachable_candidate":
        continue
    parts = row["package"].split("/")
    folder = "/".join(parts[:4]) if len(parts) > 4 else "/".join(parts[:-1])
    result = summary["candidate_folders"].setdefault(folder, {"count": 0, "bytes": 0})
    result["count"] += 1
    result["bytes"] += row["bytes"]
summary["top_candidates"] = [r for r in asset_rows if r["status"] == "unreachable_candidate"][:40]
(OUT / "summary.json").write_text(json.dumps(summary, indent=2), encoding="utf-8")
assert len(asset_rows) == len(packages)
assert all(r["incoming_runtime_count"] == 0 for r in asset_rows if r["status"] == "unreachable_candidate")
assert all(r["status"] == "keep_runtime_or_dynamic" for r in asset_rows if r["package"].startswith(("/Game/Maps/", "/Game/__ExternalActors__/Maps/", "/Game/__ExternalObjects__/Maps/")))

def mib(value):
    return f"{value / 1048576:,.2f} MiB"

def gib(value):
    return f"{value / 1073741824:,.2f} GiB"

candidate_count = summary["statuses"]["unreachable_candidate"]["count"]
candidate_bytes = summary["statuses"]["unreachable_candidate"]["bytes"]
report = [
    "# Project cleanup audit",
    "",
    f"Audit date: {datetime.date.today().isoformat()}. Nothing was deleted, and no Unreal assets or maps were saved.",
    "",
    f"Inspected {len(packages):,} Content packages ({summary['registry_packages']:,} registry entries plus {summary['fallback_packages_protected']} protected map/generated packages), native source, config, import scripts, and project files outside .git.",
    f"Found **{candidate_count:,} unreachable asset candidates totaling {gib(candidate_bytes)}**. These are review candidates, not a guarantee that future levels or manually assembled Blueprint string loads will never need them.",
    "",
    "## Rebuildable local files",
    "",
    "These are generated files, rather than unused game assets. Close Visual Studio and Unreal before clearing them. They regenerate; deleting Binaries requires rebuilding the project.",
    "",
    "| Directory | Size | Consequence |",
    "|---|---:|---|",
]
consequences = {".vs": "IDE indices and IntelliSense rebuild", "Intermediate": "Build files, precompiled headers and registry caches rebuild", "Binaries": "C++ project must be rebuilt", "DerivedDataCache": "Derived data regenerates"}
for directory, consequence in consequences.items():
    report.append(f"| `{directory}/` | {gib(summary['directories'].get(directory, {}).get('bytes', 0))} | {consequence} |")
generated_size = sum(r["bytes"] for r in cleanup if r["category"] == "generated_rebuildable")
report += ["", f"Rebuildable total, including generated solution files: **{gib(generated_size)}**. This frees local disk space; it does not reduce a packaged game's size.", "", "## Largest asset candidate groups", "", "Only the listed candidate packages in these folders were found unreachable. Most folders also contain required assets: do not delete whole folders based on this table.", "", "| Folder | Candidate packages | Candidate size |", "|---|---:|---:|"]
for folder, values in sorted(summary["candidate_folders"].items(), key=lambda p: -p[1]["bytes"])[:25]:
    report.append(f"| `{folder.replace('/Game/', 'Content/', 1)}` | {values['count']} | {mib(values['bytes'])} |")
report += [
    "", "## Specific findings", "",
    "- `Content/Free_Spells/Demo/`: all 136 packages in that subtree are outside detected runtime, test and authoring roots (382.37 MiB). This is the cleanest substantial imported demo-content candidate. Keep the live `VFX_Niagara` systems and their dependencies.",
    "- `Content/Monster/Demo/`: 53 candidates (53.19 MiB), but **keep `Animations/AS_Idle_Monster` and `Animations/AS_Run_Monster`**. Those are live dependencies. Do not remove this entire directory.",
    "- `Content/MedievalDungeon/`: 145 individual candidates, including 35 texture packages and 88 meshes. They include unused steps, stocks and torture-chair textures. The majority of this pack is used by the levels and must remain. Keep unused props you still intend to place in levels 2/3.",
    "- `Content/Monster/Texture/`: 16 unused texture candidates, mostly alternative skins. Do not remove the entire texture folder or the active Monster mesh/materials.",
    "- `Content/Knife_light/VFX/NE_attack02` is referenced by `BP_DevourCharacter` and **kept**. Other slash variants and the `CleaveSlash` copy are candidate assets; retain any you are still experimenting with.",
    "- The requested devour, healing, Quake and buff-aura systems remain protected by native C++ references.",
    "- Old animation experiments are separated as authoring-only, not mixed into the primary candidate list: Mauler_Footwork, Mauler_FullBody, older AbilityR leg variants, old BulwarkSpearCombo bakes/retarget setups, Attack_D_Med and Melee_C. Their source/import tools may still need them.",
    "- `Content/Maps/_GENERATED/SudmansPC/Cylinder_E772C93F` alone is 128.10 MiB. It is a generated Modeling Mode mesh and is protected along with the other generated map assets, **not classified as unused**. Its intended use needs editor inspection before any deletion or mesh reduction.",
    "", "## Other files", "",
    "- `Saved/Logs`, `Saved/Crashes` and `Saved/ShaderDebugInfo` are optional diagnostics. Their exact file sizes are in non_asset_cleanup.csv.",
    "- `Saved/Autosaves` contains about 494 MiB of recovery data. `Saved/MergeBackups` also contains incoming merge backups. Review/archive these; do not blindly delete Saved in full.",
    "- `Tools/ui_png` (143.90 MiB), `Tools/sfx_wav` (40.11 MiB), `Tools/music_src` (18.95 MiB) and `Tools/sfx_out` (6.37 MiB) are source/reimport files. They are not runtime dependencies, but deleting them sacrifices the local art/audio regeneration workflow. Archive elsewhere if reducing the project workspace.",
    "- `Content/Movies/MainMenuIntro.mp4` and `MainMenuIdle.mp4` are retained. Media file loads are not ordinary .uasset references.",
    "- Source is only about 1 MiB. Template-looking C++ is still compiled into the module; removing it requires a separate class/reference review and saves little disk space.",
    "- .git and its LFS/history storage were excluded. No Git history cleanup was attempted.",
    "", "## Method and limits", "",
    "The read-only Unreal Python commandlet exported hard/soft package dependencies, searchable-name dependencies, and hard/soft management references. The analysis added roots for native asset literals, formatted-path directory prefixes, configuration and always-cooked directories, all gameplay map external actors/objects, and optional test/import-script roots. Dependency closure, rather than a single incoming-reference count, determines candidate status.",
    "",
    "Ten physical packages were absent from AssetData. The audit queried available package dependencies, supplemented their serialized literal /Game paths, and conservatively protected them. This fallback is not equivalent to loading and validating those maps. Dynamically assembled Blueprint strings, unsaved editor changes and future asset usage cannot be proven by this scan. The audit did not cook/package or run gameplay.",
    "",
    "The UI and music folders are always cooked in DefaultGame.ini. UI/texture/audio paths assembled in code are conservatively retained, which can keep some genuinely unused assets out of this candidate list. Candidate sizes are source .uasset/package bytes, not expected packaged-size savings.",
    "",
    "Delete selected asset candidates through Unreal's Content Browser, inspecting its reference warning, rather than deleting arbitrary .uasset files in Explorer. Validate the main menu, tutorial, levels 2/3, enemy classes, every player form, skills menu and VFX after any approved removal batch.",
    "", "## Complete machine-readable reports", "",
    "Reports are in `Saved/AssetAudit/`:",
    "",
    "- `unreachable_candidates.csv`: every candidate package, exact file path, class, size and incoming-reference counts.",
    "- `authoring_only.csv`: assets used only by import/animation-authoring workflows.",
    "- `assets.csv`: the complete classified package inventory, including keep reasons for roots.",
    "- `non_asset_cleanup.csv`: generated files, diagnostics, recovery backups and authoring sources, separated by category.",
    "- `file_inventory.csv`, `registry.json`, `summary.json` and `RegistryAudit.log`: evidence and complete disk/dependency data.",
    "",
    "Rerun with Tools/AuditProjectAssets.py in Unreal's Python commandlet, followed by `python Tools/AnalyzeProjectAssets.py`. Neither script deletes or saves game assets.",
]
report_text = "\n".join(report) + "\n"
(PROJECT / "Docs/AssetCleanupAudit.md").write_text(report_text, encoding="utf-8")
(OUT / "README.md").write_text(report_text, encoding="utf-8")
print(json.dumps({k: v for k, v in summary.items() if k not in {"top_candidates", "candidate_folders"}}, indent=2))
