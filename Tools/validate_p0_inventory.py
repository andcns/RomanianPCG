"""Disposable PIE: normal capacity, atomic shop replacements, three shop outcomes, three weather round trips, F7 action and reset.
Only transient defaults and test-world actors are changed. No assets, puzzle or generator saved.
Run UnrealEditor-Cmd with board map, -nullrhi -nosound -unattended -ExecutePythonScript=<this file>.
"""
import json,time,traceback
from pathlib import Path
import unreal as u
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem);levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
assert not levels.is_in_play_in_editor()
settings=u.load_object(None,'/Script/RomanianPCG.Default__BoardNavigationSettings')
changes={'bArcadePacing':False,'bArcadeWeather':False,'bRandomizeSeedOnNewRun':False,'bEnableGraveyardEncounter':True,'StartingFood':1000,'StartingBani':10,
 'MinimumJourneyDays':1,'TravelSpeed':100000.,'TurnResolutionDuration':.15,'TravelNodeWeight':100,'LateTravelNodeWeight':100,
 'RumorNodeWeight':0,'LateRumorNodeWeight':0,'EncounterNodeWeight':0,'LateEncounterNodeWeight':0,'NodeTypeOverrides':[],
 'TravelFolkloreChancePercent':0}
original={k:settings.get_editor_property(k) for k in [*changes,'WeatherClusters','RecoveryWeights']}
for k,v in changes.items():settings.set_editor_property(k,v)
settings.set_editor_property('RecoveryWeights',[u.BoardRecoveryWeight(pressure=w.pressure,chance_percent=0) for w in original['RecoveryWeights']])
weathers=[u.BoardWeather.CLEAR,u.BoardWeather.RAIN,u.BoardWeather.HEAVY_FOG]
items=[u.BoardItem.BOOTS,u.BoardItem.STAFF,u.BoardItem.LANTERN,u.BoardItem.GARLIC,u.BoardItem.PELIN,u.BoardItem.IRON_CROSS,u.BoardItem.MARTISOR]
report={'passed':False,'checks':[],'cases':[]};case=0;stage='between';started=time.monotonic();seeded=None
u.EditorPythonScripting.set_keep_python_script_alive(True)
def subsystem(world,cls):return u.load_object(None,'/Script/Engine.Default__SubsystemBlueprintLibrary').call_method('GetGameInstanceSubsystem',args=(world,cls))
def check(label,ok):
 assert ok,(case,stage,label)
 report['checks'].append(str(case)+': '+label)
 u.log('P0 inventory check '+str(case)+': '+label)
def slots(s):return (s.equipped_items.slot1,s.equipped_items.slot2)
def widgets(world,cls):return u.load_object(None,'/Script/UMG.Default__WidgetBlueprintLibrary').call_method('GetAllWidgetsOfClass',args=(world,cls,False))
def finish(error=None):
 report['passed']=error is None
 if error:report['error']=error;u.log_error(error)
 p=Path(u.Paths.project_saved_dir())/'BoardValidation/p0-inventory.json';p.parent.mkdir(parents=True,exist_ok=True);p.write_text(json.dumps(report,indent=2))
 for k,v in original.items():settings.set_editor_property(k,v)
 u.unregister_slate_post_tick_callback(handle);levels.editor_request_end_play()
 def stopped(_):
  if levels.is_in_play_in_editor():return
  u.unregister_slate_post_tick_callback(shutdown);u.SystemLibrary.quit_editor()
 shutdown=u.register_slate_post_tick_callback(stopped)
