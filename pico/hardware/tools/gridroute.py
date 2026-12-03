"""A small two-layer grid (Lee/A*) autorouter for KiCad boards built by our generators.

It is meant for simple, sparse through-hole boards like the key breakout. It
routes every net pad-to-pad on a 0.25 mm grid with 45-degree moves, keeps
F.Cu mostly horizontal and B.Cu mostly vertical, and adds vias where it needs
to change layer. Clearances are enforced with an inflated occupancy grid, and
the result is checked afterwards with KiCad's own DRC.

    from gridroute import route_board
    route_board(board, width_mm, height_mm)
"""
import heapq
import math

import numpy as np
import pcbnew

G = 0.25            # grid pitch (mm)
TRACK = 0.3         # track width
VIA, DRILL = 0.7, 0.35
CLEAR = 0.2         # copper clearance
MARGIN = 0.1        # extra slack for the grid approximation and 45-degree moves
EDGE = 0.4          # copper to board edge
KEEP = CLEAR + TRACK / 2 + MARGIN          # track centre to other copper
FREE, ALL = -1, -2
LAYER = {0: pcbnew.F_Cu, 1: pcbnew.B_Cu}                          # owner values: free, blocked for every net

DIRS = [(1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)]
VIA_COST = 12.0
BEND_COST = 1.5
WRONG_WAY = 1.6     # cost factor for vertical on F.Cu / horizontal on B.Cu


