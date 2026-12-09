#!/usr/bin/env python3
# Writes src/screens/howto_text.hpp, game 2's how-to pages' tables in English, from the decomp's
# help_text.inc (mkb2.main_loop.rel .data 0x3C1F4-0x4FBD0). It lays the .data out as bytes again and
# reads it the way help.c does, so what the original reads past a table's end is read here too.
#   tools/howto_text.py the SMB2 decomp's src/help_text.inc > src/screens/howto_text.hpp
import re
import struct
import sys

DATA_BASE = 0x3C020  # the .data offsets in the comments are from here
ENGLISH = 0

src = open(sys.argv[1], encoding="latin-1").read()
mem = {}      # address -> byte
sizes = {}    # a block's address -> its size
labels = {}   # name -> address


def label_address(name):
    if name.startswith("lbl_1_data_"):
        return int(name[11:], 16)
    return DATA_BASE + int(name[5:], 16)  # data_6F88


def c_string(text):
    out = bytearray()
    for literal in re.findall(r'"((?:[^"\\]|\\.)*)"', text):
        i = 0
        while i < len(literal):
            c = literal[i]
            if c != "\\":
                out.append(ord(c))
                i += 1
                continue
            n = literal[i + 1]
            if n in "01234567":
                m = re.match(r"[0-7]{1,3}", literal[i + 1:]).group(0)
                out.append(int(m, 8))
                i += 1 + len(m)
            elif n == "x":
                m = re.match(r"[0-9A-Fa-f]{1,2}", literal[i + 2:]).group(0)
                out.append(int(m, 16))
                i += 2 + len(m)
            else:
                out.append({"n": 10, "t": 9, '"': 34, "\\": 92, "'": 39}[n])
                i += 2
    return bytes(out)


blocks = re.finditer(r"// 0x([0-9A-F]+), size 0x([0-9A-F]+)\n(?://[^\n]*\n)*(?:static )?(char|void \*|u32|s32|s16|float) ?"
                     r"(\w+)(?:\[\d*\])? = (.*?);\n", src, re.S)
pending = []
for b in blocks:
    offset, size, kind, name, body = int(b.group(1), 16), int(b.group(2), 16), b.group(3), b.group(4), b.group(5)
    address = label_address(name)
    assert address == DATA_BASE + offset, name
    labels[name] = address
    sizes[address] = size
    pending.append((address, size, kind, body))

for address, size, kind, body in pending:
    if kind == "char":
        data = c_string(body)
    else:
        body = re.sub(r"/\*.*?\*/", "", body).strip().strip("{}")
        data = bytearray()
        for token in [t.strip() for t in body.split(",") if t.strip()]:
            ref = re.match(r"(?:\(u32\))?&?(\w+)$", token)
            if ref and ref.group(1) in labels:
                value = labels[ref.group(1)]
            elif kind == "float":
                data += struct.pack(">f", float(token.rstrip("f")))
                continue
            else:
                value = int(token, 0)
            data += struct.pack(">H", value & 0xFFFF) if kind == "s16" else struct.pack(">I", value & 0xFFFFFFFF)
    data = bytes(data).ljust(size, b"\0")
    for i, byte in enumerate(data):
        mem[address + i] = byte


def u32(a):
    return struct.unpack(">I", bytes(mem.get(a + i, 0) for i in range(4)))[0]


def s32(a):
    return struct.unpack(">i", bytes(mem.get(a + i, 0) for i in range(4)))[0]


def s16(a):
    return struct.unpack(">h", bytes(mem.get(a + i, 0) for i in range(2)))[0]


def s8(a):
    return struct.unpack(">b", bytes([mem.get(a, 0)]))[0]


def f32(a):
    return struct.unpack(">f", bytes(mem.get(a + i, 0) for i in range(4)))[0]


# game 2's font 3 picture letters in English text, as our prompt codes
GLYPHS = {
    b"\x83\xA0": "p/BUTTON_B/a/", b"\x83\x9F": "p/BUTTON_A/a/", b"\x83\xA1": "p/BUTTON_X/a/",
    b"\x83\xA2": "p/BUTTON_Y/a/", b"\x83\xAD": "p/LEVER/a/", b"\x81\x60": "~",
}
unknown = set()


def cstr(a):
    if a == 0:
        return None
    out = bytearray()
    while mem.get(a, 0) != 0:
        out.append(mem[a])
        a += 1
    text = ""
    i = 0
    while i < len(out):
        if out[i] < 0x80:
            text += chr(out[i])
            i += 1
            continue
        pair = bytes(out[i:i + 2])
        if pair in GLYPHS:
            text += GLYPHS[pair]
        else:
            unknown.add(pair.hex())
            text += "?"
        i += 2
    # game 2's colour code, as ours
    return re.sub(r"/bc([0-9a-fA-F]{6})/", r"c/0x\1/", text)


