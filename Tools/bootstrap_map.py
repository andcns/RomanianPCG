"""One-time starter map creation through Unreal's editor Python commandlet."""
import unreal

MAP = "/Game/RomanianPCG/Maps/L_Prototype"
if unreal.EditorAssetLibrary.does_asset_exist(MAP):
    raise RuntimeError("Prototype map already exists; refusing to overwrite it.")

world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
floor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, -50))
floor.set_actor_label("Prototype_Floor")
floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube.Cube"))
floor.set_actor_scale3d(unreal.Vector(20, 20, 1))
sun = actors.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 500), unreal.Rotator(-45, 0, 0))
sun.set_actor_label("Prototype_Sun")
actors.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 300))
actors.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0, 0, 150))
if not unreal.EditorLoadingAndSavingUtils.save_map(world, MAP):
    raise RuntimeError("Failed to save prototype map.")
unreal.log("ROMANIANPCG_BOOTSTRAP_OK")
