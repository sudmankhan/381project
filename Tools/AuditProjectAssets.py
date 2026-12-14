"""Read-only registry export. Run with Unreal's Python commandlet; never saves assets."""
import json
from pathlib import Path
import re
import unreal

out = Path(unreal.Paths.project_saved_dir()) / "AssetAudit"
out.mkdir(parents=True, exist_ok=True)
registry = unreal.AssetRegistryHelpers.get_asset_registry()
registry.scan_paths_synchronous(["/Game"], force_rescan=True)
registry.wait_for_completion()
options = unreal.AssetRegistryDependencyOptions(
    include_soft_package_references=True,
    include_hard_package_references=True,
    include_searchable_names=True,
    include_soft_management_references=True,
    include_hard_management_references=True,
)
rows = {}
for data in registry.get_assets_by_path("/Game", recursive=True):
    name = str(data.package_name)
    if name not in rows:
        rows[name] = {
            "class": str(data.asset_class_path.asset_name),
            "dependencies": sorted({str(d) for d in (registry.get_dependencies(data.package_name, options) or []) if str(d).startswith("/Game/")}),
        }
# Some World Partition maps / Modeling Mode packages have no AssetData entry.
# Query their package dependencies anyway and retain literal serialized package names.
content = Path(unreal.Paths.project_content_dir())
registered = {name.lower() for name in rows}
for extension in ("*.uasset", "*.umap"):
    for file in content.rglob(extension):
        name = "/Game/" + file.relative_to(content).with_suffix("").as_posix()
        if name.lower() in registered:
            continue
        raw = file.read_bytes()
        literals = {m.decode("ascii").split(".", 1)[0] for m in re.findall(rb"/Game/[A-Za-z0-9_/.-]+", raw)}
        dependencies = {str(d) for d in (registry.get_dependencies(name, options) or []) if str(d).startswith("/Game/")}
        rows[name] = {
            "class": "UnregisteredWorld" if file.suffix == ".umap" else "UnregisteredPackage",
            "dependencies": sorted(dependencies | literals - {name}),
            "unregistered": True,
        }
(out / "registry.json").write_text(json.dumps(rows, indent=2), encoding="utf-8")
unreal.log("ASSET_AUDIT exported %d packages to %s" % (len(rows), out / "registry.json"))
