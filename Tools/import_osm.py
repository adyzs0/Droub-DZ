#!/usr/bin/env python3
"""Builds the Algiers corridor from a saved OpenStreetMap extract.

  python3 Tools/import_osm.py FOLDER_WITH_OSM_FILES

Reads *.osm (API 0.6 XML), writes Data/osm/algiers_corridor.json, Data/osm/manifest.json,
Data/osm/review.json and Source/Core/Generated/AlgiersMap.h. Map data (c) OpenStreetMap contributors, ODbL 1.0.
Every guess (heights, missing lanes and speeds) is counted in review.json. No connection is invented.
Hand corrections go in Data/osm/corrections.json and survive a new import.
"""
import collections, hashlib, heapq, json, math, pathlib, sys
import xml.etree.ElementTree as ET
R = pathlib.Path(__file__).resolve().parent.parent
OUT = R / 'Data/osm'
fix = json.loads((OUT / 'corrections.json').read_text(encoding='utf-8'))
src = sorted(pathlib.Path(sys.argv[1]).glob('*.osm'))
if not src: sys.exit('No .osm files found')

# ---- WGS 84 to UTM zone 31N, metres
def utm(lat, lon):
    a, f, k0 = 6378137.0, 1 / 298.257223563, 0.9996
    e2 = f * (2 - f); ep = e2 / (1 - e2); p, l = math.radians(lat), math.radians(lon - 3)
    n = a / math.sqrt(1 - e2 * math.sin(p) ** 2); t = math.tan(p) ** 2; c = ep * math.cos(p) ** 2; A = l * math.cos(p)
    m = a * ((1 - e2/4 - 3*e2**2/64 - 5*e2**3/256) * p - (3*e2/8 + 3*e2**2/32 + 45*e2**3/1024) * math.sin(2*p)
             + (15*e2**2/256 + 45*e2**3/1024) * math.sin(4*p) - (35*e2**3/3072) * math.sin(6*p))
    return (500000 + k0 * n * (A + (1-t+c)*A**3/6 + (5-18*t+t*t+72*c-58*ep)*A**5/120),
            k0 * (m + n * math.tan(p) * (A*A/2 + (5-t+9*c+4*c*c)*A**4/24 + (61-58*t+t*t+600*c-330*ep)*A**6/720)))
O = utm(*fix['origin'])
def game(lat, lon):               # x east, y south, matching Unreal's handedness
    e, n = utm(lat, lon); return (e - O[0], O[1] - n)

ll, way, rel, files = {}, {}, {}, []
for f in src:
    raw = f.read_bytes(); root = ET.fromstring(raw)
    files.append(dict(file=f.name, sha256=hashlib.sha256(raw).hexdigest(), bounds=root.find('bounds').attrib))
    for n in root.iter('node'): ll[n.get('id')] = (float(n.get('lat')), float(n.get('lon')))
    for w in root.iter('way'): way[w.get('id')] = ([x.get('ref') for x in w.iter('nd')], {t.get('k'): t.get('v') for t in w.iter('tag')})
    for r in root.iter('relation'): rel[r.get('id')] = ([(m.get('type'), m.get('ref'), m.get('role')) for m in r.iter('member')], {t.get('k'): t.get('v') for t in r.iter('tag')})
P = {i: game(*c) for i, c in ll.items()}
dist = lambda a, b: math.hypot(P[a][0]-P[b][0], P[a][1]-P[b][1])

# ---- Roads
CLASS = dict(motorway=0, motorway_link=1, trunk=2, trunk_link=3, primary=4, primary_link=5, secondary=6, secondary_link=7,
             tertiary=8, tertiary_link=9, residential=10, unclassified=10, living_street=10, service=11)
FOOT = dict(footway=0, pedestrian=1, steps=2, cycleway=3, path=0)
review = collections.defaultdict(list)
def num(v, d):
    try: return float(str(v).split(';')[0].split()[0])
    except (ValueError, IndexError): return d
