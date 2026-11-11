"""Editor-only Graveyard footprint bake. Does not touch shared/gameplay Blueprints."""
import unreal as u
import math,json,hashlib,traceback
from pathlib import Path
import layout
from heightfield import Heightfield
from road_warp import RoadGeometry
from drape_heightfield import drape
from large_scatter_layout import Corridor,layout as forest_plan
from grass_layout import RoadFootprint,Props,plan as grass_plan
from packed_scatter import pack,pack_boundary
from yard_stone_court import Court,PAVING

ROOT=Path(__file__).resolve().parent
ASSET='/Game/RomanianPCG/Biomes/Graveyard'
BP=ASSET+'/BP_GraveyardBiomeGenerator'
B=u.BlueprintEditorLibrary;G=u.BlueprintGraphEditor;P=u.BlueprintGraphPinLibrary
lib=u.EditorAssetLibrary
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
V=u.Vector
COURTYARD_SCATTER_SCALE=1.5

def courtyard_scale_at(h,x,y):
 return COURTYARD_SCATTER_SCALE if any(a<=x<=c and b<=y<=d for a,b,c,d in h.footprint) else 1.0

def configure_grass_visibility(component):
 owner=component.get_owner();name=component.get_name()
 def current():
  return next(c for c in owner.get_components_by_class(u.InstancedStaticMeshComponent) if c.get_name()==name) if owner else component
 # Editing a preview component can reconstruct its owner and replace every
 # component object. Reacquire it after each editor property change.
 for key,value in (('never_distance_cull',True),('allow_cull_distance_volume',False),('ld_max_draw_distance',0.)):
  c=current()
  if c.get_editor_property(key)!=value:c.set_editor_property(key,value)
 c=current();c.set_cull_distances(0,0)
 # A single authored LOD; extend the HISM screen-size cutoff beyond the biome.
 c.set_lod_distance_scale(100.)
 return c
PALETTE=('ScatterBroadleafA','ScatterBroadleafB','ScatterPineA','ScatterPineB','ScatterBareA','ScatterBareB','ScatterBoulderA','ScatterBoulderB','ScatterFallenLog')
SLOTS=('ChurchBody','ChurchRoof','ChurchDoor','BellTowerShaft','BellTowerPosts','BellTowerCap','BellPlaceholder','HintCrypt','YardHeadstones','YardMarkers','YardShrubs','YardBushes','YardLandmarkCollision','GraveDirtPlots','WildYarrow','WildPurpleFlowers','WildRedFlowers','WildLeafPlants','WildLowPlants','WildTanMushrooms','WildRedMushrooms')+tuple(x[0] for x in PAVING)
DATA_NAMES=('SiteIntegers','SiteReals','PathRanges','PathTransforms','PathElevated','ReservationCenters','YardRowOffsets','YardRowSpans','FenceRanges','FencePanelTransforms','FenceBlockerTransforms','ExitGateCenters','LargeScatterTransforms','LargeScatterHeightWeights','LargeScatterRanges','ForestBoundaryRanges','LargeScatterPackedBatches','GrassPackedBatches','TrailBoundaryBatches','YardDressingTransforms','YardDressingWeights','YardDressingRanges','YardHintLocations','YardCoveredGrassBatches','JunctionSignBatches','JunctionSignLeftBatches')

def templates(bp):
 ss=u.get_engine_subsystem(u.SubobjectDataSubsystem);S=u.SubobjectDataBlueprintFunctionLibrary
 return {o.get_name().removesuffix('_GEN_VARIABLE'):o for h in ss.k2_gather_subobject_data_for_blueprint(bp) if (o:=S.get_object_for_blueprint(S.get_data(h),bp))}
