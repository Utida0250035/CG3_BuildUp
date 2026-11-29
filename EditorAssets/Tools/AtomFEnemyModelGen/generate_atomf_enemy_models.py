#!/usr/bin/env python3
"""atomF の雑魚（行動の組み合わせ別）とボスの表示モデルを生成する開発用ツール。

使い方（リポジトリのどこからでも実行できる。標準ライブラリのみ）:
    python EditorAssets/Tools/AtomFEnemyModelGen/generate_atomf_enemy_models.py

行うこと:
  1. Project/Assets/atomF/parameters.json の enemy.variants から行動の組み合わせを読み、
     組み合わせごとに Project/Assets/Objects/<モデル名>/ へ obj・mtl・shadeRamp.png を出力する。
  2. 各 variant の modelName と color（赤系統）を同じ json へ書き戻す。
     行の書式は保つ。種類を足したり行動を変えたりしたら、再実行すれば揃う。
  3. ボス用の atomFBoss モデルを出力する（boss.modelName / boss.color は json 側で指定）。

形の座標系はエンジン基準（+Z が正面、+Y が上、水平半径 1.0 が当たり判定の半径）。
obj へは ModelStorage の読み込み規則（Z 反転・巻き順反転）に合わせて書き出す。
陰影はライティングを使わず shadeRamp.png の U に焼き込む。敵は向きを変えるので、
U は法線の上向き成分と面の並び順で決め、光の方角は使わない（ヨー回転しても陰影が破綻しない）。
"""
# cspell:ignore IIBBBBB IHDR IDAT IEND mtllib

import colorsys
import json
import math
import re
import struct
import zlib
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[3]
PARAMETERS_PATH = REPO_ROOT / "Project" / "Assets" / "atomF" / "parameters.json"
OBJECTS_DIR = REPO_ROOT / "Project" / "Assets" / "Objects"

DISPLAY_GAMMA = 2.2
MODEL_PREFIX = "atomFEnemy"
BOSS_MODEL_NAME = "atomFBoss"

# 行動の特徴。モデル名はこの順に連結する。
TRAIT_ORDER = ("Charge", "Shot", "Weave", "Orbit", "Keep", "Retreat")


# ---------------------------------------------------------------------------
# ベクトル
# ---------------------------------------------------------------------------
def add(a, b):
    return (a[0] + b[0], a[1] + b[1], a[2] + b[2])


def sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def mul(a, s):
    return (a[0] * s, a[1] * s, a[2] * s)


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def cross(a, b):
    return (
        a[1] * b[2] - a[2] * b[1],
        a[2] * b[0] - a[0] * b[2],
        a[0] * b[1] - a[1] * b[0],
    )


def length(a):
    return math.sqrt(dot(a, a))


def normalize(a):
    size = length(a)
    return mul(a, 1.0 / size) if size > 1e-9 else (0.0, 1.0, 0.0)


