"""Actual first-run tutorial -> complete beginner-policy run -> replay -> normal New Run.
Uses production costs, weather, resources, rules and inventory. No resource/time grants.
Only movement presentation speed is accelerated. No assets or player preferences saved in PIE.
"""
import unreal as u,json,time,traceback,itertools
from pathlib import Path
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem);levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
assert not levels.is_in_play_in_editor()
settings=u.load_object(None,'/Script/RomanianPCG.Default__BoardNavigationSettings')
changes={'TravelSpeed':100000.,'TurnResolutionDuration':.1}
original={k:settings.get_editor_property(k) for k in changes}
for k,v in changes.items():settings.set_editor_property(k,v)
assert settings.get_editor_property('bArcadePacing') and settings.get_editor_property('bArcadeWeather')
seed=settings.get_editor_property('TutorialSeed');assert seed>=0
scenario='beginner';stage='menu';started=time.monotonic();visits=[];seen_layouts=set();initial=None;committed_days=[];immutable_tracks=None;before=None;dest=None;quote=None
report={'passed':False,'fixture':__doc__,'seed':seed,'checks':[],'visits':visits,'moves':[]}
u.EditorPythonScripting.set_keep_python_script_alive(True)
def subsystem(w,c):return u.load_object(None,'/Script/Engine.Default__SubsystemBlueprintLibrary').call_method('GetGameInstanceSubsystem',args=(w,c))
def widgets(w,c):return u.load_object(None,'/Script/UMG.Default__WidgetBlueprintLibrary').call_method('GetAllWidgetsOfClass',args=(w,c,False))
def check(label,ok):
 assert ok,(stage,label)
 report['checks'].append(label);u.log('Arcade integration: '+label)
def tracks(s):return tuple(list(s.get_editor_property(n)) for n in ['EarlyWeatherTrack','MiddleWeatherTrack','LateWeatherTrack'])
def finish(error=None):
 report['passed']=error is None
 if error:report['error']=error;u.log_error(error)
 root=Path(u.Paths.project_saved_dir())/'BoardValidation';root.mkdir(exist_ok=True);(root/'arcade-playthrough.json').write_text(json.dumps(report,indent=2))
 for k,v in original.items():settings.set_editor_property(k,v)
 u.unregister_slate_post_tick_callback(handle);levels.editor_request_end_play()
 def stopped(_):
  if levels.is_in_play_in_editor():return
  u.unregister_slate_post_tick_callback(shutdown);u.SystemLibrary.quit_editor()
 shutdown=u.register_slate_post_tick_callback(stopped)
