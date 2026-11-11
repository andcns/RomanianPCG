"""Project the retained branch geometry onto triangles of the generated terrain."""
import math


def clip(points, measure):
    output = []
    a = points[-1]
    fa = measure(a)
    for b in points:
        fb = measure(b)
        if (fa >= -1e-7) != (fb >= -1e-7):
            t = fa/(fa-fb)
            output.append(tuple(p+(q-p)*t for p,q in zip(a,b)))
        if fb >= -1e-7:
            output.append(b)
        a,fa = b,fb
    return output


def drape(field, road, layout):
    vertices, uvs, faces, materials = [], [], [], set()
    for name, tiles in field.site['tiles'].items():
        for cell, turn, _ in tiles:
            if cell not in field.overlay:
                continue
            source, indices, material = road.source(name)
            materials.add(material)
            x,y = layout['planar'](cell)
            c,s = math.cos(turn*math.pi/3),math.sin(turn*math.pi/3)
            points = [(x+6.4*(c*a-s*b),y+6.4*(s*a+c*b),.3*z+2.,u,v) for a,b,z,u,v in source]
            for k in range(0,len(indices),3):
                tri = [points[q] for q in indices[k:k+3]]
                x0,x1 = (math.floor((fn(p[0] for p in tri)-field.x0)/160) for fn in (min,max))
                y0,y1 = (math.floor((fn(p[1] for p in tri)-field.y0)/160) for fn in (min,max))
                for j in range(y0,y1+1):
                    for i in range(x0,x1+1):
                        x,y = field.point(i,j)
                        poly = tri
                        for fn in (lambda p:p[0]-x,lambda p:x+160-p[0],lambda p:p[1]-y,lambda p:y+160-p[1]):
                            poly = clip(poly,fn)
                            if len(poly)<3:
                                break
                        if len(poly)<3:
                            continue
                        for sign in (-1,1):
                            half = clip(poly,lambda p:sign*(p[1]-y-p[0]+x))
                            for n in range(1,len(half)-1):
                                a,b,c = half[0],half[n],half[n+1]
                                area = (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])
                                if abs(area)<.002:
                                    continue
                                start = len(vertices)
                                for px,py,pz,u,v in (a,b,c):
                                    vertices.append((px,py,pz+field.grade(px,py,0.)))
                                    uvs.append((u,v))
                                faces.append((start,start+1,start+2))
    assert len(materials)==1 and faces
    return vertices,uvs,faces,materials.pop()
