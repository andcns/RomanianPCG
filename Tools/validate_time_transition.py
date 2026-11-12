"""PIE checks for visual time transitions. Open the board map before running."""
import unreal as u, json, time, traceback
from pathlib import Path
ROOT=Path(u.Paths.project_saved_dir())/'BoardValidation'
ROOT.mkdir(parents=True,exist_ok=True)
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem);levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
u.EditorPythonScripting.set_keep_python_script_alive(True)
report={'passed':False,'time_checks':[],'time_logic_preserved':True}
settings=u.load_object(None,'/Script/RomanianPCG.Default__BoardNavigationSettings')
test_settings={'TravelSpeed':100000.,'bEnableGraveyardEncounter':False,'TravelNodeWeight':100,'RumorNodeWeight':0,'EncounterNodeWeight':0,
               'LateTravelNodeWeight':100,'LateRumorNodeWeight':0,'LateEncounterNodeWeight':0}
original_settings={key:settings.get_editor_property(key) for key in test_settings}
for key,value in test_settings.items():settings.set_editor_property(key,value)
started=time.monotonic(); stage='board'; wait_until=0; samples=[]; black_started=None
def subsystem(world,cls):
 return u.load_object(None,'/Script/Engine.Default__SubsystemBlueprintLibrary').call_method('GetWorldSubsystem',args=(world,cls))
def actor(world,name):
 return next(a for a in u.GameplayStatics.get_all_actors_of_class(world,u.Actor) if a.get_class().get_name()==name)
