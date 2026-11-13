"""PIE: one committed result, normal/fast presentation, midnight, and cancellation.
Runs in an idle board editor; changes only transient test settings and PIE objects.
"""
import unreal as u,json,time,traceback
from pathlib import Path
ROOT=Path(__file__).parent
if ROOT.name=='Tools':
 ROOT=Path(u.Paths.project_saved_dir())/'BoardValidation';ROOT.mkdir(parents=True,exist_ok=True)
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem);levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
assert not levels.is_in_play_in_editor()
settings=u.load_object(None,'/Script/RomanianPCG.Default__BoardNavigationSettings')
changes={'TravelSpeed':8000.,'bEnableGraveyardEncounter':False,'TravelNodeWeight':100,'RumorNodeWeight':0,'EncounterNodeWeight':0,
 'LateTravelNodeWeight':100,'LateRumorNodeWeight':0,'LateEncounterNodeWeight':0,'bRandomizeSeedOnNewRun':False,'TurnResolutionDuration':3.}
original={k:settings.get_editor_property(k) for k in changes}
for k,v in changes.items():settings.set_editor_property(k,v)
u.EditorPythonScripting.set_keep_python_script_alive(True)
report={'passed':False,'moves':[],'crossed_midnight':False,'checks':[]};started=time.monotonic();stage='start';case=0;frames=[];shots=set()
def sub(world,cls):return u.load_object(None,'/Script/Engine.Default__SubsystemBlueprintLibrary').call_method('GetWorldSubsystem',args=(world,cls))
def shot(world,name):
 if not globals().get('RENDER_EVIDENCE'):return
 u.SystemLibrary.execute_console_command(world,'Shot showUI filename="'+str(ROOT/(name+'.png'))+'" -nosuffix')
def finish(error=None):
 for k,v in original.items():settings.set_editor_property(k,v)
 report['passed']=error is None
 if error:report['error']=error;report['failure_frames']=frames;u.log_error(error)
 json.dump(report,open(ROOT/'turn-resolution.json','w'),indent=2)
 u.unregister_slate_post_tick_callback(handle);levels.editor_request_end_play()
 if globals().get('QUIT_TEST_EDITOR'):
  def done(_):
   if levels.is_in_play_in_editor():return
   u.unregister_slate_post_tick_callback(shutdown);u.SystemLibrary.quit_editor()
  shutdown=u.register_slate_post_tick_callback(done)
