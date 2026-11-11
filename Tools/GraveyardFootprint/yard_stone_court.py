"""Plan a continuous stone court around the yard routes and landmarks."""
import math
import random

STEP = 160
STONE = tuple((f'YardStone{letter}',f'KayKit/graveyard/fbx/path_{letter}',None) for letter in 'ABCD')
PAVING = STONE + (('YardStoneBedding','/Engine/BasicShapes/Cube','Mortar'),)


class Court:
    def __init__(self, h, road, pads):
        self.x0,self.y0 = h.end,h.yard-160
        self.tiles = set()
        for l,b,r,t in h.footprint:
            for i in range(round((l-self.x0)/STEP),round((r-self.x0)/STEP)):
                for j in range(round((b-self.y0)/STEP),round((t-self.y0)/STEP)):
                    x,y = self.center(i,j)
                    on_road = road.distance(x,y)<STEP/math.sqrt(2)+3
                    edge = min(x-h.end,h.site['rim']-x)
                    court = edge>310 and abs(y-h.yard)<735
                    apron = any(abs(x-a)<w+STEP/2 and
                                (abs(y-b)<d+STEP/2 or
                                 edge>310 and min(b,h.yard)<y<max(b,h.yard))
                                for a,b,w,d in pads)
                    if on_road or court or apron:
                        self.tiles.add((i,j))
        assert self.tiles

    def center(self,i,j):
        return self.x0+(i+.5)*STEP,self.y0+(j+.5)*STEP

    def candidates(self,x,y,rx,ry):
        for i in range(math.floor((x-rx-self.x0)/STEP),math.floor((x+rx-self.x0)/STEP)+1):
            for j in range(math.floor((y-ry-self.y0)/STEP),math.floor((y+ry-self.y0)/STEP)+1):
                if (i,j) in self.tiles:
                    yield self.center(i,j)

    def overlaps_box(self,x,y,rx,ry):
        return any(self.candidates(x,y,rx,ry))

    def overlaps_circle(self,x,y,radius):
        return any(math.hypot(max(0.,abs(x-a)-STEP/2),max(0.,abs(y-b)-STEP/2))<=radius
                   for a,b in self.candidates(x,y,radius,radius))

    def emit(self,add,layout_index):
        rng = random.Random(11729+layout_index*3167)
        for i,j in sorted(self.tiles):
            x,y = self.center(i,j)
            kind = rng.choice((0,0,1,1,2,2,3))
            add(STONE[kind][0],x,y,3.9,(157,157,6.),90*rng.randrange(4))
        for j in sorted({j for _,j in self.tiles}):
            row = sorted(i for i,n in self.tiles if n==j)
            start = last = row[0]
            for i in (*row[1:],row[-1]+2):
                if i>last+1:
                    x,y = self.center((start+last)/2,j)
                    add('YardStoneBedding',x,y,-2.,((last-start+1)*STEP,STEP,6.))
                    start = i
                last = i
