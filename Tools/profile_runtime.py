"""Disposable rendered-editor profile, UI captures and all existing Graveyard variants.
Start on LVL_MainMenu with -RenderOffscreen -ResX=1280 -ResY=720, never -nullrhi.
This measures the editor+PIE application, not a packaged-game FPS guarantee.
Changes only transient actors/presentation, never assets or gameplay resource rules.
"""
import unreal as u,time,json,statistics,traceback
from pathlib import Path
out=Path(u.Paths.project_saved_dir())/'BoardValidation';out.mkdir(exist_ok=True)
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem);levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
u.EditorPythonScripting.set_keep_python_script_alive(True)
capture_only='-MenuCaptureOnly' in u.SystemLibrary.get_command_line();started=time.monotonic();stage='menu';case=0;deadline=0;frames=[];last=None;widget_component=None;light=None
report={'passed':False,'scope':__doc__,'cases':[],'viewport':None,'csv':'Saved/Profiling/CSV/MenuPerformance.csv'}
weathers=[u.BoardWeather.CLEAR,u.BoardWeather.RAIN,u.BoardWeather.HEAVY_FOG]
phases=[u.BoardTimePhase.MORNING,u.BoardTimePhase.EVENING]
layout_seeds=[2,5,1,4,0,3,6,124]
def sub(world,cls,kind='GetWorldSubsystem'):
 return u.load_object(None,'/Script/Engine.Default__SubsystemBlueprintLibrary').call_method(kind,args=(world,cls))
def command(world,text):u.SystemLibrary.execute_console_command(world,text)
def begin_sample(name,seconds=3):
 global stage,deadline,frames,last,label
 label=name;frames=[];last=time.perf_counter();deadline=time.monotonic()+seconds;stage='sample'
def scene_counts(world):
 actors=u.GameplayStatics.get_all_actors_of_class(world,u.Actor);instances=0;components=0;enabled_ticks=0
 for actor in actors:
  enabled_ticks+=actor.is_actor_tick_enabled()
  for c in actor.get_components_by_class(u.InstancedStaticMeshComponent):components+=1;instances+=c.get_instance_count()
 return {'actors':len(actors),'enabled_actor_ticks':enabled_ticks,'instance_components':components,'instances':instances}
def apply_conditions(world,weather,phase,board):
 global light
 c=u.BoardTravelTurn();c.set_editor_property('Weather',weather);c.set_editor_property('Phase',phase)
 t=sub(world,u.BoardVisualTransition);t.request(c,board)
