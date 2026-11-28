#ifndef YANGIN_H
#define YANGIN_H

#include <stdint.h>

/* Hata sinirlari (ham ADC) */
#define HATA_ALT           124
#define HATA_UST           3971

/* Duman esikleri (ham ADC) */
#define DUMAN_ON_ALARM     931
#define DUMAN_ALARM         1489

/* Sicaklik esikleri (ham ADC) */
#define SICAKLIK_ON_ALARM  1241
#define SICAKLIK_ALARM     1340

/* Yanlis alarm onleme: esik ust uste bu kadar asilmali */
#define ALARM_ONAY_SAYISI  3

typedef enum {
	DURUM_NORMAL,
	DURUM_ON_ALARM,
	DURUM_ALARM,
	DURUM_HATA,

}   YanginDurum;

typedef struct {
	YanginDurum durum;
	uint8_t alarmSayac;			/* alarm esigi ust uste kac kez asildi */
	uint8_t sifirlamaIstegi;   /* butona basildi mi */

}	Yangin;


void	yangin_baslat(Yangin *y);
void	yangin_sifirla(Yangin *y);
YanginDurum yangin_guncelle(Yangin *y, uint16_t duman, uint16_t sicaklik );
const char *yangin_durum_adi(YanginDurum d);


/* UART'a okunabilir yazmak icin birim cevirileri */
int16_t     yangin_sicaklik_c(uint16_t ham);
uint16_t    yangin_duman_x10(uint16_t ham);

#endif