def placed(bp):return next(a for a in actors.get_all_level_actors() if a.get_class()==bp.generated_class())
def transform(x,y,z,yaw=0,sx=1,sy=1,sz=1):return u.Transform(location=V(x,y,z),rotation=u.Rotator(yaw=yaw),scale=V(sx,sy,sz))
def crypt_path(h,data):
 """Reach the unchanged clue-facing side without cutting a crypt corner."""
 import heapq
 batch=h.index*3*len(SLOTS)*2
 t=data['YardDressingTransforms'][data['YardDressingRanges'][batch+24]+2]
 center=t.translation;angle=math.radians(t.rotation.rotator().yaw);c,s=math.cos(angle),math.sin(angle)
 def local(p):
  x,y=p[0]-center.x,p[1]-center.y;return c*x+s*y,-s*x+c*y
 def world(p):return center.x+c*p[0]-s*p[1],center.y+s*p[0]+c*p[1]
 start=layout.planar(h.site['paths'][-h.site['spurs']][-1]);hint=data['YardHintLocations'][h.index]
 hx,hy=t.scale3d.x*50+48,t.scale3d.y*50+48
 nodes=[local(start),local((hint.x,hint.y))]+[(x*(hx+2),y*(hy+2)) for x in (-1,1) for y in (-1,1)]
 def clear(a,b):
  low,high=0.,1.
  for p,d,extent in ((a[0],b[0]-a[0],hx),(a[1],b[1]-a[1],hy)):
   if abs(d)<1e-8:
    if abs(p)>=extent:return True
   else:
    l,r=sorted(((-extent-p)/d,(extent-p)/d));low=max(low,l);high=min(high,r)
  return high<=low or high<=0 or low>=1
 queue=[(0,0,[0])];seen=set()
 while queue:
  dist,i,path=heapq.heappop(queue)
  if i==1:return [world(nodes[j]) for j in path]
  if i in seen:continue
  seen.add(i)
  for j,p in enumerate(nodes):
   if j not in seen and clear(nodes[i],p):heapq.heappush(queue,(dist+math.dist(nodes[i],p),j,path+[j]))
 raise AssertionError(('crypt connector',h.index,nodes,hx,hy))
def dynamic(points,faces,uvs=None,colors=None):
 buf=u.GeometryScriptSimpleMeshBuffers(vertices=[V(*p) for p in points],triangles=[u.IntVector(*f) for f in faces])
 if uvs:buf.set_editor_property('uv0',[u.Vector2D(*p) for p in uvs])
 if colors:buf.set_editor_property('vertex_colors',[u.LinearColor(*c) for c in colors])
 m=u.DynamicMesh();m.append_buffers_to_mesh(buf);return m

def collision_mesh(h,corridor,terrace):
 """Merge exactly flat samples; retain exact 160cm triangles on walkable slopes.

 Only the playable corridor and yard receive shapes. Disconnected closed
 prisms become separate convex hulls; no full-map convex hull is generated.
 """
 pts=[];faces=[];flats={};slopes=[]
 values=h.terrace if terrace else h.base
 def prism(top):
  # A sub-centimetre overlap prevents query cracks at coincident hull edges.
  cx=sum(p[0] for p in top)/len(top);cy=sum(p[1] for p in top)/len(top)
  radius=max(math.hypot(x-cx,y-cy) for x,y,z in top)
  factor=1+.5/max(radius,1)
  top=[(cx+(x-cx)*factor,cy+(y-cy)*factor,z) for x,y,z in top]
  k=len(pts);floor=min(p[2] for p in top)-80
  pts.extend(top);pts.extend((x,y,floor) for x,y,z in top)
  n=len(top)
  for j in range(1,n-1):faces.extend(((k,k+j+1,k+j),(k+n,k+n+j,k+n+j+1)))
  for j in range(n):
   q=(j+1)%n;faces.extend(((k+j,k+q,k+n+q),(k+j,k+n+q,k+n+j)))
 yard_boxes=0
 if terrace:
  # The fenced terrace is flat. Use a few row-span boxes and bridges instead
  # of hundreds of convex bank triangles behind the enclosing fence.
  groups=[]
  for row,lo,hi in h.site['rows']:
   if groups and groups[-1][2:]==(lo,hi):groups[-1]=(groups[-1][0],row,lo,hi)
   else:groups.append((row,row,lo,hi))
  def flat_box(l,b,r,t):
   nonlocal yard_boxes
   if l<r and b<t:
    prism([(l,b,160),(r,b,160),(r,t,160),(l,t,160)]);yard_boxes+=1
  for low,high,lo,hi in groups:flat_box(h.end+lo*320+60,h.yard+low*320-100,h.end+(hi+1)*320-60,h.yard+high*320+100)
  for a,b in zip(groups,groups[1:]):
   y=h.yard+a[1]*320+160
   flat_box(h.end+max(a[2],b[2])*320+60,y-60,h.end+(min(a[3],b[3])+1)*320-60,y+60)
 for j in range(h.rows):
  for i in range(h.cols):
   x,y=h.point(i,j)
   if h.in_patch(x+80,y+80)!=terrace:continue
   if terrace:
    if x+80>h.end+640:continue
    if min((layout.segment_distance((x+80,y+80),(a,b),(a+dx,b+dy)) for a,b,dx,dy in corridor.edges),default=1e9)>540:continue
   # Keep shape edges a capsule radius beyond the playable boundary.
   if max(corridor(x+dx,y+dy) for dx,dy in ((0,0),(160,0),(0,160),(160,160),(80,80))) < -75:continue
   k=j*h.width+i
   z=[values[k],values[k+1],values[k+h.width+1],values[k+h.width]]
   if terrace:z=[v*160 for v in z]
   if max(z)-min(z)<.0001:flats[i,j]=round(z[0],6)
   else:slopes.append(((x,y,z[0]),(x+160,y,z[1]),(x+160,y+160,z[2]),(x,y+160,z[3])))
 shapes=yard_boxes
 while flats:
  i,j=min(flats,key=lambda p:(p[1],p[0]));z=flats[i,j];end=i+1
  while flats.get((end,j))==z:end+=1
  high=j+1
  while all(flats.get((n,high))==z for n in range(i,end)):high+=1
  for row in range(j,high):
   for col in range(i,end):del flats[col,row]
  x,y=h.point(i,j);ex,ey=h.point(end,high)
  prism([(x,y,z),(ex,y,z),(ex,ey,z),(x,ey,z)]);shapes+=1
 for a,b,c,d in slopes:prism([a,b,c]);prism([a,c,d]);shapes+=2
 return dynamic(pts,faces),shapes

