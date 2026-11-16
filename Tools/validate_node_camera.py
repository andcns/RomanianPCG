"""Disposable PIE: debug card facts and bounded camera controls preserve gameplay.
Run on Lvl_TopDown in a separate UnrealEditor-Cmd instance. Saves no assets.
"""
import json,time,traceback
from pathlib import Path
import unreal as u
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
assert not levels.is_in_play_in_editor()
settings=u.load_object(None,'/Script/RomanianPCG.Default__BoardNavigationSettings')
changes={'bRandomizeSeedOnNewRun':False,'bEnableGraveyardEncounter':False,'TravelSpeed':100000.,
 'TravelNodeWeight':100,'LateTravelNodeWeight':100,'RumorNodeWeight':0,'LateRumorNodeWeight':0,
 'EncounterNodeWeight':0,'LateEncounterNodeWeight':0,'NodeTypeOverrides':[]}
original={k:settings.get_editor_property(k) for k in [*changes,'RecoveryWeights']}
for k,v in changes.items():settings.set_editor_property(k,v)
settings.set_editor_property('RecoveryWeights',[u.BoardRecoveryWeight(pressure=x.pressure,chance_percent=0) for x in original['RecoveryWeights']])
report={'passed':False,'checks':[],'node_floaters':[]};stage='start';started=time.monotonic()
u.EditorPythonScripting.set_keep_python_script_alive(True)
def check(label,ok):
 assert ok,label
 report['checks'].append(label)
def finish(error=None):
 report['passed']=error is None
 if error:report['error']=error;u.log_error(error)
 target=Path(u.Paths.project_saved_dir())/'BoardValidation/node-camera.json';target.parent.mkdir(parents=True,exist_ok=True);target.write_text(json.dumps(report,indent=2))
 for k,v in original.items():settings.set_editor_property(k,v)
 u.unregister_slate_post_tick_callback(handle);levels.editor_request_end_play()
 def stopped(_):
  if levels.is_in_play_in_editor():return
  u.unregister_slate_post_tick_callback(shutdown);u.SystemLibrary.quit_editor()
 shutdown=u.register_slate_post_tick_callback(stopped)
