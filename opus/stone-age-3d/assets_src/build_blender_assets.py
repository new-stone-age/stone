"""Build Solstice's eight glTF 2.0 assets from scratch in Blender 5.2.

blender -b --factory-startup -P assets_src/build_blender_assets.py [-- mammoth ...]
blender -b --factory-startup -P assets_src/build_blender_assets.py -- check

Coordinates passed to the modelling helpers are metres in game space (+Y up,
+Z forward). Blender works Z-up. Its glTF exporter performs the inverse rotation,
splits the UV seams, triangulates and computes MikkTSpace tangents. Only Blender
and its bundled Python, NumPy and mathutils are required.
"""
from pathlib import Path
import base64
import gzip
import json
import math
from math import cos, sin, pi, tau, sqrt, exp
import random
import struct
import sys
import zlib

import bpy
from mathutils import Vector
import numpy as np


ROOT = Path(__file__).resolve().parents[1]
DEST = ROOT / "assets"
TEMP = ROOT / "out" / "work"
DEST.mkdir(exist_ok=True)
TEMP.mkdir(parents=True, exist_ok=True)
rng = random.Random()
rand = rng.uniform
V = Vector


def clamp(x, lo=0., hi=1.):
    return min(hi, max(lo, x))


def lerp(a, b, f):
    return a + f * (b - a)


def tint(colour, f):
    return tuple(clamp(c*f) for c in colour)


def ramp(a, b, t):
    f = np.clip((t-a)/(b-a), 0., 1.)
    return f*f*(3.-2.*f)


def noise(x, y, fx, fy, seed):
    """Periodic bicubic-weighted value noise. Inputs needn't be a regular grid."""
    table = np.random.default_rng(seed).random((fy, fx)) - .5
    u, v = (x*fx) % fx, (y*fy) % fy
    i, j = np.floor(u).astype(int) % fx, np.floor(v).astype(int) % fy
    ii, jj = (i+1) % fx, (j+1) % fy
    a, b = ramp(0, 1, u-i), ramp(0, 1, v-j)
    return lerp(lerp(table[j, i], table[j, ii], a), lerp(table[jj, i], table[jj, ii], a), b)


def fbm(x, y, fx, fy, seed, octaves=5, decay=.54):
    return sum(noise(x, y, fx << i, fy << i, seed+i)*decay**i for i in range(octaves))


def png(pixels):
    """Lossless, deterministic RGB/RGBA scanlines. Choose a filter per row."""
    h, w, channels = pixels.shape
    def chunk(tag, data):
        return (struct.pack(">I", len(data)) + tag + data
                + struct.pack(">I", zlib.crc32(tag+data)))
    west = np.roll(pixels, 1, axis=1)
    west[:, 0] = 0
    up = np.roll(pixels, 1, axis=0)
    up[0] = 0
    preds = [pixels, pixels-west, pixels-up, pixels-((west.astype(np.uint16)+up)//2).astype(np.uint8)]
    rows = []
    for y in range(h):
        kind, data = min(enumerate(f[y] for f in preds), key=lambda item: np.abs(item[1].view(np.int8)).sum())
        rows.append(bytes([kind]) + data.tobytes())
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 6 if channels == 4 else 2, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr)
            + chunk(b"IDAT", zlib.compress(b"".join(rows), 9)) + chunk(b"IEND", b""))


