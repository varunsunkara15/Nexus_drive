"""December 2026 simulation set for the Nexus Drive (after N46: no bulk capacitors).

Run with:   python sim/run_sims_dec.py
Outputs:    sim/out_dec/*.cir   (the netlists, open them to see exactly what was simulated)
            sim/out_dec/*.svg   (plots)
            sim/results_dec.md  (tables + plots, the report)

Engine: ngspice, the copy bundled with KiCad 10 (via sim/ngspice_runner.py).

Every part value comes from the schematic unless it is marked ASSUMPTION.
Cases (see README "Open items -> Simulation"):
    B  accidental hot-plug (no precharge)              <- implemented
    C  RC damper vs the lead/bank resonance            <- implemented
    A  power-up through a precharge resistor           <- implemented
    D  regen with the battery disconnected (+ false-trip check) <- implemented
    E  load steps at empty / full battery              <- implemented
    F  sensing circuits at extreme values              <- implemented
"""
import math
from pathlib import Path

from ngspice_runner import run

HERE = Path(__file__).resolve().parent
OUT = HERE / "out_dec"
OUT.mkdir(exist_ok=True)

VBAT_FULL = 50.4      # 12S at 4.2 V/cell
FET_VDS_MAX = 80.0    # FDMT80080DC rating
U7_VIN_MAX = 76.0     # MAX17760 input limit

# --------------------------------------------------------------------------- board model
# Ceramic DC-link bank C39-C74: 36 x 4.7 uF 100 V X7S 1206 (GRJ31CC72A475KE01K) = 169 uF printed.
# ASSUMPTION: about 70 uF left at 50 V because of DC-bias derating (same figure as sim/run_sims.py).
BANK_UF = 70
# RC damper (power-input sheet): R61 0.1 ohm in series with C92-C99, 8 x 10 uF 100 V X7S 1210
# (GRM32EC72A106KE05L) = 80 uF printed. ASSUMPTION: about 32 uF left at 50 V.
DAMP_UF = 32
DAMP_R = 0.1
# TVS D10, SMBJ51 class: breakdown 56.7-62.7 V, clamps ~82 V at 7.3 A (datasheet class).
# CATHODE on V+, ANODE on GNDPWR. (The older sim/run_sims.py has this diode reversed, README S5.)
TVS_MODEL = ".model TVS D(BV=59.7 IBV=1m RS=3.0 CJO=400p)"


def board(bank_uf=BANK_UF, damper=True, tvs=True, damp_uf=DAMP_UF, damp_r=DAMP_R, n=1):
    """Netlist of everything on V+ (node vp) to GNDPWR (node 0).

    n = number of identical drives on the same bus, lumped in parallel (capacitors x n,
    resistors / n). Used by case A, where one PDB precharge charges several drives.
    """
    c = lambda uf: f"{uf * n:g}u"
    r = lambda ohm: f"{ohm / n:g}"
    s = (
        # C24-C26: 0.1 uF 100 V 1812, one per half-bridge
        f"C24 vp c24 {c(0.1)}\nR24 c24 0 {r(15e-3)}\n"
        f"C25 vp c25 {c(0.1)}\nR25 c25 0 {r(15e-3)}\n"
        f"C26 vp c26 {c(0.1)}\nR26 c26 0 {r(15e-3)}\n"
        # C75 1 uF + C76 0.1 uF 100 V: U7 input caps
        f"C75 vp c75 {c(1)}\nR75 c75 0 {r(10e-3)}\n"
        f"C76 vp c76 {c(0.1)}\nR76 c76 0 {r(20e-3)}\n"
        # ASSUMPTION: output capacitance of the 6 FETs, 3 series HS/LS pairs
        f"Coss vp 0 {c(0.0045)}\n"
        # ceramic bank, lumped; ASSUMPTION: 0.5 mOhm total ESR for 36 caps in parallel
        f"Cbank vp cb {c(bank_uf)}\nRbank cb 0 {r(0.5e-3)}\n"
    )
    if damper:
        # Vdmp is a 0 V source used as an ammeter for the damper branch
        s += f"Vdmp vp dm 0\nR61 dm dn {r(damp_r)}\nCdmp dn 0 {c(damp_uf)}\n"
    if tvs:
        s += f"Vtvs vp tv 0\nD10 0 tv TVS m={n}\n" + TVS_MODEL + "\n"
    return s


def battery_step(v, l_lead):
    """Battery plugged in at t = 0: the voltage appears through the pack/cable resistance and lead inductance."""
    return (
        f"Vbat bat 0 PWL(0 0 2n {v})\n"
        "Rbat bat n1 25m\n"            # ASSUMPTION: 12S3P pack + connector + cable resistance
        f"Lcab n1 n2 {l_lead}\n"        # ASSUMPTION: battery-lead loop inductance (0.5-2 uH)
        "Vi n2 vp 0\n"                  # ammeter: battery current
    )


# --------------------------------------------------------------------------- helpers
def p(path):
    return str(path).replace("\\", "/")


def sim(name, body, analysis, vectors):
    cir = OUT / f"{name}.cir"
    dat = OUT / f"{name}.txt"
    # wrdata gets a bare file name: ngspice splits paths at spaces ("NEXUS 26-27"),
    # so we run from inside OUT instead.
    cir.write_text(
        f"* {name}\n{body}\n.control\nset wr_singlescale\nset wr_vecnames\n"
        f"{analysis}\nwrdata {dat.name} {' '.join(vectors)}\n.endc\n.end\n"
    )
    import os
    here = os.getcwd()
    os.chdir(OUT)
    try:
        run(cir.name)
    finally:
        os.chdir(here)
    lines = dat.read_text().split("\n")
    head = lines[0].split()
    cols = [[] for _ in head]
    for ln in lines[1:]:
        v = ln.split()
        if len(v) == len(head):
            for c, t in zip(cols, v):
                c.append(float(t))
    return dict(zip(head, cols))


def integrate(t, y):
    return sum((t[i + 1] - t[i]) * (y[i] + y[i + 1]) / 2 for i in range(len(t) - 1))


def settle_time(t, v, target, band):
    """Last time the waveform is outside target +- band."""
    last = 0.0
    for ti, vi in zip(t, v):
        if abs(vi - target) > band:
            last = ti
    return last


COLORS = ["#2563eb", "#dc2626", "#16a34a", "#9333ea", "#ea580c", "#0891b2"]


