"""Validate the board navigation controller in a running single-player PIE session.

Open Lvl_TopDown, press Play, and execute this script in Unreal's Python console.
It regenerates only the PIE board and writes the report under Saved/BoardValidation.
"""
import functools
import json
import os
import traceback

import unreal


SEEDS = list(range(32)) + [1111, 12345, -1, -2147483648, 2147483647]
REPEATS = [0, 7, 1111, -1, 2147483647]
TRAVEL_SEEDS = [4, 7, 1111, 12345]


def read_snapshot(controller, board):
    ready, _, _, start_tile, finish_tile, seed, _ = board.call_method('GetBoardData')
    scatter_ready, _, _, junctions = board.call_method('GetScatterTileIDs')
    assert ready and scatter_ready and controller.is_navigation_ready()
    assert controller.get_board_seed() == seed
    nodes = {node.node_id: node for node in controller.get_navigation_nodes()}
    start = controller.get_current_node_id()
    finish, = [node.node_id for node in nodes.values() if node.is_finish]
    assert nodes[start].anchor_tile_id == start_tile and nodes[finish].anchor_tile_id == finish_tile
    anchors = [node.anchor_tile_id for node in nodes.values() if node.anchor_tile_id != -1]
    assert len(anchors) == len(set(anchors))
    assert set(anchors) == set(junctions) | {start_tile, finish_tile}
    outgoing = {node: list(controller.call_method('GetOutgoingNodeIDs', args=(node,))) for node in nodes}
    assert [node for node in outgoing if not outgoing[node]] == [finish]

    reached = set()
    visiting = set()

    @functools.lru_cache(None)
    def walk(node):
        assert node not in visiting, 'Cycle in forward graph'
        reached.add(node)
        if node == finish:
            return 0, 0, 0
        visiting.add(node)
        choices = outgoing[node]
        assert len(choices) == len(set(choices)), 'Two routes share a clickable destination'
        remaining = [walk(choice) for choice in choices]
        visiting.remove(node)
        return (1 + min(r[0] for r in remaining), 1 + max(r[1] for r in remaining),
                1 + sum(r[2] for r in remaining) / len(remaining))

    shortest, longest, mean = walk(start)
    assert reached == set(nodes), 'Unreachable gameplay nodes'
    assert any(len(choices) > 1 for choices in outgoing.values()), 'No fork survived'
    signature = [(n.node_id, n.anchor_tile_id, n.world_position.x, n.world_position.y,
                  n.world_position.z, outgoing[n.node_id]) for n in nodes.values()]
    return signature, dict(seed=seed, nodes=len(nodes), shortest=shortest, longest=longest, mean=mean)


