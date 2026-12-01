"""Disposable PIE integration: generated Travel presence, real inventory callbacks,
committed departure conditions, effects/history, Iele relocation and paid re-entry.
Native RomanianPCG.Run.Folklore tests cover the exhaustive rule/boundary matrix.
Run in a separate UnrealEditor-Cmd on /Game/TopDown/Lvl_TopDown, -nullrhi,
-unattended -nosound -ExecutePythonScript=<this file>. Saves no assets/config.
"""
import json,time,traceback
from pathlib import Path
import unreal as u

editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
assert not levels.is_in_play_in_editor()
settings=u.load_object(None,'/Script/RomanianPCG.Default__BoardNavigationSettings')
changes={'bArcadePacing':False,'bArcadeWeather':False,'bEnableGraveyardEncounter':False,'bRandomizeSeedOnNewRun':False,
 'TravelSpeed':100000.,'TurnResolutionDuration':.15,'StartingFood':10000,
 'MinimumJourneyDays':1,'HardMaximumDays':30,'TravelNodeWeight':100,'LateTravelNodeWeight':100,
 'RumorNodeWeight':0,'LateRumorNodeWeight':0,'EncounterNodeWeight':0,'LateEncounterNodeWeight':0,
 'NodeTypeOverrides':[],'EarlyTerrainWeights':[10,20,10,0,20,40],
 'LateTerrainWeights':[10,20,10,0,20,40],'TravelFolkloreChancePercent':100}
original={k:settings.get_editor_property(k) for k in [*changes,'WeatherClusters','RecoveryWeights','TravelBurialGroundChancePercent']}
for k,v in changes.items():settings.set_editor_property(k,v)
settings.set_editor_property('RecoveryWeights',[u.BoardRecoveryWeight(pressure=w.pressure,chance_percent=0) for w in original['RecoveryWeights']])
cases=[(kind,seed) for kind in ['overlap','iele','muma'] for seed in [11,7,1111,42]]
# Replay one identical case to verify the actual generated graph/assignment signature.
cases.append(('overlap',11))
report={'passed':False,'fixture':'Transient mixed-terrain Travel-only board; forced 100% presence, per-case burial features and weather; free test horizon; real two-slot widget callbacks; no asset saves',
 'moves':[],'runs':[],'coverage':{'strigoi':0,'blessing':0,'retreat':0,'pelin':0,'muma_delay':0,'cross':0,'delay_consumed':0,'paid_reentry':0,'evening_departure':0,'noon_departure':0}}
stage='between';case=0;started=time.monotonic();signatures={};retry=None
board=next(a for a in u.GameplayStatics.get_all_actors_of_class(editor.get_editor_world(),u.Actor) if a.get_class().get_name()=='BP_BoardGenerator_C')
original_seed=board.get_editor_property('GenerationSeed')
u.EditorPythonScripting.set_keep_python_script_alive(True)

def configure():
 kind,seed=cases[case]
 weather=u.BoardWeather.HEAVY_FOG if kind=='muma' else u.BoardWeather.CLEAR
 settings.set_editor_property('TravelBurialGroundChancePercent',100 if kind=='overlap' else 0)
 settings.set_editor_property('WeatherClusters',[u.BoardWeatherCluster(difficulty_band=c.difficulty_band,days=[weather]*5) for c in original['WeatherClusters']])
configure()

def run_subsystem(world):
 return u.load_object(None,'/Script/Engine.Default__SubsystemBlueprintLibrary').call_method('GetGameInstanceSubsystem',args=(world,u.BoardRunSubsystem))

