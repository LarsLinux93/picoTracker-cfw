#!/usr/bin/env python3
# Copyright 2026 the picoTracker SEQTRAK firmware authors.
# SPDX-License-Identifier: GPL-3.0-or-later
"""Generate the SEQTRAK sound tables from the seqtrak-editor spec.

    tools/gen_params.py <path to seqtrak-editor checkout> [commit]

Writes two files for lib/seqtrak/include/seqtrak/params.h:
  lib/seqtrak/params_gen.cpp  the sound blocks (Sound Common, AWM2
                              elements, DX) from spec/address_map.json
  lib/seqtrak/tables_gen.cpp  name tables (waves, LFO destinations, arpeggio
                              templates, EQ frequencies, effect data assign
                              tables), effect types and effect parameters
                              from spec/tables/
Pass the seqtrak-editor commit so the tables say where they came from.
Only the spec's own data is used; nothing is typed in by hand here except
short unit names for the small screen.
"""
import json
import os
import re
import sys
from decimal import Decimal

SOUND_BLOCKS = [
    "sound_name", "sound_general", "sound_insertion_a", "sound_insertion_b",
    "sound_lfo", "sound_arpeggiator", "awm_element_osc", "awm_element_filter",
    "dx_common", "dx_operator",
]
ENCODINGS = {
    "u7": "U7", "u14_7bit": "U14_7bit", "pair_msb_lsb": "PairMsbLsb",
    "u8_nibbles": "U8Nibbles", "u16_nibbles": "U16Nibbles",
    "u24_7bit": "U24_7bit", "bitfield7": "Bitfield7",
    "packed_8to7": "Packed8to7",
}
KINDS = {
    "number": "Number", "enum": "Enum", "table": "Table", "note": "Note",
    "pan": "Pan", "bitfield": "Bitfield", "string": "String",
    "effect_type": "EffectType", "effect_param": "EffectParam",
    "effect_template": "EffectTemplate", "balance": "Balance",
    "raw": "Raw",
}
DX_PART = 9
UNITS = {"semitones": "st"}  # short forms for a 32-column screen


def c_str(s):
    if s is None:
        return "nullptr"
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def raw_of(value, size, encoding):
    """A spec default (number, or [msb, lsb]) as one raw number."""
    if isinstance(value, list):
        v = 0
        for b in value:
            v = (v << 7) | b
        return v
    return value


def full_range(p):
    if p.get("range"):
        return p["range"]
    if p["encoding"] == "pair_msb_lsb":
        return [0, 16383]
    return [0, (1 << (7 * p["size"])) - 1]


def decimals_of(*nums):
    d = 0
    for n in nums:
        e = Decimal(str(n)).normalize().as_tuple().exponent
        d = max(d, -e if e < 0 else 0)
    return min(d, 3)


def thousandths(n):
    return int((Decimal(str(n)) * 1000).to_integral_value())


class Emitter:
    def __init__(self):
        self.lines = []
        self.n = 0

    def w(self, line):
        self.lines.append(line)

    def sym(self, prefix):
        self.n += 1
        return "%s%d" % (prefix, self.n)


def param_entry(e, pid, name, offset, size, encoding, v, rng, default,
                param_no=0):
    """One ParamDef initializer. Label arrays go out through `e`."""
    kind = v.get("kind", "raw")
    lo, hi = rng
    labels_sym, label_count, label_base = "nullptr", 0, lo
    scale1000, offset1000, decimals = 1000, 0, 0
    unit = None
    special_raw, special = -1, None
    table = None
    if kind == "enum":
        if "labels" in v:
            labels = v["labels"]
        else:
            keys = sorted(int(k) for k in v["map"])
            label_base = keys[0]
            labels = [v["map"].get(str(k)) for k in range(keys[0], keys[-1] + 1)]
        labels_sym = e.sym("kLabels")
        label_count = len(labels)
        e.w("const char *const %s[] = {%s};" % (
            labels_sym, ", ".join(c_str(x) for x in labels)))
    elif kind == "number":
        scale1000 = thousandths(v.get("scale", 1))
        offset1000 = thousandths(v.get("offset", 0))
        decimals = decimals_of(v.get("scale", 1), v.get("offset", 0))
        unit = v.get("unit")
        unit = UNITS.get(unit, unit)
    elif kind == "table":
        table = v["table"]
        unit = v.get("unit")
    elif kind == "balance":
        unit = v["left"] + v["right"]  # the two letters, e.g. "DW"
    sp = v.get("special") or {}
    if sp:
        (k, t), = sp.items()
        special_raw, special = int(k), t
    return ("{%s, %s, %d, %d, Encoding::%s, ValueKind::%s, %d, %d, %d, "
            "%d, %d, %d, %s, %s, %d, %d, %d, %s, %s, %d}," % (
                c_str(pid), c_str(name), offset, size, ENCODINGS[encoding],
                KINDS[kind], lo, hi, default, scale1000, offset1000, decimals,
                c_str(unit), labels_sym, label_count, label_base, special_raw,
                c_str(special), c_str(table), param_no))