# ---------------------------------------------------------------------------
# メッシュ
# ---------------------------------------------------------------------------
class Mesh:
    """三角形の集まり。各三角形は (頂点 3, 外向き法線, 頂点ごとの U) を持つ。"""

    def __init__(self):
        self.triangles = []

    def triangle(self, points, inside, shade, bias=0.0):
        """inside は面の裏側にある点。shade は (暗い U, 明るい U) の組を頂点ごとに渡せる。"""
        a, b, c = points
        normal = cross(sub(b, a), sub(c, a))
        if length(normal) < 1e-9:
            return
        normal = normalize(normal)
        center = mul(add(add(a, b), c), 1.0 / 3.0)
        if dot(normal, sub(center, inside)) < 0.0:
            normal = mul(normal, -1.0)
            b, c = c, b
            if isinstance(shade, list):
                shade = [shade[0], shade[2], shade[1]]
        shades = shade if isinstance(shade, list) else [shade] * 3
        light = (0.5 + 0.5 * normal[1]) ** 1.3
        us = [min(0.99, max(0.01, lo + (hi - lo) * light + bias)) for lo, hi in shades]
        # a, b, c は「cross(b-a, c-a) が外向き」の順。
        self.triangles.append(((a, b, c), normal, us))

    def quad(self, p0, p1, p2, p3, inside, shade, bias=0.0):
        if isinstance(shade, list):
            self.triangle((p0, p1, p2), inside, [shade[0], shade[1], shade[2]], bias)
            self.triangle((p0, p2, p3), inside, [shade[0], shade[2], shade[3]], bias)
        else:
            self.triangle((p0, p1, p2), inside, shade, bias)
            self.triangle((p0, p2, p3), inside, shade, bias)

    def lathe_y(self, rings, sides, shade, facet=0.07, phase=0.5):
        """Y 軸まわりの回転体。rings は (y, 半径) を下から並べる。面ごとに濃淡を交互にする。"""
        for index in range(len(rings) - 1):
            y0, r0 = rings[index]
            y1, r1 = rings[index + 1]
            for side in range(sides):
                a0 = 2.0 * math.pi * (side + phase) / sides
                a1 = 2.0 * math.pi * (side + 1 + phase) / sides
                p00 = (r0 * math.sin(a0), y0, r0 * math.cos(a0))
                p01 = (r0 * math.sin(a1), y0, r0 * math.cos(a1))
                p10 = (r1 * math.sin(a0), y1, r1 * math.cos(a0))
                p11 = (r1 * math.sin(a1), y1, r1 * math.cos(a1))
                inside = (0.0, (y0 + y1) * 0.5, 0.0)
                bias = facet if (side + index) % 2 == 0 else -facet
                self.quad(p00, p01, p11, p10, inside, shade, bias)

    def tube(self, path, radii, sides, shades, facet=0.05):
        """path に沿う筒。radii が 0 の端は尖る。両端は蓋をする。"""
        rings = []
        for index, center in enumerate(path):
            previous = path[max(0, index - 1)]
            following = path[min(len(path) - 1, index + 1)]
            tangent = normalize(sub(following, previous))
            helper = (0.0, 1.0, 0.0) if abs(tangent[1]) < 0.9 else (1.0, 0.0, 0.0)
            right = normalize(cross(helper, tangent))
            up = normalize(cross(tangent, right))
            ring = []
            for side in range(sides):
                angle = 2.0 * math.pi * (side + 0.5) / sides
                offset = add(mul(right, math.cos(angle)), mul(up, math.sin(angle)))
                ring.append(add(center, mul(offset, radii[index])))
            rings.append(ring)
        for index in range(len(path) - 1):
            inside = mul(add(path[index], path[index + 1]), 0.5)
            s0, s1 = shades[index], shades[index + 1]
            for side in range(sides):
                following = (side + 1) % sides
                bias = facet if side % 2 == 0 else -facet
                self.quad(
                    rings[index][side],
                    rings[index][following],
                    rings[index + 1][following],
                    rings[index + 1][side],
                    inside,
                    [s0, s0, s1, s1],
                    bias,
                )
        for end, neighbor in ((0, 1), (len(path) - 1, len(path) - 2)):
            if radii[end] <= 1e-6:
                continue
            for side in range(sides):
                following = (side + 1) % sides
                self.triangle(
                    (path[end], rings[end][side], rings[end][following]),
                    path[neighbor],
                    shades[end],
                )

    def cone(self, base, tip, radius, sides, shade_base, shade_tip):
        self.tube([base, tip], [radius, 0.0], sides, [shade_base, shade_tip])

    def box(self, x0, x1, y0, y1, z0, z1, shade, top_inset=0.0):
        """直方体。top_inset を指定すると上面を内側へ絞る。"""
        low = [(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)]
        high = [
            (x0 + top_inset, y1, z0 + top_inset),
            (x1 - top_inset, y1, z0 + top_inset),
            (x1 - top_inset, y1, z1 - top_inset),
            (x0 + top_inset, y1, z1 - top_inset),
        ]
        inside = ((x0 + x1) * 0.5, (y0 + y1) * 0.5, (z0 + z1) * 0.5)
        self.quad(*low, inside, shade)
        self.quad(*high, inside, shade)
        for i in range(4):
            j = (i + 1) % 4
            self.quad(low[i], low[j], high[j], high[i], inside, shade)

    def torus(self, major, minor, y, major_steps, minor_steps, shade):
        def point(i, j):
            around = 2.0 * math.pi * i / major_steps
            section = 2.0 * math.pi * j / minor_steps
            radius = major + minor * math.cos(section)
            return (
                radius * math.sin(around),
                y + minor * math.sin(section),
                radius * math.cos(around),
            )

        for i in range(major_steps):
            middle = 2.0 * math.pi * (i + 0.5) / major_steps
            inside = (major * math.sin(middle), y, major * math.cos(middle))
            bias = 0.06 if i % 2 == 0 else -0.06
            for j in range(minor_steps):
                self.quad(
                    point(i, j),
                    point(i + 1, j),
                    point(i + 1, j + 1),
                    point(i, j + 1),
                    inside,
                    shade,
                    bias,
                )


