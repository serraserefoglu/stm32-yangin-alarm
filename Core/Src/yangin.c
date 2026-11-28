#include "yangin.h"


/* Ham deger gecerli araligin disindaysa sensor arizalidir. */
static uint8_t sensor_gecerli(uint16_t ham)
{
	return (ham >= HATA_ALT) && (ham <= HATA_UST);
}

void yangin_baslat(Yangin *y)
{
	y->durum = DURUM_NORMAL;
	y->alarmSayac = 0;
	y->sifirlamaIstegi = 0;
}

void yangin_sifirla(Yangin *y)
{
	y->sifirlamaIstegi = 1;
}

YanginDurum yangin_guncelle(Yangin *y, uint16_t duman, uint16_t sicaklik)
{
	uint8_t dumanGecerli    = sensor_gecerli(duman);
	uint8_t sicaklikGecerli = sensor_gecerli(sicaklik);


	uint8_t alarmKosulu =
			(dumanGecerli    && duman    >= DUMAN_ALARM) ||
			(sicaklikGecerli && sicaklik >= SICAKLIK_ALARM);

	uint8_t onAlarmKosulu =
			(dumanGecerli    && duman    >= DUMAN_ON_ALARM) ||
			(sicaklikGecerli && sicaklik >= SICAKLIK_ON_ALARM);

	/* 1) Alarm kilidi: alarm kendiliginden sonmez. */
	if (y->durum == DURUM_ALARM)
	{
		uint8_t serbestBirak = y->sifirlamaIstegi && !alarmKosulu;
		y->sifirlamaIstegi = 0;

		if (!serbestBirak)
		{
			return y->durum;          /* kosul suruyor ya da buton yok: ALARM'da kal */
		}
		y->alarmSayac = 0;          /* serbest: asagida yeniden degerlendir */
	}
	y->sifirlamaIstegi = 0;       /* alarm disinda basilan buton yok sayilir */

	/* 2) Ardisik olcum sayaci: arada esigin altinda bir olcum gelirse sifirlanir. */
	if (alarmKosulu)
	{
		if (y->alarmSayac < ALARM_ONAY_SAYISI)
		{
			y->alarmSayac++;
		}
	}
	else
	{
		y->alarmSayac = 0;
	}

	/* 3) Karar. Oncelik: ALARM > HATA > ON ALARM > NORMAL */
	if (y->alarmSayac >= ALARM_ONAY_SAYISI)
	{
		y->durum = DURUM_ALARM;
	}
	else if (!dumanGecerli || !sicaklikGecerli)
	{
		y->durum = DURUM_HATA;
	}
	else if (onAlarmKosulu)
	{
		y->durum = DURUM_ON_ALARM;
	}
	else
	{
		y->durum = DURUM_NORMAL;
	}

	return y->durum;
}

const char *yangin_durum_adi(YanginDurum d)
{
	switch (d)
	{
	case DURUM_NORMAL:   return "NORMAL";
	case DURUM_ON_ALARM: return "ON_ALARM";
	case DURUM_ALARM:    return "ALARM";
	case DURUM_HATA:     return "HATA";
	default:             return "?";
	}
}

int16_t yangin_sicaklik_c(uint16_t ham)
{
	int32_t mV = (int32_t)ham * 3300 / 4095;
	return (int16_t)((mV - 500) / 10);
}

uint16_t yangin_duman_x10(uint16_t ham)
{
	int32_t mV = (int32_t)ham * 3300 / 4095;
	if (mV <= 300)
	{
		return 0;
	}
	return (uint16_t)((mV - 300) / 30);
}
