# Editing the Arsenal menu

Open `Content/Devour/UI/Menu/WBP_FormMenu` and select **Designer**. The completed layout now lives in this asset. You can drag, resize, restyle and add widgets; runtime code preserves the Designer tree.

## Layout and appearance

- Expand **ArsenalCanvas** in the Hierarchy. It uses a 1600 x 900 reference layout inside a Scale Box.
- Select a widget to change its Canvas Slot position/size, font, color, brush, padding or alignment in Details.
- Move **ArsenalPreviewFrame** to move the character panel. Its child **ArsenalTurntable** contains the pose settings.
- The form cards are **ArsenalForm0Frame** through **ArsenalForm3Frame**. Skill rows are **ArsenalSkill0** through **ArsenalSkill3**.
- The skill popup is **ArsenalSkillPopup**. It stays visible in Designer for editing and appears on hover during Play.
- Keep the existing names of interactive controls and dynamic labels: native behavior looks those widgets up by name. Additional decorative widgets can have any names.

The skills menu now reuses the main menu's `T_Menu_Logo`, the HUD's active/inactive form frames and normal/locked/equipped skill frames, the existing stone equip buttons, and `T_Divider`. The legacy tagline is hidden. This affects only the skills menu.

In WBP_FormMenu's **Class Defaults → Appearance**, **Use Game Artwork** controls this shared styling. **Logo Position** and **Logo Width** place the default logo at the top left, preserving the texture's aspect ratio. To place it directly in Designer, add an Image named **ArsenalLogo**, assign `T_Menu_Logo`, and set its Canvas Slot; the code preserves an existing widget with that name. The rest of the Designer hierarchy is retained.

## Poses: no C++ required

1. Select **ArsenalTurntable** in the Hierarchy.
2. In Details, expand **Character Preview**.
3. Set **Preview Form** to Executioner, Beast, Mauler or Bulwark. This chooses which form you see while editing.
4. Expand **Form Poses**, then the entry for that same form.
5. Choose an **Animation**. Use an animation compatible with the knight or the existing mannequin retarget setup. Leaving Animation empty uses the form's gameplay attack at **Attack Index** (0 = first).
6. Adjust **Pose Position** to scrub the pose visually: 0 = beginning, 0.5 = halfway, 1 = end.
7. Adjust **Starting Yaw** for the starting angle. Increase **Camera Distance** to zoom out; adjust **Camera Height** to move the aim up/down.
8. **Display Name**, **Description** and **Accent Color** control the selected form's heading, description and highlight. Static card labels can be edited directly in Designer.
9. Compile and Save. If the preview needs refreshing, use **Refresh Designer Pose** or Compile.

These are menu-only settings. They do not replace gameplay attack animations. Rotation Speed, also under Character Preview, controls drag sensitivity.

## Playing the menu

Tab opens/closes it in gameplay. Click a form or press 1-4 to inspect it; drag the character to rotate; R resets the view. Hover a skill to preview it, or click its row to pin/unpin the preview. Equip buttons respect unlocks; learned powers can be equipped with any weapon form. Esc or Return closes the screen.

Each skill row shows a prominent **RANK current / maximum** label in place of the short subtitle. Unlocked ranks are gold; locked skills say LOCKED, and fully ranked skills say MAX. The hover preview repeats the rank beside the skill name. These read the player's actual progression, independently of the inspected weapon form. The existing `ArsenalSkill0Subtitle` through `ArsenalSkill3Subtitle` widgets supply the rank labels; their Designer positions are preserved.

The font family is shared across the game: `DevourUIStyle.cpp` uses the main menu's IM Fell English TTF in `Content/Devour/UI/Fonts`. HUD text, menus, settings, story screens and tooltips all use it. Designer text sizes, spacing, outlines and colors remain per-label; the shared family is applied to widget instances before display. Applying the style again does not keep increasing text sizes. The font directory is already staged for packaged builds in `DefaultGame.ini`.

The existing `Devour/UI/FormMenuTest` map still opens the same widget. The older `BP_FormPreviewActor` and `WBP_FormPreview` are not used for the character display anymore.

## Skill previews

When no recorded clip is available, the menu demonstrates the actual power and attacks in an isolated, disposable arena. It does not change the player's progression and has no audio playback.

Feast's live demo supplies a forward steering input before activating the real power, so its dash approaches the targets instead of using the idle backward dash. Its camera includes the dash path, and follow-up attacks wait until the dash finishes. Gameplay dash behavior is unchanged.

Optional silent H.264 MP4 files can be placed in `Content/Movies/SkillPreviews/`: `Cleave.mp4`, `Feast.mp4`, `Quake.mp4` and `Carapace.mp4`. Missing or failed clips fall back to the live demonstration.

## Implementation and validation

`DevourFormMenu.cpp` binds input and data to the saved Designer widgets. Its BuildPage function is only a bootstrap for migration/native fallback, not a replacement for the saved layout. `DevourPosePreview.cpp` applies menu pose presets. `DevourSkillPreview.cpp` simulates hover previews.

The widget before conversion is backed up in `Saved/Automation/FormMenuBeforeDesigner`. The original hand-built widgets are also preserved in `Saved/Automation/FormMenuBeforeCompletion`.

Tests: `Devour.UI.FormMenu`, `Devour.UI.FormMenuDesigner`, `Devour.UI.FormMenuOwnership`, and `Devour.HUD.HealthPowerAndAberrations`. The Designer test verifies that edited positions/text survive runtime construction, custom pose clips are applied, pose property edits refresh the Designer image, and Designer text references saved font assets. Captures are in `Saved/Automation/FormMenu`.
