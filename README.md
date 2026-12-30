# Shock Response Spectrum Calculator

This C++17 library calculates shock response spectra (SRS) from measured acceleration and force histories. For base acceleration, choose the Smallwood or Kelly-Richman method. For a half-sine pulse, calculate the time history of a single oscillator or the peak responses across a range of natural frequencies. For an applied force, the library reports acceleration, velocity, displacement, and force transmitted to the support.

## Downloads and examples

Choose the **Windows DLL** that matches the architecture of the application calling it. A 32-bit application needs the x86 DLL even on 64-bit Windows.

| Platform or language | Files |
|---|---|
| Windows x64 | [64-bit Srs.dll](bin/x64/Srs.dll) |
| Windows x86 | [32-bit Srs.dll](bin/x86/Srs.dll) |
| Python 3 | [Wrapper and example](examples/srs.py) using the standard `ctypes` module |
| C# | [P/Invoke wrapper](examples/Srs.cs) and [demo](examples/Demo.cs) |
| LabVIEW | [Call Library Function Node settings and wiring examples](examples/LabVIEW.md) (in Turkish) |

## Quick start

Run the demo commands in PowerShell from the repository root.

### Python

The Python demo requires no third-party packages.

```powershell
python -B examples/srs.py
```

The wrapper locates the `bin` directory relative to its own file. If you copy it into another project, preserve the directory structure or update the path passed to `ct.CDLL`.

Run the following example from the `examples` directory. It calculates the acceleration and relative displacement spectra for a half-sine pulse, then computes the peak force transmitted to the support for a separate force input.

```python
import srs

hz = srs.grid(10, 1000, 12)
# 100 g peak (using 9.81 m/s² per g), 11 ms duration
rows = srs.half_spectrum(981.0, 0.011, hz, zeta=0.05)
for f, r in zip(hz, rows):
    print(f, r[2], r[7] * 1000)  # Hz, m/s², mm

force = srs.force([0, 50, 100, 50, 0], 0.001, 2, [100])
print(force[0][17])  # Peak transmitted force, approximately 104.2156 N
```

### C#

On 64-bit Windows, compile and run the demo with the .NET Framework C# compiler. For a 32-bit executable, set `$arch` to `'x86'`.

```powershell
$arch = 'x64'
$csc = "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
& $csc /nologo "/platform:$arch" "/out:bin\$arch\Demo.exe" examples\Srs.cs examples\Demo.cs
& ".\bin\$arch\Demo.exe"
```

To use the library in your own project, add `Srs.cs` and place the matching `Srs.dll` next to your executable. The C# wrapper returns a one-dimensional array. In the half-sine spectrum, each frequency occupies ten elements, and offset 2 holds the maximum acceleration magnitude.

```csharp
double[] hz = Srs.Grid(10, 1000, 12);
double[] rows = Srs.HalfSpectrum(981.0, 0.011, hz);
for (int j = 0; j < hz.Length; j++)
    Console.WriteLine("{0} Hz  {1} m/s²", hz[j], rows[10*j + 2]);
double mm = Srs.RelativeDisplacementMm(100, 100);
```

## API and data layout

[Srs.h](Srs.h) defines the C interface. All calls are synchronous. The DLL performs calculations in double precision, leaves file and console I/O to the caller, and retains no input arrays after a call returns. Calls can run concurrently with separate buffers.

For each natural frequency, the force solver computes all four responses in one pass using the same mechanical state. The calculation uses a fixed amount of working memory per frequency, regardless of the number of input samples.

### Inputs

- **Calling convention and types.** Use `cdecl`, 64-bit `double` (DBL), and 32-bit signed `int` (I32). Times are in seconds and frequencies are in hertz.
- **Buffers.** Supply separate, contiguous input and output arrays. `n` is the number of samples and `nf` is the number of frequencies. Pass the actual number of `double` elements in the output buffer as `capacity`. The DLL can only check the lengths you supply.
- **Damping.** Set `zeta` to a damping ratio in the range 0 ≤ ζ < 1. To convert a quality factor Q, use ζ = 1 / (2Q). For example, Q = 10 gives ζ = 0.05.
- **Frequency grid.** `srs_grid` includes the starting frequency. Set `bands` to 3, 6, 12, 24, or 48 for that many bands per octave, or use 0 for 10 Hz increments. Call with `capacity=0` to query the required length. You can also supply a custom frequency array.
- **Sampling.** `srs_base` and `srs_force` require at least two uniformly spaced samples. For a sampling rate of `fs`, set `dt = 1/fs`. Each natural frequency must be at most `fs/8`. If your data include timestamps, extract the sample values and resample any irregularly spaced data before calling the DLL.
- **Residual response.** Set `residual=0` to consider only the response during the input, or `residual=1` to include free vibration after the input ends. Initial displacement and velocity are zero.

### Outputs

Each **peak group** contains five consecutive values in this order.

| Offset | Value |
|---:|---|
| 0 | Positive peak |
| 1 | Magnitude of the negative peak |
| 2 | Maximum absolute value |
| 3 | Time of the positive peak in seconds |
| 4 | Time of the negative peak in seconds |

Time starts at zero. If the response never reaches one polarity, the corresponding magnitude and time are both zero. All column indices below are zero-based.

| Function | Values per row | Columns and units |
|---|---:|---|
| `srs_base` | 5 | 0–4 absolute acceleration in the input units (g or m/s²) |
| `srs_half_history` | 4 | 0 base acceleration (m/s²), 1 absolute acceleration (m/s²), 2 relative displacement (m), 3 relative velocity (m/s) |
| `srs_half_spectrum` | 10 | 0–4 absolute acceleration (m/s²), 5–9 relative displacement (m) |
| `srs_force` | 21 | 0–4 acceleration (m/s²), 5–9 velocity (m/s), 10–14 displacement (m), 15–19 transmitted force (N), 20 normalized displacement (dimensionless) |
| `srs_relative_displacement_g` | 2 scalars | Displacement in inches and millimeters for a peak acceleration in g |

Spectrum rows follow the input frequency order. Access a value with `out[j * row_width + column]` in C or C#, or `rows[j][column]` in Python.

For `srs_half_history`, row `i` corresponds to time `i * dt`. Choose `n` and `dt` so that the final sample at `(n - 1) * dt` extends beyond the pulse if you want to capture free vibration.


## Build and test

Build on Windows with a C++17 compiler from MinGW-w64. The resulting DLLs do not require separate MinGW runtime DLLs. By default, [build.ps1](build.ps1) uses `g++.exe` from `PATH` for x64 and `C:\MinGW\bin\g++.exe` for x86. Override these paths with `-Compiler64` and `-Compiler32`.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\test.ps1
```

Append `-Arch x64` or `-Arch x86` to either command to select one architecture. The [test script](test.ps1) uses the .NET Framework 4 C# compiler and Python 3 from `PATH`. Python loads the DLL that matches its own process architecture.

The [automated tests](tests/test_srs.py) cover QSRS filter coefficients, the analytical sum of discrete force impulse responses, resonance, free vibration, unit conversions, and error handling. They check specific cases and do not establish identical results for every possible input to the original programs.
