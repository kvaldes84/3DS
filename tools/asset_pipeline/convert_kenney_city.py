#!/usr/bin/env python3
"""Convert selected CC0 Kenney GLB city models to vertex-colour C arrays.

This deliberately runs offline during the 3DS build. The target does not load
GLB, PNG, or PBR materials at runtime. The embedded atlas is sampled here and
baked into per-vertex RGBA values, leaving a compact PICA200-friendly mesh.
"""
import argparse
import json
import math
import struct
import zlib
from pathlib import Path


MODELS = (
    ("building_a", "kenney-city-kit-commercial/building-a.glb"),
    ("building_f", "kenney-city-kit-commercial/building-f.glb"),
    ("skyscraper_a", "kenney-city-kit-commercial/building-skyscraper-a.glb"),
    ("low_building_a", "kenney-city-kit-commercial/low-detail-building-a.glb"),
    ("low_building_f", "kenney-city-kit-commercial/low-detail-building-f.glb"),
    ("low_building_wide_a", "kenney-city-kit-commercial/low-detail-building-wide-a.glb"),
    ("street_light", "kenney-city-kit-roads/light-curved.glb"),
    ("traffic_light", "kenney-city-kit-roads/traffic-light.glb"),
    ("palm_tree", "kenney-nature-kit/tree-palm.glb"),
    ("speed_boat", "kenney-watercraft-kit/boat-speed-a.glb"),
)


def parse_glb(path):
    data = Path(path).read_bytes()
    if len(data) < 20 or data[:4] != b"glTF":
        raise ValueError(f"{path}: not a GLB file")
    version, total_length = struct.unpack_from("<II", data, 4)
    if version != 2 or total_length != len(data):
        raise ValueError(f"{path}: unsupported or truncated GLB")
    offset = 12
    document = None
    binary = None
    while offset + 8 <= len(data):
        length, chunk_type = struct.unpack_from("<II", data, offset)
        offset += 8
        chunk = data[offset:offset + length]
        offset += length
        if chunk_type == 0x4E4F534A:
            document = json.loads(chunk.decode("utf-8").rstrip(" \t\r\n\0"))
        elif chunk_type == 0x004E4942:
            binary = chunk
    if document is None or binary is None:
        raise ValueError(f"{path}: missing JSON or BIN chunk")
    return document, binary


def decode_png(data):
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("embedded GLB colormap is not PNG")
    offset = 8
    compressed = bytearray()
    palette = None
    transparency = None
    width = height = bit_depth = color_type = None
    while offset + 12 <= len(data):
        length = struct.unpack_from(">I", data, offset)[0]
        kind = data[offset + 4:offset + 8]
        payload = data[offset + 8:offset + 8 + length]
        offset += length + 12
        if kind == b"IHDR":
            width, height, bit_depth, color_type, compression, filtering, interlace = struct.unpack(
                ">IIBBBBB", payload)
            if bit_depth != 8 or color_type not in (2, 3, 6) or interlace != 0:
                raise ValueError("only non-interlaced 8-bit RGB/RGBA/palette PNGs are supported")
        elif kind == b"PLTE":
            palette = bytes(payload)
        elif kind == b"tRNS":
            transparency = bytes(payload)
        elif kind == b"IDAT":
            compressed.extend(payload)
        elif kind == b"IEND":
            break
    channels = 4 if color_type == 6 else (3 if color_type == 2 else 1)
    if color_type == 3 and (palette is None or len(palette) % 3):
        raise ValueError("indexed PNG is missing a valid PLTE palette")
    stride = width * channels
    raw = zlib.decompress(bytes(compressed))
    pixels = bytearray(height * stride)
    source = 0

    def paeth(a, b, c):
        p = a + b - c
        pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
        return a if pa <= pb and pa <= pc else (b if pb <= pc else c)

    for y in range(height):
        filt = raw[source]
        source += 1
        row_start = y * stride
        for x in range(stride):
            value = raw[source]
            source += 1
            left = pixels[row_start + x - channels] if x >= channels else 0
            up = pixels[row_start - stride + x] if y else 0
            upper_left = pixels[row_start - stride + x - channels] if y and x >= channels else 0
            if filt == 1:
                value = (value + left) & 255
            elif filt == 2:
                value = (value + up) & 255
            elif filt == 3:
                value = (value + ((left + up) >> 1)) & 255
            elif filt == 4:
                value = (value + paeth(left, up, upper_left)) & 255
            elif filt != 0:
                raise ValueError(f"unsupported PNG filter {filt}")
            pixels[row_start + x] = value
    if color_type == 3:
        rgba = bytearray(width * height * 4)
        for index, palette_index in enumerate(pixels):
            palette_offset = palette_index * 3
            if palette_offset + 2 >= len(palette):
                raise ValueError("indexed PNG references a missing palette entry")
            target = index * 4
            rgba[target] = palette[palette_offset]
            rgba[target + 1] = palette[palette_offset + 1]
            rgba[target + 2] = palette[palette_offset + 2]
            rgba[target + 3] = (transparency[palette_index]
                                if transparency is not None and palette_index < len(transparency)
                                else 255)
        return width, height, 4, rgba
    return width, height, channels, pixels


