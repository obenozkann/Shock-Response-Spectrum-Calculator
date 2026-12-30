# LabVIEW ile Srs.dll çağırma

Bu kılavuz Windows üzerindeki **Call Library Function Node** için hazırlanmıştır. Çalışan LabVIEW süreci 32 bit ise `bin/x86/Srs.dll`, 64 bit ise `bin/x64/Srs.dll` seçin. Prototipler [Srs.h](../Srs.h) dosyasında. LabVIEW geliştirme ortamında çalıştırma testi yapılmadı.

## İlk bağlantı

1. Blok diyagrama bir **Call Library Function Node** ekleyin. Yapılandırma penceresinde DLL'in tam yolunu seçin.
2. **Function name** alanına `srs_version` seçin. **Calling convention** için **C** (cdecl) kullanın. Kütüphane ortak yazılabilir durum tutmaz ve **Run in any thread** ile kullanılabilir.
3. **Parameters** sekmesinde dönüşü **Numeric → Signed 32-bit Integer (I32)** olarak tanımlayın. Giriş yoktur. Çalıştırıldığında `10000` dönmesi beklenir.
4. Diğer fonksiyonlar aynı çağrı kuralını kullanır ve başarı halinde I32 `0` döndürür. Hata kodlarını [ana kılavuzda](../README.md) bulabilirsiniz.

## Parametre eşlemesi

| C parametresi | LabVIEW ayarı |
|---|---|
| `int` | Numeric, Signed 32-bit Integer (I32), Value |
| `double` | Numeric, 8-byte Double (DBL), Value |
| `const double *` giriş dizisi | Array, DBL, 1 dimension, Array Data Pointer, Input |
| `double *out` veya `double *frequencies` | Array, DBL, 1 dimension, Array Data Pointer, Input/Output |
| `double *inches`, `double *mm` | Numeric, DBL, Pointer to Value, Output |
| `int *count` | Numeric, I32, Pointer to Value, Output |

**Önemli** — Çıkış dizisini çağrıdan önce **Initialize Array** ile gereken uzunlukta oluşturun ve giriş terminaline bağlayın. `capacity` değerini **Array Size** ile bu diziden alın. Uzunluklar DBL eleman sayısıdır. Aynı diziyi hem ölçüm hem sonuç için kullanmayın. **Array Data Pointer** seçin. Bir LabVIEW dizi tanıtıcısı farklı bir bellek düzeni kullanır.

## Örnek 1 — Tek nokta

`srs_relative_displacement_g` için parametreleri aşağıdaki sırayla tanımlayın.

| Sıra | Ad | Tip | Örnek |
|---:|---|---|---|
| 1 | hz | DBL Value | 100 |
| 2 | peak_g | DBL Value | 100 |
| 3 | inches | DBL Pointer to Value | çıkış 0,09777494 |
| 4 | mm | DBL Pointer to Value | çıkış 2,48348353 |

## Örnek 2 — Ölçülen ivmeden QSRS

`srs_base` parametreleri aşağıdaki sıradadır. Zaman adımı eşit bir ivme dizisi kullanın. Waveform girişinde Y dizisini ve dt değerini ayırın.

| Sıra | Ad | Tip | Değer |
|---:|---|---|---|
| 1 | accel | DBL dizi | İvme ölçümü |
| 2 | n | I32 | accel dizisinin uzunluğu |
| 3 | dt | DBL | Örnek aralığı, saniye |
| 4 | hz | DBL dizi | Örneğin [50, 100, 200] |
| 5 | nf | I32 | hz dizisinin uzunluğu, örnekte 3 |
| 6 | zeta | DBL | 0,05 |
| 7 | method | I32 | 1 Kelly-Richman veya 2 Smallwood |
| 8 | residual | I32 | 1 açık veya 0 kapalı |
| 9 | out | DBL dizi | 5 × nf, örnekte 15 eleman |
| 10 | capacity | I32 | out dizisinin uzunluğu |

Başarı durumunda **Reshape Array** ile sonuç dizisini `nf × 5` boyutuna getirin. Sıfır tabanlı 2. sütun mutlak tepe ivmesidir. **XY Graph** için X eksenine hz dizisini ve Y eksenine bu sütunu bağlayın.

## Diğer hesaplar

Aşağıda parantez içi sıra, düğümdeki parametre sırasıdır. `hz[]` ve `out[]` birer DBL dizisidir. `n`, `nf`, `bands`, `residual` ve `capacity` I32 değerleridir.

| Fonksiyon ve parametreler | Çıkış uzunluğu |
|---|---:|
| `srs_half_history(peak_m_s2, duration_s, hz, zeta, dt, n, out[], capacity)` | 4 × n |
| `srs_half_spectrum(peak_m_s2, duration_s, hz[], nf, zeta, residual, out[], capacity)` | 10 × nf |
| `srs_force(force_n[], n, dt, mass_kg, hz[], nf, zeta, residual, out[], capacity)` | 21 × nf |
| `srs_grid(start_hz, end_hz, bands, frequencies[], capacity, count*)` | count |

`srs_grid` için önce 1 elemanlı bir geçici dizi ve `capacity=0` ile gereken `count` değerini alın. Ardından gerçek diziyi bu uzunlukta oluşturup tekrar çağırın. `srs_half_history` içindeki `hz` tek bir DBL değeridir.

Örnek kontrol için `srs_force` girişinde [0, 50, 100, 50, 0] N, dt = 0,001 s, kütle = 2 kg, hz = [100], zeta = 0,05, residual = 1 kullanın. 21 elemanlı çıkışın sıfır tabanlı 17. indisinde yaklaşık 104,2156 N beklenir.

NI'nin [fonksiyon düğümü ayarları](https://www.ni.com/docs/en-US/bundle/labview/page/configuring-the-call-library-function-node.html) ve [dizi parametreleri](https://www.ni.com/docs/en-US/bundle/labview/page/using-arrays-and-strings-in-the-call-library-function-node.html) belgelerinde arayüz seçenekleri açıklanır.