def material_field(name, w, h):
    """Return sRGB pigment, microrelief in texels, roughness and coverage."""
    y, x = np.mgrid[:h, :w]
    u, v = (x+.5)/w, (y+.5)/h
    cloud = fbm(u, v, 5, 5, 21)
    grain = np.random.default_rng(11).normal(0, 1, (h, w))
    alpha = np.ones_like(u)
    if name in ("wool", "hair", "locks"):
        # Long and short guard hairs with a different curl for each tuft.
        warp = u + .037*fbm(u, v, 5, 3, 22) + .017*np.sin(11*v + 9*u)
        clump = fbm(warp, v, max(10, w//13), 5, 14, 3)
        strands = fbm(warp+.007*clump, v, w//3, 12, 18, 3)
        whiskers = noise(warp + .003*clump, v, w, 29, 34)
        height = 3.2*clump + .95*strands + .28*whiskers + .05*grain
        shade = .77+.22*cloud+.27*clump+.30*strands+.12*whiskers+.018*grain
        if name == "locks":
            # Slender overlapping strands break the silhouette of each
            # lock. Keep an opaque root to avoid holes as mip levels shrink.
            shaft = warp+.021*clump+.006*np.sin(14*v+warp*11)
            flyaway = noise(shaft, v, 117, 3, 16)
            width = (.505-.275*v**1.52)*(.99+.19*strands+.15*flyaway)
            alpha = ramp(.022,-.014,np.abs(shaft-.5)-width)
            taper = np.abs(shaft-.5)**1.42*1.02
            alpha *= ramp(.968,.827,v+taper+.25*strands+.165*flyaway+.045*whiskers)
            shade += .101*v+.103*flyaway
            height += .61*flyaway
        col = np.array([1., .92, .83]) * shade[..., None]
        rough = .77 + .18*cloud + .08*grain
    elif name in ("granite", "pebble"):
        # Fracture planes from a warped Voronoi field, with iron stains and lichen.
        xx = (u+.09*cloud)*5
        yy = (v+.075*fbm(u, v, 5, 8, 78)+.15*u)*6
        ix, iy = np.floor(xx), np.floor(yy)
        nearest = second = np.full_like(u, 100.)
        for a in (-1, 0, 1):
            for b in (-1, 0, 1):
                cx, cy = ix + a, iy + b
                jitter = np.sin(cx*34.13+cy*27.09)*457.17
                d = (xx-cx-(jitter % 1.))**2 + (yy-cy-((jitter*2.5) % 1.))**2
                second, nearest = np.minimum(second, np.maximum(nearest, d)), np.minimum(nearest, d)
        joint = (1.-ramp(.002, .055, second-nearest))*ramp(-.18, .19, cloud)
        stone = fbm(u, v+.046*cloud, 19, 31, 92, 5, .65)
        sediment = fbm(u, v+.06*cloud, 9, 80, 71, 3)
        height = 9*cloud + 2.4*stone + .98*sediment - 3.6*joint + .20*grain
        fissure = np.abs(np.sin((v+.052*cloud+.022*stone+.194*u)*21))
        veins = (1.-ramp(.01, .113, fissure)) * ramp(-.38,.10,stone)
        height -= 2.6*veins
        shade = .728+.228*cloud+.23*stone+.082*sediment-.46*joint-.23*veins+.058*grain
        col = np.array([.98, .97, .95]) * shade[..., None]
        lichen = ramp(.28, .54, fbm(u, v, 8, 9, 88, 5, .65) + grain*.06 + .25*joint)
        col = lerp(col, np.array([.404,.528,.237])*(.86+.28*stone)[..., None], lichen[..., None])
        rough = .74 + .25*stone + .1*joint
    elif name == "hide":
        # Pull lines from the lashings and a beaten grain across smoked leather.
        fold = fbm(u + cloud*.015, v, 58, 5, 193, 3)
        grain2 = fbm(u, v, 52, 54, 129, 4)
        height = .8*cloud + .82*grain2 + 2.1*fold + .17*grain
        shade = .83+.14*fold+.19*cloud+.078*grain2+.025*grain
        # Two bands of faded red ochre with a running tooth pattern.
        d = v+.01*cloud+.002*grain2
        teeth = np.abs((u*42.)%1.-.5)
        paint = np.maximum(1.-ramp(.029,.035,np.abs(d-.657)), 1.-ramp(.007,.012,np.abs(d-.568)))
        paint = np.maximum(paint, 1.-ramp(.006,.011,np.abs(d-.585-teeth*.095)))
        paint *= ramp(-.6,.03,grain2+.12*grain+.45)
        col = lerp(np.array([1.,.92,.84]), np.array([.72,.39,.30]), paint[...,None])*shade[...,None]
        rough = .69 + grain2*.18
    elif name == "spray":
        # Fan of dozens of lobes. Each bears two opposing sprays of needles.
        coverage = np.zeros_like(u)
        depth = np.zeros_like(u)
        shade = np.zeros_like(u)
        def stem(ax, ay, bx, by, width, colour):
            dx, dy = bx-ax, by-ay
            t = np.clip(((u-ax)*dx+(v-ay)*dy)/(dx*dx+dy*dy),0,1)
            dist = np.hypot(u-ax-t*dx, v-ay-t*dy)
            wt = ramp(width*1.35, width*.25, dist+width*t*.42)
            np.maximum(coverage, wt, out=coverage)
            np.maximum(depth, wt*colour, out=depth)
            np.maximum(shade, (colour+.11*t)*(wt>.04), out=shade)
        stem(.5,.005,.5,.99,.018,.64)
        for side in [-1,1]:
            for i in range(16):
                a = i/17.
                l = (.29+.13*sin(a*pi))*(1.-a*a)*rand(.7,1.)
                ax, ay = .5, .018+i*.052+rand(-.013,.013)
                bx, by = ax+side*l, min(.99,ay+rand(.10,.28))
                stem(ax,ay,bx,by,.012,.62)
                for k in range(1,33):
                    t = k/32.
                    nx, ny = lerp(ax,bx,t), lerp(ay,by,t)
                    s = .08*(1.-t*.56)*rand(.6,1.2)
                    stem(nx,ny,nx+side*s,ny+s*(1 if k%2 else -.67),.0065,rand(.65,1.))
        alpha = coverage
        height = depth*1.2
        col = np.array([.88,1.,.91])*np.where(shade>0,shade,.74)[...,None]
        rough = .8 + grain*.04
    elif name == "timber":
        veins = fbm(u + .035*cloud, v, 32, 3, 9, 4)
        height = 2.7*veins + .13*grain
        col = np.array([1.,.96,.89])*(.82+.29*veins+.04*grain)[...,None]
        rough = .77+.21*veins
    else:
        fine = fbm(u, v, 4, 18, 133, 4)
        amp = {"ivory":.15, "silk":.7, "char":.06, "skin":.38}[name]
        height = amp*(fine+.15*grain)
        col = np.array([1.,1.,1.])*(.95+amp*(.21*cloud+.07*fine+.032*grain))[...,None]
        rough = {"ivory":.35,"silk":.81,"char":.14,"skin":.61}[name]+fine*.1
    return col, height, np.clip(rough,.05,1.), alpha


def bake(name, w, h):
    """Bake tangent normals and horizon occlusion from the displaced surface."""
    colour, height, roughness, alpha = material_field(name, w, h)
    dz_dv, dz_du = np.gradient(height)
    # v increases down the encoded PNG. Tangents use glTF's UV convention.
    n = np.stack([-dz_du, -dz_dv, np.ones_like(height)], axis=-1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    horizon = np.zeros_like(height)
    for direction in [(1,0),(0,1),(-1,0),(0,-1),(1,1),(-1,1),(1,-1),(-1,-1)]:
        slope = np.zeros_like(height)
        for r in [1, 3, 6, 12, 25]:
            d = tuple(i*r for i in direction)
            raised = np.roll(height, d, axis=(0,1))-height
            slope = np.maximum(slope, raised/math.hypot(*d))
        horizon += np.arctan(slope)
    ao = np.clip(1.03 - horizon*.096, .32, 1.)
    return (np.dstack((colour, alpha)), n*.5+.5,
            np.stack([ao,roughness,np.zeros_like(ao)], axis=-1))


SLOTS = ["ivory","timber","pebble","silk","char","skin"]
def make_atlas(main, size):
    global charts
    charts = {}
    w, h = size
    base = np.ones((h,w,4))
    norm = np.full((h,w,3),.5)
    orm = np.zeros_like(norm)
    def place(name, left, top, right, bottom):
        pad = 4
        maps = bake(name, right-left-2*pad, bottom-top-2*pad)
        for dest, src in zip((base,norm,orm),maps):
            dest[top:bottom, left:right] = np.pad(src, ((pad,pad),(pad,pad),(0,0)), mode="edge")
        charts[name] = ((left+pad+.5)/w, (top+pad+.5)/h, (right-pad-.5)/w, (bottom-pad-.5)/h)
    y = h - h//5
    if main == "wool":
        place(main,0,0,w*3//4,y)
        place("locks",w*3//4,0,w,y)
    else:
        place(main,0,0,w,y)
    for k, name in enumerate(SLOTS):
        place(name, w*k//len(SLOTS),y,w*(k+1)//len(SLOTS),h)
    def encode(pic, levels):
        return png((np.round(np.clip(pic,0,1)*levels)*(255/levels)).round().astype(np.uint8))
    # Bake a second mip for file:// distribution. Both use the same charts
    # and the same surface samples. Thin needles need one extra level.
    maps = (base if main in ("wool","spray") else base[:,:,:3], norm, orm)
    def mip(pic):
        d = 2 if main == "spray" else 4
        return pic.reshape(h//d,d,w//d,d,-1).mean(axis=(1,3))
    return ([encode(pic,n) for pic,n in zip(maps,(63,63,31))],
            [encode(mip(pic),n) for pic,n in zip(maps,(31,31,15))])


# Colour swatches are in sRGB. Blender's COLOR_0 multiplier is linear.
BONE=(.97,.89,.73)
WOOD=(.46,.285,.135)
ROPE=(.81,.63,.38)
STONE=(.59,.575,.56)
OCHRE=(.66,.334,.176)
BLACK=(.086,.053,.032)
HAIR=(.265,.16,.105)
FLESH=(.79,.54,.365)
PELAGE=(.565,.375,.257)


def xyz(v):
    return (v[0],-v[2],v[1])


class Sculpt:
    """Parametric patches with explicit island seams and per-vertex skin regions."""
    def __init__(self):
        self.pos, self.faces, self.uv, self.col, self.part = [], [], [], [], []
        self.smooth_seams = []
        self.coarse = []

    def vert(self, p, u, v, tile, colour, part):
        a,b,c,d = charts[tile]
        self.uv.append((lerp(a,c,u),1-lerp(b,d,v)))
        self.pos.append(xyz(p))
        self.col.append(tuple(clamp(i)**2.2 for i in colour)+(1.,))
        self.part.append(float(part))
        return len(self.pos)-1

    def patch(self, nu, nv, surface, tile, colour, part=0, reverse=False, seam=False):
        """Sample a curved patch. Its default normal is dP/du cross dP/dv."""
        start = len(self.pos)
        for j in range(nv+1):
            v = j/nv
            for i in range(nu+1):
                u = i/nu
                p = surface(u,v)
                col = colour(u,v) if callable(colour) else colour
                coord = self.vert(p,u,v,tile,col,part)
                if i and j:
                    q = (coord-nu-2,coord-nu-1,coord,coord-1)
                    self.faces.append(q[::-1] if reverse else q)
            if seam:
                self.smooth_seams.append((start+j*(nu+1), start+j*(nu+1)+nu))

    def coarse_patch(self, start, nu, nv, cols, rows, reverse=False):
        """A coarser index set for the same UVs, tangents and positions.
        Include both ends of each row to retain the geometry at the seam.
        """
        def vertex(i,j):
            return start+round(j*nv/rows)*(nu+1)+round(i*nu/cols)
        for j in range(rows):
            for i in range(cols):
                a,b,c,d = vertex(i,j), vertex(i+1,j), vertex(i+1,j+1), vertex(i,j+1)
                self.coarse.extend((a,c,b,a,d,c) if reverse else (a,b,c,a,c,d))

    def egg(self, center, r, tile, colour, part=0, n=12, m=8, twist=0, sculpt=None):
        def surface(u,v):
            t = pi*(v*.998+.001)
            a = tau*u
            x,y,z = sin(a)*sin(t),cos(t),cos(a)*sin(t)
            if sculpt:
                x,y,z = sculpt(x,y,z)
            return V(center) + V((x*r[0],y*r[1]*cos(twist)-z*r[2]*sin(twist),
                                  z*r[2]*cos(twist)+y*r[1]*sin(twist)))
        self.patch(n,m,surface,tile,colour,part,True,True)

    def tube(self, path, radii, tile, colour, part=0, sides=7, steps=1, oval=1., ridges=0):
        """Parallel-transport a cross section down a subdivided Catmull-Rom spine."""
        controls = [V((*p,r)) for p,r in zip(path,radii)]
        rows = []
        for i in range(len(controls)-1):
            a,b,c,d = (controls[max(0,min(len(controls)-1,j))] for j in range(i-1,i+3))
            for k in range(steps):
                t = k/steps
                rows.append(b+.5*t*((c-a)+t*((2*a-5*b+4*c-d)+t*(3*(b-c)+d-a))))
        rows.append(controls[-1])
        basis = []
        axis = V((1,0,0))
        for i, p in enumerate(rows):
            tangent = (rows[min(len(rows)-1,i+1)].xyz-rows[max(i-1,0)].xyz).normalized()
            if abs(tangent.dot(axis))>.99:
                axis = V((0,1,0)) if abs(tangent.y)<.99 else V((0,0,1))
            axis = (axis-tangent*tangent.dot(axis)).normalized()
            basis.append((axis, tangent.cross(axis)))
        def surface(u,v):
            i = round(v*(len(rows)-1))
            axis, cross = basis[i]
            r = max(.0007,rows[i].w)*(1.+ridges*sin(v*tau*17))
            return rows[i].xyz+r*(cos(tau*u)*axis+sin(tau*u)*cross*oval)
        self.patch(sides,len(rows)-1,surface,tile,colour,part,False,True)

    def rod(self,a,b,ra,rb,tile,colour,part=0,sides=6):
        self.tube([a,b],[ra,rb],tile,colour,part,sides)

    def finish(self, name):
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(self.pos,[],self.faces)
        mesh.update()
        mesh.polygons.foreach_set("use_smooth",np.ones(len(mesh.polygons),dtype=bool))
        indices = np.empty(len(mesh.loops),dtype=np.int32)
        mesh.loops.foreach_get("vertex_index",indices)
        uv = mesh.uv_layers.new(name="Pigment")
        uv.uv.foreach_set("vector",np.array(self.uv,dtype=np.float32)[indices].ravel())
        colour = mesh.color_attributes.new(name="Tint",type="FLOAT_COLOR",domain="POINT")
        colour.data.foreach_set("color",np.array(self.col,dtype=np.float32).ravel())
        part = mesh.attributes.new(name="_PART",type="FLOAT",domain="POINT")
        part.data.foreach_set("value",np.array(self.part,dtype=np.float32))
        # The island edges remain split for UVs but share their shading normal.
        normals = [x.vector.copy() for x in mesh.vertex_normals]
        for a,b in self.smooth_seams:
            normals[a]=normals[b]=(normals[a]+normals[b]).normalized()
        mesh.normals_split_custom_set_from_vertices(normals)
        obj = bpy.data.objects.new(name,mesh)
        bpy.context.collection.objects.link(obj)
        bpy.context.view_layer.objects.active = obj
        obj.select_set(True)
        return obj


def mammoth(m):
    # Each station describes the continuous back, underbelly and barrel width.
    # Long shag at the withers, a short sloping rump and a pronounced neck saddle.
    stations = [
        (-1.79,1.84,1.55,.09),(-1.67,2.10,1.28,.42),(-1.42,2.39,1.12,.68),
        (-1.13,2.61,1.01,.84),(-.71,2.75,.93,.91),(-.29,2.99,.88,.96),
        (.15,3.23,.89,.99),(.51,3.34,.95,.95),(.76,3.32,1.04,.91),
        (1.00,3.18,1.16,.81),(1.22,2.99,1.43,.67),(1.42,2.79,1.62,.51),
        (1.52,2.62,1.98,.33),(1.61,2.44,2.26,.05)]
    def section(t):
        q = t*(len(stations)-1)
        i = min(int(q),len(stations)-2)
        a,b,c,d = (V(stations[max(0,min(j,len(stations)-1))]) for j in range(i-1,i+3))
        f = q-i
        return b+.5*f*((c-a)+f*((2*a-5*b+4*c-d)+f*(3*(b-c)+d-a)))
    def flank(side,u,v):
        z,top,bottom,r = section(u)
        a = pi*(v*.996+.002)
        rib = .011*sin(31*z+cos(a)*4) + .009*cos(61*z+3*a) + .005*sin(99*z-a*7)
        haunch = .084*exp(-((z+1.02)*3)**2 - ((a-1.9)*2)**2)
        shoulder = .105*exp(-((z-.68-.14*cos(a))*3.5)**2-((a-1.54)*1.6)**2)
        fold = -.066*exp(-((z-.33-.21*cos(a))*5.6)**2)
        x = (r*(1+rib)+haunch+shoulder+fold)*(sin(a)**.85)
        y = lerp(bottom,top,.5+.5*cos(a)) + .017*sin(36*z-2*a)*sin(pi*u)
        return V((x*side,y,z))
    def coat(u,v):
        return tint(PELAGE, (.76+.29*sin(u*pi))*(1.06-.6*v**2))
    for s in [-1,1]:
        m.patch(42,24,lambda u,v: flank(s,u,v),"wool",coat,reverse=s<0)
    # Hindquarters, wrists, pad, dark toenails and a heavy fringe at the knees.
    for s in [-1,1]:
        for front in [False,True]:
            part = (1 if front else 3)+(s==1)
            z = (.79 if front else -1.03) + (.05 if s==1 else -.05)
            x = s*(.554 if front else .505)
            path = [(x*.82,2.28,z-.08),(x,1.84,z),(x,1.46,z-.06),
                    (x,1.01,z+(.02 if front else .13)),(x,.73,z+(.05 if front else -.055)),
                    (x,.43,z-.015),(x,.21,z+.045),(x,.068,z+.071),(x,-.066,z+.075)]
            radii = [.31,.436,.422,.337,.27,.251,.274,.301,.279]
            m.tube(path,radii,"wool",lambda u,v:tint(PELAGE,.81-.29*v),part,16,3,1.08,.018)
            for toe in range(4):
                a = (toe-1.5)*.50
                m.egg((x+.25*sin(a),.085,z+.075+.275*cos(a)),(.075,.087,.054),"ivory",(.46,.37,.29),part,6,4)
            for j in range(13):
                a = j*tau/13
                length = rand(.18,.37)
                def kilt(u,v):
                    angle = a+(u-.5)*.92+.084*v
                    r = .363 + .038*sin(v*pi) - .053*v
                    return (x+sin(angle)*r,1.13-v*length,z+.016+cos(angle)*r)
                m.patch(2,2,kilt,"locks",tint(PELAGE,rand(.49,.76)),part,True)
    # Five overlapping layers of combed guard hair. Coverage is in the atlas.
    for s in [-1,1]:
        for row, (v0, count) in enumerate([(.14,25),(.31,29),(.44,34),(.56,37),(.645,34)]):
            for k in range(count):
                start = (k+rand(.12,.95))/count*.79+.075
                h = rand(.085,.18)
                root = v0+rand(-.06,.045)
                length = rand(.24,.62)
                lean = rand(-.14,.03)
                def guard(u,v):
                    t = start+(u-.5)*.059 + lean*v*.18
                    p = flank(s,t,min(.78,root+h*v))
                    p.x += s*(.048+.045*sin(v*pi)+.025*v+row*.007)
                    p.y -= length*v*v
                    p.z += lean*v*v
                    return p
                m.patch(2,3,guard,"locks",tint(coat(start,root),rand(.89,1.10)),reverse=s<0)
    # Tail with dark terminal tuft.
    m.tube([(0,1.99,-1.62),(-.06,1.55,-1.86),(.04,1.06,-1.91),(.19,.85,-1.84)],
           [.11,.066,.049,.024],"wool",HAIR,6,7,3)
    m.egg((.2,.78,-1.82),(.079,.168,.091),"wool",HAIR,6,7,5)
    # Domed cranium, deep cheeks, forehead rolls and lower jaw.
    def skull(x,y,z):
        return (x*(.88+.19*(1.-y*y)-.10*y),y+.092*z,z+.14*y-.08*x*x)
    m.egg((0,2.4,1.66),(.633,.99,.68),"wool",lambda u,v:tint(PELAGE,1.04-.33*v),0,32,23,sculpt=skull)
    m.egg((0,1.804,1.99),(.396,.302,.414),"wool",HAIR,0,16,10)
    for s in [-1,1]:
        m.egg((s*.368,2.036,1.925),(.31,.51,.42),"wool",tint(PELAGE,.755),0,16,11,.26)
        # Small woolly mammoth ears, unlike the broad sails of modern elephants.
        def ear(u,v):
            a = (u-.5)*pi
            return V((s*(.56+.243*sin(v*pi)**.6+.079*cos(a)+.04*sin(5*a)*v),
                      2.941-.987*v-.06*cos(a*4)*v*v,
                      1.38+.416*sin(a)*(sin(pi*v)**.5)+.158*v))
        m.patch(12,13,ear,"wool",lambda u,v:tint(PELAGE,.48+.25*(2*u-1)**2),reverse=s<0)
        m.tube([ear(.015,.05+.91*i/8) for i in range(9)], [.017,.032,.045,.041,.039,.031,.027,.022,.011],"wool",tint(PELAGE,.78),0,7,2)
        # Lid edges catch the rim light. Recessed black eyeballs carry a warm iris.
        eye = V((s*.535,2.392,2.045))
        m.egg(eye,(.113,.087,.11),"skin",(.245,.155,.104),0,14,9)
        pupil = eye+V((s*.073,.012,.068))
        m.egg(pupil,(.053,.044,.059),"char",(.11,.066,.041),0,12,8)
        m.egg(pupil+V((s*.032,.021,.052)),(.008,.008,.008),"char",(.96,.91,.8),0,6,4)
        m.tube([(s*.45,2.461,2.176),(s*.563,2.503,2.094),(s*.624,2.471,1.987),(s*.67,2.414,1.87)],
               [.027,.067,.064,.018],"wool",tint(PELAGE,.85),0,9,3)
        # Forelocks start inside the dome, comb forward and fall against the
        # bridge. Each strand follows two independently curved meridians.
        for k in range(25):
            angle = .007+(k+rand(.05,.95))*.045
            crown = rand(.26,.84)+angle*.316
            end = rand(1.29,1.592)+.126*cos(4.2*angle)
            drift = rand(-.086,.21)
            width = rand(.14,.285)
            colour = tint(PELAGE,rand(.79,1.04))
            def forelock(u,v):
                a = lerp(crown,end,v)
                b = angle+(u-.5)*width+v*v*drift
                x,y,z = skull(sin(b)*sin(a),cos(a),cos(b)*sin(a))
                r = .948+.184*sin(v*pi*.88)+.061*v
                return (s*x*.633*r,2.4+y*.99-.051*v*v,1.66+z*.68*r)
            m.patch(2,5,forelock,"locks",colour,reverse=s>0)
        # Curled tusks splay out, turn forward, then sweep inward nearly to the brow.
        points = [(.37,1.94,2.03),(.454,1.665,2.329),(.628,1.402,2.654),
                  (.865,1.251,3.052),(.996,1.285,3.442),(.946,1.469,3.763),
                  (.718,1.805,3.926),(.467,2.151,3.91),(.261,2.461,3.788)]
        m.tube([(s*x,y,z) for x,y,z in points],[.165,.159,.141,.122,.103,.083,.056,.033,.002],
               "ivory",lambda u,v:tint(BONE,.65+.35*clamp(v*3)),0,16,5)
        m.tube([(s*.362,1.96,2.),(s*.437,1.708,2.262),(s*.51,1.57,2.41)],
               [.218,.207,.172],"skin",(.444,.313,.211),0,16,3,1.,.032)
    # Mobile proboscis. The narrowing tip curls towards the animal's left.
    trunk = [(0,2.622,2.055),(0,2.365,2.289),(.005,2.033,2.471),(.006,1.708,2.50),
             (-.026,1.32,2.44),(-.066,.926,2.336),(-.146,.585,2.373),
             (-.254,.413,2.619),(-.346,.498,2.838),(-.375,.711,2.886),(-.361,.81,2.81)]
    m.tube(trunk,[.326,.321,.264,.213,.19,.172,.153,.13,.107,.095,.069],"skin",
           lambda u,v:tint((.414,.295,.228),.98-.22*v+.018*sin(v*240)),5,18,8,.94,.024)
    m.egg(trunk[-1],(.068,.045,.072),"char",BLACK,5,8,6)
    for i in range(25):
        t = rand(.04,.95)
        s = -1 if i%2 else 1
        m.rod((s*.21,2.24-t*.92,2.39),(s*.25,2.06-t*.85,2.47),
              .013,.001,"wool",HAIR,5,3)



def arch_block(m, center, radii, seed, tint_col, trim=False, tile="granite"):
    """Sarsen cut from six bevelled, subdivided faces. The same 3D displacement
    field is used on both sides of a seam for a watertight silhouette."""
    cx,cy,cz = center
    sx,sy,sz = radii
    bevel = min(.21, min(sx,sy,sz)*.38)
    def point(x,y,z):
        X,Y,Z = x*sx,y*sy,z*sz
        inner = V((clamp(X,bevel-sx,sx-bevel),clamp(Y,bevel-sy,sy-bevel),clamp(Z,bevel-sz,sz-bevel)))
        edge = V((X,Y,Z))-inner
        normal = edge.normalized()
        p = inner + normal*bevel
        # Joint worn by freeze/thaw, crustal flaking and broad planar spalls.
        noise = (.034*sin(3.1*p.x+seed+4.52*p.z)*cos(3.7*p.y+seed*.7)
                 + .015*cos(p.y*11.43+4.36*p.x)*sin(7.3*p.z+seed)
                 + .009*sin(p.x*17.3+21.5*p.z+p.y*9.26))
        crack = abs(sin(1.8*p.y-.49*p.x+seed*.93+.19*cos(p.x*6+seed)+.34*p.z))
        spall = clamp((abs(x)+abs(y)+abs(z)-1.93)*1.3)
        noise -= .09*clamp(1.-crack*6.)*(.25+.73*spall)
        noise -= spall*max(0,sin(p.y*5.3+p.z*4.2+seed)+cos(p.x*8.8)-.95)*.17
        p += normal*noise*(.48 if trim else 1.)
        p.x += .042*sin(seed+1.2*p.y) + .057*y*cos(3.7*seed)
        p.z += .038*cos(p.y*1.6+seed)
        p.y += .042*x*sin(seed*3.1)+.018*sin(p.x*2.46+seed)
        if sy>1:
            p.x *= 1.-.098*y
            p.z *= 1.-.088*y
        return V(center)+p
    def face(u,v,axis,side):
        uv = [2*u-1,1-2*v]
        if axis == 0: return point(side,uv[1],uv[0])
        if axis == 1: return point(uv[0],side,uv[1])
        return point(uv[0],uv[1],side)
    def pigment(u,v,axis,side):
        p = face(u,v,axis,side)
        worn = .91+.077*sin(2.33*p.z+seed+3*p.x+.3*p.y)+.07*cos(5*p.y+seed)
        if sy>1:
            worn *= .66+.34*clamp((p.y-.11)/1.32)
        c = tint(tint_col,worn)
        moss = clamp(.5+.52*sin(p.z*5.+p.x*3.3+seed)*cos(p.y*8.3)+.33*cos(11*p.x+p.y*9.))
        moss *= .8 if (p.y<1.13 or axis==1 and side==1) else .18
        return [lerp(a,b,moss) for a,b in zip(c,(.32,.41,.22))]
    res = [max(5,round(i*(4.7 if trim else 10))) for i in radii]
    for axis,axes in enumerate([(2,1),(0,2),(0,1)]):
        for side in [-1,1]:
            m.patch(res[axes[0]],res[axes[1]],lambda u,v:face(u,v,axis,side),
                    tile,lambda u,v:pigment(u,v,axis,side),reverse=(side==1)==(axis!=0))
    return lambda x,y: point(x/sx,y/sy,1)


def carving(m, face, x, y, radius, strokes=12):
    """Raised mineral edge around a dark, sunk spiral. Follow the carved plane."""
    def spiral(t):
        a = t*tau*2.29+.3
        r = radius*(.044+.93*t)
        return face(x+cos(a)*r, y+sin(a)*r)
    for depth,r,swatch,part in [(.012,.092,(.235,.157,.084),0),(.052,.036,(.97,.70,.31),10)]:
        m.tube([spiral(i/78)+V((0,0,depth)) for i in range(79)],[radius*r]*79,
               "ivory",swatch,part,5)
    for i in range(strokes):
        a = tau*i/strokes
        b = 1.24 if i%3 else 1.42
        p = face(x+radius*1.085*cos(a),y+radius*1.085*sin(a))
        q = face(x+radius*b*cos(a),y+radius*b*sin(a))
        m.rod(p+V((0,0,.024)),q+V((0,0,.024)),.031,.011,"ivory",(.925,.596,.26),10,5)


def trilithon(m):
    for side in [-1,1]:
        front = arch_block(m,(side*1.994,2.385,0),(.936,2.927,.829),
                           side*5.+3,(.694,.662,.598))
        carving(m,front,0,1.042,.471)
        # Vertical tally of lozenges and a tapering fissure under the sun sign.
        for i in range(3):
            h = .14-i*.59
            points = [front(x,h+y)+V((0,0,.024)) for x,y in
                      [(0,.22),(.163,0),(0,-.22),(-.163,0),(0,.22)]]
            m.tube(points,[.017]*5,"ivory",(.93,.658,.36),10,5)
        for j in range(3):
            front_step = arch_block(m,(side*(2.81-.15*j),.06+.126*j,1.14),
                                    (.67-.075*j,.28,.65-.08*j),3.3*j+side,STONE,True)
    top = arch_block(m,(0,5.942,0),(3.24,.739,1.024),.73,(.749,.693,.618))
    carving(m,top,0,.019,.469,18)
    for s in [-1,1]:
        for n in range(4):
            x = s*(1.06+n*.489)
            path = [top(x+.209*s*dx,dy)+V((0,0,.025)) for dx,dy in [(-1,-.13),(0,.088),(1,-.13)]]
            m.tube(path,[.019,.032,.02],"ivory",(.81,.494,.222),10,5)
        # A mortise and tenon at each end instead of a perfectly level cap.
        arch_block(m,(s*1.984,6.652,.045),(.455,.168,.415),13+s,STONE,True)


def monolith(m):
    face = arch_block(m,(0,1.883,0),(.829,2.565,.623),1.18,(.72,.695,.63))
    carving(m,face,0,.865,.43)
    for i in range(6):
        h = .081-.29*i
        w = .29-.025*i
        for s in [-1,1]:
            m.rod(face(.015*s,h)+V((0,0,.023)),face(w*s,h+.20)+V((0,0,.023)),
                  .028,.012,"ivory",(.964,.649,.26),10,5)
    m.rod(face(0,.13)+V((0,0,.032)),face(0,-1.43)+V((0,0,.032)),.035,.024,"ivory",(.92,.60,.24),10,6)


def rack(m,base,scale,tile="ivory",col=BONE):
    """Branching, asymmetric fallow antler pair."""
    for side in [-1,1]:
        def stem(coords, radii):
            pts = [V(base)+scale*V((side*x,y,z)) for x,y,z in coords]
            m.tube(pts,[scale*r for r in radii],tile,col,0,6,2)
        stem([(.081,0,0),(.171,.129,-.015),(.353,.231,-.109),(.51,.402,-.213),
              (.605,.637,-.257),(.63,.863,-.155)],[.052,.049,.04,.032,.022,.002])
        stem([(.20,.142,-.03),(.248,.31,.14),(.218,.425,.21)],[.036,.019,.001])
        stem([(.346,.23,-.10),(.367,.426,-.019),(.312,.558,.069)],[.034,.021,.001])
        stem([(.509,.406,-.219),(.572,.55,.03),(.655,.655,.105)],[.029,.016,.001])
        stem([(.588,.604,-.245),(.462,.75,-.314),(.391,.904,-.249)],[.022,.014,.001])


def lodge(m):
    # Slung hide panels. Narrower lash points at the smoke aperture stretch
    # the cloth, while the lower edge is weighted down with stones.
    def shell(a,v):
        r = .224+1.602*v+.68*sin(pi*v*.775)+.158*v*v
        r += .03*sin(29*a+3.3*v)+.017*cos(62*a-5.2*v)+.043*cos(13*a)
        r += .077*sin(8.6*a+.3*v)*v+.044*sin(19.6*a+33*v)*v**3
        y = 3.214-3.435*v-.109*sin(a*6+1.6)*v-.062*(sin(a*7))**2
        return V((r*sin(a),y,r*cos(a)))
    def angle(u,v):
        opening = .305*clamp((v-.39)*4.1)**.55
        return opening+u*(tau-2*opening)
    def cloth(u,v):
        return shell(angle(u,v),v)
    def panel(u,v):
        dye = .97+.089*sin(math.floor(u*13)*13.11)-.218*v**5
        return tint((.92,.697,.438),dye)
    m.patch(104,28,cloth,"hide",panel,7,True)
    # Real open entrance with two turned-back flaps, a recessed floor and a
    # smaller inner membrane catching the warmth of the fire inside.
    m.egg((0,.009,0),(2.33,.055,2.34),"silk",(.24,.147,.075),0,24,4)
    for s in [-1,1]:
        def flap(u,v):
            p = cloth(0 if s==1 else 1,.39+v*.61)
            p.x += s*u*(.14+v*.27)
            p.z += .041+.109*sin(u*pi)+.082*sin(v*7)
            p.y += u*.105
            return p
        m.patch(5,13,flap,"silk",(.62,.328,.182),7,reverse=s>0)
        for u in [0,1]:
            m.tube([flap(u,i/12) for i in range(13)],[.029]*13,"silk",ROPE,7,5)
        m.rod((s*.787,-.17,2.39),(s*.047,2.17,1.05),.073,.047,"timber",WOOD,0,8)
    m.tube([(0,.1,.55),(.024,.30,.59),(-.071,.47,.64),(.043,.76,.60)],
           [.188,.116,.093,.006],"silk",(1.,.59,.15),11,8,2)
    for i in range(13):
        a = i*tau/13+.31
        pole = [shell(a,1-j/9)+V((sin(a)*.054,0,cos(a)*.054)) for j in range(10)]
        pole.append(V((-.38*sin(a),rand(3.605,4.021),-.38*cos(a))))
        m.tube(pole,[.065-j*.0032 for j in range(11)],"timber",tint(WOOD,rand(.73,1.19)),0,7)
        # A rolled seam over the join and short cross-stitches every handspan.
        if i:
            def seam(v):
                p = cloth(i/13,v)
                return p + V((p.x*.012,.014,p.z*.012))
            m.tube([seam(.10+j*.05) for j in range(19)],[.018]*19,"silk",(.33,.153,.087),7,5)
            for k in range(12):
                v = .31+k*.054
                p = seam(v)
                q = V((p.z,0,-p.x)).normalized()*.051
                m.rod(p-q,seam(v+.017)+q,.012,.012,"silk",ROPE,7,4)
        m.egg(shell(a,.966),(.29,.262,.24),"pebble",tint(STONE,rand(.65,1.12)),0,8,5)
    # Lash the crown. Tooth pendants and a bleached stag skull over the door.
    for k in range(6):
        y = 3.28+.037*k
        r = .235-.021*k
        m.tube([(sin(a*.31416)*r,y+.012*sin(a),cos(a*.31416)*r) for a in range(21)],
               [.026]*21,"silk",ROPE,0,5)
    m.egg((0,2.267,1.125),(.226,.263,.138),"ivory",BONE,0,13,9,.315)
    m.tube([(0,2.29,1.143),(0,2.081,1.31),(0,1.896,1.397)],[.138,.097,.064],"ivory",BONE,0,9,3)
    for s in [-1,1]:
        m.egg((s*.134,2.245,1.252),(.071,.082,.017),"char",(.15,.115,.08),0,7,5)
        for k in range(4):
            p = V((s*(.28+k*.09),2.32-.044*k,1.18+.024*k))
            q = p+V((0,-rand(.19,.44),.05))
            m.rod(p,q,.009,.009,"silk",ROPE,0,4)
            m.rod(q,q+V((0,-.127,.033)),.032,.004,"ivory",BONE,0,5)
    rack(m,(0,2.405,1.105),1.11)



def boulder(m):
    """Glacial erratic and two flakes split from its weathered shoulder."""
    def split(x,y,z):
        face = min(1., .836/max(.001,abs(x-.24*y)), .89/max(.001,abs(z+.06*x)),
                   .856/max(.001,abs(y+.22*z-.135*x)))
        edge = .042*sin(x*8.12+y*6.9)*cos(z*5.1)+.036*sin(y*11.5+z*8.9)
        fault = .145*clamp(1-abs(z*1.07+x*.54+y*.29-.218)*10.)
        ripple = 1.+edge-fault+.019*sin(13.*x+.44*y)*sin(29.*z+y)
        return (x*face*ripple-.12*y,y*face*ripple-.121*z,z*face*ripple+.052*x)
    def patina(u,v):
        a = .97+.10*sin(27.*u+3.*v)-.37*v*v+.057*sin(53.*u-16.*v)
        return tint((.624,.596,.562),a)
    m.egg((0,.091,0),(1.011,.684,.773),"granite",patina,0,23,15,0,split)
    m.coarse_patch(0,23,15,8,6,True)
    m.egg((.54,.037,.426),(.477,.352,.284),"granite",patina,0,12,8,-.184,split)
    m.egg((-.671,.016,-.192),(.313,.212,.353),"granite",patina,0,9,6,.296,split)


def spruce(m):
    # A leaning trunk carrying irregular whorls. One card per lateral spray,
    # not one per tree. Lateral needles are cut out in the shadow pass too.
    m.tube([(0,-.42,0),(.02,.40,.035),(-.055,1.97,.02),(.024,4.02,-.038),
            (.012,5.26,.01),(0,6.38,0)],[.31,.159,.125,.08,.042,.006],"timber",WOOD,0,8,2)
    m.coarse_patch(0,8,10,4,4)
    for i in range(7):
        a = tau*i/7
        m.rod((0,.59,0),(.616*sin(a),-.146,.615*cos(a)),.106,.047,"timber",WOOD)
    for j in range(15):
        f = j/15
        y = 1.02+f*5.45
        for i in range(8 if j<10 else 6):
            a = (i/8)*tau+j*2.392+rand(-.18,.18)
            forward = V((sin(a),0,cos(a)))
            right = V((cos(a),0,-sin(a)))
            length = (.25+1.46*(1-f)**.88)*rand(.79,1.14)
            root = V((0,y+rand(-.19,.13),0))
            droop = (.67-f*.98)*rand(.42,1.13)
            def twig(t):
                return root+forward*(length*t)+V((0,-droop*t-.125*sin(pi*t),0))
            if j<11:
                m.rod(root,twig(.73),.033*(1-f)+.009,.008,"timber",WOOD,0,4)
            c = tint((.234,.404,.295),rand(.67,1.25)*(.79+.26*f))
            for k,side in enumerate([0,1,-1,1,-1]):
                t = [0,.17,.2,.51,.47][k]
                tip = twig(min(1.,t+(.59 if side else 1.)))
                tip += side*right*length*rand(.175,.359)
                tip.y -= abs(side)*rand(.09,.45)
                base = twig(t)
                spread = right*(.27+.24*length)+V((0,rand(-.28,.29),0))
                if side:
                    spread = right*(.156+.12*length)-forward*side*.29+V((0,rand(-.43,.41),0))
                def fan(u,v):
                    p = base.lerp(tip,v)+spread*((u-.5)*1.65)
                    p.y += .054*sin(v*pi)-.04*abs(u-.5)
                    return p
                start = len(m.pos)
                m.patch(1,2,fan,"spray",lambda u,v:tint(c,.76+.34*v),8)
                if k == 0 or k == 1+(i+j)%2:
                    m.coarse_patch(start,1,2,1,1)
    for i in range(5):
        a = tau*i/5
        m.coarse_patch(len(m.pos),1,1,1,1)
        m.patch(1,1,lambda u,v: ((u-.5)*.51*cos(a)+sin(a)*.19*v,5.73+v*.77,
                                  -(u-.5)*.51*sin(a)+cos(a)*.19*v),"spray",(.226,.425,.30),8)


def stag(m):
    coat=(.72,.437,.248)
    m.egg((0,1.084,-.044),(.341,.395,.793),"hair",lambda u,v:tint(coat,.82+.28*v),0,19,12,.042)
    m.egg((0,.976,-.336),(.296,.326,.434),"hair",(.784,.582,.36),0,14,10)
    m.tube([(0,1.131,.333),(0,1.34,.491),(0,1.572,.68),(0,1.752,.732)],
           [.317,.258,.171,.125],"hair",tint(coat,.68),0,14,4,.857)
    for j in range(8):
        x = rand(-.12,.12)
        m.rod((x,1.35,.71),(x*.72,rand(.89,1.1),.69),.052,.003,"hair",tint(HAIR,1.14),0,5)
    for s in [-1,1]:
        for front in [False,True]:
            part = (1 if front else 3)+(s==1)
            x = s*.196
            z = .407 if front else -.51
            m.egg((x,1.092,z),(.177,.321,.218),"hair",tint(coat,.91),part,10,8)
            path = [(x,1.235,z),(x,1.00,z+.014),(x,.783,z+(-.048 if front else .126)),
                    (x,.52,z+(.012 if front else -.132)),(x,.458,z+(.016 if front else -.13)),
                    (x,.18,z+.028),(x,.081,z+.028),(x,.041,z+.078)]
            m.tube(path,[.123,.155 if front else .17,.078 if front else .113,.052,.058,.033,.044,.04],
                   "hair",lambda u,v:tint(coat,1.05-.73*v),part,7,2)
            m.egg((x,.046,z+.095),(.067,.073,.106),"char",(.186,.155,.111),part,8,5)
    m.egg((0,1.197,-.799),(.08,.168,.104),"hair",BONE,6,9,6,.441)
    m.egg((0,1.736,.777),(.146,.171,.238),"hair",coat,0,15,9,.116)
    m.tube([(0,1.75,.802),(0,1.695,.948),(0,1.63,1.089)],
           [.132,.095,.071],"hair",tint(coat,.92),0,12,3)
    m.egg((0,1.624,1.099),(.09,.066,.084),"char",BLACK,0,10,7)
    for s in [-1,1]:
        m.egg((s*.121,1.766,.883),(.038,.035,.041),"char",BLACK,0,9,6)
        m.tube([(s*.089,1.784,.692),(s*.211,1.851,.647),(s*.33,1.963,.597)],
               [.039,.072,.004],"hair",tint(coat,.87),0,8,3,.48)
    rack(m,(0,1.852,.748),1.10)


def hunter(m):
    leather=(.514,.283,.136)
    dark=(.268,.177,.109)
    # Articulated boots, wrapped shin and trousers are separate skin regions.
    for s in [-1,1]:
        part = 1 if s<0 else 2
        x = s*.112
        m.egg((x,.065,.055),(.089,.089,.161),"silk",dark,part,9,6)
        m.tube([(x,.06,0),(x,.19,-.016),(x,.336,-.024),(x,.427,.015),
                (x,.523,.025),(x*.86,.76,.009),(x*.91,.944,-.004)],
               [.082,.078,.091,.071,.086,.113,.117],"silk",leather,part,9,2)
        m.tube([(x,.087,0),(x,.17,-.016),(x,.329,-.021),(x,.357,-.022)],
               [.096,.091,.102,.091],"hair",tint(HAIR,1.25),part,9,2)
        for a in [-1,1]:
            points = []
            for k in range(22):
                t = k/21
                points.append((x+.096*sin(a*tau*t*2),.121+.20*t,.1*cos(a*tau*t*2)-.018))
            m.tube(points,[.008]*22,"silk",ROPE,part,4)
    # Hem, tunic, belt and flint pouch.
    def hem(u,v):
        a = u*tau
        radius = .194+.115*v+.016*sin(9*a+.63*v)
        return (sin(a)*radius,1.056-.422*v-.041*sin(11*a)*v*v,cos(a)*.81*radius)
    m.patch(33,8,hem,"hair",lambda u,v:tint(OCHRE,.94-.211*v),9,True,True)
    m.tube([(0,.956,0),(0,1.105,0),(0,1.338,0),(0,1.434,0),(0,1.484,0)],
           [.221,.182,.262,.243,.104],"silk",(.637,.432,.228),9,16,2,.729)
    m.tube([(0,1.006,0),(0,1.08,0)],[.234,.222],"silk",dark,0,17,1,.804)
    m.egg((.195,.983,.082),(.09,.114,.079),"silk",leather,0,8,5)
    m.egg((-.033,1.044,.19),(.057,.043,.021),"ivory",BONE,0,7,5)
    # Hands wrap around the spear shaft, the free arm swings on a walk cycle.
    for s in [-1,1]:
        elbow = (s*.302,1.123,-.04 if s<0 else .042)
        hand = (s*.338,.898,.06) if s<0 else (s*.38,1.238,.359)
        joint = 3 if s<0 else 4
        m.tube([(s*.197,1.376,0),(s*.268,1.292,.012),elbow,
                V(elbow).lerp(V(hand),.4),hand],[.098,.10,.081,.081,.05],
               "hair",leather,joint,9,3)
        m.egg(hand,(.066,.077,.069),"skin",FLESH,joint,8,5)
        a = V(hand).lerp(V(elbow),.205)
        b = V(hand).lerp(V(elbow),.44)
        m.rod(a,b,.085,.088,"silk",OCHRE,joint,8)
    m.rod((.383,.075,.178),(.38,2.233,.514),.021,.017,"timber",WOOD,12,7)
    m.tube([(.38,2.081,.493),(.38,2.18,.504),(.38,2.431,.541)],
           [.034,.069,.001],"pebble",(.61,.662,.692),12,5,1,.463)
    for j in range(4):
        m.rod((.38,2.064+j*.023,.489),(.38,2.082+j*.023,.489),.037,.038,"silk",ROPE,12,7)
    # Heavy wolf mantle, fur tufts, mantle clasp and carved ivory tooth pectoral.
    m.egg((0,1.394,-.034),(.348,.164,.286),"hair",(.422,.297,.215),0,20,9)
    for i in range(38):
        a = i*tau/38
        p = (.302*sin(a),1.413,.226*cos(a)-.032)
        m.rod(p,(.34*sin(a+.064),rand(1.171,1.331),.276*cos(a+.064)-.05),
              .05,.001,"hair",tint((.545,.402,.309),rand(.72,1.27)),0,5)
    for i in range(9):
        x = (i-4)*.034
        y = 1.327+abs(x)*.39
        m.rod((x,y,.218),(x*.86,y-rand(.068,.12),.214),.019,.002,"ivory",BONE,0,6)
    # Head and face: brow, cheek plane, nose bridge, beard, frame of hair.
    m.egg((0,1.643,.023),(.123,.169,.137),"skin",FLESH,0,17,12)
    m.egg((0,1.701,-.029),(.14,.167,.157),"hair",HAIR,0,16,11)
    m.egg((0,1.559,.094),(.104,.108,.082),"hair",HAIR,0,13,8)
    m.egg((0,1.645,.156),(.024,.046,.029),"skin",FLESH,0,8,6)
    for s in [-1,1]:
        m.egg((s*.049,1.664,.146),(.025,.009,.015),"char",BLACK,0,7,5)
        m.rod((s*.024,1.677,.153),(s*.085,1.692,.129),.009,.014,"hair",HAIR,0,5)
        m.rod((s*.032,1.627,.159),(s*.10,1.637,.103),.011,.015,"silk",OCHRE,0,5)
        for j in range(4):
            x = s*(.11+rand(-.014,.014))
            z = .056-j*.048
            m.tube([(x,1.77,z),(x*1.12,1.602,z),(x*1.28,rand(1.342,1.496),z-.031)],
                   [.041,.033,.009],"hair",HAIR,0,6,2)
    m.tube([(0,1.715,.001),(0,1.768,-.01)],[.155,.154],"silk",OCHRE,0,16)
    m.egg((0,1.745,.148),(.037,.035,.011),"ivory",BONE,0,7,5)



def add_maps(data, textures, name, sculpt, compact=False):
    """Attach the lossless bakes to Blender's standard binary glTF document.

    Keep the three images embedded so an exported file is self-contained, also
    in tools outside Solstice. The two material lookups share one ORM texture.
    """
    size = struct.unpack_from("<I",data,12)[0]
    doc = json.loads(data[20:20+size])
    binary = bytearray(data[28+size:28+size+doc["buffers"][0]["byteLength"]])
    if sculpt.coarse:
        # A changed Blender exporter must never silently reindex our LOD.
        prim = doc["meshes"][0]["primitives"][0]
        pos = doc["accessors"][prim["attributes"]["POSITION"]]
        view = doc["bufferViews"][pos["bufferView"]]
        begin = view.get("byteOffset",0)+pos.get("byteOffset",0)
        points = np.frombuffer(binary,"<f4",3*pos["count"],begin).reshape(-1,3)
        expected = np.array([(x,z,-y) for x,y,z in sculpt.pos], dtype=np.float32)
        np.testing.assert_allclose(points,expected,atol=1e-5)
        del points
    if compact:
        # Keep a standard, independently readable GLB with its full index
        # stream. Round low mantissa bits so DEFLATE can share common bytes.
        for field, slot in doc["meshes"][0]["primitives"][0]["attributes"].items():
            accessor = doc["accessors"][slot]
            view = doc["bufferViews"][accessor["bufferView"]]
            n = accessor["count"]
            width = {"VEC4":4,"VEC3":3,"VEC2":2,"SCALAR":1}[accessor["type"]]
            assert "byteStride" not in view
            dtype = {5126:"<f4",5123:"<u2"}[accessor["componentType"]]
            offset = view.get("byteOffset",0)+accessor.get("byteOffset",0)
            stream = np.frombuffer(binary,dtype, n*width,offset).reshape(n,width)
            if field == "COLOR_0":
                stream[:] = np.rint(stream.astype(float)/257.)*257.
            elif field != "_PART":
                levels = 1024 if field == "POSITION" else 4096
                stream[:] = np.rint(stream*levels)/levels
            if "min" in accessor:
                accessor.update(min=stream.min(axis=0).tolist(),max=stream.max(axis=0).tolist())
            del stream
    def append(buf):
        binary.extend(bytes(-len(binary)%4))
        doc["bufferViews"].append({"buffer":0,"byteLength":len(buf),"byteOffset":len(binary)})
        binary.extend(buf)
        return len(doc["bufferViews"])-1
    if sculpt.coarse:
        view = append(np.array(sculpt.coarse,dtype="<u2").tobytes())
        doc["bufferViews"][view]["target"] = 34963
        prim["extras"] = {"solsticeLowIndices": len(doc["accessors"])}
        doc["accessors"].append({"bufferView":view,"componentType":5123,
                                 "count":len(sculpt.coarse),"type":"SCALAR"})
    doc["images"] = [{"name":name+" "+role,"mimeType":"image/png","bufferView":append(img)}
                     for role,img in zip(("pigment","normal","occlusion-roughness-metallic"),textures)]
    doc["samplers"] = [{"magFilter":9729,"minFilter":9987,"wrapS":33071,"wrapT":33071}]
    doc["textures"] = [{"source":i,"sampler":0} for i in range(3)]
    doc["materials"] = [{"name":name,"doubleSided":True,
                         "pbrMetallicRoughness":{"baseColorTexture":{"index":0},
                                                  "metallicRoughnessTexture":{"index":2}},
                         "normalTexture":{"index":1},"occlusionTexture":{"index":2}}]
    if name in ("mammoth","spruce"):
        doc["materials"][0].update(alphaMode="MASK",alphaCutoff=.38)
    prim = doc["meshes"][0]["primitives"][0]
    prim["material"] = 0
    assert {"POSITION","NORMAL","TEXCOORD_0","TANGENT","COLOR_0","_PART"} <= set(prim["attributes"]), prim
    doc["buffers"][0]["byteLength"] = len(binary)
    binary.extend(bytes(-len(binary)%4))
    manifest = json.dumps(doc,separators=(",",":")).encode()
    manifest += b" "*(-len(manifest)%4)
    return (struct.pack("<4sIII4s",b"glTF",2,28+len(manifest)+len(binary),len(manifest),b"JSON")
            + manifest + struct.pack("<I4s",len(binary),b"BIN\0") + binary)


def export(name, model, material, size):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    rng.seed(1019)
    textures, small = make_atlas(material,size)
    sculpt = Sculpt()
    model(sculpt)
    obj = sculpt.finish(name)
    temp = TEMP/(name+".glb")
    bpy.ops.export_scene.gltf(filepath=str(temp), export_format="GLB", use_selection=True,
                              export_animations=False, export_skins=False, export_morph=False,
                              export_normals=True, export_texcoords=True, export_tangents=True,
                              export_vertex_color="ACTIVE", export_attributes=True,
                              export_cameras=False, export_lights=False, export_yup=True)
    exported = temp.read_bytes()
    out = add_maps(exported,textures,name,sculpt)
    compact = add_maps(exported,small,name,sculpt,True)
    (DEST/(name+".glb")).write_bytes(out)
    print(f"{name:<12} {len(obj.data.vertices):6d} control vertices, {len(out):9d} bytes of which {sum(map(len,textures)):8d} PNG",flush=True)
    temp.unlink()
    return base64.b64encode(gzip.compress(compact,compresslevel=9,mtime=0)).decode("ascii")


def check_imports(collection):
    """Reopen the distributed files through Blender's own glTF importer."""
    total = 0
    for name, (_, _, size) in collection.items():
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.ops.import_scene.gltf(filepath=str(DEST/(name+".glb")))
        meshes = [obj.data for obj in bpy.context.scene.objects if obj.type == "MESH"]
        assert len(meshes) == 1, name
        mesh = meshes[0]
        assert mesh.uv_layers and "_PART" in mesh.attributes, name
        assert len(mesh.materials) == 1, name
        images = {node.image for node in mesh.materials[0].node_tree.nodes
                  if node.type == "TEX_IMAGE" and node.image}
        assert len(images) == 3 and all(tuple(image.size) == size for image in images), name
        mesh.calc_loop_triangles()
        assert len(mesh.loop_triangles), name
        total += len(mesh.loop_triangles)
        print("Imported",name,len(mesh.loop_triangles),"triangles,",len(images),"maps",size)
    print("Checked",len(collection),"models,",total,"triangles")


if __name__ == "__main__":
    collection = {
        "mammoth": (mammoth,"wool",(768,512)),
        "trilithon": (trilithon,"granite",(512,512)),
        "monolith": (monolith,"granite",(320,320)),
        "lodge": (lodge,"hide",(512,384)),
        "boulder": (boulder,"granite",(192,192)),
        "spruce": (spruce,"spray",(256,384)),
        "hunter": (hunter,"hair",(256,256)),
        "stag": (stag,"hair",(256,256)),
    }
    only = sys.argv[sys.argv.index("--")+1:] if "--" in sys.argv else []
    if only == ["check"]:
        check_imports(collection)
    else:
        unknown = set(only) - collection.keys()
        if unknown:
            raise ValueError("Unknown model names: "+", ".join(sorted(unknown)))
        path = ROOT/"web"/"models.js"
        prefix = "globalThis.solsticeOffline = "
        offline = {}
        if only and path.exists():
            # Partial builds preserve the other distributed models, even on a
            # clean checkout. Never rely on old intermediates from out/work.
            payload = path.read_text().partition(prefix)[2].strip().removesuffix(";")
            offline = json.loads(payload)
        for key in only or collection:
            offline[key] = export(key,*collection[key])

        # A plain script works from a double-clicked page, where fetch(file://...)
        # would be rejected. Keep each compressed GLB individually addressable.
        if collection.keys() <= offline.keys():
            ordered = {name:offline[name] for name in collection}
            path.write_text("// Generated by assets_src/build_blender_assets.py. Gzip-compressed glTF 2.0.\n"
                            +prefix+json.dumps(ordered,indent=1)+";\n")
            print("Offline GLB bundle",path.stat().st_size,"bytes")
        else:
            print("Build the complete collection to refresh web/models.js")
