/*
 * Planarlık kontrolü - Kuratowski teoremi
 * Bir graf, içinde K5 veya K3,3 (araya köşe girmiş halleri dahil)
 * varsa planar DEĞİLDİR, yoksa planardır.
 * Burada ikisi de ayrı ayrı aranır ve ortak kenarları bulunur.
 */
#ifndef PLANARLIK_KONTROL_H
#define PLANARLIK_KONTROL_H

#define MAX_V  26

/* tek bir aramanın sonucu */
typedef enum {
    YOK,                   /* grafta bu yapı yok                  */
    BULUNDU,               /* bulundu -> planar değil             */
    SURE_DOLDU             /* arama bitmedi, kesin cevap yok      */
} AramaSonuc;

/* bulunan bir K5 ya da K3,3 */
typedef struct {
    int dal[6];            /* ana köşeler (K3,3'te ilk 3'ü bir taraf, son 3'ü diğer) */
    int yolSayisi;         /* K5 için 10, K3,3 için 9             */
    int yol[10][MAX_V];    /* ana köşeleri bağlayan yollar        */
    int yolUz[10];         /* her yoldaki köşe sayısı             */
} Kuratowski;

/* kenar[i][j] değerleri */
#define KENAR_K5     1
#define KENAR_K33    2
#define KENAR_ORTAK  (KENAR_K5 | KENAR_K33)    /* ikisinde de var */

typedef struct {
    AramaSonuc k5Sonuc,  k33Sonuc;
    Kuratowski k5,       k33;
    int        kenar[MAX_V][MAX_V];   /* her kenar hangi yapıda: 0, KENAR_K5, KENAR_K33, KENAR_ORTAK */
    int        ortakSayisi;           /* hem K5'te hem K3,3'te olan kenar sayısı */
} PlanarRapor;

/* adj: n köşeli grafın komşuluk matrisi (değiştirilmez) */
void planarlikKontrol(int n, int adj[MAX_V][MAX_V], PlanarRapor *rapor);


/* hızlı planarlık testi (DMP algoritması). K5/K3,3 göstermez, sadece
   evet/hayır der; ama büyük graflarda da çok hızlıdır. 1: planar, 0: değil */
int hizliPlanarMi(int n, int adj[MAX_V][MAX_V]);


/* ---------------- silme optimizasyonu ---------------- */

#define MAX_KENAR  (MAX_V * (MAX_V - 1) / 2)

typedef struct {
    int gerekYok;              /* 1: graf zaten planar, silmeye gerek yok       */
    int basarili;              /* 1: bir çözüm bulundu                          */
    int optimum;               /* 1: daha az silmeyle olmadığı kanıtlandı       */
    int sureDoldu;             /* 1: arama yarıda kaldı, bulunan en iyisi bu    */
    int altSinir;              /* en az kaç kenar silinmeli: E - (3V - 6)       */
    int silSayisi;             /* önerilen silme sayısı                         */
    int sil[MAX_KENAR][2];     /* silinecek kenarlar                            */
} SilmeOnerisi;

/* grafı planar yapmak için silinecek en az kenarı bulur. adj değiştirilmez,
   bütün denemeler bir kopyada yapılır. */
void silmeOptimizasyonu(int n, int adj[MAX_V][MAX_V], SilmeOnerisi *oneri);

#endif
