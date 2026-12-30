using System;

class Demo
{
    static void Near(double result, double expected, double tolerance)
    {
        if (!(Math.Abs(result - expected) <= tolerance))
            throw new Exception("Unexpected result " + result + ", expected " + expected);
    }

    static void Main()
    {
        Console.WriteLine("{0}-bit, version {1}", IntPtr.Size*8, Srs.Version());
        Near(Srs.Version(), 10000, 0);
        double[] hz = Srs.Grid(50, 200, 3);
        Near(hz.Length, 7, 0);
        Near(hz[3], 100, 1e-10);
        const double dt = 0.00001;
        double[] history = Srs.HalfHistory(981, 0.011, 100, dt, 1101);
        double[] input = new double[1101];
        for (int i=0; i<input.Length; ++i) input[i] = history[4*i];
        Near(input[550], 981, 1e-8);
        double[] measured = Srs.Base(input, dt, hz);
        double[] analytic = Srs.HalfSpectrum(981, 0.011, hz);
        for (int j=0; j<hz.Length; ++j)
            Near(measured[5*j+2], analytic[10*j+2], 0.001*analytic[10*j+2]);
        double mm = Srs.RelativeDisplacementMm(100, 100);
        Near(mm, 2.48348353225734, 1e-10);
        double[] force = Srs.Force(new double[] {0,50,100,50,0}, 0.001, 2, new double[] {100});
        Near(force[17], 104.2156158958, 1e-7);
        Console.WriteLine("100 Hz, 100 G = {0:F6} mm", mm);
        Console.WriteLine("100 Hz, Smallwood = {0:F4} m/s^2", measured[5*3+2]);
        Console.WriteLine("100 Hz, peak transmitted force = {0:F4} N", force[17]);
    }
}
