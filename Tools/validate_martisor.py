"""Transient PIE fixtures for arrival Food and real two-slot equipment.
No asset saves or live clock/resource injection. Natural second Farm move departs
Morning and arrives Noon; actual Graveyard entry/return checks run persistence.
"""
import json,time,traceback
from pathlib import Path
import unreal as u
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
assert not levels.is_in_play_in_editor()
settings=u.load_object(None,'/Script/RomanianPCG.Default__BoardNavigationSettings')
changes={'bArcadePacing':False,'bArcadeWeather':False,'bRandomizeSeedOnNewRun':False,'bEnableGraveyardEncounter':True,'StartingFood':1000,'MinimumJourneyDays':1,
 'TravelSpeed':100000.,'TurnResolutionDuration':.15,'TravelNodeWeight':100,'LateTravelNodeWeight':100,
 'RumorNodeWeight':0,'LateRumorNodeWeight':0,'EncounterNodeWeight':0,'LateEncounterNodeWeight':0,
 'NodeTypeOverrides':[],'TravelFoodGain':0,'TravelFolkloreChancePercent':0,
 'EarlyTerrainWeights':[0,100,0,0,0,0],'LateTerrainWeights':[0,100,0,0,0,0],
 'TargetMoves':10,'TypicalMinimumMoves':8,'TypicalMaximumMoves':14,'MaximumNodeSpacing':2000.}
original={k:settings.get_editor_property(k) for k in [*changes,'WeatherClusters','RecoveryWeights']}
for k,v in changes.items():settings.set_editor_property(k,v)
settings.set_editor_property('WeatherClusters',[u.BoardWeatherCluster(difficulty_band=c.difficulty_band,days=[u.BoardWeather.CLEAR]*5) for c in original['WeatherClusters']])
settings.set_editor_property('RecoveryWeights',[u.BoardRecoveryWeight(pressure=w.pressure,chance_percent=0) for w in original['RecoveryWeights']])
# The existing generation/override system only authors positive Food on Travel.
cases=[(u.BoardNodeType.TRAVEL,2,None),(u.BoardNodeType.TRAVEL,2,0),(u.BoardNodeType.TRAVEL,0,None),
       (u.BoardNodeType.TRAVEL,0,1),(u.BoardNodeType.RUMOR,0,None),(u.BoardNodeType.RUMOR,0,0),
       (u.BoardNodeType.GRAVEYARD,0,None),(u.BoardNodeType.GRAVEYARD,0,1)]
report={'passed':False,'checks':[],'cases':[]};stage='setup';case=0;started=time.monotonic()
u.EditorPythonScripting.set_keep_python_script_alive(True)

def subsystem(world,cls):return u.load_object(None,'/Script/Engine.Default__SubsystemBlueprintLibrary').call_method('GetGameInstanceSubsystem',args=(world,cls))
def check(label,ok):
 assert ok,(case,label)
 report['checks'].append(label)
def finish(error=None):
 report['passed']=error is None
 if error:report['error']=error;u.log_error(error)
 target=Path(u.Paths.project_saved_dir())/'BoardValidation/martisor-pie.json'
 target.parent.mkdir(parents=True,exist_ok=True);target.write_text(json.dumps(report,indent=2))
 for k,v in original.items():settings.set_editor_property(k,v)
 u.unregister_slate_post_tick_callback(handle);levels.editor_request_end_play()
 def shutdown(_):
  if levels.is_in_play_in_editor():return
  u.unregister_slate_post_tick_callback(shutdown_handle);u.SystemLibrary.quit_editor()
 shutdown_handle=u.register_slate_post_tick_callback(shutdown)

def verify(run,p):
 s=run.get_run_state();m=s.movement_history[-1];f=m.arrival_food
 typ,reward,slot=cases[case];delta=(reward+1 if reward else 0) if slot is not None else (0 if reward else -1)
 check('Actual Food matches original reward/modifier preview',s.resources.food==before.resources.food-quote.food_cost+delta and f.food_delta==delta and f.original_reward==reward)
 check('Movement cost and clock retain committed quote',m.food_spent==quote.food_cost and m.time_charged==quote.time_cost and s.elapsed_time_units==before.elapsed_time_units+quote.time_cost)
 check('Frozen Morning departure reaches Noon',m.phase==u.BoardTimePhase.MORNING and s.elapsed_time_units==4)
 check('Original reward and equipment remain frozen',m.equipped_items_snapshot.export_text()==before.equipped_items.export_text() and s.equipped_items.export_text()==before.equipped_items.export_text())
 check('One transaction for each real move',len(s.movement_history)==2 and len(s.get_editor_property('ArrivedNodeIDs'))==3)
 check('Food reason recorded in existing journey',f.reason in p.get_journey_report() if isinstance(p,u.BoardNavigationController) else bool(f.reason))
 report['cases'].append({'type':str(typ),'original_reward':reward,'slot':slot,'card':card,'movement':m.export_text(),'reason':f.reason})
 return s

