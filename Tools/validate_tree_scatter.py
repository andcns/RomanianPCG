"""Run in Unreal Editor with the board map open. Restores seed/settings."""
import unreal, math, re, collections
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
board = next(a for a in actors.get_all_level_actors() if a.get_class().get_name() == 'BP_BoardGenerator_C')
scatter = next(a for a in actors.get_all_level_actors() if a.get_class().get_name() == 'BP_BoardEnvironmentGenerator_C')
def component():
    return next(c for c in scatter.get_components_by_class(unreal.InstancedStaticMeshComponent) if c.get_name() == 'ISM_Trees')
def fingerprint():
    c = component()
    return [c.get_instance_transform(i, True).export_text() for i in range(c.get_instance_count())]
def topology():
    d = board.call_method('GetBoardData')
    return ([t.export_text() for t in d[1]], [e.export_text() for e in d[2]], d[3:])
def verify():
    c = component()
    assert c.static_mesh and c.get_collision_profile_name() == 'NoCollision'
    assert not c.get_editor_property('can_ever_affect_navigation')
    tiles = board.call_method('GetBoardData')[1]
    records = []
    for t in tiles:
        txt = t.export_text()
        xyz = re.search(r'WorldPosition_[^=]+=\(X=([^,]+),Y=([^,]+),Z=([^\)]+)\)', txt)
        records.append((tuple(map(float, xyz.groups())), bool(re.search(r'isPath_[^=]+=True', txt))))
    radius = scatter.get_editor_property('TileInradius')
    clearance = max(0, scatter.get_editor_property('RoadClearance'))
    spacing = max(0, scatter.get_editor_property('MinTreeSpacing'))
    positions, counts = [], collections.Counter()
    for i in range(c.get_instance_count()):
        t = c.get_instance_transform(i, True)
        p = (t.translation.x, t.translation.y)
        tile_id = min(range(len(records)), key=lambda j: math.dist(p, records[j][0][:2]))
        centre, road = records[tile_id]
        assert not road, ('tree on road', tile_id)
        crown = math.hypot(10*t.scale3d.x, 10*t.scale3d.y)
        assert math.dist(p, centre[:2])+crown+clearance <= radius+0.01
        assert all(math.dist(p, old)+0.01 >= spacing for old in positions), 'spacing'
        assert abs(t.translation.z-centre[2]-scatter.get_editor_property('HeightOffset')) < .01
        positions.append(p)
        counts[tile_id] += 1
    assert all(n <= 4 for n in counts.values())
    assert c.get_instance_count() == scatter.get_editor_property('GeneratedTreeCount')
    return {'trees': c.get_instance_count(), 'occupied_hexes': len(counts), 'cluster_sizes': dict(collections.Counter(counts.values()))}
original_seed = board.get_editor_property('GenerationSeed')
original = {n: scatter.get_editor_property(n) for n in ['Density','MinTreesPerTile','MaxTreesPerTile','MinTreeSpacing','ScatterSeedOffset']}
results = []
try:
    for seed in [4,7,1111,12345,original_seed]:
        board.set_editor_property('GenerationSeed', seed)
        board.call_method('RegenerateBoard')
        auto = fingerprint()
        topo = topology()
        scatter.call_method('RebuildScatter')
        assert auto == fingerprint(), 'notification refresh'
        result = verify()
        first = fingerprint()
        scatter.call_method('RebuildScatter')
        assert first == fingerprint(), 'determinism'
        assert topo == topology(), 'topology mutation'
        results.append((seed, result))
    scatter.set_editor_property('Density', 0)
    scatter.call_method('RebuildScatter')
    assert component().get_instance_count() == 0
    scatter.set_editor_property('Density', 1)
    scatter.set_editor_property('MinTreesPerTile', 4)
    scatter.set_editor_property('MaxTreesPerTile', 4)
    scatter.call_method('RebuildScatter')
    verify()
    scatter.set_editor_property('MinTreeSpacing', 10000)
    scatter.call_method('RebuildScatter')
    assert component().get_instance_count() <= 1
    scatter.call_method('ClearScatter')
    assert component().get_instance_count() == 0
finally:
    for name, value in original.items():
        scatter.set_editor_property(name, value)
    board.set_editor_property('GenerationSeed', original_seed)
    board.call_method('RegenerateBoard')
    scatter.call_method('RebuildScatter')
print('TREE_CLUSTER_VALIDATION_PASSED', results)
