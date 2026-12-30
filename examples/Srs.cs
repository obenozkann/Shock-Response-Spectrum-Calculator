using System;
using System.Runtime.InteropServices;

public static class Srs
{
    private const string Lib = "Srs.dll";
    private const CallingConvention C = CallingConvention.Cdecl;

    [DllImport(Lib, CallingConvention=C, EntryPoint="srs_version")]
    public static extern int Version();

    [DllImport(Lib, CallingConvention=C)]
    private static extern int srs_grid(double start, double stop, int bands,
        [Out] double[] hz, int capacity, out int count);

    [DllImport(Lib, CallingConvention=C)]
    private static extern int srs_base([In] double[] input, int n, double dt,
        [In] double[] hz, int nf, double zeta, int method, int residual,
        [Out] double[] output, int capacity);

    [DllImport(Lib, CallingConvention=C)]
    private static extern int srs_force([In] double[] input, int n, double dt,
        double mass, [In] double[] hz, int nf, double zeta, int residual,
        [Out] double[] output, int capacity);

    [DllImport(Lib, CallingConvention=C)]
    private static extern int srs_half_history(double peak, double duration,
        double hz, double zeta, double dt, int n, [Out] double[] output, int capacity);

    [DllImport(Lib, CallingConvention=C)]
    private static extern int srs_half_spectrum(double peak, double duration,
        [In] double[] hz, int nf, double zeta, int residual,
        [Out] double[] output, int capacity);

    [DllImport(Lib, CallingConvention=C)]
    private static extern int srs_relative_displacement_g(double hz, double peakG,
        out double inches, out double mm);

    private static void Check(int code)
    {
        if (code != 0) throw new ArgumentException("Srs.dll status " + code);
    }

    public static double[] Grid(double start, double stop, int bands=12)
    {
        int count;
        Check(srs_grid(start, stop, bands, null, 0, out count));
        double[] result = new double[count];
        Check(srs_grid(start, stop, bands, result, result.Length, out count));
        return result;
    }

    public static double[] Base(double[] input, double dt, double[] hz,
        double zeta=0.05, int method=2, bool residual=true)
    {
        double[] result = new double[checked(5 * hz.Length)];
        Check(srs_base(input, input.Length, dt, hz, hz.Length, zeta, method,
            residual ? 1 : 0, result, result.Length));
        return result;
    }

    public static double[] Force(double[] forceN, double dt, double massKg,
        double[] hz, double zeta=0.05, bool residual=true)
    {
        double[] result = new double[checked(21 * hz.Length)];
        Check(srs_force(forceN, forceN.Length, dt, massKg, hz, hz.Length, zeta,
            residual ? 1 : 0, result, result.Length));
        return result;
    }

    public static double[] HalfHistory(double peakMps2, double duration,
        double hz, double dt, int n, double zeta=0.05)
    {
        double[] result = new double[checked(4 * n)];
        Check(srs_half_history(peakMps2, duration, hz, zeta, dt, n, result, result.Length));
        return result;
    }

    public static double[] HalfSpectrum(double peakMps2, double duration,
        double[] hz, double zeta=0.05, bool residual=true)
    {
        double[] result = new double[checked(10 * hz.Length)];
        Check(srs_half_spectrum(peakMps2, duration, hz, hz.Length, zeta,
            residual ? 1 : 0, result, result.Length));
        return result;
    }

    public static double RelativeDisplacementMm(double hz, double peakG)
    {
        double inches, mm;
        Check(srs_relative_displacement_g(hz, peakG, out inches, out mm));
        return mm;
    }
}
