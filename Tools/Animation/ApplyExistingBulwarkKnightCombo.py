"""Assign the user's already-retargeted knight clips; never edit/retarget them."""
import json
from pathlib import Path
import unreal

bp=unreal.load_asset('/Game/Devour/Blueprints/BP_DevourCharacter')
player=unreal.get_default_object(bp.generated_class())
forms=player.get_component_by_class(unreal.DevourFormComponent)
attacks=[unreal.load_asset('/Game/Animations/Bulwark_Thrust_'+n) for n in ['Low','Mid']]
knight=unreal.load_asset('/Game/Devour/Characters/MedievalKnight/SK_MedievalKnight')
skeleton=knight.get_editor_property('skeleton')
assert all(a and a.get_editor_property('skeleton')==skeleton for a in attacks)
forms.set_editor_property('bulwark_attack_sequences',attacks)
# The previous generated returns belong to the mannequin, not these knight clips.
recoveries=forms.get_editor_property('combo_recoveries')
bulwark=recoveries[unreal.DevourForm.BULWARK]
bulwark.sequences=[]
recoveries[unreal.DevourForm.BULWARK]=bulwark
forms.set_editor_property('combo_recoveries',recoveries)
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
current=unreal.get_default_object(bp.generated_class()).get_component_by_class(unreal.DevourFormComponent)
assert list(current.get_editor_property('bulwark_attack_sequences'))==attacks
report={'attacks':[a.get_path_name() for a in attacks],'skeleton':skeleton.get_path_name(),
        'durations':[a.get_play_length() for a in attacks],'retargeted':False}
Path(unreal.Paths.project_saved_dir(),'Logs','ExistingKnightBulwarkCombo.json').write_text(json.dumps(report,indent=2))
unreal.log('EXISTING_KNIGHT_BULWARK_COMBO_APPLIED '+json.dumps(report))