def bake(h,kind,points,uvs,faces,material,colors=None,corridor=None):
 mesh=dynamic(points,faces,uvs,colors)
 asset=u.load_asset(ASSET+f'/HeightfieldPrototype/SM_Heightfield{kind}_{h.index:02}')
 assert asset
 _,ok=u.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(mesh,asset,u.GeometryScriptCopyMeshToAssetOptions(enable_recompute_normals=True,enable_recompute_tangents=True),u.GeometryScriptMeshWriteLOD())
 assert ok==u.GeometryScriptOutcomePins.SUCCESS
 count=0
 if kind!='Road':
  collision,count=collision_mesh(h,corridor,kind=='Yard')
  options=u.GeometryScriptCollisionFromMeshOptions(method=u.GeometryScriptCollisionGenerationMethod.CONVEX_HULLS,auto_detect_boxes=True,auto_detect_spheres=False,auto_detect_capsules=False,simplify_hulls=False,remove_fully_contained_shapes=True,emit_transaction=False)
  u.GeometryScript_Collision.set_static_mesh_collision_from_mesh(collision,asset,options)
  asset.get_editor_property('body_setup').set_editor_property('collision_trace_flag',u.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
 asset.set_editor_property('static_materials',[u.StaticMaterial(material_interface=material,material_slot_name='surface')])
 assert lib.save_loaded_asset(asset)
 return count

class Job:
 def __init__(self):
  assert 'hotfix/graveyardFootprint' in Path('D:/RomanianPCG/Repo/.git/HEAD').read_text()
  assert editor.get_editor_world().get_name()=='LVL_Biome_Graveyard' and not levels.is_in_play_in_editor()
  assert not u.EditorLoadingAndSavingUtils.get_dirty_content_packages() and not u.EditorLoadingAndSavingUtils.get_dirty_map_packages()
  self.bp=u.load_asset(BP);self.actor=placed(self.bp);self.ts=templates(self.bp)
  self.controls={n:self.actor.get_editor_property(n) for n in ('Seed','TerraceRise','ShowReservations','EnableLargeScatter','EnableGrassScatter')}
  cdo=u.get_default_object(self.bp.generated_class())
  self.old={n:list(cdo.get_editor_property(n)) for n in ('YardDressingTransforms','YardDressingWeights','YardDressingRanges','ReservationCenters','YardHintLocations')}
  self.data={n:[] for n in DATA_NAMES};self.road=RoadGeometry(vars(layout));self.metrics=[];self.i=0
  self.meshes={n:self.ts[n].static_mesh for n in (*PALETTE,*SLOTS,'GrassTufts','GrassLeaves')}
  self.material=u.load_asset(ASSET+'/HeightfieldPrototype/M_GraveyardHeightfield')
  self.fields=[]
 def status(self,state,**extra):
  (ROOT/'build_progress.json').write_text(json.dumps(dict(state=state,completed=self.i,metrics=self.metrics,**extra),indent=2))
 def add_slot(self,h,output,name,items,weight=None):
  d=self.data;d['YardDressingRanges'].append(len(d['YardDressingTransforms']))
  box=self.meshes[name].get_bounding_box();dims=box.max-box.min;foot=V((box.min.x+box.max.x)/2,(box.min.y+box.max.y)/2,box.min.z)
  for x,y,z,size,yaw in items:
   scale=V(*(s/t for s,t in zip(size,dims.to_tuple())));rot=u.Rotator(yaw=yaw)
   offset=u.Transform(rotation=rot).transform_location(V(foot.x*scale.x,foot.y*scale.y,foot.z*scale.z))
   base=h.grade(x,y,0);w=(h.grade(x,y,160)-base)/160 if weight is None else weight
   d['YardDressingTransforms'].append(u.Transform(location=V(x,y,z+base)-offset,rotation=rot,scale=scale));d['YardDressingWeights'].append(w)
  d['YardDressingRanges'].append(len(d['YardDressingTransforms']))
 def one(self):
  i=self.i;s=layout.route_variant(i);h=Heightfield(i,s,vars(layout));self.fields.append(h);d=self.data
  routes=[[layout.planar(p) for p in path] for path in s['paths']]
  crypt=s['crypt']
  old_crypt=self.old['YardDressingTransforms'][self.old['YardDressingRanges'][i*3*len(SLOTS)*2+14]].translation
  old_hint=self.old['YardHintLocations'][i]
  hint=(crypt[0]+old_hint.x-old_crypt.x,crypt[1]+old_hint.y-old_crypt.y)
  # The clue-facing side of the original crypt receives a clear connector.
  endpoint=routes[-s['spurs']][-1];routes.append([endpoint,hint])
  areas=[(a-35,b-35,c+35,e+35) for a,b,c,e in h.footprint]
  areas.extend((x-350,y-350,x+350,y+350) for x,y in (crypt,hint,*s['reserves'][3::2]))
  bounds=layout.bounds_xy(s);corridor=Corridor(bounds,routes,areas,half_width=420,cap_max_x=False);runs=corridor.contour()
  h.overlay=set(h.path)
  # Shared ground/yard sample positions and exact route module mouths are retained.
  counts=[]
  for terrace,kind in ((False,'Terrain'),(True,'Yard')):
   points,uvs,colors,faces=h.mesh(terrace)
   counts.append(bake(h,kind,points,uvs,faces,self.material,colors,corridor))
  points,uvs,faces,mat=drape(h,self.road,vars(layout));bake(h,'Road',points,uvs,faces,mat)
  self.layout_defaults(h)
  d['ForestBoundaryRanges'].append(len(d['LargeScatterTransforms']))
  for a,b in runs:
   dx,dy=b[0]-a[0],b[1]-a[1]
   d['LargeScatterTransforms'].append(transform((a[0]+b[0])/2,(a[1]+b[1])/2,200,math.degrees(math.atan2(dy,dx)),(math.hypot(dx,dy)+44)/100,.26,35));d['LargeScatterHeightWeights'].append(0.)
  d['ForestBoundaryRanges'].append(len(d['LargeScatterTransforms']))
  # Keep the visible fence skin aligned to precisely the same collision contour.
  d['TrailBoundaryBatches'].append(pack_boundary([[(x,y,h.grade(x,y,0),(h.grade(x,y,160)-h.grade(x,y,0))/160) for x,y in (a,b)] for a,b in runs]))
  d['TrailBoundaryBatches'].extend(['',''])
  road=RoadFootprint(self.road_mask(h))
  dressing_counts=[]
  for variation in range(3):
   def ground(x,y):
    z=h.grade(x,y,0);rise=s['tiers']*160
    slope=math.degrees(math.atan2(math.hypot(h.grade(x+100,y,rise)-h.grade(x-100,y,rise),h.grade(x,y+100,rise)-h.grade(x,y-100,rise)),200))
    return z,slope,(h.grade(x,y,160)-z)/160
   slots,_=forest_plan(bounds,ground,corridor,7109+i*449+variation*1579,runs)
   circles=[];boxes=[]
   for slot,(name,points) in enumerate(zip(PALETTE,slots)):
    box=self.meshes[name].get_bounding_box();dims=box.max-box.min
    factor=(700,565,740,580,630,480,355,425,445)[slot]/(dims.z if slot<6 else max(dims.x,dims.y))
    foot=V((box.min.x+box.max.x)/2,(box.min.y+box.max.y)/2,box.min.z)
    records=[]
    for x,y,z,w,yaw,size in points:
     scale=factor*size;ang=math.radians(yaw);c,q=math.cos(ang),math.sin(ang)
     records.append((x-scale*(c*foot.x-q*foot.y),y-scale*(q*foot.x+c*foot.y),z-scale*foot.z-9,yaw,scale,w))
     if slot<6:circles.append((x,y,min(44,max(19,dims.z*scale*.052))))
     else:boxes.append((x,y,dims.x*scale/2,dims.y*scale/2,c,q))
    d['LargeScatterPackedBatches'].append(pack(records))
    d['LargeScatterRanges'].extend((0,0)) # Legacy unpacked slots are unused by the current renderer.
   props=Props(circles,boxes,85)
   court,plots,n=self.dress(h,road,variation,hint);dressing_counts.append(n)
   grass_props=Props(circles+[(x,y,max(a,b)+30) for x,y,a,b in plots],boxes,85)
   grass_groups=[]
   for name in ('GrassTufts','GrassLeaves'):
    box=self.meshes[name].get_bounding_box();size=box.max-box.min;factor=(43 if name=='GrassTufts' else 49)/size.z
    grass_groups.append((factor,V((box.min.x+box.max.x)/2,(box.min.y+box.max.y)/2,box.min.z),math.hypot(size.x,size.y)*factor/2))
   grass,_=grass_plan(bounds,road,grass_props,[v[2] for v in grass_groups],h.grade,s['tiers']*160,6539+i*733+variation*2179,scale_at=lambda x,y:courtyard_scale_at(h,x,y))
   for (factor,foot,base_radius),points in zip(grass_groups,grass):
    records=[]
    for x,y,z,w,yaw,size in points:
     scale=factor*size;ang=math.radians(yaw);c,q=math.cos(ang),math.sin(ang)
     radius=base_radius*size
     if court.overlaps_circle(x,y,radius+3):continue
     if abs(x-s['reserves'][1][0])<1400+radius and abs(y-s['reserves'][1][1])<1000+radius:continue
     if math.dist((x,y),crypt)<380 or math.dist((x,y),hint)<250:continue
     records.append((x-scale*(c*foot.x-q*foot.y),y-scale*(q*foot.x+c*foot.y),z-scale*foot.z-7,yaw,scale,w))
    d['GrassPackedBatches'].append(pack(records));d['YardCoveredGrassBatches'].append('')
  d['YardHintLocations'].append(V(*hint,104))
  # Direction signs stay beside the forest route rather than inside the walking lane.
  px,py=layout.planar(s['approach'][1]);d['JunctionSignBatches'].append(pack([(px,py-355,0,0,5.15,0)]));d['JunctionSignLeftBatches'].append('')
  self.metrics.append(dict(layout=i,shape=s['shape'],cemetery_fraction=s['cemetery_fraction'],bounds=bounds,spurs=s['spurs'],outdoor_loop=bool(s['loop']),circuit=s['circuit'],graves=dressing_counts,ground_simple_shapes=counts,route_cells=len(s['masks'])))
  self.i+=1;self.status('baking')
 def road_mask(self,h):
  for name,tiles in h.site['tiles'].items():
   points,indices,_=self.road.source(name)
   for cell,turn,_ in tiles:
    x,y=layout.planar(cell);sx=6.4
    if cell==h.site['main'][-1]:back=x-320;x,sx=(back+h.site['gate'][0])/2,(h.site['gate'][0]-back)/100
    c,q=math.cos(turn*math.pi/3),math.sin(turn*math.pi/3)
    vertices=[(x+sx*a*c-6.4*b*q,y+sx*a*q+6.4*b*c) for a,b,*_ in points]
    for k in range(0,len(indices),3):yield tuple(vertices[n] for n in indices[k:k+3])
 def layout_defaults(self,h):
  s=h.site;d=self.data
  d['SiteIntegers'].extend((s['yard_row'],s['first_col'],s['ramp_cells'],*s['bounds']))
  d['SiteReals'].extend((s['yard_y'],s['grid_shift'],s['tiers'],s['yaw'],60*layout.direction(*s['main'][:2])))
  d['YardRowOffsets'].append(len(d['YardRowSpans']))
  spans={s['yard_row']+r:(s['first_col']+s['ramp_cells']+a,s['first_col']+s['ramp_cells']+b) for r,a,b in s['rows']}
  for r in range(s['bounds'][2],s['bounds'][3]+1):d['YardRowSpans'].extend(spans.get(r,(0,-1)))
  for name in layout.ROAD_MESHES:
   d['PathRanges'].append(len(d['PathTransforms']))
   for cell,turn,_ in s['tiles'][name]:
    if cell in h.overlay:continue
    x,y=layout.planar(cell);sx=6.4
    if cell==s['main'][-1]:back=x-320;x,sx=(back+s['gate'][0])/2,(s['gate'][0]-back)/100
    d['PathTransforms'].append(transform(x,y,.3,turn*60,sx,6.4,.3));d['PathElevated'].append(cell in s['elevated'])
   d['PathRanges'].append(len(d['PathTransforms']))
  d['ReservationCenters'].extend(V(x,y,ext[2]) for (x,y),ext in zip(s['reserves'],layout.RESERVES.values()))
  d['ExitGateCenters'].append(V(*s['gate'],0))
  for name,items in zip(('FencePanelTransforms','FenceBlockerTransforms'),s['fence']):
   d['FenceRanges'].append(len(d[name]));d[name].extend(transform(x-s['ramp_end']+1760,y-s['yard_y'],z,yaw,sx,sy,sz) for x,y,z,yaw,sx,sy,sz in items);d['FenceRanges'].append(len(d[name]))
 def dress(self,h,road,variation,hint):
  import random
  s=h.site;rng=random.Random(8339+751*h.index+1667*variation);d=self.data;old=self.old
  scale=COURTYARD_SCATTER_SCALE
  church=s['reserves'][1];bell=s['reserves'][2];crypt=s['crypt']
  court=Court(h,road,((*church,1400,1000),(*bell,300,300)))
  output={name:[] for name in SLOTS};occupied=[]
  def fits(x,y,rx,ry,edge=120):
   if court.overlaps_box(x,y,rx+85,ry+85):return False
   if abs(x-church[0])<rx+1450 and abs(y-church[1])<ry+1050:return False
   if abs(x-bell[0])<rx+350 and abs(y-bell[1])<ry+350:return False
   if any(abs(x-a)<rx+u+100 and abs(y-b)<ry+v+100 for a,b,u,v in occupied):return False
   return all(any(a<px<c and b<py<e for a,b,c,e in h.footprint) for px in (x-rx-edge,x+rx+edge) for py in (y-ry-edge,y+ry+edge))
  options=[(x,y) for x in range(round(h.end+450*scale),round(s['rim']-450*scale),round(720*scale)) for y in range(round(h.patch[1]+400*scale),round(h.patch[3]-400*scale),round(440*scale))]
  rng.shuffle(options);graves=0;plots=[];desired=min(480,max(240,round(sum((c-a)*(e-b) for a,b,c,e in h.footprint)/650000)))
  for x,y in options:
   if graves>=desired:break
   n=rng.choice((3,4,4));width=((n-1)*145+170)*scale
   if not fits(x,y,width/2,110*scale):continue
   occupied.append((x,y,width/2,110*scale));plots.append((x,y,width/2,110*scale));output['GraveDirtPlots'].append((x,y,-5,(width,220*scale,8*scale),0))
   for k in range(n):
    tall=rng.random()<.62;size=rng.uniform(.86,1.08);name='YardHeadstones' if tall else 'YardMarkers';dims=(85,28,106) if tall else (54,24,83)
    # The ornate headstone face is mesh-local +Y. Face it into the bed
    # (-Y) and place the marker close to the head edge, not mid-plot.
    output[name].append((x+145*scale*(k-(n-1)/2),y+82*scale,1,tuple(a*size*scale for a in dims),180+rng.uniform(-5,5)));graves+=1
  assert graves>=80,(h.index,graves)
  for x,y in options:
   if sum(len(output[n]) for n in ('YardShrubs','YardBushes'))>=24:break
   if fits(x,y,70*scale,70*scale):
    occupied.append((x,y,70*scale,70*scale));output[rng.choice(('YardShrubs','YardBushes'))].append((x,y,-6,(85*scale,78*scale,65*scale),rng.uniform(0,360)))
  # Connected visual clusters on the inside of each cemetery fence run.
  # Keep the gateway, court, reserved plots and grave groups unobstructed.
  for x,y,z,yaw,sx,sy,sz in s['fence'][0]:
   angle=math.radians(yaw);tx,ty=math.cos(angle),math.sin(angle);nx,ny=-ty,tx
   for along in (-75*scale,75*scale):
    inward=rng.uniform(130,205)*scale
    px,py=x+tx*(along+rng.uniform(-30,30))+nx*inward,y+ty*(along+rng.uniform(-30,30))+ny*inward
    width=rng.uniform(92,145)*scale;depth=width*rng.uniform(.78,1.0)
    if math.dist((px,py),s['gate'])<650:continue
    if not fits(px,py,width/2,depth/2,edge=28):continue
    output[rng.choice(('YardShrubs','YardBushes'))].append((px,py,-6,(width,depth,rng.uniform(65,110)*scale),rng.uniform(0,360)))
  plant_dims=((40,39,46),(42,39,52),(38,37,47),(53,49,58),(51,48,36),(45,43,30),(48,43,34))
  pockets=0
  plant_options=[(x,y) for x in range(round(h.end+350*scale),round(s['rim']-350*scale),round(320*scale)) for y in range(round(h.patch[1]+300*scale),round(h.patch[3]-300*scale),round(320*scale))]
  rng.shuffle(plant_options)
  for x,y in plant_options:
   if pockets>=120:break
   if not fits(x,y,95*scale,95*scale):continue
   pockets+=1
   for _ in range(rng.randint(6,10)):
    n=rng.choices(range(7),(7,7,7,3,3,1,1))[0];size=rng.uniform(.83,1.24)*scale
    output[SLOTS[14+n]].append((x+rng.uniform(-80,80)*scale,y+rng.uniform(-75,75)*scale,-3,tuple(v*size for v in plant_dims[n]),rng.uniform(0,360)))
  def emit(name,x,y,z,size,yaw=0,pitch=0):output[name].append((x,y,z,size,yaw))
  court.emit(emit,h.index)
  for n,name in enumerate(SLOTS):
   if n<8 or name=='YardLandmarkCollision':
    d['YardDressingRanges'].append(len(d['YardDressingTransforms']))
    offset=(h.index*3+variation)*len(SLOTS)*2+n*2;a,b=old['YardDressingRanges'][offset:offset+2]
    for j,k in enumerate(range(a,b)):
     t=old['YardDressingTransforms'][k];p=t.translation
     if n<=2 or name=='YardLandmarkCollision' and j==0:
      oldp=old['ReservationCenters'][h.index*6+1];delta=V(church[0]-oldp.x,church[1]-oldp.y,0);weight=1.
     elif n<=6 or name=='YardLandmarkCollision' and j==1:
      oldp=old['ReservationCenters'][h.index*6+2];delta=V(bell[0]-oldp.x,bell[1]-oldp.y,0);weight=1.
     else:
      crypt_index=old['YardDressingRanges'][(h.index*3+variation)*len(SLOTS)*2+14]
      cp=old['YardDressingTransforms'][crypt_index].translation
      delta=V(crypt[0]-cp.x,crypt[1]-cp.y,0);weight=0.
     d['YardDressingTransforms'].append(u.Transform(location=p+delta,rotation=t.rotation.rotator(),scale=t.scale3d));d['YardDressingWeights'].append(weight)
    d['YardDressingRanges'].append(len(d['YardDressingTransforms']))
   else:self.add_slot(h,output,name,output[name])
  return court,plots,graves
 def finish(self,save_map=True):
  self.ts=templates(self.bp)
  cdo=u.get_default_object(self.bp.generated_class());self.bp.modify()
  for name,items in self.data.items():cdo.set_editor_property(name,items)
  # All geometry in this generator uses explicit blocking/query shapes. Native
  # gameplay actors own their interaction/overlap events and are untouched.
  for name,c in self.ts.items():
   if isinstance(c,u.PrimitiveComponent):
    c.modify();c.set_editor_property('generate_overlap_events',False)
   if isinstance(c,u.StaticMeshComponent):c.set_editor_property('can_ever_affect_navigation',False)
  for n in ('ChurchReserve','BellReserve'):self.ts[n].set_editor_property('box_extent',V(*layout.RESERVES[n]))
  for n in ('GrassTufts','GrassLeaves'):configure_grass_visibility(self.ts[n])
  # Scoped mesh copies keep imported/shared collision and other biomes intact.
  for name in ('YardHeadstones','YardMarkers','GraveyardJunctionSigns','GraveyardJunctionSignsLeft'):
   source=self.ts[name].static_mesh;path=ASSET+'/Collision/SM_'+name+'_Simple'
   asset=u.load_asset(path) if lib.does_asset_exist(path) else lib.duplicate_asset(source.get_path_name().split('.')[0],path)
   body=asset.get_editor_property('body_setup');agg=body.get_editor_property('agg_geom')
   if len(agg.get_editor_property('box_elems'))!=1 or body.get_editor_property('collision_trace_flag')!=u.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX:
    edit=u.get_editor_subsystem(u.StaticMeshEditorSubsystem);edit.remove_collisions(asset);edit.add_simple_collisions(asset,u.ScriptingCollisionShapeType.BOX)
    body.set_editor_property('collision_trace_flag',u.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
    assert lib.save_loaded_asset(asset)
   self.ts[name].set_editor_property('static_mesh',asset);self.ts[name].set_collision_profile_name('BlockAll')
  # Do not let a restored serialized preview override the collision templates.
  assert B.compile_blueprint(self.bp)
  a=placed(self.bp)
  current={c.get_name():c for c in a.get_components_by_class(u.StaticMeshComponent)}
  updated=templates(self.bp)
  for name in ('YardHeadstones','YardMarkers','GraveyardJunctionSigns','GraveyardJunctionSignsLeft'):
   current[name].set_static_mesh(updated[name].static_mesh)
   current[name].set_collision_profile_name('BlockAll')
  for c in a.get_components_by_class(u.PrimitiveComponent):
   if c.get_editor_property('generate_overlap_events'):c.set_editor_property('generate_overlap_events',False)
  for n in ('GrassTufts','GrassLeaves'):configure_grass_visibility(next(c for c in a.get_components_by_class(u.InstancedStaticMeshComponent) if c.get_name()==n))
  a.call_method('RegenerateTerrain')
  for n,value in self.controls.items():a.set_editor_property(n,value)
  a.call_method('RegenerateTerrain')
  assert {n:a.get_editor_property(n) for n in self.controls}==self.controls
  assert lib.save_loaded_asset(self.bp)
  if save_map:assert levels.save_current_level()
  self.status('complete')

def start(existing=None):
 global job,handle
 job=existing or Job();job.status('starting')
 busy=False
 def tick(_):
  nonlocal busy
  if busy:return
  busy=True
  try:
   if job.i<8:job.one()
   else:
    job.finish();u.unregister_slate_post_tick_callback(handle)
  except Exception:
   job.status('failed',error=traceback.format_exc());u.unregister_slate_post_tick_callback(handle);u.log_error(traceback.format_exc())
  finally:busy=False
 handle=u.register_slate_post_tick_callback(tick)

def ensure_context():
 """Read saved data for validation in a fresh editor Python session."""
 global job
 if 'job' in globals():return job
 from types import SimpleNamespace
 bp=u.load_asset(BP);cdo=u.get_default_object(bp.generated_class())
 job=SimpleNamespace(bp=bp,data={n:list(cdo.get_editor_property(n)) for n in DATA_NAMES},fields=[Heightfield(i,layout.route_variant(i),vars(layout)) for i in range(8)])
 return job

