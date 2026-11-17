"""Fresh disposable PIE, no asset saves. Native matrix also covers all departure phases.
UnrealEditor-Cmd <uproject> /Game/TopDown/Lvl_TopDown -unattended -nullrhi
-nosound -ExecutePythonScript=<absolute path to this file>.
"""
import json,time,traceback
from pathlib import Path
import unreal as u

editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
assert 'Lvl_TopDown' in editor.get_editor_world().get_name() and not levels.is_in_play_in_editor()
settings=u.load_object(None,'/Script/RomanianPCG.Default__BoardNavigationSettings')
changes={'bArcadePacing':False,'bArcadeWeather':False,'TravelSpeed':100000.,'TurnResolutionDuration':.15,'bRandomizeSeedOnNewRun':False,
 'bEnableGraveyardEncounter':False,'TravelFolkloreChancePercent':0,'TravelNodeWeight':100,'LateTravelNodeWeight':100,
 'RumorNodeWeight':0,'LateRumorNodeWeight':0,'EncounterNodeWeight':0,'LateEncounterNodeWeight':0}
original={k:settings.get_editor_property(k) for k in [*changes,'WeatherClusters','RecoveryWeights']}
for k,v in changes.items():settings.set_editor_property(k,v)
settings.set_editor_property('RecoveryWeights',[u.BoardRecoveryWeight(pressure=w.pressure,chance_percent=0) for w in original['RecoveryWeights']])
weathers=[u.BoardWeather.CLEAR,u.BoardWeather.RAIN,u.BoardWeather.HEAVY_FOG]
terrains=[u.BoardTerrain.REST,u.BoardTerrain.FARM_FIELDS,u.BoardTerrain.HILLS,u.BoardTerrain.MOUNTAIN_PATH,u.BoardTerrain.MARSHLAND,u.BoardTerrain.FOREST]
tags=['Environment.Rest','Environment.Farm','Environment.Hills','Environment.MountainPath','Environment.Marshland','Environment.Forest']
report={'passed':False,'fixture':'Transient constant-weather forecasts; default cost table; no recovery offers; +100 days for test traversal only','quotes':0,'moves':[],'metadata_nodes':0,'midnight_moves':0}
case=0;stage='start';started=time.monotonic();path=[]
u.EditorPythonScripting.set_keep_python_script_alive(True)

def forecast(w):
 settings.set_editor_property('WeatherClusters',[u.BoardWeatherCluster(difficulty_band=c.difficulty_band,days=[w]*5) for c in original['WeatherClusters']])
forecast(weathers[0])

def subsystem(world):
 run = u.load_object(None,'/Script/Engine.Default__SubsystemBlueprintLibrary').call_method('GetGameInstanceSubsystem',args=(world,u.BoardRunSubsystem))
 if run.can_edit_equipment() and not run.get_run_state().get_editor_property('bDebugInventoryActive'):
  assert run.debug_unlock_inventory(), 'Explicit development equipment fixture'
 return run

def flags(e):return (e.get_editor_property('bBoots'),e.get_editor_property('bStaff'),e.get_editor_property('bLantern'))
def state_flags(s):
 items=(s.equipped_items.slot1,s.equipped_items.slot2)
 return tuple(i in items for i in (u.BoardItem.BOOTS,u.BoardItem.STAFF,u.BoardItem.LANTERN))

def expected(terrain,weather,phase,e,food):
 row=next(r for r in settings.get_editor_property('TerrainCosts') if r.terrain==terrain)
 authored=getattr(getattr(row,['clear','rain','heavy_fog'][weathers.index(weather)]),['morning','noon','afternoon','evening'][int(phase)])
 t=terrains.index(terrain);b,s,l=e
 reduction=0 if t==0 else int(b and weather==u.BoardWeather.RAIN and t in [4,5]) + (2 if b and weather==u.BoardWeather.RAIN and t==4 else 1 if s and t in [1,2,4] else 0) * int(s) + int(l and weather==u.BoardWeather.HEAVY_FOG)
 base=max(1,authored-reduction)
 return authored,reduction,base,(1 if t==0 else base if food>=3*base else 2*base),(0 if t==0 or food<3*base else 3*base)

def metadata(p):
 nodes={n.node_id:n for n in p.get_navigation_nodes()}
 for n in nodes.values():
  out=list(p.call_method('GetOutgoingNodeIDs',args=(n.node_id,)))
  assert n.get_editor_property('bAtCrossroads')==(len(set(out)) in [2,3])
  cross=len(set(out))==1 and len(set(p.call_method('GetOutgoingNodeIDs',args=(out[0],)))) in [2,3]
  assert n.get_editor_property('bBeforeCrossroads')==cross
  text=n.environmental_tags.export_text()
  assert tags[terrains.index(n.terrain)] in text,(n.node_id,text,n.terrain)
  assert n.node_type!=u.BoardNodeType.GRAVEYARD or 'Environment.BurialGround' in text
  report['metadata_nodes']+=1

