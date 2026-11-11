"""Biome-independent forest placement and continuous walking corridors."""
import math
import random
from collections import defaultdict

VERGE = 365.
EDGE_STEP = 160.
FOREST_STEP = 390.
GROUPS = 9


def segments(polylines):
    return [(*a, b[0]-a[0], b[1]-a[1]) for line in polylines for a,b in zip(line,line[1:]) if a!=b]


def distance_sq(x,y,segment):
    a,b,dx,dy = segment
    t = min(1.,max(0.,((x-a)*dx+(y-b)*dy)/(dx*dx+dy*dy)))
    return (x-a-t*dx)**2+(y-b-t*dy)**2


class Corridor:
    """Union of road verges, connector paths and walkable areas, clipped to the terrain."""
    def __init__(self, bounds, routes, areas, half_width=VERGE, cap_max_x=True):
        self.bounds, self.areas, self.half_width = bounds,areas,half_width
        self.cap_max_x = cap_max_x
        self.edges = segments(routes)
        self.buckets = defaultdict(list)
        for edge in self.edges:
            x,y,dx,dy = edge
            for i in range(math.floor((min(x,x+dx)-1600)/1200),math.floor((max(x,x+dx)+1600)/1200)+1):
                for j in range(math.floor((min(y,y+dy)-1600)/1200),math.floor((max(y,y+dy)+1600)/1200)+1):
                    self.buckets[i,j].append(edge)

    def __call__(self,x,y):
        a,b,c,d = self.bounds
        room = min(x-a,y-c,d-y)-100
        if self.cap_max_x:
            room = min(room,b-x-100)
        nearby = self.buckets[math.floor(x/1200),math.floor(y/1200)]
        road = self.half_width-math.sqrt(min((distance_sq(x,y,e) for e in nearby),default=1600**2))
        allowed = road
        for left,bottom,right,top in self.areas:
            dx,dy = max(left-x,x-right,0.),max(bottom-y,y-top,0.)
            value = (-math.hypot(dx,dy) if dx or dy else min(x-left,right-x,y-bottom,top-y))
            allowed = max(allowed,value)
        return min(room,allowed)

    def contour(self):
        a,b,c,d = self.bounds
        nx,ny = math.ceil((b-a)/EDGE_STEP),math.ceil((d-c)/EDGE_STEP)
        def point(i,j):
            return a+i*EDGE_STEP,c+j*EDGE_STEP
        grid = [[self(*point(i,j)) for i in range(nx+1)] for j in range(ny+1)]
        runs = []
        for j in range(ny):
            for i in range(nx):
                vertices = (point(i,j),point(i+1,j),point(i+1,j+1),point(i,j+1))
                values = (grid[j][i],grid[j][i+1],grid[j+1][i+1],grid[j+1][i])
                hits = []
                for k in range(4):
                    n = (k+1)%4
                    u,v = values[k],values[n]
                    if (u>=0)==(v>=0):
                        continue
                    p,q = vertices[k],vertices[n]
                    t = u/(u-v)
                    hits.append((p[0]+(q[0]-p[0])*t,p[1]+(q[1]-p[1])*t))
                if len(hits)==2:
                    runs.append(tuple(hits))
                elif len(hits)==4:
                    x,y = point(i,j)
                    offset = int((self(x+EDGE_STEP/2,y+EDGE_STEP/2)>=0)==(values[0]>=0))
                    runs.extend((hits[k],hits[(k+1)%4]) for k in (offset,offset+2))
        return [(p,q) for p,q in runs if math.dist(p,q)>.5]


def layout(bounds, ground, corridor, seed, runs=None):
    """Return nine mesh-slot point lists. Ground supplies z and normal from a baked surface."""
    rng = random.Random(seed)
    a,b,c,d = bounds
    buckets = defaultdict(list)
    patches = []
    for x in range(int(a),int(b),2400):
        for y in range(int(c),int(d),2400):
            patches.append((x+rng.uniform(-500,800),y+rng.uniform(-500,800),rng.randrange(3)))
    output = [[] for _ in range(GROUPS)]

    def plant(x,y,edge):
        if not (a+235<x<b-235 and c+235<y<d-235):
            return
        space = corridor(x,y)
        if space > (-95 if edge else -170):
            return
        px,py = math.floor(x/400),math.floor(y/400)
        limit = 225 if edge else 295
        if any((x-p)**2+(y-q)**2<limit**2 for i in (-1,0,1) for j in (-1,0,1)
               for p,q in buckets[px+i,py+j]):
            return
        z,slope,weight = ground(x,y)
        if slope>38:
            return
        family = min(patches,key=lambda p:(x-p[0])**2+(y-p[1])**2)[2]
        roll = rng.random()
        kind = 6+rng.randrange(3) if space<-370 and roll<(.045 if edge else .065) else 2*family+rng.randrange(2)
        scale = rng.uniform(.84,1.19)
        output[kind].append((x,y,z,weight,rng.uniform(0,360),scale))
        buckets[px,py].append((x,y))
    runs = corridor.contour() if runs is None else runs
    # First populate the belt facing the player, then fill behind it.
    sequence = list(runs)
    rng.shuffle(sequence)
    for (x,y),(ex,ey) in sequence:
        dx,dy = ex-x,ey-y
        length = math.hypot(dx,dy)
        mx,my = (x+ex)/2,(y+ey)/2
        vx,vy = -dy/length,dx/length
        sign = 1 if corridor(mx+90*vx,my+90*vy)<0 else -1
        distance = rng.uniform(115,225)*sign
        plant(mx+vx*distance,my+vy*distance,True)
    for x in range(int(a+280),int(b-280),int(FOREST_STEP)):
        for y in range(int(c+280),int(d-280),int(FOREST_STEP)):
            plant(x+rng.uniform(-135,135),y+rng.uniform(-135,135),False)
    return output,runs