roads = []
for i, (ns, t) in way.items():
    h = t.get('highway'); ns = [n for n in ns if n in P]
    if h not in CLASS or len(ns) < 2 or t.get('area') == 'yes' or i in fix['drop_ways']: continue
    if t.get('access') in ('private', 'no') or t.get('motor_vehicle') == 'no' or t.get('service') in ('driveway', 'slipway'): continue
    lay = int(num(t.get('layer'), 0))
    if t.get('tunnel') or lay < 0: review['tunnels_left_out'].append(i); continue
    ow = t.get('oneway', 'yes' if h == 'motorway' or t.get('junction') in ('roundabout', 'circular') else 'no')
    if ow == '-1': ns.reverse(); ow = 'yes'
    c = CLASS[h]; one = ow == 'yes'
    if 'lanes' not in t and c < 10: review['lanes_estimated'].append(i)
    if 'maxspeed' not in t and c < 10: review['speed_estimated'].append(i)
    lanes = int(num(t.get('lanes'), (2 if c in (0, 2) else 1) if one else 2)) or 1
    width = num(t.get('width'), 0) or lanes * (3.5 if c < 4 else 3.2 if c < 10 else 3.0) + (1.5 if c < 2 else 0.5)
    if c == 11: width = max(4.5, width if one is False else 4.5)
    roads.append(dict(id=i, cls=c, lanes=lanes, width=round(width, 1), oneway=one, bridge=bool(t.get('bridge')) or lay > 0, layer=max(lay, 1 if t.get('bridge') else 0),
                      speed=int(num(t.get('maxspeed'), {0: 80, 1: 40, 2: 60, 3: 40}.get(c, 50 if c < 10 else 30))), name=t.get('name', ''), ar=t.get('name:ar', ''), nodes=ns))
def adj(rs):
    g, r = collections.defaultdict(set), collections.defaultdict(set)
    for w in rs:
        for a, b in zip(w['nodes'], w['nodes'][1:]):
            g[a].add(b); r[b].add(a)
            if not w['oneway']: g[b].add(a); r[a].add(b)
    return g, r
def reach(g, s):
    seen, q = {s}, [s]
    while q:
        for m in g[q.pop()]:
            if m not in seen: seen.add(m); q.append(m)
    return seen
g, rg = adj(roads); left = set(g); best = set()
while left:
    c = reach(g, next(iter(left))); c &= reach(rg, next(iter(left))); c.add(next(iter(left))); left -= c
    if len(c) > len(best): best = c
kept = []
for w in roads:                   # keep only parts from which every other part can legally be reached
    run = []
    for n in w['nodes'] + [None]:
        if n in best: run.append(n); continue
        if len(run) > 1: kept.append({**w, 'nodes': run})
        run = []
review['road_ways_outside_connected_network'] = sorted({w['id'] for w in roads} - {w['id'] for w in kept})
roads = kept

# ---- Heights: only bridge order is mapped, so these are estimates. Ramps fall away from each deck.
deck = 6.0; z = collections.defaultdict(float); nb = collections.defaultdict(set)
for w in roads:
    for a, b in zip(w['nodes'], w['nodes'][1:]): nb[a].add(b); nb[b].add(a)
