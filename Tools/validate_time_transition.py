"""PIE regression: caption-only time changes, continuous lighting, and a paused pawn."""
import unreal as u,json,time,traceback,re
from pathlib import Path
ROOT=Path(u.Paths.project_saved_dir())/'BoardValidation';ROOT.mkdir(parents=True,exist_ok=True)
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem);levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
u.EditorPythonScripting.set_keep_python_script_alive(True)
settings=u.load_object(None,'/Script/RomanianPCG.Default__BoardNavigationSettings')
test_settings={'TravelSpeed':200.,'bEnableGraveyardEncounter':False,'TravelNodeWeight':100,'RumorNodeWeight':0,'EncounterNodeWeight':0,
               'LateTravelNodeWeight':100,'LateRumorNodeWeight':0,'LateEncounterNodeWeight':0}
original={k:settings.get_editor_property(k) for k in test_settings}
for k,v in test_settings.items():settings.set_editor_property(k,v)
report={'passed':False,'checks':[]};started=time.monotonic();stage='start';samples=[]
def sub(world,cls):
 return u.load_object(None,'/Script/Engine.Default__SubsystemBlueprintLibrary').call_method('GetWorldSubsystem',args=(world,cls))
def lighting():
 sun=light.get_editor_property('SunLightRef').get_component_by_class(u.LightComponent)
 mid=light.get_editor_property('boardBackdropMID')
 return {'sun':sun.get_editor_property('Intensity'),'brightness':mid.call_method('K2_GetScalarParameterValue',args=('Brightness',))}
def expected(preset,brightness):
 text=light.get_editor_property(preset).export_text()
 return {'sun':float(re.search(r'DirectionalIntensity_[^=]+=([-0-9.]+)',text).group(1)),
         'brightness':light.get_editor_property(brightness)}
def finish(error=None):
 for k,v in original.items():settings.set_editor_property(k,v)
 if error:report['error']=error;u.log_error(error)
 else:report['passed']=True
 json.dump(report,open(ROOT/'time-transition.json','w'),indent=2)
 u.unregister_slate_post_tick_callback(handle);levels.editor_request_end_play()
 def done(_):
  if levels.is_in_play_in_editor():return
  u.unregister_slate_post_tick_callback(shutdown)
  if globals().get('QUIT_TEST_EDITOR'):u.SystemLibrary.quit_editor()
 shutdown=u.register_slate_post_tick_callback(done)