def svg_plot(fname, series, title, xlabel, ylabel, hlines=(), logx=False):
    """Same minimal SVG plotter as sim/run_sims.py (no matplotlib needed). logx: log frequency axis."""
    if logx:
        series = [(nm, [math.log10(x) for x in xs], ys) for nm, xs, ys in series]
    W, H, L, R, T, B = 760, 380, 70, 210, 36, 48
    xs_all = [x for _, xs, _ in series for x in xs]
    ys_all = [y for _, _, ys in series for y in ys] + [h for h, _ in hlines]
    x0, x1 = min(xs_all), max(xs_all)
    y0, y1 = min(ys_all), max(ys_all)
    pad = (y1 - y0) * 0.06 or 1
    y0, y1 = y0 - pad, y1 + pad
    sx = lambda x: L + (x - x0) / (x1 - x0) * (W - L - R)
    sy = lambda y: T + (y1 - y) / (y1 - y0) * (H - T - B)
    o = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" font-family="sans-serif" font-size="12">',
         f'<rect width="{W}" height="{H}" fill="white"/>',
         f'<text x="{L}" y="22" font-size="14" font-weight="bold">{title}</text>']
    for i in range(6):
        yv = y0 + (y1 - y0) * i / 5
        o.append(f'<line x1="{L}" x2="{W-R}" y1="{sy(yv):.1f}" y2="{sy(yv):.1f}" stroke="#e5e7eb"/>'
                 f'<text x="{L-6}" y="{sy(yv)+4:.1f}" text-anchor="end">{yv:.3g}</text>')
        xv = x0 + (x1 - x0) * i / 5
        xp = L + (W - L - R) * i / 5
        xt = f"{10 ** xv:.3g}" if logx else f"{xv:.3g}"
        o.append(f'<line x1="{xp:.1f}" x2="{xp:.1f}" y1="{T}" y2="{H-B}" stroke="#e5e7eb"/>'
                 f'<text x="{xp:.1f}" y="{H-B+16}" text-anchor="middle">{xt}</text>')
    o.append(f'<text x="{(L+W-R)/2}" y="{H-8}" text-anchor="middle">{xlabel}</text>')
    o.append(f'<text x="16" y="{(T+H-B)/2}" text-anchor="middle" transform="rotate(-90 16 {(T+H-B)/2})">{ylabel}</text>')
    for h, lab in hlines:
        o.append(f'<line x1="{L}" x2="{W-R}" y1="{sy(h):.1f}" y2="{sy(h):.1f}" stroke="black" stroke-dasharray="5 4"/>'
                 f'<text x="{W-R-4}" y="{sy(h)-4:.1f}" text-anchor="end">{lab}</text>')
    for i, (name, xs, ys) in enumerate(series):
        step = max(1, len(xs) // 1500)
        pts = " ".join(f"{sx(x):.1f},{sy(y):.1f}" for x, y in list(zip(xs, ys))[::step])
        c = COLORS[i % len(COLORS)]
        o.append(f'<polyline fill="none" stroke="{c}" stroke-width="1.6" points="{pts}"/>')
        o.append(f'<line x1="{W-R+10}" x2="{W-R+28}" y1="{T+10+i*18}" y2="{T+10+i*18}" stroke="{c}" stroke-width="3"/>'
                 f'<text x="{W-R+32}" y="{T+14+i*18}">{name}</text>')
    o.append("</svg>")
    (OUT / fname).write_text("\n".join(o), encoding="utf-8")
    return f"out_dec/{fname}"


def flag(v, limit):
    return "❌" if v > limit else ("⚠️" if v > 0.9 * limit else "✅")


report = [
    "# Nexus Drive: December 2026 simulations (after N46)\n",
    "Engine: ngspice bundled with KiCad 10 (`sim/run_sims_dec.py`). Values come from the schematic; "
    "anything marked *assumption* is not on the schematic. Netlists are in `sim/out_dec/*.cir`.\n",
    f"Board model: ceramic bank C39–C74 ≈ {BANK_UF} µF at 50 V (*assumption*, DC-bias derated from 169 µF), "
    f"RC damper R61 {DAMP_R} Ω + C92–C99 ≈ {DAMP_UF} µF at 50 V (*assumption*, from 80 µF), C24–C26, C75/C76, "
    "FET Coss 4.5 nF (*assumption*), TVS D10 SMBJ51 class (cathode on V+). Battery: 25 mΩ (*assumption*) "
    "plus the lead inductance.\n",
]

# =========================================================================== B. accidental hot-plug
# B1-B4 show what each part contributes; B4 is the board as drawn.
variants = {
    "B1 bank only": dict(damper=False, tvs=False),
    "B2 bank + damper": dict(damper=True, tvs=False),
    "B3 bank + TVS": dict(damper=False, tvs=True),
    "B4 board as drawn": dict(damper=True, tvs=True),
}
rows, plot_series = [], []
for l_lead in (0.5e-6, 1e-6, 2e-6):
    for label, kw in variants.items():
        body = battery_step(VBAT_FULL, l_lead) + board(**kw)
        name = f"B_hotplug_{label.split()[0]}_{int(l_lead*1e9)}nH"
        vec = ["v(vp)", "i(vi)"] + (["i(vtvs)"] if kw["tvs"] else []) + (["i(vdmp)"] if kw["damper"] else [])
        d = sim(name, body, "tran 5n 600u 0 20n", vec)
        t, v = d["time"], d["v(vp)"]
        vpk = max(v)
        ipk = max(d["i(vi)"])
        e_tvs = integrate(t, [vv * ii for vv, ii in zip(v, d["i(vtvs)"])]) if kw["tvs"] else 0.0
        i_tvs = max(d["i(vtvs)"]) if kw["tvs"] else 0.0
        e_r61 = integrate(t, [DAMP_R * i * i for i in d["i(vdmp)"]]) if kw["damper"] else 0.0
        ts = settle_time(t, v, VBAT_FULL, 1.0)
        rows.append((l_lead, label, vpk, ipk, i_tvs, e_tvs, e_r61, ts))
        if l_lead == 1e-6:
            plot_series.append((label, [x * 1e6 for x in t], v))

# capacitance sweep on the board as drawn (temperature, ageing, tolerance), 1 uH lead
sweep = []
for bank in (50, 70, 90):
    body = battery_step(VBAT_FULL, 1e-6) + board(bank_uf=bank)
    d = sim(f"B_hotplug_bank{bank}u", body, "tran 5n 600u 0 20n", ["v(vp)", "i(vtvs)"])
    sweep.append((bank, max(d["v(vp)"]), max(d["i(vtvs)"])))

img = svg_plot("B_hotplug_1uH.svg", plot_series, "B: battery hot-plugged at 50.4 V, 1 µH lead",
               "time (µs)", "V+ (V)", hlines=[(FET_VDS_MAX, "80 V FET rating"), (VBAT_FULL, "50.4 V")])

report.append("## B. Accidental hot-plug (no precharge)\n")
report.append("A full 50.4 V pack is connected in one step, with no precharge. The table shows how much each "
              "part helps. **B4 is the board as drawn.**\n")
report.append("| Lead L | Variant | Peak V+ | vs 80 V FETs | Peak battery current | Peak TVS current | TVS energy | R61 energy | Settles (±1 V) |")
report.append("|---|---|---|---|---|---|---|---|---|")
for l_lead, label, vpk, ipk, i_tvs, e_tvs, e_r61, ts in rows:
    report.append(f"| {l_lead*1e6:.1f} µH | {label} | {vpk:.1f} V | {flag(vpk, FET_VDS_MAX)} {FET_VDS_MAX-vpk:+.1f} V | "
                  f"{ipk:.0f} A | {i_tvs:.1f} A | {e_tvs*1e3:.1f} mJ | {e_r61*1e3:.1f} mJ | {ts*1e6:.0f} µs |")
report.append("\nBank capacitance sweep, board as drawn, 1 µH lead (hot = less capacitance, cold or new = more):\n")
report.append("| Bank at 50 V | Peak V+ | Peak TVS current |\n|---|---|---|")
for bank, vpk, itv in sweep:
    report.append(f"| {bank} µF | {vpk:.1f} V {flag(vpk, FET_VDS_MAX)} | {itv:.1f} A |")
report.append(f"\n![hot-plug]({img})\n")


# =========================================================================== C. RC damper
def battery_dc(v, l_lead):
    """Battery already connected and settled (the simulator starts from the DC operating point)."""
    return f"Vbat bat 0 DC {v}\nRbat bat n1 25m\nLcab n1 n2 {l_lead}\nVi n2 vp 0\n"


def nearest(xs, ys, x):
    i = min(range(len(xs)), key=lambda k: abs(xs[k] - x))
    return ys[i]


# ---- C1: bus impedance seen by the bridge (AC sweep).
# A 1 A AC test current is pushed into V+; the voltage it makes is the impedance in ohms.
# A tall narrow peak = the bus "rings" easily at that frequency.
z_rows, z_series = [], []
z_variants = [("no damper", dict(damper=False)),
              ("R61 0.03 Ω", dict(damp_r=0.03)),
              ("R61 0.1 Ω (as drawn)", dict(damp_r=0.1)),
              ("R61 0.3 Ω", dict(damp_r=0.3)),
              ("R61 1 Ω", dict(damp_r=1.0))]
for l_lead in (0.5e-6, 1e-6, 2e-6):
    for label, kw in z_variants:
        if l_lead != 1e-6 and label not in ("no damper", "R61 0.1 Ω (as drawn)"):
            continue
        name = f"C1_z_{int(l_lead*1e9)}nH_{label.split()[0]}{kw.get('damp_r', '')}"
        body = battery_dc(48, l_lead) + board(**kw) + "Iac 0 vp DC 0 AC 1\n"
        d = sim(name, body, "ac dec 200 1k 1meg\nlet zm = mag(v(vp))", ["zm"])
        f, z = d["frequency"], d["zm"]
        k = max(range(len(z)), key=lambda i: z[i] if f[i] < 2e5 else 0)
        z_rows.append((l_lead, label, f[k], z[k], nearest(f, z, 15e3), nearest(f, z, 20e3), nearest(f, z, 30e3)))
        if l_lead == 1e-6:
            z_series.append((label, f, [zz * 1e3 for zz in z]))
img_z = svg_plot("C1_impedance_1uH.svg", z_series, "C1: bus impedance seen by the bridge, 1 µH lead",
                 "frequency (Hz)", "|Z| (mΩ)", logx=True)

# ---- C2: PWM ripple and R61 heating, with the real 3-phase bridge current.
# The bridge's current from V+ is the sum of the phase currents whose high-side FET is on. With
# centre-aligned PWM and min-max injection (= SVPWM, what the firmware will use) that gives short
# pulses, mostly at 2x the PWM frequency. The phase currents change slowly compared to the PWM
# period, so each run freezes them at one electrical angle; 0, 15 and 30 degrees cover the whole
# pattern (it repeats every 60 degrees and mirrors at 30), and the worst angle is reported.
# ASSUMPTION: modulation index 0.6 and power factor 1 (close to the worst case for DC-link ripple).
R61_RATING_W = 1.0     # RL2512FK-070R1L, 2512 thick film
M_INDEX = 0.6
EDGE = 20e-9


def bridge_current(i_pk, f_pwm, theta_deg, t_end, m=M_INDEX):
    """PWL current source for the 3-phase bridge, plus its mean and ripple RMS (A)."""
    per = 1 / f_pwm
    ph = [math.radians(theta_deg + s) for s in (0, -120, 120)]
    i_x = [i_pk * math.cos(a) for a in ph]
    v_x = [m * math.cos(a) for a in ph]
    off = (max(v_x) + min(v_x)) / 2
    d_x = [0.5 + 0.5 * (v - off) for v in v_x]
    # carrier peak at T/2: phase x high-side on when t < d*T/2 or t > T - d*T/2
    cuts = sorted({0.0, per} | {d * per / 2 for d in d_x} | {per - d * per / 2 for d in d_x})
    seg = []
    for a, b in zip(cuts[:-1], cuts[1:]):
        mid = (a + b) / 2
        seg.append((a, b, sum(ix for ix, d in zip(i_x, d_x) if mid < d * per / 2 or mid > per - d * per / 2)))
    mean = sum((b - a) * v for a, b, v in seg) / per
    rms = math.sqrt(max(sum((b - a) * v * v for a, b, v in seg) / per - mean ** 2, 0))
    pts, prev = [], None
    for k in range(int(round(t_end / per))):
        for a, b, v in seg:
            if b - a < 3 * EDGE:
                continue
            ts = k * per + a
            if prev is None:
                pts.append((0.0, v))
            elif v != prev:
                pts += [(ts, prev), (ts + EDGE, v)]
            prev = v
    txt = " ".join(f"{t:.9g} {v:.6g}" for t, v in pts)
    # split only at spaces so numbers stay whole
    out, cur = [], ""
    for tok in txt.split(" "):
        if len(cur) + len(tok) > 200:
            out.append(cur)
            cur = ""
        cur += tok + " "
    out.append(cur)
    return "Iload vp 0 PWL(" + "\n+ ".join(out) + ")\n", mean, rms


c2_variants = [("no damper", dict(damper=False)),
               ("R61 0.1 Ω (as drawn)", dict(damp_r=0.1)),
               ("R61 0.3 Ω", dict(damp_r=0.3))]
pwm_rows, pwm_series = [], []
for i_ph in (20, 62):
    for f_pwm in (15e3, 20e3, 30e3):
        runs = [(1e-6, lab, kw) for lab, kw in c2_variants]
        if i_ph == 62:
            runs.append((2e-6, "R61 0.1 Ω (as drawn)", dict(damp_r=0.1)))
        for l_lead, label, kw in runs:
            damp = kw.get("damper", True)
            r61 = kw.get("damp_r", DAMP_R)
            worst = None
            for theta in (0, 15, 30):
                src, i_mean, i_rms = bridge_current(i_ph, f_pwm, theta, 2e-3)
                body = battery_dc(48, l_lead) + board(**kw) + src
                name = (f"C2_pwm_{i_ph}A_{int(f_pwm/1e3)}k_{int(l_lead*1e9)}nH_"
                        f"{'R' + format(r61, 'g') if damp else 'nodamp'}_{theta}deg").replace(".", "p")
                vec = ["v(vp)", "i(vi)"] + (["i(vdmp)"] if damp else [])
                d = sim(name, body, "tran 20n 2m 0 50n", vec)
                t = d["time"]
                w = [k for k in range(len(t)) if t[k] >= 1.5e-3]          # steady state: last 0.5 ms
                vw = [d["v(vp)"][k] for k in w]
                ib = [d["i(vi)"][k] for k in w]
                p_r61 = (integrate([t[k] for k in w], [r61 * d["i(vdmp)"][k] ** 2 for k in w])
                         / (t[w[-1]] - t[w[0]])) if damp else 0.0
                res = (max(vw) - min(vw), max(ib) - min(ib), p_r61, i_mean, i_rms, theta)
                if worst is None or res[0] > worst[0]:
                    worst = res
                if i_ph == 62 and f_pwm == 20e3 and l_lead == 1e-6 and theta == 0:
                    t0 = 1.8e-3
                    pwm_series.append((label, [(t[k] - t0) * 1e6 for k in w if t[k] >= t0],
                                       [d["v(vp)"][k] for k in w if t[k] >= t0]))
            pwm_rows.append((i_ph, f_pwm, l_lead, label, damp) + worst)
img_pwm = svg_plot("C2_ripple_62A_20k.svg", pwm_series, "C2: V+ ripple, 62 A at 20 kHz SVPWM, 1 µH lead",
                   "time (µs)", "V+ (V)")

report.append("## C. RC damper (R61 + C92–C99)\n")
report.append("**C1, bus impedance.** A 1 A test current at each frequency is pushed into V+, as the bridge would. "
              "The voltage it makes is the impedance. Without a damper, the battery lead and the ceramic bank "
              "form a resonance with a tall peak; the bridge's PWM current excites it if the PWM frequency "
              "is near that peak. Lower |Z| = calmer bus.\n")
report.append("| Lead L | Variant | Resonance | Peak |Z| | |Z| at 15 kHz | |Z| at 20 kHz | |Z| at 30 kHz |")
report.append("|---|---|---|---|---|---|---|")
for l_lead, label, fk, zk, z15, z20, z30 in z_rows:
    report.append(f"| {l_lead*1e6:.1f} µH | {label} | {fk/1e3:.1f} kHz | {zk*1e3:.0f} mΩ | "
                  f"{z15*1e3:.0f} mΩ | {z20*1e3:.0f} mΩ | {z30*1e3:.0f} mΩ |")
report.append(f"\n![impedance]({img_z})\n")
report.append("**C2, PWM ripple and R61 heating.** The bridge's real switched current: three phases, "
              "centre-aligned SVPWM, modulation index "
              f"{M_INDEX} and power factor 1 (*assumption*, near the worst case for DC-link ripple). The phase "
              "currents are frozen at 0°, 15° and 30° electrical and the worst angle is shown. Battery 48 V. "
              "Measured over the last 0.5 ms, after start-up has settled. "
              f"R61 is rated {R61_RATING_W:g} W; pass if it stays under half of that.\n")
report.append("| Phase current (peak) | PWM | Lead L | Variant | Bridge current: mean / ripple RMS | "
              "V+ ripple (pk-pk) | Battery current ripple (pk-pk) | R61 power |")
report.append("|---|---|---|---|---|---|---|---|")
for i_ph, f_pwm, l_lead, label, damp, vpp, ipp, p_r61, i_mean, i_rms, theta in pwm_rows:
    pr = f"{p_r61:.2f} W {flag(p_r61, R61_RATING_W / 2)}" if damp else "–"
    report.append(f"| {i_ph} A | {f_pwm/1e3:.0f} kHz | {l_lead*1e6:.1f} µH | {label} | "
                  f"{i_mean:.1f} A / {i_rms:.1f} A | {vpp:.2f} V | {ipp:.1f} A | {pr} |")
report.append(f"\n![ripple]({img_pwm})\n")

# ---- C3: damper size (lead's P11). More damper capacitors vs hot-plug peak and R61 heating.
c3_rows = []
for n_caps in (8, 16, 24):
    duf = DAMP_UF * n_caps / 8
    hp = []
    for l_lead in (1e-6, 2e-6):
        d = sim(f"C3_hotplug_{n_caps}caps_{int(l_lead*1e9)}nH", battery_step(VBAT_FULL, l_lead) + board(damp_uf=duf),
                "tran 5n 600u 0 20n", ["v(vp)"])
        hp.append(max(d["v(vp)"]))
    heat = []
    for i_ph in (20, 62):
        src, _, _ = bridge_current(i_ph, 20e3, 0, 2e-3)
        d = sim(f"C3_pwm_{n_caps}caps_{i_ph}A", battery_dc(48, 1e-6) + board(damp_uf=duf) + src,
                "tran 20n 2m 0 50n", ["v(vp)", "i(vdmp)"])
        t = d["time"]
        w = [k for k in range(len(t)) if t[k] >= 1.5e-3]
        heat.append(integrate([t[k] for k in w], [DAMP_R * d["i(vdmp)"][k] ** 2 for k in w]) / (t[w[-1]] - t[w[0]]))
    c3_rows.append((n_caps, duf, hp, heat))
report.append("**C3, damper size (P11).** More 10 µF damper capacitors (R61 0.1 Ω): the hot-plug peak drops, "
              "but R61 takes a larger share of the PWM ripple and gets hotter. 20 kHz SVPWM, angle 0°.\n")
report.append("| Damper caps | ≈ µF at 50 V | Hot-plug peak, 1 µH | Hot-plug peak, 2 µH | R61 at 20 A | R61 at 62 A |")
report.append("|---|---|---|---|---|---|")
for n_caps, duf, hp, heat in c3_rows:
    report.append(f"| {n_caps} × 10 µF{' (as drawn)' if n_caps == 8 else ''} | {duf:.0f} µF | "
                  f"{hp[0]:.1f} V {flag(hp[0], FET_VDS_MAX)} | {hp[1]:.1f} V {flag(hp[1], FET_VDS_MAX)} | "
                  f"{heat[0]:.2f} W | {heat[1]:.1f} W |")
report.append("")


# =========================================================================== A. power-up through a precharge
# ASSUMPTION: the PDB precharge is a resistor that charges the bus, then a main contact closes
# and shorts it (like an XT90-S anti-spark plug or a precharge relay). The lead is designing it;
# the resistor value and the close time are swept here.
# ASSUMPTION: each drive's logic (U7 12 V buck and everything after it) draws about 3 W once V+ passes
# ~30 V (U7 start, N25). Modelled as a constant-power load that switches on smoothly around 30 V.
C_DRIVE_UF = BANK_UF + DAMP_UF + 1.3 + 0.3      # bank + damper + C75/C76 + C24-C26, per drive
P_LOGIC_W = 3.0
V_TVS_MIN = 56.7                                  # D10 lowest breakdown: below this the TVS never conducts


def precharge_supply(v, l_lead, r_pre, t_close):
    return (
        f"Vbat bat 0 PWL(0 0 2n {v})\nRbat bat n1 25m\nLcab n1 n2 {l_lead}\nVi n2 pa 0\n"
        f"Rpre pa vp {r_pre}\n"
        # main contact: open, then closes at t_close (shorts the precharge resistor)
        "Smain pa vp ctl 0 SWMAIN\n.model SWMAIN SW(VT=0.5 VH=0.1 RON=2m ROFF=10Meg)\n"
        f"Vctl ctl 0 PWL(0 0 {t_close:g} 0 {t_close + 1e-6:g} 1)\n"
    )


def logic_load(n):
    return f"Bu7 vp 0 I = {P_LOGIC_W * n}/max(V(vp),1) * (1/(1+exp(-(V(vp)-30)*5)))\n"


pre_rows, pre_series = [], []
cases_a = [(r, n, 5) for n in (1, 8) for r in (2.2, 5, 10, 22)] + [(5, 1, k) for k in (1, 2, 3)]
for r_pre, n, k_tau in cases_a:
    tau = r_pre * C_DRIVE_UF * 1e-6 * n
    t_close = k_tau * tau
    t_end = t_close + 1e-3
    body = precharge_supply(VBAT_FULL, 1e-6, r_pre, t_close) + board(n=n) + logic_load(n)
    name = f"A_precharge_{r_pre:g}ohm_{n}drv_{k_tau}tau".replace(".", "p")
    d = sim(name, body, f"tran 0.5u {t_end:g} 0 0.25u\nlinearize", ["v(vp)", "v(pa)", "i(vi)"])
    t, v, va, ib = d["time"], d["v(vp)"], d["v(pa)"], d["i(vi)"]
    t30 = next((t[k] for k in range(len(t)) if v[k] >= 30), float("nan"))
    k_c = next(k for k in range(len(t)) if t[k] >= t_close)
    v_close = v[k_c]
    vpk = max(v)
    p_rpre = [(a - b) ** 2 / r_pre for a, b in zip(va[:k_c], v[:k_c])]
    e_rpre = integrate(t[:k_c], p_rpre)
    pre_rows.append((r_pre, n, k_tau, tau, t30, v_close, vpk, max(ib), max(p_rpre), e_rpre))
    if n == 1 and r_pre == 5:
        pre_series.append((f"closes at {k_tau}τ", [x * 1e3 for x in t], v))
img_pre = svg_plot("A_precharge_5ohm_1drive.svg", pre_series,
                   "A: power-up through a 5 Ω precharge, 1 drive", "time (ms)", "V+ (V)",
                   hlines=[(VBAT_FULL, "50.4 V"), (30, "U7 starts ≈ 30 V")])

report.append("## A. Power-up through a precharge\n")
report.append("*Assumption:* the PDB precharge is a resistor that charges the bus, then a main contact closes "
              "across it (like an XT90-S anti-spark plug or a precharge relay). The lead is designing it, so the "
              "resistor and the close time are swept. Each drive ≈ "
              f"{C_DRIVE_UF:.0f} µF at 50 V and ≈ {P_LOGIC_W:g} W of logic load once V+ passes ≈ 30 V "
              "(*assumption*). 1 µH battery lead. τ = R × C is the charging time constant; "
              "after 5τ the bus is at 99 % of the battery voltage.\n")
report.append(f"Pass if the peak stays under {V_TVS_MIN} V, so the TVS never conducts and nothing rings hard.\n")
report.append("| R precharge | Drives | Contact closes at | τ | U7 starts at | V+ when contact closes | Peak V+ | "
              "Peak battery current | Peak resistor power | Resistor energy |")
report.append("|---|---|---|---|---|---|---|---|---|---|")
for r_pre, n, k_tau, tau, t30, v_close, vpk, ipk, ppk, e in pre_rows:
    report.append(f"| {r_pre:g} Ω | {n} | {k_tau}τ = {k_tau*tau*1e3:.2f} ms | {tau*1e3:.2f} ms | "
                  f"{t30*1e3:.2f} ms | {v_close:.1f} V | {vpk:.1f} V {'✅' if vpk < V_TVS_MIN else '❌'} | "
                  f"{ipk:.0f} A | {ppk:.0f} W | {e:.2f} J |")
report.append(f"\n![precharge]({img_pre})\n")


# =========================================================================== D. regen, battery disconnected
# Hardware OV trip (N36): V+ -> R55 49.9k + R56 49.9k -> VBUS_FAST (R57 4.7k, C89 1 nF to GND) -> PA1
# COMP1 -> TIM1 break -> all low sides on (N43), so the bridge stops pushing current into V+.
# COMP1 propagation: 16.7 ns typ, 31 ns max (STM32G474 datasheet, Table 79).
# ASSUMPTION: trip level 53 V (set by firmware through the comparator's DAC, planned 52-54 V).
# ASSUMPTION: break -> DRV8353 -> FETs switched takes 0.2-1 us (sweep).
DIV_FAST = 4.7 / (49.9 + 49.9 + 4.7)
V_TRIP = 53.0


def vbus_fast():
    return "R55 vp f1 49.9k\nR56 f1 vf 49.9k\nR57 vf 0 4.7k\nC89 vf 0 1n\n"


def ov_trip(td, enabled=True):
    """COMP1 + TIM1 break + gate driver: output node cd goes to 0.5 V td after VBUS_FAST crosses the trip level."""
    k = 2 if enabled else 0
    return (f"Bcmp cs 0 V = {k}/(1+exp(-(V(vf)-{V_TRIP * DIV_FAST:.5f})*500))\n"
            # latch: the TIM1 break stays set until firmware re-arms it (diode + hold capacitor)
            "Dlat cs lt DLAT\n.model DLAT D(IS=1e-14)\nClt lt 0 10p\nRlt lt 0 1G\n"
            "Bbuf lb 0 V = V(lt)\n"
            # a matched 50 ohm transmission line is a pure delay (output = half the input)
            f"Rsd lb cs1 50\nTdly cs1 0 cd 0 Z0=50 TD={td:g}\nRld cd 0 50\n")


reg_rows, reg_series = [], []
for i_reg in (10, 30, 62):
    for td, enabled in ((0.2e-6, True), (1e-6, True), (1e-6, False)):
        body = (
            # battery connected (steady 50.4 V), then disconnected at 10 us (BMS or connector opens)
            "Vbat bat 0 DC 50.4\nRbat bat n1 25m\nLcab n1 n2 1u\n"
            "Sbat n2 vp cbat 0 SWB\n.model SWB SW(VT=0.5 VH=0.1 RON=1m ROFF=10Meg)\n"
            "Vcb cbat 0 PWL(0 1 10u 1 10.1u 0)\n"
            + board() + logic_load(1) + vbus_fast() + ov_trip(td, enabled)
            # braking current into V+ from 20 us, stopped when the trip fires
            + "Vst st 0 PWL(0 0 20u 0 21u 1)\n"
            f"Breg 0 vp I = {i_reg}*V(st)*(1-1/(1+exp(-(V(cd)-0.25)*200)))\n"
        )
        t_end = 300e-6
        name = f"D_regen_{i_reg}A_" + (f"trip{td*1e6:g}us" if enabled else "notrip").replace(".", "p")
        d = sim(name, body, f"tran 10n {t_end:g} 0 20n", ["v(vp)", "v(cd)", "i(vtvs)"])
        t, v = d["time"], d["v(vp)"]
        t53 = next((t[k] for k in range(len(t)) if v[k] >= V_TRIP), float("nan"))
        t_off = next((t[k] for k in range(len(t)) if d["v(cd)"][k] >= 0.25), float("nan"))
        t76 = next((t[k] for k in range(len(t)) if v[k] >= U7_VIN_MAX), float("nan"))
        reg_rows.append((i_reg, td, enabled, max(v), t_off - t53, t76 - 20e-6, max(d["i(vtvs)"])))
        if i_reg == 30:
            reg_series.append(((f"trip, {td*1e6:g} µs" if enabled else "no trip"),
                               [x * 1e6 for x in t if x <= 150e-6], [vv for x, vv in zip(t, v) if x <= 150e-6]))
img_reg = svg_plot("D_regen_30A.svg", reg_series, "D: 30 A braking, battery disconnected", "time (µs)", "V+ (V)",
                   hlines=[(V_TRIP, "53 V trip"), (U7_VIN_MAX, "76 V U7 limit"), (FET_VDS_MAX, "80 V FETs")])

# ---- D2: false trips. At full battery, does normal PWM ripple reach the trip level?
ft_rows = []
for i_ph in (20, 62):
    for f_pwm in (15e3, 20e3, 30e3):
        worst = 0.0
        for theta in (0, 15, 30):
            src, _, _ = bridge_current(i_ph, f_pwm, theta, 2e-3)
            body = battery_dc(VBAT_FULL, 1e-6) + board() + vbus_fast() + src
            name = f"D2_falsetrip_{i_ph}A_{int(f_pwm/1e3)}k_{theta}deg"
            d = sim(name, body, "tran 20n 2m 0 50n", ["v(vp)", "v(vf)"])
            w = [k for k in range(len(d["time"])) if d["time"][k] >= 1.5e-3]
            worst = max(worst, max(d["v(vp)"][k] for k in w), )
            seen = max(d["v(vf)"][k] for k in w) / DIV_FAST
            worst_seen = seen if theta == 0 else max(worst_seen, seen)
        ft_rows.append((i_ph, f_pwm, worst, worst_seen))

report.append("## D. Braking with the battery disconnected (hardware OV trip)\n")
report.append("The battery is disconnected at full charge (50.4 V), then the motor brakes and pushes current into "
              "V+. The only thing that stops the rise is the hardware trip: VBUS_FAST (R55–R57, C89 1 nF, "
              f"τ ≈ 4.5 µs) → COMP1 (17–31 ns) → TIM1 break → all low sides on (N43). Trip level "
              f"{V_TRIP:g} V (*assumption*, set by firmware). Break → FETs switched: 0.2 or 1 µs (*assumption*). "
              "\"No trip\" shows what happens if the trip is not configured.\n")
report.append("| Braking current | Trip | Peak V+ | Delay from 53 V to bridge off | Time to reach 76 V (U7 limit) | Peak TVS current |")
report.append("|---|---|---|---|---|---|")
for i_reg, td, enabled, vpk, dly, t76, itv in reg_rows:
    trip = f"yes, +{td*1e6:g} µs" if enabled else "**no**"
    dl = f"{dly*1e6:.1f} µs" if enabled else "–"
    reach = f"{t76*1e6:.0f} µs" if t76 == t76 else "never"
    report.append(f"| {i_reg} A | {trip} | {vpk:.1f} V {flag(vpk, FET_VDS_MAX) if not enabled else ('✅' if vpk < V_TVS_MIN else '❌')} | "
                  f"{dl} | {reach} | {itv:.1f} A |")
report.append(f"\n![regen]({img_reg})\n")
report.append("**D2, false trips.** Battery at 50.4 V (full), the bridge running with the real SVPWM current "
              "(as in C2, worst angle), board as drawn. \"Seen by the trip\" is VBUS_FAST converted back to bus "
              "volts, after the C89 filter. If it reaches the trip level, the drive shuts down during normal "
              "running.\n")
report.append(f"| Phase current (peak) | PWM | Peak V+ | Peak seen by the trip | Margin to {V_TRIP:g} V |")
report.append("|---|---|---|---|---|")
for i_ph, f_pwm, vpk, seen in ft_rows:
    m = V_TRIP - seen
    report.append(f"| {i_ph} A | {f_pwm/1e3:.0f} kHz | {vpk:.1f} V | {seen:.1f} V | "
                  f"{'✅' if m > 1 else ('⚠️' if m > 0 else '❌')} {m:+.1f} V |")


# =========================================================================== E. load steps
# ASSUMPTION: U7 turns off when EN/UVLO falls below ~1.09 V (MAX1776x family value; check the MAX17760
# datasheet). R51 3.32M / R52 140k -> on at 1.215 V = 30.0 V, off at ~26.9 V.
EN_DIV = 140 / (3320 + 140)
V_U7_OFF = 1.09 / EN_DIV
step_rows, step_series = [], []
cases_e = []
for r_bat in (0.025, 0.1):                       # ASSUMPTION: 25 mOhm good pack + cable, 100 mOhm cold/empty pack
    for l_lead in (1e-6, 2e-6):
        cases_e += [("step", 36.0, 0, 30, 1e-6, l_lead, r_bat), ("step", 36.0, 0, 62, 1e-6, l_lead, r_bat)]
cases_e += [("step", 36.0, 0, 62, 100e-6, 2e-6, 0.1),
            ("release", VBAT_FULL, 30, 0, 1e-6, 2e-6, 0.025), ("release", VBAT_FULL, 30, 0, 100e-6, 2e-6, 0.025),
            ("release", VBAT_FULL, 62, 0, 1e-6, 2e-6, 0.025),
            ("release", VBAT_FULL, 62, 0, 100e-6, 2e-6, 0.025)]
for kind, vb, i0, i1, tr, l_lead, r_bat in cases_e:
    t0 = 100e-6
    body = (f"Vbat bat 0 DC {vb}\nRbat bat n1 {r_bat}\nLcab n1 n2 {l_lead}\nVi n2 vp 0\n"
            + board() + logic_load(1)
            + f"Iload vp 0 PWL(0 {i0} {t0:g} {i0} {t0 + tr:g} {i1})\n")
    name = f"E_{kind}_{vb:g}V_{i0}to{i1}A_{tr*1e6:g}us_{int(l_lead*1e9)}nH_{r_bat*1e3:g}mohm".replace(".", "p")
    d = sim(name, body, "tran 10n 800u 0 20n", ["v(vp)", "i(vi)"])
    t, v = d["time"], d["v(vp)"]
    after = [v[k] for k in range(len(t)) if t[k] >= t0]
    v_final = v[-1]
    ts = settle_time([x for x in t if x >= t0], after, v_final, 0.5) - t0
    step_rows.append((kind, vb, i0, i1, tr, l_lead, r_bat, min(after), max(after), v_final, ts))
    if kind == "step" and i1 == 30 and tr == 1e-6 and r_bat == 0.025:
        step_series.append((f"0→30 A, {l_lead*1e6:g} µH", [(x - t0) * 1e6 for x in t if x >= t0 - 20e-6],
                            [vv for x, vv in zip(t, v) if x >= t0 - 20e-6]))
img_step = svg_plot("E_step_36V_30A.svg", step_series, "E: 0 → 30 A load step at 36 V (empty battery)",
                    "time after the step (µs)", "V+ (V)")

report.append("## E. Load steps\n")
report.append("The bridge's average current jumps (the PWM ripple itself is in C2). A 1 µs edge is a worst case; "
              "a real current loop takes ~100 µs. **Step:** empty battery (36 V), does V+ stay above U7's turn-off "
              f"(≈ {V_U7_OFF:.1f} V, *assumption* from a 1.09 V EN/UVLO falling threshold, R51/R52)? "
              "**Release:** full battery (50.4 V), current suddenly stops; how high does V+ jump? Battery "
              "resistance 25 mΩ (good pack) or 100 mΩ (cold or nearly empty pack, *assumption*).\n")
report.append("| Case | Battery | Current | Edge | Lead L | Battery R | Lowest V+ | Highest V+ | Final V+ | Settles (±0.5 V) |")
report.append("|---|---|---|---|---|---|---|---|---|---|")
for kind, vb, i0, i1, tr, l_lead, r_bat, vmin, vmax, vfin, ts in step_rows:
    if kind == "step":
        mk = "✅" if vmin > V_U7_OFF + 2 else ("⚠️" if vmin > V_U7_OFF else "❌")
        lo, hi = f"{vmin:.1f} V {mk}", f"{vmax:.1f} V"
    else:
        mk = "✅" if vmax < V_TRIP else ("⚠️ OV trip" if vmax < V_TVS_MIN else "❌")
        lo, hi = f"{vmin:.1f} V", f"{vmax:.1f} V {mk}"
    report.append(f"| {kind} | {vb:g} V | {i0} → {i1} A | {tr*1e6:g} µs | {l_lead*1e6:g} µH | {r_bat*1e3:g} mΩ | "
                  f"{lo} | {hi} | {vfin:.1f} V | {ts*1e6:.0f} µs |")
report.append(f"\n![step]({img_step})\n")


# =========================================================================== F. sensing at extremes
# ---- F1: bus dividers (VBUS: R24/R25/R26 + C31 100 nF; VBUS_FAST: R55/R56/R57 + C89 1 nF; the three
# phase dividers are the same ratio). ADC pin protection modelled as diodes to +3.3 V and GND.
# ASSUMPTION: STM32 pin clamp ~ a 0.5 V diode; injection limit 5 mA (datasheet I_INJ for FT pins is
# -5/+N/A, so any positive injection must stay small).
LSB = 3.3 / 4096
d_div = sim("F1_divider_dc",
            "Vin vp 0 DC 0\nV33 r33 0 3.3\nR24 vp m 49.9k\nR25 m pin 49.9k\nR26 pin 0 4.7k\n"
            "Dhi pin r33 DCL\nDlo 0 pin DCL\n.model DCL D(IS=1e-12 N=1.5)\n",
            "dc Vin 0 100 0.1\nlet iinj = i(v33)", ["v(pin)", "iinj"])
vin = d_div[list(d_div)[0]]
f1_rows = []
for vb in (36, 48, 50.4, V_TRIP, 60, 73.4, 80, 90):
    k = min(range(len(vin)), key=lambda j: abs(vin[j] - vb))
    vp_ = d_div["v(pin)"][k]
    code = min(4095, int(vp_ / LSB))
    f1_rows.append((vb, vp_, code, max(d_div["iinj"][k], 0)))

# ---- F2: current-sense range. DRV8353 CSA: Vout = VREF/2 + G * I * 0.5 mOhm, linear 0.25 V .. VREF - 0.25 V.
d_csa = sim("F2_csa_dc",
            "Iph 0 x DC 0\nRsh x 0 0.5m\n"
            "B20 o20 0 V = max(0.25, min(3.05, 1.65 + 20*V(x)))\n"
            "B40 o40 0 V = max(0.25, min(3.05, 1.65 + 40*V(x)))\nRo20 o20 0 1Meg\nRo40 o40 0 1Meg\n",
            "dc Iph -100 100 0.5", ["v(o20)", "v(o40)"])
iph = d_csa[list(d_csa)[0]]
f2_rows = []
for i_t in (-80, -70, -62, -20, 0, 20, 62, 70, 80):
    k = min(range(len(iph)), key=lambda j: abs(iph[j] - i_t))
    f2_rows.append((i_t, d_csa["v(o20)"][k], d_csa["v(o40)"][k]))

# ---- F3: temperature inputs. FET NTC: 10k pull-up (R27/R31) to +3VA, 10k NTC; motor NTC: R35 10k + R39 1k.
B_NTC = 3380   # ASSUMPTION: Murata NCP18XH103F03RB class; the motor's own NTC is unknown
d_t = sim("F3_ntc",
          "Vt t 0 25\nVref ref 0 3.3\n"
          f"R31 ref n 10k\nBth n 0 I=V(n)/(10k*exp({B_NTC}*(1/(V(t)+273.15)-1/298.15)))\nC34 n 0 100n\n"
          f"R35 ref m 10k\nR39 m x 1k\nBmot x 0 I=V(x)/(10k*exp({B_NTC}*(1/(V(t)+273.15)-1/298.15)))\nC35 m 0 100n\n",
          "dc Vt -40 150 1", ["v(n)", "v(m)"])
T = d_t[list(d_t)[0]]


def r_to_t(r):
    return 1 / (1 / 298.15 + math.log(r / 10e3) / B_NTC) - 273.15


f3_rows = []
for tc in (-40, -20, 0, 25, 80, 120, 150):
    i = min(range(len(T)), key=lambda j: abs(T[j] - tc))
    j0, j1 = max(i - 1, 0), min(i + 1, len(T) - 1)
    res = abs(LSB / ((d_t["v(n)"][j1] - d_t["v(n)"][j0]) / (T[j1] - T[j0])))
    vm = d_t["v(m)"][i]
    r_meas = 10e3 * vm / (3.3 - vm)
    f3_rows.append((tc, d_t["v(n)"][i], res, vm, r_to_t(r_meas), r_to_t(r_meas - 1e3)))

report.append("## F. Sensing circuits at the extremes\n")
report.append("**F1, bus voltage dividers** (VBUS R24–R26 with C31 100 nF; VBUS_FAST R55–R57 with C89 1 nF; the "
              f"phase dividers use the same ratio {DIV_FAST:.5f}). Pin clamp diodes to +3.3 V and GND "
              "(*assumption*). ADC full scale = 73.4 V.\n")
report.append("| V+ | ADC pin | ADC code | Current into the pin clamp |\n|---|---|---|---|")
for vb, vp_, code, iinj in f1_rows:
    mk = "✅" if vp_ < 3.3 else ("⚠️" if iinj < 1e-3 else "❌")
    report.append(f"| {vb:g} V | {vp_:.3f} V {mk} | {code} | {iinj*1e6:.0f} µA |")
report.append(f"\nResolution: {LSB/DIV_FAST*1e3:.1f} mV of bus voltage per ADC step. The 53 V trip level is "
              f"{V_TRIP*DIV_FAST:.3f} V at PA1.\n")
report.append("**F2, current-sense range** (0.5 mΩ shunts R14, DRV8353 amplifier, VREF 3.3 V, linear output "
              "0.25–3.05 V). A saturated output means the firmware sees a wrong (too small) current.\n")
report.append("| Phase current | Output, gain 20 | Output, gain 40 |\n|---|---|---|")
for i_t, o20, o40 in f2_rows:
    s = lambda o: f"{o:.3f} V " + ("❌ saturated" if o <= 0.2501 or o >= 3.0499 else "✅")
    report.append(f"| {i_t:+d} A | {s(o20)} | {s(o40)} |")
report.append(f"\nGain 40: ±70 A range, {LSB/(40*0.5e-3)*1e3:.0f} mA per ADC step. "
              f"Gain 20: ±140 A, {LSB/(20*0.5e-3)*1e3:.0f} mA per step.\n")
report.append(f"**F3, temperature inputs** (10 kΩ pull-up to +3VA, 10 kΩ NTC, B = {B_NTC} *assumed*; motor "
              "channel has R39 1 kΩ in series).\n")
report.append("| True temp | FET NTC pin | FET resolution | Motor pin | Motor reading, R39 ignored | Motor reading, R39 subtracted |")
report.append("|---|---|---|---|---|---|")
for tc, vn, res, vm, t_ign, t_sub in f3_rows:
    report.append(f"| {tc} °C | {vn:.3f} V | {res:.3f} °C/step | {vm:.3f} V | {t_ign:.1f} °C | {t_sub:.1f} °C |")
report.append("")

# --------------------------------------------------------------------------- write report
(HERE / "results_dec.md").write_text("\n".join(report) + "\n", encoding="utf-8")
import sys
sys.stdout.reconfigure(encoding="utf-8")
print("\n".join(report))
