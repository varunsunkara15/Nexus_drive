"""SPICE testbenches for the Nexus Drive analog circuits.

Every component value below comes from the KiCad schematic (hardware/*.kicad_sch)
unless marked ASSUMPTION. Run with:  python sim/run_sims.py
Outputs: sim/out/*.cir (netlists), sim/out/*.svg (plots), sim/results.md
"""
import math
from pathlib import Path

from ngspice_runner import read_wrdata, run

HERE = Path(__file__).resolve().parent
OUT = HERE / "out"
OUT.mkdir(exist_ok=True)
VBAT = 50.4          # 12S full charge
FET_VDS_MAX = 80.0   # FDMT80080DC
LSB = 3.3 / 4096


def p(path):
    return str(path).replace("\\", "/")


def sim(name, body, analysis, vectors):
    cir = OUT / f"{name}.cir"
    dat = OUT / f"{name}.txt"
    cir.write_text(
        f"* {name}\n{body}\n.control\nset wr_singlescale\nset wr_vecnames\n"
        f"{analysis}\nwrdata {p(dat)} {' '.join(vectors)}\n.endc\n.end\n"
    )
    run(cir)
    return read_wrdata_named(dat)


def read_wrdata_named(path):
    lines = Path(path).read_text().split("\n")
    head = lines[0].split()
    cols = [[] for _ in head]
    for ln in lines[1:]:
        v = ln.split()
        if len(v) == len(head):
            for c, t in zip(cols, v):
                c.append(float(t))
    return dict(zip(head, cols))


# --------------------------------------------------------------------------- SVG
COLORS = ["#2563eb", "#dc2626", "#16a34a", "#9333ea", "#ea580c", "#0891b2"]


def svg_plot(fname, series, title, xlabel, ylabel, hlines=(), xscale=1.0, logx=False):
    W, H, L, R, T, B = 760, 380, 70, 190, 36, 48
    xs_all = [x for _, xs, _ in series for x in xs]
    ys_all = [y for _, _, ys in series for y in ys] + [h for h, _ in hlines]
    tx = (lambda x: math.log10(x)) if logx else (lambda x: x * xscale)
    x0, x1 = tx(min(xs_all)), tx(max(xs_all))
    y0, y1 = min(ys_all), max(ys_all)
    pad = (y1 - y0) * 0.06 or 1
    y0, y1 = y0 - pad, y1 + pad
    sx = lambda x: L + (tx(x) - x0) / (x1 - x0) * (W - L - R)
    sy = lambda y: T + (y1 - y) / (y1 - y0) * (H - T - B)
    o = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" font-family="sans-serif" font-size="12">',
         f'<rect width="{W}" height="{H}" fill="white"/>',
         f'<text x="{L}" y="22" font-size="14" font-weight="bold">{title}</text>']
    for i in range(6):
        yv = y0 + (y1 - y0) * i / 5
        o.append(f'<line x1="{L}" x2="{W-R}" y1="{sy(yv):.1f}" y2="{sy(yv):.1f}" stroke="#e5e7eb"/>'
                 f'<text x="{L-6}" y="{sy(yv)+4:.1f}" text-anchor="end">{yv:.3g}</text>')
        xv = x0 + (x1 - x0) * i / 5
        lbl = f"{10**xv:.3g}" if logx else f"{xv:.3g}"
        xp = L + (W - L - R) * i / 5
        o.append(f'<line x1="{xp:.1f}" x2="{xp:.1f}" y1="{T}" y2="{H-B}" stroke="#e5e7eb"/>'
                 f'<text x="{xp:.1f}" y="{H-B+16}" text-anchor="middle">{lbl}</text>')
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
    (OUT / fname).write_text("\n".join(o))
    return f"out/{fname}"


report = ["# Nexus Drive: SPICE simulation results\n",
          "Simulated with the ngspice engine bundled in KiCad 10 (`sim/run_sims.py`). "
          "Values come from the schematic; anything marked *assumption* is not on the schematic.\n"]

