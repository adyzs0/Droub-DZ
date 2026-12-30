#!/usr/bin/env python3
"""Draws Data/osm/algiers_corridor.json for a visual check. Usage: draw_map.py OUT.png [x0 y0 x1 y1 in metres]"""
import json, math, pathlib, re, sys
import matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
R = pathlib.Path(__file__).resolve().parent.parent
h = (R/'Source/Core/Generated/AlgiersMap.h').read_text(encoding='utf-8')
def arr(n): return [[int(float(v)) if '"' not in v and v not in ('true','false') else v.strip('"') for v in re.findall(r'"[^"]*"|[^,{}LL]+', m)] for m in re.findall(r'\{([^{}]*)\}', re.search(r' %s\[\] = \{\n(.*?)\n\};' % n, h, re.S).group(1))]
def ints(n): return [int(v) for v in re.search(r' %s\[\] = \{\n(.*?)\n\};' % n, h, re.S).group(1).replace('\n', '').split(',') if v.strip()]
N, W, F, B, C, L, P = map(arr, ('kNodes','kWays','kFoot','kBlocks','kCorners','kLand','kPlaces')); wn, fn = ints('kWayNodes'), ints('kFootNodes')
fig, ax = plt.subplots(figsize=(18, 11)); ax.set_facecolor('#7fb2d9')
for x, y, x2, k in L: ax.add_patch(plt.Rectangle((x, y), x2-x, 10, color='#eadfb8' if k == 2 else '#dfe3da', lw=0))
for _, lv, a, n in B: ax.add_patch(plt.Polygon([(c[0]/100, c[1]/100) for c in C[a:a+n]], color='#b9a58c', lw=0))
def line(w, ids, **k): p = [N[i] for i in ids[w[-2]:w[-2]+w[-1]]]; ax.plot([q[0]/100 for q in p], [q[1]/100 for q in p], **k)
for w in F: line(w, fn, color='#3a9a5b', lw=.6)
col = {0:'#d0342c',1:'#e2726b',2:'#e08a1e',3:'#eab46a',10:'#555',11:'#999'}
for w in W: line(w, wn, color='#6a2bd9' if w[5] else col.get(w[1], '#c9a400'), lw=2.2 if w[1] < 4 else 1.1)
for p in P: x, y, i = p[5]/100, p[6]/100, p[0]; ax.plot(x, y, "k*", ms=14); ax.annotate(i, (x, y), fontsize=13, weight='bold')
b = list(map(float, sys.argv[2:6])) or [-2600, -1500, 3200, 1400]
ax.set_xlim(b[0], b[2]); ax.set_ylim(b[3], b[1]); ax.set_aspect('equal'); ax.set_title('Map data (c) OpenStreetMap contributors, ODbL'); fig.tight_layout(); fig.savefig(sys.argv[1], dpi=80)
