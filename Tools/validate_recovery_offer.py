"""Assisted PIE fixture: pressure chances forced to 100 for Low/Needs; default weights tested natively.
No asset saves. Exercises actual board/biome transitions and popup transactions.
"""
import hashlib,json,time,traceback
from pathlib import Path
import unreal as u
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem);levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
assert 'Lvl_TopDown' in editor.get_editor_world().get_name() and not levels.is_in_play_in_editor()
settings=u.load_object(None,'/Script/RomanianPCG.Default__BoardNavigationSettings')
values={'TravelSpeed':100000.,'bRandomizeSeedOnNewRun':False,'TravelNodeWeight':0,'LateTravelNodeWeight':0,
 'RumorNodeWeight':0,'LateRumorNodeWeight':0,'EncounterNodeWeight':100,'LateEncounterNodeWeight':100,'NodeTypeOverrides':[]}
original={k:settings.get_editor_property(k) for k in values}
weights=[(w.pressure,w.chance_percent) for w in settings.get_editor_property('RecoveryWeights')]
for k,v in values.items():settings.set_editor_property(k,v)
settings.set_editor_property('RecoveryWeights',[u.BoardRecoveryWeight(pressure=p,chance_percent=100 if p in [u.BoardRecoveryPressure.LOW_SLACK,u.BoardRecoveryPressure.NEEDS_RECOVERY] else 0) for p,_ in weights])
u.EditorPythonScripting.set_keep_python_script_alive(True)
report={'passed':False,'fixture':'100% Low/Needs opportunity; assisted initial Food 6; actual payment still required','cases':[]}
cases=[(7,True),(7,False),(1111,True),(1111,False)];case=0;stage='start';started=time.monotonic();path=[];saved=None;resolved=None;removed=False;entered=0;return_count=0
def run_for(world):return u.load_object(None,'/Script/Engine.Default__SubsystemBlueprintLibrary').call_method('GetGameInstanceSubsystem',args=(world,u.BoardRunSubsystem))
def finish(error=None):
 report['passed']=error is None
 if error:report['error']=error;u.log_error(error)
 dest=Path(u.Paths.project_saved_dir())/'BoardValidation/recovery-offer-runtime.json';dest.parent.mkdir(parents=True,exist_ok=True);dest.write_text(json.dumps(report,indent=2))
 for k,v in original.items():settings.set_editor_property(k,v)
 settings.set_editor_property('RecoveryWeights',[u.BoardRecoveryWeight(pressure=p,chance_percent=c) for p,c in weights])
 u.unregister_slate_post_tick_callback(handle);levels.editor_request_end_play()
 def quit_stopped(_):
  if levels.is_in_play_in_editor():return
  u.unregister_slate_post_tick_callback(shutdown);u.SystemLibrary.execute_console_command(editor.get_editor_world(),'QUIT_EDITOR')
 shutdown=u.register_slate_post_tick_callback(quit_stopped)