def bezier(p0, p1, p2, t):
    a = add(mul(p0, 1.0 - t), mul(p1, t))
    b = add(mul(p1, 1.0 - t), mul(p2, t))
    return add(mul(a, 1.0 - t), mul(b, t))


def polar(angle_degrees, radius, y):
    """正面（+Z）を 0 度、右（+X）を 90 度とする水平の極座標。"""
    angle = math.radians(angle_degrees)
    return (radius * math.sin(angle), y, radius * math.cos(angle))


# ---------------------------------------------------------------------------
# 部品
# ---------------------------------------------------------------------------
def add_eyes(mesh, y, z, spread, size):
    """正面を示すつり上がった目。明るい目が沈まないよう、下に暗い隈取りを敷く。"""
    glow = (0.99, 0.99)
    shadow = (0.01, 0.01)
    for sign in (-1.0, 1.0):
        rim = [
            (sign * spread * 0.05, y - size * 0.05, z + size * 0.55),
            (sign * (spread + size * 1.35), y + size * 0.50, z - size * 0.55),
            (sign * spread * 0.90, y - size * 0.55, z + size * 0.95),
        ]
        crest = (sign * spread * 0.80, y + size * 0.30, z + size * 0.05)
        under = (sign * spread * 0.75, y - size * 0.60, z)
        for i in range(3):
            mesh.triangle((rim[i], rim[(i + 1) % 3], crest), under, shadow)
        inner = (sign * spread * 0.30, y, z + size * 0.35)
        outer = (sign * (spread + size), y + size * 0.55, z - size * 0.35)
        front = (sign * spread * 0.85, y - size * 0.30, z + size * 0.55)
        peak = (sign * spread * 0.80, y + size * 0.60, z + size * 0.05)
        center = (sign * spread * 0.75, y - size * 0.10, z - size * 0.10)
        mesh.triangle((inner, front, peak), center, glow)
        mesh.triangle((front, outer, peak), center, glow)
        mesh.triangle((outer, inner, peak), center, glow)


def add_core(mesh):
    """全種共通の胴体。角ばった低ポリゴンの核と、背の短いとげ。"""
    mesh.lathe_y(
        [(-0.46, 0.0), (-0.28, 0.40), (0.02, 0.50), (0.28, 0.36), (0.42, 0.0)],
        8,
        (0.16, 0.56),
    )
    for angle in (150.0, 180.0, 210.0):
        mesh.cone(
            polar(angle, 0.20, 0.30),
            polar(angle, 0.36, 0.62),
            0.09,
            4,
            (0.30, 0.60),
            (0.70, 0.98),
        )
    add_eyes(mesh, 0.37, 0.19, 0.17, 0.13)


def add_runner_body(mesh):
    """行動を持たず走るだけの種類: 先の尖った矢じり形。弾として撃ち出される姿でもある。"""
    path_z = [-0.70, -0.52, -0.22, 0.14, 0.56, 0.98]
    radii = [0.0, 0.24, 0.36, 0.32, 0.18, 0.0]
    path = [(0.0, 0.0, z) for z in path_z]
    shades = [(0.20, 0.55), (0.18, 0.55), (0.18, 0.58), (0.26, 0.70),
              (0.45, 0.88), (0.70, 0.99)]
    mesh.tube(path, radii, 8, shades, facet=0.07)
    for sign in (-1.0, 1.0):
        root_front = (sign * 0.28, 0.02, 0.14)
        root_back = (sign * 0.16, 0.02, -0.52)
        tip = (sign * 0.66, 0.02, -0.74)
        top = (sign * 0.28, 0.16, -0.24)
        bottom = (sign * 0.28, -0.10, -0.24)
        center = (sign * 0.34, 0.02, -0.30)
        for a, b in ((root_front, top), (top, root_back), (root_back, bottom),
                     (bottom, root_front)):
            mesh.triangle((a, b, tip), center, (0.55, 0.95))
    add_eyes(mesh, 0.35, 0.12, 0.12, 0.12)