def tick(_):
 global stage,case,player,pawn,transition,before,position,node,quote,frozen,t0,fast_at,frames,light,post,skip_time,cancel_state,cancel_pawn
 try:
  assert time.monotonic()-started<160,stage
  world=editor.get_game_world();player=world and u.GameplayStatics.get_player_controller(world,0)
  if not isinstance(player,u.BoardNavigationController) or not player.is_navigation_ready():return
  if stage=='start':
   transition=sub(world,u.BoardVisualTransition)
   if transition.is_transition_active():return
   if player.is_recovery_open():player.resolve_recovery(False)
   stage='select'
  if stage=='select':
   if player.is_recovery_open():player.resolve_recovery(False)
   if player.is_travelling() or transition.is_transition_active():return
   options=player.get_available_destinations();assert options,'No destinations'
   node=max(options,key=lambda n:player.get_destination_cost(n.node_id))
   quote=player.get_destination_move_quote(node.node_id);before=player.get_run_state();frozen=before.export_text()
   pawn=player.get_controlled_pawn();position=pawn.get_actor_location()
   light=next(a for a in u.GameplayStatics.get_all_actors_of_class(world,u.Actor) if a.get_class().get_name()=='BP_LightingController_C')
   post=light.get_editor_property('PostProcessRef')
   assert player.select_destination(node.node_id)
   assert player.is_turn_resolving() and player.is_travelling() and player.is_time_transition_paused()
   assert not player.select_destination(node.node_id),'Repeated selection was accepted'
   player.adjust_board_resources(100,100)
   assert player.get_run_state().export_text()==frozen
   t0=time.monotonic();fast_at=[None,0.,.25,.55,.8][min(case,4)];skip_time=None;frames=[];stage='resolve'
  elif stage=='resolve':
   progress=player.get_turn_resolution_progress()
   pp=post.get_editor_property('settings')
   frames.append({'progress':progress,'caption':transition.get_caption_opacity(),'ev':pp.auto_exposure_min_brightness})
   assert abs(pp.auto_exposure_min_brightness-pp.auto_exposure_max_brightness)<.00001,'Eye adaptation re-enabled'
   assert pp.override_auto_exposure_min_brightness and pp.override_auto_exposure_max_brightness
   if player.is_turn_resolving():
    assert player.get_run_state().export_text()==frozen,'Presentation modified the run'
    assert (pawn.get_actor_location()-position).length()<.01,'Pawn moved before presentation completed'
    assert transition.is_transition_active() and player.is_time_transition_paused()
    assert abs(transition.get_blend_progress()-progress)<.001,'Lighting and HUD use different clocks'
    for threshold,name in [(.2,'time'),(.5,'food'),(.74,'bani')]:
     if case==0 and progress>=threshold and name not in shots:shot(world,'resolution-'+name);shots.add(name)
    if fast_at is not None and progress>=fast_at and skip_time is None:
     skip_time=time.monotonic();player.fast_forward_turn_resolution();player.fast_forward_turn_resolution()
    return
   assert progress==1 and not transition.is_transition_active() and not player.is_time_transition_paused()
   if skip_time:assert time.monotonic()-skip_time<.9,'Fast-forward too slow'
   else:assert time.monotonic()-t0>=2.7,'Normal presentation was truncated'
   assert max(f['caption'] for f in frames)>.5
   stage='walk'
  elif stage=='walk':
   if player.is_travelling():
    assert player.get_run_state().export_text()==frozen,'Costs applied during the road walk';return
   after=player.get_run_state()
   assert after.moves_completed==before.moves_completed+1 and after.node_id==node.node_id
   assert after.elapsed_time_units==before.elapsed_time_units+min(quote.time_cost,before.current_deadline-before.elapsed_time_units)
   reward=node.food_gain if after.status==u.BoardRunStatus.IN_PROGRESS else 0
   assert after.resources.food==max(0,before.resources.food-quote.food_cost)+max(0,reward)
   assert after.resources.bani==before.resources.bani
   assert len(after.movement_history)==len(before.movement_history)+1
   turn=player.get_travel_turn();assert turn.travel_day==after.elapsed_time_units//12+1
   assert turn.weather==after.daily_weather[after.elapsed_time_units//12]
   report['crossed_midnight']|=before.elapsed_time_units//12!=after.elapsed_time_units//12
   report['moves'].append({'case':case,'fast_at':fast_at,'time_cost':quote.time_cost,'food_cost':quote.food_cost,'elapsed':after.elapsed_time_units,'frames':frames})
   case+=1
   if case>=5 and report['crossed_midnight']:stage='cancel'
   else:assert case<12 and after.status==u.BoardRunStatus.IN_PROGRESS;stage='select'
  elif stage=='cancel':
   if player.is_recovery_open():player.resolve_recovery(False)
   node=player.get_available_destinations()[0];cancel_state=player.get_run_state().export_text();cancel_pawn=player.get_controlled_pawn()
   assert player.select_destination(node.node_id);player.un_possess()
   assert not player.is_turn_resolving() and not player.is_travelling()
   assert player.get_run_state().export_text()==cancel_state
   player.possess(cancel_pawn);stage='cancel_reselect'
  elif stage=='cancel_reselect':
   if transition.is_transition_active():return
   assert not player.is_move_input_ignored()
   assert player.select_destination(player.get_available_destinations()[0].node_id),'Cancellation left a committed transaction'
   player.fast_forward_turn_resolution();stage='cancel_finish'
  elif stage=='cancel_finish':
   if player.is_travelling():return
   report['checks']=['stationary during calculation','snapshot unchanged until arrival','single clock for title and lighting','fixed exposure','repeated input blocked','normal duration','fast-forward at multiple stages','costs and rewards exactly once','midnight weather from authoritative schedule','unpossess cancellation and reselect']
   finish()
 except:finish(traceback.format_exc())
handle=u.register_slate_post_tick_callback(tick);levels.editor_request_begin_play()
