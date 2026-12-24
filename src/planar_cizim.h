/*
 * Planar çizim: planar bir grafın köşelerini, hiçbir kenar kesişmeyecek
 * şekilde yeniden yerleştirir.
 */
#ifndef PLANAR_CIZIM_H
#define PLANAR_CIZIM_H

#include <wchar.h>
#include "planarlik_kontrol.h"

/* ---------------- adım adım gösterim için kayıt ---------------- */

#define MAX_ADIM    40
#define ADIM_METIN  2400

typedef enum {
    ADIM_BASLANGIC,
    ADIM_UCGENLEME,
    ADIM_DISYUZ,
    ADIM_YERLESTIR,
    ADIM_TUTTE,
    ADIM_GEVSET,
    ADIM_SIKISIK,
    ADIM_SONUC
} AdimTuru;

typedef struct {
    AdimTuru      tur;
    wchar_t       baslik[120];              /* "4. Tutte yerleşimi – tur 2"            */
    wchar_t       ozet[200];                /* terminale yazılan tek satır              */
    wchar_t       metin[ADIM_METIN];        /* panelde gösterilen açıklama + hesaplar   */
    float         x[MAX_V], y[MAX_V];       /* bu adımdaki köşe konumları               */
    unsigned char ekKenar[MAX_V][MAX_V];    /* üçgenlemeyle eklenen yardımcı kenarlar   */
    int           yeni[2];                  /* bu adımda eklenen kenar (-1: yok)        */
    int           dis[3];                   /* dış yüz üçgeni (-1: henüz seçilmedi)     */
    unsigned char vurgu[MAX_V];             /* bu adımda üzerinde durulan köşeler       */
    int           kesisim;                  /* bu konumlarda kesişen kenar çifti sayısı */
} PlanarAdim;

typedef struct {
    int        sayi;
    PlanarAdim adim[MAX_ADIM];
} PlanarAdimlar;

/* x[], y[]: köşelerin şu anki konumları; yenileri buraya yazılır.
   Köşeler [xmin,xmax] x [ymin,ymax] kutusuna yerleşir, r: köşe yarıçapı.
   Dönüş: 1 çizildi, 0 graf planar değil (konumlar değişmez). */
int planarCiz(int n, int adj[MAX_V][MAX_V], float x[], float y[],
              float xmin, float ymin, float xmax, float ymax, float r);

/* planarCiz ile aynı sonucu verir; ayrıca her aşamayı (konumlar + açıklama
   + hesaplamalar) kayit'a yazar. etiket: köşe isimleri (A, B, C, ...) */
int planarCizAdimli(int n, int adj[MAX_V][MAX_V], float x[], float y[],
                    float xmin, float ymin, float xmax, float ymax, float r,
                    const wchar_t etiket[], PlanarAdimlar *kayit);

/* çizimde birbirini kesen kenar çiftlerinin sayısı */
int kesisimSay(int n, int adj[MAX_V][MAX_V], const float x[], const float y[]);

#endif
