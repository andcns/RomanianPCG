"""Conform the climbing branch's existing road pieces to the hill cell planes."""
import math

import unreal as u


def branch_tiles(site, hills):
    return set(site['paths'][hills[0]['branch']])


def clip(vertices, axis, limit, sign):
    result = []
    previous = vertices[-1]
    before = (previous[axis]-limit)*sign >= -1e-7
    for point in vertices:
        inside = (point[axis]-limit)*sign >= -1e-7
        if before != inside:
            t = (limit-previous[axis])/(point[axis]-previous[axis])
            result.append(tuple(a+(b-a)*t for a,b in zip(previous, point)))
        if inside:
            result.append(point)
        previous, before = point, inside
    return result


class RoadGeometry:
    def __init__(self, layout):
        self.layout = layout
        self.meshes = {}

    def source(self, name):
        if name not in self.meshes:
            filename = self.layout['ROAD_MESHES'][name][0]
            mesh = u.load_asset('/Game/RomanianPCG/Art/ThirdParty/Kenney_HexKit/'+filename)
            verts, indices, _, uvs, _ = u.ProceduralMeshLibrary.get_section_from_static_mesh(mesh, 0, 0)
            self.meshes[name] = ([(*p.to_tuple(), *uv.to_tuple()) for p,uv in zip(verts, uvs)], indices,
                                 mesh.get_material(0))
        return self.meshes[name]

    def warped(self, site, field, name, cell, turn):
        src, indices, _ = self.source(name)
        x, y = self.layout['planar'](cell)
        c, s = math.cos(turn*math.pi/3), math.sin(turn*math.pi/3)
        vertices = [(x+6.4*(c*a-s*b), y+6.4*(s*a+c*b), .3*z+.3, t, v) for a,b,z,t,v in src]
        shift = site['grid_shift']
        positions, uvs, faces = [], [], []
        for i in range(0, len(indices), 3):
            tri = [vertices[j] for j in indices[i:i+3]]
            ax, ay = min(p[0] for p in tri), min(p[1] for p in tri)
            bx, by = max(p[0] for p in tri), max(p[1] for p in tri)
            for col in range(math.floor((ax+160)/320), math.floor((bx+160)/320)+1):
                for row in range(math.floor((ay-shift+160)/320), math.floor((by-shift+160)/320)+1):
                    left, bottom = col*320-160, row*320+shift-160
                    polygon = tri
                    for axis, limit, sign in ((0, left, 1), (0, left+320, -1), (1, bottom, 1), (1, bottom+320, -1)):
                        polygon = clip(polygon, axis, limit, sign)
                        if len(polygon) < 3:
                            break
                    if len(polygon) < 3:
                        continue
                    axis, start, end = field.get((col, row), (0, 0., 0.))
                    for n in range(1, len(polygon)-1):
                        a,b,c = polygon[0],polygon[n],polygon[n+1]
                        area = (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])
                        if abs(area) < .002:
                            continue
                        first = len(positions)
                        for px,py,z,t,v in (a,b,c):
                            offset = px-left if axis == 0 else py-bottom
                            positions.append((px,py,z+start+(end-start)*offset/320))
                            uvs.append((t,v))
                        faces.append((first,first+1,first+2))
        return positions, uvs, faces
