"""Generate continuous heightfields with protected routes and a sculpted churchyard."""
import math
import struct
import zlib

STEP = 160
BRANCH = (1, 2, 3, 1, 1, 3, 2, 3)


def smooth(t):
    t = min(1., max(0., t))
    return t*t*(3-2*t)


def noise(seed, x, y, size):
    def corner(i, j):
        n = (i*374761393+j*668265263+seed*1274126177) & 0xffffffff
        n = ((n ^ (n >> 13))*1274126177) & 0xffffffff
        return ((n ^ (n >> 16))/0xffffffff)*2-1
    x, y = x/size, y/size
    i, j = math.floor(x), math.floor(y)
    u, v = smooth(x-i), smooth(y-j)
    return ((1-u)*corner(i,j)+u*corner(i+1,j))*(1-v)+((1-u)*corner(i,j+1)+u*corner(i+1,j+1))*v


def save_png(path, values, width, height):
    def chunk(kind, data):
        return struct.pack('>I', len(data))+kind+data+struct.pack('>I', zlib.crc32(kind+data))
    rows = b''.join(b'\0'+struct.pack(f'>{width}H', *values[i:i+width]) for i in range(0, len(values), width))
    header = struct.pack('>IIBBBBB', width,height,16,0,0,0,0)
    path.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',header)+chunk(b'IDAT',zlib.compress(rows))+chunk(b'IEND',b''))


