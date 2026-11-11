import unreal as u,author,json,time,traceback
from pathlib import Path
ROOT=Path(__file__).resolve().parent
assert not author.levels.is_in_play_in_editor()
started=time.monotonic();samples=[]
def finish(error=None):
 (ROOT/'grass_runtime_validation.json').write_text(json.dumps({'passed':not error,'error':error,'samples':samples},indent=2));u.unregister_slate_post_tick_callback(handle);author.levels.editor_request_end_play()
def tick(_):
 try:
  assert time.monotonic()-started<20,'PIE startup timeout'
  world=author.editor.get_game_world()
  if not world:return
  a=next(iter(u.GameplayStatics.get_all_actors_of_class(world,author.job.bp.generated_class())),None)
  if not a:return
  row={}
  for c in a.get_components_by_class(u.InstancedStaticMeshComponent):
   if c.get_name() not in ('GrassTufts','GrassLeaves'):continue
   assert c.get_editor_property('instance_start_cull_distance')==c.get_editor_property('instance_end_cull_distance')==0
   assert c.get_editor_property('never_distance_cull') and c.get_editor_property('instance_lod_distance_scale')==100
   assert not c.get_editor_property('allow_cull_distance_volume') and c.get_instance_count()>0
   row[c.get_name()]={'count':c.get_instance_count(),'first':c.get_instance_transform(0,False).export_text()}
  assert len(row)==2
  if samples:assert row==samples[0],'Grass instances are changing during play'
  samples.append(row)
  if len(samples)>=30:finish()
 except Exception:finish(traceback.format_exc())
handle=u.register_slate_post_tick_callback(tick)
author.levels.editor_request_begin_play()
