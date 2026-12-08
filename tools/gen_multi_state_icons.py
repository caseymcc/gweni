#!/usr/bin/env python3
# Gweni
# Copyright (c) 2010 Facepunch Studios
# MIT License, see LICENSE
#
# Writes the three 16x16 icons of MultiStateButtonDemo's visibility button
# (resources/MultiStateShown.png, MultiStateHidden.png, MultiStateLocked.png):
# an eye, an eye struck through and a padlock, in Tokyo Night's foreground on
# transparent, each pixel's coverage from 8x8 samples. Standard library only;
# run from anywhere. The output is checked in, so this runs only to change it.
import math
import os
import struct
import zlib

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
RES = os.path.join(ROOT, 'resources')
SIZE = 16
SAMPLES = 8
FG = (192, 202, 245)


def png(path, rows):
    raw = b''.join(b'\x00' + bytes(row) for row in rows)

    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data) & 0xffffffff)

    data = (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', SIZE, SIZE, 8, 6, 0, 0, 0))
            + chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b''))
    with open(path, 'wb') as f:
        f.write(data)


def render(inside):
    rows = []
    for y in range(SIZE):
        row = []
        for x in range(SIZE):
            hits = 0
            for sy in range(SAMPLES):
                for sx in range(SAMPLES):
                    if inside(x + (sx + 0.5) / SAMPLES, y + (sy + 0.5) / SAMPLES):
                        hits += 1
            row += [*FG, round(255 * hits / (SAMPLES * SAMPLES))]
        rows.append(row)
    return rows


# The eye: a lens 14 wide and 8 high, the intersection of two circles, its
# outline 1.4 thick, and a pupil.
LENS_W, LENS_H = 7.0, 4.2
LENS_R = (LENS_W ** 2 + LENS_H ** 2) / (2 * LENS_H)
LENS_D = LENS_R - LENS_H


def lens_distance(x, y):
    upper = math.hypot(x - 8, y - (8 + LENS_D)) - LENS_R
    lower = math.hypot(x - 8, y - (8 - LENS_D)) - LENS_R
    return max(upper, lower)


def eye(x, y):
    return abs(lens_distance(x, y)) < 0.7 or math.hypot(x - 8, y - 8) < 2.3


def segment_distance(x, y, ax, ay, bx, by):
    dx, dy = bx - ax, by - ay
    t = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy)))
    return math.hypot(x - (ax + t * dx), y - (ay + t * dy))


def hidden(x, y):
    slash = segment_distance(x, y, 2.5, 13.5, 13.5, 2.5)
    if slash < 0.75:
        return True
    # the eye's outline, cleared beside the slash
    return abs(lens_distance(x, y)) < 0.7 and slash > 1.75


def locked(x, y):
    body = 3.5 <= x <= 12.5 and 7.5 <= y <= 14.0
    keyhole = math.hypot(x - 8, y - 10.3) < 1.2 or (7.4 <= x <= 8.6 and 10.3 <= y <= 12.4)
    if body:
        return not keyhole
    ring = abs(math.hypot(x - 8, y - 7.0) - 3.0) < 0.75
    return ring and y < 7.5


png(os.path.join(RES, 'MultiStateShown.png'), render(eye))
png(os.path.join(RES, 'MultiStateHidden.png'), render(hidden))
png(os.path.join(RES, 'MultiStateLocked.png'), render(locked))
