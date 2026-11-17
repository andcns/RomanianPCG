"""Open the board map and run this script to test two graveyard round trips in PIE."""
import hashlib
import json
import os
import time
import traceback

import unreal as u


editor = u.get_editor_subsystem(u.UnrealEditorSubsystem)
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
assert editor.get_editor_world().get_path_name().endswith('Lvl_TopDown.Lvl_TopDown')
assert not levels.is_in_play_in_editor(), 'Stop the current PIE session before starting the test'
settings = u.load_object(None, '/Script/RomanianPCG.Default__BoardNavigationSettings')
test_settings = {'bArcadePacing':False,'bArcadeWeather':False,
    'bEnableGraveyardEncounter': True,
    'TurnsPerDay': 4,
    'StartingBani': 10,
    'StartingFood': 30,
    'TravelNodeWeight': 0,
    'RumorNodeWeight': 0,
    'EncounterNodeWeight': 100,
    'LateTravelNodeWeight': 0,
    'LateRumorNodeWeight': 0,
    'LateEncounterNodeWeight': 100,
    'NodeTypeOverrides': [],
}
original_settings = {key: settings.get_editor_property(key) for key in test_settings}
for key, value in test_settings.items():
    settings.set_editor_property(key, value)

u.EditorPythonScripting.set_keep_python_script_alive(True)
levels.editor_request_begin_play()
report = {'passed': False, 'round_trips': []}
started = time.monotonic()
stage = 'enter'
case = 0
seeds = [7, 1111]
saved = None
results = None
board_wait = None
exit_point = None


def actor_named(world, class_name):
    return next(a for a in u.GameplayStatics.get_all_actors_of_class(world, u.Actor)
                if a.get_class().get_name() == class_name)


def get_landmark(generator, role):
    tag = u.Name('Biome.Landmark.' + role)
    component, = [c for c in generator.get_components_by_class(u.SceneComponent)
                  if c.component_has_tag(tag)]
    return component.get_world_location()


def snapshot(board, controller):
    ready, tiles, edges, start, finish, seed, version = board.call_method('GetBoardData')
    assert ready
    return (seed, start, finish, version,
            [t.export_text() for t in tiles], [e.export_text() for e in edges],
            [n.export_text() for n in controller.get_navigation_nodes()])