def tick(_):
 global stage,light,transition,conditions,frozen,source,target,samples,wait_until,pawn,start_position,pause_position,pause_state,move_cost,elapsed_before,phase_started,retargeted
 try:
  assert time.monotonic()-started<100,stage
  world=editor.get_game_world();player=world and u.GameplayStatics.get_player_controller(world,0)
  if not isinstance(player,u.BoardNavigationController) or not player.is_navigation_ready():return
  if stage=='start':
   light=next(a for a in u.GameplayStatics.get_all_actors_of_class(world,u.Actor) if a.get_class().get_name()=='BP_LightingController_C')
   transition=sub(world,u.BoardVisualTransition)
   conditions=player.get_travel_turn();conditions.set_editor_property('Phase',u.BoardTimePhase.MORNING);conditions.set_editor_property('Weather',u.BoardWeather.CLEAR)
   transition.request(conditions,True);wait_until=time.monotonic()+3;stage='settle'
  elif stage=='settle' and time.monotonic()>wait_until:
   assert not transition.is_transition_active()
   frozen=player.get_run_state().export_text();source=lighting();target=expected('BoardLunchPreset','BoardLunchBrightness')
   conditions.set_editor_property('Phase',u.BoardTimePhase.NOON);transition.request(conditions,True)
   assert transition.is_transition_active() and player.is_time_transition_paused()
   assert abs(lighting()['sun']-source['sun'])<.01 and abs(lighting()['brightness']-source['brightness'])<.001,'Lighting snapped when requested'
   samples=[];stage='blend'
  elif stage=='blend':
   assert transition.get_open_fraction()==1,'Time change covered the screen'
   value=lighting();progress=transition.get_blend_progress();opacity=transition.get_caption_opacity()
   samples.append({'progress':progress,'opacity':opacity,**value})
   assert player.get_run_state().export_text()==frozen
   for key in ('sun','brightness'):
    assert min(source[key],target[key])-.01<=value[key]<=max(source[key],target[key])+.01,(key,value,source,target)
   if transition.is_transition_active():
    assert player.is_time_transition_paused() and player.is_move_input_ignored();return
   assert abs(value['sun']-target['sun'])<.01 and abs(value['brightness']-target['brightness'])<.001
   assert any(.15<s['progress']<.85 and min(source['brightness'],target['brightness'])+.01<s['brightness']<max(source['brightness'],target['brightness'])-.01 for s in samples),'Backdrop had no intermediate values'
   assert max(s['opacity'] for s in samples)>.95 and samples[-1]['opacity']==0
   assert not player.is_time_transition_paused() and not player.is_move_input_ignored()
   report['checks'].append({'case':'morning to noon','no_black':True,'lighting_interpolated':True,'caption_faded':True,'paused':True,'run_unchanged':True,'frames':samples})
   transition.request(conditions,True);assert not transition.is_transition_active()
   conditions.set_editor_property('Weather',u.BoardWeather.RAIN);transition.request(conditions,True);assert not transition.is_transition_active()
   # Restore actual conditions before a real journey.
   conditions=player.get_travel_turn();transition.request(conditions,True);stage='travel_ready'
  elif stage=='travel_ready' and not transition.is_transition_active():
   options=player.get_available_destinations();assert options
   pawn=player.get_controlled_pawn();start_position=pawn.get_actor_location()
   move_cost=player.get_destination_cost(options[0].node_id);elapsed_before=player.get_run_state().elapsed_time_units
   assert player.select_destination(options[0].node_id);stage='moving'
  elif stage=='moving':
   if (pawn.get_actor_location()-start_position).length()<10:return
   pause_position=pawn.get_actor_location();pause_state=player.get_run_state().export_text()
   conditions=player.get_travel_turn();conditions.set_editor_property('Phase',u.BoardTimePhase.EVENING);transition.request(conditions,True)
   phase_started=time.monotonic();retargeted=False;stage='paused'
  elif stage=='paused':
   if transition.is_transition_active():
    assert transition.get_open_fraction()==1 and player.is_time_transition_paused()
    assert (pawn.get_actor_location()-pause_position).length()<.01
    assert player.get_run_state().export_text()==pause_state
    if time.monotonic()-phase_started>.3:
     assert not pawn.get_component_by_class(u.SkeletalMeshComponent).get_anim_instance().get_current_active_montage()
    if transition.get_blend_progress()>.3 and not retargeted:
     before=lighting();conditions.set_editor_property('Phase',u.BoardTimePhase.AFTERNOON);transition.request(conditions,True)
     after=lighting();assert abs(after['brightness']-before['brightness'])<.001 and abs(after['sun']-before['sun'])<.01,'Retarget snapped lighting'
     retargeted=True
    return
   assert retargeted and not player.is_time_transition_paused() and not player.is_move_input_ignored()
   assert pawn.get_component_by_class(u.SkeletalMeshComponent).get_anim_instance().get_current_active_montage()
   target=expected('BoardAfternoonPreset','BoardAfternoonBrightness');value=lighting()
   assert abs(value['brightness']-target['brightness'])<.001 and abs(value['sun']-target['sun'])<.01
   settings.set_editor_property('TravelSpeed',100000.);stage='resumed'
  elif stage=='resumed':
   if player.is_travelling():return
   assert (pawn.get_actor_location()-pause_position).length()>10
   assert player.get_run_state().elapsed_time_units==elapsed_before+move_cost
   report['checks'].append({'case':'moving pawn and rapid retarget','no_black':True,'caption_only':True,'stationary_during_blend':True,'montage_stopped_and_resumed':True,'retarget_continuous':True,'charged_once':True})
   finish()
 except:finish(traceback.format_exc())
handle=u.register_slate_post_tick_callback(tick);levels.editor_request_begin_play()