def capture_menu(world,w):
 global widget_component,capture_actor
 transform=u.Transform(location=u.Vector(0,0,-10000))
 gameplay=u.load_object(None,'/Script/Engine.Default__GameplayStatics');capture_actor=gameplay.call_method('BeginDeferredActorSpawnFromClass',args=(world,u.Actor,transform,u.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN,None,u.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
 gameplay.call_method('FinishSpawningActor',args=(capture_actor,transform,u.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
 widget_component=capture_actor.call_method('AddComponentByClass',args=(u.WidgetComponent,False,u.Transform(),False))
 widget_component.set_draw_size(u.Vector2D(1280,720));widget_component.set_tick_when_offscreen(True);widget_component.set_widget(w);widget_component.request_redraw()
def save_ui(world,name):
 target=widget_component.get_render_target();assert target,'UI render target missing'
 pixels=u.RenderingLibrary.read_render_target(world,target,False)
 if isinstance(pixels,tuple):pixels=pixels[-1]
 import struct,zlib
 width,height=1280,720;assert len(pixels)==width*height
 raw=bytearray()
 for y in range(height):
  raw.append(0)
  for c in pixels[y*width:(y+1)*width]:raw.extend((c.r,c.g,c.b,c.a))
 def chunk(kind,data):return struct.pack('>I',len(data))+kind+data+struct.pack('>I',zlib.crc32(kind+data)&0xffffffff)
 (out/(name+'.png')).write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',width,height,8,6,0,0,0))+chunk(b'IDAT',zlib.compress(raw))+chunk(b'IEND',b''))
def finish(error=None):
 report['passed']=error is None
 if error:report['error']=error;u.log_error(error)
 world=editor.get_game_world()
 if world:command(world,'csvprofile stop')
 (out/('menu-captures.json' if capture_only else 'performance-rendered.json')).write_text(json.dumps(report,indent=2))
 u.unregister_slate_post_tick_callback(handle);levels.editor_request_end_play()
 def stopped(_):
  if levels.is_in_play_in_editor():return
  u.unregister_slate_post_tick_callback(shutdown);u.SystemLibrary.quit_editor()
 shutdown=u.register_slate_post_tick_callback(stopped)
def tick(_):
 global stage,case,deadline,frames,last,label,after_sample,w,gen,light
 try:
  assert time.monotonic()-started<600,stage
  world=editor.get_game_world();p=world and u.GameplayStatics.get_player_controller(world,0)
  if not p:return
  if stage=='menu' and isinstance(p,u.MainMenuController):
   u.AutomationLibrary.finish_loading_before_screenshot();report['viewport']=list(p.get_viewport_size());command(world,'t.MaxFPS 0');command(world,'r.VSync 0')
   command(world,'csvprofile startfile='+('MenuCapture.csv' if capture_only else 'MenuPerformance.csv'));command(world,'csvprofile start')
   w=u.WidgetLibrary.get_all_widgets_of_class(world,u.MainMenuWidget,top_level_only=True)[0]
   if capture_only:capture_menu(world,w)
   deadline=time.monotonic()+2;stage='menu_warm'
  elif stage=='menu_warm' and time.monotonic()>deadline:
   if capture_only:save_ui(world,'menu-four-options')
   after_sample='settings';begin_sample('Main Menu')
  elif stage=='settings':
   w.open_settings()
   if capture_only:widget_component.request_redraw()
   deadline=time.monotonic()+1;stage='settings_warm'
  elif stage=='settings_warm' and time.monotonic()>deadline:
   if capture_only:save_ui(world,'menu-settings');finish();return
   after_sample='start_board';begin_sample('Settings')
  elif stage=='start_board':
   w.close_settings(False);p.start_tutorial();stage='board'
  elif stage=='board' and isinstance(p,u.BoardNavigationController) and p.is_navigation_ready():
   if p.is_time_transition_paused():return
   apply_conditions(world,weathers[case%3],phases[case//3],True);deadline=time.monotonic()+3;stage='board_warm'
  elif stage=='board_warm' and time.monotonic()>deadline:
   after_sample='next_board';begin_sample('Board '+str(weathers[case%3])+' '+str(phases[case//3]))
  elif stage=='next_board':
   case+=1
   if case<6:stage='board'
   else:
    case=0;u.GameplayStatics.open_level(world,u.Name('/Game/RomanianPCG/Maps/LVL_Biome_Graveyard'));stage='graveyard'
  elif stage=='graveyard' and not isinstance(p,u.BoardNavigationController):
   gen=next((a for a in u.GameplayStatics.get_all_actors_of_class(world,u.Actor) if a.get_class().get_name()=='BP_GraveyardBiomeGenerator_C'),None)
   if not gen:return
   if case%3==0:gen.set_editor_property('Seed',layout_seeds[case//3]);gen.call_method('RegenerateTerrain')
   apply_conditions(world,weathers[case%3],u.BoardTimePhase.EVENING,False);deadline=time.monotonic()+2;stage='graveyard_warm'
  elif stage=='graveyard_warm' and time.monotonic()>deadline:
   after_sample='next_graveyard';begin_sample('Graveyard '+str(gen.get_editor_property('LayoutVariant'))+' '+str(weathers[case%3]),2)
  elif stage=='next_graveyard':
   case+=1
   if case<24:stage='graveyard'
   else:finish();return
  elif stage=='sample':
   now=time.perf_counter();frames.append((now-last)*1000);last=now
   if time.monotonic()>deadline:
    ordered=sorted(frames);entry={'name':label,'frames':len(frames),'mean_frame_ms':statistics.mean(frames),'median_frame_ms':statistics.median(frames),'p95_frame_ms':ordered[int((len(ordered)-1)*.95)],'max_frame_ms':max(frames),**scene_counts(world)}
    report['cases'].append(entry);u.log('Rendered profile: '+str(entry));stage=after_sample
 except:finish(traceback.format_exc())
handle=u.register_slate_post_tick_callback(tick);levels.editor_request_begin_play()
