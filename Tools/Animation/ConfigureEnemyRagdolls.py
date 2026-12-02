"""Use full-body ragdoll deaths on the Rogue and Monster enemy Blueprints."""
import unreal

specs = [
    ('Beast', '/Game/Fab/Rogue_Character_Model/rogue_all_PhysicsAsset'),
    ('Executioner', '/Game/Monster/Mesh/PHYS_Monster_PhysicsAsset'),
]
for name, physics_path in specs:
    bp = unreal.load_asset('/Game/Devour/Blueprints/Enemies/BP_Enemy_'+name)
    physics = unreal.load_asset(physics_path)
    assert bp and physics
    cdo = unreal.get_default_object(bp.generated_class())
    mesh = cdo.get_component_by_class(unreal.SkeletalMeshComponent)
    mesh.set_editor_property('physics_asset_override', physics)
    anim_set = cdo.get_editor_property('anim_set')
    anim_set.death = None
    cdo.set_editor_property('anim_set', anim_set)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp, False)
    print('ENEMY_RAGDOLL_CONFIGURED', name, physics_path)