def tick(_):
 global stage,p,run,before,graph,pawn_pos,pawn_rot,boom,home_length,home_offset,home_rotation,wait_at,dest,quote
 try:
  assert time.monotonic()-started<120,('timeout',stage)
  world=editor.get_game_world();p=world and u.GameplayStatics.get_player_controller(world,0)
  if not isinstance(p,u.BoardNavigationController) or not p.is_navigation_ready() or p.is_time_transition_paused():return
  run=u.load_object(None,'/Script/Engine.Default__SubsystemBlueprintLibrary').call_method('GetGameInstanceSubsystem',args=(world,u.BoardRunSubsystem))
  if stage=='start':
   before=run.get_run_state();graph=[n.export_text() for n in p.get_navigation_nodes()]
   pawn=p.get_controlled_pawn();pawn_pos=pawn.get_actor_location();pawn_rot=pawn.get_actor_rotation()
   boom=pawn.get_component_by_class(u.SpringArmComponent);home_length=boom.get_editor_property('TargetArmLength');home_offset=boom.get_editor_property('TargetOffset');home_rotation=boom.get_world_rotation()
   choices=p.get_available_destinations();check('Existing destinations available',bool(choices));dest=choices[0];quote=p.get_destination_move_quote(dest.node_id)
   text=p.get_destination_description(dest.node_id);report['card']=text
   for fact in ['Travel:']:
    check('Card includes '+fact,fact in text)
   check('Normal card hides unresolved folklore assignments',not any(x in text for x in ['Strigoi','Iele','Muma Padurii','Folklore:']))
   check('Card omits repeated and internal details',not any(label in text for label in ['NODE ','Terrain:','Environment:','Time units:','Resolves:','Departure:','Supplies sufficient']))
   check('Card destination heading is explicit',bool(text.splitlines()[0]) and not text.startswith('Travel'))
   check('Detailed card contains only its own destination',not any(line.startswith(('Next:','Next routes:')) for line in text.splitlines()))
   nodes={n.node_id:n for n in p.get_navigation_nodes()}
   depth={before.node_id:0};queue=[before.node_id]
   for origin in queue:
    if depth[origin]>=3 or nodes[origin].is_finish:continue
    for target in p.call_method('GetOutgoingNodeIDs',args=(origin,)):
     if target not in depth:depth[target]=depth[origin]+1;queue.append(target)
   expected={node_id:d for node_id,d in depth.items() if d in [2,3]}
   floaters=list(p.get_upcoming_node_floaters())
   actual={f.node_id:f.depth for f in floaters}
   check('Future floaters match actual next two graph layers',actual==expected and len(floaters)==len(actual))
   check('Fixture has nearer and farther stops',set(actual.values())=={2,3})
   names={u.BoardTerrain.REST:'Rest stop',u.BoardTerrain.FARM_FIELDS:'Farm Fields',u.BoardTerrain.HILLS:'Hills',u.BoardTerrain.MOUNTAIN_PATH:'Mountain Path',u.BoardTerrain.MARSHLAND:'Marshland',u.BoardTerrain.FOREST:'Forest'}
   for f in floaters:
    n=nodes[f.node_id]
    label='Finish' if n.is_finish else 'Villager interaction' if n.node_type==u.BoardNodeType.RUMOR else 'Encounter' if n.node_type==u.BoardNodeType.GRAVEYARD else names[n.terrain]
    check('Floater is anchored to its actual node',f.world_position==n.world_position)
    check('Floater contains type only',f.type_label==label and '\n' not in f.type_label)
    check('Floater opacity follows distance',abs(f.opacity-(.72 if f.depth==2 else .36))<.001)
    check('Future label cannot be used to skip travel',not p.select_destination(f.node_id))
    report['node_floaters'].append(f.export_text())
   check('Reading future floaters preserves the entire run',run.get_run_state().export_text()==before.export_text())
   for i in range(30):p.pan_board_camera(u.Vector2D(1,1),.1)
   offset=p.get_board_camera_offset();distance=(offset.x**2+offset.y**2)**.5
   check('Pan is useful and bounded',800<distance<=settings.get_editor_property('CameraPanRadius')+.1)
   p.orbit_board_camera(u.Vector2D(1000,1000));rotation=boom.get_world_rotation()
   check('Orbit yaw bounded',abs(u.MathLibrary.normalized_delta_rotator(rotation,home_rotation).yaw)<=70.1)
   check('Orbit pitch bounded',abs(rotation.pitch-home_rotation.pitch)<=15.1)
   p.zoom_board_camera(1000);check('Zoom-in target clamped',abs(p.get_board_camera_zoom()-settings.get_editor_property('CameraMinimumZoom'))<.001)
   wait_at=time.monotonic();stage='near'
  elif stage=='near' and time.monotonic()-wait_at>.5:
   check('Zoom-in visibly changes arm length',boom.get_editor_property('TargetArmLength')<home_length*.72)
   p.zoom_board_camera(-1000);check('Zoom-out target clamped',abs(p.get_board_camera_zoom()-settings.get_editor_property('CameraMaximumZoom'))<.001)
   wait_at=time.monotonic();stage='far'
  elif stage=='far' and time.monotonic()-wait_at>.7:
   check('Zoom-out visibly changes arm length',boom.get_editor_property('TargetArmLength')>home_length*1.5)
   check('Camera never moves or rotates pawn',p.get_controlled_pawn().get_actor_location()==pawn_pos and p.get_controlled_pawn().get_actor_rotation()==pawn_rot)
   check('Camera/card inspection leaves entire run unchanged',run.get_run_state().export_text()==before.export_text())
   check('Camera leaves graph unchanged',[n.export_text() for n in p.get_navigation_nodes()]==graph)
   check('Camera leaves quote unchanged',p.get_destination_move_quote(dest.node_id).export_text()==quote.export_text())
   p.reset_board_camera();check('Reset clears pan and zoom',p.get_board_camera_offset()==u.Vector2D() and p.get_board_camera_zoom()==1)
   check('Reset restores authored camera',abs(boom.get_editor_property('TargetArmLength')-home_length)<.01 and boom.get_editor_property('TargetOffset')==home_offset and boom.get_world_rotation()==home_rotation)
   check('Original arrow selection still commits',p.select_destination(dest.node_id))
   p.pan_board_camera(u.Vector2D(1,0),.1);p.zoom_board_camera(1);p.orbit_board_camera(u.Vector2D(20,0))
   check('Upcoming floaters hide during committed travel',not p.get_upcoming_node_floaters())
   check('Resolution blocks camera input',p.get_board_camera_offset()==u.Vector2D() and p.get_board_camera_zoom()==1 and boom.get_world_rotation()==home_rotation)
   p.fast_forward_turn_resolution();stage='arrival'
  elif stage=='arrival' and not p.is_travelling():
   after=run.get_run_state();m=after.movement_history[-1]
   check('Movement still charged once at the original quote',len(after.movement_history)==1 and m.time_charged==quote.time_cost and m.food_spent==quote.food_cost)
   check('Controller and run arrive together',p.get_current_node_id()==after.node_id==dest.node_id)
   check('After arrival the new immediate destinations are never duplicated by future floaters',not set(n.node_id for n in p.get_available_destinations()).intersection(f.node_id for f in p.get_upcoming_node_floaters()))
   finish()
 except:finish(traceback.format_exc())
handle=u.register_slate_post_tick_callback(tick);levels.editor_request_begin_play()