def tick(_):
 global scenario,visits,seen_layouts,stage,initial,committed_days,immutable_tracks,before,dest,quote,entry_clock,entry_inventory
 try:
  assert time.monotonic()-started<420,('timeout',stage)
  world=editor.get_game_world();p=world and u.GameplayStatics.get_player_controller(world,0)
  if not p:return
  run=subsystem(world,u.BoardRunSubsystem);travel=subsystem(world,u.BoardBiomeTravel)
  if travel.is_travel_transition_active():return
  on_board=isinstance(p,u.BoardNavigationController)
  if stage=='menu' and isinstance(p,u.MainMenuController):
   p.start_new_run();stage='start';return
  if stage=='normal_menu' and isinstance(p,u.MainMenuController):
   p.start_new_run();stage='normal';return
  if on_board and (not p.is_navigation_ready() or p.is_time_transition_paused()):return
  s=run.get_run_state()
  if stage=='start' and on_board:
   check('First run selects locked tutorial seed',s.seed==seed)
   check('Production starting resources, no grants',s.resources.food==settings.get_editor_property('StartingFood') and s.resources.bani==settings.get_editor_property('StartingBani'))
   check('Normal capacity and seeded three items',len(s.owned_items)==3 and run.get_owned_item_capacity()==4 and not s.get_editor_property('bDebugInventoryActive'))
   check('Only day zero committed initially',len(s.daily_weather)==1 and s.daily_weather[0]==u.BoardWeather.CLEAR)
   initial=s.export_text();immutable_tracks=tracks(s);committed_days=list(s.daily_weather);stage='choose'
  elif stage=='choose' and on_board:
   if p.is_travelling():return
   check('Committed weather history is immutable',list(s.daily_weather)[:len(committed_days)]==committed_days)
   committed_days=list(s.daily_weather)
   check('Seeded future tracks remain immutable',all(t[:len(old)]==old for t,old in zip(tracks(s),immutable_tracks)))
   check('Owned-item limit remains four throughout',len(s.owned_items)<=4 and run.get_owned_item_capacity()==4)
   if s.status!=u.BoardRunStatus.IN_PROGRESS:
    check('Visible-cost beginner policy completes tutorial without folklore foresight',s.status==u.BoardRunStatus.SUCCEEDED)
    check('Approachable Graveyard visited; at most two',1<=len(visits)<=2)
    check('Layout choices do not repeat',len(seen_layouts)==len(visits))
    report['result' if scenario=='beginner' else 'optional_result']={'elapsed_time':s.elapsed_time_units,'deadline':s.current_deadline,'food':s.resources.food,'bani':s.resources.bani,'moves':s.moves_completed,'weather':[str(x) for x in s.daily_weather]}
    if p.is_recovery_open():p.resolve_recovery(False)
    if scenario=='beginner':
     p.dismiss_journey_report();p.replay_run(seed);stage='replay';return
    check('Optional route completes both Graveyards',len(visits)==2)
    u.GameplayStatics.open_level(world,u.Name('/Game/RomanianPCG/Maps/LVL_MainMenu'));stage='normal_menu';return
   if p.is_rumor_open():
    w=next(x for x in widgets(world,u.BoardRumorWidget) if x.is_in_viewport())
    if s.pending_rumor_node_id!=-1:
     check('Advice resolves through existing controller',p.resolve_rumor(s.resources.food>=s.pending_rumor_food_price+9))
    check('Shop remains available after every completed tutorial conversation',w.is_shop_available())
    for item in [u.BoardItem.STAFF,u.BoardItem.BOOTS,u.BoardItem.LANTERN]:
     if item not in run.get_run_state().owned_items and w.buy_item(item):break
    p.dismiss_rumor();return
   if p.is_recovery_open():
    check('Existing recovery decision remains functional',p.resolve_recovery(p.can_accept_recovery()));return
   available=list(p.get_available_destinations());check('Actual outgoing graph offers a move',bool(available))
   allowed=[u.BoardItem.NONE]+[i for i in s.owned_items if i in [u.BoardItem.BOOTS,u.BoardItem.STAFF,u.BoardItem.LANTERN]]
   best=None
   for n in sorted(available,key=lambda x:x.node_id):
    for a,b in itertools.product(allowed,repeat=2):
     if a!=u.BoardItem.NONE and a==b:continue
     assert run.equip_item(0,a) and run.equip_item(1,b)
     q=p.get_destination_move_quote(n.node_id)
     prefer=0 if scenario=='optional' and n.node_type==u.BoardNodeType.GRAVEYARD else 1
     if best is None or (prefer,q.time_cost)<(best[4],best[0]):best=(q.time_cost,n,a,b,prefer)
   _,dest,a,b,_=best
   check('Only owned items equip into two slots',run.equip_item(0,a) and run.equip_item(1,b))
   before=run.get_run_state();quote=p.get_destination_move_quote(dest.node_id)
   check('Movement commits using authoritative quote',p.select_destination(dest.node_id))
   check('Frozen commitment blocks equipment changes',not run.equip_item(0,u.BoardItem.NONE))
   p.fast_forward_turn_resolution();stage='arrival'
  elif stage=='arrival':
   if on_board and p.is_travelling():return
   s=run.get_run_state();m=s.movement_history[-1]
   check('Physical arrival charges the frozen departure time/Food once',m.quoted_time==quote.time_cost and m.food_spent==quote.food_cost and len(s.movement_history)==len(before.movement_history)+1)
   report['moves'].append({'from':m.origin,'to':m.destination,'resolved_node':s.node_id,'time':m.time_charged,'food':m.food_spent,'phase':str(m.phase),'weather':str(m.weather)})
   if on_board:stage='choose';return
   entry_clock=s.elapsed_time_units;entry_inventory=(list(s.owned_items),s.equipped_items.export_text(),s.resources.bani);stage='graveyard'
  elif stage=='graveyard' and not on_board:
   gen=next(a for a in u.GameplayStatics.get_all_actors_of_class(world,u.Actor) if a.get_class().get_name()=='BP_GraveyardBiomeGenerator_C')
   layout=gen.get_editor_property('LayoutVariant');biome_seed=gen.get_editor_property('Seed')
   check('Existing generator receives persisted distinct-layout seed',biome_seed==s.get_editor_property('GraveyardNodeSeeds')[s.node_id])
   check('No repeated existing layout in run',layout not in seen_layouts);seen_layouts.add(layout);visits.append({'node':s.node_id,'seed':biome_seed,'layout':layout})
   check('Biome exploration freezes board time',s.elapsed_time_units==entry_clock)
   check('Inventory, equipment and Bani persist into Graveyard',(list(s.owned_items),s.equipped_items.export_text(),s.resources.bani)==entry_inventory)
   mode=u.GameplayStatics.get_game_mode(world)
   check('Existing puzzle/exit gate allows return; test never bypasses bell completion',mode.can_exit_graveyard())
   exits=u.GameplayStatics.get_all_actors_with_tag(world,u.Name('Graveyard.EncounterExit'));assert len(exits)==1
   pawn=p.get_controlled_pawn();pawn.set_actor_location(exits[0].get_actor_location()+u.Vector(0,0,100),False,True);stage='return'
  elif stage=='return' and on_board:
   check('Run resources and time persist on return',s.elapsed_time_units==entry_clock and (list(s.owned_items),s.equipped_items.export_text(),s.resources.bani)==entry_inventory)
   stage='choose'
  elif stage=='replay' and on_board and s.moves_completed==0:
   check('Explicit tutorial replay resets to the exact locked initial state',s.export_text()==initial)
   scenario='optional';visits=[];seen_layouts=set();report['optional_visits']=visits;committed_days=list(s.daily_weather);stage='choose'
  elif stage=='normal' and on_board:
   check('Subsequent New Run is procedural',s.seed!=seed and s.moves_completed==0)
   check('New Run resets ownership and currency',len(s.owned_items)==3 and run.get_owned_item_capacity()==4 and s.resources.bani==settings.get_editor_property('StartingBani'))
   report['next_normal_seed']=s.seed;finish()
 except:finish(traceback.format_exc())
handle=u.register_slate_post_tick_callback(tick);levels.editor_request_begin_play()
