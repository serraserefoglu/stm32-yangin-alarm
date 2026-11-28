/*
 * yangin.c mantik katmani icin birim testleri.
 * Bilgisayarda derlenir, kart gerekmez:
 *   gcc -Wall -Wextra -I Core/Inc test/test_yangin.c Core/Src/yangin.c -o test/test_yangin
 *   ./test/test_yangin
 */
#include <stdio.h>
#include "yangin.h"

static int toplam = 0;
static int gecen = 0;

#define KONTROL(kosul, ad)                                          \
  do {                                                              \
    toplam++;                                                       \
    if (kosul) { gecen++; printf("[GECTI] %s\n", ad); }             \
    else       { printf("[KALDI] %s (satir %d)\n", ad, __LINE__); } \
  } while (0)

/* Test degerleri (ham ADC) */
#define D_NORMAL   500    /* 0.3 %/ft            */
#define D_ON       1000   /* on alarm araliginda */
#define D_YUKSEK   1600   /* alarm esigi ustu    */
#define S_NORMAL   990    /* ~29 C               */
#define S_YUKSEK   1400   /* ~62 C               */
#define KOPUK      50     /* < HATA_ALT          */
#define KISA       4090   /* > HATA_UST          */

/* Ayni olcumu n kez uygular, son durumu dondurur. */
static YanginDurum tekrarla(Yangin *y, int n, uint16_t d, uint16_t s)
{
  YanginDurum son = DURUM_NORMAL;
  for (int i = 0; i < n; i++)
    son = yangin_guncelle(y, d, s);
  return son;
}

int main(void)
{
  Yangin y;

  /* 1 */
  yangin_baslat(&y);
  KONTROL(y.durum == DURUM_NORMAL, "Baslangic durumu NORMAL");

  /* 2 */
  KONTROL(yangin_guncelle(&y, D_NORMAL, S_NORMAL) == DURUM_NORMAL,
          "Normal degerler -> NORMAL");

  /* 3 */
  KONTROL(yangin_guncelle(&y, D_ON, S_NORMAL) == DURUM_ON_ALARM,
          "Duman on alarm esiginde -> ON_ALARM");

  /* 4: 3 ardisik olcum */
  yangin_baslat(&y);
  KONTROL(yangin_guncelle(&y, D_YUKSEK, S_NORMAL) != DURUM_ALARM, "1. asim alarm degil");
  KONTROL(yangin_guncelle(&y, D_YUKSEK, S_NORMAL) != DURUM_ALARM, "2. asim alarm degil");
  KONTROL(yangin_guncelle(&y, D_YUKSEK, S_NORMAL) == DURUM_ALARM, "3. asim -> ALARM");

  /* 5: araya normal olcum girerse sayac sifirlanir */
  yangin_baslat(&y);
  tekrarla(&y, 2, D_YUKSEK, S_NORMAL);
  yangin_guncelle(&y, D_NORMAL, S_NORMAL);
  tekrarla(&y, 2, D_YUKSEK, S_NORMAL);
  KONTROL(y.durum != DURUM_ALARM, "2 asim + 1 normal + 2 asim -> alarm yok");
  KONTROL(yangin_guncelle(&y, D_YUKSEK, S_NORMAL) == DURUM_ALARM,
          "...ardindan 3. ardisik asim -> ALARM");

  /* 6: alarm kilidi */
  KONTROL(yangin_guncelle(&y, D_NORMAL, S_NORMAL) == DURUM_ALARM,
          "Deger dustu ama buton yok -> ALARM kalir");

  /* 7: kosul surerken sifirlama */
  yangin_baslat(&y);
  tekrarla(&y, 3, D_YUKSEK, S_NORMAL);
  yangin_sifirla(&y);
  KONTROL(yangin_guncelle(&y, D_YUKSEK, S_NORMAL) == DURUM_ALARM,
          "Kosul surerken sifirlama -> ALARM kalir");

  /* 8: kosul gecince sifirlama */
  yangin_sifirla(&y);
  KONTROL(yangin_guncelle(&y, D_NORMAL, S_NORMAL) == DURUM_NORMAL,
          "Kosul gecince sifirlama -> NORMAL");

  /* 9-10: sensor hatalari */
  yangin_baslat(&y);
  KONTROL(yangin_guncelle(&y, KOPUK, S_NORMAL) == DURUM_HATA, "Kopuk duman sensoru -> HATA");
  KONTROL(yangin_guncelle(&y, D_NORMAL, KISA) == DURUM_HATA,  "Kisa devre sicaklik -> HATA");

  /* 11: kisa devre alarm sayilmaz */
  yangin_baslat(&y);
  KONTROL(tekrarla(&y, 5, KISA, S_NORMAL) == DURUM_HATA,
          "Kisa devre (4090) 5 kez -> ALARM degil, HATA");

  /* 12: hatadan donus */
  KONTROL(yangin_guncelle(&y, D_NORMAL, S_NORMAL) == DURUM_NORMAL,
          "Sensor duzelince HATA -> NORMAL");

  /* 13: arizali sensore ragmen yangin */
  yangin_baslat(&y);
  KONTROL(tekrarla(&y, 3, KOPUK, S_YUKSEK) == DURUM_ALARM,
          "Duman kopuk + sicaklik yuksek x3 -> ALARM");

  /* 14: alarm disinda basilan buton sonradan etki etmez */
  yangin_baslat(&y);
  yangin_sifirla(&y);
  yangin_guncelle(&y, D_NORMAL, S_NORMAL);
  tekrarla(&y, 3, D_YUKSEK, S_NORMAL);
  KONTROL(yangin_guncelle(&y, D_NORMAL, S_NORMAL) == DURUM_ALARM,
          "Onceden basilan buton alarmi susturmaz");

  /* 15: birim cevirileri */
  KONTROL(yangin_sicaklik_c(SICAKLIK_ALARM) >= 57 && yangin_sicaklik_c(SICAKLIK_ALARM) <= 58,
          "Sicaklik alarm esigi ~58 C");
  KONTROL(yangin_duman_x10(DUMAN_ALARM) >= 29 && yangin_duman_x10(DUMAN_ALARM) <= 30,
          "Duman alarm esigi ~3.0 %/ft");

  printf("\nSonuc: %d / %d test gecti\n", gecen, toplam);
  return (gecen == toplam) ? 0 : 1;
}
