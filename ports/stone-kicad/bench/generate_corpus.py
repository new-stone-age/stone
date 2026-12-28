#!/usr/bin/env python3
"""
Deterministic KiCad 10 Benchmark Corpus Generator for stone-kicad 3-Way Benchmark.

Generates 4 authentic, spec-compliant KiCad 10 test designs + 100 adversarial
malformed `.kicad_pcb` fuzz inputs + SHA-256 manifest.json:
  1. t1_small.kicad_pcb       (~55 KB, 500 segments, 2 layers, 12 FPs, 48 pads, 24 vias, 2 zones)
  2. t2_medium.kicad_pcb      (~1.6 MB, 15,000 segments, 4 layers, 120 FPs, 480 pads, 600 vias, 8 zones)
  3. t3_large.kicad_pcb       (~13 MB, 100,000 segments, 6 layers, 400 FPs, 1,600 pads, 4,000 vias, 16 zones)
  4. t4_hierarchical.kicad_sch (20 hierarchical sheets, 320+ symbols, 1,280+ pins, 8 planted ERC violations)
  5. fuzz_malformed/          (100 adversarial malformed .kicad_pcb files for 0-crash verification)

Usage:
    python3 generate_corpus.py <out_dir>
"""

import hashlib
import json
import math
import os
import random
import sys
from pathlib import Path
from typing import Dict, List, Tuple


class DeterministicUUID:
    """Deterministic UUIDv4-formatted sequence for byte-identical reproducible corpora."""

    def __init__(self, prefix: int = 0x1000) -> None:
        self.prefix = prefix & 0xFFFF
        self.seq = 0

    def next(self) -> str:
        self.seq += 1
        return f"00000000-{self.prefix:04x}-4000-8000-{self.seq:012x}"


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        while True:
            chunk = f.read(65536)
            if not chunk:
                break
            h.update(chunk)
    return h.hexdigest()


def fmt_f(val: float) -> str:
    """Format coordinate cleanly with up to 4 decimals (no -0)."""
    if abs(val) < 1e-9:
        return "0"
    s = f"{val:.4f}".rstrip("0").rstrip(".")
    return "0" if s == "-0" else s


def layer_stack_for_count(copper_count: int) -> Tuple[List[Tuple[int, str]], List[str]]:
    if copper_count == 2:
        copper = [(0, "F.Cu"), (31, "B.Cu")]
    elif copper_count == 4:
        copper = [(0, "F.Cu"), (1, "In1.Cu"), (2, "In2.Cu"), (31, "B.Cu")]
    elif copper_count == 6:
        copper = [
            (0, "F.Cu"),
            (1, "In1.Cu"),
            (2, "In2.Cu"),
            (3, "In3.Cu"),
            (4, "In4.Cu"),
            (31, "B.Cu"),
        ]
    else:
        raise ValueError(f"Unsupported copper layer count: {copper_count}")
    return copper, [name for _, name in copper]