def finish(error=None):
 for key,value in original_settings.items():settings.set_editor_property(key,value)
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
 global stage,wait_until,samples,transition,light,conditions,original_state,player,black_started,travel_start,pause_state,pause_location,pause_started,move_cost,elapsed_before,moving_pawn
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
   wait_until=time.monotonic()+4.5;stage='settle'
  elif stage=='settle' and time.monotonic()>wait_until:
   assert not transition.is_transition_active()
   conditions.set_editor_property('Phase',u.BoardTimePhase.NOON)
   transition.request(conditions,True)
   assert transition.is_transition_active()
   assert player.is_time_transition_paused()
   choices=player.get_available_destinations()
   if choices:assert not player.select_destination(choices[0].node_id),'Pawn accepted a journey under the iris'
   assert light.get_editor_property('PreviewTimePhase')==0,'Preset applied before black'
   samples=[];black_started=None;stage='closing'
  elif stage=='closing':
   fraction=transition.get_open_fraction();phase=light.get_editor_property('PreviewTimePhase')
   samples.append([round(fraction,4),phase])
   if phase==1:
    assert fraction==0,'Preset changed while visible'
    black_started=time.monotonic()
    stage='opening'
  elif stage=='opening':
   fraction=transition.get_open_fraction();samples.append([round(fraction,4),light.get_editor_property('PreviewTimePhase')])
   if fraction>0 and black_started is not None:
    assert time.monotonic()-black_started>=1.75,'Dark/text hold was shorter than 1.8 seconds'
    black_started=None
   if not transition.is_transition_active():
    assert fraction==1
    assert not player.is_time_transition_paused()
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
    stage='biome_settle';wait_until=time.monotonic()+4.5
  elif stage=='biome_settle' and time.monotonic()>wait_until:
   assert not transition.is_transition_active()
   conditions.set_editor_property('Phase',u.BoardTimePhase.MORNING)
   transition.request(conditions,False)
   assert not transition.is_transition_active(),'Same day visual preset flashed'
   conditions.set_editor_property('Phase',u.BoardTimePhase.EVENING)
   transition.request(conditions,False)
   assert transition.is_transition_active()
   stage='night';wait_until=time.monotonic()+4.5
  elif stage=='night' and time.monotonic()>wait_until:
   assert not transition.is_transition_active()
   assert player.get_run_state().export_text()==original_state
   report['time_checks'].append({'case':'biome shared day preset / night','same_preset_no_flash':True,'night_animated':True,'run_unchanged':True})
   conditions.set_editor_property('Phase',u.BoardTimePhase.MORNING)
   transition.request(conditions,False)
   conditions.set_editor_property('Phase',u.BoardTimePhase.AFTERNOON)
   transition.request(conditions,False)
   stage='latest';wait_until=time.monotonic()+4.5
  elif stage=='latest' and time.monotonic()>wait_until:
   assert not transition.is_transition_active()
   assert light.get_editor_property('PreviewTimePhase')==2,'Rapid requests did not apply latest snapshot'
   assert player.get_run_state().export_text()==original_state
   report['time_checks'].append({'case':'rapid updates','latest_snapshot_applied':True,'run_unchanged':True})
   # Restore the actual conditions before testing a real committed journey.
   conditions=player.get_travel_turn()
   transition.request(conditions,True)
   stage='travel_ready';wait_until=time.monotonic()+4.5
  elif stage=='travel_ready' and time.monotonic()>wait_until:
   assert not transition.is_transition_active()
   settings.set_editor_property('TravelSpeed',200.)
   options=player.get_available_destinations();assert options
   move_cost=player.get_destination_cost(options[0].node_id)
   elapsed_before=player.get_run_state().elapsed_time_units
   moving_pawn=player.get_controlled_pawn();travel_start=moving_pawn.get_actor_location()
   assert player.select_destination(options[0].node_id)
   stage='moving'
  elif stage=='moving':
   assert player.is_travelling()
   if (moving_pawn.get_actor_location()-travel_start).length()<10:return
   assert moving_pawn.get_component_by_class(u.SkeletalMeshComponent).get_anim_instance().get_current_active_montage(),'Walk animation did not start'
   conditions=player.get_travel_turn()
   conditions.set_editor_property('Phase',u.BoardTimePhase.EVENING)
   pause_location=moving_pawn.get_actor_location();pause_state=player.get_run_state().export_text()
   pause_started=time.monotonic()
   transition.request(conditions,True)
   assert player.is_time_transition_paused() and player.is_move_input_ignored()
   assert transition.get_open_fraction()==1,'Iris started before the pawn could settle'
   stage='travel_paused'
  elif stage=='travel_paused':
   if transition.is_transition_active():
    assert player.is_time_transition_paused()
    assert (moving_pawn.get_actor_location()-pause_location).length()<.01,'Pawn moved during the iris'
    assert player.get_run_state().export_text()==pause_state,'Pause charged time or resources'
    assert player.is_travelling(),'Committed road was discarded'
    if time.monotonic()-pause_started>.3:
     assert not moving_pawn.get_component_by_class(u.SkeletalMeshComponent).get_anim_instance().get_current_active_montage(),'Walk animation continued under the iris'
    assert not player.select_destination(-1)
    return
   assert time.monotonic()-pause_started>=3.4,'Transition did not use the longer timings'
   assert not player.is_time_transition_paused() and not player.is_move_input_ignored()
   assert moving_pawn.get_component_by_class(u.SkeletalMeshComponent).get_anim_instance().get_current_active_montage(),'Walk animation did not resume'
   settings.set_editor_property('TravelSpeed',100000.)
   stage='travel_resumed'
  elif stage=='travel_resumed':
   if player.is_travelling():return
   assert player.get_run_state().elapsed_time_units==elapsed_before+move_cost,'Journey was charged more than once'
   assert (moving_pawn.get_actor_location()-pause_location).length()>10,'Pawn did not resume after reopening'
   report['time_checks'].append({'case':'moving pawn','stopped_before_closing':True,'stationary_through_reopening':True,'resumed_same_road':True,'charged_once':True})
   finish()
 except:finish(traceback.format_exc())
handle=u.register_slate_post_tick_callback(tick)
levels.editor_request_begin_play()