def add_charge_horns(mesh):
    """突進: 前へ回り込む 2 本の太い角。"""
    for sign in (-1.0, 1.0):
        p0 = (sign * 0.34, 0.02, 0.10)
        p1 = (sign * 0.94, 0.10, 0.30)
        p2 = (sign * 0.50, 0.16, 0.85)
        steps = 7
        path = [bezier(p0, p1, p2, i / steps) for i in range(steps + 1)]
        radii = [0.19 * (1.0 - i / steps) ** 0.75 for i in range(steps + 1)]
        shades = [(0.30 + 0.45 * i / steps, 0.62 + 0.37 * i / steps)
                  for i in range(steps + 1)]
        mesh.tube(path, radii, 6, shades)


def add_barrel(mesh, y=0.04, start=0.30, end=0.96, radius=0.14, muzzle=0.22,
               x=0.0):
    """射撃: 正面へ突き出す砲身と、太く明るい砲口。先端の中は暗い穴にする。"""
    mesh.tube(
        [(x, y, start), (x, y, end - 0.18)],
        [radius, radius],
        8,
        [(0.05, 0.34), (0.05, 0.34)],
    )
    mesh.tube(
        [(x, y, end - 0.20), (x, y, end)],
        [muzzle, muzzle],
        8,
        [(0.68, 0.99), (0.68, 0.99)],
    )
    mesh.tube(
        [(x, y, end - 0.02), (x, y, end + 0.012)],
        [muzzle * 0.52, muzzle * 0.52],
        8,
        [(0.01, 0.01), (0.01, 0.01)],
        facet=0.0,
    )


def add_wave_tail(mesh):
    """蛇行: 後ろへ S 字にうねる尾。"""
    steps = 14
    path, radii, shades = [], [], []
    for i in range(steps + 1):
        t = i / steps
        path.append((0.30 * math.sin(2.0 * math.pi * t), 0.02 + 0.16 * t,
                     -0.36 - 0.62 * t))
        radii.append(0.17 * (1.0 - t) + 0.025 * t if i < steps else 0.0)
        shades.append((0.32 + 0.40 * t, 0.66 + 0.33 * t))
    mesh.tube(path, radii, 6, shades)


def add_orbit_ring(mesh):
    """周回: 胴体から浮いた輪。"""
    mesh.torus(0.79, 0.085, 0.02, 20, 6, (0.50, 0.96))
    for angle in (90.0, 270.0):
        mesh.tube(
            [polar(angle, 0.42, 0.02), polar(angle, 0.76, 0.02)],
            [0.04, 0.04],
            4,
            [(0.10, 0.35), (0.10, 0.35)],
        )


def add_keep_pods(mesh):
    """間合い保持: 左右に張り出す角張った踏ん張り（据え置きの砲台らしさ）。"""
    for sign in (-1.0, 1.0):
        x0, x1 = sorted((sign * 0.64, sign * 0.90))
        mesh.box(x0, x1, -0.40, 0.14, -0.34, 0.30, (0.08, 0.50), top_inset=0.03)
        s0, s1 = sorted((sign * 0.70, sign * 0.84))
        mesh.box(s0, s1, 0.14, 0.20, -0.26, 0.22, (0.70, 0.95), top_inset=0.01)
        a0, a1 = sorted((sign * 0.36, sign * 0.66))
        mesh.box(a0, a1, -0.14, 0.02, -0.12, 0.08, (0.10, 0.40))


def add_retreat_prongs(mesh):
    """後退: 斜め後ろへ突き出す 2 本のまっすぐな太いとげ。先端に節を付ける。"""
    for angle in (134.0, 226.0):
        mesh.tube(
            [polar(angle, 0.34, 0.05), polar(angle, 0.64, 0.12),
             polar(angle, 0.66, 0.12), polar(angle, 0.99, 0.12)],
            [0.12, 0.10, 0.24, 0.0],
            4,
            [(0.15, 0.45), (0.20, 0.50), (0.65, 0.97), (0.75, 0.99)],
        )


def build_enemy(traits):
    mesh = Mesh()
    if not traits:
        add_runner_body(mesh)
        return mesh
    add_core(mesh)
    if "Charge" in traits:
        add_charge_horns(mesh)
    if "Shot" in traits:
        add_barrel(mesh)
    if "Weave" in traits:
        add_wave_tail(mesh)
    if "Orbit" in traits:
        add_orbit_ring(mesh)
    if "Keep" in traits:
        add_keep_pods(mesh)
    if "Retreat" in traits:
        add_retreat_prongs(mesh)
    return mesh