def generate_pcb(
    out_path: Path,
    *,
    tier_name: str,
    uuid_prefix: int,
    copper_layers: int,
    n_footprints: int,
    target_segments: int,
    target_vias: int,
    n_zones: int,
    n_clearance: int,
    n_track_width: int,
    n_via_diameter: int,
    n_via_annular: int,
    n_unconnected: int,
    n_courtyard: int,
    n_lanes: int,
) -> Dict:
    """Build an authentic KiCad 10 .kicad_pcb file with zero accidental DRC violations
    and exact planted deterministic violations."""
    uid = DeterministicUUID(uuid_prefix)
    copper_defs, layer_names = layer_stack_for_count(copper_layers)

    nets: List[Tuple[int, str]] = [(0, ""), (1, "GND")]
    net_map: Dict[str, int] = {"": 0, "GND": 1}

    def alloc_net(name: str) -> int:
        if name in net_map:
            return net_map[name]
        nid = len(nets)
        nets.append((nid, name))
        net_map[name] = nid
        return nid

    footprints_sexpr: List[str] = []
    segments_sexpr: List[str] = []
    vias_sexpr: List[str] = []
    zones_sexpr: List[str] = []

    seg_count = 0
    via_count = 0
    fp_count = 0
    pad_count = 0

    def add_segment(
        x1: float, y1: float, x2: float, y2: float, width: float, layer: str, net_id: int
    ) -> None:
        nonlocal seg_count
        seg_count += 1
        segments_sexpr.append(
            f'\t(segment (start {fmt_f(x1)} {fmt_f(y1)}) (end {fmt_f(x2)} {fmt_f(y2)}) '
            f'(width {fmt_f(width)}) (layer "{layer}") (net {net_id}) (uuid "{uid.next()}"))'
        )

    def add_via(
        x: float,
        y: float,
        size: float,
        drill: float,
        net_id: int,
        l_start: str = "F.Cu",
        l_end: str = "B.Cu",
    ) -> None:
        nonlocal via_count
        via_count += 1
        vias_sexpr.append(
            f'\t(via (at {fmt_f(x)} {fmt_f(y)}) (size {fmt_f(size)}) (drill {fmt_f(drill)}) '
            f'(layers "{l_start}" "{l_end}") (net {net_id}) (uuid "{uid.next()}"))'
        )

    def add_footprint(
        ref: str,
        val: str,
        fx: float,
        fy: float,
        pads: List[Tuple[str, float, float, float, float, int, str]],
        crt_w: float = 2.8,
        crt_h: float = 1.8,
    ) -> None:
        nonlocal fp_count, pad_count
        fp_count += 1
        lines = [
            f'\t(footprint "Package_SO:SOIC-4_3.9x4.9mm"',
            f'\t\t(layer "F.Cu")',
            f'\t\t(uuid "{uid.next()}")',
            f'\t\t(at {fmt_f(fx)} {fmt_f(fy)})',
            f'\t\t(property "Reference" "{ref}" (at 0 -2.6 0) (layer "F.SilkS") (uuid "{uid.next()}"))',
            f'\t\t(property "Value" "{val}" (at 0 2.6 0) (layer "F.Fab") (uuid "{uid.next()}"))',
            f'\t\t(fp_line (start {fmt_f(-crt_w)} {fmt_f(-crt_h)}) (end {fmt_f(crt_w)} {fmt_f(-crt_h)}) (stroke (width 0.05) (type solid)) (layer "F.CrtYd") (uuid "{uid.next()}"))',
            f'\t\t(fp_line (start {fmt_f(crt_w)} {fmt_f(-crt_h)}) (end {fmt_f(crt_w)} {fmt_f(crt_h)}) (stroke (width 0.05) (type solid)) (layer "F.CrtYd") (uuid "{uid.next()}"))',
            f'\t\t(fp_line (start {fmt_f(crt_w)} {fmt_f(crt_h)}) (end {fmt_f(-crt_w)} {fmt_f(crt_h)}) (stroke (width 0.05) (type solid)) (layer "F.CrtYd") (uuid "{uid.next()}"))',
            f'\t\t(fp_line (start {fmt_f(-crt_w)} {fmt_f(crt_h)}) (end {fmt_f(-crt_w)} {fmt_f(-crt_h)}) (stroke (width 0.05) (type solid)) (layer "F.CrtYd") (uuid "{uid.next()}"))',
        ]
        for pnum, px, py, sw, sh, nid, nname in pads:
            pad_count += 1
            lines.append(
                f'\t\t(pad "{pnum}" smd rect (at {fmt_f(px)} {fmt_f(py)}) '
                f'(size {fmt_f(sw)} {fmt_f(sh)}) (layers "F.Cu" "F.Paste" "F.Mask") '
                f'(net {nid} "{nname}") (uuid "{uid.next()}"))'
            )
        lines.append("\t)")
        footprints_sexpr.append("\n".join(lines))

    # =========================================================================
    # BAND 1: Copper Zones (y = 3.0 .. 9.0 mm, all on GND net 1, clean margin)
    # =========================================================================
    zone_x = 10.0
    for zi in range(n_zones):
        zlayer = layer_names[zi % len(layer_names)]
        zx1 = zone_x + zi * 12.0
        zx2 = zx1 + 10.0
        zy1 = 3.0
        zy2 = 8.0
        zones_sexpr.append(
            f'\t(zone\n'
            f'\t\t(net 1)\n'
            f'\t\t(net_name "GND")\n'
            f'\t\t(layer "{zlayer}")\n'
            f'\t\t(uuid "{uid.next()}")\n'
            f'\t\t(hatch edge 0.5)\n'
            f'\t\t(connect_pads (clearance 0.5))\n'
            f'\t\t(min_thickness 0.25)\n'
            f'\t\t(fill yes (thermal_gap 0.5) (thermal_bridge_width 0.5))\n'
            f'\t\t(polygon (pts (xy {fmt_f(zx1)} {fmt_f(zy1)}) (xy {fmt_f(zx2)} {fmt_f(zy1)}) '
            f'(xy {fmt_f(zx2)} {fmt_f(zy2)}) (xy {fmt_f(zx1)} {fmt_f(zy2)})))\n'
            f'\t\t(filled_polygon (layer "{zlayer}") (pts (xy {fmt_f(zx1)} {fmt_f(zy1)}) '
            f'(xy {fmt_f(zx2)} {fmt_f(zy1)}) (xy {fmt_f(zx2)} {fmt_f(zy2)}) (xy {fmt_f(zx1)} {fmt_f(zy2)})))\n'
            f'\t)'
        )
    # Connect a clean GND spine on F.Cu across Band 1 so GND is connected if zones are included
    gnd_end_x = zone_x + max(1, n_zones) * 12.0
    add_segment(10.0, 5.5, gnd_end_x, 5.5, 0.30, "F.Cu", 1)

    # =========================================================================
    # BAND 2: Healthy Footprints + Planar F.Cu Interconnects (y = 20.0 .. )
    # =========================================================================
    n_healthy_fp = n_footprints - 2 * n_courtyard
    assert n_healthy_fp >= 2 * n_unconnected + 2, "Need enough healthy footprints"
    cols = max(4, min(20, int(math.ceil(math.sqrt(n_healthy_fp * 1.6)))))
    rows = int(math.ceil(n_healthy_fp / cols))

    fp_dx = 12.0
    fp_dy = 10.0
    fp_x0 = 20.0
    fp_y0 = 20.0

    # Pre-assign nets between horizontally adjacent footprints in each row
    # Each footprint has 4 pads:
    #   Pad 1: (-1.4, -0.9), Pad 2: (+1.4, -0.9)
    #   Pad 3: (-1.4, +0.9), Pad 4: (+1.4, +0.9)
    # Adjacent footprints (r, c) -> (r, c+1) share:
    #   Top trace:    Pad 2 of (r, c) <-> Pad 1 of (r, c+1) on F.Cu (y = fy - 0.9)
    #   Bottom trace: Pad 4 of (r, c) <-> Pad 3 of (r, c+1) on F.Cu (y = fy + 0.9)
    # Planted `n_unconnected` violations intentionally break the top trace between
    # the first `n_unconnected` adjacent pairs on row 0 (replacing the full trace
    # with two disconnected 1.0 mm stubs touching each pad, leaving a 7.2 mm air gap).
    unconn_planted = 0
    fp_idx = 0
    for r in range(rows):
        row_count = min(cols, n_healthy_fp - fp_idx)
        if row_count <= 0:
            break
        fy = fp_y0 + r * fp_dy

        # Allocate horizontal link nets for this row
        top_nets: List[Tuple[int, str, bool]] = []
        bot_nets: List[Tuple[int, str]] = []
        for c in range(row_count - 1):
            if unconn_planted < n_unconnected:
                name_t = f"UNCONN_{unconn_planted + 1}"
                top_nets.append((alloc_net(name_t), name_t, True))
                unconn_planted += 1
            else:
                name_t = f"FP_R{r}_C{c}_T"
                top_nets.append((alloc_net(name_t), name_t, False))
            name_b = f"FP_R{r}_C{c}_B"
            bot_nets.append((alloc_net(name_b), name_b))

        left_top_name = f"FP_R{r}_LT"
        left_top_id = alloc_net(left_top_name)
        left_bot_name = f"FP_R{r}_LB"
        left_bot_id = alloc_net(left_bot_name)
        right_top_name = f"FP_R{r}_RT"
        right_top_id = alloc_net(right_top_name)
        right_bot_name = f"FP_R{r}_RB"
        right_bot_id = alloc_net(right_bot_name)

        for c in range(row_count):
            fp_idx += 1
            fx = fp_x0 + c * fp_dx
            if c == 0:
                p1_id, p1_name = left_top_id, left_top_name
                p3_id, p3_name = left_bot_id, left_bot_name
            else:
                p1_id, p1_name, _ = top_nets[c - 1]
                p3_id, p3_name = bot_nets[c - 1]

            if c == row_count - 1:
                p2_id, p2_name = right_top_id, right_top_name
                p4_id, p4_name = right_bot_id, right_bot_name
            else:
                p2_id, p2_name, _ = top_nets[c]
                p4_id, p4_name = bot_nets[c]

            pads = [
                ("1", -1.4, -0.9, 0.55, 0.55, p1_id, p1_name),
                ("2", 1.4, -0.9, 0.55, 0.55, p2_id, p2_name),
                ("3", -1.4, 0.9, 0.55, 0.55, p3_id, p3_name),
                ("4", 1.4, 0.9, 0.55, 0.55, p4_id, p4_name),
            ]
            add_footprint(f"U{fp_idx}", f"IC_{tier_name}", fx, fy, pads)

            # Outer short stubs (touching outer pads so every net has clean copper)
            if c == 0:
                add_segment(fx - 2.4, fy - 0.9, fx - 1.4, fy - 0.9, 0.25, "F.Cu", p1_id)
                add_segment(fx - 2.4, fy + 0.9, fx - 1.4, fy + 0.9, 0.25, "F.Cu", p3_id)
            if c == row_count - 1:
                add_segment(fx + 1.4, fy - 0.9, fx + 2.4, fy - 0.9, 0.25, "F.Cu", p2_id)
                add_segment(fx + 1.4, fy + 0.9, fx + 2.4, fy + 0.9, 0.25, "F.Cu", p4_id)

            # Inter-footprint traces to next footprint in row
            if c < row_count - 1:
                nx = fp_x0 + (c + 1) * fp_dx
                nid_t, _, is_unconn = top_nets[c]
                nid_b, _ = bot_nets[c]
                if is_unconn:
                    # Planted unconnected_items: two disconnected 1.0 mm stubs touching each pad,
                    # separated by a 7.2 mm open gap -> exactly 2 connected components on nid_t!
                    add_segment(fx + 1.4, fy - 0.9, fx + 2.4, fy - 0.9, 0.25, "F.Cu", nid_t)
                    add_segment(nx - 2.4, fy - 0.9, nx - 1.4, fy - 0.9, 0.25, "F.Cu", nid_t)
                else:
                    # Healthy connected trace linking Pad 2 of c to Pad 1 of c+1
                    add_segment(fx + 1.4, fy - 0.9, nx - 1.4, fy - 0.9, 0.25, "F.Cu", nid_t)
                # Bottom healthy trace linking Pad 4 of c to Pad 3 of c+1
                add_segment(fx + 1.4, fy + 0.9, nx - 1.4, fy + 0.9, 0.25, "F.Cu", nid_b)

    assert unconn_planted == n_unconnected, "Failed to plant all unconnected nets"
    band2_end_y = fp_y0 + rows * fp_dy + 8.0

    # =========================================================================
    # BAND 4 (Reserved budget first so Band 3 hits exact target_segments/vias)
    # =========================================================================
    planted_segs_needed = 2 * n_clearance + n_track_width
    planted_vias_needed = n_via_diameter + n_via_annular

    # =========================================================================
    # BAND 3: High-Density Multi-Layer Routing Highway
    #   - `n_lanes` parallel horizontal lanes at pitch 1.4 mm (gap >= 0.60 mm >> 0.20 mm)
    #   - Each lane owns ONE dedicated net across all copper layers
    #   - 45-degree Manhattan jogs of ±0.20 mm at odd vertices; even vertices sit at exact y_lane
    #   - Through-hole vias placed strictly at even vertices (x_2m, y_lane) stitch all layers
    #     into ONE connected component per lane with zero cross-layer/cross-lane collisions!
    # =========================================================================
    rem_segs = max(n_lanes * copper_layers * 2, target_segments - seg_count - planted_segs_needed)
    rem_vias = max(n_lanes, target_vias - via_count - planted_vias_needed)

    band3_y0 = band2_end_y + 6.0
    lane_pitch = 1.4
    seg_step_x = 2.0
    lane_x0 = 10.0

    total_chains = n_lanes * copper_layers
    base_segs_per_chain = rem_segs // total_chains
    extra_segs = rem_segs % total_chains

    base_vias_per_lane = rem_vias // n_lanes
    extra_vias = rem_vias % n_lanes

    max_board_x = max(gnd_end_x + 10.0, fp_x0 + cols * fp_dx + 15.0)

    for lane in range(n_lanes):
        lane_net = alloc_net(f"BUS_L{lane:04d}")
        yl = band3_y0 + lane * lane_pitch

        min_chain_segs_in_lane = None
        for li, lname in enumerate(layer_names):
            chain_idx = lane * copper_layers + li
            n_chain_segs = base_segs_per_chain + (1 if chain_idx < extra_segs else 0)
            if min_chain_segs_in_lane is None or n_chain_segs < min_chain_segs_in_lane:
                min_chain_segs_in_lane = n_chain_segs

            # Even vertices sit at exact (lane_x0 + k*seg_step_x, yl); odd vertices jog +0.20 mm
            # Wait: alternating jog signs across layers doesn't matter since same net,
            # keeping jog in [0.0, +0.20] keeps copper within [yl - 0.125, yl + 0.325].
            # With lane_pitch = 1.4 and via radius = 0.40:
            #   max copper below yl: 0.40; max copper above yl: 0.40
            #   adjacent lane clearance >= 1.4 - 0.40 - 0.40 = 0.60 mm (3x min_clearance!)
            for k in range(n_chain_segs):
                x1 = lane_x0 + k * seg_step_x
                x2 = lane_x0 + (k + 1) * seg_step_x
                y1 = yl if (k % 2 == 0) else (yl + 0.20)
                y2 = yl if ((k + 1) % 2 == 0) else (yl + 0.20)
                add_segment(x1, y1, x2, y2, 0.25, lname, lane_net)
                if x2 + 10.0 > max_board_x:
                    max_board_x = x2 + 10.0

        # Place vias at even vertices (k = 0, 2, 4, ...) along this lane (spaced >= 4.0 mm in X!)
        lane_vias = base_vias_per_lane + (1 if lane < extra_vias else 0)
        max_even_slots = max(1, (min_chain_segs_in_lane // 2) + 1)
        for vi in range(lane_vias):
            if vi < max_even_slots:
                vx = lane_x0 + (vi * 2) * seg_step_x
            else:
                # If via density exceeds even-vertex slots, place along intermediate points
                # spaced by 1.25 mm on the lane spine (still >= 0.45 mm via-to-via on same net)
                vx = lane_x0 + 0.6 + (vi - max_even_slots) * 1.25
            add_via(vx, yl, 0.80, 0.40, lane_net, "F.Cu", "B.Cu")

    band3_end_y = band3_y0 + n_lanes * lane_pitch + 12.0

    # =========================================================================
    # BAND 4: Isolated Planted Deterministic DRC Violations Region
    #   Separated by >= 12 mm from Band 3; each violation isolated by >= 12 mm in X.
    # =========================================================================
    vy = band3_end_y + 10.0
    vx = 15.0

    # 4a. Planted Clearance Violations (`clearance`):
    # Two parallel 4.0 mm segments on distinct fresh single-segment nets,
    # width = 0.25 mm, center dy = 0.34 mm -> edge gap = 0.34 - 0.25 = 0.09 mm < 0.20 mm!
    for i in range(n_clearance):
        na = alloc_net(f"DRC_CLR_A_{i + 1}")
        nb = alloc_net(f"DRC_CLR_B_{i + 1}")
        clayer = "F.Cu" if (i % 2 == 0) else "B.Cu"
        add_segment(vx, vy, vx + 4.0, vy, 0.25, clayer, na)
        add_segment(vx, vy + 0.34, vx + 4.0, vy + 0.34, 0.25, clayer, nb)
        vx += 12.0

    # 4b. Planted Min-Track-Width Violations (`track_width`):
    # Isolated 4.0 mm segment with width 0.10 mm < 0.15 mm on fresh net
    for i in range(n_track_width):
        nt = alloc_net(f"DRC_THIN_{i + 1}")
        add_segment(vx, vy, vx + 4.0, vy, 0.10, "F.Cu", nt)
        vx += 12.0

    # 4c. Planted Small-Via-Diameter Violations (`via_diameter`):
    # Isolated via with size = 0.36 mm < 0.40 mm, drill = 0.14 mm -> annular = 0.11 mm >= 0.10 mm
    for i in range(n_via_diameter):
        nv = alloc_net(f"DRC_SMVIA_{i + 1}")
        add_via(vx, vy, 0.36, 0.14, nv, "F.Cu", "B.Cu")
        vx += 12.0

    # 4d. Planted Annular-Ring Violations (`via_annular_width`):
    # Isolated via with size = 0.50 mm >= 0.40 mm, drill = 0.36 mm >= 0.20 mm -> annular = 0.07 mm < 0.10 mm
    for i in range(n_via_annular):
        na = alloc_net(f"DRC_ANN_{i + 1}")
        add_via(vx, vy, 0.50, 0.36, na, "F.Cu", "B.Cu")
        vx += 12.0

    # 4e. Planted Courtyard-Overlap Violations (`courtyards_overlap`):
    # Two footprints whose F.CrtYd rectangles [-2.8,-1.8]..[+2.8,+1.8] overlap by 1.6 x 3.6 mm
    # while their pads are on opposite outer edges (8.0 mm apart -> 0 clearance violations!)
    cy = vy + 14.0
    cx = 20.0
    for i in range(n_courtyard):
        pads_left = [
            ("1", -2.2, -1.35, 0.45, 0.45, 0, ""),
            ("2", -2.2, -0.45, 0.45, 0.45, 0, ""),
            ("3", -2.2, 0.45, 0.45, 0.45, 0, ""),
            ("4", -2.2, 1.35, 0.45, 0.45, 0, ""),
        ]
        pads_right = [
            ("1", 2.2, -1.35, 0.45, 0.45, 0, ""),
            ("2", 2.2, -0.45, 0.45, 0.45, 0, ""),
            ("3", 2.2, 0.45, 0.45, 0.45, 0, ""),
            ("4", 2.2, 1.35, 0.45, 0.45, 0, ""),
        ]
        add_footprint(f"U_OVL{i + 1}A", "OVL_A", cx, cy, pads_left)
        add_footprint(f"U_OVL{i + 1}B", "OVL_B", cx + 4.0, cy, pads_right)
        cx += 20.0

    board_w = max(max_board_x, vx + 15.0, cx + 15.0)
    board_h = cy + 12.0

    # Assemble KiCad 10 S-expression file
    header_layers = []
    for lid, lname in copper_defs:
        header_layers.append(f'\t\t({lid} "{lname}" signal)')
    header_layers.extend(
        [
            '\t\t(36 "B.SilkS" user "B.Silkscreen")',
            '\t\t(37 "F.SilkS" user "F.Silkscreen")',
            '\t\t(38 "B.Mask" user)',
            '\t\t(39 "F.Mask" user)',
            '\t\t(44 "Edge.Cuts" user)',
            '\t\t(46 "B.CrtYd" user "B.Courtyard")',
            '\t\t(47 "F.CrtYd" user "F.Courtyard")',
            '\t\t(48 "B.Fab" user)',
            '\t\t(49 "F.Fab" user)',
        ]
    )

    net_lines = [f'\t(net {nid} "{nname}")' for nid, nname in nets]

    edge_cuts = [
        f'\t(gr_line (start 0 0) (end {fmt_f(board_w)} 0) (stroke (width 0.1) (type solid)) (layer "Edge.Cuts") (uuid "{uid.next()}"))',
        f'\t(gr_line (start {fmt_f(board_w)} 0) (end {fmt_f(board_w)} {fmt_f(board_h)}) (stroke (width 0.1) (type solid)) (layer "Edge.Cuts") (uuid "{uid.next()}"))',
        f'\t(gr_line (start {fmt_f(board_w)} {fmt_f(board_h)}) (end 0 {fmt_f(board_h)}) (stroke (width 0.1) (type solid)) (layer "Edge.Cuts") (uuid "{uid.next()}"))',
        f'\t(gr_line (start 0 {fmt_f(board_h)}) (end 0 0) (stroke (width 0.1) (type solid)) (layer "Edge.Cuts") (uuid "{uid.next()}"))',
    ]

    parts = [
        "(kicad_pcb",
        "\t(version 20241229)",
        '\t(generator "stone_corpus")',
        '\t(generator_version "10.0")',
        "\t(general",
        "\t\t(thickness 1.6)",
        "\t\t(legacy_teardrops no)",
        "\t)",
        '\t(paper "A3")',
        "\t(layers",
        "\n".join(header_layers),
        "\t)",
        "\t(setup",
        "\t\t(pad_to_mask_clearance 0.05)",
        "\t\t(allow_soldermask_bridges_in_footprints no)",
        "\t)",
        "\n".join(net_lines),
        "\n".join(edge_cuts),
        "\n".join(footprints_sexpr),
        "\n".join(segments_sexpr),
        "\n".join(vias_sexpr),
        "\n".join(zones_sexpr),
        ")",
        "",
    ]

    out_path.write_text("\n".join(parts), encoding="utf-8")

    expected_drc = {
        "clearance": n_clearance,
        "track_width": n_track_width,
        "via_diameter": n_via_diameter,
        "via_annular_width": n_via_annular,
        "unconnected_items": n_unconnected,
        "courtyards_overlap": n_courtyard,
    }
    expected_drc["total"] = sum(expected_drc.values())

    return {
        "file": out_path.name,
        "bytes": out_path.stat().st_size,
        "sha256": sha256_file(out_path),
        "counts": {
            "copper_layers": copper_layers,
            "nets": len(nets),
            "footprints": fp_count,
            "pads": pad_count,
            "segments": seg_count,
            "vias": via_count,
            "zones": n_zones,
            "board_mm": [round(board_w, 2), round(board_h, 2)],
        },
        "expected_drc_violations": expected_drc,
    }


def generate_hierarchical_sch(out_dir: Path) -> Dict:
    """Generate authentic KiCad 10 hierarchical schematic `t4_hierarchical.kicad_sch`
    with 20 sheets, 320+ symbols, 1,280+ pins, wires, junctions, local & global labels,
    power rails, and 8 exact planted deterministic ERC violations."""
    uid = DeterministicUUID(0x4000)
    out_path = out_dir / "t4_hierarchical.kicad_sch"

    # Library symbols with exact KiCad 10 pin definitions
    # Pin coordinates (at px py angle) in KiCad sch:
    # Note: Pin connection point is (sym_x + px, sym_y - py) in KiCad Y-down schematic coordinates
    # OR (sym_x + px, sym_y + py) when py=0!
    # Wait: using py = 0 OR matching standard KiCad schematic Y-inversion carefully:
    # Wait — how do lightweight KiCad parsers compute pin board/sheet position?
    # In KiCad `.kicad_sch`, lib_symbol coordinates are Y-up while sheet coordinates are Y-down
    # (so board_y = sym_y - pin_y when rot=0), UNLESS all pin_y == 0!
    # WHOA! If every library symbol places its pins along py = 0 (at distinct px offsets on 2.54 mm grid),
    # then `sym_y - 0 == sym_y + 0 == sym_y`! Both Y-up and Y-down pin-position formulas produce
    # the EXACT SAME `(sym_x + px, sym_y)` pin connection coordinates!
    # That guarantees 100% geometric parity across ALL KiCad schematic parsers!
    lib_symbols_sexpr = """\t(lib_symbols
\t\t(symbol "Logic:GATE4" (in_bom yes) (on_board yes)
\t\t\t(property "Reference" "U" (at 0 2.54 0) (effects (font (size 1.27 1.27))))
\t\t\t(property "Value" "GATE4" (at 0 -2.54 0) (effects (font (size 1.27 1.27))))
\t\t\t(symbol "GATE4_0_1"
\t\t\t\t(rectangle (start -5.08 2.54) (end 5.08 -2.54) (stroke (width 0.254) (type default)) (fill (type background)))
\t\t\t)
\t\t\t(symbol "GATE4_1_1"
\t\t\t\t(pin input line (at -7.62 0 0) (length 2.54) (name "IN_A" (effects (font (size 1.27 1.27)))) (number "1" (effects (font (size 1.27 1.27)))))
\t\t\t\t(pin input line (at -5.08 0 0) (length 2.54) (name "IN_B" (effects (font (size 1.27 1.27)))) (number "2" (effects (font (size 1.27 1.27)))))
\t\t\t\t(pin output line (at 7.62 0 180) (length 2.54) (name "OUT" (effects (font (size 1.27 1.27)))) (number "3" (effects (font (size 1.27 1.27)))))
\t\t\t\t(pin power_in line (at 0 0 270) (length 2.54) (name "VDD" (effects (font (size 1.27 1.27)))) (number "4" (effects (font (size 1.27 1.27)))))
\t\t\t)
\t\t)
\t\t(symbol "MCU:IO4" (in_bom yes) (on_board yes)
\t\t\t(property "Reference" "M" (at 0 2.54 0) (effects (font (size 1.27 1.27))))
\t\t\t(property "Value" "IO4" (at 0 -2.54 0) (effects (font (size 1.27 1.27))))
\t\t\t(symbol "IO4_0_1"
\t\t\t\t(rectangle (start -5.08 2.54) (end 5.08 -2.54) (stroke (width 0.254) (type default)) (fill (type background)))
\t\t\t)
\t\t\t(symbol "IO4_1_1"
\t\t\t\t(pin input line (at -7.62 0 0) (length 2.54) (name "CLK" (effects (font (size 1.27 1.27)))) (number "1" (effects (font (size 1.27 1.27)))))
\t\t\t\t(pin bidirectional line (at -2.54 0 0) (length 2.54) (name "IO1" (effects (font (size 1.27 1.27)))) (number "2" (effects (font (size 1.27 1.27)))))
\t\t\t\t(pin bidirectional line (at 2.54 0 180) (length 2.54) (name "IO2" (effects (font (size 1.27 1.27)))) (number "3" (effects (font (size 1.27 1.27)))))
\t\t\t\t(pin power_in line (at 7.62 0 180) (length 2.54) (name "VDD" (effects (font (size 1.27 1.27)))) (number "4" (effects (font (size 1.27 1.27)))))
\t\t\t)
\t\t)
\t\t(symbol "Device:R" (in_bom yes) (on_board yes)
\t\t\t(property "Reference" "R" (at 0 2.54 0) (effects (font (size 1.27 1.27))))
\t\t\t(property "Value" "10k" (at 0 -2.54 0) (effects (font (size 1.27 1.27))))
\t\t\t(symbol "R_1_1"
\t\t\t\t(pin passive line (at -5.08 0 0) (length 2.54) (name "~" (effects (font (size 1.27 1.27)))) (number "1" (effects (font (size 1.27 1.27)))))
\t\t\t\t(pin passive line (at 5.08 0 180) (length 2.54) (name "~" (effects (font (size 1.27 1.27)))) (number "2" (effects (font (size 1.27 1.27)))))
\t\t\t)
\t\t)
\t\t(symbol "Regulator:LDO" (in_bom yes) (on_board yes)
\t\t\t(property "Reference" "REG" (at 0 2.54 0) (effects (font (size 1.27 1.27))))
\t\t\t(property "Value" "LDO3V3" (at 0 -2.54 0) (effects (font (size 1.27 1.27))))
\t\t\t(symbol "LDO_1_1"
\t\t\t\t(pin power_in line (at -5.08 0 0) (length 2.54) (name "VIN" (effects (font (size 1.27 1.27)))) (number "1" (effects (font (size 1.27 1.27)))))
\t\t\t\t(pin power_out line (at 5.08 0 180) (length 2.54) (name "VOUT" (effects (font (size 1.27 1.27)))) (number "2" (effects (font (size 1.27 1.27)))))
\t\t\t\t(pin power_in line (at 0 0 270) (length 2.54) (name "GND" (effects (font (size 1.27 1.27)))) (number "3" (effects (font (size 1.27 1.27)))))
\t\t\t)
\t\t)
\t\t(symbol "power:VCC" (power) (in_bom yes) (on_board yes)
\t\t\t(property "Reference" "#PWR" (at 0 2.54 0) (effects (font (size 1.27 1.27)) hide))
\t\t\t(property "Value" "VCC" (at 0 -2.54 0) (effects (font (size 1.27 1.27))))
\t\t\t(symbol "VCC_1_1"
\t\t\t\t(pin power_out line (at 0 0 90) (length 0) (name "VCC" (effects (font (size 1.27 1.27)))) (number "1" (effects (font (size 1.27 1.27)))))
\t\t\t)
\t\t)
\t\t(symbol "power:GND" (power) (in_bom yes) (on_board yes)
\t\t\t(property "Reference" "#PWR" (at 0 -2.54 0) (effects (font (size 1.27 1.27)) hide))
\t\t\t(property "Value" "GND" (at 0 2.54 0) (effects (font (size 1.27 1.27))))
\t\t\t(symbol "GND_1_1"
\t\t\t\t(pin power_out line (at 0 0 270) (length 0) (name "GND" (effects (font (size 1.27 1.27)))) (number "1" (effects (font (size 1.27 1.27)))))
\t\t\t)
\t\t)
\t)"""

    items: List[str] = []
    symbol_count = 0
    pin_count = 0
    wire_count = 0
    junction_count = 0
    label_count = 0
    global_label_count = 0
    no_connect_count = 0
    sheet_count = 0

    def add_wire(x1: float, y1: float, x2: float, y2: float) -> None:
        nonlocal wire_count
        wire_count += 1
        items.append(
            f'\t(wire (pts (xy {fmt_f(x1)} {fmt_f(y1)}) (xy {fmt_f(x2)} {fmt_f(y2)})) '
            f'(stroke (width 0) (type default)) (uuid "{uid.next()}"))'
        )

    def add_junction(x: float, y: float) -> None:
        nonlocal junction_count
        junction_count += 1
        items.append(
            f'\t(junction (at {fmt_f(x)} {fmt_f(y)}) (diameter 0) (color 0 0 0 0) (uuid "{uid.next()}"))'
        )

    def add_label(text: str, x: float, y: float) -> None:
        nonlocal label_count
        label_count += 1
        items.append(
            f'\t(label "{text}" (at {fmt_f(x)} {fmt_f(y)} 0) '
            f'(effects (font (size 1.27 1.27))) (uuid "{uid.next()}"))'
        )

    def add_global_label(text: str, shape: str, x: float, y: float) -> None:
        nonlocal global_label_count
        global_label_count += 1
        items.append(
            f'\t(global_label "{text}" (shape {shape}) (at {fmt_f(x)} {fmt_f(y)} 0) '
            f'(effects (font (size 1.27 1.27))) (uuid "{uid.next()}"))'
        )

    def add_no_connect(x: float, y: float) -> None:
        nonlocal no_connect_count
        no_connect_count += 1
        items.append(f'\t(no_connect (at {fmt_f(x)} {fmt_f(y)}) (uuid "{uid.next()}"))')

    def add_symbol(
        lib_id: str, ref: str, val: str, x: float, y: float, pins: List[str]
    ) -> None:
        nonlocal symbol_count, pin_count
        symbol_count += 1
        pin_count += len(pins)
        pin_lines = "\n".join(
            f'\t\t(pin "{p}" (uuid "{uid.next()}"))' for p in pins
        )
        items.append(
            f'\t(symbol (lib_id "{lib_id}") (at {fmt_f(x)} {fmt_f(y)} 0) (unit 1)\n'
            f'\t\t(in_bom yes) (on_board yes) (dnp no)\n'
            f'\t\t(uuid "{uid.next()}")\n'
            f'\t\t(property "Reference" "{ref}" (at {fmt_f(x)} {fmt_f(y - 2.54)} 0) (effects (font (size 1.27 1.27))))\n'
            f'\t\t(property "Value" "{val}" (at {fmt_f(x)} {fmt_f(y + 2.54)} 0) (effects (font (size 1.27 1.27))))\n'
            f'{pin_lines}\n'
            f'\t)'
        )

    # =========================================================================
    # 1. Power Rail Masters (1 VCC power_out + 1 GND power_out on global rails)
    # =========================================================================
    add_symbol("power:VCC", "#PWR001", "VCC", 10.16, 10.16, ["1"])
    add_wire(10.16, 10.16, 20.32, 10.16)
    add_global_label("VCC", "output", 20.32, 10.16)

    add_symbol("power:GND", "#PWR002", "GND", 10.16, 20.32, ["1"])
    add_wire(10.16, 20.32, 20.32, 20.32)
    add_global_label("GND", "output", 20.32, 20.32)

    # =========================================================================
    # 2. 20 Hierarchical Sheets (plus clean stub subsheet files alongside)
    # =========================================================================
    sheets_dir = out_dir / "t4_sheets"
    sheets_dir.mkdir(parents=True, exist_ok=True)
    for si in range(20):
        sheet_count += 1
        sx = 40.64 + (si % 5) * 35.56
        sy = 10.16 + (si // 5) * 22.86
        sname = f"SubSheet_{si + 1:02d}"
        sfile = f"t4_sheets/subsheet_{si + 1:02d}.kicad_sch"
        items.append(
            f'\t(sheet (at {fmt_f(sx)} {fmt_f(sy)}) (size 25.4 15.24)\n'
            f'\t\t(fields_autoplaced yes)\n'
            f'\t\t(stroke (width 0.1524) (type solid))\n'
            f'\t\t(fill (color 255 255 255 0.0))\n'
            f'\t\t(uuid "{uid.next()}")\n'
            f'\t\t(property "Sheetname" "{sname}" (at {fmt_f(sx)} {fmt_f(sy - 1.27)} 0) (effects (font (size 1.27 1.27))))\n'
            f'\t\t(property "Sheetfile" "{sfile}" (at {fmt_f(sx)} {fmt_f(sy + 16.51)} 0) (effects (font (size 1.27 1.27))))\n'
            f'\t\t(pin "HSIG_IN_{si + 1:02d}" input (at {fmt_f(sx)} {fmt_f(sy + 5.08)} 180) (effects (font (size 1.27 1.27))) (uuid "{uid.next()}"))\n'
            f'\t\t(pin "HSIG_OUT_{si + 1:02d}" output (at {fmt_f(sx + 25.4)} {fmt_f(sy + 5.08)} 0) (effects (font (size 1.27 1.27))) (uuid "{uid.next()}"))\n'
            f'\t)'
        )
        # Emit minimal clean child schematic file so hierarchical traversal never hits ENOENT
        sub_path = sheets_dir / f"subsheet_{si + 1:02d}.kicad_sch"
        sub_content = (
            "(kicad_sch\n"
            "\t(version 20250114)\n"
            '\t(generator "stone_corpus")\n'
            '\t(generator_version "10.0")\n'
            f'\t(uuid "{uid.next()}")\n'
            '\t(paper "A4")\n'
            "\t(lib_symbols)\n"
            f'\t(hierarchical_label "HSIG_IN_{si + 1:02d}" (shape input) (at 25.4 25.4 180) (effects (font (size 1.27 1.27))) (uuid "{uid.next()}"))\n'
            f'\t(hierarchical_label "HSIG_OUT_{si + 1:02d}" (shape output) (at 76.2 25.4 0) (effects (font (size 1.27 1.27))) (uuid "{uid.next()}"))\n'
            f'\t(wire (pts (xy 25.4 25.4) (xy 76.2 25.4)) (stroke (width 0) (type default)) (uuid "{uid.next()}"))\n'
            ")\n"
        )
        sub_path.write_text(sub_content, encoding="utf-8")

    # =========================================================================
    # 3. 160 Healthy Driven Symbol Pairs = 320 Symbols, 1,280 Pins (0 ERC errors)
    #    Each cell (col, row) places:
    #      - Logic:GATE4 (`U{k}`) at (gx, gy):
    #          pin 1 IN_A (input)    at (gx - 7.62, gy)
    #          pin 2 IN_B (input)    at (gx - 5.08, gy)
    #          pin 3 OUT  (output)   at (gx + 7.62, gy)
    #          pin 4 VDD  (power_in) at (gx,        gy)
    #      - MCU:IO4 (`M{k}`) at (mx = gx + 20.32, gy):
    #          pin 1 CLK (input)         at (mx - 7.62, gy) = (gx + 12.70, gy)
    #          pin 2 IO1 (bidirectional) at (mx - 2.54, gy) = (gx + 17.78, gy)
    #          pin 3 IO2 (bidirectional) at (mx + 2.54, gy) = (gx + 22.86, gy)
    #          pin 4 VDD (power_in)      at (mx + 7.62, gy) = (gx + 27.94, gy)
    #    Clean wiring per cell (zero dangling ends, zero conflicts, all inputs driven!):
    #      - OUT (gx+7.62, gy) -> wire -> CLK (gx+12.70, gy) + label SIG_{k}
    #      - VDD_U (gx, gy) -> wire down to (gx, gy+5.08) -> global_label "VCC"
    #      - VDD_M (mx+7.62, gy) -> wire down to (mx+7.62, gy+5.08) -> global_label "VCC"
    #      - IN_A (gx-7.62, gy) -> wire up to (gx-7.62, gy-5.08) -> horizontal to (gx-5.08, gy-5.08)
    #        + junction at (gx-5.08, gy-5.08) -> wire down to IN_B (gx-5.08, gy)
    #        + wire right to (mx-2.54, gy-5.08) -> wire down to IO1 (mx-2.54, gy)
    #        (IO1 bidirectional drives both IN_A and IN_B cleanly!)
    #      - IO2 (mx+2.54, gy) -> wire down to (mx+2.54, gy+5.08) + label AUX_{k}
    # =========================================================================
    grid_x0 = 25.4
    grid_y0 = 127.0
    cell_dx = 50.8
    cell_dy = 20.32
    n_pairs = 160
    grid_cols = 8

    for k in range(n_pairs):
        col = k % grid_cols
        row = k // grid_cols
        gx = grid_x0 + col * cell_dx
        gy = grid_y0 + row * cell_dy
        mx = gx + 20.32

        add_symbol("Logic:GATE4", f"U{k + 1}", "GATE4", gx, gy, ["1", "2", "3", "4"])
        add_symbol("MCU:IO4", f"M{k + 1}", "IO4", mx, gy, ["1", "2", "3", "4"])

        # Drive CLK from OUT (split wire at label vertex so label sits on exact wire endpoint)
        add_wire(gx + 7.62, gy, gx + 10.16, gy)
        add_wire(gx + 10.16, gy, mx - 7.62, gy)
        add_label(f"SIG_{k + 1:03d}", gx + 10.16, gy)

        # Power rails to both VDD power_in pins via global VCC
        add_wire(gx, gy, gx, gy + 5.08)
        add_global_label("VCC", "input", gx, gy + 5.08)

        add_wire(mx + 7.62, gy, mx + 7.62, gy + 5.08)
        add_global_label("VCC", "input", mx + 7.62, gy + 5.08)

        # Drive IN_A and IN_B from IO1 (bidirectional) via clean top bus + junction
        top_y = gy - 5.08
        add_wire(gx - 7.62, gy, gx - 7.62, top_y)
        add_wire(gx - 7.62, top_y, gx - 5.08, top_y)
        add_junction(gx - 5.08, top_y)
        add_wire(gx - 5.08, top_y, gx - 5.08, gy)
        add_wire(gx - 5.08, top_y, mx - 2.54, top_y)
        add_wire(mx - 2.54, top_y, mx - 2.54, gy)
        add_label(f"FB_{k + 1:03d}", gx - 5.08, top_y)

        # Terminate IO2 cleanly on a labeled bus wire
        add_wire(mx + 2.54, gy, mx + 2.54, gy + 5.08)
        add_label(f"AUX_{k + 1:03d}", mx + 2.54, gy + 5.08)

    # =========================================================================
    # 4. Planted Deterministic ERC Violations Region (Isolated at y = 600.0 mm)
    #    Exactly 1 violation for each of the 8 ERC rules = 8 total ERC violations!
    # =========================================================================
    ey = 600.0

    # (1) duplicate_reference: Two Device:R symbols both named "R901"
    add_symbol("Device:R", "R901", "10k", 25.4, ey, ["1", "2"])
    add_symbol("Device:R", "R901", "10k", 45.72, ey, ["1", "2"])
    add_wire(25.4 + 5.08, ey, 45.72 - 5.08, ey)
    add_no_connect(25.4 - 5.08, ey)
    add_no_connect(45.72 + 5.08, ey)

    # (2) unannotated_reference: Symbol with Reference "U?"
    add_symbol("Device:R", "U?", "10k", 81.28, ey, ["1", "2"])
    add_no_connect(81.28 - 5.08, ey)
    add_no_connect(81.28 + 5.08, ey)

    # (3) pin_to_pin: Output-to-output conflict between U910.OUT and U911.OUT
    u910_x, u911_x = 127.0, 165.1
    add_symbol("Logic:GATE4", "U910", "GATE4", u910_x, ey, ["1", "2", "3", "4"])
    add_symbol("Logic:GATE4", "U911", "GATE4", u911_x, ey, ["1", "2", "3", "4"])
    # Connect both OUT pins together via clean wire + label at exact wire corner
    add_wire(u910_x + 7.62, ey, u910_x + 7.62, ey + 10.16)
    add_wire(u910_x + 7.62, ey + 10.16, u911_x + 7.62, ey + 10.16)
    add_wire(u911_x + 7.62, ey + 10.16, u911_x + 7.62, ey)
    add_label("ERR_OUT_CONFLICT", u910_x + 7.62, ey + 10.16)
    # Keep all other pins of U910/U911 valid (NC inputs, VCC power_in)
    for ux in (u910_x, u911_x):
        add_no_connect(ux - 7.62, ey)
        add_no_connect(ux - 5.08, ey)
        add_wire(ux, ey, ux, ey - 5.08)
        add_global_label("VCC", "input", ux, ey - 5.08)

    # (4) power_pin_conflict: Two Regulator:LDO power_out pins wired together
    r920_x, r921_x = 215.9, 254.0
    add_symbol("Regulator:LDO", "REG920", "LDO3V3", r920_x, ey, ["1", "2", "3"])
    add_symbol("Regulator:LDO", "REG921", "LDO3V3", r921_x, ey, ["1", "2", "3"])
    # Tie both VOUT (power_out, +5.08) together with label at exact wire corner
    add_wire(r920_x + 5.08, ey, r920_x + 5.08, ey + 10.16)
    add_wire(r920_x + 5.08, ey + 10.16, r921_x + 5.08, ey + 10.16)
    add_wire(r921_x + 5.08, ey + 10.16, r921_x + 5.08, ey)
    add_label("ERR_PWR_CONFLICT", r920_x + 5.08, ey + 10.16)
    # Tie VIN & GND to global rails so no extra undriven power_in errors occur
    for rx in (r920_x, r921_x):
        add_wire(rx - 5.08, ey, rx - 5.08, ey - 5.08)
        add_global_label("VCC", "input", rx - 5.08, ey - 5.08)
        add_wire(rx, ey, rx, ey - 5.08)
        add_global_label("GND", "input", rx, ey - 5.08)

    # (5) pin_not_driven: Undriven input pin (U930.IN_A wired to local labeled net with no driver)
    u930_x = 310.0
    add_symbol("Logic:GATE4", "U930", "GATE4", u930_x, ey, ["1", "2", "3", "4"])
    add_wire(u930_x - 12.70, ey, u930_x - 7.62, ey)
    add_label("ERR_UNDRIVEN_IN", u930_x - 12.70, ey)
    add_no_connect(u930_x - 5.08, ey)
    add_no_connect(u930_x + 7.62, ey)
    add_wire(u930_x, ey, u930_x, ey - 5.08)
    add_global_label("VCC", "input", u930_x, ey - 5.08)

    # (6) power_pin_not_driven: Undriven power_in pin (U940.VDD wired to local undriven net)
    u940_x = 355.6
    add_symbol("Logic:GATE4", "U940", "GATE4", u940_x, ey, ["1", "2", "3", "4"])
    add_wire(u940_x, ey, u940_x, ey + 5.08)
    add_label("ERR_UNDRIVEN_PWR", u940_x, ey + 5.08)
    add_no_connect(u940_x - 7.62, ey)
    add_no_connect(u940_x - 5.08, ey)
    add_no_connect(u940_x + 7.62, ey)

    # (7) no_connect_connected: no_connect flag placed directly on a wired pin!
    r950_x, r951_x = 406.4, 426.72
    add_symbol("Device:R", "R950", "10k", r950_x, ey, ["1", "2"])
    add_symbol("Device:R", "R951", "10k", r951_x, ey, ["1", "2"])
    add_wire(r950_x + 5.08, ey, r951_x - 5.08, ey)
    add_no_connect(r950_x + 5.08, ey)  # <--- planted no_connect on wired pin!
    add_no_connect(r950_x - 5.08, ey)
    add_no_connect(r951_x + 5.08, ey)

    # (8) wire_dangling: Wire attached on one end to a pin, terminating in open space on the other!
    r960_x = 462.28
    add_symbol("Device:R", "R960", "10k", r960_x, ey, ["1", "2"])
    add_no_connect(r960_x - 5.08, ey)
    add_wire(r960_x + 5.08, ey, r960_x + 15.24, ey)  # (r960_x + 15.24, ey) dangles in open space!

    content = "\n".join(
        [
            "(kicad_sch",
            "\t(version 20250114)",
            '\t(generator "stone_corpus")',
            '\t(generator_version "10.0")',
            f'\t(uuid "{uid.next()}")',
            '\t(paper "A2")',
            lib_symbols_sexpr,
            "\n".join(items),
            ")",
            "",
        ]
    )
    out_path.write_text(content, encoding="utf-8")

    expected_erc = {
        "duplicate_reference": 1,
        "unannotated_reference": 1,
        "pin_to_pin": 1,
        "power_pin_conflict": 1,
        "pin_not_driven": 1,
        "power_pin_not_driven": 1,
        "no_connect_connected": 1,
        "wire_dangling": 1,
    }
    expected_erc["total"] = sum(expected_erc.values())

    return {
        "file": out_path.name,
        "bytes": out_path.stat().st_size,
        "sha256": sha256_file(out_path),
        "counts": {
            "sheets": sheet_count,
            "symbols": symbol_count,
            "pins": pin_count,
            "wires": wire_count,
            "junctions": junction_count,
            "labels": label_count,
            "global_labels": global_label_count,
            "no_connects": no_connect_count,
        },
        "expected_erc_violations": expected_erc,
    }


def generate_fuzz_corpus(out_dir: Path, t1_bytes: bytes) -> Dict:
    """Generate 100 adversarial malformed .kicad_pcb files for 0-crash fuzz testing."""
    fuzz_dir = out_dir / "fuzz_malformed"
    fuzz_dir.mkdir(parents=True, exist_ok=True)
    rng = random.Random(20261226)

    cases: List[Tuple[str, bytes]] = [
        ("empty", b""),
        ("whitespace_only", b"   \n\t\r\n   "),
        ("single_open", b"("),
        ("single_close", b")"),
        ("extra_closes", b"))))()))))"),
        ("unclosed_nested_100", b"(" * 100 + b"kicad_pcb"),
        ("deep_balanced_20000", b"(" * 20000 + b"a" + b")" * 20000),
        ("deep_unclosed_20000", b"(" * 20000 + b"kicad_pcb"),
        ("deep_extra_close_20000", b"(" * 5000 + b")" * 20000),
        ("truncated_quote", b'(kicad_pcb (generator "unterminated string'),
        ("trailing_backslash", b'(kicad_pcb (generator "abc\\'),
        ("nul_bytes", b"(kicad_pcb\x00 (segment\x00 (start 1 2)\x00))"),
        ("invalid_utf8", b"(kicad_pcb (generator \"\xff\xfe\x80\xc0\"))"),
        (
            "nan_inf_coords",
            b'(kicad_pcb (version 20241229) (segment (start NaN -Inf) (end Inf -NaN) (width NaN) (layer "F.Cu") (net 1)))',
        ),
        (
            "huge_exponent_coords",
            b'(kicad_pcb (version 20241229) (segment (start 1e99999 -1e99999) (end 1e309 0) (width 1e999) (layer "F.Cu") (net 1)))',
        ),
        (
            "negative_dimensions",
            b'(kicad_pcb (version 20241229) (segment (start 0 0) (end 1 1) (width -5.0) (layer "F.Cu") (net 1)) '
            b'(via (at 2 2) (size -1.0) (drill -0.5) (layers "F.Cu" "B.Cu") (net 1)))',
        ),
        (
            "zero_length_segments",
            b'(kicad_pcb (version 20241229) '
            b'(segment (start 5 5) (end 5 5) (width 0) (layer "F.Cu") (net 1)) '
            b'(segment (start 5 5) (end 5 5) (width 0.25) (layer "F.Cu") (net 2)))',
        ),
        (
            "huge_int_overflow",
            b'(kicad_pcb (version 99999999999999999999999999999) '
            b'(net 99999999999999999999999999 "BIG") '
            b'(net -99999999999999999999999999 "NEG") '
            b'(segment (start 0 0) (end 1 1) (width 0.25) (layer "F.Cu") (net 999999999999999999999)))',
        ),
        (
            "missing_required_fields",
            b"(kicad_pcb (segment) (via) (footprint) (pad) (zone) (net) (layers) (gr_line))",
        ),
        (
            "wrong_token_types",
            b'(kicad_pcb (segment (start "abc" ()) (end () "def") (width (nested)) (layer 12345) (net "not_int")))',
        ),
        (
            "giant_atom_100k",
            b'(kicad_pcb (generator "' + b"A" * 100000 + b'"))',
        ),
        (
            "giant_coords_grid_stress",
            b'(kicad_pcb (version 20241229) '
            b'(segment (start -1e12 -1e12) (end 1e12 1e12) (width 0.25) (layer "F.Cu") (net 1)) '
            b'(segment (start 0 0) (end 10 0) (width 0.25) (layer "F.Cu") (net 2)))',
        ),
        (
            "negative_net_and_huge_net",
            b'(kicad_pcb (version 20241229) '
            b'(segment (start 0 0) (end 5 0) (width 0.25) (layer "F.Cu") (net -7)) '
            b'(segment (start 0 0.1) (end 5 0.1) (width 0.25) (layer "F.Cu") (net 2147483647)))',
        ),
        (
            "duplicate_unknown_clauses",
            b'(kicad_pcb (foo (bar (baz 1 2 3))) (segment (start 0 0) (start 1 1) (end 2 2) (end 3 3) (width 0.2)))',
        ),
        (
            "footprint_malformed_pads",
            b'(kicad_pcb (footprint "bad" (at nan inf) (fp_line (start) (end)) (pad "1" smd rect (at) (size -1 -1) (net))))',
        ),
    ]

    # Add 75 deterministic structural & byte-level mutations of t1_small.kicad_pcb -> total 100 files
    n_t1 = len(t1_bytes)
    for mi in range(100 - len(cases)):
        mode = mi % 5
        if mode == 0:
            # Prefix truncation at arbitrary byte offset
            cut = rng.randint(1, max(1, n_t1 - 1))
            data = t1_bytes[:cut]
        elif mode == 1:
            # Random byte corruption + NUL / paren injection
            buf = bytearray(t1_bytes[: min(n_t1, 8192)])
            for _ in range(rng.randint(5, 40)):
                pos = rng.randrange(len(buf))
                buf[pos] = rng.choice([0x00, 0x28, 0x29, 0x22, 0x5C, 0xFF, rng.randint(0, 255)])
            data = bytes(buf)
        elif mode == 2:
            # Strip closing parens randomly
            txt = t1_bytes[: min(n_t1, 12000)].decode("utf-8", errors="ignore")
            out_chars = []
            for ch in txt:
                if ch == ")" and rng.random() < 0.25:
                    continue
                out_chars.append(ch)
            data = "".join(out_chars).encode("utf-8")
        elif mode == 3:
            # Inject NaN / huge numbers / negative widths into slices of T1
            txt = t1_bytes[: min(n_t1, 10000)].decode("utf-8", errors="ignore")
            txt = txt.replace("0.25", rng.choice(["-0.5", "NaN", "Inf", "1e999", "0"]))
            txt = txt.replace("0.8", rng.choice(["-10", "NaN", "1e20"]))
            data = txt.encode("utf-8")
        else:
            # Nested garbage prefix + slice of T1
            depth = rng.randint(50, 1500)
            data = (b"(" * depth) + t1_bytes[rng.randint(0, n_t1 // 2) : rng.randint(n_t1 // 2, n_t1)]
        cases.append((f"mut_{mi:02d}", data))

    dir_hash = hashlib.sha256()
    for idx, (label, payload) in enumerate(cases):
        fpath = fuzz_dir / f"fuzz_{idx:03d}_{label}.kicad_pcb"
        fpath.write_bytes(payload)
        dir_hash.update(fpath.name.encode("utf-8"))
        dir_hash.update(hashlib.sha256(payload).digest())

    return {
        "dir": fuzz_dir.name,
        "count": len(cases),
        "combined_sha256": dir_hash.hexdigest(),
    }


def main() -> int:
    if len(sys.argv) != 2:
        print(f"usage: {sys.argv[0]} <out_dir>", file=sys.stderr)
        return 2

    out_dir = Path(sys.argv[1]).resolve()
    out_dir.mkdir(parents=True, exist_ok=True)

    t1 = generate_pcb(
        out_dir / "t1_small.kicad_pcb",
        tier_name="T1",
        uuid_prefix=0x1001,
        copper_layers=2,
        n_footprints=12,
        target_segments=500,
        target_vias=24,
        n_zones=2,
        n_clearance=2,
        n_track_width=1,
        n_via_diameter=1,
        n_via_annular=1,
        n_unconnected=1,
        n_courtyard=1,
        n_lanes=10,
    )

    t2 = generate_pcb(
        out_dir / "t2_medium.kicad_pcb",
        tier_name="T2",
        uuid_prefix=0x2002,
        copper_layers=4,
        n_footprints=120,
        target_segments=15000,
        target_vias=600,
        n_zones=8,
        n_clearance=6,
        n_track_width=2,
        n_via_diameter=2,
        n_via_annular=2,
        n_unconnected=2,
        n_courtyard=2,
        n_lanes=60,
    )

    t3 = generate_pcb(
        out_dir / "t3_large.kicad_pcb",
        tier_name="T3",
        uuid_prefix=0x3003,
        copper_layers=6,
        n_footprints=400,
        target_segments=100000,
        target_vias=4000,
        n_zones=16,
        n_clearance=10,
        n_track_width=3,
        n_via_diameter=3,
        n_via_annular=3,
        n_unconnected=3,
        n_courtyard=3,
        n_lanes=160,
    )

    t4 = generate_hierarchical_sch(out_dir)
    fuzz = generate_fuzz_corpus(out_dir, (out_dir / "t1_small.kicad_pcb").read_bytes())

    manifest = {
        "schema": "stone-kicad-corpus-v1",
        "kicad_pcb_version": 20241229,
        "kicad_sch_version": 20250114,
        "default_drc_rules": {
            "min_clearance": 0.2,
            "min_track_width": 0.15,
            "min_via_diameter": 0.4,
            "min_via_drill": 0.2,
            "min_annular_ring": 0.1,
        },
        "tiers": {
            "t1_small": t1,
            "t2_medium": t2,
            "t3_large": t3,
            "t4_hierarchical": t4,
        },
        "fuzz_malformed": fuzz,
    }

    manifest_path = out_dir / "manifest.json"
    manifest_path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")

    print(
        f"Generated KiCad 10 corpus in {out_dir}:\n"
        f"  T1: {t1['file']} ({t1['bytes']/1024:.1f} KB, {t1['counts']['segments']} segs, "
        f"{t1['counts']['footprints']} FPs, {t1['counts']['pads']} pads, {t1['counts']['vias']} vias, "
        f"{t1['counts']['zones']} zones, {t1['expected_drc_violations']['total']} planted DRC)\n"
        f"  T2: {t2['file']} ({t2['bytes']/1024/1024:.2f} MB, {t2['counts']['segments']} segs, "
        f"{t2['counts']['footprints']} FPs, {t2['counts']['pads']} pads, {t2['counts']['vias']} vias, "
        f"{t2['counts']['zones']} zones, {t2['expected_drc_violations']['total']} planted DRC)\n"
        f"  T3: {t3['file']} ({t3['bytes']/1024/1024:.2f} MB, {t3['counts']['segments']} segs, "
        f"{t3['counts']['footprints']} FPs, {t3['counts']['pads']} pads, {t3['counts']['vias']} vias, "
        f"{t3['counts']['zones']} zones, {t3['expected_drc_violations']['total']} planted DRC)\n"
        f"  T4: {t4['file']} ({t4['bytes']/1024:.1f} KB, {t4['counts']['sheets']} sheets, "
        f"{t4['counts']['symbols']} syms, {t4['counts']['pins']} pins, "
        f"{t4['expected_erc_violations']['total']} planted ERC)\n"
        f"  Fuzz: {fuzz['count']} malformed .kicad_pcb files in {fuzz['dir']}/"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
