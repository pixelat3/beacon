#!/usr/bin/env python3
"""Generate resources/beacon.ico (7 sizes: 16..256) and /workspace/beacon-icon-preview.png."""
import math
import struct
from io import BytesIO
from PIL import Image

SIZES = [16, 24, 32, 48, 64, 128, 256]

def smoothstep(edge0, edge1, x):
    t = max(0.0, min(1.0, (x - edge0) / (edge1 - edge0)))
    return t * t * (3.0 - 2.0 * t)

def sd_rounded_box(px, py, bx, by, r):
    qx = abs(px) - bx + r
    qy = abs(py) - by + r
    return math.hypot(max(qx, 0.0), max(qy, 0.0)) + min(max(qx, qy), 0.0) - r

def sd_arc(px, py, radius, half_angle_rad, half_thick):
    # Symmetric arc centered on +X axis (pass abs(px) for symmetric left+right arcs)
    ang = abs(math.atan2(py, px))
    if ang <= half_angle_rad:
        return abs(math.hypot(px, py) - radius) - half_thick
    # Distance to arc endpoint cap
    ex = radius * math.cos(half_angle_rad)
    ey = radius * math.sin(half_angle_rad)
    return math.hypot(px - ex, abs(py) - ey) - half_thick

def render_icon(target_size: int) -> Image.Image:
    # Supersample 2x at 256px (512px) or 4x for smaller sizes, analytical SDF gives subpixel AA
    S = max(256, target_size * 2)
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    px = img.load()

    half = S * 0.5
    box_half = S * 0.445
    corner_r = box_half * 0.46
    aa = 1.25

    # Gradient colors: Electric Cyan (#06B6D4) -> Sky (#0EA5E9) -> Deep Ocean (#0369A1)
    c_tl = (6.0, 182.0, 212.0)
    c_mid = (14.0, 165.0, 233.0)
    c_br = (3.0, 105.0, 161.0)

    dot_r = S * 0.090
    r_inner = S * 0.200
    t_inner = S * 0.035
    a_inner = math.radians(46.0)

    r_outer = S * 0.318
    t_outer = S * 0.033
    a_outer = math.radians(51.0)

    border_w = S * 0.014

    for y in range(S):
        dy = (y + 0.5) - half
        ty = max(0.0, min(1.0, (dy + box_half) / (2.0 * box_half)))
        for x in range(S):
            dx = (x + 0.5) - half
            d_box = sd_rounded_box(dx, dy, box_half, box_half, corner_r)
            alpha_box = 1.0 - smoothstep(-aa, aa, d_box)
            if alpha_box <= 0.001:
                continue

            tx = max(0.0, min(1.0, (dx + box_half) / (2.0 * box_half)))
            t = 0.55 * ty + 0.45 * tx
            if t < 0.5:
                u = t * 2.0
                r = c_tl[0] * (1 - u) + c_mid[0] * u
                g = c_tl[1] * (1 - u) + c_mid[1] * u
                b = c_tl[2] * (1 - u) + c_mid[2] * u
            else:
                u = (t - 0.5) * 2.0
                r = c_mid[0] * (1 - u) + c_br[0] * u
                g = c_mid[1] * (1 - u) + c_br[1] * u
                b = c_mid[2] * (1 - u) + c_br[2] * u

            # Subtle top-left glass specular sheen
            sheen = max(0.0, 1.0 - (ty * 2.3 + tx * 0.55))
            r = min(255.0, r + sheen * 44.0)
            g = min(255.0, g + sheen * 44.0)
            b = min(255.0, b + sheen * 38.0)

            # Crisp inner glass rim highlight
            if d_box > -border_w * 2.2:
                rim = (1.0 - smoothstep(0.0, border_w * 1.4, abs(d_box + border_w * 0.7))) * 0.28
                r = r * (1.0 - rim) + 255.0 * rim
                g = g * (1.0 - rim) + 255.0 * rim
                b = b * (1.0 - rim) + 255.0 * rim

            # Soft radial glow behind center dot
            dist_c = math.hypot(dx, dy)
            glow_r = S * 0.26
            if dist_c < glow_r:
                gl = ((1.0 - dist_c / glow_r) ** 2.2) * 0.24
                r = r * (1.0 - gl) + 255.0 * gl
                g = g * (1.0 - gl) + 255.0 * gl
                b = b * (1.0 - gl) + 255.0 * gl

            # White beacon glyph (center dot + inner & outer symmetric radar arcs)
            d_dot = dist_c - dot_r
            a_dot = 1.0 - smoothstep(-aa, aa, d_dot)

            ax = abs(dx)
            d_in = sd_arc(ax, dy, r_inner, a_inner, t_inner)
            a_in = (1.0 - smoothstep(-aa, aa, d_in)) * 0.96

            d_out = sd_arc(ax, dy, r_outer, a_outer, t_outer)
            a_out = (1.0 - smoothstep(-aa, aa, d_out)) * 0.86

            fg = max(a_dot, a_in, a_out)
            if fg > 0.0:
                r = r * (1.0 - fg) + 255.0 * fg
                g = g * (1.0 - fg) + 255.0 * fg
                b = b * (1.0 - fg) + 255.0 * fg

            px[x, y] = (int(r + 0.5), int(g + 0.5), int(b + 0.5), int(alpha_box * 255.0 + 0.5))

    return img.resize((target_size, target_size), Image.Resampling.LANCZOS)

def save_ico(images, out_path: str):
    png_blobs = []
    for im in images:
        buf = BytesIO()
        im.save(buf, format="PNG")
        png_blobs.append((im.width, im.height, buf.getvalue()))

    count = len(png_blobs)
    header = struct.pack("<HHH", 0, 1, count)
    offset = 6 + 16 * count
    entries = []
    for w, h, data in png_blobs:
        bw = 0 if w >= 256 else w
        bh = 0 if h >= 256 else h
        entries.append(struct.pack("<BBBBHHII", bw, bh, 0, 0, 1, 32, len(data), offset))
        offset += len(data)

    with open(out_path, "wb") as f:
        f.write(header)
        for e in entries:
            f.write(e)
        for _, _, data in png_blobs:
            f.write(data)

if __name__ == "__main__":
    imgs = [render_icon(s) for s in SIZES]
    save_ico(imgs, "/workspace/beacon/resources/beacon.ico")
    imgs[-1].save("/workspace/beacon-icon-preview.png", format="PNG")
    print("Regenerated clean SDF icon.")
