# Player visual effects

Build DevourEditor and reopen Unreal after these C++ changes. BP_DevourCharacter inherits a new **VisualEffects** component. Select it in Components to edit the Niagara systems, effect scales and burst/healing durations. No level or Blueprint assets were changed for this setup.

- Successful devour: `NS_Free_Spells_LevelUp` follows the player at their feet.
- Actual health restored by Heal(): `NS_Free_Spells_Buff_Healing`. Repeated healing refreshes one effect for Healing Duration; it does not stack emitters. Maximum-health bonuses and healing at full health do not trigger it.
- Quake impact: `NS_Free_Spells_Explosion` appears at the committed damage area's center, projected onto the floor. It plays even on a whiff, after charging completes.
- Cleave's timed buff: `NS_Free_Spells_Aura_Fire`.
- Feast's timed buff: `NS_Free_Spells_Aura_Air`.
- Quake channel: `NS_Free_Spells_Aura_Lightning`, removed when the slam resolves.

Buff auras follow the active aberration, independently of the equipped weapon or the currently selected power. They end with the active effect. Death and actor teardown remove all effects. Finite aura systems replay while their buff is active. Burst lifetimes cap accidentally looping assets. Carapace is instantaneous and does not receive a persistent buff aura by default.

The existing Cleave slash Blueprint hookup is untouched. Gameplay and the menu's live skill demonstrations use the same player component; recorded videos must be re-recorded to show these effects. The static posed-character capture does not include these Niagara components.

This change adds the Niagara module dependency and an OnHealed delegate on the health component. It does not change damage, healing amounts, ability duration or cooldown tuning. Build/runtime verification is left to the user, per their requested workflow.
