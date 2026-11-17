"""Disposable PIE validation: inventory widget -> two authoritative slots -> shared quote.
Run in a clean board editor with PythonScriptPlugin. Changes transient defaults only;
restores them and stops PIE; saves no map/asset. See inventory-debug.json in Saved/BoardValidation.
"""
import json,time,traceback
from pathlib import Path
import unreal as u

editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
assert not levels.is_in_play_in_editor()
settings=u.load_object(None,'/Script/RomanianPCG.Default__BoardNavigationSettings')
changes={'bArcadePacing':False,'bArcadeWeather':False,'bEnableGraveyardEncounter':True,'bRandomizeSeedOnNewRun':False,
 'TravelSpeed':100000.,'TravelNodeWeight':0,'LateTravelNodeWeight':0,
 'RumorNodeWeight':0,'LateRumorNodeWeight':0,'EncounterNodeWeight':100,'LateEncounterNodeWeight':100,'NodeTypeOverrides':[]}
original={k:settings.get_editor_property(k) for k in [*changes,'WeatherClusters','RecoveryWeights']}
for k,v in changes.items():settings.set_editor_property(k,v)
settings.set_editor_property('WeatherClusters',[u.BoardWeatherCluster(difficulty_band=c.difficulty_band,days=[u.BoardWeather.RAIN]*5) for c in original['WeatherClusters']])
settings.set_editor_property('RecoveryWeights',[u.BoardRecoveryWeight(pressure=w.pressure,chance_percent=0) for w in original['RecoveryWeights']])
u.EditorPythonScripting.set_keep_python_script_alive(True)
report={'passed':False,'checks':[],'fixture':'Transient constant rain, encounter-only board, free test Food/deadline; no asset saves'}
started=time.monotonic();stage='start'
NONE=u.BoardItem.NONE
items=[u.BoardItem.BOOTS,u.BoardItem.STAFF,u.BoardItem.LANTERN,u.BoardItem.GARLIC,u.BoardItem.PELIN,u.BoardItem.IRON_CROSS,u.BoardItem.MARTISOR]
def subsystem(world,cls):
 return u.load_object(None,'/Script/Engine.Default__SubsystemBlueprintLibrary').call_method('GetGameInstanceSubsystem',args=(world,cls))
def slots(s):return (s.equipped_items.slot1,s.equipped_items.slot2)
def check(label,value):
 assert value,label
 report['checks'].append(label)
def finish(error=None):
 for k,v in original.items():settings.set_editor_property(k,v)
 report['passed']=error is None
 if error:report['error']=error;u.log_error(error)
 path=Path(u.Paths.project_saved_dir())/'BoardValidation/inventory-debug.json'
 path.parent.mkdir(parents=True,exist_ok=True);path.write_text(json.dumps(report,indent=2))
 u.unregister_slate_post_tick_callback(handle);levels.editor_request_end_play()
 def stopped(_):
  if levels.is_in_play_in_editor():return
  u.unregister_slate_post_tick_callback(shutdown);u.SystemLibrary.quit_editor()
 shutdown=u.register_slate_post_tick_callback(stopped)
