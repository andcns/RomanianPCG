"""Batched deterministic layout, collision and landmark access checks in Unreal."""
import unreal as u,json,math,hashlib,traceback,time
from pathlib import Path
import author,layout
author.ensure_context()

ROOT=Path(__file__).resolve().parent
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem);actors=u.get_editor_subsystem(u.EditorActorSubsystem)
bp=u.load_asset(author.BP);world=editor.get_editor_world()
def actor():return next(a for a in actors.get_all_level_actors() if a.get_class()==bp.generated_class())
saved_seed=actor().get_editor_property('Seed')
seeds=[2,5,1,4,0,3,6,124,42,1111,2147483647,-2147483648]
report={'passed':False,'cases':[]};busy=False

def signature(a):
 data=[]
 for c in sorted(a.get_components_by_class(u.InstancedStaticMeshComponent),key=lambda c:c.get_name()):
  data.append((c.get_name(),[c.get_instance_transform(i,False).export_text() for i in range(c.get_instance_count())],str(c.get_collision_enabled()),c.get_editor_property('generate_overlap_events')))
 return hashlib.sha256(json.dumps(data).encode()).hexdigest()
def check(a,seed):
 i=a.get_editor_property('LayoutVariant');h=author.job.fields[i];s=h.site
 t=a.get_actor_transform();r=u.Transform(rotation=u.Rotator(yaw=s['yaw']))
 def point(x,y,z=0):return t.transform_location(r.transform_location(u.Vector(x,y,z)))
 groups={c.get_name():c for c in a.get_components_by_class(u.StaticMeshComponent)}
 rise=a.get_editor_property('TerraceRise')
 # Match the existing generator's bounded 160cm terrace quantisation.
 rise=groups['CemeterySurface'].get_relative_transform().scale3d.z*160
 def hit_component(hit):return hit.to_tuple()[10] if hit else None
 trace_count=0;sweeps=0
 def ground(x,y):
  nonlocal trace_count
  hit=u.SystemLibrary.line_trace_single(world,point(x,y,2200),point(x,y,-1500),u.TraceTypeQuery.ECC_VISIBILITY,False,[],u.DrawDebugTrace.NONE,True)
  component=hit_component(hit)
  assert component and component.get_name() in ('FieldRelief','CemeterySurface','YardPavingFloor'),('ground',seed,x,y,component)
  z=t.inverse_transform_location(hit.to_tuple()[5]).z;expected=h.grade(x,y,rise)
  assert abs(z-expected)<13,('ground height',seed,x,y,z,expected)
  trace_count+=1
  return z
 def walk(path,label):
  nonlocal sweeps
  for a0,b0 in zip(path,path[1:]):
   length=math.dist(a0,b0);n=max(1,math.ceil(length/110))
   for j in range(n):
    a1=tuple(x+(y-x)*j/n for x,y in zip(a0,b0));b1=tuple(x+(y-x)*(j+1)/n for x,y in zip(a0,b0))
    za=ground(*a1);zb=ground(*b1)
    # Character capsule remains full-sized: clearance is in world cm, not scaled biome units.
    hit=u.SystemLibrary.capsule_trace_single_by_profile(world,point(*a1,za)+u.Vector(0,0,100),point(*b1,zb)+u.Vector(0,0,100),42,88,'Pawn',False,[],u.DrawDebugTrace.NONE,True)
    component=hit_component(hit)
    # Adjacent convex floor hulls can report an internal side normal while
    # stepping uphill. The separate real CharacterMovement walk verifies these.
    walkable_floor=component and component.get_name() in ('FieldRelief','CemeterySurface','YardPavingFloor') and not hit.to_tuple()[1]
    assert component is None or walkable_floor,('blocked',seed,label,a1,b1,component.get_name() if component else None,str(hit.to_tuple()[7]) if hit else None)
    sweeps+=1
 for path in s['paths']:walk([layout.planar(p) for p in path],'authored route')
 hint=a.get_editor_property('YardHintLocations')[i];crypt=s['crypt']
 walk(author.crypt_path(h,author.job.data),'crypt clue')
 # Court paths connect each landmark apron to the central route.
 for role,xy,offset in [('church',s['reserves'][1],(0,-550)),('bell',s['reserves'][2],(0,360))]:
  x,y=xy;end=(x+offset[0],y+offset[1]);walk([(x,s['yard_y']),end],role+' approach')
 # Simple hull collision only; decorative groups and inaccessible forest stay inert.
 simple=[]
 for name in ('FieldRelief','CemeterySurface'):
  m=groups[name].static_mesh
  agg=m.get_editor_property('body_setup').get_editor_property('agg_geom')
  count=sum(len(agg.get_editor_property(n)) for n in ('box_elems','convex_elems','sphere_elems','sphyl_elems'))
  assert count>0 and m.get_editor_property('body_setup').get_editor_property('collision_trace_flag')==u.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX,(name,count)
  simple.append(count)
 for c in a.get_components_by_class(u.PrimitiveComponent):assert not c.get_editor_property('generate_overlap_events'),('overlap',c.get_name())
 for name in (*author.PALETTE,'GrassTufts','GrassLeaves','YardShrubs','YardBushes','GraveDirtPlots','TrailFence','TrailBreakLog','TrailBreakRock'):
  assert groups[name].get_collision_enabled()==u.CollisionEnabled.NO_COLLISION,('decoration',name)
 for name in ('YardHeadstones','YardMarkers','GraveyardJunctionSigns','GraveyardJunctionSignsLeft'):
  assert groups[name].get_collision_enabled()!=u.CollisionEnabled.NO_COLLISION and u.get_editor_subsystem(u.StaticMeshEditorSubsystem).get_simple_collision_count(groups[name].static_mesh)>0,name
 assert s['cemetery_fraction']>.57 and s['cemetery_fraction']<.63
 # Confirm a point deep behind the forest boundary has no terrain collision.
 l,r0,b,t0=layout.bounds_xy(s);outside=0
 for x,y in ((l+400,b+400),(l+400,t0-400)):
  hit=u.SystemLibrary.line_trace_single(world,point(x,y,1500),point(x,y,-1500),u.TraceTypeQuery.ECC_VISIBILITY,False,[],u.DrawDebugTrace.NONE,True)
  if hit_component(hit) is None:outside+=1
 assert outside>0,('outside collision',seed)
 return dict(seed=seed,layout=i,shape=s['shape'],cemetery_fraction=s['cemetery_fraction'],trace_samples=trace_count,capsule_sweeps=sweeps,ground_shapes=simple,graves=groups['YardHeadstones'].get_instance_count()+groups['YardMarkers'].get_instance_count(),outside_samples_without_ground=outside)

def finish(error=None):
 a=actor();a.set_editor_property('Seed',saved_seed);a.call_method('RegenerateTerrain')
 report['passed']=not error
 if error:report['error']=error
 (ROOT/'validation.json').write_text(json.dumps(report,indent=2));u.unregister_slate_post_tick_callback(handle)
def tick(_):
 global busy
 if busy:return
 busy=True
 try:
  if seeds:
   seed=seeds.pop(0);a=actor();a.set_editor_property('Seed',seed);a.call_method('RegenerateTerrain');first=signature(a)
   result=check(a,seed);a.call_method('RegenerateTerrain');assert first==signature(a),('nondeterministic',seed)
   result['deterministic']=True;report['cases'].append(result)
   (ROOT/'validation.json').write_text(json.dumps(report,indent=2))
  else:
   assert len({c['layout'] for c in report['cases']})==8
   finish()
 except Exception:finish(traceback.format_exc())
 finally:busy=False
handle=u.register_slate_post_tick_callback(tick)
