import unreal as u,author,json
from pathlib import Path
assert not author.levels.is_in_play_in_editor()
a=author.placed(author.job.bp)
result={'controls':{n:a.get_editor_property(n) for n in ('Seed','TerraceRise','ShowReservations','EnableLargeScatter','EnableGrassScatter')},'dirty_content':[p.get_name() for p in u.EditorLoadingAndSavingUtils.get_dirty_content_packages()],'dirty_maps':[p.get_name() for p in u.EditorLoadingAndSavingUtils.get_dirty_map_packages()],'components':{}}
assert result['controls']==author.job.controls
assert not result['dirty_content'],result['dirty_content']
ts=author.templates(author.job.bp)
for name in ('GrassTufts','GrassLeaves'):
 live=next(c for c in a.get_components_by_class(u.InstancedStaticMeshComponent) if c.get_name()==name)
 for label,c in (('template',ts[name]),('preview',live)):
  row={key:c.get_editor_property(key) for key in ('instance_start_cull_distance','instance_end_cull_distance','never_distance_cull','allow_cull_distance_volume','instance_lod_distance_scale')}
  assert row=={'instance_start_cull_distance':0,'instance_end_cull_distance':0,'never_distance_cull':True,'allow_cull_distance_volume':False,'instance_lod_distance_scale':100.},row
  result['components'][name+'_'+label]=row
result['passed']=True
(Path(__file__).resolve().parent/'visibility_final_state.json').write_text(json.dumps(result,indent=2))