def build_boss():
    """ボス: 大きな角・3 門の砲・背面のとげの扇・王冠を持つ専用形。"""
    mesh = Mesh()
    mesh.lathe_y(
        [(-0.60, 0.0), (-0.40, 0.46), (-0.04, 0.60), (0.24, 0.48),
         (0.38, 0.26), (0.44, 0.0)],
        10,
        (0.14, 0.54),
    )
    # 王冠
    for i in range(5):
        angle = 180.0 + (i - 2) * 52.0
        tall = 0.86 - abs(i - 2) * 0.08
        mesh.cone(polar(angle, 0.22, 0.30), polar(angle, 0.40, tall), 0.11, 4,
                  (0.35, 0.65), (0.75, 0.99))
    # 背面と側面のとげ
    for angle in (85.0, 115.0, 147.0, 180.0, 213.0, 245.0, 275.0):
        mesh.cone(polar(angle, 0.48, -0.04), polar(angle, 0.99, 0.06), 0.14, 5,
                  (0.22, 0.55), (0.65, 0.99))
    # 大角
    for sign in (-1.0, 1.0):
        p0 = (sign * 0.42, 0.06, 0.16)
        p1 = (sign * 1.04, 0.24, 0.30)
        p2 = (sign * 0.44, 0.34, 0.89)
        steps = 9
        path = [bezier(p0, p1, p2, i / steps) for i in range(steps + 1)]
        radii = [0.18 * (1.0 - i / steps) ** 0.75 for i in range(steps + 1)]
        shades = [(0.30 + 0.50 * i / steps, 0.64 + 0.35 * i / steps)
                  for i in range(steps + 1)]
        mesh.tube(path, radii, 6, shades)
    add_barrel(mesh, y=-0.02, start=0.40, end=0.96, radius=0.14, muzzle=0.21)
    for sign in (-1.0, 1.0):
        add_barrel(mesh, y=-0.26, start=0.30, end=0.76, radius=0.09,
                   muzzle=0.13, x=sign * 0.38)
    add_eyes(mesh, 0.36, 0.30, 0.20, 0.16)
    return mesh


# ---------------------------------------------------------------------------
# 出力
# ---------------------------------------------------------------------------
def write_png(path, width, height, rows):
    def chunk(tag, data):
        body = tag + data
        return (struct.pack(">I", len(data)) + body +
                struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF))

    raw = b"".join(b"\x00" + bytes(row) for row in rows)
    header = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    path.write_bytes(
        b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) +
        chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
    )


def write_shade_ramp(path):
    """U=0 の暗い赤紫から U=1 の明るい色まで。実際の色は variant の color を掛けて決まる。"""
    dark, middle, light = (66, 22, 40), (170, 112, 112), (255, 236, 214)
    width = 64
    row = []
    for x in range(width):
        t = x / (width - 1)
        a, b, s = (dark, middle, t * 2.0) if t < 0.5 else (middle, light,
                                                           t * 2.0 - 1.0)
        row += [round(a[i] + (b[i] - a[i]) * s) for i in range(3)] + [255]
    write_png(path, width, 4, [row] * 4)


def write_model(name, mesh, comment):
    directory = OBJECTS_DIR / name
    directory.mkdir(parents=True, exist_ok=True)

    vertices, texcoords, normals, faces = [], [], [], []
    for points, normal, us in mesh.triangles:
        # エンジンは読み込み時に Z を反転して巻き順を逆にするので、ここで Z を反転して書く。
        # Z 反転で表裏が入れ替わるため、2 番目と 3 番目を交換して obj 上の表を保つ。
        face = []
        for index in (0, 2, 1):
            x, y, z = points[index]
            vertices.append("v %.6f %.6f %.6f" % (x, y, -z))
            texcoords.append("vt %.6f 0.500000" % us[index])
            normals.append("vn %.6f %.6f %.6f" %
                           (normal[0], normal[1], -normal[2]))
            count = len(vertices)
            face.append("%d/%d/%d" % (count, count, count))
        faces.append("f " + " ".join(face))

    obj_lines = ["# " + comment, "mtllib %s.mtl" % name, "o %s" % name]
    obj_lines += vertices + texcoords + normals + ["usemtl shaded"] + faces
    (directory / (name + ".obj")).write_text(
        "\n".join(obj_lines) + "\n", encoding="utf-8", newline="\n")
    (directory / (name + ".mtl")).write_text(
        "# %s\nnewmtl shaded\nKd 1.000000 1.000000 1.000000\nillum 1\n"
        "map_Kd shadeRamp.png\n" % comment,
        encoding="utf-8", newline="\n")
    write_shade_ramp(directory / "shadeRamp.png")