def finish(error=None):
 report['passed']=error is None
 if error:report['error']=error;u.log_error(error)
 target=Path(u.Paths.project_saved_dir())/'BoardValidation/travel-equipment.json'
 target.parent.mkdir(parents=True,exist_ok=True);target.write_text(json.dumps(report,indent=2))
 for k,v in original.items():settings.set_editor_property(k,v)
 u.unregister_slate_post_tick_callback(handle);levels.editor_request_end_play()
 def stopped(_):
  if levels.is_in_play_in_editor():return
  u.unregister_slate_post_tick_callback(shutdown);u.SystemLibrary.quit_editor()
 shutdown=u.register_slate_post_tick_callback(stopped)

def tick(_):
 global stage,case,path,chosen,quote,before,committed_flags
 try:
  assert time.monotonic()-started<300,('timeout',stage,case)
  world=editor.get_game_world();p=world and u.GameplayStatics.get_player_controller(world,0)
  if not isinstance(p,u.BoardNavigationController) or not p.is_navigation_ready():return
  run=subsystem(world)
  if p.is_time_transition_paused():return
  if stage=='start':
   if p.get_board_seed()!=11:p.replay_run(11);return
   s=run.get_run_state();assert state_flags(s)==(False,False,False)
   metadata(p);certificate=(s.optimal_route_cost,list(s.certified_route),s.initial_deadline)
   for mask in range(7):
    e=tuple(bool(mask&(1<<bit)) for bit in range(3));assert run.debug_set_travel_equipment(*e)
    for terrain in terrains:
     base=expected(terrain,weathers[case],0,e,10000)[2]
     for food in [0,3*base-1,3*base,10000]:
      p.adjust_board_resources(0,food-run.get_run_state().resources.food)
      assert run.get_run_state().resources.food==food
      q=run.get_move_quote(terrain);want=expected(terrain,weathers[case],0,e,food)
      got=(q.authored_base_time_cost,q.equipment_reduction,q.base_time_cost,q.time_cost,q.food_cost)
      assert got==want,(case,mask,terrain,food,got,want)
      assert flags(q.equipment_snapshot)==e
      report['quotes']+=1
   s=run.get_run_state();assert certificate==(s.optimal_route_cost,list(s.certified_route),s.initial_deadline)
   assert run.try_grant_additional_days(100,'batch-a/test-horizon')
   path=list(s.certified_route);stage='choose'
  elif stage=='choose':
   if p.is_travelling():return
   if not path:
    assert run.get_run_state().status==u.BoardRunStatus.SUCCEEDED
    case+=1
    if case==len(weathers):finish();return
    forecast(weathers[case]);p.dismiss_journey_report();p.replay_run(11);stage='start';return
   committed_flags=tuple(bool((len(path)%7)&(1<<bit)) for bit in range(3))
   assert run.debug_set_travel_equipment(*committed_flags)
   dest=path.pop(0)
   chosen=next(n for n in p.get_available_destinations() if n.node_id==dest)
   # Alternate affordable and positive-insufficient supply balances.
   base=run.get_move_quote(chosen.terrain).base_time_cost
   food=3*base if len(path)%2 else max(1,3*base-1)
   p.adjust_board_resources(0,food-run.get_run_state().resources.food)
   quote=p.get_destination_move_quote(chosen.node_id);before=run.get_run_state()
   assert p.select_destination(chosen.node_id)
   assert not run.debug_set_travel_equipment(False,False,False)
   assert run.get_run_state().export_text()==before.export_text()
   p.fast_forward_turn_resolution();stage='arrive'
  elif stage=='arrive':
   if p.is_travelling():return
   after=run.get_run_state();record=after.movement_history[-1]
   assert after.elapsed_time_units-before.elapsed_time_units==quote.time_cost
   assert record.food_spent==quote.food_cost and record.authored_base_time==quote.authored_base_time_cost
   assert record.equipment_reduction==quote.equipment_reduction and record.base_time==quote.base_time_cost
   assert flags(record.equipment_snapshot)==committed_flags==state_flags(after)
   assert list(after.daily_weather)==list(before.daily_weather)
   assert record.destination==chosen.node_id and len(after.movement_history)==len(before.movement_history)+1
   reward=chosen.food_gain if not chosen.is_finish else 0
   farm=chosen.terrain==u.BoardTerrain.FARM_FIELDS or 'Environment.Farm' in chosen.environmental_tags.export_text()
   delta=(0 if reward>0 else -min(1,before.resources.food-quote.food_cost)) if farm and before.elapsed_time_units%12<3 and not chosen.is_finish else reward
   assert record.arrival_food.food_delta==delta
   assert after.resources.food==before.resources.food-quote.food_cost+delta
   if after.elapsed_time_units//12!=before.elapsed_time_units//12:report['midnight_moves']+=1
   report['moves'].append(record.export_text());stage='choose'
 except:finish(traceback.format_exc())

handle=u.register_slate_post_tick_callback(tick);levels.editor_request_begin_play()