def graveyard_signature(generator):
    entries = []
    components = generator.get_components_by_class(u.InstancedStaticMeshComponent)
    for comp in sorted(components, key=lambda item: item.get_name()):
        count = comp.get_instance_count()
        samples = [comp.get_instance_transform(i, world_space=False).export_text()
                   for i in sorted({0, count // 2, count - 1})] if count else []
        entries.append((comp.get_name(), count, samples))
    return hashlib.sha256(json.dumps(entries).encode()).hexdigest()

def finish(error=None):
    for key, value in original_settings.items():
        settings.set_editor_property(key, value)
    if error:
        report['failure'] = error
        u.log_error(error)
    else:
        report['passed'] = True
    folder = os.path.join(u.Paths.project_saved_dir(), 'BoardValidation')
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, 'graveyard-transition.json'), 'w', encoding='utf-8') as stream:
        json.dump(report, stream, indent=2)
    u.unregister_slate_post_tick_callback(handle)
    levels.editor_request_end_play()
    if globals().get('QUIT_TEST_EDITOR'):
        def quit_when_stopped(_delta):
            if levels.is_in_play_in_editor():
                return
            u.unregister_slate_post_tick_callback(shutdown_handle)
            u.SystemLibrary.execute_console_command(editor.get_editor_world(), 'QUIT_EDITOR')
        shutdown_handle = u.register_slate_post_tick_callback(quit_when_stopped)


def tick(_delta):
    global stage, case, saved, results, exit_point, board_wait
    try:
        assert time.monotonic() - started < 180, ('timed out', stage, case)
        world = editor.get_game_world()
        player = world and u.GameplayStatics.get_player_controller(world, 0)
        if not player or not player.get_controlled_pawn():
            return
        pawn = player.get_controlled_pawn()
        on_board = isinstance(player, u.BoardNavigationController)
        library=u.load_object(None,'/Script/Engine.Default__SubsystemBlueprintLibrary')
        travel=library.call_method('GetGameInstanceSubsystem',args=(world,u.BoardBiomeTravel))
        if results is not None and travel.is_travel_transition_active():
            fraction=travel.get_transition_open_fraction()
            message=str(travel.get_transition_message())
            assert player.is_move_input_ignored(),'Player input unlocked under the map transition'
            if stage=='graveyard' and on_board:
                assert message=='Graveyard'
                if fraction==0:results['entry_source_closed']=True
            if stage=='return' and not on_board:
                assert message=='Safe travels'
                if fraction==0:results['exit_source_closed']=True
        if stage == 'enter' and on_board and player.is_navigation_ready():
            board = actor_named(world, 'BP_BoardGenerator_C')
            board.set_editor_property('GenerationSeed', seeds[case])
            board.call_method('RegenerateBoard')
            options = player.get_available_destinations()
            assert len(options) == 1
            destination = options[0]
            assert destination.node_type == u.BoardNodeType.GRAVEYARD
            saved = snapshot(board, player)
            player.adjust_board_resources(3, -2)
            resources = player.get_board_resources()
            assert (resources.bani, resources.food) == (13, test_settings['StartingFood'] - 2)
            results = {'board_seed': seeds[case], 'return_node': destination.node_id}
            results['quoted_cost'] = player.get_destination_cost(destination.node_id)
            results['food_cost'] = player.get_destination_move_quote(destination.node_id).food_cost
            results['food_before_move'] = resources.food
            library=u.load_object(None,'/Script/Engine.Default__SubsystemBlueprintLibrary')
            run=library.call_method('GetGameInstanceSubsystem',args=(world,u.BoardRunSubsystem))
            initial=run.get_run_state().initial_deadline
            assert run.try_grant_additional_days(1,'transition/test/day')
            assert not run.try_grant_additional_days(1,'transition/test/day')
            results['initial_deadline']=initial
            results['extension']=run.get_run_state().earned_time_extension
            assert results['extension']==12
            results['event_history']=[e.export_text() for e in run.get_run_state().event_history if e.type==u.BoardRunEventType.ADDITIONAL_DAYS]
            results['current_deadline'] = player.get_run_state().current_deadline
            results['difficulty'] = str(player.get_run_state().difficulty)
            results['certificate'] = list(player.get_run_state().certified_route)
            results['weather_schedule'] = [str(w) for w in player.get_run_state().daily_weather]
            assert player.select_destination(destination.node_id)
            stage = 'graveyard'
        elif stage == 'graveyard' and 'LVL_Biome_Graveyard' in world.get_name():
            if not u.GameplayStatics.get_all_actors_with_tag(world, u.Name('Graveyard.EncounterExit')):
                return
            assert travel.is_travel_transition_active() and travel.is_destination_ready()
            assert travel.get_transition_open_fraction()==0,'Destination was visible before placement finished'
            assert str(travel.get_transition_message())=='Graveyard'
            assert results.get('entry_source_closed'),'Map changed before the source screen was fully covered'
            results['entry_destination_covered']=True
            generator = actor_named(world, 'BP_GraveyardBiomeGenerator_C')
            seed = generator.get_editor_property('Seed')
            mode = u.GameplayStatics.get_game_mode(world)
            assert mode.get_class().get_name() == 'GraveyardTravelGameMode'
            assert mode.can_exit_graveyard()
            assert pawn.get_class().get_name() == 'BP_GraveyardPreviewCharacter_C'
            entrance = generator.get_editor_property('PreviewPlayerStart').get_actor_location()
            exit_point = get_landmark(generator, 'Exit')
            spawn_delta = pawn.get_actor_location() - entrance
            assert spawn_delta.length() < 1250, spawn_delta
            rain = actor_named(world, 'BP_Weahter_RainFX_C')
            lighting = actor_named(world, 'BP_LightingController_C')
            rain_weather = type(lighting.get_editor_property('CurrentWeather')).RAIN
            lighting.call_method('ApplyEnvironmentVisuals', args=(False, rain_weather))
            if '-nullrhi' in u.SystemLibrary.get_command_line().lower():
                results['rain_activation_check'] = 'Skipped: Niagara cannot activate without rendering'
            assert rain.get_attach_parent_actor() == pawn, 'Rain missed the delayed encounter pawn'
            offset = rain.get_actor_location() - pawn.get_actor_location()
            assert (offset - u.Vector(0, 0, 800)).length() < 1, offset
            old_location = pawn.get_actor_location()
            pawn.set_actor_location(old_location + u.Vector(1600, 900, 0), False, True)
            assert ((rain.get_actor_location() - pawn.get_actor_location()) - offset).length() < 1, 'Rain did not follow the pawn'
            pawn.set_actor_location(old_location, False, True)
            results['rain_attached_to_delayed_pawn'] = True
            results['rain_followed_1600x900cm_move'] = True
            instances = sum(comp.get_instance_count() for comp in generator.get_components_by_class(u.InstancedStaticMeshComponent))
            assert instances > 100
            if report['round_trips']:
                assert seed != report['round_trips'][-1]['graveyard_seed']
            results.update(graveyard_seed=seed, layout=generator.get_editor_property('LayoutVariant'),
                           generated_instances=instances, entrance_verified=True,
                           generated_signature=graveyard_signature(generator))
            board_wait = time.monotonic()
            stage = 'exit'
        elif stage == 'exit' and time.monotonic() - board_wait > .3:
            assert 'LVL_Biome_Graveyard' in world.get_name(), 'left without reaching the exit'
            if travel.is_travel_transition_active():
                assert str(travel.get_transition_message())=='Graveyard'
                if travel.get_transition_open_fraction()>0:
                    assert time.monotonic()-board_wait>=1.75,'Biome title hold was too short'
                return
            assert not player.is_move_input_ignored()
            results['entry_opened_and_input_restored']=True
            # Niagara may defer activation until its shader/PSO and first world tick are ready.
            if '-nullrhi' not in u.SystemLibrary.get_command_line().lower():
                rain = actor_named(world, 'BP_Weahter_RainFX_C')
                if not rain.get_component_by_class(u.NiagaraComponent).is_active():
                    assert time.monotonic() - board_wait < 15, 'Authored rain Niagara did not activate'
                    return
                results['rain_niagara_active'] = True
                location = pawn.get_actor_location()
                pawn.set_actor_location(location + u.Vector(1600, 900, 0), False, True)
                assert ((rain.get_actor_location() - pawn.get_actor_location()) - u.Vector(0, 0, 800)).length() < 1
                pawn.set_actor_location(location, False, True)
                results['active_rain_followed_player'] = True
            movement = pawn.get_component_by_class(u.CharacterMovementComponent)
            assert movement.is_moving_on_ground(), 'The player did not settle on the entrance floor'
            generator = actor_named(world, 'BP_GraveyardBiomeGenerator_C')
            generator.call_method('RegenerateTerrain')
            assert graveyard_signature(generator) == results['generated_signature'], 'Entry geometry differs from a rebuild using its encounter seed'
            half = pawn.get_component_by_class(u.CapsuleComponent).get_scaled_capsule_half_height()
            assert pawn.set_actor_location(exit_point + u.Vector(0, 0, half + 4), False, True)
            stage = 'return'
        elif stage == 'return' and on_board and player.is_navigation_ready():
            if travel.is_travel_transition_active():
                assert travel.is_destination_ready()
                assert str(travel.get_transition_message())=='Safe travels'
                assert player.is_time_transition_paused()
                if travel.get_transition_open_fraction()==0:results['exit_destination_covered']=True
                return
            assert results.get('exit_source_closed') and results.get('exit_destination_covered')
            assert not player.is_move_input_ignored() and not player.is_time_transition_paused()
            results['exit_opened_and_input_restored']=True
            board = actor_named(world, 'BP_BoardGenerator_C')
            assert snapshot(board, player) == saved, 'board seed, tile data or navigation graph changed'
            assert player.get_current_node_id() == results['return_node']
            turn = player.get_travel_turn()
            cost = results['quoted_cost']
            remaining = results['current_deadline'] - cost
            assert (turn.moves_completed, turn.elapsed_time_units, turn.days_remaining, turn.turns_remaining) == (
                1, cost, (remaining + 11) // 12, (min(remaining, 12 - cost % 12) + 2) // 3)
            assert player.get_run_state().current_deadline == results['current_deadline']
            assert player.get_run_state().initial_deadline == results['initial_deadline']
            assert player.get_run_state().earned_time_extension == 12
            # Movement and real encounter entry are now recorded after the pre-move grant snapshot.
            current_events=player.get_run_state().event_history
            assert [e.export_text() for e in current_events if e.type==u.BoardRunEventType.ADDITIONAL_DAYS] == results['event_history']
            assert sum(e.type==u.BoardRunEventType.MOVEMENT for e in current_events)==1
            assert sum(e.type==u.BoardRunEventType.ENCOUNTER_ENTERED for e in current_events)==1
            assert len(player.get_run_state().movement_history)==1
            library=u.load_object(None,'/Script/Engine.Default__SubsystemBlueprintLibrary')
            run=library.call_method('GetGameInstanceSubsystem',args=(world,u.BoardRunSubsystem))
            assert not run.try_grant_additional_days(1,'transition/test/day'), 'Return duplicated extension'
            assert str(player.get_run_state().difficulty) == results['difficulty']
            assert list(player.get_run_state().certified_route) == results['certificate']
            assert [str(w) for w in player.get_run_state().daily_weather] == results['weather_schedule']
            resources = player.get_board_resources()
            expected_food = max(0, results['food_before_move'] - results['food_cost'])
            assert (resources.bani, resources.food) == (13, expected_food)
            results.update(bani=resources.bani, food=resources.food)
            assert player.get_available_destinations()
            results.update(returned_same_graph=True, moves_completed=turn.moves_completed,
                           days_remaining=turn.days_remaining, turns_remaining=turn.turns_remaining)
            report['round_trips'].append(results)
            case += 1
            if case == len(seeds):
                finish()
            else:
                stage = 'enter'
    except Exception:
        finish(traceback.format_exc())


handle = u.register_slate_post_tick_callback(tick)
