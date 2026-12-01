"""Disposable PIE: genuine Muma arrival -> pending +2 through Graveyard -> next move.
Fixture authors Forest metadata on seed-7 node 7. An ordinary foggy Marshland
approach reaches Afternoon naturally. No clock/state injection, production debug
API, map/asset saves, puzzle edits, or travel-cost changes.
"""
import json,time,traceback
from pathlib import Path
import unreal as u

editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
assert not levels.is_in_play_in_editor()
settings=u.load_object(None,'/Script/RomanianPCG.Default__BoardNavigationSettings')
changes={'bArcadePacing':False,'bArcadeWeather':False,'bEnableGraveyardEncounter':True,'bRandomizeSeedOnNewRun':False,'StartingFood':10000,
 'TravelSpeed':100000.,'TurnResolutionDuration':.15,'MinimumJourneyDays':1,
 'TravelNodeWeight':0,'LateTravelNodeWeight':0,'RumorNodeWeight':0,'LateRumorNodeWeight':0,
 'EncounterNodeWeight':100,'LateEncounterNodeWeight':100,'NodeTypeOverrides':[]}
original={k:settings.get_editor_property(k) for k in [*changes,'WeatherClusters','RecoveryWeights','EarlyTerrainWeights','LateTerrainWeights']}
for k,v in changes.items():settings.set_editor_property(k,v)
settings.set_editor_property('WeatherClusters',[u.BoardWeatherCluster(difficulty_band=c.difficulty_band,days=[u.BoardWeather.HEAVY_FOG]*5) for c in original['WeatherClusters']])
settings.set_editor_property('RecoveryWeights',[u.BoardRecoveryWeight(pressure=w.pressure,chance_percent=0) for w in original['RecoveryWeights']])
report={'passed':False,'fixture':__doc__,'checks':[]}
stage='start';started=time.monotonic()
u.EditorPythonScripting.set_keep_python_script_alive(True)

def subsystem(world,cls):return u.load_object(None,'/Script/Engine.Default__SubsystemBlueprintLibrary').call_method('GetGameInstanceSubsystem',args=(world,cls))
def check(label,ok):
 assert ok,label
 report['checks'].append(label)
def finish(error=None):
 report['passed']=error is None
 if error:report['error']=error;u.log_error(error)
 target=Path(u.Paths.project_saved_dir())/'BoardValidation/folklore-transition.json'
 target.parent.mkdir(parents=True,exist_ok=True);target.write_text(json.dumps(report,indent=2))
 for k,v in original.items():settings.set_editor_property(k,v)
 u.unregister_slate_post_tick_callback(handle);levels.editor_request_end_play()
 def shutdown(_):
  if levels.is_in_play_in_editor():return
  u.unregister_slate_post_tick_callback(shutdown_handle);u.SystemLibrary.quit_editor()
 shutdown_handle=u.register_slate_post_tick_callback(shutdown)

