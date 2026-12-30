"""Reference recurrences, closed form checks and C ABI boundary tests."""
import ctypes as ct
import math
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "examples"))
import srs


def response(samples, dt, hz, z, method):
    # Direct coefficients from qsrs.cpp. Include the final sample.
    h = math.tau*hz*dt
    r = math.sqrt(1-z*z)
    k, e = h*r, math.exp(-z*h)
    c, s = math.cos(k), math.sin(k)
    if method == 1:
        b = (2*z*h, h*e*((1-2*z*z)*s/r - 2*z*c), 0)
    else:
        b = (1-e*s/k, 2*e*(s/k-c), e*e-e*s/k)
    x1 = x2 = y1 = y2 = 0.
    result = []
    for y in samples:
        x = 2*c*e*x1 - e*e*x2 + b[0]*y + b[1]*y1 + b[2]*y2
        result.append(x)
        x2, x1, y2, y1 = x1, x, y1, y
    return result


def reference_peaks(values, dt):
    pos, neg = max(0., max(values)), max(0., -min(values))
    return [pos, neg, max(pos, neg), values.index(pos)*dt if pos else 0,
            values.index(-neg)*dt if neg else 0]


class SrsTests(unittest.TestCase):
    def compare(self, result, expected, rel=1e-9, absolute=1e-12):
        self.assertEqual(len(result), len(expected))
        for x, y in zip(result, expected):
            self.assertTrue(math.isclose(x, y, rel_tol=rel, abs_tol=absolute), (x,y))

    def test_grid(self):
        self.assertEqual(srs.version(), 10000)
        for bands in (3, 6, 12, 24, 48):
            freq = srs.grid(30, 120, bands)
            self.assertEqual(len(freq), 2*bands+1)
            self.compare(freq[::bands], [30,60,120])
        self.assertEqual(srs.grid(5, 38, 0), [5,15,25,35])

    def test_legacy_displacement(self):
        self.compare(srs.relative_displacement_g(100,100),
                     [0.09777494221485594, 2.483483532257341])

    def test_qsrs_recurrences(self):
        data = [0,1,-2,3,4,-1,0.3,0,2,6,-2]
        for residual in (False, True):
            for method in (1,2):
                hz, dt = [7,61,125], 0.001
                rows = srs.base(data, dt, hz, method=method, residual=residual)
                for f, row in zip(hz,rows):
                    y = data + [0.]*(int(2/(dt*f)) if residual else 0)
                    self.compare(row, reference_peaks(response(y,dt,f,0.05,method),dt))

    def test_last_sample_and_residual(self):
        a = srs.base([0,1],0.001,[10],residual=False)[0]
        b = srs.base([0,1],0.001,[10],residual=True)[0]
        self.assertGreater(a[2], 0)
        self.assertGreater(b[2], a[2])
        f1 = srs.force([0,10],0.001,1,[10],residual=False)[0]
        f2 = srs.force([0,10],0.001,1,[10],residual=True)[0]
        self.assertEqual(f1[12], 0)
        self.assertGreater(f2[12], 0)
        self.assertGreater(f2[17], f1[17])

    def test_force_analytic_impulse(self):
        # Superposition of exact free responses to discrete impulses.
        f, z, m, dt = 55, 0.05, 2.3, 0.0005
        samples = [0, 10, 7, -4, -13, 2, 0, 0]
        w = math.tau*f
        wd = w*math.sqrt(1-z*z)
        a, v, d, reaction = [], [], [], []
        for i in range(len(samples)+int(1.2/(dt*f))):
            x = speed = 0
            for j, force in enumerate(samples[:i+1]):
                t = (i-j)*dt
                impulse = dt*force/m*math.exp(-w*z*t)
                x += impulse*math.sin(wd*t)/wd
                speed += impulse*(math.cos(wd*t)-z*w*math.sin(wd*t)/wd)
            d.append(x)
            v.append(speed)
            reaction.append(m*(2*z*w*speed+w*w*x))
            a.append(((samples[i] if i<len(samples) else 0)-reaction[-1])/m)
        row = srs.force(samples,dt,m,[f],z)[0]
        for k, values in enumerate([a,v,d,reaction]):
            self.compare(row[5*k:5*k+5], reference_peaks(values,dt))
        self.assertAlmostEqual(row[20], max(map(abs,d))*w*w*m/13)

    def test_zero_signal(self):
        self.assertEqual(srs.force([0,0],0.001,1,[100])[0], [0]*21)
        self.assertEqual(srs.half_spectrum(0,0.011,[50])[0], [0]*10)

    def test_undamped_resonance(self):
        duration, f, amp = 0.01, 50, 10
        w = math.tau*f
        rows = srs.half_history(amp,duration,f,duration/100,201,0)
        self.compare(rows[0], [0,0,0,0])
        self.compare(rows[100], [0, amp*math.pi/2, -amp*math.pi/(2*w*w), 0])
        self.compare(rows[200], [0, -amp*math.pi/2, amp*math.pi/(2*w*w), 0])

    def test_analytic_vs_smallwood(self):
        dt = 0.00001
        hz = [10,50,100,200,500]
        data = [981*math.sin(math.pi*i/1100) for i in range(1101)]
        for analytic, numeric in zip(srs.half_spectrum(981,0.011,hz),
                                     srs.base(data,dt,hz)):
            self.compare([analytic[2]], [numeric[2]], rel=0.001)

    def test_free_peaks(self):
        for z in (0.05,0.99,0.999999):
            data = srs.half_history(50,0.001,20,0.000001,50001,z)
            row = srs.half_spectrum(50,0.001,[20],z)[0]
            for i, col in enumerate([1,2]):
                expected = reference_peaks([r[col] for r in data],0.000001)
                self.compare(row[i*5:i*5+3], expected[:3], rel=0.00001, absolute=1e-11)

    def test_buffers_and_invalid_input(self):
        data = srs._array([0,1])
        f = srs._array([50])
        out = srs._array([99]*5)
        self.assertEqual(srs._base(data,2,0.001,f,1,0.05,1,0,out,4),3)
        self.assertEqual(list(out), [99]*5)
        self.assertEqual(srs._force(None,2,0.001,2,f,1,0.05,0,(ct.c_double*21)(),21),1)
        for bad in (lambda: srs.grid(1,3,5),
                    lambda: srs.force([0,1],0.001,0,[1]),
                    lambda: srs.half_spectrum(20,0,[1]),
                    lambda: srs.base([0,1],0.001,[50],zeta=1),
                    lambda: srs.relative_displacement_g(0,1)):
            with self.assertRaisesRegex(ValueError, "invalid parameter"):
                bad()
        with self.assertRaisesRegex(ValueError, "exceeds"):
            srs.base([1,0],0.001,[126])
        with self.assertRaisesRegex(ValueError, "non-finite"):
            srs.force([1,math.nan],0.001,1,[100])


if __name__ == "__main__":
    unittest.main(verbosity=2)
