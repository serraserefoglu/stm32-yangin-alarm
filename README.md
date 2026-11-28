# Yangın Alarm Sistemi – STM32F767ZI (NUCLEO-F767ZI)

Duman ve sıcaklık sensörlerini ADC ile okuyan, eşik değerlerine göre **NORMAL / ÖN ALARM / ALARM / HATA** durumlarına karar veren, LED ve buzzer çıkışlarını süren, olayları zaman damgasıyla UART'tan bildiren gömülü yazılım.

Hazırlayan: Hatice Serra Şerefoğlu · Eleks Yangın – Gömülü Yazılım Teknik Değerlendirme

---

## 1. Özet

| İstenen | Karşılığı |
|---|---|
| ADC ile duman ve sıcaklık okuma | ADC1, 2 kanal tarama + DMA (dairesel) |
| Timer ile periyodik güncelleme | TIM6, 1 Hz kesme |
| Eşik değerlendirme, Normal / Alarm / Hata | `yangin.c` durum makinesi (+ Ön Alarm) |
| 3 ardışık aşımda alarm | `alarmSayac`, arada normal ölçüm gelirse sıfırlanır |
| LED ve buzzer (GPIO) | LD1 / LD2 / LD3 ve PF13 (BUZZER) |
| Sensör kopukluğu / geçersiz veri → Hata | "Canlı sıfır" aralık kontrolü |
| UART'tan değer ve durum | USART3 (ST-LINK sanal COM), 115200 8N1 |
| Harici butonla alarm reset, koşul sürüyorsa alarmda kal | USER butonu (EXTI13) + alarm kilidi |

**Ek olarak:** Ön Alarm durumu, bağımsız watchdog (IWDG) ve reset nedeninin raporlanması, zaman damgalı olay kaydı, UART'tan sensör simülasyonu, PC'de çalışan birim testleri (19/19 geçti).

---

## 2. Donanım ve Pinler

| İşlev | Pin | Çevre birimi | Not |
|---|---|---|---|
| Duman sensörü | PA3 (A0) | ADC1_IN3 | Analog giriş |
| Sıcaklık sensörü | PC0 (A1) | ADC1_IN10 | Analog giriş |
| Yeşil LED – NORMAL | PB0 (LD1) | GPIO çıkış | Kart üzerinde |
| Mavi LED – HATA | PB7 (LD2) | GPIO çıkış | Kart üzerinde |
| Kırmızı LED – ÖN ALARM / ALARM | PB14 (LD3) | GPIO çıkış | Kart üzerinde |
| Buzzer | PF13 | GPIO çıkış | Aktif buzzer (ya da LED + direnç) bağlanır |
| Alarm reset butonu | PC13 (B1 USER) | EXTI13 | Kart üzerinde |
| UART | PD8 / PD9 | USART3 | ST-LINK sanal COM portu |

Elimde gerçek duman/sıcaklık sensörü olmadığı için sensörler iki yolla denendi:
1. **UART simülasyonu:** `D` ve `S` komutlarıyla ham ADC değeri verildi.
2. **Gerçek ADC pini:** A0 jumper ile GND ve 3V3'e bağlandı.

---

## 3. Yazılım Mimarisi

Karar mantığı donanımdan ayrıldı:

```
Core/Inc/yangin.h    Eşikler, durumlar, fonksiyon prototipleri
Core/Src/yangin.c    Durum makinesi ve birim dönüşümleri (HAL kullanmaz, saf C)
Core/Src/main.c      HAL katmanı: ADC+DMA, TIM6, EXTI, UART, IWDG, GPIO
test/test_yangin.c   yangin.c için PC'de çalışan birim testleri
```

`yangin.c` hiçbir donanım başlığı içermez. Bu yüzden aynı kod hem kartta hem de PC'de `gcc` ile derlenip test edilir.

### Ana döngü (her 1 saniyede bir)

```
TIM6 kesmesi ──► tikGeldi = 1
ana döngü:
  IWDG yenile
  UART komutu geldiyse işle
  tikGeldi ise:
     DMA tamponundaki son 32+32 örneğin ortalamasını al
     (simülasyon açıksa ölçüm yerine simülasyon değerini kullan)
     buton basıldıysa → yangin_sifirla()
     durum = yangin_guncelle(duman, sicaklik)
     durum değiştiyse → [hh:mm:ss] OLAY satırı yaz
     LED / buzzer çıkışlarını ayarla
     ölçüm satırını UART'a yaz
```

Kesme fonksiyonları yalnızca bayrak kaldırır; işlem ana döngüde yapılır. Böylece kesmeler kısa kalır ve `printf` kesme içinde çağrılmaz.

---

## 4. Sensör Modeli ve Eşik Değerleri

