# Blender Python: export a non-destructive UV inspection package for Ruth2.
# Run with:
# blender --background Ruth2v4Dev.blend --python export_ruth_uv.py -- --out ./ruth_uv_export --resolution 2048
#
# Select one or more mesh objects before running in Blender's Text Editor.
# This script does not modify geometry, UVs, materials, modifiers, weights or armatures.

import bpy
import sys
import os
import json
import math
import struct
import zlib
from collections import defaultdict

def args_after_dashes():
    argv = sys.argv
    if "--" not in argv:
        return "./ruth_uv_export", 2048
    args = argv[argv.index("--") + 1:]
    out_dir = "./ruth_uv_export"
    resolution = 2048
    i = 0
    while i < len(args):
        if args[i] == "--out" and i + 1 < len(args):
            out_dir = args[i + 1]; i += 2
        elif args[i] == "--resolution" and i + 1 < len(args):
            resolution = max(256, min(8192, int(args[i + 1]))); i += 2
        else:
            i += 1
    return out_dir, resolution

def png_write_rgb(path, width, height, pixels):
    # pixels is a flat bytearray in top-to-bottom RGB order.
    raw = bytearray()
    stride = width * 3
    for y in range(height):
        raw.append(0)
        raw.extend(pixels[y * stride:(y + 1) * stride])
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xffffffff)
    data = b"\x89PNG\r\n\x1a\n"
    data += chunk(b"IHDR", struct.pack(">2I5B", width, height, 8, 2, 0, 0, 0))
    data += chunk(b"IDAT", zlib.compress(bytes(raw), 6))
    data += chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(data)

def set_px(buf, w, h, x, y, color):
    if 0 <= x < w and 0 <= y < h:
        k = (y * w + x) * 3
        buf[k:k+3] = bytes(color)

def line(buf, w, h, x0, y0, x1, y1, color):
    dx = abs(x1 - x0); sx = 1 if x0 < x1 else -1
    dy = -abs(y1 - y0); sy = 1 if y0 < y1 else -1
    err = dx + dy
    while True:
        set_px(buf, w, h, x0, y0, color)
        if x0 == x1 and y0 == y1: break
        e2 = 2 * err
        if e2 >= dy: err += dy; x0 += sx
        if e2 <= dx: err += dx; y0 += sy

def uv_to_px(uv, res):
    # UV origin is bottom-left; PNG origin is top-left.
    return int(round(uv.x * (res - 1))), int(round((1.0 - uv.y) * (res - 1)))

def face_uv_edges(mesh, uv_layer, polygons):
    edges = defaultdict(list)
    for poly in polygons:
        loops = list(poly.loop_indices)
        for i, li in enumerate(loops):
            lj = loops[(i + 1) % len(loops)]
            a = uv_layer.data[li].uv
            b = uv_layer.data[lj].uv
            qa = (round(a.x, 6), round(a.y, 6))
            qb = (round(b.x, 6), round(b.y, 6))
            key = tuple(sorted((qa, qb)))
            edges[key].append(poly.index)
    return edges

def island_components(mesh, uv_layer, polygons):
    parent = {p.index: p.index for p in polygons}
    def find(x):
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x
    def union(a, b):
        ra, rb = find(a), find(b)
        if ra != rb: parent[rb] = ra
    for faces in face_uv_edges(mesh, uv_layer, polygons).values():
        if len(faces) > 1:
            for f in faces[1:]: union(faces[0], f)
    groups = defaultdict(list)
    for p in polygons: groups[find(p.index)].append(p.index)
    return list(groups.values())