def tick(_):
 global case,stage,seeded,initial,approach,target,owned,bank,equipped,identity,before,quote,graph
 try:
  assert time.monotonic()-started<480,('timeout',case,stage)
  if stage=='between':
   if levels.is_in_play_in_editor():return
   settings.set_editor_property('NodeTypeOverrides',[])
   settings.set_editor_property('WeatherClusters',[u.BoardWeatherCluster(difficulty_band=c.difficulty_band,days=[weathers[case]]*5) for c in original['WeatherClusters']])
   levels.editor_request_begin_play();stage='start';return
  world=editor.get_game_world();p=world and u.GameplayStatics.get_player_controller(world,0)
  if not p or not p.get_controlled_pawn():return
  run=subsystem(world,u.BoardRunSubsystem);travel=subsystem(world,u.BoardBiomeTravel)
  if travel.is_travel_transition_active():return
  on_board=isinstance(p,u.BoardNavigationController)
  if on_board and (not p.is_navigation_ready() or p.is_time_transition_paused()):return
  if stage=='start' and on_board:
   board=next(a for a in u.GameplayStatics.get_all_actors_of_class(world,u.Actor) if a.get_class().get_name()=='BP_BoardGenerator_C')
   board.set_editor_property('GenerationSeed',7);board.call_method('RegenerateBoard')
   approach=p.get_available_destinations()[0];target=p.call_method('GetOutgoingNodeIDs',args=(approach.node_id,))[0]
   settings.set_editor_property('NodeTypeOverrides',[
    u.BoardNodeTypeOverride(board_seed=7,node_id=approach.node_id,node_type=u.BoardNodeType.RUMOR,rumor_food_price=0 if case==0 else 3),
    u.BoardNodeTypeOverride(board_seed=7,node_id=target,node_type=u.BoardNodeType.GRAVEYARD)])
   board.call_method('RegenerateBoard');initial=run.get_run_state();owned=list(initial.owned_items)
   check('Three distinct starting items',len(owned)==len(set(owned))==3)
   check('Normal capacity includes equipped',run.get_owned_item_capacity()==4 and not initial.get_editor_property('bDebugInventoryActive'))
   if seeded is None:seeded=owned
   check('Seeded inventory independent of weather and node generation',owned==seeded)
   check('No initial equipment',slots(initial)==(u.BoardItem.NONE,u.BoardItem.NONE))
   missing=next(i for i in items if i not in owned)
   check('Unowned item cannot equip',not run.equip_item(0,missing))
   check('Fixture horizon',run.try_grant_additional_days(100,'p0/test/horizon'))
   check('Villager movement',p.select_destination(approach.node_id));p.fast_forward_turn_resolution();stage='shop'
  elif stage=='shop' and on_board and not p.is_travelling() and p.is_rumor_open():
   w=next(w for w in widgets(world,u.BoardRumorWidget) if w.is_in_viewport())
   if case>0:
    check('Shop waits for advice decision',not w.is_shop_available())
    check('Paid or declined interaction',p.resolve_rumor(case==1))
   check('Optional shop after interaction',w.is_shop_available())
   w.toggle_shop();s=run.get_run_state();missing=next(i for i in items if i not in s.owned_items)
   bank=s.resources.bani;p.adjust_board_resources(-bank,0);poor=run.get_run_state().export_text()
   check('Poor purchase rejected in widget',not w.buy_item(missing))
   check('Poor failure leaves entire run unchanged',run.get_run_state().export_text()==poor)
   p.adjust_board_resources(bank,0);label=w.get_offer_label(missing);check('Offer shows Bani price','Bani' in label)
   check('Purchase through existing villager UI',w.buy_item(missing));s=run.get_run_state();owned=list(s.owned_items)
   check('Exact authored Bani accounting',s.resources.bani==bank-(3 if missing in items[:3] else 2));bank=s.resources.bani
   check('Four owned maximum',len(owned)==4)
   full=s.export_text();fifth=next(i for i in items if i not in owned)
   check('Duplicate purchase refused',not w.buy_item(missing));check('Fifth item refused',not w.buy_item(fifth))
   check('No charge on duplicate or full',run.get_run_state().export_text()==full)
   check('Invalid item refused',not w.buy_item(u.BoardItem.NONE))
   check('Capacity shown including equipped','4 / 4' in w.get_shop_summary() and 'includes equipped' in w.get_shop_summary())
   check('Full backpack explains explicit replacement','choose an owned item' in w.get_replacement_selection_label().lower())
   check('Cannot select an unowned surrender',not w.select_item_to_replace(fifth))
   check('Equip first owned item for replacement test',run.equip_item(0,owned[0]))
   check('Equip second owned item unchanged',run.equip_item(1,owned[1]))
   replaced=owned[0];other_slot=owned[1]
   check('Choose equipped item to replace',w.select_item_to_replace(replaced))
   check('Replacement label identifies equipped slot','slot 1' in w.get_replacement_selection_label())
   check('Offer explains replacement and price','Replace' in w.get_offer_label(fifth) and 'Bani' in w.get_offer_label(fifth))
   p.adjust_board_resources(-bank,0);poor=run.get_run_state().export_text()
   check('Unaffordable exchange rejected',not w.buy_item(fifth))
   check('Failed exchange keeps money ownership slots and history',run.get_run_state().export_text()==poor)
   p.adjust_board_resources(bank,0);before_exchange=run.get_run_state()
   check('Explicit exchange succeeds at full capacity',w.buy_item(fifth));s=run.get_run_state()
   price=3 if fifth in items[:3] else 2
   check('Exchange charges full price with no resale refund',s.resources.bani==bank-price)
   check('Exchange removes only selected owned item',len(s.owned_items)==4 and replaced not in s.owned_items and fifth in s.owned_items)
   check('Equipped replacement inherits only its slot',slots(s)==(fifth,other_slot))
   check('Exchange does not consume Food or time',s.resources.food==before_exchange.resources.food and s.elapsed_time_units==before_exchange.elapsed_time_units)
   check('One auditable exchange transaction',len(s.event_history)==len(before_exchange.event_history)+1 and s.event_history[-1].replaced_item==replaced)
   check('Selection clears after success',w.get_item_to_replace()==u.BoardItem.NONE)
   exchange_snapshot=s.export_text()
   check('Stale replacement request rejected',not run.purchase_item(next(i for i in items if i not in s.owned_items),replaced))
   check('Stale request leaves all state unchanged',run.get_run_state().export_text()==exchange_snapshot)
   # Trade an unequipped item for the item surrendered above, with the same normal pricing.
   spare=s.owned_items[3];bank=s.resources.bani
   check('Select unequipped backpack item',w.select_item_to_replace(spare))
   check('Previously surrendered stock can be bought again',w.buy_item(replaced));s=run.get_run_state()
   check('Repurchase charges once and preserves two slots',s.resources.bani==bank-(3 if replaced in items[:3] else 2) and slots(s)==(fifth,other_slot))
   check('Replacement cannot expand owned capacity',len(s.owned_items)==4 and len(set(s.owned_items))==4)
   owned=list(s.owned_items);bank=s.resources.bani
   check('Selection can be cancelled',w.select_item_to_replace(owned[2]) and w.select_item_to_replace(u.BoardItem.NONE) and w.get_item_to_replace()==u.BoardItem.NONE)
   check('Select before closing shop',w.select_item_to_replace(owned[2]))
   w.toggle_shop();check('Closing shop clears selection',w.get_item_to_replace()==u.BoardItem.NONE)
   w.toggle_shop()
   fifth=next(i for i in items if i not in owned)
   p.dismiss_rumor();check('Shop closed on Continue',run.get_run_state().villager_shop_node_id==-1)
   inv=widgets(world,u.BoardInventoryWidget)[0]
   for slot in range(2):inv.select_item(owned[slot]);check('Owned item equips',inv.equip_selected(slot))
   check('Equipping preserves four owned',len(run.get_run_state().owned_items)==4)
   check('Unowned still refused',not run.equip_item(0,fifth));check('Only two slots',not run.equip_item(2,owned[2]))
   equipped=slots(run.get_run_state());identity=run.get_path_name();graph=[n.export_text() for n in p.get_navigation_nodes()]
   check('Encounter is existing next route',next(n for n in p.get_available_destinations() if n.node_id==target).node_type==u.BoardNodeType.GRAVEYARD)
   before=run.get_run_state();quote=p.get_destination_move_quote(target);check('Enter encounter',p.select_destination(target));p.fast_forward_turn_resolution();stage='graveyard'
  elif stage=='graveyard' and not on_board:
   s=run.get_run_state();check('Same run instance across maps',run.get_path_name()==identity)
   check('Ownership and two slots persist into Graveyard',list(s.owned_items)==owned and slots(s)==equipped)
   check('Bani persist into Graveyard',s.resources.bani==bank);check('Normal capacity remains four',run.get_owned_item_capacity()==4)
   check('Unowned cannot equip in Graveyard',not run.equip_item(0,next(i for i in items if i not in owned)))
   exits=u.GameplayStatics.get_all_actors_with_tag(world,u.Name('Graveyard.EncounterExit'))
   if not exits:return
   # Existing exit behavior only. This test does not invoke or modify a bell puzzle.
   check('Existing encounter exit available',u.GameplayStatics.get_game_mode(world).can_exit_graveyard())
   pawn=p.get_controlled_pawn();half=pawn.get_component_by_class(u.CapsuleComponent).get_scaled_capsule_half_height()
   pawn.set_actor_location(exits[0].get_actor_location()+u.Vector(0,0,half+4),False,True);stage='return'
  elif stage=='return' and on_board:
   s=run.get_run_state();check('Normal owned inventory persists on board return',list(s.owned_items)==owned and slots(s)==equipped and s.resources.bani==bank)
   check('Return cannot expand capacity',run.get_owned_item_capacity()==4 and not run.equip_item(0,next(i for i in items if i not in owned)))
   check('Gameplay graph unchanged',[n.export_text() for n in p.get_navigation_nodes()]==graph)
   check('Travel charged once',len(s.movement_history)==len(before.movement_history)+1 and s.movement_history[-1].time_charged==quote.time_cost)
   if case==2:
    p.debug_unlock_inventory();s=run.get_run_state()
    check('F7 action unlocks seven with visible flag',len(s.owned_items)==7 and run.get_owned_item_capacity()==7 and s.get_editor_property('bDebugInventoryActive'))
    check('Debug keeps two slots',not run.equip_item(2,u.BoardItem.BOOTS))
   report['cases'].append({'advice':['free','paid','declined'][case],'weather':str(weathers[case]),'owned':[str(i) for i in owned],'bani_after_purchase':bank})
   p.replay_run(7);stage='reset'
  elif stage=='reset' and on_board and run.get_run_state().moves_completed==0 and run.get_run_state().elapsed_time_units==0:
   s=run.get_run_state();check('New Run restores seeded three items',list(s.owned_items)==seeded)
   check('New Run resets capacity and debug',run.get_owned_item_capacity()==4 and not s.get_editor_property('bDebugInventoryActive'))
   check('New Run resets Bani and equipment',s.resources.bani==10 and slots(s)==(u.BoardItem.NONE,u.BoardItem.NONE))
   case+=1
   if case==3:finish();return
   levels.editor_request_end_play();stage='between'
 except:finish(traceback.format_exc())
handle=u.register_slate_post_tick_callback(tick)
