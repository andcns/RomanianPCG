"""Validate buildings alongside trees; restores user settings."""
import unreal, math, re, runpy
from pathlib import Path
tree = runpy.run_path(str(Path(unreal.Paths.project_dir()).parent / 'Tools' / 'validate_tree_scatter.py'))
board, scatter = tree['board'], tree['scatter']
def components():
    return [c for c in scatter.get_components_by_class(unreal.InstancedStaticMeshComponent) if c.get_name() in ['ISM_Trees','ISM_Houses','ISM_Mansions','ISM_Towers']]
def fingerprint():
    return [(c.get_name(), [c.get_instance_transform(i, True).export_text() for i in range(c.get_instance_count())]) for c in components()]
def verify_buildings():
    records = []
    for t in board.call_method('GetBoardData')[1]:
        txt = t.export_text()
        xyz = re.search(r'WorldPosition_[^=]+=\(X=([^,]+),Y=([^,]+),Z=([^\)]+)\)',txt)
        records.append((tuple(map(float,xyz.groups())),bool(re.search(r'isPath_[^=]+=True',txt))))
    tree_tiles, building_tiles, counts = set(), set(), {}
    for c in components():
        counts[c.get_name()] = c.get_instance_count()
        if not c.get_instance_count():
            continue
        assert c.static_mesh and c.get_collision_profile_name() == 'NoCollision'
        assert not c.get_editor_property('can_ever_affect_navigation')
        bounds = c.static_mesh.get_bounds()
        for i in range(c.get_instance_count()):
            t = c.get_instance_transform(i, True)
            p = (t.translation.x, t.translation.y)
            index = min(range(len(records)),key=lambda j:math.dist(p,records[j][0][:2]))
            centre, road = records[index]
            assert not road
            assert index not in scatter.get_editor_property('RiverTileIDs')
            radius = math.hypot(abs(bounds.origin.x)+bounds.box_extent.x,abs(bounds.origin.y)+bounds.box_extent.y) * t.scale3d.x
            assert math.dist(p,centre[:2])+radius+max(0,scatter.get_editor_property('RoadClearance')) <= scatter.get_editor_property('TileInradius')+.01
            if c.get_name() == 'ISM_Trees':
                tree_tiles.add(index)
            else:
                assert index not in building_tiles, 'multiple buildings on one hex'
                building_tiles.add(index)
    assert not tree_tiles.intersection(building_tiles), 'trees overlap building hex'
    assert len(building_tiles) == scatter.get_editor_property('GeneratedBuildingCount')
    return counts
seed = board.get_editor_property('GenerationSeed')
density = scatter.get_editor_property('BuildingDensity')
maximum = scatter.get_editor_property('MaxBuildingScale')
minimum = scatter.get_editor_property('MinBuildingScale')
results = []
seen = set()
try:
    for value in [4,7,1111,12345,seed]:
        board.set_editor_property('GenerationSeed',value)
        board.call_method('RegenerateBoard')
        before = fingerprint()
        topology = tree['topology']()
        scatter.call_method('RebuildScatter')
        assert before == fingerprint(), 'notification/repeat mismatch'
        counts = verify_buildings()
        tree['verify']()
        seen.update(k for k,v in counts.items() if v)
        assert topology == tree['topology']()
        results.append((value,counts))
    assert {'ISM_Houses','ISM_Mansions','ISM_Towers'} <= seen
    scatter.set_editor_property('BuildingDensity',0)
    scatter.call_method('RebuildScatter')
    assert scatter.get_editor_property('GeneratedBuildingCount') == 0
    scatter.set_editor_property('BuildingDensity',1)
    scatter.call_method('RebuildScatter')
    assert tree['component']().get_instance_count() == 0
    verify_buildings()
    scatter.set_editor_property('MinBuildingScale',100)
    scatter.set_editor_property('MaxBuildingScale',100)
    scatter.call_method('RebuildScatter')
    assert scatter.get_editor_property('GeneratedBuildingCount') == 0
    scatter.call_method('ClearScatter')
    assert all(c.get_instance_count()==0 for c in components())
finally:
    scatter.set_editor_property('MinBuildingScale',minimum)
    scatter.set_editor_property('MaxBuildingScale',maximum)
    scatter.set_editor_property('BuildingDensity',density)
    board.set_editor_property('GenerationSeed',seed)
    board.call_method('RegenerateBoard')
    scatter.call_method('RebuildScatter')
print('ENVIRONMENT_SCATTER_VALIDATION_PASSED',results)
