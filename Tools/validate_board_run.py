"""Sequential fresh-process board/biome integration test. No maps/assets are saved.
Use UnrealEditor-Cmd <project> /Game/TopDown/Lvl_TopDown -unattended -nullrhi
-nosound -ExecutePythonScript=<this file>. Authoring editor must be closed.
"""
import hashlib,json,time,traceback,re
from pathlib import Path
import unreal as u
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
assert 'Lvl_TopDown' in editor.get_editor_world().get_name()
assert not levels.is_in_play_in_editor()
settings=u.load_object(None,'/Script/RomanianPCG.Default__BoardNavigationSettings')
original={k:settings.get_editor_property(k) for k in ['TravelSpeed','bRandomizeSeedOnNewRun']}
settings.set_editor_property('TravelSpeed',100000.)
settings.set_editor_property('bRandomizeSeedOnNewRun',False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
report={'passed':False,'rules_version':4,'runs':[],'encounters':[],'rumors':[],'food_gains':[]}
started=time.monotonic();stage='start';case=0
seeds=[11,11,3,3,0,0,28,28]
baseline={};biomes={};reopen_checks=set();history=[];path=[];pending=None;expected=None;frozen=None;signature=None;entered=0

def subsystem(world):
    return u.load_object(None,'/Script/Engine.Default__SubsystemBlueprintLibrary').call_method('GetGameInstanceSubsystem',args=(world,u.BoardRunSubsystem))

def key(s): return s.export_text()
def persistent_key(text):
    # A new once-per-node director check may occur after return. All pre-existing
    # persistence facts, movement records, entry history and offer outcomes must match.
    return re.sub(r',RecoveryDecisionNodeIDs=(?:\([^)]*\))?', '', text)
def numbers(s): return (s.node_id,s.moves_completed,s.elapsed_time_units,s.resources.food)

def move(node,elapsed,food,schedule):
    row=next(r for r in settings.get_editor_property('TerrainCosts') if r.terrain==node.terrain)
    prop={u.BoardWeather.CLEAR:'clear',u.BoardWeather.RAIN:'rain',u.BoardWeather.HEAVY_FOG:'heavy_fog'}[schedule[elapsed//12]]
    base=getattr(getattr(row,prop),['morning','noon','afternoon','evening'][(elapsed//3)%4])
    if node.terrain==u.BoardTerrain.REST:return 1,0
    return (base,3*base) if food>=3*base else (2*base,0)

def optimal(player,s):
    nodes={n.node_id:n for n in player.get_navigation_nodes()};best=10**9
    def walk(i,t,f):
        nonlocal best
        if t>=best:return
        if nodes[i].is_finish:best=t;return
        for dest in sorted(player.call_method('GetOutgoingNodeIDs',args=(i,))):
            n=nodes[dest];dt,df=move(n,t,f,s.daily_weather);after=t+dt;food=f-df
            if after>s.current_deadline or (after==s.current_deadline and not n.is_finish):continue
            if not n.is_finish and n.node_type==u.BoardNodeType.TRAVEL:food+=n.food_gain
            if not n.is_finish and n.node_type==u.BoardNodeType.RUMOR and n.rumor_food_price>0:
                if food>=n.rumor_food_price:walk(dest,after,food-n.rumor_food_price)
                if after+1<s.current_deadline:walk(dest,after+1,food)
            else:walk(dest,after,food)
    walk(s.node_id,s.elapsed_time_units,s.resources.food)
    return best-s.elapsed_time_units

def graph_key(player):
    return hashlib.sha256(json.dumps([(n.export_text(),list(player.call_method('GetOutgoingNodeIDs',args=(n.node_id,)))) for n in player.get_navigation_nodes()]).encode()).hexdigest()

def biome_key(generator):
    entries=[]
    for c in sorted(generator.get_components_by_class(u.InstancedStaticMeshComponent),key=lambda c:c.get_name()):
        count=c.get_instance_count()
        samples=[c.get_instance_transform(i,world_space=False).export_text() for i in sorted({0,count//2,count-1})] if count else []
        entries.append((c.get_name(),count,samples))
    return hashlib.sha256(json.dumps(entries).encode()).hexdigest()

def derive(seed,node):
    x=(seed&0xffffffff)^0x42494f4d^((node*0x9e3779b9)&0xffffffff)^1
    x^=x>>16;x=(x*0x7feb352d)&0xffffffff;x^=x>>15;x=(x*0x846ca68b)&0xffffffff
    return (x^(x>>16))&0x7fffffff

def finish(error=None):
    report['passed']=error is None
    if error:report['error']=error;u.log_error(error)
    target=Path(u.Paths.project_saved_dir())/'BoardValidation/preplaytest-runtime.json'
    target.parent.mkdir(parents=True,exist_ok=True);target.write_text(json.dumps(report,indent=2))
    for k,v in original.items():settings.set_editor_property(k,v)
    u.unregister_slate_post_tick_callback(handle);levels.editor_request_end_play()
    def quit_stopped(_):
        if levels.is_in_play_in_editor():return
        u.unregister_slate_post_tick_callback(shutdown)
        u.SystemLibrary.execute_console_command(editor.get_editor_world(),'QUIT_EDITOR')
    shutdown=u.register_slate_post_tick_callback(quit_stopped)

def tick(_):
    global stage,case,path,pending,expected,frozen,signature,history,entered
    try:
        assert time.monotonic()-started<600,('timeout',stage,case)
        world=editor.get_game_world()
        if not world:return
        player=u.GameplayStatics.get_player_controller(world,0)
        if not player or not player.get_controlled_pawn():return
        run=subsystem(world);on_board=isinstance(player,u.BoardNavigationController)
        if on_board and player.is_time_transition_paused():return
        if stage=='start' and on_board and player.is_navigation_ready():
            if player.get_board_seed()!=seeds[case]:player.replay_run(seeds[case]);return
            s=run.get_run_state()
            assert s.rules_version==4 and s.resources.food==30
            assert s.initial_deadline==s.current_deadline and s.earned_time_extension==0
            assert optimal(player,s)==s.optimal_route_cost,'Independent resource-aware optimum disagrees'
            a=run.assess_remaining()
            assert a.get_editor_property('bEvaluationSucceeded') and a.can_finish_without_recovery
            assert a.cheapest_remaining_time==s.optimal_route_cost
            if s.seed==11:
                assert run.try_grant_additional_days(1,'integration/day/1')
                assert not run.try_grant_additional_days(1,'integration/day/1')
                assert run.get_run_state().initial_deadline==s.initial_deadline
            signature=graph_key(player);path=list(s.certified_route);history=[key(run.get_run_state())]
            stage='choose'
        elif stage=='choose' and on_board and player.is_navigation_ready():
            if player.is_rumor_open():
                s=run.get_run_state();r=s.last_rumor_result
                widget,=u.WidgetLibrary.get_all_widgets_of_class(world,u.BoardRumorWidget,top_level_only=True)
                if s.pending_rumor_node_id!=-1:
                    before=key(s);assert not widget.was_information_gained()
                    assert 'churchyard' not in str(widget.get_rumor_message()).lower()
                    reopen_id=(case,s.pending_rumor_node_id)
                    if reopen_id not in reopen_checks:
                        reopen_checks.add(reopen_id)
                        widget.remove_from_parent()
                        assert key(run.get_run_state())==before
                        # Next tick the controller must restore the unresolved choice.
                        return
                    player.dismiss_rumor();assert player.is_rumor_open() and key(run.get_run_state())==before
                    if not run.can_pay_rumor():assert not player.resolve_rumor(True)
                    pay=r.node_id in s.get_editor_property('CertifiedRumorPayNodeIDs')
                    assert player.resolve_rumor(pay)
                    now=run.get_run_state()
                    assert now.elapsed_time_units==s.elapsed_time_units+(0 if pay else 1)
                    assert now.resources.food==s.resources.food-(s.pending_rumor_food_price if pay else 0)
                    assert now.last_rumor_result.get_editor_property('bInformationGained')==pay
                    assert (r.node_id in now.get_editor_property('KnownRumorNodeIDs'))==pay
                    assert not player.resolve_rumor(pay),'Duplicate resolution accepted'
                    report['rumors'].append({'seed':s.seed,'node':r.node_id,'choice':'pay' if pay else 'decline','result':now.last_rumor_result.export_text()})
                else:
                    assert r.get_editor_property('bResolved') and widget.was_information_gained()
                    report['rumors'].append({'seed':s.seed,'node':r.node_id,'choice':'free','result':r.export_text()})
                snapshot=key(run.get_run_state());player.dismiss_rumor()
                assert not player.is_rumor_open() and persistent_key(snapshot)==persistent_key(key(run.get_run_state()))
                history.append(snapshot);return
            assert not player.is_travelling()
            if not path:
                s=run.get_run_state();assert s.status==u.BoardRunStatus.SUCCEEDED
                assert s.elapsed_time_units==s.optimal_route_cost
                assert s.current_deadline-s.elapsed_time_units==s.leeway_time_units+s.earned_time_extension
                assert not player.get_available_destinations()
                summary=player.get_journey_report()
                assert len(s.movement_history)==s.moves_completed
                assert sum(m.time_charged for m in s.movement_history)+sum(e.amount for e in s.event_history if e.type==u.BoardRunEventType.RUMOR_DECLINED)==s.elapsed_time_units
                assert len(s.get_editor_property('EncounterNodeIDs'))==sum(e.type==u.BoardRunEventType.ENCOUNTER_ENTERED for e in s.event_history)
                assert 'LowSlack' not in summary and 'DecisionSeed' not in summary
                assert 'Win - Finish reached' in summary
                player.dismiss_journey_report()
                result={'seed':s.seed,'graph':signature,'final_state':key(s),'history':history}
                if s.seed in baseline:assert result==baseline[s.seed],'Seeded replay changed state/history'
                else:baseline[s.seed]=result
                report['runs'].append(result);case+=1
                if case==len(seeds):finish();return
                player.replay_run(seeds[case]);stage='start';return
            if not player.get_available_destinations():return # Await the scheduled post-return decision.
            dest=path.pop(0);pending=next(n for n in player.get_navigation_nodes() if n.node_id==dest)
            s=run.get_run_state();dt,df=move(pending,s.elapsed_time_units,s.resources.food,s.daily_weather)
            q=player.get_destination_move_quote(dest)
            assert (q.time_cost,q.food_cost)==(dt,df) and player.get_destination_cost(dest)==dt
            preview=player.get_destination_description(dest)
            assert 'BaseTime' not in preview and not re.search(r'Food -\d',preview) and 'TimeSlack' not in preview
            assert '| '+str(2*dt)+'h' not in preview, 'Exact movement price leaked'
            if pending.terrain==u.BoardTerrain.REST:assert 'no Food required' in preview
            elif dt>q.base_time_cost:assert 'Insufficient Food' in preview and 'still possible' in preview
            else:assert 'Supplies sufficient' in preview
            food=s.resources.food-df+(pending.food_gain if pending.node_type==u.BoardNodeType.TRAVEL and not pending.is_finish else 0)
            expected=(dest,s.moves_completed+1,s.elapsed_time_units+dt,food)
            if pending.food_gain:report['food_gains'].append({'seed':s.seed,'node':dest,'gain':pending.food_gain})
            assert player.select_destination(dest);stage='arrive'
        elif stage=='arrive':
            if on_board:
                if player.is_travelling() or not player.is_navigation_ready() or player.get_current_node_id()!=pending.node_id:return
                if pending.node_type==u.BoardNodeType.GRAVEYARD and not pending.is_finish:return
                assert numbers(run.get_run_state())==expected,('arrival',numbers(run.get_run_state()),expected)
                history.append(key(run.get_run_state()));stage='choose'
            elif 'LVL_Biome_Graveyard' in world.get_name():
                triggers=u.GameplayStatics.get_all_actors_with_tag(world,u.Name('Graveyard.EncounterExit'))
                if not triggers:return
                s=run.get_run_state();assert numbers(s)==expected
                frozen=key(s)
                generator=next(a for a in u.GameplayStatics.get_all_actors_of_class(world,u.Actor) if a.get_class().get_name()=='BP_GraveyardBiomeGenerator_C')
                seed=generator.get_editor_property('Seed');assert seed==derive(s.seed,pending.node_id)
                bk=biome_key(generator)
                if seed in biomes:assert bk==biomes[seed]
                else:biomes[seed]=bk
                assert u.GameplayStatics.get_game_mode(world).can_exit_graveyard()
                assert run.assess_remaining().get_editor_property('bEvaluationSucceeded')
                report['encounters'].append({'board_seed':s.seed,'node':pending.node_id,'biome_seed':seed,'signature':bk,'state':frozen})
                history.append(frozen);entered=time.monotonic();stage='exit'
        elif stage=='exit':
            assert key(run.get_run_state())==frozen
            if time.monotonic()-entered<.5:return
            trigger=u.GameplayStatics.get_all_actors_with_tag(world,u.Name('Graveyard.EncounterExit'))[0]
            player.get_controlled_pawn().set_actor_location(trigger.get_actor_location(),False,True);stage='return'
        elif stage=='return' and on_board and player.is_navigation_ready():
            assert persistent_key(key(run.get_run_state()))==persistent_key(frozen),'Map return changed persistent run facts/history'
            assert graph_key(player)==signature,'Map return changed committed board facts'
            if run.get_run_state().seed==11:assert not run.try_grant_additional_days(1,'integration/day/1')
            stage='choose'
    except Exception:finish(traceback.format_exc())
handle=u.register_slate_post_tick_callback(tick)
levels.editor_request_begin_play()
