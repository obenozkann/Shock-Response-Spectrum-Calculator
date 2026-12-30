// Unified computational API based on Tom Irvine's qsrs.cpp (8.0),
// ahsine.cpp (1.8), SRS_rel_disp.cpp (1.0) and fsrs.cpp (1.7).
#define SRS_BUILD
#include "Srs.h"
#include <algorithm>
#include <cmath>
#include <complex>

namespace {
static_assert(sizeof(int) == 4 && sizeof(double) == 8, "Unsupported ABI");
constexpr double pi = 3.14159265358979323846;
constexpr double tau = 2 * pi;
constexpr int maxSteps = 10000000; // per frequency, generated samples only
enum Status { ok, nullPointer, invalid, tooSmall, nonFinite, highFrequency,
              workLimit, numeric };

bool positive(double x) { return std::isfinite(x) && x > 0; }
bool damping(double z) { return z >= 0 && z < 1; }
bool validHz(double f) { return positive(f) && positive(tau * f); }

struct Peaks {
    double pos = 0, neg = 0, tp = 0, tn = 0;
    void add(double x, double t) {
        if (x > pos) { pos = x; tp = t; }
        if (-x > neg) { neg = -x; tn = t; }
    }
    double magnitude() const { return std::max(pos, neg); }
    void write(double *row) const {
        row[0] = pos; row[1] = neg; row[2] = magnitude();
        row[3] = tp; row[4] = tn;
    }
};

int spectrumArgs(const double *hz, int nf, double z, int residual,
                 double *out, int capacity, int width) {
    if (!hz || !out) return nullPointer;
    if (nf < 1 || !damping(z) || (residual != 0 && residual != 1)) return invalid;
    if (capacity / width < nf) return tooSmall;
    for (int j = 0; j < nf; ++j)
        if (!validHz(hz[j])) return invalid;
    return ok;
}

int sampledArgs(const double *input, int n, double dt, const double *hz, int nf,
                int residual, double cycles, double &peak) {
    if (!input) return nullPointer;
    if (n < 2 || !positive(dt) || !positive(n * dt)) return invalid;
    for (int j = 0; j < nf; ++j) {
        const double step = dt * hz[j];
        if (step > 0.125) return highFrequency;
        if (!positive(step)) return numeric;
        if (residual && cycles / step > maxSteps) return workLimit;
    }
    peak = 0;
    for (int i = 0; i < n; ++i) {
        if (!std::isfinite(input[i])) return nonFinite;
        peak = std::max(peak, std::abs(input[i]));
    }
    return ok;
}

// Free transition for the state (omega * displacement, velocity).
// An impulse at the sample instant changes velocity by dt * force/mass.
// This also realizes the Kelly-Richman acceleration recurrence.
struct Transition {
    double uu, uv, vv;
    Transition(double h, double z) {
        const double r = std::sqrt((1-z)*(1+z));
        const double e = std::exp(-z*h), c = e*std::cos(r*h);
        uv = e*std::sin(r*h)/r;
        uu = c + z*uv;
        vv = c - z*uv;
    }
    void advance(double &u, double &v) const {
        const double next = uu*u + uv*v;
        v = vv*v - uv*u;
        u = next;
    }
};

// Stable 1 - sin(x)/x for low frequencies and near-critical damping.
double oneMinusSinc(double x) {
    const double s = x*x;
    return std::abs(x) < 0.01 ? s*(1./6 - s*(1./120 - s/5040))
                              : 1 - std::sin(x)/x;
}

struct Smallwood {
    double a1, a2, b0, b1, b2;
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    Smallwood(double h, double z) {
        const double k = h*std::sqrt((1-z)*(1+z));
        const double e = std::exp(-z*h), em1 = std::expm1(-z*h);
        const double s = oneMinusSinc(k), sh = std::sin(k/2);
        a1 = 2*e*std::cos(k);
        a2 = -e*e;
        b0 = -em1 + e*s;
        b1 = 2*e*(2*sh*sh - s);
        b2 = e*(em1 + s);
    }
    double step(double y) {
        const double x = a1*x1 + a2*x2 + b0*y + b1*y1 + b2*y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return x;
    }
};

struct KellyRichman {
    double u = 0, v = 0, h, z;
    Transition tr;
    KellyRichman(double step, double dampingRatio)
        : h(step), z(dampingRatio), tr(h,z) {}
    double step(double y) {
        v += h*y;
        const double a = u + 2*z*v;
        tr.advance(u,v);
        return a;
    }
};

template<class Filter>
int baseRow(const double *input, int n, double dt, double f, double z,
            int residual, double *row) {
    Filter filter(tau*f*dt,z);
    Peaks p;
    const int tail = residual ? int(2/(dt*f)) : 0;
    const long long count = static_cast<long long>(n) + tail;
    for (long long i = 0; i < count; ++i) {
        const double a = filter.step(i < n ? input[i] : 0.);
        if (!std::isfinite(a)) return numeric;
        p.add(a, double(i)*dt);
    }
    p.write(row);
    return ok;
}

using Complex = std::complex<double>;

// Integral of exp(lambda*(t-s)) exp(i*frequency*s) over 0..t.
// The series avoids division by zero at undamped resonance.
Complex integral(Complex delta, double t, Complex drive, Complex freeMode) {
    const Complex u = delta*t;
    if (std::abs(u.real()) + std::abs(u.imag()) < 1e-4)
        return t*freeMode*(1. + u*(0.5 + u*(1./6 + u*(1./24 + u/120.))));
    return (drive - freeMode)/delta;
}

// q = v + (decay + i*wd)*x, q' = (-decay + i*wd)*q - base_accel.
// Evaluate the exact forced solution, then propagate the end state freely.
struct HalfSine {
    double amp, duration, w, decay, wd, driveW;
    Complex end;
    HalfSine(double a, double d, double f, double z)
        : amp(a), duration(d), w(tau*f), decay(z*w),
          wd(w*std::sqrt((1-z)*(1+z))), driveW(pi/d),
          end(forced(d, Complex(-1,0))) {}
    Complex mode(double t) const {
        return std::polar(std::exp(-decay*t), wd*t);
    }
    Complex forced(double t, Complex drive) const {
        const Complex g = mode(t);
        const Complex plus = integral({decay,driveW-wd},t,drive,g);
        const Complex minus = integral({decay,-driveW-wd},t,std::conj(drive),g);
        return Complex(0,amp/2)*(plus-minus);
    }
    bool evaluate(double t, double *row) const {
        Complex q;
        double base = 0;
        if (t < duration) {
            const Complex drive = std::polar(1.,driveW*t);
            base = amp*drive.imag();
            q = forced(t,drive);
        } else {
            q = end*mode(t-duration);
        }
        const double x = q.imag()/wd;
        const double v = q.real()-decay*x;
        const double a = -w*(w*x)-2*decay*v;
        row[0] = base; row[1] = a; row[2] = x; row[3] = v;
        return std::isfinite(a) && std::isfinite(x) && std::isfinite(v);
    }
    // Refine each sampled forced peak with a local quadratic fit.
    // Store the value of the analytic solution, not the fitted amplitude.
    bool refine(double t, double h, int column, Peaks &peaks) const {
        for (int pass = 0; pass < 2; ++pass) {
            if (t <= 0 || t >= duration) break;
            h = std::min(h,std::min(t,duration-t));
            double left[4], mid[4], right[4];
            if (!evaluate(t-h,left) || !evaluate(t,mid) ||
                !evaluate(t+h,right)) return false;
            const double dl = left[column]-mid[column];
            const double dr = right[column]-mid[column];
            if (dl+dr == 0) break;
            const double offset = 0.5*(dl-dr)/(dl+dr);
            if (std::abs(offset) > 1) break;
            t += h*offset;
            if (!evaluate(t,mid)) return false;
            peaks.add(mid[column],t);
            h *= 0.05;
        }
        return true;
    }
    // Each free response y obeys the same homogeneous equation.
    // Solve y'(t)=0 for the first extremum of each sign. All later
    // extrema of the same sign are no larger, even for zero damping.
    bool freePeaks(double y, double derivative, int column, Peaks &peaks) const {
        const double slope = derivative/w;
        double phase = std::atan2((wd/w)*slope, y+(decay/w)*slope);
        if (phase < 0) phase += pi;
        for (int i = 0; i < 2; ++i) {
            const double t = duration+(phase+i*pi)/wd;
            double row[4];
            if (!std::isfinite(t) || !evaluate(t,row)) return false;
            peaks.add(row[column],t);
        }
        return true;
    }
};
bool validPulse(double amp, double duration) {
    return std::isfinite(amp) && positive(duration) && positive(pi/duration);
}
} // namespace

