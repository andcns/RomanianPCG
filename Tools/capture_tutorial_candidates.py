"""Read-only asset workflow: render three generated board candidates in a disposable editor.
No map, generator or asset is saved. Restores the placed preview seed on exit.
Requires the ordinary renderer (omit -nullrhi); -RenderOffscreen is supported.
"""
import unreal as u,json,time,traceback
from pathlib import Path
root=Path(u.Paths.project_saved_dir())/'BoardValidation'
rows=json.loads((root/'tutorial-candidates.json').read_text())[:3]
folder=root/'TutorialViews';folder.mkdir(exist_ok=True)
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem);actors=u.get_editor_subsystem(u.EditorActorSubsystem)
world=editor.get_editor_world();board=next(a for a in actors.get_all_level_actors() if a.get_class().get_name()=='BP_BoardGenerator_C')
saved_seed=board.get_editor_property('GenerationSeed');stage='generate';index=0;frames=0;camera=None;target=None;report={'passed':False,'views':[]}
u.EditorPythonScripting.set_keep_python_script_alive(True)
def finish(error=None):
 global camera
 if camera:actors.destroy_actor(camera)
 board.set_editor_property('GenerationSeed',saved_seed);board.call_method('RegenerateBoard')
 report['passed']=not error
 if error:report['error']=error;u.log_error(error)
 (folder/'capture-results.json').write_text(json.dumps(report,indent=2));u.unregister_slate_post_tick_callback(handle);u.SystemLibrary.quit_editor()
def tick(_):
 global index,frames,stage,camera,target
 try:
  if stage=='generate':
   if index==len(rows):finish();return
   row=rows[index];board.set_editor_property('GenerationSeed',row['seed']);board.call_method('RegenerateBoard')
   for light in actors.get_all_level_actors():
    if 'LightingController' in light.get_class().get_name():
     light.set_editor_property('PreviewTimePhase',0)
     light.call_method('ApplyBoardLighting',args=(0,))
   xs=[n['x'] for n in row['nodes']];ys=[n['y'] for n in row['nodes']]
   center,extent=board.get_actor_bounds(False)
   span=max(extent.x,extent.y)*2+300
   eye=center+u.Vector(0,-span*.2,span*1.35)
   camera=actors.spawn_actor_from_class(u.SceneCapture2D,eye,u.MathLibrary.find_look_at_rotation(eye,center))
   c=camera.get_component_by_class(u.SceneCaptureComponent2D)
   target=u.RenderingLibrary.create_render_target2d(world,1600,1200,u.TextureRenderTargetFormat.RTF_RGBA8)
   c.set_editor_property('texture_target',target);c.set_editor_property('capture_source',u.SceneCaptureSource.SCS_FINAL_COLOR_LDR);c.set_editor_property('fov_angle',65)
   pp=u.PostProcessSettings(override_auto_exposure_method=True,auto_exposure_method=u.AutoExposureMethod.AEM_MANUAL,override_auto_exposure_apply_physical_camera_exposure=True,auto_exposure_apply_physical_camera_exposure=False,override_auto_exposure_bias=True,auto_exposure_bias=6.)
   c.set_editor_property('post_process_settings',pp);c.set_editor_property('post_process_blend_weight',1.)
   c.set_editor_property('capture_every_frame',True);frames=0;stage='wait'
  elif stage=='wait':
   frames+=1
   if frames<30:return
   name=f"candidate-{rows[index]['seed']}-scene.png"
   u.RenderingLibrary.export_render_target(world,target,str(folder),name)
   report['views'].append({'seed':rows[index]['seed'],'image':name})
   actors.destroy_actor(camera);camera=None;index+=1;stage='generate'
 except:finish(traceback.format_exc())
handle=u.register_slate_post_tick_callback(tick)
