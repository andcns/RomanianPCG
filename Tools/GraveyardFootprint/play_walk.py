"""Real CharacterMovement traversal of every layout, without changing gameplay assets."""
import unreal as u,author,math,time,json,traceback
from pathlib import Path
author.ensure_context()
ROOT=Path(__file__).resolve().parent
levels=author.levels;editor=author.editor
assert not levels.is_in_play_in_editor()
cases=list(globals().get('SEEDS',[2,5,1,4,0,3,6,124]))
solution_only=globals().get('SOLUTION_ONLY',False)
report={'passed':False,'cases':[],'requested_max_walk_speed':1200,'note':'The unchanged character Blueprint retains its own movement settings. The harness reduces speed near waypoints.','teleport_policy':'Only to the start of each independent test route.'}
phase='wait';index=0;routes=[];route_index=0;point_index=0;started=time.monotonic();case=None;last_position=None;progress_time=started;falling=0;busy=False
def output(): (ROOT/'play_walk.json').write_text(json.dumps(report,indent=2))
def finish(error=None):
 report['passed']=not error
 if error:report['error']=error
 output();u.unregister_slate_post_tick_callback(handle);levels.editor_request_end_play()
def tick(_):
 global phase,index,routes,route_index,point_index,case,last_position,progress_time,falling,busy,case_started,route_started
 if busy:return
 busy=True
 try:
  assert time.monotonic()-started<900,('timeout',phase,index,route_index,point_index)
  world=editor.get_game_world()
  if not world:return
  pc=u.GameplayStatics.get_player_controller(world,0);pawn=pc.get_controlled_pawn() if pc else None
  if not pawn:return
  gen=next((a for a in u.GameplayStatics.get_all_actors_of_class(world,author.job.bp.generated_class())),None)
  if not gen:return
  movement=pawn.get_component_by_class(u.CharacterMovementComponent)
  if phase=='wait' or phase=='case':
   if index>=len(cases):finish();return
   seed=cases[index];gen.set_editor_property('Seed',seed);gen.call_method('RegenerateTerrain')
   variant=gen.get_editor_property('LayoutVariant');h=author.job.fields[variant];s=h.site
   xf=gen.get_actor_transform();rot=u.Transform(rotation=u.Rotator(yaw=s['yaw']))
   rise=next(c for c in gen.get_components_by_class(u.StaticMeshComponent) if c.get_name()=='CemeterySurface').get_relative_transform().scale3d.z*160
   def world_point(x,y):return xf.transform_location(rot.transform_location(u.Vector(x,y,h.grade(x,y,rise))))
   routes=[('route '+str(i),[world_point(*author.layout.planar(p)) for p in path]) for i,path in enumerate(s['paths'])]
   hint=gen.get_editor_property('YardHintLocations')[variant]
   routes.append(('crypt clue',[world_point(*p) for p in author.crypt_path(h,author.job.data)]))
   for name,xy,dy in [('church',s['reserves'][1],-550),('bell',s['reserves'][2],360)]:
    x,y=xy;routes.append((name,[world_point(x,s['yard_y']),world_point(x,y+dy)]))
   if solution_only:
    main=s['main'];branch=s['paths'][-s['spurs']];join=main.index(branch[0]);connector=author.crypt_path(h,author.job.data)
    bell=s['reserves'][2];tail=min((j for j,p in enumerate(main) if j>join and author.layout.planar(p)[0]>=h.end+1000),key=lambda j:abs(author.layout.planar(main[j])[0]-bell[0]))
    path=[author.layout.planar(p) for p in main[:join+1]]
    path.extend(author.layout.planar(p) for p in branch[1:]);path.extend(connector[1:]);path.extend(connector[-2::-1])
    path.extend(author.layout.planar(p) for p in branch[-2::-1]);path.extend(author.layout.planar(p) for p in main[join+1:tail+1])
    path.extend([(bell[0],s['yard_y']),(bell[0],bell[1]+360),(bell[0],s['yard_y'])]);path.extend(author.layout.planar(p) for p in main[tail+1:]);path.append((s['gate'][0]-125,s['gate'][1]))
    cleaned=[]
    for p in path:
     if not cleaned or math.dist(p,cleaned[-1])>1:cleaned.append(p)
    routes=[('start-hint-bell-exit',[world_point(*p) for p in cleaned])]
   case={'seed':seed,'layout':variant,'routes':[],'walk_distance_m':round(sum((b-a).length() for _,points in routes for a,b in zip(points,points[1:]))/100,2)};route_index=0;case_started=time.monotonic()
   movement.set_editor_property('max_walk_speed',1200);movement.set_editor_property('max_acceleration',10000)
   phase='route';return
  if phase=='route':
   if route_index>=len(routes):
    case['seconds']=round(time.monotonic()-case_started,2);report['cases'].append(case);output();index+=1;phase='case';return
   name,points=routes[route_index];half=pawn.get_component_by_class(u.CapsuleComponent).get_scaled_capsule_half_height()
   movement.stop_movement_immediately();pawn.set_actor_location(points[0]+u.Vector(0,0,half+3),False,True)
   point_index=1;progress_time=time.monotonic();route_started=progress_time;last_position=pawn.get_actor_location();falling=0;phase='settle';return
  if phase=='settle':
   if time.monotonic()-route_started<.25:return
   assert movement.is_moving_on_ground(),('failed to settle',index,routes[route_index][0],pawn.get_actor_location())
   phase='walk';return
  name,points=routes[route_index];position=pawn.get_actor_location();target=points[point_index]
  delta=target-position;delta.z=0
  if delta.length()<34:
   point_index+=1;progress_time=time.monotonic();last_position=position
   if point_index==len(points):
    case['routes'].append({'name':name,'waypoints':len(points),'falling_frames':falling,'seconds':round(time.monotonic()-route_started,2)})
    assert falling==0,('falling',index,name,falling)
    movement.stop_movement_immediately();route_index+=1;phase='route'
   return
  if (position-last_position).length()>18:last_position=position;progress_time=time.monotonic()
  assert time.monotonic()-progress_time<2,('stuck',case['seed'],name,point_index,position,target)
  if movement.is_falling():falling+=1
  assert position.z>target.z-250,('below ground',case['seed'],name,position)
  movement.set_editor_property('max_walk_speed',min(1200,max(140,delta.length()*4)))
  pawn.add_movement_input(delta/delta.length(),1,True)
 except Exception:finish(traceback.format_exc())
 finally:busy=False
handle=u.register_slate_post_tick_callback(tick)
levels.editor_request_begin_play()
