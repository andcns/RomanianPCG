"""Render the current procedural scene to an image without desktop automation."""
import unreal as u,author,math
from pathlib import Path
author.ensure_context()
ROOT=Path(__file__).resolve().parent
a=author.placed(author.job.bp);seed=a.get_editor_property('Seed')
world=author.editor.get_editor_world()
i=a.get_editor_property('LayoutVariant');h=author.job.fields[i]
l,r,b,t=author.layout.bounds_xy(h.site);span=max(r-l,t-b)
frame=u.Transform(rotation=u.Rotator(yaw=h.site['yaw']))
def p(x,y,z):return a.get_actor_transform().transform_location(frame.transform_location(u.Vector(x,y,z)))
center=p((l+r)/2,(b+t)/2,0);eye=p((l+r)/2-span*.62,(b+t)/2-span*.47,span*.82)
camera=author.actors.spawn_actor_from_class(u.SceneCapture2D,eye,u.MathLibrary.find_look_at_rotation(eye,center))
try:
 c=camera.get_component_by_class(u.SceneCaptureComponent2D)
 target=u.RenderingLibrary.create_render_target2d(world,1500,1100,u.TextureRenderTargetFormat.RTF_RGBA8)
 c.set_editor_property('texture_target',target)
 c.set_editor_property('capture_source',u.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
 c.set_editor_property('fov_angle',65)
 c.capture_scene()
 u.RenderingLibrary.export_render_target(world,target,str(ROOT),f'layout-{i}-overview.png')
finally:author.actors.destroy_actor(camera)