def tick(_):
 global stage,case,target,approach,before,quote,card,saved,wait_at,identity
 try:
  assert time.monotonic()-started<240,('timeout',stage,case)
  world=editor.get_game_world();p=world and u.GameplayStatics.get_player_controller(world,0)
  if not p or not p.get_controlled_pawn():return
  run=subsystem(world,u.BoardRunSubsystem);travel=subsystem(world,u.BoardBiomeTravel)
  on_board=isinstance(p,u.BoardNavigationController)
  if travel.is_travel_transition_active():return
  if on_board and (not p.is_navigation_ready() or p.is_time_transition_paused() or p.is_travelling()):return
  if stage=='setup' and on_board:
   settings.set_editor_property('NodeTypeOverrides',[])
   p.replay_run(7);stage='author';return
  if stage=='author' and on_board:
   if p.get_board_seed()!=7 or run.get_run_state().movement_history:return
   approach=p.get_available_destinations()[0].node_id
   target=p.call_method('GetOutgoingNodeIDs',args=(approach,))[0]
   typ,reward,slot=cases[case]
   settings.set_editor_property('NodeTypeOverrides',[u.BoardNodeTypeOverride(board_seed=7,node_id=target,node_type=typ,food_gain=reward,rumor_food_price=0)])
   p.replay_run(7);stage='approach';return
  if stage=='approach' and on_board:
   typ,reward,slot=cases[case]
   if run.get_run_state().movement_history:return
   check('Fresh replay clears Food history and equipment',not run.get_run_state().movement_history and run.get_run_state().equipped_items.slot1==u.BoardItem.NONE and run.get_run_state().equipped_items.slot2==u.BoardItem.NONE)
   check('Test horizon extended through existing API',run.try_grant_additional_days(100,'martisor/test/horizon'))
   check('Natural first Farm movement selected',p.select_destination(approach));p.fast_forward_turn_resolution();stage='preview';return
  if stage=='preview' and on_board:
   typ,reward,slot=cases[case];before=run.get_run_state()
   check('Natural first move reaches last Morning unit',before.elapsed_time_units==2)
   dest=next(n for n in p.get_available_destinations() if n.node_id==target)
   check('Authored target role, Farm and original reward preserved',dest.node_type==typ and dest.terrain==u.BoardTerrain.FARM_FIELDS and dest.food_gain==reward)
   w=u.load_object(None,'/Script/UMG.Default__WidgetBlueprintLibrary').call_method('GetAllWidgetsOfClass',args=(world,u.BoardInventoryWidget,False))[0]
   check('Explicit development fixture owns Martisor',run.debug_unlock_inventory())
   w.select_item(u.BoardItem.MARTISOR)
   selected=p.get_destination_description(target)
   check('Selecting or carrying Martisor leaves missing-item preview',('reward blocked' if reward else 'Martisor missing: -1 Food') in selected)
   quote=p.get_destination_move_quote(target)
   if slot is not None:
    check('Real inventory slot equips Martisor',w.equip_selected(slot))
    equipped_quote=p.get_destination_move_quote(target)
    check('Equipment refresh leaves movement cost unchanged',(equipped_quote.time_cost,equipped_quote.food_cost)==(quote.time_cost,quote.food_cost))
   card=p.get_destination_description(target)
   check('Card shows original Food separately from travel spending','Food reward: '+('+' if reward else '')+str(reward) in card and 'Travel:' in card)
   check('Card previews correct adjusted arrival Food',('Total Food gain: +'+str(reward+1) if reward and slot is not None else 'Martisor: prevents -1 Food' if slot is not None else 'Total Food gain: 0' if reward else 'Food change: -1') in card)
   check('Normal card reveals no hidden folklore',not any(x in card for x in ['Strigoi','Iele','Muma Padurii','Folklore:']))
   before=run.get_run_state();identity=run.get_path_name()
   check('Target movement selected',p.select_destination(target))
   check('Inventory cannot change committed outcome',not w.clear_slot(slot if slot is not None else 0) and not w.equip_selected(1))
   check('Commit retains original live resources',run.get_run_state().resources.food==before.resources.food)
   p.fast_forward_turn_resolution();stage='arrive';return
  if stage=='arrive':
   if cases[case][0]==u.BoardNodeType.GRAVEYARD:
    if 'LVL_Biome_Graveyard' not in world.get_name():return
    check('Actual Graveyard entry keeps authoritative run',run.get_path_name()==identity)
    saved=verify(run,p);wait_at=time.monotonic();stage='exit';return
   if not on_board:return
   saved=verify(run,p)
   if p.is_rumor_open():p.dismiss_rumor()
   stage='next';return
  if stage=='exit' and time.monotonic()-wait_at>.3:
   exits=u.GameplayStatics.get_all_actors_with_tag(world,u.Name('Graveyard.EncounterExit'))
   if not exits:return
   pawn=p.get_controlled_pawn();half=pawn.get_component_by_class(u.CapsuleComponent).get_scaled_capsule_half_height()
   pawn.set_actor_location(exits[0].get_actor_location()+u.Vector(0,0,half+4),False,True);stage='return';return
  if stage=='return' and on_board:
   s=run.get_run_state()
   check('Graveyard return never duplicates arrival Food',s.resources.export_text()==saved.resources.export_text() and s.elapsed_time_units==saved.elapsed_time_units and [m.export_text() for m in s.movement_history]==[m.export_text() for m in saved.movement_history])
   check('Graveyard return preserves graph position and equipment',p.get_current_node_id()==s.node_id==target and s.equipped_items.export_text()==saved.equipped_items.export_text())
   check('Journey after return keeps recorded Food reason',saved.movement_history[-1].arrival_food.reason in p.get_journey_report())
   stage='next';return
  if stage=='next' and on_board:
   # A real Noon departure keeps the ordinary reward, with no modifier.
   next_node=p.get_available_destinations()[0]
   next_card=p.get_destination_description(next_node.node_id)
   check('Noon preview has no Martisor modifier','Martisor' not in next_card)
   case+=1
   if case==len(cases):finish();return
   stage='setup'
 except:finish(traceback.format_exc())

handle=u.register_slate_post_tick_callback(tick);levels.editor_request_begin_play()
