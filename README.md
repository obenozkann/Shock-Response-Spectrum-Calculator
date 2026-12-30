# Shock Response Spectrum Calculator

Bu C++17 kütüphanesi, ölçülen ivme ve kuvvet kayıtlarından şok tepki spektrumu (SRS) hesaplar. İvme analizinde Smallwood veya Kelly-Richman yöntemini seçebilir, yarım sinüs darbesi için zaman geçmişini ve spektrumu hesaplayabilirsiniz. Kuvvet analizinde ivme, hız, yer değiştirme ve tabana iletilen kuvvet ayrı ayrı raporlanır.

**Windows x64 ve x86** için hazır `Srs.dll` dosyaları, çalışan Python ve C# örnekleri ve LabVIEW bağlantı kılavuzu aşağıda yer alıyor.

Tom Irvine'ın QSRS 8.0, AHSINE 1.8, SRS_rel_disp 1.0 ve FSRS 1.7 programlarının hesaplarını tek bir [C++17 dosyasında](Srs.cpp) birleştirir. [Srs.h](Srs.h) genel C arayüzünü tanımlar. Windows için x86 ve x64 sürümleri aynı yedi fonksiyonu dışa aktarır. İki sürümden çağıran uygulamanın mimarisine uygun olanı kullanın.

| Kullanım | Dosyalar |
|---|---|
| 64 bit | [bin/x64/Srs.dll](bin/x64/Srs.dll) |
| 32 bit | [bin/x86/Srs.dll](bin/x86/Srs.dll) |
| Python 3 | [examples/srs.py](examples/srs.py), standart ctypes |
| C# | [examples/Srs.cs](examples/Srs.cs) ve [Demo.cs](examples/Demo.cs), P/Invoke |
| LabVIEW | [Düğüm ayarları ve örnek bağlantılar](examples/LabVIEW.md) |

## Hızlı başlangıç

PowerShell'de depo dizininden Python örneğini çalıştırın. Python 3 dışında paket gerekmez.

```powershell
python -B examples/srs.py
```

C# örneğini 64 bit Windows üzerinde .NET Framework derleyicisiyle derleyip çalıştırın. 32 bit örneği için `$arch` değerini `'x86'` yapın.

```powershell
$arch = 'x64'
$csc = "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
& $csc /nologo "/platform:$arch" "/out:bin\$arch\Demo.exe" examples\Srs.cs examples\Demo.cs
& ".\bin\$arch\Demo.exe"
```

Python örneği `bin` klasörünü kendi konumuna göre bulur. Kendi projenize taşırken aynı dizin düzenini koruyun veya `ct.CDLL` yolunu değiştirin. Örnek kullanım için `examples` klasöründen aşağıdaki kodu çalıştırabilirsiniz.

```python
import srs

hz = srs.grid(10, 1000, 12)
# 100 G (9,81 m/s² dönüşümü), 11 ms darbe
rows = srs.half_spectrum(981.0, 0.011, hz, zeta=0.05)
for f, r in zip(hz, rows):
    print(f, r[2], r[7] * 1000)  # Hz, m/s², mm

force = srs.force([0, 50, 100, 50, 0], 0.001, 2, [100])
print(force[0][17])  # yaklaşık 104,2156 N
```

C# projenize `Srs.cs` dosyasını ekleyip uygun `Srs.dll` dosyasını uygulama çıktısının yanına koyun. Platform hedefini DLL ile eşleştirin. C# dizileri tek boyutludur.

```csharp
double[] hz = Srs.Grid(10, 1000, 12);
double[] rows = Srs.HalfSpectrum(981.0, 0.011, hz);
for (int j = 0; j < hz.Length; j++)
    Console.WriteLine("{0} Hz  {1} m/s²", hz[j], rows[10*j + 2]);
double mm = Srs.RelativeDisplacementMm(100, 100);
```

## Hesaplar ve veri düzeni

Tüm çağrılar eşzamanlıdır. DLL dosya açmaz, ekrana yazmaz ve giriş dizilerini saklamaz. Kütüphane içindeki tüm hesaplar çift duyarlıklıdır. Çıktı belleğini çağıran uygulama sağlar. Ayrı tamponlarla birden fazla çağrı aynı anda çalışabilir. FSRS, her frekansta dört tepkiyi tek geçişte aynı mekanik durumdan hesaplar. Hesap çekirdeği sonuç dizileri dışında örnek sayısıyla büyüyen ara dizi oluşturmaz.

- C çağrı kuralı `cdecl`. Sayılar `double` (DBL) ve `int` (I32). Süreler saniye, frekanslar Hz. Sayısal diziler bitişik bellekte tutulur.
- `n` örnek sayısı, `nf` frekans sayısıdır. `capacity` çıkış tamponundaki double sayısıdır. Gerçek dizi boyutlarını geçin. DLL yalnızca bildirilen boyutları doğrulayabilir.
- `zeta` sönüm oranı için 0 ≤ ζ < 1 kullanın. Q biliniyorsa ζ = 1 / (2Q). Q = 10 için ζ = 0,05.
- `srs_grid` başlangıcı dahil eder. `bands` için 3, 6, 12, 24 veya 48 seçilir. 0 değeri 10 Hz doğrusal adım kullanır. Kapasite 0 ile önce gerekli uzunluk sorgulanabilir. Kendi frekans dizinizi de verebilirsiniz.
- `srs_base` ve `srs_force` sabit zaman aralıklı en az iki örnek bekler. `dt = 1/fs`. Her doğal frekans en fazla fs/8 olabilir. Zaman damgalı veya düzensiz kayıtları çağıran uygulama düzenlemelidir.
- `residual=0` giriş sırasındaki tepkiyi, `1` giriş sonrasındaki serbest titreşimi de kapsar. Tepki başlangıcında hız ve yer değiştirme sıfırdır.

