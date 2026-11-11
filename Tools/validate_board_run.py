"""Run in a DISPOSABLE editor on Lvl_TopDown. Never saves any map or asset.

Example: UnrealEditor-Cmd project.uproject /Game/TopDown/Lvl_TopDown
 -unattended -nullrhi -nosound -ExecutePythonScript=.../validate_board_run.py
Tests use production costs/resources/weather and only accelerate visual pawn travel.
"""
import hashlib
import json
import time
import traceback
from pathlib import Path
import unreal as u

editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
assert 'Lvl_TopDown' in editor.get_editor_world().get_name()
assert not levels.is_in_play_in_editor()
settings=u.load_object(None,'/Script/RomanianPCG.Default__BoardNavigationSettings')
original_speed=settings.get_editor_property('TravelSpeed')
original_randomize=settings.get_editor_property('bRandomizeSeedOnNewRun')
settings.set_editor_property('TravelSpeed',100000.)
settings.set_editor_property('bRandomizeSeedOnNewRun',False)
for actor in u.GameplayStatics.get_all_actors_of_class(editor.get_editor_world(),u.Actor):
    if actor.get_class().get_name()=='BP_BoardGenerator_C': actor.set_editor_property('GenerationSeed',7)
u.EditorPythonScripting.set_keep_python_script_alive(True)
report={'passed':False,'runs':[],'encounters':[],'rumors':[],'food_gains':[]}
started=time.monotonic()
stage='start'
case=0
seeds=[11,11,3,3,0,0,28,28]
path=[]
expected=None
history=[]
baseline={}
pending_node=None
run_signature=None
encounter_entered=None
biome_baseline={}

def derive(seed,node):
    x=(seed&0xffffffff)^0x42494f4d^((node*0x9e3779b9)&0xffffffff)^1
    x^=x>>16; x=(x*0x7feb352d)&0xffffffff
    x^=x>>15; x=(x*0x846ca68b)&0xffffffff
    return (x^(x>>16))&0x7fffffff

def run_subsystem(world):
    library=u.load_object(None,'/Script/Engine.Default__SubsystemBlueprintLibrary')
    return library.call_method('GetGameInstanceSubsystem',args=(world,u.BoardRunSubsystem))

def rumor_key(r):
    return (r.node_id,r.get_editor_property('bInformationGained'),r.food_spent,r.time_spent)