# ---------------------------------------------------------------------------
# parameters.json
# ---------------------------------------------------------------------------
def traits_of(variant):
    """C++ の読み込み（AtomFParametersRuntime.cpp）と同じ既定値で行動の特徴を判定する。"""
    flags = {
        "Charge": variant.get("chargeEnabled", True),
        "Shot": variant.get("shotIntervalSeconds", 0.0) > 0.0,
        "Weave": variant.get("weaveAmplitudeMeters", 0.0) > 0.0,
        "Orbit": variant.get("orbitRadiusMeters", 0.0) > 0.0,
        "Keep": variant.get("keepDistanceMeters", 0.0) > 0.0,
        "Retreat": variant.get("retreatDistanceMeters", 0.0) > 0.0,
    }
    return tuple(name for name in TRAIT_ORDER if flags[name])


def model_name_of(traits):
    return MODEL_PREFIX + ("".join(traits) if traits else "Run")


def color_of(variant, traits):
    """赤系統の色。色相は攻撃手段、明るさは移動速度を表す。

    描画先が sRGB なので、画面で出したい色をリニア値に変換して返す。
    """
    charge, shot = "Charge" in traits, "Shot" in traits
    if charge and shot:
        hue = -3.0
    elif charge:
        hue = 10.0  # 朱寄りの赤
    elif shot:
        hue = -13.0  # 紅寄りの赤
    else:
        hue = 2.0
    speed = variant.get("moveSpeedMultiplier", 1.0)
    ratio = min(1.0, max(0.0, (speed - 0.25) / (1.9 - 0.25)))
    value = 0.68 + 0.32 * ratio
    saturation = 0.90 - 0.08 * ratio
    rgb = colorsys.hsv_to_rgb((hue % 360.0) / 360.0, saturation, value)
    return [round(channel ** DISPLAY_GAMMA, 3) for channel in rgb]


VARIANT_LINE = re.compile(r'^(\s*)(\{\s*"name":\s*"([^"]+)".*\})(,?)\s*$')


def update_parameters():
    """variant 行の modelName と color を更新する。使う組み合わせを返す。"""
    raw = PARAMETERS_PATH.read_bytes()
    text = raw.decode("utf-8-sig")
    newline = "\r\n" if "\r\n" in text else "\n"
    variants = {v["name"]: v for v in json.loads(text)["enemy"]["variants"]}

    lines = text.split(newline)
    updated = set()
    for index, line in enumerate(lines):
        match = VARIANT_LINE.match(line)
        if not match or match.group(3) not in variants:
            continue
        name = match.group(3)
        variant = variants[name]
        traits = traits_of(variant)
        body = match.group(2)
        color_text = '"color": [%s]' % ", ".join(
            str(c) for c in color_of(variant, traits))
        body, replaced = re.subn(r'"color":\s*\[[^\]]*\]', color_text, body)
        if replaced == 0:
            body = re.sub(r'\s*\}$', ", %s }" % color_text, body)
        model_text = '"modelName": "%s"' % model_name_of(traits)
        body, replaced = re.subn(r'"modelName":\s*"[^"]*"', model_text, body)
        if replaced == 0:
            body = body.replace('"name": "%s",' % name,
                                '"name": "%s", %s,' % (name, model_text), 1)
        lines[index] = match.group(1) + body + match.group(4)
        updated.add(name)

    missing = sorted(set(variants) - updated)
    if missing:
        raise SystemExit("1 行 1 種類の形式でない variant があります: %s" %
                         ", ".join(missing))

    result = newline.join(lines)
    json.loads(result)  # 壊していないことを確かめてから書く
    bom = b"\xef\xbb\xbf" if raw.startswith(b"\xef\xbb\xbf") else b""
    PARAMETERS_PATH.write_bytes(bom + result.encode("utf-8"))
    return {traits_of(v) for v in variants.values()}


def main():
    combinations = update_parameters()
    for traits in sorted(combinations, key=lambda t: (len(t), t)):
        name = model_name_of(traits)
        mesh = build_enemy(traits)
        label = " + ".join(traits) if traits else "Run (no special behavior)"
        write_model(name, mesh, "atomF enemy: " + label)
        print("%-36s %4d triangles" % (name, len(mesh.triangles)))
    boss = build_boss()
    write_model(BOSS_MODEL_NAME, boss, "atomF boss")
    print("%-36s %4d triangles" % (BOSS_MODEL_NAME, len(boss.triangles)))
    print("%d enemy models" % len(combinations))


if __name__ == "__main__":
    main()
