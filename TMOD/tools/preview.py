#!/usr/bin/env python3
"""Vista previa host del mapa y del gravity gun de TMOD.

Lee los meshes reales desde map.c y gun.c mediante map_dump.c. Replica el
clipping y la projeccion de main.c; no forma parte del ELF de PS2.

Uso:
    python3 tools/preview.py > preview.svg
    python3 tools/preview.py --png preview.png   (requiere Pillow)
"""

import os
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
W, H = 640, 512
ASPECT = 1.33 * (H / W)             # graph_aspect_ratio(), TV 4:3
LEFT, RIGHT = -1.25 * ASPECT, 1.25 * ASPECT
BOTTOM, TOP = -0.90, 0.90
NEAR, FAR = 1.0, 4000.0
CAMERA = (0.0, 30.0, 500.0)         # camera_init(), mirando hacia -Z

PLANES = [
    (0, 0, 0, 1, -0.0001),          # w > 0
    (1, 0, 0, 1, 0),                # left
    (-1, 0, 0, 1, 0),               # right
    (0, 1, 0, 1, 0),                # bottom
    (0, -1, 0, 1, 0),               # top
    (0, 0, -1, 1, 0),               # near
    (0, 0, 1, 1, 0),                # far
]


def parse_dump(text):
    lines = text.splitlines()
    nv, nt = map(int, lines[0].split())
    vertices, colours = [], []
    for line in lines[1:1 + nv]:
        p = line.split()
        vertices.append(tuple(map(float, p[2:6])))
        colours.append(tuple(map(float, p[6:9])))
    indices = [int(line.split()[1]) for line in lines[1 + nv:]
               if line.startswith("I ")]
    triangles = [indices[i:i + 3] for i in range(0, len(indices), 3)]
    if len(triangles) != nt:
        raise RuntimeError("mesh dump incompleto")
    return vertices, colours, triangles


def load_meshes():
    """Compila las utilidades host y devuelve (mapa, arma)."""
    ps2dev = os.environ.get("PS2DEV", os.path.join(ROOT, "..", "ps2dev"))
    if not os.path.isdir(ps2dev):
        ps2dev = "/usr/local/ps2dev"
    includes = [
        os.path.join(ROOT, "src"),
        os.path.join(ps2dev, "ps2sdk", "ee", "include"),
        os.path.join(ps2dev, "ps2sdk", "common", "include"),
    ]
    with tempfile.TemporaryDirectory(prefix="tmod-preview-") as td:
        binary = os.path.join(td, "map_dump")
        cmd = ["gcc", "-w", "-std=gnu11", "-O0", "-D_EE"]
        cmd += ["-I" + p for p in includes]
        cmd += [os.path.join(ROOT, "tools", "map_dump.c"),
                os.path.join(ROOT, "src", "map.c"),
                os.path.join(ROOT, "src", "gun.c"), "-lm", "-o", binary]
        subprocess.run(cmd, check=True)
        map_mesh = parse_dump(subprocess.check_output([binary], text=True))
        gun_mesh = parse_dump(subprocess.check_output([binary, "gun"], text=True))
    return map_mesh, gun_mesh


def projection(near, far):
    m = [0.0] * 16
    m[0] = 2 * near / (RIGHT - LEFT)
    m[5] = 2 * near / (TOP - BOTTOM)
    m[10] = (far + near) / (far - near)
    m[11] = -1.0
    m[14] = 2 * far * near / (far - near)
    return m


def transform_world(v, m):
    # Camara inicial sin rotacion: world_view = translate(-camera).
    x = v[0] - CAMERA[0]
    y = v[1] - CAMERA[1]
    z = v[2] - CAMERA[2]
    return (m[0] * x, m[5] * y, m[10] * z + m[14], -z)


def transform_camera(v, m):
    # El arma ya esta expresada en espacio de camara.
    x, y, z = v[0], v[1], v[2]
    return (m[0] * x, m[5] * y, m[10] * z + m[14], -z)


def plane_value(p, plane):
    return (plane[0] * p[0] + plane[1] * p[1] + plane[2] * p[2]
            + plane[3] * p[3] + plane[4])


def clip(poly, plane):
    out = []
    for i, a in enumerate(poly):
        b = poly[(i + 1) % len(poly)]
        da, db = plane_value(a, plane), plane_value(b, plane)
        ina, inb = da >= 0, db >= 0
        if ina:
            out.append(a)
        if ina != inb:
            t = da / (da - db)
            out.append(tuple(a[k] + t * (b[k] - a[k]) for k in range(4)))
    return out


def project(p):
    w = p[3]
    return ((p[0] / w * 0.5 + 0.5) * W,
            (0.5 - p[1] / w * 0.5) * H)


def collect(mesh, camera_space=False):
    vertices, colours, triangles = mesh
    near, far = (NEAR, 20.0) if camera_space else (NEAR, FAR)
    m = projection(near, far)
    transform = transform_camera if camera_space else transform_world
    result = []
    for tri in triangles:
        poly = [transform(vertices[i], m) for i in tri]
        for plane in PLANES:
            poly = clip(poly, plane)
            if len(poly) < 3:
                break
        if len(poly) < 3:
            continue
        depth = sum(p[3] for p in poly) / len(poly)
        result.append((depth, [project(p) for p in poly], colours[tri[0]]))
    # Pintor: lejos -> cerca. La PS2 usa zbuffer; esto es solo preview.
    result.sort(key=lambda item: -item[0])
    return result


def rgb(colour):
    return tuple(max(0, min(255, round(c * 255))) for c in colour)


def hexcol(colour):
    return "#%02x%02x%02x" % rgb(colour)


def render_png(path, world_polygons, gun_polygons):
    from PIL import Image, ImageDraw
    image = Image.new("RGB", (W, H), (166, 196, 214))
    draw = ImageDraw.Draw(image)
    for polygons in (world_polygons, gun_polygons):
        for _, points, colour in polygons:
            draw.polygon(points, fill=rgb(colour))
    image.save(path)


def svg(world_polygons, gun_polygons):
    out = [
        '<?xml version="1.0" encoding="UTF-8"?>',
        '<svg xmlns="http://www.w3.org/2000/svg" width="640" height="512" viewBox="0 0 640 512">',
        '  <title>TMOD - TM Construct + Gravity Gun</title>',
        '  <rect width="640" height="512" fill="#a6c4d6"/>',
    ]
    for polygons in (world_polygons, gun_polygons):
        for _, points, colour in polygons:
            coords = " ".join("%.2f,%.2f" % p for p in points)
            out.append('  <polygon points="%s" fill="%s"/>' % (coords, hexcol(colour)))
    out.append('</svg>')
    return "\n".join(out)


def main():
    map_mesh, gun_mesh = load_meshes()
    world_polygons = collect(map_mesh)
    gun_polygons = collect(gun_mesh, camera_space=True)
    if "--png" in sys.argv:
        path = sys.argv[sys.argv.index("--png") + 1]
        render_png(path, world_polygons, gun_polygons)
        print("PNG guardado en %s" % path, file=sys.stderr)
    else:
        print(svg(world_polygons, gun_polygons))
    print("TMOD preview: mapa %d vertices/%d triangulos; arma %d vertices/%d triangulos"
          % (len(map_mesh[0]), len(map_mesh[2]), len(gun_mesh[0]), len(gun_mesh[2])),
          file=sys.stderr)


if __name__ == "__main__":
    main()