def read_accessor(document, binary, index):
    accessor = document["accessors"][index]
    view = document["bufferViews"][accessor["bufferView"]]
    components = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}[accessor["type"]]
    component_type = accessor["componentType"]
    formats = {5121: ("B", 1), 5123: ("H", 2), 5125: ("I", 4), 5126: ("f", 4)}
    fmt, component_size = formats[component_type]
    stride = view.get("byteStride", components * component_size)
    base = view.get("byteOffset", 0) + accessor.get("byteOffset", 0)
    result = []
    for item in range(accessor["count"]):
        start = base + item * stride
        values = struct.unpack_from("<" + fmt * components, binary, start)
        result.append(values)
    return result


def sample_texture(width, height, channels, pixels, uv):
    # glTF UVs are normalized; PNG rows are stored from the top.
    u = float(uv[0]) % 1.0
    v = float(uv[1]) % 1.0
    x = min(width - 1, int(u * width))
    y = min(height - 1, int((1.0 - v) * height))
    offset = (y * width + x) * channels
    values = pixels[offset:offset + channels]
    if channels == 3:
        values = (*values, 255)
    return tuple(value / 255.0 for value in values)


def convert_model(path):
    document, binary = parse_glb(path)
    output = []
    triangle_count = 0

    image_pixels = None
    if document.get("images"):
        image = document["images"][0]
        if "bufferView" in image:
            image_view = document["bufferViews"][image["bufferView"]]
            image_start = image_view.get("byteOffset", 0)
            image_data = binary[image_start:image_start + image_view["byteLength"]]
            image_pixels = decode_png(image_data)

    for mesh in document.get("meshes", []):
        for primitive in mesh.get("primitives", []):
            attributes = primitive["attributes"]
            positions = read_accessor(document, binary, attributes["POSITION"])
            uvs = (read_accessor(document, binary, attributes["TEXCOORD_0"])
                   if "TEXCOORD_0" in attributes else None)
            indices = read_accessor(document, binary, primitive["indices"])
            material = document.get("materials", [])[primitive.get("material", 0)]
            pbr = material.get("pbrMetallicRoughness", {})
            factor = pbr.get("baseColorFactor", [1.0, 1.0, 1.0, 1.0])
            texture = pbr.get("baseColorTexture")
            transform = {}
            if texture:
                transform = texture.get("extensions", {}).get("KHR_texture_transform", {})
            uv_scale = transform.get("scale", [1.0, 1.0])
            uv_offset = transform.get("offset", [0.0, 0.0])
            if len(indices) % 3:
                raise ValueError(f"{path}: index count is not triangle-aligned")

            for index_item in indices:
                vertex_index = int(index_item[0])
                position = positions[vertex_index]
                if texture and image_pixels is not None and uvs is not None:
                    uv = (uvs[vertex_index][0] * uv_scale[0] + uv_offset[0],
                          uvs[vertex_index][1] * uv_scale[1] + uv_offset[1])
                    color = sample_texture(*image_pixels, uv)
                    color = tuple(max(0.0, min(1.0, color[i] * factor[i]))
                                  for i in range(4))
                else:
                    color = tuple(max(0.0, min(1.0, float(v))) for v in factor)
                output.append((position[0], position[1], position[2], *color))
            triangle_count += len(indices) // 3

    if not output:
        raise ValueError(f"{path}: no triangle geometry was converted")
    return output, triangle_count


def write_header(output_path, asset_root):
    output = [
        "/* Generated from CC0 Kenney City Kit (Commercial) GLB source files. */",
        "#ifndef LONG_BEACH_CITY_ASSETS_H",
        "#define LONG_BEACH_CITY_ASSETS_H",
        "",
        "typedef struct { float x, y, z, r, g, b, a; } LongBeachAssetVertex;",
        ""
    ]
    report = []
    for symbol, filename in MODELS:
        path = Path(asset_root) / filename
        vertices, triangles = convert_model(path)
        output.append(f"static const LongBeachAssetVertex lb_asset_{symbol}[] = {{")
        for vertex in vertices:
            output.append("    {" + ", ".join(f"{value:.6f}f" for value in vertex) + "},")
        output.append("};")
        output.append(f"#define LB_ASSET_{symbol.upper()}_VERTEX_COUNT {len(vertices)}u")
        output.append("")
        report.append(f"{filename}: {triangles} triangles, {len(vertices)} baked vertices")
    output.append("#endif")
    Path(output_path).parent.mkdir(parents=True, exist_ok=True)
    Path(output_path).write_text("\n".join(output) + "\n", encoding="utf-8")
    print("\n".join(report))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--asset-root", required=True)
    parser.add_argument("--output", required=True)
    args = parser.parse_args()
    write_header(args.output, args.asset_root)


if __name__ == "__main__":
    main()