def crossings(pts):
    seg = []
    for k, w in enumerate(roads):
        for a, b in zip(w['nodes'], w['nodes'][1:]): seg.append((a, b, k))
    grid = collections.defaultdict(list); out = []
    for s, (a, b, k) in enumerate(seg):
        x0, x1 = sorted((P[a][0], P[b][0])); y0, y1 = sorted((P[a][1], P[b][1]))
        for gx in range(int(x0 // 50), int(x1 // 50) + 1):
            for gy in range(int(y0 // 50), int(y1 // 50) + 1): grid[gx, gy].append(s)
    done = set()
    for c in grid.values():
        for ii, s in enumerate(c):
            for u in c[ii+1:]:
                if (s, u) in done: continue
                done.add((s, u)); a, b, k = seg[s]; d, e, m = seg[u]
                if {a, b} & {d, e}: continue
                ax, ay = P[a]; bx, by = P[b]; cx, cy = P[d]; dx, dy = P[e]
                q = (bx-ax)*(dy-cy) - (by-ay)*(dx-cx)
                if abs(q) < 1e-9: continue
                t = ((cx-ax)*(dy-cy) - (cy-ay)*(dx-cx)) / q; v = ((cx-ax)*(by-ay) - (cy-ay)*(bx-ax)) / q
                if 0 < t < 1 and 0 < v < 1: out.append((a, b, t, k, d, e, v, m))
    return out
X = crossings(roads)
lift = {}
for a, b, t, k, d, e, v, m in X:  # a deck only needs height where something passes below
    if roads[k]['layer'] == roads[m]['layer']: review['same_level_crossing_without_junction'].append([roads[k]['id'], roads[m]['id']]); continue
    up, ns = (k, (a, b)) if roads[k]['layer'] > roads[m]['layer'] else (m, (d, e))
    for n in ns: lift[n] = max(lift.get(n, 0), deck * roads[up]['layer'])
    review['grade_separated_crossings'].append([roads[k]['id'], roads[m]['id']])
low = set()
for a, b, t, k, d, e, v, m in X:
    if roads[k]['layer'] != roads[m]['layer']: low |= set((d, e) if roads[k]['layer'] > roads[m]['layer'] else (a, b))
low -= set(lift)
def spread(seed, slope, cap):
    q = [(-h, n) for n, h in seed.items()]; heapq.heapify(q); zz = dict(seed)
    while q:
        h, n = heapq.heappop(q); h = -h
        if h < zz.get(n, 0): continue
        for o in nb[n]:
            if o in cap: continue
            v = h - slope * dist(n, o)
            if v > zz.get(o, 0) + 1e-6: zz[o] = v; heapq.heappush(q, (-v, o))
    return zz
z.update(spread(lift, fix['ramp_slope'], low))
grades = sorted(((abs(z[a]-z[b]) / max(1, dist(a, b)), w['id']) for w in roads for a, b in zip(w['nodes'], w['nodes'][1:])), reverse=True)
review['steeper_than_12_percent'] = sorted({i for s, i in grades if s > .12})
low_gap = []
for a, b, t, k, d, e, v, m in X:
    if roads[k]['layer'] != roads[m]['layer']:
        gap = abs(z[a] + (z[b]-z[a])*t - z[d] - (z[e]-z[d])*v)
        if gap < 4.5: low_gap.append([roads[k]['id'], roads[m]['id'], round(gap, 1)])
review['bridge_gap_under_4_5_m'] = low_gap

# ---- Turn restrictions (via a single node)
byid = collections.defaultdict(list)
for w in roads: byid[w['id']].append(w)
ban = set()
def ends(wid, via):
    s = set()
    for w in byid[wid]:
        for a, b in zip(w['nodes'], w['nodes'][1:]):
            if a == via: s.add(b)
            if b == via: s.add(a)
    return s
for i, (ms, t) in rel.items():
    k = t.get('restriction', '')
    if t.get('type') != 'restriction' or not k: continue
    fr = [r for y, r, o in ms if o == 'from']; to = [r for y, r, o in ms if o == 'to']; via = [(y, r) for y, r, o in ms if o == 'via']
    if len(via) != 1 or via[0][0] != 'node' or via[0][1] not in best: review['restrictions_not_used'].append(i); continue
    v = via[0][1]; F = set().union(*(ends(w, v) for w in fr)) if fr else set(); T = set().union(*(ends(w, v) for w in to)) if to else set()
    for a in F:
        for b in (T if k.startswith('no_') else nb[v] - T - {a}): ban.add((a, v, b))

# ---- Walking network, buildings, land
foot = []
for i, (ns, t) in way.items():
    ns = [n for n in ns if n in P]
    if t.get('highway') in FOOT and len(ns) > 1 and t.get('access') not in ('private', 'no') and not t.get('tunnel') and int(num(t.get('layer'), 0)) >= 0:
        foot.append(dict(id=i, cls=FOOT[t['highway']], width=num(t.get('width'), 3.0 if t['highway'] == 'pedestrian' else 2.0), area=t.get('area') == 'yes', bridge=bool(t.get('bridge')), nodes=ns, name=t.get('name', '')))
for w in foot:
    for n in w['nodes']:
        if w['bridge'] and n not in z: z[n] = deck; review['footbridge_height_estimated'].append(w['id'])
class Near:
    def __init__(s, segs, c=40):
        s.c, s.g = c, collections.defaultdict(list)
        for a, b, w in segs:
            for gx in range(int((min(a[0], b[0]) - 30) // c), int((max(a[0], b[0]) + 30) // c) + 1):
                for gy in range(int((min(a[1], b[1]) - 30) // c), int((max(a[1], b[1]) + 30) // c) + 1): s.g[gx, gy].append((a, b, w))
    def gap(s, p):                # metres to the nearest edge, capped at 30
        m = 30.0
        for a, b, w in s.g.get((int(p[0] // s.c), int(p[1] // s.c)), ()):
            dx, dy = b[0]-a[0], b[1]-a[1]; t = max(0, min(1, ((p[0]-a[0])*dx + (p[1]-a[1])*dy) / max(1e-9, dx*dx + dy*dy)))
            m = min(m, math.hypot(p[0]-a[0]-t*dx, p[1]-a[1]-t*dy) - w / 2)
        return m
rn = Near([(P[a], P[b], w['width']) for w in roads for a, b in zip(w['nodes'], w['nodes'][1:])])
def area(p): return sum(a[0]*b[1] - b[0]*a[1] for a, b in zip(p, p[1:] + p[:1])) / 2
houses = []
for i, (ns, t) in way.items():
    if 'building' not in t or t['building'] in ('no', 'roof', 'construction') or i in fix['drop_ways']: continue
    p = [P[n] for n in ns if n in P]
    if len(p) > 1 and p[0] == p[-1]: p = p[:-1]
    q = []
    for k, c in enumerate(p):     # drop nearly straight corners
        a, b = p[k-1], p[(k+1) % len(p)]
        if abs((c[0]-a[0])*(b[1]-a[1]) - (c[1]-a[1])*(b[0]-a[0])) > .4 * max(1, math.dist(a, b)): q.append(c)
    if len(q) < 3 or abs(area(q)) < 25: continue
    if area(q) < 0: q.reverse()
    edge = [((a[0]+(b[0]-a[0])*s/8), (a[1]+(b[1]-a[1])*s/8)) for a, b in zip(q, q[1:]+q[:1]) for s in range(8)]
    gap = min(map(rn.gap, edge))
    if gap < .3: review['buildings_touching_a_road_left_out'].append(i); continue
    if gap >= 30: continue
    lv = int(num(t.get('building:levels'), 0))
    if not lv: lv = 2 + int(i) % 4; review['building_levels_estimated'].append(i)
    houses.append(dict(id=i, levels=min(lv, 20), pts=[(round(x, 1), round(y, 1)) for x, y in q]))
coast = [(P[a], P[b]) for ns, t in way.values() if t.get('natural') == 'coastline' for a, b in zip(ns, ns[1:]) if a in P and b in P]
water = [[P[n] for n in ns if n in P] for ns, t in way.values() if t.get('natural') == 'water' or t.get('waterway') == 'riverbank']
beach = [[P[n] for n in ns if n in P] for ns, t in way.values() if t.get('natural') == 'beach']
def inside(p, q):
    c = False
    for a, b in zip(q, q[1:] + q[:1]):
        if (a[1] > p[1]) != (b[1] > p[1]) and p[0] < (b[0]-a[0]) * (p[1]-a[1]) / (b[1]-a[1]) + a[0]: c = not c
    return c
box = [game(float(f['bounds'][a]), float(f['bounds'][b])) for f in files for a in ('minlat', 'maxlat') for b in ('minlon', 'maxlon')]
box += [P[n] for w in roads for n in w['nodes']]   # ground under every imported road, also past the extract's edge
C = fix['ground_cell']; x0, x1 = min(b[0] for b in box) - 60, max(b[0] for b in box) + 60; y0, y1 = min(b[1] for b in box) - 60, max(b[1] for b in box) + 60
def surface(p):                   # 0 sea or river, 1 ground, 2 sand
    if rn.gap(p) < C: return 1
    if any(inside(p, b) for b in beach): return 2
    if any(inside(p, w) for w in water): return 0
    m, s = 1e18, 1
    for a, b in coast:            # OSM keeps land on the left of a coastline
        dx, dy = b[0]-a[0], b[1]-a[1]; t = max(0, min(1, ((p[0]-a[0])*dx + (p[1]-a[1])*dy) / max(1e-9, dx*dx + dy*dy)))
        d = math.hypot(p[0]-a[0]-t*dx, p[1]-a[1]-t*dy)
        c = dx*(p[1]-a[1]) - dy*(p[0]-a[0])
        if d < m - 1e-6: m, s, sc = d, (1 if c < 0 else 0), abs(c) / max(1e-9, math.hypot(dx, dy))
        elif d < m + 1e-6 and abs(c) / max(1e-9, math.hypot(dx, dy)) > sc: s, sc = (1 if c < 0 else 0), abs(c) / max(1e-9, math.hypot(dx, dy))
    return s
runs = []; y = y0
while y < y1:
    x, cur, st = x0, None, x0
    while x < x1 + C:
        s = surface((x + C/2, y + C/2)) if x < x1 else None
        if s != cur:
            if cur: runs.append((round(st), round(y), round(x), cur))
            cur, st = s, x
        x += C
    y += C

# ---- Named places: snapped to a mapped node. Shops get a free plot beside the street; the shops themselves are invented.
used = sorted({n for w in roads for n in w['nodes']} | {n for w in foot for n in w['nodes']}, key=int); idx = {n: k for k, n in enumerate(used)}
solid = [[P[n] for n in ns if n in P] for ns, t in way.values() if 'building' in t and len(ns) > 3]
walls = Near([(a, b, 0) for q in solid for a, b in zip(q, q[1:] + q[:1])])
def plot(at, wide, deep, back, taken):
    best_plot = None
    for w in roads:
        if w['cls'] not in (8, 10) or w['bridge']: continue
        for a, b in zip(w['nodes'], w['nodes'][1:]):
            L = dist(a, b)
            if L < wide or z[a] > .05 or z[b] > .05 or math.dist(P[a], at) > 400: continue
            ux, uy = (P[b][0]-P[a][0]) / L, (P[b][1]-P[a][1]) / L
            for side in (1, -1):
                nx, ny = -uy * side, ux * side; off = w['width'] / 2 + back + deep / 2; m = wide / 2
                while m <= L - wide / 2:
                    c = (P[a][0] + ux*m + nx*off, P[a][1] + uy*m + ny*off); d = math.dist(c, at)
                    if (best_plot is None or d < best_plot[0]) and all(math.dist(c, t) > 22 for t in taken):
                        grid = [(c[0] + ux*i*wide/8 + nx*j*deep/8, c[1] + uy*i*wide/8 + ny*j*deep/8) for i in range(-4, 5) for j in range(-4, 5)]
                        if all(walls.gap(g) > 1 and rn.gap(g) > back - .2 for g in grid) and not any(inside(c, q) for q in solid):
                            best_plot = (d, c, math.atan2(-ny, -nx), a if m < L / 2 else b, w['id'])
                    m += 2
    return best_plot
places = {}; taken = []
for k, v in fix['places'].items():
    p = game(*v['at'])
    if 'plot' in v:
        r = plot(p, *v['plot'], taken)
        if not r: sys.exit('No free plot near ' + k)
        taken.append(r[1]); places[k] = (idx[r[3]], round(r[0], 1), v, r[1], r[2]); continue
    pool = best if v['net'] == 'road' else {n for w in foot for n in w['nodes']}
    n = min(pool, key=lambda n: math.dist(P[n], p)); places[k] = (idx[n], round(math.dist(P[n], p), 1), v, P[n], 0)

names = ['']
def nm(s):
    if s not in names: names.append(s)
    return names.index(s)
q = lambda s: json.dumps(s, ensure_ascii=False)
cm = lambda v: str(round(v * 100))
def rows(name, typ, items): return ['inline constexpr %s %s[] = {' % (typ, name)] + ['  ' + ','.join(items[i:i+12]) + ',' for i in range(0, len(items), 12)] + ['};']
wn, wr, fn, fr, bp, br = [], [], [], [], [], []
for w in roads:
    wr.append('{%sLL,%d,%d,%s,%d,%d,%d,%d,%d,%d}' % (w['id'], w['cls'], w['lanes'], w['width'], w['oneway'], w['bridge'], w['speed'], nm(w['name']), len(wn), len(w['nodes']))); wn += [str(idx[n]) for n in w['nodes']]
for w in foot:
    fr.append('{%sLL,%d,1,%s,0,%d,0,%d,%d,%d}' % (w['id'], w['cls'], w['width'], w['bridge'], nm(w['name']), len(fn), len(w['nodes']))); fn += [str(idx[n]) for n in w['nodes']]
for b in houses:
    br.append('{%sLL,%d,%d,%d}' % (b['id'], b['levels'], len(bp), len(b['pts']))); bp += ['{%s,%s}' % (cm(x), cm(yy)) for x, yy in b['pts']]
o = ['#pragma once', '// Generated by Tools/import_osm.py. Do not edit. Map data (c) OpenStreetMap contributors, ODbL 1.0.',
     '// Centimetres, x east, y south, origin %s, UTM zone 31N. Heights are estimates.' % fix['origin'], 'namespace droub::algiers {',
     'struct Node { int x, y, z; };', 'struct Way { long long osm; int cls, lanes; double width; bool oneway, bridge; int speed, name, first, count; };',
     'struct Block { long long osm; int levels, first, count; };', 'struct Corner { int x, y; };', 'struct Turn { int from, via, to; };', 'struct Land { int x, y, x2, kind; };',
     '// Plot centre, the yaw that looks at the street (radians), and the plot size in metres.', 'struct Place { const char* id; const char* ar; const char* fr; int node; bool road; int x, y; double yaw, wide, deep, back; };', 'inline constexpr int kLandCell = %d;' % C]
o += rows('kNodes', 'Node', ['{%s,%s,%s}' % (cm(P[n][0]), cm(P[n][1]), cm(z[n])) for n in used])
o += rows('kWays', 'Way', wr) + rows('kWayNodes', 'int', wn) + rows('kFoot', 'Way', fr) + rows('kFootNodes', 'int', fn)
o += rows('kBlocks', 'Block', br) + rows('kCorners', 'Corner', bp)
o += rows('kNoTurn', 'Turn', ['{%d,%d,%d}' % (idx[a], idx[v], idx[b]) for a, v, b in sorted(ban)])
o += rows('kLand', 'Land', ['{%d,%d,%d,%d}' % r for r in runs]) + rows('kNames', 'const char*', [q(s) for s in names])
o += rows('kPlaces', 'Place', ['{%s,%s,%s,%d,%s,%s,%s,%.4f,%s,%s,%s}' % (q(k), q(v['ar']), q(v['fr']), n, 'true' if v['net'] == 'road' else 'false', cm(c[0]), cm(c[1]), yaw, *v.get('plot', (0, 0, 0))) for k, (n, d, v, c, yaw) in places.items()])
o += ['}  // namespace droub::algiers', '']
(R / 'Source/Core/Generated/AlgiersMap.h').write_text('\n'.join(o), encoding='utf-8')
km = lambda ws: round(sum(dist(a, b) for w in ws for a, b in zip(w['nodes'], w['nodes'][1:])) / 1000, 1)
stats = dict(road_km=km(roads), foot_km=km(foot), road_ways=len(roads), nodes=len(used), buildings=len(houses), banned_turns=len(ban), land_runs=len(runs), steepest_percent=round(grades[0][0]*100, 1), places={k: dict(moved_m=r[1]) for k, r in places.items()})
(OUT / 'manifest.json').write_text(json.dumps(dict(source='OpenStreetMap API 0.6 map call', attribution='(c) OpenStreetMap contributors', licence='ODbL 1.0, https://www.openstreetmap.org/copyright', downloaded=fix['downloaded'], projection='WGS 84 / UTM zone 31N, y flipped to south', origin=fix['origin'], files=files, stats=stats), indent=1, ensure_ascii=False) + '\n', encoding='utf-8')
(OUT / 'review.json').write_text(json.dumps({k: dict(count=len(v), items=sorted(set(v)) if v and isinstance(v[0], str) else v) for k, v in review.items()}, indent=None, ensure_ascii=False, separators=(',', ':')).replace('},"', '},\n"') + '\n', encoding='utf-8')
(OUT / 'algiers_corridor.json').write_text(json.dumps(dict(licence='ODbL 1.0, (c) OpenStreetMap contributors', roads=roads, foot=foot, nodes={n: [*ll[n], round(z[n], 2)] for n in used}), ensure_ascii=False, separators=(',', ':')) + '\n', encoding='utf-8')
print(json.dumps(stats, ensure_ascii=False)); print({k: len(v) for k, v in review.items()}); print('low gaps', low_gap[:20])