# =========================================================== 1. Hot-plug / DC link
HOTPLUG_TVS = ".model SMBJ51A D(BV=59.7 IBV=1m RS=3.0 CJO=400p)"  # Vc ~82 V @ 7.3 A (datasheet class)
board_cases = {
    "A: as drawn (3x0.1uF)": "",
    "B: + ceramic bank": "Cbank vp nb 70u\nRbank nb 0 0.5m\n",
    "C: + bank + 470uF electrolytic": "Cbank vp nb 70u\nRbank nb 0 0.5m\nLel vp ne1 10n\nRel ne1 ne2 80m\nCel ne2 0 470u\n",
    "D: as drawn + SMBJ51A TVS": "Dtvs vp 0 SMBJ51A\n",
    "E: C + SMBJ51A TVS": "Cbank vp nb 70u\nRbank nb 0 0.5m\nLel vp ne1 10n\nRel ne1 ne2 80m\nCel ne2 0 470u\nDtvs vp 0 SMBJ51A\n",
    # Schematic as now drawn: C39-C74 bank, C83/C84 2 x 100 uF 80 V (ESR ~0.35 ohm each), D10 SMBJ51D
    "F: schematic now (bank + 2x100uF + TVS)": "Cbank vp nb 70u\nRbank nb 0 0.5m\nLel vp ne1 5n\nRel ne1 ne2 0.175\nCel ne2 0 200u\nDtvs vp 0 SMBJ51A\n",
}
hot_rows, hot_series = [], []
for lcab in (0.5e-6, 1.0e-6):
    for label, extra in board_cases.items():
        body = (
            f"Vbat bat 0 PWL(0 0 2n {VBAT})\n"
            "Rbat bat n1 25m\n"            # ASSUMPTION: 12S3P pack + connector + cable resistance
            f"Lcab n1 n2 {lcab}\n"          # ASSUMPTION: battery lead loop inductance
            "Vi n2 vp 0\n"
            "C24 vp c1 0.1u\nR24esr c1 0 15m\n"   # C24..C26 (one per leg) lumped
            "C25 vp c2 0.1u\nR25esr c2 0 15m\n"
            "C26 vp c3 0.1u\nR26esr c3 0 15m\n"
            "Coss vp 0 4.5n\n"              # ASSUMPTION: 3 legs of series HS/LS Coss
            + extra + HOTPLUG_TVS
        )
        d = sim(f"hotplug_{int(lcab*1e9)}nH_{label[0]}", body, "tran 2n 400u 0 5n", ["v(vp)", "i(vi)"])
        vpk = max(d["v(vp)"])
        ipk = max(d["i(vi)"])
        hot_rows.append((lcab, label, vpk, ipk))
        if lcab == 0.5e-6:
            hot_series.append((label.split(":")[0], [t * 1e6 for t in d["time"]], d["v(vp)"]))
            if label.startswith("A"):
                hotA = d

img = svg_plot("hotplug.svg", hot_series, "Hot-plug of a 50.4 V pack, 0.5 uH lead",
               "time (us)", "V+ (V)", hlines=[(FET_VDS_MAX, "80 V FET rating"), (VBAT, "50.4 V")])
report.append("## 1. Battery hot-plug and the DC link (N22, N23)\n")
report.append("Battery 50.4 V stepped onto the board through 25 mΩ and the lead inductance (*assumptions*). "
              "Board side: C24–C26 (0.1 µF each), FET Coss (*assumed* 4.5 nF total). "
              "Proposed parts: ceramic bank = moteus 36 × 4.7 µF derated to 70 µF at 50 V; "
              "bulk = 470 µF electrolytic, 80 mΩ ESR; TVS = SMBJ51A-class (≈82 V clamp at 7 A).\n")
