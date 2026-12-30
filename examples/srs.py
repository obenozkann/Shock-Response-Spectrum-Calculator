"""Python 3 ctypes wrapper for Srs.dll. No third-party packages required."""
import ctypes as ct
from pathlib import Path

I, D = ct.c_int32, ct.c_double
P = ct.POINTER(D)
arch = "x64" if ct.sizeof(ct.c_void_p) == 8 else "x86"
dll = ct.CDLL(str(Path(__file__).resolve().parents[1] / "bin" / arch / "Srs.dll"))


def _bind(name, *args):
    func = getattr(dll, "srs_" + name)
    func.argtypes = args
    func.restype = I
    return func


version = _bind("version")
_grid = _bind("grid", D, D, I, P, I, ct.POINTER(I))
_base = _bind("base", P, I, D, P, I, D, I, I, P, I)
_history = _bind("half_history", D, D, D, D, D, I, P, I)
_half = _bind("half_spectrum", D, D, P, I, D, I, P, I)
_force = _bind("force", P, I, D, D, P, I, D, I, P, I)
_rel = _bind("relative_displacement_g", D, D, P, P)

_errors = ["OK", "null pointer", "invalid parameter", "output buffer too small",
           "non-finite input", "frequency exceeds fs/8", "work limit", "numeric error"]


def _check(status):
    if status:
        raise ValueError(f"Srs.dll ({status}) {_errors[status]}")


def _array(values):
    return (D * len(values))(*values)


def _rows(fn, count, width, *args):
    out = (D * (width * count))()
    _check(fn(*args, out, len(out)))
    return [out[i:i+width] for i in range(0, len(out), width)]


def grid(start_hz, stop_hz, bands=12):
    n = I()
    _check(_grid(start_hz, stop_hz, bands, None, 0, ct.byref(n)))
    out = (D * n.value)()
    _check(_grid(start_hz, stop_hz, bands, out, len(out), ct.byref(n)))
    return list(out)


def base(accel, dt, hz, zeta=0.05, method=2, residual=True):
    return _rows(_base, len(hz), 5, _array(accel), len(accel), dt,
                 _array(hz), len(hz), zeta, method, int(residual))


def half_history(peak_m_s2, duration, hz, dt, n, zeta=0.05):
    return _rows(_history, n, 4, peak_m_s2, duration, hz, zeta, dt, n)


def half_spectrum(peak_m_s2, duration, hz, zeta=0.05, residual=True):
    return _rows(_half, len(hz), 10, peak_m_s2, duration, _array(hz),
                 len(hz), zeta, int(residual))


def force(force_n, dt, mass_kg, hz, zeta=0.05, residual=True):
    return _rows(_force, len(hz), 21, _array(force_n), len(force_n), dt,
                 mass_kg, _array(hz), len(hz), zeta, int(residual))


def relative_displacement_g(hz, peak_g):
    inches, mm = D(), D()
    _check(_rel(hz, peak_g, ct.byref(inches), ct.byref(mm)))
    return inches.value, mm.value


if __name__ == "__main__":
    dt = 0.00001
    freq = grid(50, 200, 3)
    pulse = half_history(981, 0.011, 100, dt, 1101)
    measured = base([row[0] for row in pulse], dt, freq)
    analytical = half_spectrum(981, 0.011, freq)
    print(f"{arch}  ABI {version()}")
    print("Hz       Smallwood (m/s^2)   Half-sine (m/s^2)")
    for f, m, a in zip(freq, measured, analytical):
        print(f"{f:6.1f}   {m[2]:12.4f}         {a[2]:12.4f}")
    print("100 Hz, 100 G (inch, mm)", relative_displacement_g(100, 100))
    print("Peak transmitted force (N)", force([0, 50, 100, 50, 0], 0.001, 2, [100])[0][17])
