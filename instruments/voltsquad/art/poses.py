#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Paint the performance cels at LCD resolution, using the existing sprite palettes."""
import math
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def sprite(header, name):
    source = (ROOT / header).read_text()
    width, height = map(int, re.findall(r'#define \w+ (\d+)', source)[:2])

    def table(suffix):
        body = re.search(r' ' + name + '_' + suffix + r'\[\] = \{([^}]+)', source)[1]
        return list(map(int, re.findall(r'\d+', body)))

    pixels = []
    data = iter(table('pixels'))
    for run in data:
        count = (run & 127) + 1
        pixels.extend([next(data)] * count if run & 128 else [next(data) for _ in range(count)])
    assert len(pixels) == width * height
    return width, table('colors'), pixels


def rgb(color):
    return ((color >> 11) * 255 // 31, ((color >> 5) & 63) * 255 // 63, (color & 31) * 255 // 31)


def outline(points, x, y):
    inside = False
    for (x1, y1), (x2, y2) in zip(points, points[1:] + points[:1]):
        if (y1 > y) != (y2 > y) and x < x1 + (x2 - x1) * (y - y1) / (y2 - y1):
            inside = not inside
    return inside


class Cel:
    def __init__(self, base, box, armor):
        self.width, self.palette, self.base = base
        self.pixels = self.base.copy()
        self.box = box
        self.armor = armor

    def color(self, hexcolor):
        target = bytes.fromhex(hexcolor)
        return min(range(1 if self.width == 152 else 0, len(self.palette)),
                   key=lambda i: sum((x-y)**2 for x, y in zip(rgb(self.palette[i]), target)))

    def paint(self, points, choose):
        x0, y0, x1, y1 = self.box
        for y in range(max(y0, min(p[1] for p in points)), min(y1, max(p[1] for p in points)+1)):
            for x in range(max(x0, min(p[0] for p in points)), min(x1, max(p[0] for p in points)+1)):
                if outline(points, x + .5, y + .5):
                    i = y * self.width + x
                    value = choose(x, y, self.base[i])
                    if value is not None:
                        self.pixels[i] = value

    def poly(self, points, color):
        value = self.color(color)
        self.paint(points, lambda *_: value)

    def cut(self, points, belongs, under):
        self.paint(points, lambda x, y, i: under(x, y) if belongs(*rgb(self.palette[i])) else None)

    def sample(self, x, y):
        return self.base[y * self.width + x]

    def line(self, a, b, thickness, color):
        value = self.color(color)
        dx, dy = b[0]-a[0], b[1]-a[1]
        length = max(1, math.hypot(dx, dy))
        nx, ny = -dy / length * thickness / 2, dx / length * thickness / 2
        corners = [(round(x), round(y)) for x, y in (
            (a[0]+nx,a[1]+ny),(b[0]+nx,b[1]+ny),(b[0]-nx,b[1]-ny),(a[0]-nx,a[1]-ny))]
        self.paint(corners, lambda *_: value)

    def stamp(self, contour, pivot, angle, shift, mask):
        x0,y0,x1,y1 = self.box
        sin,cos = math.sin(math.radians(angle)),math.cos(math.radians(angle))
        px,py = pivot
        for y in range(y0,y1):
            for x in range(x0,x1):
                dx,dy = x-px-shift[0],y-py-shift[1]
                sx = round(px + dx*cos + dy*sin)
                sy = round(py - dx*sin + dy*cos)
                if outline(contour,sx+.5,sy+.5):
                    index = self.sample(sx,sy)
                    if mask(sx,sy,index):
                        self.pixels[y*self.width+x] = index

    def arm(self, elbow, wrist, fingers, thickness):
        shadow, mid, light, edge = self.armor
        dx,dy = wrist[0]-elbow[0],wrist[1]-elbow[1]
        length = max(1,math.hypot(dx,dy))
        ux,uy = dx/length,dy/length

        def part(poly, color, origin=elbow):
            self.poly([(round(origin[0]+u*ux+v*uy),round(origin[1]+u*uy-v*ux))
                       for u,v in poly],color)

        radius = thickness/2
        part([(-3,0),(-1,radius+1),(3,radius+1),(length+1,radius-1),
              (length+2,-radius+1),(3,-radius-1),(-1,-radius)],shadow)
        part([(-2,0),(1,radius),(4,radius),(length+1,1),(length-1,-radius+1),
              (2,-radius),(-1,-radius+1)],mid)
        part([(0,radius-1),(3,radius),(length,1),(4,1),(1,0)],light)
        part([(1,-radius+1),(4,-radius),(length-1,-radius+1),(length-2,-1)],shadow)
        self.line(wrist,fingers,thickness,shadow)
        self.line(wrist,fingers,thickness-2,mid)
        self.line((wrist[0],wrist[1]-1),(fingers[0],fingers[1]-1),2,light)
        self.line((fingers[0]-2,fingers[1]),fingers,2,edge)

    def data(self):
        x0,y0,x1,y1 = self.box
        return [self.pixels[y*self.width+x] for y in range(y0,y1) for x in range(x0,x1)]


RED = ('350e20','ce203e','fb6b71','ffae9f')
BLUE = ('171637','384ac7','6b87ee','b7c8ff')
GREEN = ('213117','677e29','9cc438','d4e78a')
GOLD = ('572416','cc6d13','ffac16','fff0b0')
PURPLE = ('391340','89308c','bd72cb','e6bdf8')


def red(r,g,b): return r > 46 and r > 1.33 * g and r > 1.22 * b
def blue(r,g,b): return b >= 65 and b > 1.26 * r and b > 1.22 * g
def green(r,g,b): return g >= 30 and g > 1.06 * r and g > 1.38 * b
def amber(r,g,b): return r > 48 and r > 1.16 * g and g > 1.1 * b
def purple(r,g,b): return r > 36 and b > 50 and b > 1.1 * g and r > 1.1 * g


def ruby(base, frame):
    c = Cel(base,(38,97,76,131),RED)
    hand = [(53,99),(51,105),(57,109),(62,111),(63,118),(60,122),(54,121),
            (52,116),(46,115),(39,111),(39,104),(45,99)]
    c.cut(hand,red,lambda x,y: c.sample(9,y) if x < 53 or y < 112 else c.sample(x+8,y-6))
    elbow,wrist,fingers = [((45,105),(54,115),(60,123)),
                           ((44,105),(52,109),(61,114)),
                           ((46,104),(53,106),(61,109))][frame]
    c.arm(elbow,wrist,fingers,7)
    return c


def azure(base, frame):
    c = Cel(base,(128,26,161,56),BLUE)
    arm = [(140,27),(146,31),(142,36),(145,39),(151,40),(152,47),
           (147,51),(141,48),(135,43),(130,36),(133,30)]
    c.cut(arm,blue,lambda x,y: c.sample(128,y) if x < 141 or y < 41 else c.sample(x,y+9))
    elbow,wrist,fingers = [((136,34),(143,43),(151,48)),
                           ((135,34),(143,40),(149,42)),
                           ((137,34),(146,37),(151,40))][frame]
    c.arm(elbow,wrist,fingers,6)
    return c


def stick(base, frame, right):
    c = Cel(base,(103,8,127,45) if right else (67,8,89,45),GREEN)
    arm = [(75,8),(83,8),(80,20),(76,24),(80,26),(84,24),(85,27),
           (80,34),(74,36),(68,33),(68,21),(73,17)]
    place = (lambda x: 191-x) if right else (lambda x: x)
    c.paint([(place(x),y) for x,y in arm],lambda x,y,_: c.sample(65,y))
    joint,wrist,tip = [((75,31),(78,34),(75,40)),
                       ((75,29),(77,28),(80,36)),
                       ((75,29),(74,22),(79,14))][frame]
    elbow = (place(joint[0]),joint[1])
    hand = (place(wrist[0]),wrist[1])
    end = (place(tip[0]),tip[1])
    c.line((place(83),26),elbow,8,'263911')
    c.line((place(83),26),elbow,5,'83a72a')
    c.line((place(82),25),(elbow[0],elbow[1]-1),2,'d7e89a')
    c.arm(elbow,hand,(hand[0],hand[1]-2),6)
    c.line(hand,end,3,'684532')
    c.line(hand,end,2,'ffd9a1')
    return c


def kick(base,frame):
    c = Cel(base,(87,46,105,66),GREEN)
    if frame == 0:
        c.line((92,58),(95,54),3,'a46949')
        c.line((100,55),(97,53),3,'a46949')
        c.line((95,51),(95,49),2,'a46949')
    elif frame == 1:
        c.line((93,56),(95,55),2,'aa7c58')
        c.line((99,56),(97,55),2,'aa7c58')
    return c


def amber_keys(base, frame):
    c = Cel(base,(7,26,38,53),GOLD)
    arm = [(13,28),(18,28),(18,34),(20,37),(24,38),(27,41),
           (25,46),(20,47),(16,44),(12,42),(8,37),(9,33)]
    c.cut(arm,amber,lambda x,y: c.sample(6,y) if x < 20 or y < 41 else c.sample(x+5,y+5))
    elbow,wrist,fingers = [((13,35),(22,42),(27,46)),
                           ((12,35),(23,39),(29,41)),
                           ((14,34),(26,36),(32,39))][frame]
    c.arm(elbow,wrist,fingers,6)
    c.line((fingers[0]-2,fingers[1]-1),(fingers[0],fingers[1]+2),2,'ffce57')
    return c


def violet_keys(base, frame):
    c = Cel(base,(110,101,145,124),PURPLE)
    arm = [(114,105),(121,105),(124,110),(133,112),(138,111),
           (141,115),(140,120),(134,121),(130,119),(120,118),(113,115)]
    c.cut(arm,purple,lambda x,y: c.sample(107,y) if x < 131 else c.sample(x+2,y+5))
    elbow,wrist,fingers = [((117,112),(131,117),(138,119)),
                           ((117,111),(131,113),(139,113)),
                           ((117,111),(131,110),(138,108))][frame]
    c.arm(elbow,wrist,fingers,7)
    c.line((fingers[0]-3,fingers[1]-1),(fingers[0]+1,fingers[1]+1),2,'e6bdf8')
    return c


def pick_zord(base, frame):
    c = Cel(base,(12,60,74,108),RED)
    # Rebuild the guard and two string runs under the glove before drawing the new hand.
    glove = [(17,65),(32,64),(35,68),(41,69),(48,74),(49,80),(48,91),
             (44,94),(35,90),(31,85),(25,81),(19,79),(16,75)]
    def under(x,y,index):
        r,g,b = rgb(c.palette[index])
        if index == 0:
            return None
        if not red(r,g,b) and not (x >= 30 and y >= 70 and r < 67 and g < 62):
            return None
        if x < 21 and y < 74:
            return c.sample(x-4,y)
        if y >= 83:
            return c.sample(x+16,y-7)
        return c.sample(x+20,y-8)
    c.paint(glove,under)
    contour = [(24,67),(28,64),(32,64),(35,69),(40,70),(46,74),(49,78),
               (49,86),(46,91),(40,92),(34,87),(27,81),(23,77),(21,73)]
    def armor(x,y,index):
        r,g,b = rgb(c.palette[index])
        return index and (red(r,g,b) or (r < 70 and g < 59) or (x < 34 and y < 78))
    angle, shift = [(18,(4,4)),(-9,(2,0)),(-26,(1,-1))][frame]
    c.stamp(contour,(23,70),angle,shift,armor)
    return c


def fret_zord(base, frame):
    c = Cel(base,(101,40,130,68),GOLD)
    thumb, tip = [((115,53),(109,54)),((119,51),(115,49)),((119,48),(117,45))][frame]
    c.line((115,56),thumb,7,'74332a')
    c.line((115,56),thumb,5,'cf7518')
    c.line(thumb,tip,5,'6b3223')
    c.line(thumb,tip,3,'ffbc30')
    c.line((tip[0],tip[1]-1),(tip[0]+3,tip[1]-1),2,'fff0b0')
    return c


def packed(values):
    """Encode the same literal and repeat records used by the lineup packer."""
    out = []
    i = 0
    literal = []

    def flush():
        if literal:
            out.extend([len(literal)-1,*literal])
            literal.clear()

    while i < len(values):
        run = 1
        while i+run < len(values) and run < 128 and values[i+run] == values[i]:
            run += 1
        if run >= 3:
            flush()
            out.extend([128+run-1,values[i]])
            i += run
        else:
            literal.append(values[i])
            i += 1
            if len(literal) == 128:
                flush()
    flush()
    return out


if __name__ == '__main__':
    band = sprite('lineup.h','lineup')
    zord = sprite('symphotron-art.h','symphotron')
    poses = [('ruby', ruby, band), ('azure', azure, band),
             ('left_stick', lambda base,n: stick(base,n,False), band),
             ('right_stick', lambda base,n: stick(base,n,True), band),
             ('kick', kick, band), ('keys', amber_keys, band), ('sax', violet_keys, band),
             ('zord_pick', pick_zord, zord), ('zord_fret', fret_zord, zord)]
    header = ['/* Generated by art/poses.py. */']
    for name, make, base in poses:
        cels = [make(base, n) for n in range(3)]
        assert all(c.box == cels[0].box for c in cels)
        x,y,r,b = cels[0].box
        streams = []
        for n, cel in enumerate(cels, 1):
            # Store complete rows so they can be composited with the neighboring cels.
            data = packed(cel.data())
            symbol = f'{name}_cel_{n}'
            streams.append(symbol)
            header.append(f'static const uint8_t {symbol}[] = {{')
            header.extend('    ' + ', '.join(map(str,data[i:i+24])) + ',' for i in range(0,len(data),24))
            header.append('};')
        header.append(f'static const Cel {name}_cels = '
                      f'{{{x}, {y}, {r-x}, {b-y}, {{{", ".join(streams)}}}}};')
    (ROOT / 'poses.h').write_text('\n'.join(header) + '\n')
