"""Cloth sway clips as HellForge animation JSON (Animator, 2026-11-22). Route A: bone chain + a looping state, no inputs.
Run: python -I make_cloth_anims.py [piece ...]
Writes <piece>.json next to this script (PIECES below). Plan and numbers: ../research/cloth-loops.md.

HellForge's animation file takes LOCAL joint transforms (not offsets) and allows one clip per state, so the two
uneven loops of the game's flag_hanging_01 (3.33 s + 3.0 s, blended in one state) are baked here into ONE clip
covering their common cycle. Every sine has a whole number of cycles over the clip, so it loops seamlessly. Time 0
is the rest pose, so `rest` is set to each joint's t = 0 pose. Joint rest rotations come from the glb when given,
otherwise identity (the Modeler's chain runs along +x with plain translations).
Axes: game frame, z up (as the SDK docs read the Liberator: bolt along -y, magazine down -z). If the probe shows the
yaw and pitch swapped, HellForge keeps the glb's y-up frame: swap axis_a / axis_b in its spec."""
import json, math, os, struct, sys

HERE = os.path.dirname(os.path.abspath(__file__))
RATE = 20  # keys per second (linear between keys; the fastest sine has 33 keys per cycle)


def q_mul(a, b):
    ax, ay, az, aw = a; bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz)


def q_axis(axis, deg):
    h = math.radians(deg) / 2
    s = math.sin(h)
    return tuple([a * s for a in axis] + [math.cos(h)])


def glb_nodes(path):
    """name -> local rotation (x, y, z, w) of every node in a .glb."""
    if not path or not os.path.exists(path):
        return {}
    d = open(path, "rb").read()
    n = struct.unpack_from("<I", d, 12)[0]
    j = json.loads(d[20:20 + n])
    return {nd.get("name"): tuple(nd.get("rotation", (0, 0, 0, 1))) for nd in j.get("nodes", [])}


def bump(t, centre, width, length):
    """Raised-cosine gust envelope 0..1, periodic over the clip."""
    d = (t - centre + length / 2) % length - length / 2
    return 0.5 * (1 + math.cos(math.pi * d / width)) if abs(d) < width else 0.0


# One spec per piece. Two rhythms per joint: axis A (period_a) and axis B (period_b); L = their common cycle, so
# each has a whole number of waves. Amplitudes, base offsets: degrees per joint from the pinned edge to the free edge.
# chains: (joint names, phase offset deg, amplitude scale), so the cloths of one washing line never move in step.
PIECES = {
    "windsock": dict(
        glb="proof/hub_wind_probe_windsock.glb",
        L=19.8, waves_a=33, waves_b=27,          # 1.8 s yaw wag + 2.2 s pitch ripple (3 waves per loop each)
        axis_a=(0, 0, 1), axis_b=(0, 1, 0),      # yaw about z, pitch about y (+ = tail down), game z-up
        amp_a=[2, 2.5, 3, 4, 5], amp_b=[0, 1.5, 2.5, 3, 4],  # adds up along the chain: tail ~15 deg, ~25 in a gust
        base_b=[2, 3, 3, 3, 3],                  # sag in a light breeze; a gust lifts it (fills out)
        lag=40, gusts=[(7.0, 0.8), (15.5, 0.8)],
        swivel=(0, 5, 2),                        # joint 0 wanders 5 deg, 2 cycles per loop: the wind direction
        chains=[(["sock_%d" % i for i in range(5)], 0, 1.0)]),
}
# Final windsock (lead + Tester, 2026-11-22): the shipped one is the Modeler's P_windsock_mast_6m_chain, 6 bands
# sock_0..5 (0.333 m apart, throat hoop on sock_0) under a "swivel" joint at the mast top (x = 0), so the sock turns
# about the mast like a real one. The probe nodded nearly as much as it wagged (sock_4 about y -5.7..+7.0 vs about z
# +-4-8), so the pitch ripple here is ~1/3 of the yaw over a steady sag that barely lifts in a gust.
PIECES["windsock_final"] = dict(
    PIECES["windsock"], glb="chains/P_windsock_mast_6m_chain.glb",
    amp_a=[2, 1.5, 2, 2.5, 3, 4, 5],          # swivel, sock_0 (throat) .. sock_5 (tail)
    amp_b=[0, 0, 0.6, 0.8, 1.0, 1.3, 1.7],
    base_b=[0, 1, 1.5, 1.5, 1.5, 1.5, 1.5], lift=0.3,
    swivel=(0, 5, 2),                         # the mast-top swivel wanders with the wind direction
    chains=[(["swivel"] + ["sock_%d" % i for i in range(6)], 0, 1.0)])