def presence(p):return (p.node_id,p.assignment_seed,p.get_editor_property('bStrigoi'),p.get_editor_property('bIele'),p.get_editor_property('bMuma'))
def active(n,before):
 present=next(x for x in before.folklore_assignments if x.node_id==n.node_id)
 phase=(before.elapsed_time_units//3)%4
 weather=before.daily_weather[before.elapsed_time_units//12]
 tags=n.environmental_tags.export_text()
 eligible=n.node_type in [u.BoardNodeType.TRAVEL,u.BoardNodeType.GRAVEYARD] and n.terrain!=u.BoardTerrain.REST and not n.is_finish
 return (eligible and present.get_editor_property('bStrigoi') and 'Environment.BurialGround' in tags and phase==3,
  eligible and present.get_editor_property('bIele') and n.get_editor_property('bAtCrossroads') and phase==3,
  eligible and present.get_editor_property('bMuma') and 'Environment.Forest' in tags and weather==u.BoardWeather.HEAVY_FOG and phase in [2,3])

def finish(error=None):
 global stage
 if stage=='finished':return
 stage='finished';report['passed']=error is None
 if error:report['error']=error;u.log_error(error)
 target=Path(u.Paths.project_saved_dir())/'BoardValidation/folklore-pie.json'
 target.parent.mkdir(parents=True,exist_ok=True);target.write_text(json.dumps(report,indent=2))
 for k,v in original.items():settings.set_editor_property(k,v)
 board.set_editor_property('GenerationSeed',original_seed)
 u.unregister_slate_post_tick_callback(handle);levels.editor_request_end_play()
 def shutdown(_):
  if levels.is_in_play_in_editor():return
  u.unregister_slate_post_tick_callback(shutdown_handle);u.SystemLibrary.quit_editor()
 shutdown_handle=u.register_slate_post_tick_callback(shutdown)

def equip(world,items):
 widgets=u.load_object(None,'/Script/UMG.Default__WidgetBlueprintLibrary').call_method('GetAllWidgetsOfClass',args=(world,u.BoardInventoryWidget,False))
 widgets=[w for w in widgets if w.get_owning_player()==p]
 assert len(widgets)==1
 w=widgets[0]
 if not w.is_inventory_open():w.toggle_inventory()
 assert w.clear_slot(0) and w.clear_slot(1)
 for slot,item in enumerate(items):
  if item!=u.BoardItem.NONE:w.select_item(item);assert w.equip_selected(slot)
 w.toggle_inventory()
 return w

def tick(_):
 global stage,case,retry,p,before,chosen,quote,slots,w,move_index,graph,baseline,expect,recorded
 try:
  assert time.monotonic()-started<600,('timeout',stage,case)
  if stage=='between':
   if levels.is_in_play_in_editor():return
   board.set_editor_property('GenerationSeed',cases[case][1])
   levels.editor_request_begin_play();stage='start';return
  world=editor.get_game_world();p=world and u.GameplayStatics.get_player_controller(world,0)
  if not isinstance(p,u.BoardNavigationController) or not p.is_navigation_ready():return
  if p.is_time_transition_paused():return
  run=run_subsystem(world);s=run.get_run_state()
  if stage=='start':
   assert p.get_board_seed()==cases[case][1]
   assert s.elapsed_time_units==0 and s.pending_folklore_time==0 and not s.folklore_history
   nodes={n.node_id:n for n in p.get_navigation_nodes()}
   for n in nodes.values():
    outgoing=list(p.call_method('GetOutgoingNodeIDs',args=(n.node_id,)))
    assert n.get_editor_property('bAtCrossroads')==(len(set(outgoing)) in [2,3])
    expected=(len(set(outgoing))==1
     and len(set(p.call_method('GetOutgoingNodeIDs',args=(outgoing[0],)))) in [2,3])
    assert n.get_editor_property('bBeforeCrossroads')==expected,(n.node_id,expected)
    assert presence(n.folklore_presence)==presence(next(x for x in s.folklore_assignments if x.node_id==n.node_id))
   graph=[n.export_text() for n in nodes.values()]
   key=str(cases[case]);signature=[presence(x) for x in s.folklore_assignments]
   if key in signatures:assert signatures[key]==signature
   signatures[key]=signature
   report['runs'].append({'case':cases[case],'presence':signature,'terrain_attempt':s.terrain_assignment_attempt,'weather':str(s.daily_weather[0]),'food':s.resources.food})
   assert run.debug_unlock_inventory(), 'Explicit development-only equipment fixture'
   assert run.try_grant_additional_days(100,'folklore/test/horizon')
   move_index=0;retry=None;stage='choose'
  elif stage=='choose':
   if p.is_travelling():return
   if move_index>=12 or s.status!=u.BoardRunStatus.IN_PROGRESS:
    case+=1
    if case==len(cases):
     assert all(report['coverage'][key]>0 for key in ['strigoi','blessing','retreat','pelin','muma_delay','cross','delay_consumed','paid_reentry','evening_departure','noon_departure']),report['coverage']
     finish();return
    configure();levels.editor_request_end_play();stage='between';return
   choices=list(p.get_available_destinations());assert choices
   if retry is not None:
    chosen=next(n for n in choices if n.node_id==retry);retry=None
   else:
    # Choose an existing forward route toward an active rule; do not alter graph/time.
    nodes={n.node_id:n for n in p.get_navigation_nodes()}
    assigned={x.node_id:x for x in s.folklore_assignments}
    rows={x.terrain:x for x in settings.get_editor_property('TerrainCosts')}
    weather=s.daily_weather[s.elapsed_time_units//12]
    def future_flags(n,elapsed):
     phase=(elapsed//3)%4;f=assigned[n.node_id];tags=n.environmental_tags.export_text()
     return (f.get_editor_property('bStrigoi') and phase==3,
      f.get_editor_property('bIele') and phase==3,
      f.get_editor_property('bMuma') and weather==u.BoardWeather.HEAVY_FOG and phase in [2,3])
    queue=[(s.node_id,s.elapsed_time_units,[])];route=None
    for origin,elapsed,path in queue:
     if len(queue)>2000:break
     for dest in p.call_method('GetOutgoingNodeIDs',args=(origin,)):
      n=nodes[dest]
      if n.is_finish:continue
      fs,fi,fm=future_flags(n,elapsed)
      wanted=(fs and fi) if cases[case][0]=='overlap' else fi if cases[case][0]=='iele' else fm and not fs and not fi
      if wanted:route=path+[dest];break
      row=getattr(rows[n.terrain],['clear','rain','heavy_fog'][[u.BoardWeather.CLEAR,u.BoardWeather.RAIN,u.BoardWeather.HEAVY_FOG].index(weather)])
      cost=getattr(row,['morning','noon','afternoon','evening'][(elapsed//3)%4])
      queue.append((dest,elapsed+cost,path+[dest]))
     if route:break
    chosen=next(n for n in choices if n.node_id==route[0]) if route else max(choices,key=lambda n:(not n.is_finish,n.terrain==u.BoardTerrain.FOREST,-n.node_id))
   flags=active(chosen,s);S,I,M=flags
   # Vary the exact two-slot loadout through inventory callbacks.
   items=[u.BoardItem.NONE,u.BoardItem.NONE]
   if S and I:
    mask=3 if report['coverage']['blessing']==0 else report['coverage']['strigoi']%3
    items=[u.BoardItem.GARLIC if mask&1 else u.BoardItem.NONE,u.BoardItem.PELIN if mask&2 else u.BoardItem.NONE]
   elif S:items[0]=u.BoardItem.GARLIC if move_index%2 else u.BoardItem.NONE
   elif I:items[1]=u.BoardItem.PELIN if report['coverage']['retreat']%2 else u.BoardItem.NONE
   elif M:items[0]=u.BoardItem.IRON_CROSS if (report['coverage']['muma_delay']+report['coverage']['cross'])%2 else u.BoardItem.NONE
   w=equip(world,items);slots=tuple(items)
   if s.pending_folklore_time:
    p.adjust_board_resources(0,(1 if move_index%2 else 10000)-run.get_run_state().resources.food)
   before=run.get_run_state();quote=p.get_destination_move_quote(chosen.node_id)
   assert tuple([before.equipped_items.slot1,before.equipped_items.slot2])==slots
   assert quote.folklore_time_cost==(before.pending_folklore_time if chosen.terrain!=u.BoardTerrain.REST else 0)
   assert run.get_run_state().pending_folklore_time==before.pending_folklore_time
   recorded=chosen.node_id in list(before.get_editor_property('ArrivedNodeIDs'))
   assert p.select_destination(chosen.node_id)
   assert not w.clear_slot(0) and not run.equip_item(1,u.BoardItem.GARLIC)
   assert run.get_run_state().export_text()==before.export_text()
   p.fast_forward_turn_resolution();stage='arrival'
  elif stage=='arrival':
   if p.is_travelling():return
   after=run.get_run_state();m=after.movement_history[-1]
   assert len(after.movement_history)==len(before.movement_history)+1
   assert m.destination==chosen.node_id and m.origin==before.node_id
   assert m.quoted_time==quote.time_cost and m.food_spent==quote.food_cost and m.time_charged==quote.time_cost
   assert after.elapsed_time_units==before.elapsed_time_units+quote.time_cost
   assert m.folklore_time_cost==quote.folklore_time_cost
   assert m.hunger_penalty==quote.time_cost-quote.folklore_time_cost-quote.base_time_cost
   assert (m.equipped_items_snapshot.slot1,m.equipped_items_snapshot.slot2)==slots
   assert [presence(x) for x in after.folklore_assignments]==[presence(x) for x in before.folklore_assignments]
   assert [n.export_text() for n in p.get_navigation_nodes()]==graph
   S,I,M=active(chosen,before);garlic=u.BoardItem.GARLIC in slots;pelin=u.BoardItem.PELIN in slots;cross=u.BoardItem.IRON_CROSS in slots
   terminal=after.status!=u.BoardRunStatus.IN_PROGRESS
   effects=not recorded and not terminal and not chosen.is_finish
   reward=chosen.food_gain if effects else 0
   farm=chosen.terrain==u.BoardTerrain.FARM_FIELDS or 'Environment.Farm' in chosen.environmental_tags.export_text()
   if effects and farm and before.elapsed_time_units%12<3:
    reward=(reward+1 if reward>0 else 0) if u.BoardItem.MARTISOR in slots else (0 if reward>0 else -min(1,max(0,before.resources.food-quote.food_cost)))
   assert m.arrival_food.food_delta==reward
   delta=0;days=0;retreat=False;pending=before.pending_folklore_time if chosen.terrain==u.BoardTerrain.REST else 0
   if effects and S:
    report['coverage']['strigoi']+=1
    if I and garlic and pelin:delta=1;days=12;report['coverage']['blessing']+=1
    elif not garlic:delta=-min(1,max(0,before.resources.food-quote.food_cost)+reward)
   elif effects and I:
    retreat=not pelin;report['coverage']['retreat' if retreat else 'pelin']+=1
   elif effects and M:
    if not cross:pending=2;report['coverage']['muma_delay']+=1
    else:report['coverage']['cross']+=1
   assert after.resources.food==max(0,before.resources.food-quote.food_cost)+reward+delta,(case,chosen.node_id,after.resources.food,delta)
   assert after.earned_time_extension==before.earned_time_extension+days
   assert after.pending_folklore_time==pending
   assert p.get_current_node_id()==after.node_id==m.resolved_node_id
   if retreat:
    assert after.node_id==before.node_id and m.resolved_node_id==m.origin
    # The pawn relocates with the run and controller; previous node is never reactivated.
    origin=next(n for n in p.get_navigation_nodes() if n.node_id==before.node_id)
    pos=p.get_controlled_pawn().get_actor_location()
    assert abs(pos.x-origin.world_position.x)<1 and abs(pos.y-origin.world_position.y)<1
    assert len(after.folklore_history)==len(before.folklore_history)+1
    retry=chosen.node_id
   if recorded:assert len(after.folklore_history)==len(before.folklore_history);report['coverage']['paid_reentry']+=1
   if quote.folklore_time_cost:report['coverage']['delay_consumed']+=1
   if m.phase==u.BoardTimePhase.EVENING:report['coverage']['evening_departure']+=1
   if m.phase==u.BoardTimePhase.NOON:report['coverage']['noon_departure']+=1
   report['moves'].append({'case':cases[case],'movement':m.export_text(),'reason':after.folklore_history[-1].reason if after.folklore_history else ''})
   move_index+=1;stage='choose'
 except:finish(traceback.format_exc())

handle=u.register_slate_post_tick_callback(tick)
