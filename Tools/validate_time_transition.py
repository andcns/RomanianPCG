"""PIE checks for visual time transitions. Open the board map before running."""
import unreal as u, json, time, traceback
from pathlib import Path
ROOT=Path(u.Paths.project_saved_dir())/'BoardValidation'
ROOT.mkdir(parents=True,exist_ok=True)
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem);levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
u.EditorPythonScripting.set_keep_python_script_alive(True)
report={'passed':False,'time_checks':[],'visual_only':True}
settings=u.load_object(None,'/Script/RomanianPCG.Default__BoardNavigationSettings')
original_speed=settings.get_editor_property('TravelSpeed')
settings.set_editor_property('TravelSpeed',100000.)
started=time.monotonic(); stage='board'; wait_until=0; samples=[]
def subsystem(world,cls):
 return u.load_object(None,'/Script/Engine.Default__SubsystemBlueprintLibrary').call_method('GetWorldSubsystem',args=(world,cls))
def actor(world,name):
 return next(a for a in u.GameplayStatics.get_all_actors_of_class(world,u.Actor) if a.get_class().get_name()==name)
def finish(error=None):
 settings.set_editor_property('TravelSpeed',original_speed)
 if error: report['error']=error;u.log_error(error)
 else:report['passed']=True
 json.dump(report,open(ROOT/'time-transition.json','w'),indent=2)
 u.unregister_slate_post_tick_callback(handle)
 levels.editor_request_end_play()
 def quit_stopped(_):
  if levels.is_in_play_in_editor():return
  u.unregister_slate_post_tick_callback(shutdown)
  if globals().get('QUIT_TEST_EDITOR'):u.SystemLibrary.quit_editor()
 shutdown=u.register_slate_post_tick_callback(quit_stopped)
def tick(_):
 global stage,wait_until,samples,transition,light,conditions,original_state,player
 try:
  assert time.monotonic()-started<120,stage
  world=editor.get_game_world()
  if not world:return
  player=u.GameplayStatics.get_player_controller(world,0)
  if not isinstance(player,u.BoardNavigationController) or not player.is_navigation_ready():return
  if stage=='board':
   transition=subsystem(world,u.BoardVisualTransition)
   light=actor(world,'BP_LightingController_C')
   conditions=player.get_travel_turn();conditions.set_editor_property('Phase',u.BoardTimePhase.MORNING)
   transition.request(conditions,True)
   original_state=player.get_run_state().export_text()
   wait_until=time.monotonic()+1.5;stage='settle'
  elif stage=='settle' and time.monotonic()>wait_until:
   assert not transition.is_transition_active()
   conditions.set_editor_property('Phase',u.BoardTimePhase.NOON)
   transition.request(conditions,True)
   assert transition.is_transition_active()
   assert light.get_editor_property('PreviewTimePhase')==0,'Preset applied before black'
   samples=[];stage='closing'
  elif stage=='closing':
   fraction=transition.get_open_fraction();phase=light.get_editor_property('PreviewTimePhase')
   samples.append([round(fraction,4),phase])
   if phase==1:
    assert fraction==0,'Preset changed while visible'
    stage='opening'
  elif stage=='opening':
   fraction=transition.get_open_fraction();samples.append([round(fraction,4),light.get_editor_property('PreviewTimePhase')])
   if not transition.is_transition_active():
    assert fraction==1
    assert player.get_run_state().export_text()==original_state,'Visual transition changed run state'
    report['time_checks'].append({'case':'board morning to noon','covered_before_change':True,'frames':samples,'run_unchanged':True})
    transition.request(conditions,True)
    assert not transition.is_transition_active(),'Repeated conditions flashed'
    conditions.set_editor_property('Weather',u.BoardWeather.RAIN)
    transition.request(conditions,True)
    assert not transition.is_transition_active(),'Weather-only update flashed'
    # The biome uses one DayPreset through Morning/Noon/Afternoon.
    conditions.set_editor_property('Phase',u.BoardTimePhase.AFTERNOON)
    transition.request(conditions,False)
    stage='biome_settle';wait_until=time.monotonic()+2.5
  elif stage=='biome_settle' and time.monotonic()>wait_until:
   assert not transition.is_transition_active()
   conditions.set_editor_property('Phase',u.BoardTimePhase.MORNING)
   transition.request(conditions,False)
   assert not transition.is_transition_active(),'Same day visual preset flashed'
   conditions.set_editor_property('Phase',u.BoardTimePhase.EVENING)
   transition.request(conditions,False)
   assert transition.is_transition_active()
   stage='night';wait_until=time.monotonic()+2.5
  elif stage=='night' and time.monotonic()>wait_until:
   assert not transition.is_transition_active()
   assert player.get_run_state().export_text()==original_state
   report['time_checks'].append({'case':'biome shared day preset / night','same_preset_no_flash':True,'night_animated':True,'run_unchanged':True})
   conditions.set_editor_property('Phase',u.BoardTimePhase.MORNING)
   transition.request(conditions,False)
   conditions.set_editor_property('Phase',u.BoardTimePhase.AFTERNOON)
   transition.request(conditions,False)
   stage='latest';wait_until=time.monotonic()+2.5
  elif stage=='latest' and time.monotonic()>wait_until:
   assert not transition.is_transition_active()
   assert light.get_editor_property('PreviewTimePhase')==2,'Rapid requests did not apply latest snapshot'
   assert player.get_run_state().export_text()==original_state
   report['time_checks'].append({'case':'rapid updates','latest_snapshot_applied':True,'run_unchanged':True})
   finish()
 except:finish(traceback.format_exc())
handle=u.register_slate_post_tick_callback(tick)
levels.editor_request_begin_play()

