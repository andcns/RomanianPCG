"""Open LVL_MainMenu and run to verify menu-only startup and two fresh runs."""
import unreal as u,json,time,traceback
from pathlib import Path
ROOT=Path(u.Paths.project_saved_dir())/'BoardValidation';ROOT.mkdir(parents=True,exist_ok=True)
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem);levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
assert editor.get_editor_world().get_name()=='LVL_MainMenu'
assert not levels.is_in_play_in_editor()
u.EditorPythonScripting.set_keep_python_script_alive(True)
started=time.monotonic();stage='menu';case=0;previous_seed=None;frozen=None;wait_until=0
report={'passed':False,'runs':[]}
def run_for(world):
 return u.load_object(None,'/Script/Engine.Default__SubsystemBlueprintLibrary').call_method('GetGameInstanceSubsystem',args=(world,u.BoardRunSubsystem))
def finish(error=None):
 if error:report['error']=error;u.log_error(error)
 else:report['passed']=True
 json.dump(report,open(ROOT/'main-menu.json','w'),indent=2)
 u.unregister_slate_post_tick_callback(handle);levels.editor_request_end_play()
 def stopped(_):
  if levels.is_in_play_in_editor():return
  u.unregister_slate_post_tick_callback(shutdown)
  if globals().get('QUIT_TEST_EDITOR'):u.SystemLibrary.quit_editor()
 shutdown=u.register_slate_post_tick_callback(stopped)
def tick(_):
 global stage,case,previous_seed,frozen,wait_until
 try:
  assert time.monotonic()-started<100,stage
  world=editor.get_game_world();p=world and u.GameplayStatics.get_player_controller(world,0)
  if not p:return
  run=run_for(world)
  if stage=='menu' and isinstance(p,u.MainMenuController):
   assert not p.get_controlled_pawn(),'Menu spawned a gameplay pawn'
   assert not any(a.get_class().get_name()=='BP_BoardGenerator_C' for a in u.GameplayStatics.get_all_actors_of_class(world,u.Actor)),'Menu generated the board'
   widgets=u.WidgetLibrary.get_all_widgets_of_class(world,u.MainMenuWidget,top_level_only=True)
   assert len(widgets)==1
   assert not p.is_starting_run()
   if case==0:assert run.get_run_state().moves_completed==0 and run.get_run_state().elapsed_time_units==0
   frozen=run.get_run_state().export_text();wait_until=time.monotonic()+.5;stage='menu_idle'
  elif stage=='menu_idle' and time.monotonic()>wait_until:
   assert isinstance(p,u.MainMenuController) and run.get_run_state().export_text()==frozen,'Menu advanced run state'
   p.start_new_run();p.start_new_run();assert p.is_starting_run();stage='board'
  elif stage=='board' and isinstance(p,u.BoardNavigationController) and p.is_navigation_ready():
   state=p.get_run_state();resources=p.get_board_resources()
   assert state.moves_completed==0 and state.elapsed_time_units==0
   assert (resources.food,resources.bani)==(30,10)
   assert p.get_controlled_pawn() and p.get_available_destinations()
   assert not u.WidgetLibrary.get_all_widgets_of_class(world,u.MainMenuWidget,top_level_only=True),'Menu persisted over the board'
   assert previous_seed is None or p.get_board_seed()!=previous_seed,'New Run reused the previous seed'
   previous_seed=p.get_board_seed();report['runs'].append({'seed':previous_seed,'moves':0,'food':resources.food,'bani':resources.bani,'board_ready':True})
   case+=1
   if case==2:finish();return
   u.GameplayStatics.open_level(world,u.Name('/Game/RomanianPCG/Maps/LVL_MainMenu'));stage='menu'
 except:finish(traceback.format_exc())
handle=u.register_slate_post_tick_callback(tick);levels.editor_request_begin_play()