# a tooltip's heading, the pad's button by name: the player's own binding instead (screens/prompts)
HEADINGS = [("Control Stick", "p/LEVER/a/"), ("C Stick", "p/BUTTON_C/a/"), ("START/PAUSE", "p/BUTTON_+/a/"),
            ("L,R Button", "p/BUTTON_L/a/ p/BUTTON_R/a/"), ("R Button or B Button", "p/BUTTON_R/a/ or p/BUTTON_B/a/")]


def heading(text):
    for name, code in HEADINGS:
        if text == name:
            return code
    m = re.fullmatch(r"([ABXYZLR]) Button", text or "")
    return "p/BUTTON_%s/a/" % m.group(1) if m else text


def number(value):
    # a word past a table's end that is a pointer in the original: a picture that isn't
    return -1 if DATA_BASE <= value < 0x60000 else value


def q(text):
    if text is None:
        return "nullptr"
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


A = labels.__getitem__
out = []
w = out.append
w("#pragma once")
w("// Game 2's how-to pages' tables in English. Generated by tools/howto_text.py from the decomp's")
w("// help_text.inc; don't edit by hand. decomp2: help.c's tables (docs/units/help.md)")
w("#include <cstdint>")
w("")
w("struct HowLine {")
w("    const char* first;")
w("    const char* second;")
w("};")
w("struct HowRules {")
w("    int count; // rows")
w("    const HowLine* rows;")
w("};")
w("struct HowButton {")
w("    int bitmap; // of bmp_how.tpl, 0xC00 on")
w("    std::int16_t line_y[18]; // its tooltip's lines, down from it")
w("};")
w("struct HowTip {")
w("    int button; // how_buttons")
w("    int x, y;")
w("    const char* lines[19];")
w("};")
w("struct HowArrow {")
w("    float x0, y0, x1, y1;")
w("    std::uint32_t colour; // 0: no arrow")
w("};")
w("")

