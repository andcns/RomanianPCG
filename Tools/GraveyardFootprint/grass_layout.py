"""Deterministic grass patches in terrain-local centimetres."""
import math
import random
from collections import defaultdict

VERGE = 320
ROAD_CLEARANCE = 8
PROP_CLEARANCE = 7
BUCKET = 320


def cells(x0, y0, x1, y1, size):
    return ((i, j) for i in range(math.floor(x0/size), math.floor(x1/size)+1)
            for j in range(math.floor(y0/size), math.floor(y1/size)+1))


def segment_sq(x, y, ax, ay, dx, dy, length_sq):
    t = min(1., max(0., ((x-ax)*dx+(y-ay)*dy)/length_sq))
    return (x-ax-t*dx)**2+(y-ay-t*dy)**2


class RoadFootprint:
    def __init__(self, triangles):
        self.buckets = defaultdict(list)
        for points in triangles:
            (ax, ay), (bx, by), (cx, cy) = points
            if abs((bx-ax)*(cy-ay)-(by-ay)*(cx-ax)) < .01:
                continue
            edges = tuple((x,y,u-x,v-y,(u-x)**2+(v-y)**2)
                          for (x,y),(u,v) in zip(points,points[1:]+points[:1]))
            l, r = min(ax,bx,cx), max(ax,bx,cx)
            b, t = min(ay,by,cy), max(ay,by,cy)
            record = (l,b,r,t,edges)
            for key in cells(l-VERGE,b-VERGE,r+VERGE,t+VERGE,BUCKET):
                self.buckets[key].append(record)

    def distance(self, x, y):
        best = VERGE**2
        for l,b,r,t,edges in self.buckets.get((math.floor(x/BUCKET),math.floor(y/BUCKET)),()):
            if max(l-x,x-r,0)**2+max(b-y,y-t,0)**2 >= best:
                continue
            cross = [dx*(y-ay)-dy*(x-ax) for ax,ay,dx,dy,_ in edges]
            if min(cross) >= 0 or max(cross) <= 0:
                return 0.
            best = min(best, *(segment_sq(x,y,*edge) for edge in edges))
        return math.sqrt(best)


class Props:
    def __init__(self, circles, boxes, pad):
        self.buckets = defaultdict(list)
        for x,y,r in circles:
            for key in cells(x-r-pad,y-r-pad,x+r+pad,y+r+pad,BUCKET):
                self.buckets[key].append((x,y,r))
        for x,y,hx,hy,c,s in boxes:
            r = math.hypot(hx,hy)+pad
            for key in cells(x-r,y-r,x+r,y+r,BUCKET):
                self.buckets[key].append((x,y,hx,hy,c,s))

    def distance(self, x, y):
        best = math.inf
        for px,py,*shape in self.buckets.get((math.floor(x/BUCKET),math.floor(y/BUCKET)),()):
            dx,dy = x-px,y-py
            if len(shape)==1:
                d = math.hypot(dx,dy)-shape[0]
            else:
                hx,hy,c,s = shape
                d = math.hypot(max(0,abs(dx*c+dy*s)-hx),max(0,abs(dy*c-dx*s)-hy))
            best = min(best,d)
        return best


def plan(bounds, road, props, radii, grade, rise, seed, scale_at=None):
    rng = random.Random(seed)
    left,right,bottom,top = bounds
    phase_x,phase_y = rng.uniform(0,math.tau),rng.uniform(0,math.tau)
    points = [[] for _ in radii]
    neighbors = defaultdict(list)
    close_road, ambient = [], []
    separation = 42

    def place(x,y,verge=False):
        slot = int(rng.random() < .30)
        size = rng.uniform(.74,1.24)*(scale_at(x,y) if scale_at else 1.)
        radius = radii[slot]*size
        if not (left+radius < x < right-radius and bottom+radius < y < top-radius):
            return
        if min(x-left,right-x) < 800 and min(y-bottom,top-y) < 800:
            return  # The source terrain rounds its corners in XY.
        distance = road.distance(x,y)
        if distance < radius+ROAD_CLEARANCE or props.distance(x,y) < radius+PROP_CLEARANCE:
            return
        if verge:
            if distance >= VERGE:
                return
            # Layer short patches and long ribbons like the board's grass field.
            a,b = x/360+phase_x,y/460+phase_y
            patch = .55*math.sin(a)+.30*math.cos(b)+.15*math.sin(a*.8+b*1.6)
            weight = .40 + .46*patch + .43*(1-distance/VERGE)
            if rng.random() > weight:
                return
        else:
            if distance < VERGE:
                return
        key = math.floor(x/separation),math.floor(y/separation)
        if any((x-u)**2+(y-v)**2 < separation**2
               for i,j in cells(x-separation,y-separation,x+separation,y+separation,separation)
               for u,v in neighbors.get((i,j),())):
            return
        z = grade(x,y,0.)
        if math.hypot(grade(x+45,y,rise)-grade(x-45,y,rise),
                      grade(x,y+45,rise)-grade(x,y-45,rise))>100:
            return
        weight = (grade(x,y,160.)-z)/160.
        neighbors[key].append((x,y))
        points[slot].append((x,y,z,weight,rng.uniform(0,360),size))
        (close_road if verge else ambient).append(distance-radius)

    # Visit each grid cell once. The cell only seeds jittered candidates.
    candidates = set()
    step = 70
    for i,j in road.buckets:
        candidates.update(cells(i*BUCKET,j*BUCKET,(i+1)*BUCKET,(j+1)*BUCKET,step))
    for i,j in sorted(candidates):
        place((i+rng.random())*step,(j+rng.random())*step,verge=True)

    for i,j in cells(left,bottom,right,top,760):
        x,y = (i+rng.uniform(.12,.88))*760,(j+rng.uniform(.12,.88))*760
        long = rng.uniform(100,440)
        short = long*rng.uniform(.27,1.0)
        a = rng.uniform(0,math.tau)
        c,s = math.cos(a),math.sin(a)
        for _ in range(4+round(long*short/6100)):
            angle = rng.uniform(0,math.tau)
            r = math.sqrt(rng.random())
            u,v = long*r*math.cos(angle),short*r*math.sin(angle)
            place(x+c*u-s*v,y+s*u+c*v)
    for i,j in cells(left,bottom,right,top,380):
        if rng.random() < .45:
            place((i+rng.random())*380,(j+rng.random())*380)
    return points, dict(verge=len(close_road),ambient=len(ambient),nearest_road_cm=min(close_road),
                        verge_within_35cm=sum(d<=35 for d in close_road))
