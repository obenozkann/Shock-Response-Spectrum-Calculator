#ifndef SRS_H
#define SRS_H

/* C ABI. int = signed 32 bits, double = 64 bits. All lengths count doubles.
   Inputs and caller-owned outputs must be distinct, contiguous buffers.
   Status: 0 OK, 1 null pointer, 2 invalid argument, 3 output too small,
   4 non-finite input, 5 frequency above fs/8, 6 work limit, 7 numeric error.
   Use outputs only on success. No allocations or callbacks cross the ABI. */
#ifdef _WIN32
# ifdef SRS_BUILD
#  define SRS_API __declspec(dllexport)
# else
#  define SRS_API __declspec(dllimport)
# endif
# define SRS_CALL __cdecl
#else
# define SRS_API
# define SRS_CALL
#endif
#ifdef __cplusplus
extern "C" {
#endif

SRS_API int SRS_CALL srs_version(void);

/* bands = 3, 6, 12, 24, 48 per octave, or 0 for a linear 10 Hz step.
   capacity=0 queries required count without writing frequencies. */
SRS_API int SRS_CALL srs_grid(double start_hz, double end_hz, int bands,
                             double *frequencies, int capacity, int *count);

/* One row per frequency. A peak group has 5 doubles:
   positive, magnitude of negative, maximum magnitude, t_positive, t_negative.
   Times are seconds from sample 0. A missing polarity has magnitude/time 0.
   zeta = damping ratio [0,1), residual = 0 or 1. */

/* QSRS: 5 columns, acceleration in input units. method 1 Kelly-Richman,
   2 Smallwood. Uniform sampling, dt in seconds. */
SRS_API int SRS_CALL srs_base(const double *accel, int n, double dt,
    const double *hz, int nf, double zeta, int method, int residual,
    double *out, int capacity);

/* AHSINE: SI units. History: n rows of input acceleration, absolute
   acceleration, relative displacement, relative velocity. t = row * dt. */
SRS_API int SRS_CALL srs_half_history(double peak_m_s2, double duration_s,
    double hz, double zeta, double dt, int n, double *out, int capacity);

/* 10 columns: acceleration and relative displacement peak groups. */
SRS_API int SRS_CALL srs_half_spectrum(double peak_m_s2, double duration_s,
    const double *hz, int nf, double zeta, int residual, double *out, int capacity);

/* FSRS: 21 columns. Peak groups for acceleration, velocity, displacement,
   transmitted force (SI), then normalized displacement (zero for zero input). */
SRS_API int SRS_CALL srs_force(const double *force_n, int n, double dt,
    double mass_kg, const double *hz, int nf, double zeta, int residual,
    double *out, int capacity);

/* SRS_rel_disp: original 386 in/s^2 per G convention.
   Exact for pseudo-acceleration, approximate for absolute acceleration SRS. */
SRS_API int SRS_CALL srs_relative_displacement_g(double hz, double peak_g,
    double *inches, double *mm);

#ifdef __cplusplus
}
#endif
#endif