# Strip chains (Modeler, 2026-11-22, pmodels/chains/): node origin = the strip's hinge line, all hinges along x, so
# both rhythms bend about x (A and B summed on one axis). Two variants each (other lengths) so neighbours never move
# in step; the placement list alternates _v1 / _v2. Wave counts are whole numbers over L, so every clip loops.
X = (1, 0, 0)
WASH = [(["cloth%d_%d" % (c, k) for k in range(3)], 72 * c, (0.85, 1.15, 1.0, 0.9, 1.1)[c]) for c in range(5)]
NET = [(names, 0, sign) for h in "LR" for names, sign in
       ((["net_%s_c" % h] + ["net_%s_n%d" % (h, k) for k in (1, 2, 3)], 1.0),
        ([None] + ["net_%s_s%d" % (h, k) for k in (1, 2, 3)], -1.0))]  # None: s1's parent is net_*_c (index 0)
_strip = dict(axis_a=X, axis_b=X, gusts=[(0.3, 0.6)])


def _variants(name, glb, chains, amp_a, amp_b, base_b, lag, v1, v2):
    for tag, (L, wa, wb) in (("v1", v1), ("v2", v2)):
        PIECES["%s_%s" % (name, tag)] = dict(_strip, glb=glb, L=L, waves_a=wa, waves_b=wb, amp_a=amp_a, amp_b=amp_b,
                                             base_b=base_b, lag=lag, chains=chains,
                                             gusts=[(L * 0.37, 0.6), (L * 0.81, 0.5)])


# washing-line cloths: light and quick; lean 4 deg downwind at the top strip
_variants("washing_line", "chains/P_washing_line_6m_chain.glb", WASH, [5, 4, 5], [3, 3, 4], [4, 2, 2], 50,
          (12.0, 5, 4), (15.0, 6, 5))                     # 2.4 s + 3.0 s | 2.5 s + 3.0 s
# camo net: breathes, a degree or so (L / R halves overlap only 4 cm at x = 0: same phase on both halves, no gap)
_variants("camo_net", "chains/P_camo_net_8x6_chain.glb", NET, [0.6, 1.0, 1.2, 1.4], [0.4, 0.6, 0.8, 1.0],
          [0, 0, 0, 0], 60, (20.0, 5, 4), (18.0, 4, 3))  # 4.0 s + 5.0 s | 4.5 s + 6.0 s
# canvas sheet: small hem flutter
_variants("canvas_sheet", "chains/P_canvas_sheet_chain.glb", [(["canvas_%d" % k for k in range(3)], 0, 1.0)],
          [1, 2, 3], [0.5, 1, 2], [0, 1, 1], 60, (15.0, 5, 4), (16.0, 5, 4))  # 3.0 + 3.75 | 3.2 + 4.0
# tent door flap: slow swing about the rail, hem a little open
_variants("tent_flap", "chains/P_tent_flap_chain.glb", [(["flap_%d" % k for k in range(3)], 0, 1.0)],
          [2, 3, 4], [1, 2, 3], [1, 1, 1], 45, (16.0, 5, 4), (15.0, 5, 4))    # 3.2 + 4.0 | 3.0 + 3.75


