# Project cleanup audit

Audit date: 2026-12-14. Nothing was deleted, and no Unreal assets or maps were saved.

Inspected 3,786 Content packages (3,776 registry entries plus 10 protected map/generated packages), native source, config, import scripts, and project files outside .git.
Found **1,122 unreachable asset candidates totaling 1.06 GiB**. These are review candidates, not a guarantee that future levels or manually assembled Blueprint string loads will never need them.

## Rebuildable local files

These are generated files, rather than unused game assets. Close Visual Studio and Unreal before clearing them. They regenerate; deleting Binaries requires rebuilding the project.

| Directory | Size | Consequence |
|---|---:|---|
| `.vs/` | 3.69 GiB | IDE indices and IntelliSense rebuild |
| `Intermediate/` | 2.78 GiB | Build files, precompiled headers and registry caches rebuild |
| `Binaries/` | 0.21 GiB | C++ project must be rebuilt |
| `DerivedDataCache/` | 0.00 GiB | Derived data regenerates |

Rebuildable total, including generated solution files: **6.68 GiB**. This frees local disk space; it does not reduce a packaged game's size.

## Largest asset candidate groups

Only the listed candidate packages in these folders were found unreachable. Most folders also contain required assets: do not delete whole folders based on this table.

| Folder | Candidate packages | Candidate size |
|---|---:|---:|
| `Content/MedievalDungeon/Textures` | 35 | 521.52 MiB |
| `Content/Monster/Texture` | 16 | 203.59 MiB |
| `Content/Free_Spells/Demo` | 107 | 137.74 MiB |
| `Content/Monster/Demo` | 53 | 53.19 MiB |
| `Content/MedievalDungeon/Meshes` | 88 | 51.54 MiB |
| `Content/Free_Spells/VFX_Niagara` | 12 | 40.92 MiB |
| `Content/Knife_light/VFX` | 5 | 17.54 MiB |
| `Content/ParagonGrux/Characters` | 94 | 12.48 MiB |
| `Content/MedievalDungeon/Maps` | 2 | 11.79 MiB |
| `Content/MSPresets/MSTextures` | 21 | 9.67 MiB |
| `Content/Hammer/Hammer` | 4 | 4.43 MiB |
| `Content/Animations` | 12 | 4.21 MiB |
| `Content/Sword/Sword` | 4 | 3.64 MiB |
| `Content/Free_Spells/Map` | 2 | 3.04 MiB |
| `Content/LevelPrototyping/Interactable` | 12 | 1.95 MiB |
| `Content/MedievalDungeon/Materials` | 10 | 1.49 MiB |
| `Content/Free_Spells/Textures` | 5 | 1.22 MiB |
| `Content/MedievalDungeon/Blueprints` | 9 | 1.01 MiB |
| `Content/Variant_Combat/Blueprints` | 17 | 0.91 MiB |
| `Content/Knife_light/Maps` | 1 | 0.77 MiB |
| `Content/Monster/Materials` | 6 | 0.75 MiB |
| `Content/__ExternalActors__/Variant_Combat` | 141 | 0.67 MiB |
| `Content/__ExternalActors__/Variant_SideScrolling` | 126 | 0.62 MiB |
| `Content/__ExternalActors__/Variant_Platforming` | 147 | 0.62 MiB |
| `Content/LevelPrototyping/Meshes` | 7 | 0.56 MiB |

## Specific findings

