"""Rendered afternoon->evening->morning diagnostics. Never saves assets."""
import unreal as u,json,time,traceback
from pathlib import Path
ROOT=Path(__file__).parent
if ROOT.name=='Tools':
 ROOT=Path(u.Paths.project_saved_dir())/'BoardValidation';ROOT.mkdir(parents=True,exist_ok=True)
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem);levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
assert not levels.is_in_play_in_editor()
u.EditorPythonScripting.set_keep_python_script_alive(True)
started=time.monotonic();stage='start';report={'passed':False,'transitions':[]};case=0;frames=[];shots=set()
def sub(w):return u.load_object(None,'/Script/Engine.Default__SubsystemBlueprintLibrary').call_method('GetWorldSubsystem',args=(w,u.BoardVisualTransition))
def shot(w,name):u.SystemLibrary.execute_console_command(w,'Shot showUI filename="'+str(ROOT/(name+'.png'))+'" -nosuffix')
def values():
 pp=post.get_editor_property('settings')
 return {'sun':sun.get_editor_property('intensity'),'sky':sky.get_editor_property('intensity'),'min_ev':pp.auto_exposure_min_brightness,'max_ev':pp.auto_exposure_max_brightness,'bias':pp.auto_exposure_bias}
def finish(error=None):
 report['passed']=error is None
 if error:report['error']=error;u.log_error(error)
 json.dump(report,open(ROOT/'night-transition.json','w'),indent=2)
 u.unregister_slate_post_tick_callback(handle);levels.editor_request_end_play()
 if globals().get('QUIT_TEST_EDITOR'):
  def done(_):
   if levels.is_in_play_in_editor():return
   u.unregister_slate_post_tick_callback(shutdown);u.SystemLibrary.quit_editor()
  shutdown=u.register_slate_post_tick_callback(done)
def tick(_):
 global stage,transition,light,post,sun,sky,cond,wait,frozen,start,t0,case,frames,shots
 try:
  assert time.monotonic()-started<90,stage
  w=editor.get_game_world();p=w and u.GameplayStatics.get_player_controller(w,0)
  if not isinstance(p,u.BoardNavigationController) or not p.is_navigation_ready():return
  if stage=='start':
   transition=sub(w);light=next(a for a in u.GameplayStatics.get_all_actors_of_class(w,u.Actor) if a.get_class().get_name()=='BP_LightingController_C')
   post=light.get_editor_property('PostProcessRef');sun=light.get_editor_property('SunLightRef').get_component_by_class(u.LightComponent);sky=light.get_editor_property('SkyLightRef').get_component_by_class(u.SkyLightComponent)
   cond=p.get_travel_turn();cond.set_editor_property('Phase',u.BoardTimePhase.AFTERNOON);cond.set_editor_property('Weather',u.BoardWeather.CLEAR)
   wait=time.monotonic()+1;stage='warmup'
  elif stage=='warmup' and time.monotonic()>wait:
   transition.request(cond,True);wait=time.monotonic()+3;stage='settle'
  elif stage=='settle' and time.monotonic()>wait:
   frozen=p.get_run_state().export_text();start=values();shot(w,'night-'+str(case)+'-source')
   exposure=u.load_object(None,'/Script/RomanianPCG.Default__BoardNavigationSettings').get_editor_property('BoardExposureEV100')
   assert abs(start['min_ev']-exposure[[2,3][case]])<.0001,'Source phase was not ready'
   cond.set_editor_property('Phase',[u.BoardTimePhase.EVENING,u.BoardTimePhase.MORNING][case]);transition.request(cond,True)
   frames=[];shots=set();t0=time.monotonic();stage='blend'
  elif stage=='blend':
   v=values();t=time.monotonic()-t0;progress=transition.get_blend_progress()
   assert p.get_run_state().export_text()==frozen
   assert v['min_ev']==v['max_ev'],'Auto exposure enabled'
   assert v['sun']>0 and v['sky']>0,'Blackout from a zero light'
   assert sky.get_editor_property('real_time_capture'),'Test unexpectedly disabled skylight capture'
   frames.append({'t':t,'progress':progress,**v})
   for threshold in [.25,.75,1.25,1.75,2.25,4.5]:
    if t>=threshold and threshold not in shots:shot(w,'night-'+str(case)+'-'+str(threshold));shots.add(threshold)
   if t<5.5:return
   assert not transition.is_transition_active()
   exposure=u.load_object(None,'/Script/RomanianPCG.Default__BoardNavigationSettings').get_editor_property('BoardExposureEV100')
   expected=exposure[[3,0][case]];assert abs(v['min_ev']-expected)<.0001
   for f in frames:
    for key in ['sun','sky','min_ev']:
     assert min(start[key],v[key])-.001<=f[key]<=max(start[key],v[key])+.001,(key,f)
   assert all(abs(f['min_ev']-expected)<.0001 for f in frames if f['progress']==1.),'Exposure recovered after blend'
   report['transitions'].append({'from':start,'to':v,'frames':frames,'realtime_skylight':True,'fixed_ev':True})
   case+=1
   if case==2:finish()
   else:wait=time.monotonic()+.3;stage='settle'
 except:finish(traceback.format_exc())
handle=u.register_slate_post_tick_callback(tick);levels.editor_request_begin_play()
