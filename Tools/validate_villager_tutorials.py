"""Disposable PIE: free folklore lessons and purchased seed/progress route reports.
Transient fixed board/settings only; no asset or Config saves.
"""
import json,time,traceback
from pathlib import Path
import unreal as u
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem);levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
assert not levels.is_in_play_in_editor()
settings=u.load_object(None,'/Script/RomanianPCG.Default__BoardNavigationSettings')
changes={'bRandomizeSeedOnNewRun':False,'bEnableGraveyardEncounter':False,'StartingFood':10000,'MinimumJourneyDays':1,
 'TravelSpeed':100000.,'TurnResolutionDuration':.15,'TravelNodeWeight':0,'LateTravelNodeWeight':0,
 'RumorNodeWeight':100,'LateRumorNodeWeight':100,'EncounterNodeWeight':0,'LateEncounterNodeWeight':0,'NodeTypeOverrides':[],
 'TargetMoves':10,'TypicalMinimumMoves':8,'TypicalMaximumMoves':14,'MaximumNodeSpacing':2000.,'TravelFolkloreChancePercent':100,'PaidVillagerLookahead':6}
original={k:settings.get_editor_property(k) for k in [*changes,'PaidRumorChance','RecoveryWeights']}
for k,v in changes.items():settings.set_editor_property(k,v)
settings.set_editor_property('RecoveryWeights',[u.BoardRecoveryWeight(pressure=x.pressure,chance_percent=0) for x in original['RecoveryWeights']])
free_facts=['Equipped Garlic','Equip Pelin','Equip an Iron Cross','Equip Garlic and Pelin together','Only equipped items help','Travel stops may hold folklore']
titles=['Garlic and burial grounds','Pelin and crossroads','Iron Cross and foggy forests','Garlic and Pelin together','Prepare before you leave','Places and conditions']
report={'passed':False,'checks':[],'messages':[],'reports':[]};stage='between';case=0;index=0;started=time.monotonic();replay_reports=[]
board=next(a for a in u.GameplayStatics.get_all_actors_of_class(editor.get_editor_world(),u.Actor) if a.get_class().get_name()=='BP_BoardGenerator_C')
original_seed=board.get_editor_property('GenerationSeed')
u.EditorPythonScripting.set_keep_python_script_alive(True)

def check(label,ok):
 assert ok,label
 report['checks'].append(label)

def finish(error=None):
 report['passed']=error is None
 if error:report['error']=error;u.log_error(error)
 target=Path(u.Paths.project_saved_dir())/'BoardValidation/villager-tutorials.json';target.parent.mkdir(parents=True,exist_ok=True);target.write_text(json.dumps(report,indent=2))
 for k,v in original.items():settings.set_editor_property(k,v)
 board.set_editor_property('GenerationSeed',original_seed)
 u.unregister_slate_post_tick_callback(handle);levels.editor_request_end_play()
 def stopped(_):
  if levels.is_in_play_in_editor():return
  u.unregister_slate_post_tick_callback(shutdown);u.SystemLibrary.quit_editor()
 shutdown=u.register_slate_post_tick_callback(stopped)

