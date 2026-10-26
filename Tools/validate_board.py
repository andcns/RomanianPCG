"""Run in Unreal 5.8 with the board map open (editor or Simulate).

Checks saved Blueprint behaviour without any Blueprint-authoring API. Writes
only an ignored Saved/BoardValidation report and restores the original seed.
"""
import collections
import hashlib
import json
import math
import os
import re
import time
import unreal


def field(record, name):
    match = re.search(r'\b' + name + r'_[^=,()]+=([^,()]+)', record.export_text())
    assert match, name
    return match.group(1)


def validate(actor):
    ready, tiles, edges, start, finish, seed, version = actor.call_method('GetBoardData')
    width = actor.get_editor_property('GridWidth')
    height = actor.get_editor_property('GridHeight')
    assert ready and actor.get_editor_property('TopologyValid') and version == 3
    assert len(tiles) == width * height
    assert not actor.is_actor_tick_enabled(), 'Board should not run every frame'
    positions = []
    for tile_id, tile in enumerate(tiles):
        assert int(field(tile, 'TileID')) == tile_id
        assert int(field(tile, 'HexColumn')) == tile_id % width
        assert int(field(tile, 'HexRow')) == tile_id // width
        position = re.search(r'WorldPosition_[^=]+?=\(X=([^,]+),Y=([^,]+),Z=([^\)]+)\)', tile.export_text())
        assert position
        positions.append(tuple(map(float, position.groups())))
        found, lookup = actor.call_method('GetTileData', args=(tile_id,))
        assert found and lookup.export_text() == tile.export_text()
    assert [i for i, t in enumerate(tiles) if field(t, 'isStart') == 'True'] == [start]
    assert [i for i, t in enumerate(tiles) if field(t, 'isFinish') == 'True'] == [finish]
    assert start % width == 0 and finish % width == width - 1, 'Endpoints left opposite board edges'
    adjacency = collections.defaultdict(set)
    pairs = []
    masks = [0] * len(tiles)
    deltas = [(1, 0), (0, 1), (-1, 1), (-1, 0), (0, -1), (1, -1)]
    spacing = math.sqrt(3) * actor.get_editor_property('HexRadius')
    for edge in edges:
        a, b = [int(field(edge, name)) for name in ['Tile_A', 'Tile_B']]
        assert 0 <= a < len(tiles) and 0 <= b < len(tiles)
        delta = (b % width - a % width, b // width - a // width)
        assert delta in deltas, 'Non-neighbour edge'
        assert abs(math.dist(positions[a], positions[b]) - spacing) < .01
        direction = deltas.index(delta)
        masks[a] |= 1 << direction
        masks[b] |= 1 << ((direction + 3) % 6)
        adjacency[a].add(b)
        adjacency[b].add(a)
        pairs.append(tuple(sorted((a, b))))
    assert len(set(pairs)) == len(pairs), 'Duplicate edges'
    assert masks == list(actor.get_editor_property('RoadMasks'))
    reached = {start}
    queue = [start]
    while queue:
        for neighbour in adjacency[queue.pop()]:
            if neighbour not in reached:
                reached.add(neighbour)
                queue.append(neighbour)
    assert reached == set(adjacency) and finish in reached, 'Disconnected roads'
    assert {i for i, ns in adjacency.items() if len(ns) == 1} == {start, finish}
    loops = len(edges) - len(adjacency) + 1
    assert loops >= 1 and loops == actor.get_editor_property('GeneratedLoopCount')
    assert len([i for i, ns in adjacency.items() if len(ns) >= 3]) >= 2
    main = list(actor.get_editor_property('MainRouteTileIDs'))
    assert main and main[0] == start and main[-1] == finish
    assert len(main) == len(set(main)), 'Main route revisits a tile'
    assert all(b in adjacency[a] for a, b in zip(main, main[1:])), 'Main route uses a missing edge'
    main_directions = [deltas.index((b % width - a % width, b // width - a // width)) for a, b in zip(main, main[1:])]
    main_turns = sum(a != b for a, b in zip(main_directions, main_directions[1:]))
    assert main_turns >= 2, 'Main route is too straight'
    scatter_ready, roads, land, junctions = actor.call_method('GetScatterTileIDs')
    assert scatter_ready
    assert set(roads) == set(adjacency) == {i for i, t in enumerate(tiles) if field(t, 'isPath') == 'True'}
    assert set(land) == set(range(len(tiles))) - set(roads)
    assert set(junctions) == {i for i, ns in adjacency.items() if len(ns) >= 3}
    for tile_id in range(len(tiles)):
        assert set(actor.call_method('GetConnectedTileIDs', args=(tile_id,))) == adjacency[tile_id]
    for invalid_id in [-1, len(tiles), -2147483648, 2147483647]:
        assert not actor.call_method('GetTileData', args=(invalid_id,))[0]
        assert not actor.call_method('GetConnectedTileIDs', args=(invalid_id,))
    rendered = set()
    for component in actor.get_components_by_class(unreal.InstancedStaticMeshComponent):
        if component.get_name() == 'ISM_HexTiles':
            assert component.get_instance_count() == len(tiles)
        elif component.get_name().startswith('ISM_Road'):
            assert component.get_collision_enabled() == unreal.CollisionEnabled.NO_COLLISION
            assert not component.get_editor_property('can_ever_affect_navigation')
            for index in range(component.get_instance_count()):
                transform = component.get_instance_transform(index, world_space=True)
                point = (transform.translation.x, transform.translation.y, transform.translation.z - 21)
                tile_id = min(range(len(tiles)), key=lambda i: math.dist(point, positions[i]))
                assert math.dist(point, positions[tile_id]) < .01 and tile_id not in rendered
                rendered.add(tile_id)
    assert rendered == set(roads), 'Missing or duplicated road meshes'
    digest = hashlib.sha256(json.dumps(sorted(pairs)).encode()).hexdigest()
    return {'seed': seed, 'signature': digest, 'road_tiles': len(roads), 'edges': len(edges), 'loops': loops, 'start': start, 'finish': finish, 'main_turns': main_turns, 'main_route': main}


def run():
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
    if world:
        actors = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor)
    else:
        actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    boards = [actor for actor in actors if actor.get_class().get_name() == 'BP_BoardGenerator_C']
    assert len(boards) == 1, 'Open the board map with exactly one BP_BoardGenerator'
    board = boards[0]
    original_seed = board.get_editor_property('GenerationSeed')
    results = []
    signatures = {}
    try:
        for seed in list(range(32)) + [1111, 12345, -1, -2147483648, 2147483647]:
            board.set_editor_property('GenerationSeed', seed)
            began = time.perf_counter()
            board.call_method('RegenerateBoard')
            elapsed_ms = (time.perf_counter() - began) * 1000
            check = validate(board)
            check['generation_ms'] = elapsed_ms
            results.append(check)
            signatures[seed] = check['signature']
        for seed in [0, 7, 1111, -1, 2147483647]:
            board.set_editor_property('GenerationSeed', seed)
            board.call_method('RegenerateBoard')
            assert validate(board)['signature'] == signatures[seed], 'Seed did not reproduce'
        assert len({(r['start'], r['finish']) for r in results}) >= 8, 'Insufficient endpoint variation'
        assert len({tuple(r['main_route']) for r in results}) >= 25, 'Insufficient main-route variation'
    finally:
        board.set_editor_property('GenerationSeed', original_seed)
        board.call_method('RegenerateBoard')
    report = {'passed': True, 'mode': 'Simulate' if world else 'Editor', 'dimensions': [board.get_editor_property('GridWidth'), board.get_editor_property('GridHeight')], 'seed_restored': original_seed, 'seeds_tested': len(results), 'repeat_checks': 5, 'unique_graphs': len(set(signatures.values())), 'results': results}
    directory = os.path.join(unreal.Paths.project_saved_dir(), 'BoardValidation')
    os.makedirs(directory, exist_ok=True)
    path = os.path.join(directory, 'latest.json')
    with open(path, 'w', encoding='utf-8') as stream:
        json.dump(report, stream, indent=2)
    unreal.log('BOARD_VALIDATION_PASSED: ' + os.path.abspath(path))
    return report


if __name__ == '__main__':
    run()
