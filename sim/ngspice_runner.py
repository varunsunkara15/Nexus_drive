"""Run a SPICE netlist with the ngspice engine bundled with KiCad 10.

Uses ngspice.dll through ctypes, so no separate SPICE install is needed.
"""
import ctypes
import os
from ctypes import CFUNCTYPE, c_bool, c_char_p, c_int, c_void_p

KICAD_BIN = os.environ.get("KICAD_BIN", r"C:\Program Files\KiCad\10.0\bin")
os.add_dll_directory(KICAD_BIN)
_ng = ctypes.CDLL(os.path.join(KICAD_BIN, "ngspice.dll"))

_log = []
_SendChar = CFUNCTYPE(c_int, c_char_p, c_int, c_void_p)
_SendStat = CFUNCTYPE(c_int, c_char_p, c_int, c_void_p)
_Exit = CFUNCTYPE(c_int, c_int, c_bool, c_bool, c_int, c_void_p)
_BGRun = CFUNCTYPE(c_int, c_bool, c_int, c_void_p)
_cb = (
    _SendChar(lambda s, i, p: (_log.append(s.decode(errors="replace")), 0)[1]),
    _SendStat(lambda s, i, p: 0),
    _Exit(lambda *a: 0),
    _BGRun(lambda *a: 0),
)
_ng.ngSpice_Init(_cb[0], _cb[1], _cb[2], None, None, _cb[3], None)


def run(netlist_path):
    """Source a netlist (its .control block does the analysis) and return the log."""
    _log.clear()
    _ng.ngSpice_Command(("source " + str(netlist_path).replace("\\", "/")).encode())
    _ng.ngSpice_Command(b"remcirc")
    log = "\n".join(_log)
    if "error" in log.lower() and "No. of Data Rows" not in log:
        raise RuntimeError(log)
    return log


def read_wrdata(path):
    """Parse an ngspice wrdata file: returns x list and a list of y columns."""
    xs, ys = [], None
    with open(path) as f:
        for line in f:
            v = [float(t) for t in line.split()]
            if not v:
                continue
            xs.append(v[0])
            cols = v[1::2]
            if ys is None:
                ys = [[] for _ in cols]
            for c, y in zip(ys, cols):
                c.append(y)
    return xs, ys