# titles: helpTitles[gameType][title][locale]
titles = A("lbl_1_data_3D394")
w("// decomp2: helpTitles [game type][title]")
w("inline constexpr const char* how_titles[17][8] = {")
for game in range(17):
    table = u32(titles + game * 4)
    count = min(8, sizes.get(table, 0) // 24) if table else 0
    row = [q(cstr(u32(table + (t * 6 + ENGLISH) * 4))) if t < count else "nullptr" for t in range(8)]
    w("    {" + ", ".join(row) + "},")
w("};")
w("")

buttons = A("lbl_1_data_3D3D8")
w("// decomp2: helpButtons")
w("inline constexpr HowButton how_buttons[26] = {")
for i in range(26):
    a = buttons + i * 40
    w("    {0x%X, {%s}}," % (s32(a), ", ".join(str(s16(a + 4 + j * 2)) for j in range(18))))
w("};")
w("")

tips = A("lbl_1_data_41A50")
w("// decomp2: helpTooltips (English)")
w("inline constexpr HowTip how_tips[72] = {")
for i in range(72):
    a = tips + (i * 6 + ENGLISH) * 12
    lines_at = u32(a + 8)
    lines = []
    while lines_at and u32(lines_at + len(lines) * 4) != 0 and len(lines) < 18:
        text = cstr(u32(lines_at + len(lines) * 4))
        lines.append(q(heading(text) if not lines else text))
    w("    {%d, %d, %d, {%s}}," % (s8(a), s16(a + 2), s16(a + 4), ", ".join(lines + ["nullptr"])))
w("};")
w("")

lists = A("lbl_1_data_42F1C")
w("// decomp2: helpTooltipLists [set * 17 + game type], -1 ends each")
w("inline constexpr signed char how_tip_lists[34][16] = {")
for i in range(34):
    a = u32(lists + i * 4)
    items = []
    while a and len(items) < 15 and s8(a + len(items)) != -1:
        items.append(str(s8(a + len(items))))
    w("    {" + ", ".join(items + ["-1"]) + "},")
w("};")
w("")

arrows = A("lbl_1_data_42FA4")
w("// decomp2: helpArrows")
w("inline constexpr HowArrow how_arrows[72] = {")
for i in range(72):
    a = arrows + i * 20
    w("    {%rf, %rf, %rf, %rf, 0x%X}," % (f32(a), f32(a + 4), f32(a + 8), f32(a + 12), u32(a + 16)))
w("};")
w("")


def rules_rows(name, table_at, count):
    rows = []
    for r in range(count):
        rows.append("{%s, %s}" % (q(cstr(u32(table_at + (r * 12 + ENGLISH * 2) * 4))),
                                  q(cstr(u32(table_at + (r * 12 + ENGLISH * 2 + 1) * 4)))))
    w("inline constexpr HowLine %s[%d] = {" % (name, count))
    for row in rows:
        w("    " + row + ",")
    w("};")


for macro, label, cname in (("helpRulesText", "lbl_1_data_4C7E0", "how_rules"),
                            ("helpRules2Text", "lbl_1_data_4E51C", "how_rules2"),
                            ("helpRules3Text", "lbl_1_data_4F87C", "how_rules3")):
    table = A(label)
    entries = []
    for game in range(17):
        at = u32(table + game * 4)
        if at == 0:
            entries.append("{0, nullptr}")
            continue
        count = sizes[at] // 48
        rules_rows("%s_%d" % (cname, game), at, count)
        entries.append("{%d, %s_%d}" % (count, cname, game))
    w("// decomp2: %s [game type]" % macro)
    w("inline constexpr HowRules %s[17] = {%s};" % (cname, ", ".join(entries)))
    w("")

party = A("lbl_1_data_4C824")
entries = []
for game in range(2):
    at = u32(party + (game * 6 + ENGLISH) * 4)
    count = sizes[at] // 8
    w("inline constexpr HowLine how_party_rules_%d[%d] = {" % (game, count))
    for r in range(count):
        w("    {%s, %s}," % (q(cstr(u32(at + r * 8))), q(cstr(u32(at + r * 8 + 4)))))
    w("};")
    entries.append("{%d, how_party_rules_%d}" % (count, game))
w("// decomp2: helpPartyRulesText: baseball's, tennis's")
w("inline constexpr HowRules how_party_rules[2] = {%s};" % ", ".join(entries))
w("")


def table6(name, rows_of, comment, kind="std::uint32_t", fmt="0x%X", read=u32):
    w("// decomp2: " + comment)
    w("inline constexpr %s %s[%d][6] = {" % (kind, name, len(rows_of)))
    for at in rows_of:
        w("    {" + ", ".join((fmt % read(at + r * 4)) if at else "0" for r in range(6)) + "},")
    w("};")
    w("")


w("// decomp2: helpRowColors")
w("inline constexpr std::uint32_t how_row_colours[6] = {%s};" %
  ", ".join("0x%X" % u32(A("lbl_1_data_4F8C0") + r * 4) for r in range(6)))
w("")
table6("how_rows2_colours", [u32(A("lbl_1_data_4F928") + s * 4) for s in range(7)], "helpRows2Colors [section]")
table6("how_rows3_colours", [u32(A("lbl_1_data_4F944") + s * 4) for s in range(6)], "helpRows3Colors [section - 100]")
table6("how_row_y", [u32(A("lbl_1_data_4F998") + s * 4) for s in range(7)], "helpRowY [rows]", "float", "%rf", f32)
for letter, label in zip("abcd", ("lbl_1_data_4FAA4", "lbl_1_data_4FAB4", "lbl_1_data_4FAC4", "lbl_1_data_4FAD4")):
    table6("how_faces_" + letter, [u32(A(label) + s * 4) for s in range(4)],
           "helpIcons%s [icon set]: the faces blink through a, b, c, d" % letter.upper(), "int", "%d", lambda a: number(s32(a)))
table6("how_rows2_icons", [u32(A("lbl_1_data_4FB7C") + s * 4) for s in range(7)], "helpRows2Icons [section]", "int", "%d", lambda a: number(s32(a)))
table6("how_rows3_icons", [u32(A("lbl_1_data_4FB98") + s * 4) for s in range(6)], "helpRows3Icons [section - 100]", "int", "%d", lambda a: number(s32(a)))
party_icons = A("lbl_1_data_4FBB0") - 4
w("// decomp2: helpPartyIcons [1 + row + (section - 3) * 4], baseball's sections 3 and 4")
w("inline constexpr int how_party_icons[2][6] = {")
for s in range(2):
    w("    {" + ", ".join(str(number(s32(party_icons + (r + s * 4) * 4))) for r in range(6)) + "},")
w("};")

if unknown:
    sys.stderr.write("unknown picture letters: %s\n" % sorted(unknown))
print("\n".join(out))