TABLE_UNITS = {"Hz", "ms", "s", "m", "dB", "rpm", "%"}


def table_unit(range_text):
    """Unit of an effect parameter shown by a data assign table, whose
    labels are bare numbers ("30.0", "8.0k"): the first unit in the Data
    List's range text ("0.3s - 30.0s" -> "s", "20Hz - 8.0kHz" -> "Hz")."""
    for u in re.findall(r"[\d.]\s*\[?([a-zA-Z%]+)", range_text):
        u = u[1:] if u[0] in "kK" and len(u) > 1 else u
        if u in TABLE_UNITS:
            return u
    return None


def header(e, commit):
    e.w("// Copyright 2026 the picoTracker SEQTRAK firmware authors.")
    e.w("// SPDX-License-Identifier: GPL-3.0-or-later")
    e.w("//")
    e.w("// GENERATED by tools/gen_params.py from seqtrak-editor")
    e.w("// spec at commit %s. Do not edit." % commit)
    e.w('#include "seqtrak/params.h"')
    e.w("")
    e.w("namespace seqtrak {")
    e.w("")


def write(e, name):
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..",
                        "lib", "seqtrak", name)
    with open(path, "w") as f:
        f.write("\n".join(e.lines) + "\n")
    return os.path.normpath(path)


def gen_blocks(spec_dir, commit):
    with open(os.path.join(spec_dir, "spec", "address_map.json")) as f:
        amap = json.load(f)
    blocks = {b["id"]: b for b in amap["blocks"]}
    e = Emitter()
    header(e, commit)
    e.w("const char kSpecCommit[] = %s;" % c_str(commit))
    e.w("")
    e.w("namespace {")
    blockdefs = []
    total = 0
    for bid in SOUND_BLOCKS:
        b = blocks[bid]
        sym = "".join(x.capitalize() for x in bid.split("_"))
        params = []
        for p in b["params"]:
            v = p.get("values") or {}
            params.append(param_entry(
                e, p["id"], p["name"], p["offset"], p["size"], p["encoding"],
                v, full_range(p),
                raw_of(p.get("default", 0), p["size"], p["encoding"]),
                v.get("param_no", 0)))
        total += len(params)
        e.w("const ParamDef k%sParams[] = {" % sym)
        e.lines.extend(params)
        e.w("};")
        image = bytes(int(x, 16) for x in b["default_image"].split())
        assert len(image) == b["size"], bid
        e.w("const uint8_t k%sDefaults[%d] = {%s};" % (
            sym, len(image), ", ".join("0x%02X" % x for x in image)))
        e.w("")
        mid = b["address"]["mid"]
        vars_ = mid["vars"]
        vdefs = []
        instances = 1
        for var in vars_:
            values = b["index"][var["name"]]["values"]
            width = max(values).bit_length()
            vdefs.append("{'%s', %d, %d}" % (var["name"], var["shift"], width))
            if var["name"] in "eo":
                instances = len(values)
        while len(vdefs) < 2:
            vdefs.append("{0, 0, 0}")
        # Blocks with no part in their address belong to the DX track,
        # part 9 (SYNTH 1, SYNTH 2, DX = parts 7, 8, 9).
        parts = b["index"].get("p", {}).get("values") or [DX_PART]
        part_mask = sum(1 << x for x in parts)
        blockdefs.append(
            "  {%s, %s, 0x%02X, 0x%02X, {%s}, %d, %d, k%sParams, %d, %d, "
            "0x%03X, k%sDefaults}," % (
                c_str(bid), c_str(b["title"]), b["address"]["high"],
                mid["const"], ", ".join(vdefs), len(vars_), b["size"], sym,
                len(params), instances, part_mask, sym))
    e.w("} // namespace")
    e.w("")
    e.w("const BlockDef kSoundBlocks[] = {")
    e.lines.extend(blockdefs)
    e.w("};")
    e.w("const uint8_t kNumSoundBlocks = %d;" % len(blockdefs))
    e.w("")
    e.w("} // namespace seqtrak")
    print("wrote %s: %d blocks, %d params" % (
        write(e, "params_gen.cpp"), len(blockdefs), total))