def tick(_):
 global stage,before,quote,dest,graph,identity,wait_at
 try:
  assert time.monotonic()-started<240,('timeout',stage)
  world=editor.get_game_world()
  if not world:return
  p=u.GameplayStatics.get_player_controller(world,0)
  if not p or not p.get_controlled_pawn():return
  run=subsystem(world,u.BoardRunSubsystem);travel=subsystem(world,u.BoardBiomeTravel)
  if travel.is_travel_transition_active():return
  on_board=isinstance(p,u.BoardNavigationController)
  if stage=='start' and on_board and p.is_navigation_ready() and not p.is_time_transition_paused():
   if p.get_board_seed()!=7:
    board=next(a for a in u.GameplayStatics.get_all_actors_of_class(world,u.Actor) if a.get_class().get_name()=='BP_BoardGenerator_C')
    board.set_editor_property('GenerationSeed',7);board.call_method('RegenerateBoard');return
   widgets=u.load_object(None,'/Script/UMG.Default__WidgetBlueprintLibrary').call_method('GetAllWidgetsOfClass',args=(world,u.BoardInventoryWidget,False))
   check('One functional native inventory widget',len(widgets)==1)
   w=widgets[0]
   check('New run starts with exactly two empty slots',slots(run.get_run_state())==(NONE,NONE))
   check('Normal seeded start has three owned items',len(run.get_run_state().owned_items)==3 and run.get_owned_item_capacity()==4)
   check('Explicit debug fixture unlock',run.debug_unlock_inventory())
   baseline=run.get_move_quote(u.BoardTerrain.MARSHLAND)
   check('No-equipment baseline has zero reduction',baseline.equipment_reduction==0)
   w.toggle_inventory();check('Backpack opens',w.is_inventory_open())
   time_before=run.get_run_state().elapsed_time_units;food_before=run.get_run_state().resources.food
   for item in items:
    w.select_item(item);check('Select '+str(item),w.get_selected_item()==item)
    check('Equip available '+str(item),w.equip_selected(0) and run.get_equipped_item(0)==item)
    if item in items[3:]:
     check('Arrival/folklore item has no travel modifier '+str(item),run.get_move_quote(u.BoardTerrain.MARSHLAND).equipment_reduction==0)
     check('Literal effect labelled '+str(item),('Farm + departure Morning' if item==u.BoardItem.MARTISOR else {u.BoardItem.GARLIC:'Strigoi',u.BoardItem.PELIN:'Iele',u.BoardItem.IRON_CROSS:'Muma'}[item]).lower() in w.get_inventory_feedback().lower())
   w.select_item(u.BoardItem.BOOTS);check('UI equip Boots slot 1',w.equip_selected(0))
   w.select_item(u.BoardItem.STAFF);check('UI equip Staff slot 2',w.equip_selected(1))
   check('Two distinct authoritative slots',slots(run.get_run_state())==(u.BoardItem.BOOTS,u.BoardItem.STAFF))
   q=run.get_move_quote(u.BoardTerrain.MARSHLAND)
   check('UI Boots + Staff -> rain marsh synergy reduction 3',q.equipment_reduction==3)
   check('Rest exception untouched',run.get_move_quote(u.BoardTerrain.REST).time_cost==1 and run.get_move_quote(u.BoardTerrain.REST).food_cost==0)
   check('All swaps cost no time/Food',run.get_run_state().elapsed_time_units==time_before and run.get_run_state().resources.food==food_before)
   w.select_item(u.BoardItem.BOOTS);check('Moving duplicate into slot 2 clears slot 1',w.equip_selected(1) and slots(run.get_run_state())==(NONE,u.BoardItem.BOOTS))
   check('Clear slot through UI',w.clear_slot(1) and slots(run.get_run_state())==(NONE,NONE))
   check('Clearing restores baseline quote',run.get_move_quote(u.BoardTerrain.MARSHLAND).export_text()==baseline.export_text())
   check('Three-item legacy debug flags refused',not run.debug_set_travel_equipment(True,True,True))
   w.select_item(u.BoardItem.BOOTS);w.equip_selected(0)
   w.select_item(u.BoardItem.STAFF);w.equip_selected(1)
   w.toggle_inventory();check('Backpack closes',not w.is_inventory_open())
   p.adjust_board_resources(0,1000-run.get_run_state().resources.food)
   check('Fixture deadline extension',run.try_grant_additional_days(30,'inventory/test/horizon'))
   dest=p.get_available_destinations()[0]
   check('Transition fixture uses real Graveyard node',dest.node_type==u.BoardNodeType.GRAVEYARD)
   graph=[n.export_text() for n in p.get_navigation_nodes()]
   before=run.get_run_state();quote=p.get_destination_move_quote(dest.node_id);identity=run.get_path_name()
   check('Commit route',p.select_destination(dest.node_id))
   check('Commit blocks equipment edits',not w.clear_slot(0) and not run.equip_item(1,u.BoardItem.GARLIC))
   check('Commit leaves departure state intact',run.get_run_state().export_text()==before.export_text())
   p.fast_forward_turn_resolution();stage='graveyard'
  elif stage=='graveyard' and 'LVL_Biome_Graveyard' in world.get_name():
   check('Same game-instance run in Graveyard',run.get_path_name()==identity)
   s=run.get_run_state();m=s.movement_history[-1]
   check('Two slots persist board -> Graveyard',slots(s)==slots(before))
   check('History snapshots both item identities',(m.equipped_items_snapshot.slot1,m.equipped_items_snapshot.slot2)==slots(before))
   check('Committed time/Food charged exactly',m.time_charged==quote.time_cost and m.food_spent==quote.food_cost)
   check('Forecast unchanged',list(s.daily_weather)==list(before.daily_weather))
   wait_at=time.monotonic();stage='exit'
  elif stage=='exit' and time.monotonic()-wait_at>1:
   exits=u.GameplayStatics.get_all_actors_with_tag(world,u.Name('Graveyard.EncounterExit'))
   if not exits:return
   pawn=p.get_controlled_pawn();half=pawn.get_component_by_class(u.CapsuleComponent).get_scaled_capsule_half_height()
   pawn.set_actor_location(exits[0].get_actor_location()+u.Vector(0,0,half+4),False,True)
   stage='return'
  elif stage=='return' and on_board and p.is_navigation_ready() and not p.is_time_transition_paused():
   s=run.get_run_state()
   check('Two slots persist Graveyard -> board',slots(s)==slots(before))
   check('Graph unchanged through transition',[n.export_text() for n in p.get_navigation_nodes()]==graph)
   check('Exactly one committed movement',len(s.movement_history)==len(before.movement_history)+1)
   check('Returned to correct node',p.get_current_node_id()==dest.node_id)
   w=u.load_object(None,'/Script/UMG.Default__WidgetBlueprintLibrary').call_method('GetAllWidgetsOfClass',args=(world,u.BoardInventoryWidget,False))[0]
   w.select_item(u.BoardItem.LANTERN);check('Free swap after return',w.equip_selected(0))
   check('Replacement immediately updates state',slots(run.get_run_state())==(u.BoardItem.LANTERN,u.BoardItem.STAFF))
   check('Legacy bridge uses same authoritative slots',run.debug_set_travel_equipment(False,False,True) and slots(run.get_run_state())==(u.BoardItem.LANTERN,NONE))
   check('Clear both slots after return',w.clear_slot(0) and w.clear_slot(1))
   check('No-equipment reduction after return',all(run.get_move_quote(t).equipment_reduction==0 for t in (u.BoardTerrain.REST,u.BoardTerrain.MARSHLAND,u.BoardTerrain.FOREST)))
   check('New run reset requested',True);p.replay_run(7);stage='reset'
  elif stage=='reset' and on_board and p.is_navigation_ready() and not p.is_time_transition_paused():
   check('Replay clears equipment',slots(run.get_run_state())==(NONE,NONE))
   check('Replay restores normal ownership and capacity',len(run.get_run_state().owned_items)==3 and run.get_owned_item_capacity()==4 and not run.get_run_state().get_editor_property('bDebugInventoryActive'))
   finish()
 except:finish(traceback.format_exc())
handle=u.register_slate_post_tick_callback(tick)
levels.editor_request_begin_play()
