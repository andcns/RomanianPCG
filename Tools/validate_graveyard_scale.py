"""Validate the 0.8 Graveyard footprint without saving assets.
Use a disposable editor: -ExecutePythonScript=<this file> -GraveyardScaleCheck=geometry|walk|live.
Geometry/walk start on LVL_Biome_Graveyard; live starts on LVL_MainMenu.
Reports go to Saved/BoardValidation/GraveyardScale. Python cache files are not written.
"""
import sys,re,json,time
from pathlib import Path
sys.dont_write_bytecode=True
import unreal as u
root=Path(u.Paths.project_dir()).parent;out=root/'RomanianPCG/Saved/BoardValidation/GraveyardScale';out.mkdir(exist_ok=True)
sys.path.insert(0,str(root/'Tools/GraveyardFootprint'))
match=re.search(r'-GraveyardScaleCheck=(geometry|walk|live)(?:\s|$)',u.SystemLibrary.get_command_line());assert match
mode=match[1];levels=u.get_editor_subsystem(u.LevelEditorSubsystem);editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
assert not levels.is_in_play_in_editor()
u.EditorPythonScripting.set_keep_python_script_alive(True)
if mode=='live':
 source=root/'Tools/validate_arcade_progression.py';ns={'__file__':str(source),'QUIT_TEST_EDITOR':True}
 exec(compile(source.read_text(encoding='utf-8-sig'),str(source),'exec'),ns)
 original_check=ns['check'];samples=[]
 def check(label,ok):
  original_check(label,ok)
  if label=='Existing generator receives persisted distinct-layout seed':
   world=editor.get_game_world();p=u.GameplayStatics.get_player_controller(world,0)
   gen=next(a for a in u.GameplayStatics.get_all_actors_of_class(world,u.Actor) if a.get_class().get_name()=='BP_GraveyardBiomeGenerator_C')
   exits=u.GameplayStatics.get_all_actors_with_tag(world,u.Name('Graveyard.EncounterExit'));assert len(exits)==1
   scale=gen.get_actor_scale3d();pawn=p.get_controlled_pawn()
   original_check('Live Graveyard is uniformly 20 percent smaller',(scale-u.Vector(.8,.8,.8)).length()<.0001)
   original_check('Exit trigger inherits biome scale',(exits[0].get_actor_scale3d()-scale).length()<.0001)
   original_check('Player remains full sized',(pawn.get_actor_scale3d()-u.Vector(1,1,1)).length()<.0001)
   samples.append({'seed':gen.get_editor_property('Seed'),'layout':gen.get_editor_property('LayoutVariant'),'biome_scale':list(scale.to_tuple()),'exit_scale':list(exits[0].get_actor_scale3d().to_tuple()),'pawn_scale':list(pawn.get_actor_scale3d().to_tuple())})
   (out/'live-scale.json').write_text(json.dumps({'samples':samples},indent=2))
 ns['check']=check
else:
 source=root/'Tools/GraveyardFootprint'/('validate.py' if mode=='geometry' else 'play_walk.py')
 ns={'__file__':str(source),'QUIT_TEST_EDITOR':True}
 gen=next(a for a in u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors() if a.get_class().get_name()=='BP_GraveyardBiomeGenerator_C')
 assert (gen.get_actor_scale3d()-u.Vector(.8,.8,.8)).length()<.0001,'Saved map scale must be 0.8'
 exec(compile(source.read_text(encoding='utf-8-sig'),str(source),'exec'),ns)
 ns['ROOT']=out
 original_finish=ns['finish']
 def finish(error=None):
  ns['_scale_finished']=True
  if ns.get('_scale_monitor') is not None:u.unregister_slate_post_tick_callback(ns['_scale_monitor'])
  original_finish(error)
  if mode=='geometry':u.SystemLibrary.quit_editor();return
  def stopped(_):
   if levels.is_in_play_in_editor():return
   u.unregister_slate_post_tick_callback(shutdown);u.SystemLibrary.quit_editor()
  shutdown=u.register_slate_post_tick_callback(stopped)
 ns['finish']=finish

 if mode=='walk':
  progress={'last':0,'started':time.monotonic()}
  def monitor(_):
   if ns.get('_scale_finished'):return
   now=time.monotonic()
   if now-progress['last']<5:return
   progress['last']=now;world=editor.get_game_world()
   player=u.GameplayStatics.get_player_controller(world,0) if world else None
   pawn=player.get_controlled_pawn() if player else None
   status={'phase':ns.get('phase'),'layout_index':ns.get('index'),'route_index':ns.get('route_index'),'waypoint':ns.get('point_index'),'completed_layouts':len(ns['report']['cases']),'pawn_spawned':bool(pawn)}
   (out/'walk-progress.json').write_text(json.dumps(status,indent=2))
   if now-progress['started']>15 and levels.is_in_play_in_editor() and not pawn:
    finish('Preview character did not spawn within 15 seconds.')
  ns['_scale_monitor']=u.register_slate_post_tick_callback(monitor)
