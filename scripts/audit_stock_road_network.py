"""Audit the USA ROM's authored road graph without launching or changing the game.

The report contains topology statistics, not ROM records or course coordinates.
The native loader is 8005A360; 80066BA4/8005A8B8 consume its endpoint links.
"""
from __future__ import annotations

import argparse
from collections import Counter, deque
import json
import math
from pathlib import Path
import struct

from mk64_importer.common import RR64_SHA256, digest, read_rom, require

ROM_OFFSET = 0xAA4C0
BLOCK_BYTES = 0x10400
RECORD_OFFSET = 0x408


def audit(block: bytes) -> dict:
    require(len(block) >= RECORD_OFFSET, "Truncated road header")
    endpoint_count = struct.unpack_from(">I", block)[0]
    record_count = struct.unpack_from(">I", block, 0x404)[0]
    require(0 < endpoint_count <= 512 and endpoint_count % 2 == 0,
            "Invalid road endpoint count")
    require(0 < record_count <= (len(block) - RECORD_OFFSET) // 16,
            "Truncated road records")
    endpoints = struct.unpack_from(f">{endpoint_count}h", block, 4)
    records = [block[RECORD_OFFSET + i * 16:RECORD_OFFSET + (i + 1) * 16]
               for i in range(record_count)]
    links, chains, points = {}, [], {}
    previous_end = -2
    for chain in range(endpoint_count // 2):
        start, end = endpoints[2 * chain:2 * chain + 2]
        require(start == previous_end + 3 and start < end < record_count - 1
                and (end - start) % 2 == 0, "Invalid road chain extent")
        require(records[start][0] == 2 and records[end][0] == 3,
                "Invalid road endpoint kind")
        for index in range(start, end + 1):
            record = records[index]
            expected = 2 if index == start else 3 if index == end else (
                4 if (index - start) % 2 else 1)
            require(record[0] == expected, "Invalid road curve kind")
            points[index] = struct.unpack_from(">2f", record, 8)
            require(all(math.isfinite(v) for v in points[index]),
                    "Nonfinite road coordinate")
        for endpoint, metadata in ((2 * chain, start - 1), (2 * chain + 1, end + 1)):
            require(records[metadata][0] == 5, "Invalid road link kind")
            values = struct.unpack_from(">4h", records[metadata], 2)
            require(all(value == -1 or 0 <= value < endpoint_count for value in values),
                    "Invalid road link index")
            choices = [value for value in values if value != -1]
            require(len(choices) == len(set(choices)), "Duplicate road link")
            links[endpoint] = choices
        lengths = []
        for index in range(start, end, 2):
            a, control, b = (points[index + offset] for offset in (0, 1, 2))
            first = tuple((x + y) * .5 for x, y in zip(a, control))
            second = tuple((x + y) * .5 for x, y in zip(b, control))
            length = math.dist(a, first) + math.dist(first, second) + math.dist(second, b)
            require(length > 0, "Degenerate road curve")
            lengths.append(length)
        chains.append({
            "chain": chain,
            "curves": len(lengths),
            "polyline_length": sum(lengths),
            "traffic_blocked_controls": [i for i in range(start + 1, end, 2)
                                         if struct.unpack_from(">H", records[i], 2)[0] & 2],
            "zero_width_records": [i for i in range(start, end + 1)
                                   if not records[i][4] or not records[i][5]],
        })
        previous_end = end
    require(previous_end + 2 == record_count, "Unaccounted road records")
    gaps = []
    for endpoint, choices in links.items():
        for target in choices:
            require(endpoint in links[target], "Nonreciprocal road link")
            gaps.append(math.dist(points[endpoints[endpoint]], points[endpoints[target]]))
    pending, components = set(range(len(chains))), []
    while pending:
        queue, component = [min(pending)], set()
        while queue:
            chain = queue.pop()
            if chain in component:
                continue
            component.add(chain)
            queue.extend(target // 2 for endpoint in (chain * 2, chain * 2 + 1)
                         for target in links[endpoint])
        pending -= component
        components.append(sorted(component))

    # These exclusions retain known native restrictions; they do not certify collision support.
    eligible = {c["chain"] for c in chains
                if not c["traffic_blocked_controls"] and not c["zero_width_records"]}
    loop = []
    for seed in sorted(eligible):
        entry = seed * 2
        queue = deque([(entry, [entry])])
        visited = {entry}
        while queue and not loop:
            current, path = queue.popleft()
            for target in links[current ^ 1]:
                if target == entry and len(path) >= 2:
                    loop = path
                    break
                if (target // 2 in eligible and target not in visited
                        and all(value // 2 != target // 2 for value in path)):
                    visited.add(target)
                    queue.append((target, path + [target]))
        if loop:
            break
    junctions, spawn_rejected = [], []
    for position, entry in enumerate(loop):
        exit_endpoint, target = entry ^ 1, loop[(position + 1) % len(loop)]
        source_record, target_record = endpoints[exit_endpoint], endpoints[target]
        direction, next_direction = (1 if entry % 2 == 0 else -1), (1 if target % 2 == 0 else -1)
        incoming = tuple(a - b for a, b in zip(points[source_record], points[source_record - direction]))
        outgoing = tuple(a - b for a, b in zip(points[target_record + next_direction], points[target_record]))
        denominator = math.hypot(*incoming) * math.hypot(*outgoing)
        angle = None if denominator == 0 else math.degrees(math.acos(max(-1, min(1,
            sum(a * b for a, b in zip(incoming, outgoing)) / denominator))))
        source_widths, target_widths = records[source_record][4:6], records[target_record][4:6]
        if direction < 0:
            source_widths = source_widths[::-1]
        if next_direction < 0:
            target_widths = target_widths[::-1]
        junctions.append({
            "exit_endpoint": exit_endpoint, "entry_endpoint": target,
            "center_gap": math.dist(points[source_record], points[target_record]),
            "tangent_angle_degrees": angle,
            "travel_side_width_byte_deltas": [b - a for a, b in zip(source_widths, target_widths)],
        })
        start, end = endpoints[entry & ~1: (entry & ~1) + 2]
        spawn_rejected.extend(index for index in range(start, end, 2)
                              if records[index][0] != 1 and records[index + 2][0] != 1)
    return {
        "endpoint_count": endpoint_count,
        "record_count": record_count,
        "record_kinds": dict(sorted(Counter(record[0] for record in records).items())),
        "chain_count": len(chains),
        "curve_count": sum(c["curves"] for c in chains),
        "directed_link_count": len(gaps),
        "all_links_reciprocal": True,
        "maximum_link_center_gap": max(gaps, default=0),
        "components": components,
        "polyline_length_total": sum(c["polyline_length"] for c in chains),
        "restricted_chains": [c for c in chains if c["chain"] not in eligible],
        "candidate_loop_entry_endpoints": loop,
        "candidate_loop_curves": sum(chains[e // 2]["curves"] for e in loop),
        "candidate_loop_polyline_length": sum(chains[e // 2]["polyline_length"] for e in loop),
        "candidate_loop_junctions": junctions,
        "candidate_loop_spawn_kind_rejected_curves": spawn_rejected,
        "limits": ["Topology and 2D centerline geometry only; not terrain/collision acceptance.",
                   "Native flags are retained; complete lane/intersection semantics are unverified.",
                   "A candidate graph cycle is not proof that native cars can drive its junctions."],
    }


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    require(args.output.resolve() != args.rom.resolve()
            and not (args.output.exists() and args.output.samefile(args.rom)),
            "The report destination must not replace the input ROM")
    rom = read_rom(args.rom, RR64_SHA256, 0x2000000, "Road Rash 64 USA")
    block = rom[ROM_OFFSET:ROM_OFFSET + BLOCK_BYTES]
    result = audit(block)
    result.update(rom_sha256=RR64_SHA256, road_block_sha256=digest(block),
                  rom_offset=ROM_OFFSET, road_block_bytes=BLOCK_BYTES)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({key: result[key] for key in (
        "chain_count", "curve_count", "directed_link_count", "maximum_link_center_gap",
        "candidate_loop_entry_endpoints")}))


if __name__ == "__main__":
    main()