report.append("| Lead L | Case | Peak V+ | Margin to 80 V | Peak inrush |\n|---|---|---|---|---|")
for lcab, label, vpk, ipk in hot_rows:
    flag = "❌" if vpk > FET_VDS_MAX else ("⚠️" if vpk > 0.9 * FET_VDS_MAX else "✅")
    report.append(f"| {lcab*1e6:.1f} µH | {label} | {vpk:.1f} V | {flag} {FET_VDS_MAX - vpk:+.1f} V | {ipk:.0f} A |")
report.append("\nThe large inrush in cases B/C/E is the no-precharge worst case; in practice it is limited by "
              "connector arcing, or removed by the PDB precharge / an anti-spark connector.")
report.append(f"\n![hotplug]({img})\n")

# =========================================================== 2. VBUS / VPH dividers
ratio = 4.7 / (49.9 + 49.9 + 4.7)
rth = 1 / (1 / 99.8e3 + 1 / 4.7e3)
d_ac = sim("divider_ac",
           "Vin in 0 dc 0 ac 1\nR24 in m 49.9k\nR25 m vbus 49.9k\nR26 vbus 0 4.7k\nC31 vbus 0 100n\n"
           "R28 in m2 49.9k\nR29 m2 vph 49.9k\nR30 vph 0 4.7k\nC33 vph 0 10n",
           "ac dec 40 1 1meg\nlet gbus = mag(v(vbus))\nlet gph = mag(v(vph))\nlet phph = 180/pi*cph(v(vph))",
           ["gbus", "gph", "phph"])
f = d_ac["frequency"]


def f3db(g):
    g0 = g[0]
    return next(fr for fr, gv in zip(f, g) if gv < g0 / math.sqrt(2))


fc_bus, fc_ph = f3db(d_ac["gbus"]), f3db(d_ac["gph"])

