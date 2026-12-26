"""Create the partitioned level once. Never replace a designer's map."""
import unreal as u
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
worlds=u.get_editor_subsystem(u.UnrealEditorSubsystem)
path='/Game/Maps/TestPad'
if u.EditorAssetLibrary.does_asset_exist(path):
    assert levels.load_level(path)
else:
    assert levels.new_level(path,True)
world=worlds.get_editor_world()
for cls,name,pos in [(u.RivPad,'Test circuit | 100 m',u.Vector(0,0,0)),
                     (u.PlayerStart,'Start grid',u.Vector(-3400,0,100))]:
    if not any(isinstance(a,cls) for a in actors.get_all_level_actors()):
        a=actors.spawn_actor_from_class(cls,pos)
        a.set_actor_label(name)
        a.set_editor_property('is_spatially_loaded',False)
levels.save_current_level()
u.EditorLoadingAndSavingUtils.save_dirty_packages(True,True)
u.log('RIVWAY_MAP_PASS '+str(world.get_path_name()))
