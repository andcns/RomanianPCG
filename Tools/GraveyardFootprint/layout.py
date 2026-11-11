"""Eight Graveyard layouts, with a 60% rear cemetery inside the original bounds.

Local +X leads from the forest to the cemetery. Existing layout yaw, map bounds,
terrace tiers, shape family, spur count and optional circuits are retained.
"""
import json,math
from pathlib import Path
from route_network import compile_network

TILE=320
HEX_Y=320*math.sqrt(3)
DIRECTIONS=((1,0),(0,1),(-1,1),(-1,0),(0,-1),(1,-1))
GATE_WIDTH=360
CRYPT_MIN_START_DISTANCE=6000  # cm, direct lower bound before any route detour
CRYPT_MIN_FOREST_DEPTH=4500  # cm away from the central forest approach
BELL_FENCE_SETBACK=500  # cm from tower centre to the rear/side fence
BASE=json.loads(Path(__file__).with_name('baseline_layouts.json').read_text())
SITES=tuple((s['shape'],s['spurs'],s['circuit']) for s in BASE)
ROAD_MESHES={'PathCaps':('path-end',8),'PathStraights':('path-straight',9),
 'PathCurves':('path-corner',40),'PathSharpCurves':('path-corner-sharp',24),
 'PathJunctionA':('path-intersectionA',56),'PathJunctionsSouth':('path-intersectionB',41),
 'PathJunctionsNorth':('path-intersectionC',11),'PathJunctionD':('path-intersectionD',43),
 'PathJunctionF':('path-intersectionF',42)}
RESERVES={'EntranceApproach':(135,145,125),'ChurchReserve':(1400,1000,155),
 'BellReserve':(260,260,155),'LoreReserve':(135,132,125),
 'ExitGateReserve':(135,145,125),'SecretReserve':(150,145,100)}

def planar(cell):
 q,r=cell
 return 160+640*q+320*r,HEX_Y*r
def move(cell,d):
 q,r=DIRECTIONS[d]
 return cell[0]+q,cell[1]+r
def add_run(start,dirs):
 out=[start]
 for d in dirs:out.append(move(out[-1],d))
 return out
def direction(a,b):return next(d for d in range(6) if move(a,d)==b)
def bounds_xy(site,trim=0):
 a,b,c,d=site['bounds'];s=site['grid_shift']
 return (a+trim)*320-160,(b-trim)*320+160,c*320+s-160,d*320+s+160
def segment_distance(p,a,b):
 dx,dy=b[0]-a[0],b[1]-a[1]
 t=min(1,max(0,((p[0]-a[0])*dx+(p[1]-a[1])*dy)/(dx*dx+dy*dy)))
 return math.dist(p,(a[0]+t*dx,a[1]+t*dy))

def fence_instances(rows,end,yard):
 cells={(x,y) for y,lo,hi in rows for x in range(lo,hi+1)}
 edges={}
 for x,y in sorted(cells):
  l,r,b,t=x*320,(x+1)*320,y*320-160,y*320+160
  for neighbor,a,c in (((x,y-1),(l,b),(r,b)),((x+1,y),(r,b),(r,t)),((x,y+1),(r,t),(l,t)),((x-1,y),(l,t),(l,b))):
   if neighbor not in cells:edges[a]=c
 start=min(edges);first=edges[start];corners=[];a=start
 while True:
  b=edges.pop(a);c=first if b==start else edges[b]
  if (b[0]-a[0])*(c[1]-b[1])!=(b[1]-a[1])*(c[0]-b[0]):corners.append(b)
  a=b
  if a==start:break
 assert not edges
 normals=[]
 for a,b in zip(corners,corners[1:]+corners[:1]):
  dx,dy=b[0]-a[0],b[1]-a[1];n=abs(dx)+abs(dy);normals.append((-dy/n,dx/n))
 outline=[(x+end+60*(normals[i-1][0]+normals[i][0]),y+yard+60*(normals[i-1][1]+normals[i][1])) for i,(x,y) in enumerate(corners)]
 panels=[];blockers=[];rear=end+(max(v[2] for v in rows)+1)*320-60
 for a,b in zip(outline,outline[1:]+outline[:1]):
  runs=[(a,b)]
  if a[0]==b[0]==end+60 and b[1]<yard<a[1]:runs=[(a,(a[0],yard+200)),((a[0],yard-200),b)]
  elif a[0]==b[0]==rear and a[1]<yard<b[1]:
   runs=[(a,(rear,yard-180)),((rear,yard+180),b)]
   blockers.append((rear,yard,110,90,3.68,.35,2.2))
  for (x,y),(ex,ey) in runs:
   dx,dy=ex-x,ey-y;n=math.hypot(dx,dy);yaw=math.degrees(math.atan2(dy,dx))
   blockers.append((x+dx/2,y+dy/2,105,yaw,(n+5)/100,.35,2.1))
   count=max(1,round(n/370))
   panels.extend((x+dx*(i+.5)/count,y+dy*(i+.5)/count,0,yaw,n/count/400,1,1) for i in range(count))
 return panels,blockers