int SRS_CALL srs_version() { return 10000; }

int SRS_CALL srs_grid(double start, double stop, int bands,
                      double *freq, int capacity, int *count) {
    if (!count || (capacity && !freq)) return nullPointer;
    if (!validHz(start) || !validHz(stop) || stop < start || capacity < 0 ||
        (bands != 0 && bands != 3 && bands != 6 && bands != 12 &&
         bands != 24 && bands != 48)) return invalid;
    const double steps = bands ? (std::log2(stop)-std::log2(start))*bands
                               : (stop-start)/10;
    if (steps >= maxSteps) return workLimit;
    const int n = 1 + int(std::floor(steps + 1e-10));
    *count = n;
    if (capacity == 0) return ok;
    if (capacity < n) return tooSmall;
    for (int i = 0; i < n; ++i) {
        const double f = bands ? std::ldexp(start*std::exp2(double(i%bands)/bands),i/bands)
                               : start + 10.*i;
        freq[i] = std::min(f, stop);
    }
    return ok;
}

int SRS_CALL srs_base(const double *input, int n, double dt, const double *hz,
    int nf, double z, int method, int residual, double *out, int capacity) {
    if (method != 1 && method != 2) return invalid;
    int rc = spectrumArgs(hz,nf,z,residual,out,capacity,5);
    if (rc) return rc;
    double peak;
    rc = sampledArgs(input,n,dt,hz,nf,residual,2,peak);
    if (rc) return rc;
    const auto compute = method == 1 ? baseRow<KellyRichman> : baseRow<Smallwood>;
    for (int j = 0; j < nf; ++j) {
        rc = compute(input,n,dt,hz[j],z,residual,out+5*j);
        if (rc) return rc;
    }
    return ok;
}