# Thank-you corner flag (lead, 2026-11-23): Turkish flag 3 x 2 m on se_flagpole_01 at hub (72, 193). Strip chain from
# the hoist: flag_0 (0.3 m strip at the pole, its node origin on the pole line) -> flag_1 .. flag_9, each +0.3 m along
# +x, vertical hinges; rigid skin, one strip per joint (the Modeler builds it two-sided). Gentle breeze: a travelling
# side-to-side wave about z (hinges vertical); both rhythms about z (no sag: see amp_b). Loops 2.4 s + 3.0 s -> 12 s seamless, 20 keys/s.
PIECES["flag_turkey"] = dict(
    glb="thankyou/P_flag_turkey_chain.glb",
    L=12.0, waves_a=5, waves_b=4,
    axis_a=(0, 0, 1), axis_b=(0, 0, 1),
    amp_a=[0.5, 1.5, 2, 2, 2.5, 2.5, 3, 3, 3.5, 4],   # adds up: the fly end swings ~+-24 deg, ~38 in a gust
    # NO rotation about y: with rigid strips it tilts each strip in its own plane and opens slits at the hinges (preview
    # 2026-11-23). About the shared vertical hinge (z) the seams stay closed, so both rhythms bend about z.
    amp_b=[0.3, 0.8, 1.0, 1.0, 1.2, 1.2, 1.4, 1.5, 1.6, 1.8],
    base_b=[0] * 10,
    lag=35, gusts=[(4.4, 0.7), (9.7, 0.6)], lift=0.5,
    chains=[(["flag_%d" % i for i in range(10)], 0, 1.0)])


def build(spec, rest):
    L = spec["L"]
    gusts = spec["gusts"]

    def pose(i, t, phase, scale):
        g = sum(bump(t, c, w, L) for c, w in gusts)  # 0..1
        k = (1 + 0.6 * g) * scale
        ph = math.radians(phase) + i * math.radians(spec["lag"])  # each joint trails the one before
        a = spec["amp_a"][i] * k * math.sin(2 * math.pi * spec["waves_a"] * t / L - ph)
        b = spec["base_b"][i] * (1 - spec.get("lift", 0.8) * g) + spec["amp_b"][i] * k * math.sin(2 * math.pi * spec["waves_b"] * t / L - ph)
        sw = spec.get("swivel")
        if sw and i == sw[0]:
            a += sw[1] * math.sin(2 * math.pi * sw[2] * t / L)
        return q_mul(q_axis(spec["axis_a"], a), q_axis(spec["axis_b"], b))

    bones, keys, rest_out = [], {}, {}
    for names, phase, scale in spec["chains"]:
        for i, b in enumerate(names):
            if b is None:  # the chain hangs off a joint of another chain (net s-strips off net_*_c)
                continue
            r0 = rest.get(b, (0, 0, 0, 1))
            bones.append(b)
            rest_out[b] = {"rotation": [round(v, 5) for v in q_mul(r0, pose(i, 0.0, phase, scale))]}
            keys[b] = {"rotation": [[round(n / RATE, 3)] + [round(v, 5) for v in q_mul(r0, pose(i, n / RATE, phase, scale))]
                                    for n in range(1, int(round(L * RATE)) + 1)]}
    return {
        "bones": bones,
        "rest": rest_out,
        "clips": {"sway": {"length": L, "keys": keys}},
        "layers": [{"default": "sway", "states": {"sway": {"clip": "sway", "loop": True}}}],
    }


def main():
    """python -I make_cloth_anims.py [piece ...]  (default: every piece). Each piece reads its glb from the
    Modeler's pmodels folder for the joint rest rotations and writes <piece>.json here."""
    pmodels = os.path.join(HERE, "..", "..", "mod", "proposals", "designer", "kitbash", "pmodels")
    for name in sys.argv[1:] or list(PIECES):
        spec = PIECES[name]
        rest = glb_nodes(os.path.join(pmodels, spec["glb"]))
        if not rest:
            print("CLOTH note: %s: no glb, joint rest rotations taken as identity" % name)
        a = build(spec, rest)
        out = os.path.join(HERE, name + ".json")
        json.dump(a, open(out, "w"), separators=(",", ":"))
        n = sum(len(v["rotation"]) for v in a["clips"]["sway"]["keys"].values())
        print("CLOTH OK %s.json: %d joints, clip %.1f s, %d rotation keys, %d bytes" %
              (name, len(a["bones"]), a["clips"]["sway"]["length"], n, os.path.getsize(out)))


main()