def route_variant(index):
 old=BASE[index];site={k:old[k] for k in ('shape','bounds','yaw','tiers','grid_shift','spurs','circuit')}
 left,right,bottom,top=bounds_xy(site);r=round((bottom+top)/2/HEX_Y)
 yard_y=r*HEX_Y;yard_row=round((yard_y-site['grid_shift'])/320)
 # Retain the exact map envelope and round only the internal zoning boundary.
 first_row=site['bounds'][2]+2-yard_row;last_row=site['bounds'][3]-2-yard_row
 best=None
 for front in range(site['bounds'][0]+10,site['bounds'][1]-10):
  if (front-r)%2:continue
  depth=site['bounds'][1]-front+1
  rows=[]
  for row in range(first_row,last_row+1):
   unit=(row-first_row)/max(1,last_row-first_row)
   notch=max(3,round(depth*.13))
   lo=notch if (site['shape']=='L' and (unit>.65 if index<4 else unit<.35) or site['shape']=='T' and (unit<.23 or unit>.77)) else 0
   rows.append((row,lo,depth-1))
  ratio=sum(hi-lo+1 for _,lo,hi in rows)*320**2/((right-left)*(top-bottom))
  score=abs(ratio-.60)
  if best is None or score<best[0]:best=(score,front,rows,ratio)
 _,end_col,rows,ratio=best
 cells=4 if site['tiers']<=2 else 6
 first_col=end_col-cells;start=first_col*320-160;end=end_col*320-160
 q0=math.ceil((left+650-160-320*r)/640)
 qend=round((start-320-160-320*r)/640)
 n=qend-q0
 assert n>=3,(index,n)
 side=1 if index%2==0 else 5;other=5 if side==1 else 1
 # Eight seeded families keep different bends and branch/circuit combinations.
 turn=min(1+(index%3==0),n-2)
 steps=[0]*2+[side]*turn+[0]*(n-2-turn)+[other]*turn
 approach=add_run((q0,r),steps)
 assert abs(planar(approach[-1])[0]-(start-320))<.01
 entry=add_run(approach[-1],[0]*(cells//2+1))
 wing=add_run(entry[-1],[side,0,0,other] if site['circuit'] else [0]*4)
 rim=right
 tail=add_run(wing[-1],[0]*max(1,int((rim-320-planar(wing[-1])[0])//640)))
 main=approach+entry[1:]+wing[1:]+tail[1:]
 paths=[main];elevated=set(entry[1:]+wing+tail)
 if site['circuit']:
  second=add_run(entry[-1],[other,0,0,side]);assert second[-1]==wing[-1]
  paths.append(second);elevated.update(second)
 loop=None
 if index in (2,6):
  # Bypass of the first forest straight, with a genuine alternate route.
  a=approach[0];loop=add_run(a,[5,0,1]);assert loop[-1]==approach[2];paths.append(loop)
 occupied={p for path in paths for p in path}
 markers=[]
 for branch in range(site['spurs']):
  options=[]
  for j,p in enumerate(approach[1:-2],1):
   neighbors={q for path in paths for a,b in zip(path,path[1:]) for q in ((b,) if a==p else (a,) if b==p else ())}
   if len(neighbors)!=2:continue
   for d in (1,2,4,5):
    for length in range(3,25):
     count=length if length<13 else length-10
     ds=[d]*count if length<13 else [d if k%2==0 else ({1:2,2:1,4:5,5:4}[d]) for k in range(count)]
     path=add_run(p,ds)
     marker=tuple(b+(b-a)*.73 for a,b in zip(planar(path[-2]),planar(path[-1])))
     valid=all(left+600<planar(c)[0]<start-600 and bottom+650<planar(c)[1]<top-650 for c in path[1:])
     if not valid or any(c in occupied for c in path[1:]):continue
     if not(left+650<marker[0]<start-650 and bottom+700<marker[1]<top-700):continue
     if any(math.dist(marker,m)<1600 for m in markers):continue
     # The clue cannot land next to spawn. A deeper northward spur makes
     # the subsequent journey to the opposite cemetery corner meaningful.
     if branch==0:
      if math.dist(planar(main[0]),marker)<CRYPT_MIN_START_DISTANCE:continue
      if marker[1]-yard_y<CRYPT_MIN_FOREST_DEPTH:continue
      score=(abs(j*640+count*640-8000),-j,length>=13,(d+index)%6)
     else:
      score=(abs(j-(2+branch*2)),abs(count-(4+index%3)),length>=13,(d+index+branch*3)%6)
     options.append((score,path,marker))
  assert options,(index,'forest spur',branch)
  _,path,marker=min(options,key=lambda v:v[0]);paths.append(path);occupied.update(path);markers.append(marker)
 gate=(rim-60,yard_y)
 center_y=(bottom+top)/2
 church=(end+(rim-end)*.66,center_y+(top-bottom)*.21)
 fence_low=yard_y+min(row for row,lo,hi in rows)*320-160+60
 bell=(gate[0]-BELL_FENCE_SETBACK,fence_low+BELL_FENCE_SETBACK)
 crypt=markers[0];lore=markers[-1] if len(markers)>1 else (crypt[0]-420,crypt[1])
 reserves=[planar(main[0]),church,bell,lore,(gate[0]-240,gate[1]),crypt]
 assert math.dist((end,yard_y),bell)>6500,(index,'bell too close to yard entrance')
 assert math.dist(bell,gate)>4500,(index,'bell too close to exit')
 masks,tiles=compile_network(paths,ROAD_MESHES,direction,overrides={main[-1]:('PathStraights',0,9)})
 panels,blockers=fence_instances(rows,end,yard_y)
 blockers.append((rim+17.5,(bottom+top)/2,0,90,(top-bottom)/100,.35,40))
 return dict(site,rows=rows,yard_y=yard_y,yard_row=yard_row,first_col=first_col,ramp_cells=cells,
  ramp_start=start,ramp_end=end,length=cells*320,main=main,approach=approach,elevated=elevated,
  paths=paths,loop=loop,masks=masks,tiles=tiles,reserves=reserves,fence=(panels,blockers),gate=gate,rim=rim,
  cemetery_fraction=ratio,crypt=crypt)

if __name__=='__main__':
 for i in range(8):
  s=route_variant(i);print(i,s['shape'],round(s['cemetery_fraction'],4),'paths',len(s['paths']),'cells',len(s['masks']))