def export_mesh(obj, out_dir, resolution, global_edges):
    mesh = obj.data
    if not mesh.uv_layers:
        return {"object": obj.name, "error": "Mesh has no UV layer"}
    uv_layer = mesh.uv_layers.active
    if uv_layer is None:
        return {"object": obj.name, "error": "No active UV layer"}

    # Material slots can intentionally reuse the same 0-1 UV coordinates while
    # sampling different images. Export each slot independently to avoid
    # drawing unrelated/overlapping texture layouts into one misleading atlas.
    groups = defaultdict(list)
    for poly in mesh.polygons:
        mat_index = poly.material_index
        if mat_index < len(mesh.materials) and mesh.materials[mat_index]:
            mat_name = mesh.materials[mat_index].name
        else:
            mat_name = "unassigned_%d" % mat_index
        groups[(mat_index, mat_name)].append(poly)

    material_reports = []
    for (mat_index, mat_name), polygons in sorted(groups.items(), key=lambda x: (x[0][0], x[0][1])):
        islands = island_components(mesh, uv_layer, polygons)
        island_rows = []
        for island_id, faces in enumerate(islands):
            coords = []
            area = 0.0
            for fi in faces:
                poly = mesh.polygons[fi]
                uv = [uv_layer.data[li].uv.copy() for li in poly.loop_indices]
                coords.extend(uv)
                for i, a in enumerate(uv):
                    b = uv[(i + 1) % len(uv)]
                    area += (a.x * b.y - b.x * a.y) * 0.5
            island_rows.append({
                "island_id": island_id,
                "face_count": len(faces),
                "uv_bounds": {
                    "min": [min(v.x for v in coords), min(v.y for v in coords)],
                    "max": [max(v.x for v in coords), max(v.y for v in coords)]
                },
                "absolute_uv_area": abs(area)
            })

        loop_indices = [li for poly in polygons for li in poly.loop_indices]
        out_of_bounds = sum(
            1 for li in loop_indices
            if uv_layer.data[li].uv.x < -1e-6 or uv_layer.data[li].uv.x > 1.000001
            or uv_layer.data[li].uv.y < -1e-6 or uv_layer.data[li].uv.y > 1.000001
        )
        edges = face_uv_edges(mesh, uv_layer, polygons)
        over_shared_edges = sum(1 for faces in edges.values() if len(faces) > 2)

        stem = bpy.path.clean_name(obj.name) + "_" + bpy.path.clean_name(mat_name)
        svg_path = os.path.join(out_dir, stem + "_uv.svg")
        png_path = os.path.join(out_dir, stem + "_uv.png")
        svg = ['<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="1024" viewBox="0 0 1024 1024">',
               '<rect width="1024" height="1024" fill="#f5f1ec"/>']
        buf = bytearray(bytes((245, 241, 236)) * resolution * resolution)
        for poly in polygons:
            ids = list(poly.loop_indices)
            for i, li in enumerate(ids):
                a = uv_layer.data[li].uv
                b = uv_layer.data[ids[(i + 1) % len(ids)]].uv
                x0, y0 = uv_to_px(a, resolution); x1, y1 = uv_to_px(b, resolution)
                line(buf, resolution, resolution, x0, y0, x1, y1, (63, 77, 91))
                sx0, sy0 = int(round(a.x * 1024)), int(round((1-a.y) * 1024))
                sx1, sy1 = int(round(b.x * 1024)), int(round((1-b.y) * 1024))
                svg.append('<line x1="%d" y1="%d" x2="%d" y2="%d" stroke="#3f4d5b" stroke-width="0.7"/>' % (sx0, sy0, sx1, sy1))
        svg.append('</svg>')
        with open(svg_path, "w", encoding="utf-8") as f: f.write("\n".join(svg))
        png_write_rgb(png_path, resolution, resolution, buf)

        material_reports.append({
            "material_index": mat_index,
            "material": mat_name,
            "face_count": len(polygons),
            "uv_loop_count": len(loop_indices),
            "uv_island_count": len(islands),
            "uv_out_of_bounds_loop_count": out_of_bounds,
            "uv_edges_shared_by_more_than_two_faces": over_shared_edges,
            "islands": island_rows,
            "files": {"png": os.path.basename(png_path), "svg": os.path.basename(svg_path)}
        })

    return {
        "object": obj.name,
        "mesh_vertices": len(mesh.vertices),
        "mesh_edges": len(mesh.edges),
        "mesh_polygons": len(mesh.polygons),
        "uv_layer": uv_layer.name,
        "material_group_count": len(material_reports),
        "materials": material_reports
    }

def main():
    out_dir, resolution = args_after_dashes()
    os.makedirs(out_dir, exist_ok=True)
    selected = [o for o in bpy.context.selected_objects if o.type == "MESH"]
    if not selected:
        selected = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    if not selected:
        raise RuntimeError("No mesh objects found. Select Ruth2 mesh objects and retry.")
    report = {
        "tool": "Ruth AI Skin UV Inspector",
        "version": "0.1.0",
        "blender_version": bpy.app.version_string,
        "uv_origin": "bottom-left",
        "resolution": resolution,
        "non_destructive": True,
        "objects": []
    }
    for obj in selected:
        report["objects"].append(export_mesh(obj, out_dir, resolution, None))
    with open(os.path.join(out_dir, "uv_report.json"), "w", encoding="utf-8") as f:
        json.dump(report, f, indent=2)
    template = {
        "schema_version": 1,
        "coordinate_space": "normalized_uv_0_to_1_bottom_left",
        "instructions": "Add reviewed polygon outlines for semantic regions. Coordinates are [u,v]. Do not infer body labels from island index.",
        "regions": [
            {"id": "face", "label": "Face", "object": "REPLACE_WITH_OBJECT_NAME", "polygons": []},
            {"id": "neck", "label": "Neck", "object": "REPLACE_WITH_OBJECT_NAME", "polygons": []},
            {"id": "torso_front", "label": "Torso front", "object": "REPLACE_WITH_OBJECT_NAME", "polygons": []},
            {"id": "torso_back", "label": "Torso back", "object": "REPLACE_WITH_OBJECT_NAME", "polygons": []},
            {"id": "left_arm", "label": "Left arm", "object": "REPLACE_WITH_OBJECT_NAME", "polygons": []},
            {"id": "right_arm", "label": "Right arm", "object": "REPLACE_WITH_OBJECT_NAME", "polygons": []},
            {"id": "left_hand", "label": "Left hand", "object": "REPLACE_WITH_OBJECT_NAME", "polygons": []},
            {"id": "right_hand", "label": "Right hand", "object": "REPLACE_WITH_OBJECT_NAME", "polygons": []},
            {"id": "left_leg", "label": "Left leg", "object": "REPLACE_WITH_OBJECT_NAME", "polygons": []},
            {"id": "right_leg", "label": "Right leg", "object": "REPLACE_WITH_OBJECT_NAME", "polygons": []},
            {"id": "left_foot", "label": "Left foot", "object": "REPLACE_WITH_OBJECT_NAME", "polygons": []},
            {"id": "right_foot", "label": "Right foot", "object": "REPLACE_WITH_OBJECT_NAME", "polygons": []}
        ]
    }
    with open(os.path.join(out_dir, "semantic_regions.template.json"), "w", encoding="utf-8") as f:
        json.dump(template, f, indent=2)
    print("Ruth AI Skin UV export complete:", os.path.abspath(out_dir))

if __name__ == "__main__":
    main()