class Heightfield:
    def __init__(self, index, site, layout):
        self.index, self.site = index, site
        self.path = site['paths'][len(site['paths'])-site['spurs']]
        self.overlay = set(self.path)
        self.seed = 2207+index*313
        self.end, self.yard = site['ramp_end'], site['yard_y']
        self.start, self.run = site['ramp_start'], site['length']
        a,b,c,d = layout['bounds_xy'](site, trim=0)
        self.x0, self.y0 = a,c
        self.cols, self.rows = round((b-a)/STEP), round((d-c)/STEP)
        self.width = self.cols+1
        self.footprint = [(self.end+lo*320, self.yard+r*320-160,
                           self.end+(hi+1)*320, self.yard+r*320+160) for r,lo,hi in site['rows']]
        self.patch = (min(p[0] for p in self.footprint)-1440, min(p[1] for p in self.footprint)-1440,
                      max(p[2] for p in self.footprint)+1440, max(p[3] for p in self.footprint)+1440)
        self.patch = (min(self.patch[0], self.start-320), self.patch[1], self.patch[2], self.patch[3])
        self.patch = (max(a, self.patch[0]), max(c, self.patch[1]), min(b, self.patch[2]), min(d, self.patch[3]))
        # All selected geometry shares the same sample positions at the seam.
        self.patch = (a+math.floor((self.patch[0]-a)/STEP)*STEP, c+math.floor((self.patch[1]-c)/STEP)*STEP,
                      a+math.ceil((self.patch[2]-a)/STEP)*STEP, c+math.ceil((self.patch[3]-c)/STEP)*STEP)
        planar = layout['planar']
        exterior = [site['approach']]+[p for p in site['paths'][1:] if p != self.path
                                     and all(cell not in site['elevated'] for cell in p)]
        self.protected_edges = [(planar(a),planar(b)) for p in exterior for a,b in zip(p,p[1:])]
        branch = [planar(p) for p in self.path]
        self.branch_start, self.branch_end = branch[0], branch[-1]
        self.branch_edges = list(zip(branch,branch[1:]))
        self.center = branch[len(branch)//2]
        self.distance = layout['segment_distance']
        self.reserves = [p for i,p in enumerate(site['reserves']) if i not in (1,2,4)]
        self.base, self.terrace = [], []
        for j in range(self.rows+1):
            for i in range(self.cols+1):
                x,y = self.point(i,j)
                z,h = self.heights(x,y)
                # Quantize the generated source to a 16-bit, 24 m range.
                self.base.append(self.decode(self.encode(z)))
                self.terrace.append(h)
        # Set the shared patch boundary exactly to the zero grade.
        for j in range(self.rows+1):
            for i in range(self.cols+1):
                x,y = self.point(i,j)
                l,n,r,s = self.patch
                if l <= x <= r and n-.001 <= y <= s+.001:
                    self.base[j*self.width+i] = 0.

    @staticmethod
    def encode(z):
        return min(65535, max(0, round(32768+z*65535/2400)))

    @staticmethod
    def decode(p):
        return (p-32768)*2400/65535

    @staticmethod
    def box_distance(x,y,box):
        a,b,c,d = box
        return math.hypot(max(a-x,x-c,0), max(b-y,y-d,0))

    def point(self,i,j):
        return self.x0+i*STEP, self.y0+j*STEP

    def in_patch(self,x,y):
        a,b,c,d = self.patch
        return a <= x <= c and b <= y <= d

    def heights(self,x,y):
        p = x,y
        near = min(self.distance(p,a,b) for a,b in self.protected_edges)
        spur = min(self.distance(p,a,b) for a,b in self.branch_edges)
        reserve = min(math.dist(p,q) for q in self.reserves)
        reserve_blend = smooth((reserve-450)/850)
        protected = smooth((near-420)/1040)
        away_yard = smooth((self.box_distance(x,y,self.patch)-320)/1050)
        branch_blend = 1-smooth((spur-250)/1750)
        cx,cy = self.center
        local = math.exp(-((x-cx)/2150)**2-((y-cy)/2150)**2)
        endpoints = min(math.dist(p,self.branch_start),math.dist(p,self.branch_end))
        climb = (430+25*(self.index%4))*local*smooth((endpoints-470)/1850)
        landscape = (360*noise(self.seed,x,y,5200)+175*noise(self.seed+8,x,y,2700)
                     +42*noise(self.seed+21,x,y,1050))
        base = (landscape*(1-branch_blend)+climb*branch_blend)*protected*reserve_blend*away_yard
        if not self.in_patch(x,y):
            return base,0.
        bank = 1240
        edge = min(self.box_distance(x,y,r) for r in self.footprint)
        yard = (1-smooth(edge/bank))*protected*smooth((spur-420)/720)
        if edge == 0 and x >= self.end:
            yard = 1.
        # The east-facing ramp matches the retained path pieces exactly.
        if x < self.end:
            ramp = min(1., max(0., (x-self.start)/self.run))
            width = abs(y-self.yard)
            core = 1-smooth((width-210)/105)
            skirt = 1-smooth((width-320)/580)
            lane = core+(skirt-core)*protected*smooth((spur-420)/720)
            yard = yard*(1-lane)+ramp*lane
        return base,yard

    def triangle_plane(self, col, row, second, values):
        i = row*self.width+col
        a,b,c,d = values[i],values[i+1],values[i+self.width],values[i+self.width+1]
        return (a,d-c,c-a) if second else (a,b-a,d-b)

    def grade(self,x,y,rise):
        ix = min(self.cols-1, max(0,math.floor((x-self.x0)/STEP)))
        iy = min(self.rows-1, max(0,math.floor((y-self.y0)/STEP)))
        lx,ly = self.point(ix,iy)
        u,v = (x-lx)/STEP,(y-ly)/STEP
        a,b,c = self.triangle_plane(ix,iy,v>u,self.base)
        d,e,f = self.triangle_plane(ix,iy,v>u,self.terrace)
        return a+b*u+c*v+rise*(d+e*u+f*v)

    def mesh(self, terrace):
        vertices, uvs, colors, faces = [], [], [], []
        points = {}
        rise = self.site['tiers']*160
        def vertex(i,j):
            if (i,j) in points:
                return points[i,j]
            points[i,j] = len(vertices)
            x,y = self.point(i,j)
            k = j*self.width+i
            z = self.terrace[k]*160 if terrace else self.base[k]
            radius = 5
            dx = max(radius-i,i-(self.cols-radius),0)/radius
            dy = max(radius-j,j-(self.rows-radius),0)/radius
            if dx and dy:
                x += (1 if i<radius else -1)*dx*radius*STEP*(1-math.sqrt(1-dy*dy/2))
                y += (1 if j<radius else -1)*dy*radius*STEP*(1-math.sqrt(1-dx*dx/2))
            vertices.append((x,y,z))
            uvs.append((x/640,y/640))
            high = smooth((self.base[k]+rise*self.terrace[k]+300)/850)
            variation = noise(self.seed+7,x,y,1900)*.016 + noise(self.seed+1,x,y,500)*.008
            colors.append((.081+high*.048+variation,.129+high*.052+variation,.046+high*.009,1.))
            return points[i,j]
        for j in range(self.rows):
            for i in range(self.cols):
                x,y = self.point(i,j)
                if self.in_patch(x+STEP/2,y+STEP/2) != terrace:
                    continue
                a,b,c,d = vertex(i,j),vertex(i+1,j),vertex(i,j+1),vertex(i+1,j+1)
                faces.extend(((a,d,b),(a,c,d)))
        return vertices,uvs,colors,faces