def tick(_):
 global stage,dest,quote,identity,arrived,saved,wait_at,second_quote,departure_elapsed
 try:
  assert time.monotonic()-started<180,('timeout',stage)
  world=editor.get_game_world();p=world and u.GameplayStatics.get_player_controller(world,0)
  if not p or not p.get_controlled_pawn():return
  run=subsystem(world,u.BoardRunSubsystem);travel=subsystem(world,u.BoardBiomeTravel)
  on_board=isinstance(p,u.BoardNavigationController)
  if travel.is_travel_transition_active():return
  if stage=='start' and on_board and p.is_navigation_ready() and not p.is_time_transition_paused():
   board=next(a for a in u.GameplayStatics.get_all_actors_of_class(world,u.Actor) if a.get_class().get_name()=='BP_BoardGenerator_C')
   board.set_editor_property('GenerationSeed',7);board.call_method('RegenerateBoard')
   approach=p.get_available_destinations()[0]
   forest=next(n.environmental_tags for n in p.get_navigation_nodes() if 'Environment.Forest' in n.environmental_tags.export_text())
   settings.set_editor_property('EarlyTerrainWeights',[0,0,0,0,100,0]);settings.set_editor_property('LateTerrainWeights',[0,0,0,0,100,0])
   target=p.call_method('GetOutgoingNodeIDs',args=(approach.node_id,))[0]
   settings.set_editor_property('NodeTypeOverrides',[
    u.BoardNodeTypeOverride(board_seed=7,node_id=approach.node_id,node_type=u.BoardNodeType.RUMOR,rumor_food_price=3),
    u.BoardNodeTypeOverride(board_seed=7,node_id=target,node_type=u.BoardNodeType.GRAVEYARD,environmental_tags=forest)])
   board.call_method('RegenerateBoard')
   check('Test horizon granted',run.try_grant_additional_days(100,'folklore/transition/horizon'))
   check('Paid villager approach selected',p.select_destination(approach.node_id));p.fast_forward_turn_resolution();stage='approach'
  elif stage=='approach' and on_board and not p.is_travelling() and not p.is_time_transition_paused():
   if p.is_rumor_open():
    check('Local report purchased before Graveyard',p.resolve_rumor(True))
    bought=run.get_run_state().get_editor_property('PaidVillagerAdvice')
    check('One real local report stored',len(bought)==1)
    report['paid_report']=str(bought[0].text)
    p.dismiss_rumor();return
   dest=p.get_available_destinations()[0]
   check('Authored Forest + Encounter metadata',dest.node_type==u.BoardNodeType.GRAVEYARD and 'Environment.Forest' in dest.environmental_tags.export_text())
   check('Guaranteed generated Muma presence',dest.folklore_presence.get_editor_property('bMuma'))
   check('Ordinary approach naturally reaches Afternoon',run.get_conditions().phase==u.BoardTimePhase.AFTERNOON)
   departure_elapsed=run.get_run_state().elapsed_time_units
   check('Actual two slots empty',run.equip_item(0,u.BoardItem.NONE) and run.equip_item(1,u.BoardItem.NONE))
   quote=p.get_destination_move_quote(dest.node_id);identity=run.get_path_name()
   check('Real ordinary movement committed',p.select_destination(dest.node_id));p.fast_forward_turn_resolution();stage='graveyard'
  elif stage=='graveyard' and 'LVL_Biome_Graveyard' in world.get_name():
   s=run.get_run_state();check('Same authoritative run after entry',run.get_path_name()==identity)
   check('Actual Muma outcome queues two units',s.pending_folklore_time==2 and s.folklore_history[-1].get_editor_property('bMumaActive'))
   check('Only committed travel time charged',s.elapsed_time_units==departure_elapsed+quote.time_cost)
   saved=s;report['muma_reason']=s.folklore_history[-1].reason
   report['movement']=s.movement_history[-1].export_text();wait_at=time.monotonic();stage='exit'
  elif stage=='exit' and time.monotonic()-wait_at>.3:
   exits=u.GameplayStatics.get_all_actors_with_tag(world,u.Name('Graveyard.EncounterExit'))
   if not exits:return
   pawn=p.get_controlled_pawn();half=pawn.get_component_by_class(u.CapsuleComponent).get_scaled_capsule_half_height()
   pawn.set_actor_location(exits[0].get_actor_location()+u.Vector(0,0,half+4),False,True);stage='return'
  elif stage=='return' and on_board and p.is_navigation_ready() and not p.is_time_transition_paused():
   s=run.get_run_state()
   check('Clock, resources and movement history unchanged through return',s.elapsed_time_units==saved.elapsed_time_units and s.resources.export_text()==saved.resources.export_text() and [m.export_text() for m in s.movement_history]==[m.export_text() for m in saved.movement_history])
   check('Presence, outcomes, equipment and forecast unchanged through return',[f.export_text() for f in s.folklore_assignments]==[f.export_text() for f in saved.folklore_assignments] and [f.export_text() for f in s.folklore_history]==[f.export_text() for f in saved.folklore_history] and s.equipped_items.export_text()==saved.equipped_items.export_text() and list(s.daily_weather)==list(saved.daily_weather))
   check('Pending delay survives both map transitions',s.pending_folklore_time==2)
   bought=s.get_editor_property('PaidVillagerAdvice')
   check('Purchased local report survives both map transitions unchanged',len(bought)==1 and str(bought[0].text)==report['paid_report'])
   check('Journey retains purchased report after Graveyard return',report['paid_report'] in p.get_journey_report())
   check('Rest preview excludes delay',run.get_move_quote(u.BoardTerrain.REST).time_cost==1 and run.get_move_quote(u.BoardTerrain.REST).folklore_time_cost==0)
   check('Invalid destination cannot consume pending',not p.select_destination(999999) and run.get_run_state().pending_folklore_time==2)
   choices=[n for n in p.get_available_destinations() if n.terrain!=u.BoardTerrain.REST]
   check('Next ordinary move available',bool(choices));next_node=choices[0]
   check('Explicit development fixture owns protection items',run.debug_unlock_inventory())
   check('Equip actual protection slots for next arrival',run.equip_item(0,u.BoardItem.GARLIC) and run.equip_item(1,u.BoardItem.IRON_CROSS))
   second_quote=p.get_destination_move_quote(next_node.node_id)
   check('Preview reports pending +2 separately',second_quote.folklore_time_cost==2)
   check('Preview retains pending',run.get_run_state().pending_folklore_time==2)
   check('Next move committed',p.select_destination(next_node.node_id));p.fast_forward_turn_resolution();stage='consumed'
  elif stage=='consumed' and len(run.get_run_state().movement_history)==3:
   s=run.get_run_state();m=s.movement_history[-1]
   check('Next actual move consumes pending exactly once',s.pending_folklore_time==0 and m.folklore_time_cost==2)
   check('Next move honors frozen quoted charge',m.time_charged==second_quote.time_cost and m.food_spent==second_quote.food_cost)
   check('No duplicate first-node Muma outcome',sum(r.node_id==dest.node_id for r in s.folklore_history)==1)
   report['next_movement']=m.export_text();finish()
 except:finish(traceback.format_exc())

handle=u.register_slate_post_tick_callback(tick);levels.editor_request_begin_play()