- `Content/Free_Spells/Demo/`: all 136 packages in that subtree are outside detected runtime, test and authoring roots (382.37 MiB). This is the cleanest substantial imported demo-content candidate. Keep the live `VFX_Niagara` systems and their dependencies.
- `Content/Monster/Demo/`: 53 candidates (53.19 MiB), but **keep `Animations/AS_Idle_Monster` and `Animations/AS_Run_Monster`**. Those are live dependencies. Do not remove this entire directory.
- `Content/MedievalDungeon/`: 145 individual candidates, including 35 texture packages and 88 meshes. They include unused steps, stocks and torture-chair textures. The majority of this pack is used by the levels and must remain. Keep unused props you still intend to place in levels 2/3.
- `Content/Monster/Texture/`: 16 unused texture candidates, mostly alternative skins. Do not remove the entire texture folder or the active Monster mesh/materials.
- `Content/Knife_light/VFX/NE_attack02` is referenced by `BP_DevourCharacter` and **kept**. Other slash variants and the `CleaveSlash` copy are candidate assets; retain any you are still experimenting with.
- The requested devour, healing, Quake and buff-aura systems remain protected by native C++ references.
- Old animation experiments are separated as authoring-only, not mixed into the primary candidate list: Mauler_Footwork, Mauler_FullBody, older AbilityR leg variants, old BulwarkSpearCombo bakes/retarget setups, Attack_D_Med and Melee_C. Their source/import tools may still need them.
- `Content/Maps/_GENERATED/SudmansPC/Cylinder_E772C93F` alone is 128.10 MiB. It is a generated Modeling Mode mesh and is protected along with the other generated map assets, **not classified as unused**. Its intended use needs editor inspection before any deletion or mesh reduction.

## Other files

- `Saved/Logs`, `Saved/Crashes` and `Saved/ShaderDebugInfo` are optional diagnostics. Their exact file sizes are in non_asset_cleanup.csv.
- `Saved/Autosaves` contains about 494 MiB of recovery data. `Saved/MergeBackups` also contains incoming merge backups. Review/archive these; do not blindly delete Saved in full.
- `Tools/ui_png` (143.90 MiB), `Tools/sfx_wav` (40.11 MiB), `Tools/music_src` (18.95 MiB) and `Tools/sfx_out` (6.37 MiB) are source/reimport files. They are not runtime dependencies, but deleting them sacrifices the local art/audio regeneration workflow. Archive elsewhere if reducing the project workspace.
- `Content/Movies/MainMenuIntro.mp4` and `MainMenuIdle.mp4` are retained. Media file loads are not ordinary .uasset references.
- Source is only about 1 MiB. Template-looking C++ is still compiled into the module; removing it requires a separate class/reference review and saves little disk space.
- .git and its LFS/history storage were excluded. No Git history cleanup was attempted.

## Method and limits

The read-only Unreal Python commandlet exported hard/soft package dependencies, searchable-name dependencies, and hard/soft management references. The analysis added roots for native asset literals, formatted-path directory prefixes, configuration and always-cooked directories, all gameplay map external actors/objects, and optional test/import-script roots. Dependency closure, rather than a single incoming-reference count, determines candidate status.

Ten physical packages were absent from AssetData. The audit queried available package dependencies, supplemented their serialized literal /Game paths, and conservatively protected them. This fallback is not equivalent to loading and validating those maps. Dynamically assembled Blueprint strings, unsaved editor changes and future asset usage cannot be proven by this scan. The audit did not cook/package or run gameplay.

The UI and music folders are always cooked in DefaultGame.ini. UI/texture/audio paths assembled in code are conservatively retained, which can keep some genuinely unused assets out of this candidate list. Candidate sizes are source .uasset/package bytes, not expected packaged-size savings.

Delete selected asset candidates through Unreal's Content Browser, inspecting its reference warning, rather than deleting arbitrary .uasset files in Explorer. Validate the main menu, tutorial, levels 2/3, enemy classes, every player form, skills menu and VFX after any approved removal batch.

## Complete machine-readable reports

Reports are in `Saved/AssetAudit/`:

- `unreachable_candidates.csv`: every candidate package, exact file path, class, size and incoming-reference counts.
- `authoring_only.csv`: assets used only by import/animation-authoring workflows.
- `assets.csv`: the complete classified package inventory, including keep reasons for roots.
- `non_asset_cleanup.csv`: generated files, diagnostics, recovery backups and authoring sources, separated by category.
- `file_inventory.csv`, `registry.json`, `summary.json` and `RegistryAudit.log`: evidence and complete disk/dependency data.

Rerun with Tools/AuditProjectAssets.py in Unreal's Python commandlet, followed by `python Tools/AnalyzeProjectAssets.py`. Neither script deletes or saves game assets.