def validate(world, report):
    controller = unreal.GameplayStatics.get_player_controller(world, 0)
    assert isinstance(controller, unreal.BoardNavigationController), 'Play the board with its navigation GameMode'
    board, = [actor for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor)
              if actor.get_class().get_name() == 'BP_BoardGenerator_C']
    settings = unreal.load_object(None, '/Script/RomanianPCG.Default__BoardNavigationSettings')
    initial_seed = board.get_editor_property('GenerationSeed')
    initial_encounter = settings.get_editor_property('bEnableGraveyardEncounter')
    callbacks = {
        'on_navigation_ready': lambda node, seed: events.append(('ready', node.node_id, seed)),
        'on_node_selected': lambda node: events.append(('selected', node.node_id)),
        'on_pawn_arrived': lambda node: events.append(('arrived', node.node_id)),
        'on_turn_consumed': lambda node, turn: events.append(('turn', node.node_id, turn.moves_completed)),
        'on_finish_reached': lambda node: events.append(('finish', node.node_id)),
    }
    events = []
    for name, callback in callbacks.items():
        getattr(controller, name).add_callable(callback)
    try:
        settings.set_editor_property('bEnableGraveyardEncounter', False)
        signatures = {}
        for seed in SEEDS + REPEATS:
            events.clear()
            board.set_editor_property('GenerationSeed', seed)
            board.call_method('RegenerateBoard')
            signature, counts = read_snapshot(controller, board)
            assert events == [('ready', controller.get_current_node_id(), seed)], events
            if seed in signatures:
                assert signature == signatures[seed], 'Seed did not reproduce'
            else:
                signatures[seed] = signature
                report['seeds'].append(counts)
            yield

        turns_per_day = settings.get_editor_property('TurnsPerDay')
        pawn = controller.get_controlled_pawn()
        capsule = pawn.get_component_by_class(unreal.CapsuleComponent)
        height = capsule.get_scaled_capsule_half_height() + settings.get_editor_property('RoadHeight')
        report['rumors_dismissed'] = 0
        for index, seed in enumerate(TRAVEL_SEEDS):
            board.set_editor_property('GenerationSeed', seed)
            board.call_method('RegenerateBoard')
            yield
            previous = -1
            certificate = list(controller.get_run_state().certified_route)
            budget_units = controller.get_run_state().current_deadline
            for move in range(1, 100):
                options = controller.get_available_destinations()
                assert options, 'A non-finish node has no selectable destinations'
                target = next(n for n in options if n.node_id == certificate[move - 1])
                assert not controller.select_destination(previous), 'Backtracking was accepted'
                before = pawn.get_actor_location()
                previous = controller.get_current_node_id()
                events.clear()
                quoted_cost = controller.get_destination_cost(target.node_id)
                elapsed_before = controller.get_run_state().elapsed_time_units
                assert controller.select_destination(target.node_id)
                assert controller.is_travelling()
                assert (pawn.get_actor_location() - before).length() < 0.01, 'Selection moved the pawn instantly'
                assert not controller.get_available_destinations()
                assert not controller.select_destination(target.node_id), 'Accepted another click while travelling'
                for _ in range(5000):
                    if not controller.is_travelling():
                        break
                    yield
                assert not controller.is_travelling(), 'Movement timed out'
                assert controller.get_current_node_id() == target.node_id
                turn = controller.get_travel_turn()
                elapsed = elapsed_before + quoted_cost
                remaining = budget_units - elapsed
                assert turn.elapsed_time_units == elapsed
                assert (turn.moves_completed, turn.travel_day, turn.turn_of_day) == (
                    move, elapsed // 12 + 1, (elapsed // 3) % turns_per_day + 1)
                assert (turn.days_remaining, turn.turns_remaining) == (
                    (remaining + 11) // 12,
                    (min(remaining, 12 - elapsed % 12) + 2) // 3)
                end = target.world_position + unreal.Vector(0, 0, height)
                assert (pawn.get_actor_location() - end).length() < 0.05
                expected = [('selected', target.node_id), ('arrived', target.node_id), ('turn', target.node_id, move)]
                if target.is_finish:
                    expected.append(('finish', target.node_id))
                    assert not controller.get_available_destinations()
                assert events == expected, events
                if target.node_type == unreal.BoardNodeType.RUMOR:
                    assert controller.is_rumor_open()
                    assert not controller.get_available_destinations()
                    outgoing = controller.call_method('GetOutgoingNodeIDs', args=(target.node_id,))
                    assert outgoing and not controller.select_destination(outgoing[0])
                    if controller.get_run_state().pending_rumor_node_id != -1:
                        controller.dismiss_rumor()
                        assert controller.is_rumor_open(), 'Unresolved paid choice was bypassed'
                        pay = target.node_id in controller.get_run_state().get_editor_property('CertifiedRumorPayNodeIDs')
                        assert controller.resolve_rumor(pay)
                    controller.dismiss_rumor()
                    assert not controller.is_rumor_open()
                    assert controller.get_available_destinations()
                    assert controller.get_travel_turn().moves_completed == move
                    report['rumors_dismissed'] += 1
                else:
                    assert not controller.is_rumor_open()
                if target.is_finish:
                    yield
                    assert unreal.WidgetLibrary.get_all_widgets_of_class(world, unreal.BoardDecisionWidget, top_level_only=True), 'Journey report did not open after board regeneration'
                    controller.dismiss_journey_report()
                    report['played'].append(dict(seed=seed, moves=move))
                    break
            else:
                raise AssertionError('The run did not finish')
    finally:
        settings.set_editor_property('bEnableGraveyardEncounter', initial_encounter)
        for name, callback in callbacks.items():
            getattr(controller, name).remove_callable(callback)
        board.set_editor_property('GenerationSeed', initial_seed)
        board.call_method('RegenerateBoard')


def run(world=None, done=None):
    world = world or unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
    assert world, 'Start Play in Editor first'
    report = dict(passed=False, seeds=[], played=[])
    steps = validate(world, report)

    def tick(_delta):
        try:
            controller = unreal.GameplayStatics.get_player_controller(world, 0)
            if controller and controller.is_time_transition_paused():
                return
            next(steps)
            return
        except StopIteration:
            report['passed'] = True
        except Exception:
            report['failure'] = traceback.format_exc()
            unreal.log_error(report['failure'])
        unreal.unregister_slate_post_tick_callback(handle)
        folder = os.path.join(unreal.Paths.project_saved_dir(), 'BoardValidation')
        os.makedirs(folder, exist_ok=True)
        with open(os.path.join(folder, 'navigation.json'), 'w', encoding='utf-8') as stream:
            json.dump(report, stream, indent=2)
        if done:
            done()

    handle = unreal.register_slate_post_tick_callback(tick)


if __name__ == '__main__':
    run()