**Tepe grubu** beş ardışık sayıdan oluşur. Sütunlar sırasıyla pozitif tepe, negatif tepenin büyüklüğü, en büyük mutlak değer, pozitif tepe zamanı ve negatif tepe zamanıdır. Zaman başlangıcı 0'dır. Oluşmayan yönde tepe ve zamanı 0 yazılır. Aşağıdaki sütun indisleri sıfırdan başlar.

| Fonksiyon | Satır boyu | Sütunlar |
|---|---:|---|
| `srs_base` | 5 | 0–4 mutlak ivme tepkisi, girişle aynı birim (G veya m/s²) |
| `srs_half_history` | 4 | 0 taban ivmesi, 1 mutlak ivme (m/s²), 2 bağıl yer değiştirme (m), 3 bağıl hız (m/s). Satır zamanı i × dt |
| `srs_half_spectrum` | 10 | 0–4 mutlak ivme (m/s²), 5–9 bağıl yer değiştirme (m) |
| `srs_force` | 21 | 0–4 ivme (m/s²), 5–9 hız (m/s), 10–14 yer değiştirme (m), 15–19 iletilen kuvvet (N), 20 normalize yer değiştirme |
| `srs_relative_displacement_g` | iki skaler | G girişinden inç ve mm |

Spektrum çıktıları girişteki frekans sırasını korur. C ve C# ile `out[j * satır_boyu + sütun]`, Python örneğinde `rows[j][sütun]` kullanılır. Yarım sinüs geçmişinde sonuç uzunluğunu `n` ve `dt` belirler. Darbe sonrasını görmek için kayıt süresini yeterince uzun seçin.

## Eski programlarla sayısal farklar

- QSRS için `method=1` Kelly-Richman, `method=2` Smallwood. Son örnek her iki durumda işlenir. Serbest titreşim açıkken iki doğal periyot kadar sıfır giriş eklenir.
- AHSINE, A sin(πt/T) taban ivmesini analitik olarak çözer. Spektrum için darbe boyunca en az 64 aralık ve doğal periyot başına en az 64 aralık kullanılır. Örneklerden bulunan tepe zamanları yerel olarak iyileştirilir. Darbe sonrasındaki ilk iki zıt yönlü ekstremum analitik olarak aranır. Sönümsüz rezonans için limit çözümü vardır. Sayısal tepe araması ve örnekleme eski programla birebir eşleşmeyebilir.
- FSRS kuvveti N, kütleyi kg alır. Her kuvvet örneği bir ayrık darbe olarak işlenir. İvme, hız ve deplasman aynı zaman noktasında hesaplanır. Eski deplasman filtresindeki bir örneklik zaman kayması giderildi. Residual seçimi tüm kanallarda geçerlidir ve açıksa 1,2 doğal periyot eklenir. Normalize değer k × max|x| / max|F|, sıfır giriş için 0'dır. Bu yöntem sonlu örnek aralığına bağlıdır. Kritik sonuçları daha yüksek örnekleme hızıyla karşılaştırın.
- SRS_rel_disp eski 386 inç/s² başına 1 G dönüşümünü korur. Yer değiştirme = 386 × G / (2πf)² inç. Bağıntı sözde ivme için tam, mutlak ivme SRS için yaklaşıktır.
- Dosya okuma, metin raporu, grafik ve birim seçimi çağıran uygulamaya bırakılmıştır. Eski İngiliz birimleriyle çalışırken 1 lbf ≈ 4,448221615 N, 1 lbm = 0,45359237 kg ve 1 inç = 25,4 mm kullanabilirsiniz.

## Durum kodları

`srs_version()` bu sürümde 10000 döndürür. Diğer fonksiyonlarda yalnızca 0 dönüşünde sonuçları kullanın.

| Kod | Anlamı |
|---:|---|
| 0 | Başarılı |
| 1 | Boş işaretçi |
| 2 | Geçersiz parametre |
| 3 | Çıkış kapasitesi yetersiz |
| 4 | Giriş örneklerinde NaN veya sonsuzluk |
| 5 | Frekans fs/8 sınırını aşıyor |
| 6 | Çalışma sınırı aşıldı. Frekans dizisi veya tek frekansta üretilen ek adımlar için 10 milyon sınırı uygulanır |
| 7 | Sayısal aralık veya hesap hatası |

## Tekrar derleme ve test

Windows'ta C++17 destekleyen MinGW-w64 ile derlenir. Çıktılar MinGW çalışma zamanı DLL'lerine ayrıca ihtiyaç duymaz. Betikte x64 derleyici PATH üzerindeki g++.exe, x86 derleyici C:\MinGW\bin\g++.exe olarak ayarlanmıştır. İsterseniz `-Compiler64` ve `-Compiler32` ile yolları değiştirin.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\test.ps1
```

Yalnızca tek sürüm için `-Arch x64` veya `-Arch x86` ekleyin. Test betiği .NET Framework 4 C# derleyicisini ve PATH üzerindeki Python 3'ü kullanır. Python kendi işlem mimarisine uygun DLL'i açar. Otomatik kontroller QSRS katsayılarını, ayrık kuvvet darbelerinin analitik toplamını, rezonansı, serbest titreşimi, dönüşüm birimlerini ve hata kodlarını kapsar. Bunlar eski uygulamaların bütün girdilerde aynı sonuçları verdiğine ilişkin bir sertifikasyon değildir.