def tick(_):
 global stage,case,index,p,run,dest,before,quote
 try:
  assert time.monotonic()-started<240,('timeout',stage,case,index)
  if stage=='between':
   if levels.is_in_play_in_editor():return
   settings.set_editor_property('PaidRumorChance',0 if case==1 else 100)
   board.set_editor_property('GenerationSeed',7)
   levels.editor_request_begin_play();stage='start';index=0;return
  world=editor.get_game_world();p=world and u.GameplayStatics.get_player_controller(world,0)
  if not isinstance(p,u.BoardNavigationController) or not p.is_navigation_ready() or p.is_time_transition_paused():return
  run=u.load_object(None,'/Script/Engine.Default__SubsystemBlueprintLibrary').call_method('GetGameInstanceSubsystem',args=(world,u.BoardRunSubsystem))
  if stage=='start':
   nodes=p.get_navigation_nodes()
   check('Villager fixture contains a crossroads',any(n.node_type==u.BoardNodeType.RUMOR and n.get_editor_property('bAtCrossroads') for n in nodes))
   for n in nodes:
    if n.node_type!=u.BoardNodeType.RUMOR:continue
    check('Villagers stay folklore-free at 100 percent Travel chance',not any(n.folklore_presence.get_editor_property(k) for k in ['bStrigoi','bIele','bMuma']))
   check('Fresh replay clears purchased reports',not run.get_run_state().get_editor_property('PaidVillagerAdvice'))
   assert run.try_grant_additional_days(100,'villager/test/horizon');stage='choose'
  elif stage=='choose':
   if p.is_travelling():return
   if index==[8,6,2][case]:
    journey=p.get_journey_report();report['journey_'+str(case)]=journey
    if case==0:
     check('Paid journey remembers local reports','Travel advice' in journey)
     check('Paid reports never masquerade as free tutorials',all(t not in journey for t in titles))
    if case==1:
     for title in titles:check('Free journey retains '+title,title in journey)
    case+=1
    if case==3:finish();return
    levels.editor_request_end_play();stage='between';return
   nodes={n.node_id:n for n in p.get_navigation_nodes()};depth={}
   def remaining(node_id):
    if node_id not in depth:depth[node_id]=0 if nodes[node_id].is_finish else 1+max(remaining(x) for x in p.call_method('GetOutgoingNodeIDs',args=(node_id,)))
    return depth[node_id]
   dest=max(p.get_available_destinations(),key=lambda n:remaining(n.node_id))
   assert not dest.is_finish,'Fixture route too short'
   check('Existing Villager node role retained',dest.node_type==u.BoardNodeType.RUMOR)
   card=p.get_destination_description(dest.node_id)
   check('Card identifies the interaction','Villager interaction' in card)
   check('Card distinguishes paid reports and free folklore',('Advice: free folklore tutorial' if case==1 else 'Travel tip:') in card)
   before=run.get_run_state();quote=p.get_destination_move_quote(dest.node_id)
   assert p.select_destination(dest.node_id);p.fast_forward_turn_resolution();stage='interaction'
  elif stage=='interaction' and not p.is_travelling():
   if not p.is_rumor_open():return
   widgets=u.load_object(None,'/Script/UMG.Default__WidgetBlueprintLibrary').call_method('GetAllWidgetsOfClass',args=(world,u.BoardRumorWidget,False))
   w=next(x for x in widgets if x.get_owning_player()==p and x.is_in_viewport())
   s=run.get_run_state();known_before=list(before.get_editor_property('KnownRumorNodeIDs'));known=list(s.get_editor_property('KnownRumorNodeIDs'))
   check('Villager arrival has no folklore effect or retreat',not s.folklore_history and s.node_id==dest.node_id)
   check('Ordinary travel debit unchanged',s.elapsed_time_units==before.elapsed_time_units+quote.time_cost and s.resources.food==before.resources.food-quote.food_cost)
   if case!=1:
    prompt=str(w.get_rumor_message())
    check('Paid offer is local information and hides the actual report','travel tip about a stop ahead' in prompt and 'Share' in prompt and 'Departure forecast:' not in prompt)
    records=list(s.get_editor_property('PaidVillagerAdvice'))
    if case==0 and index==6:
     check('Leave remains legal',p.resolve_rumor(False));after=run.get_run_state()
     check('Leaving costs two hours with no exchange Food',after.elapsed_time_units==s.elapsed_time_units+1 and after.resources.food==s.resources.food)
     check('Leaving buys no report and advances no knowledge',len(after.get_editor_property('PaidVillagerAdvice'))==len(records) and list(after.get_editor_property('KnownRumorNodeIDs'))==known)
     check('Decline text reveals no report','Departure forecast:' not in str(w.get_rumor_message()))
    else:
     check('Report payment accepted',p.resolve_rumor(True));after=run.get_run_state()
     check('Only authored Food exchanged with no extra time',after.resources.food==s.resources.food-dest.rumor_food_price and after.elapsed_time_units==s.elapsed_time_units)
     check('Projection causes only one live payment transaction',len(after.event_history)==len(s.event_history)+1)
     reports=list(after.get_editor_property('PaidVillagerAdvice'));check('Exactly one purchased report added',len(reports)==len(records)+1)
     a=reports[-1];text=str(a.text);route=list(a.get_editor_property('RouteNodeIDs'));target=a.get_editor_property('TargetNodeID')
     check('Report captures current seed and purchase progress',a.seed==after.seed and a.node_id==dest.node_id and a.purchase_elapsed_time==after.elapsed_time_units and a.food_after_payment==after.resources.food)
     check('Report looks at most six real moves ahead',len(route)<=6)
     if target!=-1:
      origin=dest.node_id
      for node_id in route:
       check('Reported path follows actual direct gameplay links',node_id in p.call_method('GetOutgoingNodeIDs',args=(origin,)));origin=node_id
      check('Target matches the reported route',route[-1]==target)
      check('Report weather comes from the actual run calendar',a.weather==after.daily_weather[a.departure_day-1])
      check('Paid advice is a short local tip without itinerary or cost table','ahead' in text and a.quote.time_cost>0 and not any(x in text for x in ['Departure forecast:','From here:',' -> ','hours','Food','Day ']))
     message=str(w.get_rumor_message())
     check('Paid popup reveals the exact stored report',text in message and 'Villager:' in message)
     check('Paid popup does not teach generic Garlic lesson','Equip Garlic' not in message)
     check('Duplicate purchase rejected',not p.resolve_rumor(True))
     check('Journey retains exact purchased facts',text in p.get_journey_report())
     if case==0 and index<2:replay_reports.append(a.export_text())
     if case==2:check('Same seed and progress replay identical purchased facts',a.export_text()==replay_reports[index])
     report['reports'].append(a.export_text());report['messages'].append(message)
   else:
    message=str(w.get_rumor_message())
    check('Free interaction retains actual folklore tutorial',free_facts[index] in message and 'Villager:' in message and len(message.split())<40)
    check('Free advice is learned without exchange cost',len(known)==len(known_before)+1)
    check('Free advice creates no purchased report',not s.get_editor_property('PaidVillagerAdvice'))
    report['messages'].append(message)
   p.dismiss_rumor();check('Interaction can close',not p.is_rumor_open());index+=1;stage='choose'
 except:finish(traceback.format_exc())
handle=u.register_slate_post_tick_callback(tick)
