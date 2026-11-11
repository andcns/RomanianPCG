"""Compare actual perspective renders beyond the former grass distance cutoff."""
import unreal as u,author,math,json
from pathlib import Path
ROOT=Path(__file__).resolve().parent
a=author.placed(author.job.bp);h=author.job.fields[a.get_editor_property('LayoutVariant')]
groups={c.get_name():c for c in a.get_components_by_class(u.StaticMeshComponent)}
grass=[groups[n] for n in ('GrassTufts','GrassLeaves')]
world=author.editor.get_editor_world();mesh=grass[0].static_mesh;b=mesh.get_bounding_box();foot=u.Vector((b.min.x+b.max.x)/2,(b.min.y+b.max.y)/2,b.min.z)
index=next(i for i in range(grass[0].get_instance_count()) if any(l+400< (p:=grass[0].get_instance_transform(i,False).transform_location(foot)).x <r-400 and low<p.y<high for l,low,r,high in h.footprint) and min(v[1] for v in h.footprint)+400<p.y<max(v[3] for v in h.footprint)-400)
target=grass[0].get_instance_transform(index,True).transform_location(foot)+u.Vector(0,0,35)
axis=u.Vector(-.60,-.48,.64);axis=axis/axis.length()
def capture(distance,name):
 camera=author.actors.spawn_actor_from_class(u.SceneCapture2D,target+axis*distance,u.MathLibrary.find_look_at_rotation(target+axis*distance,target))
 try:
  c=camera.get_component_by_class(u.SceneCaptureComponent2D)
  texture=u.RenderingLibrary.create_render_target2d(world,1100,800,u.TextureRenderTargetFormat.RTF_RGBA8)
  c.set_editor_property('texture_target',texture);c.set_editor_property('capture_source',u.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
  c.set_editor_property('primitive_render_mode',u.SceneCapturePrimitiveRenderMode.PRM_USE_SHOW_ONLY_LIST)
  for g in grass:c.show_only_component(g)
  c.set_editor_property('fov_angle',math.degrees(2*math.atan(600/distance)))
  c.capture_scene();u.RenderingLibrary.export_render_target(world,texture,str(ROOT),name+'.png')
 finally:author.actors.destroy_actor(camera)
try:
 for c in grass:
  c.set_cull_distances(3400,5400);c.set_lod_distance_scale(1)
 capture(8000,'grass-old-cutoff-80m')
finally:
 for c in grass:author.configure_grass_visibility(c)
for distance in (2500,6000,15000,30000):capture(distance,'grass-visible-'+str(distance//100)+'m')
report={'passed':True,'seed':a.get_editor_property('Seed'),'old_start_end_m':[34,54],'settings':{},'render_distances_m':[25,60,150,300],'framing':'Perspective grass-only renders; lens adjusted to hold the same patch framing at each distance.'}
for c in grass:
 settings={n:c.get_editor_property(n) for n in ('instance_start_cull_distance','instance_end_cull_distance','never_distance_cull','allow_cull_distance_volume','ld_max_draw_distance','instance_lod_distance_scale')}
 assert settings['instance_start_cull_distance']==settings['instance_end_cull_distance']==0
 assert settings['never_distance_cull'] and not settings['allow_cull_distance_volume'] and settings['instance_lod_distance_scale']==100
 report['settings'][c.get_name()]=settings
(ROOT/'grass_render_validation.json').write_text(json.dumps(report,indent=2))