int SRS_CALL srs_half_history(double amp, double duration, double f, double z,
    double dt, int n, double *out, int capacity) {
    if (!out) return nullPointer;
    if (!validPulse(amp,duration) || !validHz(f) || !damping(z) ||
        !positive(dt) || n < 1 || !positive(n*dt)) return invalid;
    if (capacity/4 < n) return tooSmall;
    const HalfSine pulse(amp,duration,f,z);
    for (int i = 0; i < n; ++i)
        if (!pulse.evaluate(i*dt,out+4*i)) return numeric;
    return ok;
}

int SRS_CALL srs_half_spectrum(double amp, double duration, const double *hz,
    int nf, double z, int residual, double *out, int capacity) {
    if (!validPulse(amp,duration)) return invalid;
    const int rc = spectrumArgs(hz,nf,z,residual,out,capacity,10);
    if (rc) return rc;
    for (int j = 0; j < nf; ++j) {
        const HalfSine pulse(amp,duration,hz[j],z);
        const double steps = 64*std::max(1.,duration*hz[j]);
        if (steps > maxSteps) return workLimit;
        const int n = int(std::ceil(steps));
        Peaks a, d;
        double row[4] = {};
        for (int i = 0; i <= n; ++i) {
            const double t = duration*(double(i)/n);
            if (!std::isfinite(t) || !pulse.evaluate(t,row)) return numeric;
            a.add(row[1],t);
            d.add(row[2],t);
        }
        const double h = duration/n;
        if (!pulse.refine(a.tp,h,1,a) || !pulse.refine(a.tn,h,1,a) ||
            !pulse.refine(d.tp,h,2,d) || !pulse.refine(d.tn,h,2,d)) return numeric;
        if (residual) {
            const double jerk = -pulse.w*(pulse.w*row[3])-2*pulse.decay*row[1];
            if (!pulse.freePeaks(row[1],jerk,1,a) ||
                !pulse.freePeaks(row[2],row[3],2,d)) return numeric;
        }
        a.write(out+10*j);
        d.write(out+10*j+5);
    }
    return ok;
}

int SRS_CALL srs_force(const double *force, int n, double dt, double mass,
    const double *hz, int nf, double z, int residual, double *out, int capacity) {
    if (!positive(mass)) return invalid;
    int rc = spectrumArgs(hz,nf,z,residual,out,capacity,21);
    if (rc) return rc;
    double maxForce;
    rc = sampledArgs(force,n,dt,hz,nf,residual,1.2,maxForce);
    if (rc) return rc;
    for (int j = 0; j < nf; ++j) {
        const double w = tau*hz[j];
        const Transition tr(w*dt,z);
        const int tail = residual ? int(1.2/(dt*hz[j])) : 0;
        const long long count = static_cast<long long>(n) + tail;
        Peaks pa, pv, pd, pt;
        double u = 0, v = 0;
        for (long long i = 0; i < count; ++i) {
            const double f = i < n ? force[i] : 0.;
            const double t = double(i)*dt;
            const double p = f/mass;
            v += dt*p;
            const double reaction = w*(u + 2*z*v);
            const double transmitted = mass*reaction;
            const double a = p-reaction, d = u/w;
            if (!std::isfinite(a) || !std::isfinite(transmitted) ||
                !std::isfinite(d) || !std::isfinite(v)) return numeric;
            pa.add(a,t); pv.add(v,t); pd.add(d,t); pt.add(transmitted,t);
            tr.advance(u,v);
        }
        double *row = out+21*j;
        pa.write(row); pv.write(row+5); pd.write(row+10); pt.write(row+15);
        row[20] = maxForce == 0 ? 0 : (pd.magnitude()*w)*w*mass/maxForce;
        if (!std::isfinite(row[20])) return numeric;
    }
    return ok;
}

int SRS_CALL srs_relative_displacement_g(double hz, double peak,
                                         double *inches, double *mm) {
    if (!inches || !mm) return nullPointer;
    if (!validHz(hz) || !std::isfinite(peak) || peak < 0) return invalid;
    const double w = tau*hz, value = peak/w/w*386;
    if (!std::isfinite(value*25.4)) return numeric;
    *inches = value;
    *mm = value*25.4;
    return ok;
}