class Router:
    def __init__(self, board, w, h):
        self.board = board
        self.nx, self.ny = int(w / G) + 1, int(h / G) + 1
        self.owner = np.full((2, self.ny, self.nx), FREE, dtype=np.int32)
        self.novia = np.zeros((self.ny, self.nx), dtype=bool)   # no vias in or next to any pad
        self.netid, self.netname = {}, []
        self.tracks = []    # (net, layer, [(x, y), ...]) in grid units
        self.vias = []      # (net, x, y)
        self._block_edge(w, h)
        self.pads = []      # (net, pad)
        for fp in board.GetFootprints():
            for pad in fp.Pads():
                if pad.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH:
                    self._mark_shape(pad.GetEffectiveHoleShape(), ALL, KEEP, layers=(0, 1))
                    continue
                n = self._nid(pad.GetNetname()) if pad.GetNetname() else ALL
                layers = self.pad_layers(pad)
                shape = pad.GetEffectiveShape(LAYER[layers[0]])
                self._mark_shape(shape, n, KEEP, layers=layers)
                self._mark_novia(shape, VIA / 2 + CLEAR + MARGIN)
                if n != ALL:
                    self.pads.append((n, pad))

    @staticmethod
    def pad_layers(pad):
        return tuple(l for l in (0, 1) if pad.IsOnLayer(LAYER[l]))

    def _mark_novia(self, shape, keep):
        bb = shape.BBox()
        kk = pcbnew.FromMM(keep)
        for iy in range(max(0, int((pcbnew.ToMM(bb.GetTop()) - keep) / G) - 1),
                        min(self.ny, int((pcbnew.ToMM(bb.GetBottom()) + keep) / G) + 2)):
            for ix in range(max(0, int((pcbnew.ToMM(bb.GetLeft()) - keep) / G) - 1),
                            min(self.nx, int((pcbnew.ToMM(bb.GetRight()) + keep) / G) + 2)):
                if shape.Collide(pcbnew.VECTOR2I(pcbnew.FromMM(ix * G), pcbnew.FromMM(iy * G)), kk):
                    self.novia[iy, ix] = True

    # ---------------- grid helpers ----------------
    def _nid(self, name):
        if name not in self.netid:
            self.netid[name] = len(self.netname)
            self.netname.append(name)
        return self.netid[name]

    def _claim(self, layer, iy, ix, n):
        o = self.owner[layer, iy, ix]
        if o == FREE:
            self.owner[layer, iy, ix] = n
        elif o != n:
            self.owner[layer, iy, ix] = ALL

    def _block_edge(self, w, h):
        k = int(math.ceil((EDGE + TRACK / 2 + MARGIN) / G))
        self.owner[:, :k, :] = ALL
        self.owner[:, -k:, :] = ALL
        self.owner[:, :, :k] = ALL
        self.owner[:, :, -k:] = ALL
        # rounded corners are covered by mounting-hole keepouts on our boards

    def _mark_shape(self, shape, n, keep, layers):
        bb = shape.BBox()
        x0 = max(0, int((pcbnew.ToMM(bb.GetLeft()) - keep) / G) - 1)
        x1 = min(self.nx - 1, int((pcbnew.ToMM(bb.GetRight()) + keep) / G) + 1)
        y0 = max(0, int((pcbnew.ToMM(bb.GetTop()) - keep) / G) - 1)
        y1 = min(self.ny - 1, int((pcbnew.ToMM(bb.GetBottom()) + keep) / G) + 1)
        kk = pcbnew.FromMM(keep)
        for iy in range(y0, y1 + 1):
            for ix in range(x0, x1 + 1):
                if shape.Collide(pcbnew.VECTOR2I(pcbnew.FromMM(ix * G), pcbnew.FromMM(iy * G)), kk):
                    for l in layers:
                        self._claim(l, iy, ix, n)

    def _mark_disc(self, layer, cx, cy, r, n):
        k = int(math.ceil(r / G))
        for dy in range(-k, k + 1):
            for dx in range(-k, k + 1):
                if (dx * dx + dy * dy) * G * G <= r * r:
                    x, y = cx + dx, cy + dy
                    if 0 <= x < self.nx and 0 <= y < self.ny:
                        self._claim(layer, y, x, n)

    def _pad_cells(self, pad):
        shape = pad.GetEffectiveShape(LAYER[self.pad_layers(pad)[0]])
        bb = shape.BBox()
        cells = []
        for iy in range(int(pcbnew.ToMM(bb.GetTop()) / G), int(pcbnew.ToMM(bb.GetBottom()) / G) + 2):
            for ix in range(int(pcbnew.ToMM(bb.GetLeft()) / G), int(pcbnew.ToMM(bb.GetRight()) / G) + 2):
                if shape.Collide(pcbnew.VECTOR2I(pcbnew.FromMM(ix * G), pcbnew.FromMM(iy * G)), 0):
                    cells.append((ix, iy))
        return cells

    def _via_ok(self, x, y, n):
        if self.novia[y, x]:
            return False
        for l in (0, 1):
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    xx, yy = x + dx, y + dy
                    if not (0 <= xx < self.nx and 0 <= yy < self.ny):
                        return False
                    o = self.owner[l, yy, xx]
                    if o != FREE and o != n:
                        return False
        return True

    # ---------------- search ----------------
    def _search(self, n, sources, targets, goal):
        """A* from a set of (layer, x, y) sources to any target (layer, x, y)."""
        own = self.owner
        gx, gy = goal
        def h(x, y):
            dx, dy = abs(x - gx), abs(y - gy)
            return (max(dx, dy) + 0.414 * min(dx, dy))
        openq, best, prev = [], {}, {}
        for s in sources:
            st = (s[0], s[1], s[2], -1)
            best[st] = 0.0
            heapq.heappush(openq, (h(s[1], s[2]), 0.0, st))
        while openq:
            f, g, st = heapq.heappop(openq)
            if g > best.get(st, 1e18):
                continue
            l, x, y, d = st
            if (l, x, y) in targets:
                path = [(l, x, y)]
                while st in prev:
                    st = prev[st]
                    path.append(st[:3])
                return path[::-1]
            for i, (dx, dy) in enumerate(DIRS):
                xx, yy = x + dx, y + dy
                if not (0 <= xx < self.nx and 0 <= yy < self.ny):
                    continue
                o = own[l, yy, xx]
                if o != FREE and o != n:
                    continue
                if dx and dy:   # diagonal: both side cells must be passable too
                    o1, o2 = own[l, y, xx], own[l, yy, x]
                    if (o1 != FREE and o1 != n) or (o2 != FREE and o2 != n):
                        continue
                step = 1.414 if dx and dy else 1.0
                if (l == 0 and dy and not dx) or (l == 1 and dx and not dy):
                    step *= WRONG_WAY
                if d != -1 and d != i:
                    step += BEND_COST
                ns = (l, xx, yy, i)
                ng = g + step
                if ng < best.get(ns, 1e18):
                    best[ns] = ng
                    prev[ns] = st
                    heapq.heappush(openq, (ng + h(xx, yy), ng, ns))
            # layer change
            if self._via_ok(x, y, n):
                ns = (1 - l, x, y, -1)
                ng = g + VIA_COST
                if ng < best.get(ns, 1e18):
                    best[ns] = ng
                    prev[ns] = st
                    heapq.heappush(openq, (ng + h(x, y), ng, ns))
        return None

    def _commit(self, n, path, tree):
        r = KEEP + TRACK / 2
        run = [path[0]]
        for a, b in zip(path, path[1:]):
            if a[0] != b[0]:
                self._flush(n, run)
                self.vias.append((n, a[1], a[2]))
                for l in (0, 1):
                    self._mark_disc(l, a[1], a[2], KEEP + VIA / 2, n)
                    tree.add((l, a[1], a[2]))
                run = [b]
            else:
                run.append(b)
        self._flush(n, run)
        for l, x, y in path:
            self._mark_disc(l, x, y, r, n)
            tree.add((l, x, y))

    def _flush(self, n, run):
        if len(run) < 2:
            return
        pts = [(run[0][1], run[0][2])]
        for i in range(1, len(run) - 1):
            ax, ay = run[i][1] - run[i - 1][1], run[i][2] - run[i - 1][2]
            bx, by = run[i + 1][1] - run[i][1], run[i + 1][2] - run[i][2]
            if (ax, ay) != (bx, by):
                pts.append((run[i][1], run[i][2]))
        pts.append((run[-1][1], run[-1][2]))
        self.tracks.append((n, run[0][0], pts))

    def route(self, order=None):
        nets = {}
        for n, pad in self.pads:
            nets.setdefault(n, []).append(pad)
        names = order or sorted(nets, key=lambda n: self._span(nets[n]))
        failed = []
        for n in names:
            pads = nets[n]
            if len(pads) < 2:
                continue
            cells = [self._pad_cells(p) for p in pads]
            tree = {(l, x, y) for l in self.pad_layers(pads[0]) for (x, y) in cells[0]}
            todo = list(range(1, len(pads)))
            while todo:
                # nearest pad to the current tree first
                cx = np.mean([t[1] for t in tree]); cy = np.mean([t[2] for t in tree])
                todo.sort(key=lambda i: abs(pads[i].GetPosition().x / 1e6 / G - cx) +
                          abs(pads[i].GetPosition().y / 1e6 / G - cy))
                i = todo.pop(0)
                targets = {(l, x, y) for l in self.pad_layers(pads[i]) for (x, y) in cells[i]}
                p = pads[i].GetPosition()
                path = self._search(n, tree, targets, (p.x / 1e6 / G, p.y / 1e6 / G))
                if path is None:
                    failed.append((self.netname[n], pads[i].GetParent().GetReference(), pads[i].GetNumber()))
                    continue
                self._commit(n, path, tree)
                tree |= targets
        return failed

    @staticmethod
    def _span(pads):
        xs = [p.GetPosition().x for p in pads]
        ys = [p.GetPosition().y for p in pads]
        return (max(xs) - min(xs)) + (max(ys) - min(ys))

    def apply(self):
        b = self.board
        layer = {0: pcbnew.F_Cu, 1: pcbnew.B_Cu}
        for n, l, pts in self.tracks:
            net = b.FindNet(self.netname[n])
            for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
                t = pcbnew.PCB_TRACK(b)
                t.SetStart(pcbnew.VECTOR2I(pcbnew.FromMM(x0 * G), pcbnew.FromMM(y0 * G)))
                t.SetEnd(pcbnew.VECTOR2I(pcbnew.FromMM(x1 * G), pcbnew.FromMM(y1 * G)))
                t.SetWidth(pcbnew.FromMM(TRACK))
                t.SetLayer(layer[l])
                t.SetNet(net)
                b.Add(t)
        for n, x, y in self.vias:
            v = pcbnew.PCB_VIA(b)
            v.SetPosition(pcbnew.VECTOR2I(pcbnew.FromMM(x * G), pcbnew.FromMM(y * G)))
            v.SetWidth(pcbnew.FromMM(VIA))
            v.SetDrill(pcbnew.FromMM(DRILL))
            v.SetNet(b.FindNet(self.netname[n]))
            b.Add(v)


def route_board(board, w, h):
    """Route every net. Returns a list of failed connections."""
    r = Router(board, w, h)
    failed = r.route()
    if failed:
        # one retry with the failed nets first
        first = []
        for name, _, _ in failed:
            n = r.netid[name]
            if n not in first:
                first.append(n)
        r2 = Router(board, w, h)
        nets = sorted({n for n, _ in r2.pads}, key=lambda n: (n not in first,))
        failed2 = r2.route(nets)
        if len(failed2) < len(failed):
            r, failed = r2, failed2
    r.apply()
    return failed