def tick(_):
 global case,stage,path,saved,resolved,removed,entered,return_count
 try:
  assert time.monotonic()-started<420,('timeout',stage,case)
  world=editor.get_game_world()
  if not world:return
  p=u.GameplayStatics.get_player_controller(world,0)
  if not p or not p.get_controlled_pawn():return
  on_board=isinstance(p,u.BoardNavigationController);run=run_for(world);s=run.get_run_state()
  if on_board and p.is_time_transition_paused():return
  if stage=='start' and on_board and p.is_navigation_ready():
   if p.get_board_seed()!=cases[case][0]:p.replay_run(cases[case][0]);return
   assert s.resources.food==30 and s.recovery_offer.status==u.BoardRecoveryOfferStatus.NOT_OFFERED
   p.adjust_board_resources(0,-24);path=list(s.certified_route);resolved=None;removed=False;return_count=0;stage='choose'
  elif stage=='choose' and on_board and p.is_navigation_ready():
   if p.is_recovery_open():
    assert s.recovery_offer.status==u.BoardRecoveryOfferStatus.PENDING
    assert not p.get_available_destinations()
    outgoing=p.call_method('GetOutgoingNodeIDs',args=(s.node_id,))
    assert outgoing and not p.select_destination(outgoing[0])
    widget,=u.WidgetLibrary.get_all_widgets_of_class(world,u.BoardDecisionWidget,top_level_only=True)
    assert '6 Food' in str(widget.get_message())
    assert all(v not in str(widget.get_message()) for v in ['LowSlack','NeedsRecovery','pressure','about to lose'])
    if not removed:
     saved=s.recovery_offer.export_text();widget.remove_from_parent();removed=True;return
    assert s.recovery_offer.export_text()==saved,'Popup removal rerolled the offer'
    accept=cases[case][1]
    if s.resources.food<6:
     before=s.export_text();assert not p.can_accept_recovery() and not p.resolve_recovery(True)
     assert run.get_run_state().export_text()==before
     if accept:p.adjust_board_resources(0,6-s.resources.food)
    before=run.get_run_state();assert p.resolve_recovery(accept)
    after=run.get_run_state()
    assert after.resources.food==before.resources.food-(6 if accept else 0)
    assert after.current_deadline==before.current_deadline+(12 if accept else 0)
    assert after.initial_deadline==before.initial_deadline and after.elapsed_time_units==before.elapsed_time_units
    assert not p.resolve_recovery(accept)
    if accept:assert not run.try_grant_additional_days(1,after.recovery_offer.source_event_id)
    resolved=after.recovery_offer.export_text();return_count=0
    return
   if resolved and return_count>=1:
    assert s.recovery_offer.export_text()==resolved
    assert sum(e.type==u.BoardRunEventType.RECOVERY_OFFERED for e in s.event_history)==1
    assert sum(e.type==u.BoardRunEventType.RECOVERY_ACCEPTED for e in s.event_history)==(1 if cases[case][1] else 0)
    assert sum(e.type==u.BoardRunEventType.RECOVERY_DECLINED for e in s.event_history)==(0 if cases[case][1] else 1)
    if cases[case][1]:assert not run.try_grant_additional_days(1,s.recovery_offer.source_event_id)
    report['cases'].append({'seed':s.seed,'accepted':cases[case][1],'state':s.export_text(),'report':p.get_journey_report()})
    case+=1
    if case==len(cases):finish();return
    p.replay_run(cases[case][0]);stage='start';return
   assert s.status==u.BoardRunStatus.IN_PROGRESS,'Fixture expired before its recovery/map checks'
   assert path,'No further eligible board decision'
   if not p.get_available_destinations():return
   node=path.pop(0);assert p.select_destination(node);stage='arrive'
  elif stage=='arrive':
   if on_board:
    if p.is_travelling():return
    if p.is_recovery_open():stage='choose';return
    # All authored fixture stops except Finish are encounters; await the map transition.
   elif 'LVL_Biome_Graveyard' in world.get_name():
    if not u.GameplayStatics.get_all_actors_with_tag(world,u.Name('Graveyard.EncounterExit')):return
    assert not run.evaluate_recovery(),'Director triggered inside Graveyard'
    assert u.GameplayStatics.get_game_mode(world).can_exit_graveyard()
    entered=time.monotonic();stage='exit'
  elif stage=='exit':
   if time.monotonic()-entered<.3:return
   trigger=u.GameplayStatics.get_all_actors_with_tag(world,u.Name('Graveyard.EncounterExit'))[0]
   p.get_controlled_pawn().set_actor_location(trigger.get_actor_location(),False,True);stage='return'
  elif stage=='return' and on_board and p.is_navigation_ready():
   if resolved:return_count+=1
   stage='choose'
 except Exception:finish(traceback.format_exc())
handle=u.register_slate_post_tick_callback(tick);levels.editor_request_begin_play()