ADC: 12 bit, Vref = 3,3 V → `mV = ham × 3300 / 4095`

### Sıcaklık (TMP36 benzeri analog sensör)
0 °C'de 500 mV, 10 mV/°C → `°C = (mV − 500) / 10`

### Duman (analog çıkışlı optik duman algılayıcı modeli)
Temiz havada 300 mV, her 1 %/ft karartma için +300 mV → `%/ft = (mV − 300) / 300`

### Eşikler

| Eşik | Ham ADC | Fiziksel değer | Dayanak |
|---|---|---|---|
| Duman ön alarm | 931 | 1,5 %/ft | UL 268 hassasiyet aralığı 0,5–4,0 %/ft |
| Duman alarm | 1489 | 3,0 %/ft | UL 268 aralığının içinde |
| Sıcaklık ön alarm | 1241 | 50 °C | Alarmdan önce erken uyarı |
| Sıcaklık alarm | 1340 | 58 °C | EN 54-5 A1 sınıfı statik tepki 54–65 °C |
| Hata – alt sınır | < 124 | < 0,1 V | Kablo kopuk / sensör beslemesi yok |
| Hata – üst sınır | > 3971 | > 3,2 V | Kısa devre / sensör arızası |

**Canlı sıfır:** Sağlam bir sensör hiçbir zaman 0 V vermez (duman 0,3 V, sıcaklık 0 °C'de 0,5 V). Bu yüzden 0,1 V'un altı "sensör yok" diye yorumlanır. 3,2 V'un üstü de normal çalışmada oluşmayacağı için kısa devre sayılır.

---

## 5. Durum Makinesi

```mermaid
stateDiagram-v2
    [*] --> NORMAL
    NORMAL --> ON_ALARM : ön alarm eşiği aşıldı
    ON_ALARM --> NORMAL : değer eşiğin altına indi
    NORMAL --> HATA : sensör aralık dışı
    ON_ALARM --> HATA : sensör aralık dışı
    HATA --> NORMAL : sensör düzeldi
    NORMAL --> ALARM : 3 ardışık alarm ölçümü
    ON_ALARM --> ALARM : 3 ardışık alarm ölçümü
    HATA --> ALARM : sağlam sensörde 3 ardışık alarm ölçümü
    ALARM --> NORMAL : buton VE koşul geçti
```

### Kurallar

1. **3 ardışık ölçüm:** Alarm eşiği 3 ölçüm üst üste aşılırsa ALARM olur. Arada eşik altında tek bir ölçüm gelirse sayaç sıfırlanır. Bu, anlık gürültünün yanlış alarm üretmesini önler.
2. **Alarm kilidi (latch):** ALARM kendiliğinden sönmez. Çıkmak için **iki şart** birlikte gerekir: butona basılmış olması ve alarm koşulunun geçmiş olması. Koşul sürerken butona basılırsa sistem ALARM'da kalır.
3. **Öncelik:** ALARM > HATA > ÖN ALARM > NORMAL.
4. **Arızalı sensör diğerini engellemez:** Bir sensör HATA'dayken diğer sağlam sensör yangın görürse ALARM verilir. Bir sensörün kopması tüm sistemi kör etmemelidir.
5. **Kısa devre alarm sayılmaz:** 4095'e yapışmış bir sensör eşiğin üstünde görünse de geçersiz kabul edilir ve HATA verir. Kablo arızası yangın alarmı üretmez.
6. **Alarm dışında buton yok sayılır:** NORMAL veya ÖN ALARM'da basılan buton bir sonraki alarmı önceden susturmaz.

### Çıkışlar

| Durum | Yeşil LD1 | Mavi LD2 | Kırmızı LD3 | Buzzer |
|---|---|---|---|---|
| NORMAL | Yanar | – | – | – |
| ÖN ALARM | – | – | Saniyede bir yanıp söner | – |
| ALARM | – | – | Sürekli yanar | Çalar |
| HATA | – | Yanar | – | – |

---

## 6. Çevre Birimi Yapılandırması

Sistem saati 96 MHz (PLL), APB1 timer saati 96 MHz.

| Birim | Ayar | Neden |
|---|---|---|
| **ADC1** | Scan, Continuous, 2 kanal (IN3, IN10), 480 cycle örnekleme | Uzun örnekleme süresi yüksek empedanslı sensörlerde doğru okuma sağlar |
| **DMA2 Stream0** | Circular, Half Word, bellek artırımlı | ADC işlemciyi meşgul etmeden 64 elemanlı tamponu sürekli doldurur |
| **Tampon** | 64 örnek, çift indeks = duman, tek indeks = sıcaklık | Kanal başına 32 örnek ortalaması gürültüyü azaltır |
| **D-Cache** | Kapalı | Cortex-M7'de DMA'nın yazdığı veriyi işlemcinin eski önbellekten okumasını önler |
| **TIM6** | PSC 9599, ARR 9999 | 96 MHz / 9600 / 10000 = **1 Hz** kesme |
| **IWDG** | Prescaler 32, Reload 2000 | LSI 32 kHz / 32 = 1 kHz → **2 s** zaman aşımı |
| **EXTI13** | USER butonu, yükselen kenar | 200 ms yazılımsal debounce (`HAL_GetTick`) |
| **USART3** | 115200 8N1, RX kesmesi | Tek bayt alınır, satır sonunda komut işlenir |

### Watchdog ve reset nedeni
Açılışta `RCC_FLAG_IWDGRST` bayrağı okunur. Önceki reset watchdog'dan geldiyse UART'a uyarı yazılır, ardından reset bayrakları temizlenir. `W` komutu programı kasıtlı olarak sonsuz döngüye sokar ve watchdog'un gerçekten resetlediği böyle gösterilir.

### UART komut girişi
- Satır tamponu taşma kontrolüne sahiptir (16 bayt).
- Yalnızca yazdırılabilir karakterler (`' '`…`'~'`) kabul edilir. Terminalden gelen Ctrl+C gibi kontrol karakterleri komutu bozmaz.
- Sayılar `strtol` ve bitiş işaretçisiyle doğrulanır. `D abc` gibi bir girdi "Gecersiz sayi" verir, değeri 0 kabul etmez.
- Değerler 0–4095 aralığına kırpılır.

---

## 7. UART Arayüzü

Terminal: 115200 baud, 8N1 (PuTTY ile denendi).

| Komut | İşlev |
|---|---|
| `D <0-4095>` | Duman ham değerini simüle et |
| `S <0-4095>` | Sıcaklık ham değerini simüle et |
| `G` | Simülasyonu kapat, gerçek ADC'ye dön |
| `W` | Watchdog testi (program kilitlenir, 2 s sonra reset) |
| Diğer | Yardım metni |

Örnek çıktı:
```
[00:02:09] OLAY: NORMAL -> ON_ALARM (duman=3.2 %/ft, sicaklik=29 C)
t=129 duman=1600 (3.2 %/ft) sicaklik=988 (29 C) durum=ON_ALARM
t=130 duman=1600 (3.2 %/ft) sicaklik=985 (29 C) durum=ON_ALARM
[00:02:11] OLAY: ON_ALARM -> ALARM (duman=3.2 %/ft, sicaklik=31 C)
t=131 duman=1600 (3.2 %/ft) sicaklik=1011 (31 C) durum=ALARM
```

---

## 8. Donanım Üzerinde Test Senaryoları

Tüm senaryolar NUCLEO-F767ZI kartında çalıştırıldı; çıktılar PuTTY ile kaydedildi (`test_logu.txt`, `test_logu2.txt`). `t` açılıştan bu yana geçen saniyedir.

| # | Senaryo | Girdi | Beklenen | Gözlenen | Sonuç |
|---|---|---|---|---|---|
| 1 | Ön alarm → normal | `D 500` | ON_ALARM → NORMAL | t=16 `ON_ALARM -> NORMAL` | ✅ |
| 2 | Kopuk duman sensörü | `D 1` | HATA | t=23 `NORMAL -> HATA` | ✅ |
| 3 | HATA'da buton | Buton | Etkisi yok | t=28 basıldı, HATA sürdü | ✅ |
| 4 | Sensör düzeldi | `D 500` | NORMAL | t=33 `HATA -> NORMAL` | ✅ |
| 5 | NORMAL'de buton | Buton | Etkisi yok | t=37 basıldı, NORMAL sürdü | ✅ |
| 6 | 3 ardışık aşım | `D 2600` | 3. ölçümde ALARM | t=47 ON_ALARM, t=49 ALARM | ✅ |
| 7 | Alarm kilidi | `D 500` (buton yok) | ALARM kalır | t=50–51 ALARM | ✅ |
| 8 | Koşul sürerken reset | `D 1600` + buton | ALARM kalır | t=55 basıldı, ALARM sürdü | ✅ |
| 9 | Geçersiz komut / sayı | `X`, `D abc` | Yardım / hata mesajı | t=68 yardım, t=75 "Gecersiz sayi" | ✅ |
| 10 | Watchdog | `W` | 2 s içinde reset, neden raporlanır | "Son reset WATCHDOG tarafindan yapildi" | ✅ |
| 11 | ON_ALARM'da buton | Buton | Etkisi yok | t=114 basıldı, ON_ALARM sürdü | ✅ |
| 12 | Tam alarm döngüsü | `D 1600` → `D 500` + buton | ALARM → NORMAL | t=131 ALARM, t=136 `ALARM -> NORMAL` | ✅ |
| 13 | Arızalı sensör + yangın | `D 50`, `S 1400` | HATA → ALARM | t=140 HATA, t=148 `HATA -> ALARM` | ✅ |
| 14 | Gerçek pin – GND | A0 → GND (jumper) | Ham ≈ 0 | t=239–250 duman = 1–3 | ✅ |
| 15 | Gerçek pin – 3V3 | A0 → 3V3 (jumper) | Ham ≈ 4095 | t=254–271 duman = 4091–4094 | ✅ |

Senaryo 14–15 sırasında sistem daha önceki ALARM'da kilitli olduğu için durum ALARM olarak kaldı. Bu, kilit kuralının beklenen davranışıdır.

---

## 9. Birim Testleri

`yangin.c` PC'de derlenir ve 19 kontrol çalıştırılır:

```bash
gcc -Wall -Wextra -I Core/Inc test/test_yangin.c Core/Src/yangin.c -o test/test_yangin
./test/test_yangin
```

Kapsanan durumlar: başlangıç, normal, ön alarm, 3 ardışık aşım, sayacın sıfırlanması, alarm kilidi, koşul sürerken reset, koşul geçince reset, kopuk sensör, kısa devre, kısa devrenin alarm sayılmaması, sensörün düzelmesi, arızalı sensörle yangın, önceden basılan butonun alarmı susturmaması, birim dönüşümleri.

Sonuç (derleyici uyarısı yok):
```
[GECTI] Baslangic durumu NORMAL
...
[GECTI] Duman alarm esigi ~3.0 %/ft

Sonuc: 19 / 19 test gecti
```

Program başarıda 0, hatada 1 döndürür. Bu sayede bir CI hattına eklenebilir.

---

## 10. Gözlemler ve Bilinen Sınırlamalar

- **Boşta kalan girişler:** Sensör bağlı değilken A0/A1 havada kalıyor ve ADC yaklaşık 1000 okuyor. Bu değer geçerli aralıkta olduğundan sistem açılışta ÖN ALARM gösterdi; kopukluk algılanmadı. Gerçek bir üründe her girişe yüksek değerli bir **pull-down direnci** (örneğin 100 kΩ) konmalıdır. Böylece kopuk kablo 0 V'a çekilir ve canlı sıfır kontrolü HATA verir.
- **Kanallar arası etkileşim (crosstalk):** A0 GND'ye bağlıyken boştaki A1 yaklaşık 409, A0 3V3'e bağlıyken yaklaşık 3040 okudu. ADC tek bir örnekle-tut kondansatörünü kanallar arasında paylaştığı için boştaki giriş bir önceki kanalın gerilimini taşıyor. Düşük empedanslı gerçek bir sensör bağlandığında bu etki ortadan kalkar.
- **Simülasyon kilidi:** Simülasyon açıkken ilgili kanalda gerçek ADC değeri kullanılmaz; `G` ile gerçek okumaya dönülür.
- **Zaman damgası:** Açılıştan itibaren sayılan saniyedir; gerçek tarih/saat için RTC kullanılmadı.
- **Olay kaydı:** Yalnızca UART'a yazılır; kalıcı belleğe kaydedilmez.

---

## 11. Geliştirme Önerileri

- Olay kaydını Flash'ta halka tamponda saklamak (elektrik kesintisinden sonra da okunabilir).
- RTC ile gerçek tarih/saat damgası.
- Girişlere pull-down ve RC filtre eklemek.
- Sensör başına kalibrasyon ve sıcaklık artış hızı (rate-of-rise) algılama.
- FreeRTOS ile ölçüm, karar ve iletişimi ayrı görevlere bölmek.
- Düşük güç modu: ölçümler arasında Stop moduna geçmek.
- Birim testlerini her commit'te çalıştıran CI hattı.

---

## 12. Derleme ve Çalıştırma

1. Projeyi STM32CubeIDE'de açın (`File → Import → Existing Projects into Workspace`).
2. Derleyip karta yükleyin.
3. ST-LINK sanal COM portuna 115200 baud ile bağlanın.
4. Açılışta `Yangin Alarm Sistemi basladi` mesajı ve her saniye bir ölçüm satırı gelir.

Pin ve çevre birimi ayarları `YANGIN_ALARM.ioc` dosyasındadır.

---

## Kaynaklar

- EN 54-5: Yangın algılama ve yangın alarm sistemleri – Isı dedektörleri (A1 sınıfı statik tepki sıcaklığı 54–65 °C)
- UL 268: Smoke Detectors for Fire Alarm Systems (duman hassasiyeti 0,5–4,0 %/ft)
- STMicroelectronics RM0410 – STM32F76xxx Reference Manual (ADC, DMA, IWDG, TIM6)
