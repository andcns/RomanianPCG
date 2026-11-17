"""Disposable PIE: procedural New Journey, repeated explicit Tutorial, Settings apply/cancel.
Launch on LVL_MainMenu with -ExecutePythonScript=<this file>. No assets saved.
The caller must isolate or back up Saved/Config/*/GameUserSettings.ini when testing Apply.
"""
import unreal as u,json,time,traceback
from pathlib import Path
ROOT=Path(u.Paths.project_saved_dir())/'BoardValidation';ROOT.mkdir(parents=True,exist_ok=True)
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem);levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
assert editor.get_editor_world().get_name()=='LVL_MainMenu' and not levels.is_in_play_in_editor()
config=u.load_object(None,'/Script/RomanianPCG.Default__BoardNavigationSettings')
user=u.GameUserSettings.get_game_user_settings()
original=(user.get_fullscreen_mode(),user.get_frame_rate_limit(),user.get_overall_scalability_level())
u.EditorPythonScripting.set_keep_python_script_alive(True)
started=time.monotonic();stage='menu';case=0;previous_seed=None;tutorial_initial=None;frozen=None;wait_until=0
report={'passed':False,'runs':[],'checks':[]}
def check(label,ok):
 assert ok,(stage,label)
 report['checks'].append(label);u.log('Menu validation: '+label)
def settings():return (user.get_fullscreen_mode(),user.get_frame_rate_limit(),user.get_overall_scalability_level())
def run_for(world):
 return u.load_object(None,'/Script/Engine.Default__SubsystemBlueprintLibrary').call_method('GetGameInstanceSubsystem',args=(world,u.BoardRunSubsystem))
def finish(error=None):
 report['passed']=error is None
 if error:report['error']=error;u.log_error(error)
 user.set_frame_rate_limit(original[1]);user.apply_settings(False)
 (ROOT/'main-menu.json').write_text(json.dumps(report,indent=2))
 u.unregister_slate_post_tick_callback(handle);levels.editor_request_end_play()
 def stopped(_):
  if levels.is_in_play_in_editor():return
  u.unregister_slate_post_tick_callback(shutdown);u.SystemLibrary.quit_editor()
 shutdown=u.register_slate_post_tick_callback(stopped)
def tick(_):
 global stage,case,previous_seed,tutorial_initial,frozen,wait_until
 try:
  assert time.monotonic()-started<180,stage
  world=editor.get_game_world();p=world and u.GameplayStatics.get_player_controller(world,0)
  if not p:return
  run=run_for(world)
  if stage=='menu' and isinstance(p,u.MainMenuController):
   check('Menu has no gameplay pawn',not p.get_controlled_pawn())
   check('Menu does not generate board',not any(a.get_class().get_name()=='BP_BoardGenerator_C' for a in u.GameplayStatics.get_all_actors_of_class(world,u.Actor)))
   widgets=u.WidgetLibrary.get_all_widgets_of_class(world,u.MainMenuWidget,top_level_only=True)
   check('Exactly one menu widget',len(widgets)==1)
   w=widgets[0];check('Tutorial available every time',p.is_tutorial_available() and not p.is_starting_run())
   frozen=run.get_run_state().export_text()
   if case==0:
    before=settings();w.open_settings();check('Settings opens',w.is_settings_open())
    summary=str(w.get_settings_summary());w.cycle_display_mode();w.cycle_quality();w.cycle_frame_limit()
    check('Controls update draft',str(w.get_settings_summary())!=summary)
    check('Draft has no effect before Apply',settings()==before)
    w.close_settings(False);check('Back discards draft',not w.is_settings_open() and settings()==before)
    w.open_settings();w.cycle_frame_limit();w.close_settings(True)
    check('Apply commits frame limit',not w.is_settings_open() and user.get_frame_rate_limit()!=before[1])
    check('Settings never change run state',run.get_run_state().export_text()==frozen)
   wait_until=time.monotonic()+.25;stage='menu_idle'
  elif stage=='menu_idle' and time.monotonic()>wait_until:
   check('Menu leaves run clock/resources idle',isinstance(p,u.MainMenuController) and run.get_run_state().export_text()==frozen)
   if case in (1,2):p.start_tutorial();p.start_new_run();p.start_tutorial()
   else:p.start_new_run();p.start_tutorial();p.start_new_run()
   check('Duplicate starts blocked',p.is_starting_run());stage='board'
  elif stage=='board' and isinstance(p,u.BoardNavigationController) and p.is_navigation_ready():
   s=p.get_run_state();r=p.get_board_resources()
   check('Every journey resets clock and moves',s.moves_completed==0 and s.elapsed_time_units==0)
   check('Production starting Food/Bani',(r.food,r.bani)==(config.get_editor_property('StartingFood'),config.get_editor_property('StartingBani')))
   check('Normal inventory and capacity',len(s.owned_items)==3 and run.get_owned_item_capacity()==4 and not s.get_editor_property('bDebugInventoryActive'))
   check('Board playable with no leftover menu',bool(p.get_controlled_pawn() and p.get_available_destinations()) and not u.WidgetLibrary.get_all_widgets_of_class(world,u.MainMenuWidget,top_level_only=True))
   if case in (1,2):
    check('Explicit tutorial uses preset',s.seed==config.get_editor_property('TutorialSeed'))
    check('Tutorial uses locked tracks',all(list(s.get_editor_property(n))==list(t.days)[:len(s.get_editor_property(n))] for n,t in zip(['EarlyWeatherTrack','MiddleWeatherTrack','LateWeatherTrack'],config.get_editor_property('TutorialWeatherTracks'))))
    if tutorial_initial is None:tutorial_initial=s.export_text()
    else:check('Repeated Tutorial resets exact same starting state',s.export_text()==tutorial_initial)
   else:check('New Journey is procedural even before Tutorial',s.seed!=config.get_editor_property('TutorialSeed') and s.seed!=previous_seed)
   previous_seed=s.seed;report['runs'].append({'choice':'Tutorial' if case in (1,2) else 'New Journey','seed':s.seed,'food':r.food,'bani':r.bani})
   case+=1
   if case==4:finish();return
   u.GameplayStatics.open_level(world,u.Name('/Game/RomanianPCG/Maps/LVL_MainMenu'));stage='menu'
 except:finish(traceback.format_exc())
handle=u.register_slate_post_tick_callback(tick);levels.editor_request_begin_play()