def gen_tables(spec_dir, commit):
    tdir = os.path.join(spec_dir, "spec", "tables")

    def load(name):
        with open(os.path.join(tdir, name)) as f:
            return json.load(f)

    e = Emitter()
    header(e, commit)
    e.w("namespace {")
    tables = []  # (id, base, names, unit)

    waves = load("waves.json")["waves"]
    tables.append(("waves", waves[0]["no"], [w["name"] for w in waves], None))
    dests = load("lfo_destinations.json")["destinations"]
    tables.append(("lfo_destinations", dests[0]["no"],
                   [d["name"] for d in dests], None))
    # Arpeggio templates: raw 0 = preset No. 1 (Off)
    presets = load("arp_presets.json")["presets"]
    tables.append(("arp_presets", 0, [p["name"] for p in presets], None))
    for t in load("eq_frequency_tables.json")["tables"]:
        tables.append((t["id"], t["entries"][0]["raw"],
                       [x["label"] for x in t["entries"]], "Hz"))
    for t in load("effect_data_assign_tables.json")["tables"]:
        tables.append(("effect_data_assign/%d" % t["id"],
                       t["entries"][0]["raw"],
                       [x["label"] for x in t["entries"]], None))
    tdefs = []
    for tid, base, names, unit in tables:
        sym = e.sym("kNames")
        e.w("const char *const %s[] = {%s};" % (
            sym, ", ".join(c_str(x) for x in names)))
        tdefs.append("  {%s, %d, %d, %s, %s}," % (
            c_str(tid), base, len(names), sym, c_str(unit)))

    lists = load("effect_params.json")["lists"]
    ldefs = []
    for L in lists:
        sym = e.sym("kEffectParams")
        entries = []
        for q in L["params"]:
            v = dict(q.get("values") or {"kind": "raw"})
            if v["kind"] == "table":
                v["unit"] = table_unit(q.get("range_text", ""))
            lo, hi = q["raw_range"]
            entries.append(param_entry(e, None, q["name"], q["no"], 2,
                                       "u14_7bit", v, [lo, hi], lo, q["no"]))
        e.w("const ParamDef %s[] = {" % sym)
        e.lines.extend(entries)
        e.w("};")
        ldefs.append("  {%s, %d}," % (sym, len(entries)))

    types = load("effect_types.json")["types"]
    ydefs = []
    for t in types:
        pl = t["param_list"]
        ydefs.append("  {%d, %d, %s, %s, %d, %d}," % (
            t["msb"], t["lsb"], c_str(t["name"]), c_str(t["category"]),
            pl.get("single_master", -1), pl.get("send", -1)))
    e.w("} // namespace")
    e.w("")
    e.w("const NameTable kNameTables[] = {")
    e.lines.extend(tdefs)
    e.w("};")
    e.w("const uint8_t kNumNameTables = %d;" % len(tdefs))
    e.w("")
    e.w("const EffectParamList kEffectParamLists[] = {")
    e.lines.extend(ldefs)
    e.w("};")
    e.w("const uint8_t kNumEffectParamLists = %d;" % len(ldefs))
    e.w("")
    e.w("const EffectType kEffectTypes[] = {")
    e.lines.extend(ydefs)
    e.w("};")
    e.w("const uint8_t kNumEffectTypes = %d;" % len(ydefs))
    e.w("")
    e.w("} // namespace seqtrak")
    print("wrote %s: %d name tables, %d effect types, %d parameter lists" % (
        write(e, "tables_gen.cpp"), len(tdefs), len(ydefs), len(ldefs)))


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    spec_dir = sys.argv[1]
    commit = sys.argv[2] if len(sys.argv) > 2 else "unknown"
    gen_blocks(spec_dir, commit)
    gen_tables(spec_dir, commit)


if __name__ == "__main__":
    main()