def simulate_step(node,elapsed,food,schedule):
    row=next(r for r in settings.get_editor_property('TerrainCosts') if r.terrain==node.terrain)
    weather_prop={u.BoardWeather.CLEAR:'clear',u.BoardWeather.RAIN:'rain',u.BoardWeather.HEAVY_FOG:'heavy_fog'}
    phase=['morning','noon','afternoon','evening'][(elapsed//3)%4]
    base=getattr(getattr(row,weather_prop[schedule[elapsed//12]]),phase)
    move_time=base if food>0 else 2*base
    food_cost=3*base if food>0 else 0
    remaining_food=max(0,food-food_cost)
    after=elapsed+move_time
    info=None
    if not node.is_finish:
        if node.node_type==u.BoardNodeType.TRAVEL: remaining_food+=node.food_gain
        elif node.node_type==u.BoardNodeType.RUMOR:
            success=remaining_food>=node.rumor_food_price
            if success: remaining_food-=node.rumor_food_price
            else: after+=1
            info=(node.node_id,success,node.rumor_food_price if success else 0,0 if success else 1)
    return after,remaining_food,move_time,food_cost,info

def state_key(s):
    return (s.seed,s.node_id,s.moves_completed,s.elapsed_time_units,s.budget_time_units,
            s.resources.bani,s.resources.food,str(s.status),tuple(str(x) for x in s.daily_weather),str(s.difficulty),s.optimal_route_cost,s.leeway_time_units,s.terrain_assignment_attempt,tuple(s.certified_route),tuple(s.get_editor_property('ArrivedNodeIDs')),tuple(s.get_editor_property('KnownRumorNodeIDs')),rumor_key(s.last_rumor_result))

def biome_signature(generator):
    entries=[]
    for comp in sorted(generator.get_components_by_class(u.InstancedStaticMeshComponent),key=lambda c:c.get_name()):
        count=comp.get_instance_count()
        samples=[comp.get_instance_transform(i,world_space=False).export_text()
            for i in sorted({0,count//2,count-1})] if count else []
        entries.append((comp.get_name(),count,samples))
    return hashlib.sha256(json.dumps(entries).encode()).hexdigest()

def finish(error=None):
    report['passed']=not error
    if error: report['error']=error; u.log_error(error)
    target=Path(u.Paths.project_saved_dir())/'BoardValidation'/'food-economy-runtime.json'
    target.parent.mkdir(parents=True,exist_ok=True)
    target.write_text(json.dumps(report,indent=2))
    u.unregister_slate_post_tick_callback(handle)
    settings.set_editor_property('TravelSpeed',original_speed)
    settings.set_editor_property('bRandomizeSeedOnNewRun',original_randomize)
    levels.editor_request_end_play()
    def quit_when_stopped(_delta):
        if levels.is_in_play_in_editor(): return
        u.unregister_slate_post_tick_callback(shutdown_handle)
        u.SystemLibrary.execute_console_command(editor.get_editor_world(),'QUIT_EDITOR')
    shutdown_handle=u.register_slate_post_tick_callback(quit_when_stopped)

def graph_signature(player):
    return hashlib.sha256(json.dumps([(n.export_text(),list(player.call_method('GetOutgoingNodeIDs',args=(n.node_id,))))
        for n in player.get_navigation_nodes()]).encode()).hexdigest()

def planner(player):
    nodes={n.node_id:n for n in player.get_navigation_nodes()}
    outgoing={i:list(player.call_method('GetOutgoingNodeIDs',args=(i,))) for i in nodes}
    s=player.get_run_state()
    results=[]
    def walk(i,elapsed,food,choices):
        if nodes[i].is_finish:
            results.append((elapsed,choices)); return
        for dest in outgoing[i]:
            n=nodes[dest]
            after,f,move_time,food_cost,info=simulate_step(n,elapsed,food,s.daily_weather)
            if after>s.budget_time_units or (after==s.budget_time_units and not n.is_finish): continue
            walk(dest,after,f,choices+[(dest,after-elapsed)])
    walk(player.get_current_node_id(),s.elapsed_time_units,s.resources.food,[])
    assert results, 'seed has no affordable route under production tuning'
    return min(results,key=lambda r:(r[0],r[1]))[1]

def tick(_delta):
    global stage,case,path,expected,history,pending_node,run_signature,encounter_entered
    try:
        assert time.monotonic()-started<600,('timeout',stage,case)
        world=editor.get_game_world()
        if not world: return
        player=u.GameplayStatics.get_player_controller(world,0)
        if not player or not player.get_controlled_pawn(): return
        on_board=isinstance(player,u.BoardNavigationController)
        run=run_subsystem(world)
        if stage=='start' and on_board and player.is_navigation_ready():
            if player.get_board_seed()!=seeds[case]: player.replay_run(seeds[case]); return
            run_signature=graph_signature(player)
            path=planner(player)
            history=[state_key(player.get_run_state())]
            expected=None
            stage='choose'
        elif stage=='choose' and on_board and player.is_navigation_ready():
            if player.is_rumor_open():
                result=run.get_run_state().last_rumor_result
                widgets=u.WidgetLibrary.get_all_widgets_of_class(world,u.BoardRumorWidget,top_level_only=True)
                assert widgets,'rumour widget missing'
                widget=widgets[0]
                gained=result.get_editor_property('bInformationGained')
                assert widget.was_information_gained()==gained
                message=str(widget.get_rumor_message())
                if not gained:
                    assert 'churchyard' not in message.lower(),'failed trade leaked information'
                    assert 'no information' in message.lower()
                report['rumors'].append({'seed':player.get_board_seed(),'node':result.node_id,'gained':gained,
                    'food_spent':result.food_spent,'time_spent':result.time_spent,'message':message})
                unchanged=state_key(run.get_run_state())
                player.dismiss_rumor()
                assert state_key(run.get_run_state())==unchanged,'dismiss repeated a transaction'
                return
            assert not player.is_travelling()
            if expected:
                assert state_key(run.get_run_state())==expected,('return mutated run state',state_key(run.get_run_state()),expected)
                assert graph_signature(player)==run_signature,'return changed board metadata/topology'
                expected=None
            if not path:
                s=player.get_run_state()
                assert s.status==u.BoardRunStatus.SUCCEEDED
                assert s.elapsed_time_units==s.optimal_route_cost
                assert s.budget_time_units-s.elapsed_time_units==s.leeway_time_units
                assert not player.get_available_destinations()
                result={'seed':s.seed,'moves':s.moves_completed,'time_units':s.elapsed_time_units,'budget_time_units':s.budget_time_units,'difficulty':str(s.difficulty),'optimal_cost':s.optimal_route_cost,'leeway_units':s.leeway_time_units,'assignment_attempt':s.terrain_assignment_attempt,'food':s.resources.food,
                    'bani':s.resources.bani,'graph_signature':run_signature,'history':history}
                if s.seed in baseline: assert result==baseline[s.seed],'same seed/choices did not replay identically'
                else: baseline[s.seed]=result
                report['runs'].append(result)
                case+=1
                if case==len(seeds): finish(); return
                player.replay_run(seeds[case]); stage='start'; return
            dest,cost=path.pop(0)
            assert player.get_destination_cost(dest)==cost,'preview differs from planned departure cost'
            pending_node=next(n for n in player.get_navigation_nodes() if n.node_id==dest)
            before=player.get_run_state()
            after,food,move_time,food_cost,info=simulate_step(pending_node,before.elapsed_time_units,before.resources.food,before.daily_weather)
            quote=player.get_destination_move_quote(dest)
            assert (quote.time_cost,quote.food_cost)==(move_time,food_cost)
            known=list(before.get_editor_property('KnownRumorNodeIDs'))
            if info and info[1]: known.append(dest)
            last=info if info else rumor_key(before.last_rumor_result)
            expected=(before.seed,dest,before.moves_completed+1,after,before.budget_time_units,
                before.resources.bani,food,str(u.BoardRunStatus.SUCCEEDED if pending_node.is_finish else u.BoardRunStatus.IN_PROGRESS),
                tuple(str(x) for x in before.daily_weather),str(before.difficulty),before.optimal_route_cost,before.leeway_time_units,
                before.terrain_assignment_attempt,tuple(before.certified_route),tuple(before.get_editor_property('ArrivedNodeIDs'))+(dest,),tuple(known),last)
            if pending_node.food_gain>0:
                report['food_gains'].append({'seed':before.seed,'node':dest,'gain':pending_node.food_gain,'food_after':food})
            assert player.select_destination(dest)
            stage='arrive'
        elif stage=='arrive':
            if on_board:
                if player.is_travelling(): return
                if not player.is_navigation_ready() or player.get_current_node_id()!=pending_node.node_id: return
                # Encounter travel is deferred until the next world tick.
                if pending_node.node_type==u.BoardNodeType.GRAVEYARD and not pending_node.is_finish: return
                assert state_key(run.get_run_state())==expected,('arrival mismatch',state_key(run.get_run_state()),expected)
                history.append(expected); stage='choose'
            elif 'LVL_Biome_Graveyard' in world.get_name():
                triggers=u.GameplayStatics.get_all_actors_with_tag(world,u.Name('Graveyard.EncounterExit'))
                if not triggers: return
                assert state_key(run.get_run_state())==expected,'entry lost clock/weather/resources'
                generator=next(a for a in u.GameplayStatics.get_all_actors_of_class(world,u.Actor)
                    if a.get_class().get_name()=='BP_GraveyardBiomeGenerator_C')
                biome_seed=generator.get_editor_property('Seed')
                assert biome_seed==derive(expected[0],pending_node.node_id),'encounter seed is not replayable'
                signature=biome_signature(generator)
                if biome_seed in biome_baseline: assert signature==biome_baseline[biome_seed],'biome did not replay'
                else: biome_baseline[biome_seed]=signature
                mode=u.GameplayStatics.get_game_mode(world)
                assert mode.can_exit_graveyard(),'puzzle accidentally gated exit'
                report['encounters'].append({'board_seed':expected[0],'node':pending_node.node_id,'biome_seed':biome_seed,
                    'elapsed_time_units':expected[3],'budget_time_units':expected[4],'difficulty':expected[9],'weather':str(run.get_conditions().weather),'generated_signature':signature})
                history.append(expected)
                encounter_entered=time.monotonic(); stage='exit'
        elif stage=='exit':
            assert state_key(run.get_run_state())==expected,'real time spent in encounter changed conditions'
            if time.monotonic()-encounter_entered<.5: return
            trigger=u.GameplayStatics.get_all_actors_with_tag(world,u.Name('Graveyard.EncounterExit'))[0]
            pawn=player.get_controlled_pawn()
            pawn.set_actor_location(trigger.get_actor_location(),False,True)
            stage='return'
        elif stage=='return' and on_board and player.is_navigation_ready():
            assert state_key(run.get_run_state())==expected,'round trip lost state'
            stage='choose'
    except Exception: finish(traceback.format_exc())

handle=u.register_slate_post_tick_callback(tick)
levels.editor_request_begin_play()