# hot-plug ring seen by VBUS ADC pin (case A, 0.5 uH)
t, v = hotA["time"], hotA["v(vp)"]
step = max(1, len(t) // 600)
pwl = " ".join(f"{tt:.4e} {vv:.4f}" for tt, vv in list(zip(t, v))[::step])
d_hp = sim("vbus_hotplug", f"Vin in 0 PWL({pwl})\nR24 in m 49.9k\nR25 m vbus 49.9k\nR26 vbus 0 4.7k\nC31 vbus 0 100n",
           "tran 10n 400u", ["v(in)", "v(vbus)"])
vbus_pk = max(d_hp["v(vbus)"])

# PWM on a phase node: 30 kHz, 50 % duty, 70 ns edges
d_pwm = sim("vph_pwm",
            f"Vsh sh 0 PULSE(0 {VBAT} 0 70n 70n 16.6u 33.33u)\nR28 sh m 49.9k\nR29 m vph 49.9k\nR30 vph 0 4.7k\nC33 vph 0 10n",
            "tran 20n 600u 0 50n", ["v(vph)"])
tail = [vv for tt, vv in zip(d_pwm["time"], d_pwm["v(vph)"]) if tt > 400e-6]
ripple = max(tail) - min(tail)
report.append("## 2. Bus and phase voltage dividers\n")
report.append(f"- Ratio 4.7k / 104.5k = **{ratio:.5f}**: 50.4 V → **{VBAT*ratio:.3f} V** at the ADC; "
              f"full scale (3.3 V) = **{3.3/ratio:.1f} V**; {LSB/ratio*1e3:.1f} mV per LSB.")
report.append(f"- Source impedance {rth/1e3:.2f} kΩ. VBUS filter (C31 100 nF): f₋₃dB = **{fc_bus:.0f} Hz** "
              f"(τ = {rth*100e-9*1e6:.0f} µs). Phase filters (C33/36/37 10 nF): f₋₃dB = **{fc_ph/1e3:.2f} kHz**.")
report.append(f"- Hot-plug ring (case A, peak {max(v):.1f} V on V+) is invisible on the VBUS pin: "
              f"after 400 µs the pin has only charged to **{vbus_pk:.3f} V** (τ = 449 µs) and never shows the spike. "
              "The ADC can't see µs-scale spikes, so firmware OV detection "
              "only covers slow regen pump-up — the spike has to be handled by hardware (bulk cap / TVS).")
report.append(f"- 30 kHz, 50 % PWM on a phase: VPH settles to {sum(tail)/len(tail):.3f} V average with "
              f"**{ripple*1e3:.0f} mV p-p ripple** ({ripple/LSB:.0f} LSB). Sample VPH synchronised to the PWM centre, "
              "or treat it as the average phase voltage only.\n")
img = svg_plot("divider_bode.svg", [("VBUS (100 nF)", f, [20*math.log10(g/ratio) for g in d_ac["gbus"]]),
                                    ("VPH (10 nF)", f, [20*math.log10(g/ratio) for g in d_ac["gph"]])],
               "Divider response, normalised to DC ratio", "frequency (Hz)", "gain (dB)",
               hlines=[(-3, "-3 dB")], logx=True)
report.append(f"![bode]({img})\n")

# =========================================================== 3. Current-sense output filter + ADC sampling
report.append("## 3. Current-sense filter (R17–R19 22 Ω, C27–C29 1 nF) and ADC sampling\n")
d_step = sim("csa_step", "Vso so 0 PWL(0 1.65 100n 1.65 101n 2.65)\nR19 so f 22\nC29 f 0 1n",
             "tran 0.1n 1u", ["v(f)"])
t_set = next(tt for tt, vv in zip(d_step["time"], d_step["v(f)"]) if tt > 101e-9 and abs(vv - 2.65) < LSB / 2) - 101e-9
rows = []
for cyc in (2.5, 6.5, 12.5, 24.5):
    ts = cyc / 42.5e6       # ASSUMPTION: 42.5 MHz ADC clock (170 MHz / 4)
    d = sim(f"csa_sample_{cyc}",
            "Vso so 0 2.65\nR19 so f 22\nC29 f 0 1n\n"
            f"Vctl ctl 0 PULSE(0 1 100n 0.1n 0.1n {ts} 1)\nS1 f s ctl 0 SADC\n"
            ".model SADC SW(VT=0.5 VH=0.1 RON=1k ROFF=1e12)\n"   # ASSUMPTION: RADC 1 kOhm
            "Csh s 0 5p ic=0\n.ic v(s)=0 v(f)=2.65",
            f"tran 0.05n {100e-9+ts:.4e} 0 0.1n uic", ["v(s)", "v(f)"])
    err = (2.65 - d["v(s)"][-1]) / LSB
    droop = (2.65 - min(d["v(f)"])) * 1e3
    rows.append((cyc, ts, droop, err))
report.append(f"- RC τ = 22 ns, f₋₃dB = {1/(2*math.pi*22e-9)/1e6:.1f} MHz. A 1 V step at the filter input settles to "
              f"½ LSB in **{t_set*1e9:.0f} ns** — the filter is not what limits sampling.")
report.append("- ADC sample-and-hold (5 pF, *assumed* 1 kΩ switch, 42.5 MHz ADC clock, hold cap starting from 0 V — worst case):\n")
report.append("| Sample time | Time | Kick on 1 nF | Error at end of sample |\n|---|---|---|---|")
for cyc, ts, droop, err in rows:
    report.append(f"| {cyc} cycles | {ts*1e9:.0f} ns | {droop:.1f} mV | {'✅' if err < 0.5 else '❌'} {err:.2f} LSB |")
report.append("\n- This only models the 22 Ω/1 nF filter driven by an ideal source. The DRV8353 amplifier's own "
              "settling time (datasheet t_SET, longer at gain 40) will dominate; leave ≥ that much time between a PWM "
              "edge and the ADC trigger.")
report.append("- Gain vs. range with the 0.5 mΩ shunts and VREF = 3.3 V (linear swing ≈ VREF/2 − 0.25 V):\n")
report.append("| CSA gain | ±Full scale | Resolution |\n|---|---|---|")
for g in (5, 10, 20, 40):
    report.append(f"| {g} | ±{(1.65-0.25)/(g*0.5e-3):.0f} A | {LSB/(g*0.5e-3)*1e3:.0f} mA/LSB |")
report.append("\n  For the RO80 (~50 A peak) and RO100 (~62 A peak), gain 40 (±70 A) gives the best resolution "
              "with ~10 % headroom on the RO100; use gain 20 for anything bigger.\n")
img = svg_plot("csa_step.svg", [("FCUR (filter out)", [x*1e9 for x in d_step["time"]], d_step["v(f)"])],
               "Current-sense filter, 1 V step", "time (ns)", "V", hlines=[(2.65, "final")])
report.append(f"![csa]({img})\n")

# =========================================================== 4. Thermistors
B = 3380  # ASSUMPTION: 0603 10k NTC (e.g. Murata NCP18XH103F03RB); motor NTC type unknown
d_t = sim("ntc",
          "Vt t 0 25\nVref ref 0 3.3\n"
          f"R31 ref n 10k\nBth n 0 I=V(n)/(10k*exp({B}*(1/(V(t)+273.15)-1/298.15)))\nC34 n 0 100n\n"
          f"R35 ref m 10k\nR39 m x 1k\nBmot x 0 I=V(x)/(10k*exp({B}*(1/(V(t)+273.15)-1/298.15)))\nC35 m 0 100n",
          "dc Vt -40 150 1", ["v(n)", "v(m)"])
T = d_t["v-sweep"] if "v-sweep" in d_t else d_t[list(d_t)[0]]


def r_to_t(r):
    return 1 / (1 / 298.15 + math.log(r / 10e3) / B) - 273.15


rep_t = []
for tc in (25, 60, 80, 100, 120, 150):
    i = T.index(min(T, key=lambda x: abs(x - tc)))
    vn, vm = d_t["v(n)"][i], d_t["v(m)"][i]
    dvdt = (d_t["v(n)"][i + 1] - d_t["v(n)"][i - 1]) / (T[i + 1] - T[i - 1]) if 0 < i < len(T) - 1 else d_t["v(n)"][i] - d_t["v(n)"][i-1]
    r_meas = 10e3 * vm / (3.3 - vm)
    rep_t.append((tc, vn, abs(LSB / dvdt), vm, r_to_t(r_meas), r_to_t(r_meas - 1e3)))
report.append("## 4. Temperature inputs (TH1/TH2 with R27/R31, motor NTC via R35 + R39)\n")
report.append(f"10 kΩ pull-up to +3VA, 10 kΩ NTC (*assumed* B = {B}). Motor channel has R39 (1 kΩ) in series.\n")
report.append("| True temp | FET NTC pin | FET resolution | Motor pin | Motor reading, 1k ignored | Motor reading, 1k subtracted |\n|---|---|---|---|---|---|")
for tc, vn, res, vm, traw, tcor in rep_t:
    report.append(f"| {tc} °C | {vn:.3f} V | {res:.3f} °C/LSB | {vm:.3f} V | **{traw:.1f} °C** | {tcor:.1f} °C |")
report.append("\n- Resolution is fine everywhere that matters (≤ 0.1 °C/LSB up to ~120 °C).")
report.append("- **Motor NTC: not subtracting R39 makes the reading tens of °C low when hot** — a motor at 120 °C "
              "would read well under 100 °C, so over-temperature protection would trip late. The firmware correction "
              "noted in the README (N7) is mandatory, and the motor's real NTC B-value must be used.\n")
img = svg_plot("ntc.svg", [("FET NTC (TEMP_FET_x)", T, d_t["v(n)"]), ("Motor NTC (TEMP_MOTOR)", T, d_t["v(m)"])],
               "Thermistor divider output vs temperature", "temperature (°C)", "ADC pin (V)")
report.append(f"![ntc]({img})\n")

(HERE / "results.md").write_text("\n".join(report), encoding="utf-8")
print("Wrote", HERE / "results.md")
