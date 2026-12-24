
#include <time.h>
#include "planarlik_kontrol.h"

#define SURE_SINIRI  5                  /* saniye */

/* aramanın o anki durumu */
static int         N;                   /* köşe sayısı                      */
static int       (*G)[MAX_V];           /* komşuluk matrisi                 */
static Kuratowski *S;                   /* bulunan yollar buraya yazılır    */
static int         cift[10][2];         /* bağlanması gereken köşe çiftleri */
static int         ciftSayisi;
static int         kullanildi[MAX_V];   /* ana köşe ya da bir yolun ara köşesi */
static int         dolayliYol;          /* 0: sadece direkt kenar, 1: yol da olur */
static clock_t     bitis;               /* arama bu ana kadar sürebilir     */
static int         sureDoldu;
static clock_t     optBitis = 0;        /* optimizasyon çalışırken onun süre sınırı */

static int ciftBagla(int i);

static int derece(int v)
{
    int d = 0;
    for (int j = 0; j < N; j++) d += G[v][j];
    return d;
}

static void sureyiKontrolEt(void)
{
    if (clock() > bitis) sureDoldu = 1;
}

/* BFS: kullanılmamış köşelerden geçerek a'dan b'ye gidilebiliyor mu? */
static int ulasilir(int a, int b)
{
    int kuyruk[MAX_V], bas = 0, son = 0;
    int goruldu[MAX_V] = { 0 };

    kuyruk[son++] = a;
    goruldu[a] = 1;
    while (bas < son) {
        int x = kuyruk[bas++];
        if (G[x][b]) return 1;
        for (int y = 0; y < N; y++)
            if (G[x][y] && !goruldu[y] && !kullanildi[y]) {
                goruldu[y] = 1;
                kuyruk[son++] = y;
            }
    }
    return 0;
}

/* DFS: i. çiftin yolunu son köşesinden devam ettirir */
static int yolUzat(int i)
{
    int *yol = S->yol[i];
    int *uz  = &S->yolUz[i];
    int  x   = yol[*uz - 1];
    int  b   = cift[i][1];

    /* hedefe kenar varsa yolu bitir, sıradaki çifte geç */
    if (G[x][b]) {
        yol[(*uz)++] = b;
        if (ciftBagla(i + 1)) return 1;
        (*uz)--;
        return 0;              /* daha uzun yol sadece daha çok köşe harcar */
    }
    if (!dolayliYol) return 0;

    for (int y = 0; y < N && !sureDoldu; y++) {
        if (!G[x][y] || kullanildi[y]) continue;

        /* y, yolun daha önceki bir köşesine de komşuysa kısa yol vardır, atla */
        int kisaYolVar = 0;
        for (int k = 0; k < *uz - 1; k++)
            if (G[yol[k]][y]) kisaYolVar = 1;
        if (kisaYolVar) continue;

        yol[(*uz)++]  = y;
        kullanildi[y] = 1;
        if (yolUzat(i)) return 1;
        kullanildi[y] = 0;     /* olmadı, geri al */
        (*uz)--;
    }
    return 0;
}

/* i. çiftten başlayarak kalan bütün çiftleri bağlamaya çalışır */
static int ciftBagla(int i)
{
    if (i == ciftSayisi) return 1;

    if (dolayliYol) {
        sureyiKontrolEt();
        if (sureDoldu) return 0;
        for (int j = i; j < ciftSayisi; j++)      /* biri bile imkansızsa uğraşma */
            if (!ulasilir(cift[j][0], cift[j][1])) return 0;
    }
    S->yol[i][0] = cift[i][0];
    S->yolUz[i]  = 1;
    return yolUzat(i);
}

/* seçilen ana köşelerle yapı kurulabiliyor mu? */
static int yapiKur(const int *dal, int dalSayisi)
{
    int hepsi[10][2], m = 0;

    if (dalSayisi == 5) {                         /* K5: herkes herkesle */
        for (int i = 0; i < 5; i++)
            for (int j = i + 1; j < 5; j++) {
                hepsi[m][0] = dal[i]; hepsi[m][1] = dal[j]; m++;
            }
    } else {                                      /* K3,3: ilk 3 ile son 3 */
        for (int i = 0; i < 3; i++)
            for (int j = 3; j < 6; j++) {
                hepsi[m][0] = dal[i]; hepsi[m][1] = dal[j]; m++;
            }
    }

    /* direkt kenarı olan çiftler öne, yol gerekenler sona */
    ciftSayisi = 0;
    for (int direkt = 1; direkt >= 0; direkt--)
        for (int i = 0; i < m; i++)
            if (G[hepsi[i][0]][hepsi[i][1]] == direkt) {
                cift[ciftSayisi][0] = hepsi[i][0];
                cift[ciftSayisi][1] = hepsi[i][1];
                ciftSayisi++;
            }

    for (int i = 0; i < N; i++) kullanildi[i] = 0;
    for (int i = 0; i < dalSayisi; i++) kullanildi[dal[i]] = 1;

    if (!ciftBagla(0)) return 0;

    for (int i = 0; i < dalSayisi; i++) S->dal[i] = dal[i];
    S->yolSayisi = ciftSayisi;
    return 1;
}

static int k5Ara(void)
{
    int aday[MAX_V], m = 0;
    for (int v = 0; v < N; v++) if (derece(v) >= 4) aday[m++] = v;

    for (int a = 0; a < m; a++)
    for (int b = a + 1; b < m; b++)
    for (int c = b + 1; c < m; c++)
    for (int d = c + 1; d < m; d++)
    for (int e = d + 1; e < m; e++) {
        int dal[5] = { aday[a], aday[b], aday[c], aday[d], aday[e] };
        if (yapiKur(dal, 5)) return 1;
        if (sureDoldu) return 0;
    }
    return 0;
}

static int k33Ara(void)
{
    int aday[MAX_V], m = 0;
    for (int v = 0; v < N; v++) if (derece(v) >= 3) aday[m++] = v;

    /* {a,b,c} bir taraf, {d,e,f} diğer taraf. d > a: aynı bölünüşü iki kez deneme */
    for (int a = 0; a < m; a++)
    for (int b = a + 1; b < m; b++)
    for (int c = b + 1; c < m; c++)
    for (int d = a + 1; d < m; d++) {
        if (d == b || d == c) continue;
        for (int e = d + 1; e < m; e++) {
            if (e == b || e == c) continue;
            for (int f = e + 1; f < m; f++) {
                if (f == b || f == c) continue;
                int dal[6] = { aday[a], aday[b], aday[c], aday[d], aday[e], aday[f] };
                if (yapiKur(dal, 6)) return 1;
                if (sureDoldu) return 0;
            }
        }
    }
    return 0;
}

/* tur 5 ise K5, değilse K3,3 arar. Her aramanın kendi süre sınırı var. */
static AramaSonuc ara(int tur, Kuratowski *sonuc)
{
    S = sonuc;
    S->yolSayisi = 0;
    sureDoldu = 0;
    /* optimizasyonun içinden çağrıldıysa onun süre sınırı geçerli */
    bitis = optBitis ? optBitis : clock() + SURE_SINIRI * CLOCKS_PER_SEC;

    /* önce direkt kenarlı (kolay) hali, sonra araya köşe girmiş hali ara */
    for (dolayliYol = 0; dolayliYol <= 1; dolayliYol++) {
        if (tur == 5 ? k5Ara() : k33Ara()) return BULUNDU;
        if (sureDoldu) return SURE_DOLDU;
    }
    return YOK;
}

/* bulunan yapının yollarındaki kenarları matrise işaretler */
static void kenarlariIsaretle(const Kuratowski *k, int kenar[MAX_V][MAX_V], int bit)
{
    for (int i = 0; i < k->yolSayisi; i++)
        for (int j = 0; j + 1 < k->yolUz[i]; j++) {
            int x = k->yol[i][j], y = k->yol[i][j + 1];
            kenar[x][y] |= bit;
            kenar[y][x] |= bit;
        }
}

void planarlikKontrol(int n, int adj[MAX_V][MAX_V], PlanarRapor *r)
{
    N = n;
    G = adj;

    /* ikisi de aranır: biri bulundu diye diğeri atlanmaz */
    r->k5Sonuc  = ara(5,  &r->k5);
    r->k33Sonuc = ara(33, &r->k33);

    /* ortak kenarlar: hem K5'in hem K3,3'ün yollarında geçen kenarlar */
    for (int i = 0; i < MAX_V; i++)
        for (int j = 0; j < MAX_V; j++) r->kenar[i][j] = 0;
    if (r->k5Sonuc  == BULUNDU) kenarlariIsaretle(&r->k5,  r->kenar, KENAR_K5);
    if (r->k33Sonuc == BULUNDU) kenarlariIsaretle(&r->k33, r->kenar, KENAR_K33);

    r->ortakSayisi = 0;
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            if (r->kenar[i][j] == KENAR_ORTAK) r->ortakSayisi++;
}


#define MAX_YUZ   (2 * MAX_V + 4)
#define MAX_FRAG  (MAX_KENAR + MAX_V)

static int (*dA)[MAX_V];                 /* incelenen blok */
static int dN;
static int dUst[MAX_V], dDurum[MAX_V];
static int dCevrim[MAX_V], dCevrimN;

/* DFS ile bir çevrim bulur */
static int cevrimBul(int u)
{
    dDurum[u] = 1;
    for (int w = 0; w < dN; w++) {
        if (!dA[u][w] || w == dUst[u]) continue;
        if (dDurum[w] == 1) {                       /* geri kenar: çevrim */
            dCevrimN = 0;
            for (int x = u; x != w; x = dUst[x]) dCevrim[dCevrimN++] = x;
            dCevrim[dCevrimN++] = w;
            return 1;
        }
        if (dDurum[w] == 0) {
            dUst[w] = u;
            if (cevrimBul(w)) return 1;
        }
    }
    dDurum[u] = 2;
    return 0;
}

static int yuzdeVarMi(const int *yuz, int uz, int v)
{
    for (int i = 0; i < uz; i++) if (yuz[i] == v) return 1;
    return 0;
}

/* 2-bağlantılı bir bloğun planarlığını DMP ile test eder */
static int dmpBlok(int n, int A[MAX_V][MAX_V])
{
    static int yuz[MAX_YUZ][MAX_V], yuzUz[MAX_YUZ];
    static int temas[MAX_FRAG][MAX_V], temasN[MAX_FRAG];
    static int fragKenar[MAX_FRAG][2], fragBilesen[MAX_FRAG];
    static int hKenar[MAX_V][MAX_V];
    int inH[MAX_V], bilesen[MAX_V], derece[MAX_V];
    int V = 0, E = 0, yuzN;

    for (int i = 0; i < n; i++) {
        derece[i] = 0;
        for (int j = 0; j < n; j++) derece[i] += A[i][j];
        if (derece[i]) V++;
        E += derece[i];
    }
    E /= 2;
    if (V < 5 || E < 9) return 1;                   /* bu kadar küçük blok hep planar */
    if (E > 3 * V - 6)  return 0;

    /* 2. adım: bir çevrim, iki yüz */
    dA = A; dN = n;
    for (int i = 0; i < n; i++) { dDurum[i] = 0; dUst[i] = -1; inH[i] = 0; }
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) hKenar[i][j] = 0;
    int s = 0;
    while (!derece[s]) s++;
    cevrimBul(s);
    for (int i = 0; i < dCevrimN; i++) {
        int a = dCevrim[i], b = dCevrim[(i + 1) % dCevrimN];
        inH[a] = 1;
        hKenar[a][b] = hKenar[b][a] = 1;
        yuz[0][i] = yuz[1][i] = a;
    }
    yuzUz[0] = yuzUz[1] = dCevrimN;
    yuzN = 2;

    for (;;) {
        /* 3. adım: fragmanlar */
        int fragN = 0;
        for (int u = 0; u < n; u++)                 /* iki ucu çizili, kendisi çizilmemiş kenar */
            for (int v = u + 1; v < n; v++)
                if (A[u][v] && !hKenar[u][v] && inH[u] && inH[v]) {
                    temas[fragN][0] = u; temas[fragN][1] = v; temasN[fragN] = 2;
                    fragKenar[fragN][0] = u; fragKenar[fragN][1] = v;
                    fragBilesen[fragN] = -1;
                    fragN++;
                }
        for (int i = 0; i < n; i++) bilesen[i] = -1;
        for (int s0 = 0; s0 < n; s0++) {            /* çizilmemiş köşelerin bileşenleri */
            if (inH[s0] || !derece[s0] || bilesen[s0] >= 0) continue;
            int kuyruk[MAX_V], bas = 0, son = 0, deger[MAX_V] = { 0 };
            bilesen[s0] = fragN;
            kuyruk[son++] = s0;
            temasN[fragN] = 0;
            while (bas < son) {
                int x = kuyruk[bas++];
                for (int y = 0; y < n; y++) {
                    if (!A[x][y]) continue;
                    if (inH[y]) {
                        if (!deger[y]) { deger[y] = 1; temas[fragN][temasN[fragN]++] = y; }
                    } else if (bilesen[y] < 0) {
                        bilesen[y] = fragN;
                        kuyruk[son++] = y;
                    }
                }
            }
            fragBilesen[fragN] = fragN;
            fragN++;
        }
        if (fragN == 0) return 1;                   /* her şey çizildi: planar */

        /* 4. adım: her fragman hangi yüzlere girebilir? */
        int secilen = -1, secilenYuz = -1, enAz = MAX_YUZ + 1;
        for (int f = 0; f < fragN && enAz > 1; f++) {
            int sayi = 0, ilk = -1;
            for (int y = 0; y < yuzN; y++) {
                int hepsi = 1;
                for (int t = 0; t < temasN[f] && hepsi; t++)
                    if (!yuzdeVarMi(yuz[y], yuzUz[y], temas[f][t])) hepsi = 0;
                if (hepsi) { sayi++; if (ilk < 0) ilk = y; }
            }
            if (sayi == 0) return 0;                /* hiçbir yüze sığmıyor */
            if (sayi < enAz) { enAz = sayi; secilen = f; secilenYuz = ilk; }
        }

        /* 5. adım: fragmandan iki temas köşesi arasında bir yol bul */
        int yol[MAX_V], yolN = 0;
        if (fragBilesen[secilen] < 0) {
            yol[yolN++] = fragKenar[secilen][0];
            yol[yolN++] = fragKenar[secilen][1];
        } else {
            int a = temas[secilen][0], b = -1, x = -1, sonK = -1;
            int ust[MAX_V], kuyruk[MAX_V], bas = 0, son = 0, gor[MAX_V] = { 0 };
            for (int v = 0; v < n && x < 0; v++)
                if (bilesen[v] == secilen && A[a][v]) x = v;
            ust[x] = -1; gor[x] = 1; kuyruk[son++] = x;
            while (bas < son && sonK < 0) {
                int u = kuyruk[bas++];
                for (int t = 0; t < temasN[secilen]; t++)
                    if (temas[secilen][t] != a && A[u][temas[secilen][t]]) {
                        b = temas[secilen][t]; sonK = u; break;
                    }
                for (int v = 0; v < n && sonK < 0; v++)
                    if (A[u][v] && !gor[v] && bilesen[v] == secilen) {
                        gor[v] = 1; ust[v] = u; kuyruk[son++] = v;
                    }
            }
            int ters[MAX_V], tN = 0;
            for (int u = sonK; u >= 0; u = ust[u]) ters[tN++] = u;
            yol[yolN++] = a;
            for (int i = tN - 1; i >= 0; i--) yol[yolN++] = ters[i];
            yol[yolN++] = b;
        }

        /* yolu çiz, seçilen yüzü ikiye böl */
        for (int i = 0; i + 1 < yolN; i++) {
            hKenar[yol[i]][yol[i + 1]] = hKenar[yol[i + 1]][yol[i]] = 1;
            inH[yol[i]] = inH[yol[i + 1]] = 1;
        }
        int *f = yuz[secilenYuz], L = yuzUz[secilenYuz], ia = 0, ib = 0;
        int y1[MAX_V], n1 = 0, y2[MAX_V], n2 = 0;
        while (f[ia] != yol[0])        ia++;
        while (f[ib] != yol[yolN - 1]) ib++;
        for (int t = ia; ; t = (t + 1) % L) { y1[n1++] = f[t]; if (t == ib) break; }
        for (int i = yolN - 2; i >= 1; i--) y1[n1++] = yol[i];
        for (int t = ib; ; t = (t + 1) % L) { y2[n2++] = f[t]; if (t == ia) break; }
        for (int i = 1; i <= yolN - 2; i++) y2[n2++] = yol[i];
        for (int i = 0; i < n1; i++) yuz[secilenYuz][i] = y1[i];
        yuzUz[secilenYuz] = n1;
        for (int i = 0; i < n2; i++) yuz[yuzN][i] = y2[i];
        yuzUz[yuzN++] = n2;
    }
}

/* Tarjan: grafı 2-bağlantılı bloklara ayırıp her birini test eder */
static int (*tA)[MAX_V];
static int tN, tZaman, tSonuc;
static int tKes[MAX_V], tLow[MAX_V];
static int tYigin[MAX_KENAR][2], tYiginN;

static void blokAyir(int u, int ust)
{
    static int blok[MAX_V][MAX_V];
    tKes[u] = tLow[u] = ++tZaman;
    for (int v = 0; v < tN && tSonuc; v++) {
        if (!tA[u][v]) continue;
        if (!tKes[v]) {
            tYigin[tYiginN][0] = u; tYigin[tYiginN][1] = v; tYiginN++;
            blokAyir(v, u);
            if (tLow[v] < tLow[u]) tLow[u] = tLow[v];
            if (tLow[v] >= tKes[u]) {               /* bir blok tamamlandı */
                for (int i = 0; i < tN; i++)
                    for (int j = 0; j < tN; j++) blok[i][j] = 0;
                int a, b;
                do {
                    tYiginN--;
                    a = tYigin[tYiginN][0]; b = tYigin[tYiginN][1];
                    blok[a][b] = blok[b][a] = 1;
                } while (!(a == u && b == v));
                if (!dmpBlok(tN, blok)) tSonuc = 0;
            }
        } else if (v != ust && tKes[v] < tKes[u]) {
            tYigin[tYiginN][0] = u; tYigin[tYiginN][1] = v; tYiginN++;
            if (tKes[v] < tLow[u]) tLow[u] = tKes[v];
        }
    }
}

int hizliPlanarMi(int n, int adj[MAX_V][MAX_V])
{
    int E = 0, V = 0;
    for (int i = 0; i < n; i++) {
        int d = 0;
        for (int j = 0; j < n; j++) d += adj[i][j];
        if (d) V++;
        E += d;
    }
    if (V >= 3 && E / 2 > 3 * V - 6) return 0;

    tA = adj; tN = n; tZaman = 0; tSonuc = 1; tYiginN = 0;
    for (int i = 0; i < n; i++) tKes[i] = 0;
    for (int i = 0; i < n && tSonuc; i++)
        if (!tKes[i]) blokAyir(i, -1);
    return tSonuc;
}

#define OPT_SURE  20                    

static int           calisma[MAX_V][MAX_V];   /* üzerinde deneme yapılan kopya     */
static int           korunan[MAX_V][MAX_V];   /* bu dalda silinmeyecek kenarlar    */
static int           yigin[MAX_KENAR][2];     /* şu anki dalda silinen kenarlar    */
static int           yiginN;
static int           optN;
static int           optKesildi;
static SilmeOnerisi *O;

/* en az kaç kenar daha silinmeli: E - (3V - 6), V = kenarı olan köşeler */
static int altSinirHesapla(int m[MAX_V][MAX_V])
{
    int E = 0, V = 0;
    for (int i = 0; i < optN; i++) {
        int d = 0;
        for (int j = 0; j < optN; j++) d += m[i][j];
        if (d > 0) V++;
        E += d;
    }
    E /= 2;
    if (V < 3) return 0;
    return (E - (3 * V - 6) > 0) ? E - (3 * V - 6) : 0;
}

/* kopyada K5 / K3,3 arar.  1: planar değil, 0: planar, -1: süre doldu */
static int planarDegilMi(PlanarRapor *r)
{
    if (clock() > optBitis) { optKesildi = 1; return -1; }
    planarlikKontrol(optN, calisma, r);
    if (r->k5Sonuc == BULUNDU || r->k33Sonuc == BULUNDU) return 1;
    if (r->k5Sonuc == YOK && r->k33Sonuc == YOK) return 0;
    optKesildi = 1;
    return -1;
}

/* silinmeye aday kenarlar: . */
static int adayKenarlar(const PlanarRapor *r, int liste[][2])
{
    int bit, k5Kenar = 0, k33Kenar = 0, m = 0;
    int puan[MAX_KENAR];

    for (int i = 0; i < optN; i++)
        for (int j = i + 1; j < optN; j++) {
            if (r->kenar[i][j] & KENAR_K5)  k5Kenar++;
            if (r->kenar[i][j] & KENAR_K33) k33Kenar++;
        }
    if (r->k5Sonuc != BULUNDU)       bit = KENAR_K33;
    else if (r->k33Sonuc != BULUNDU) bit = KENAR_K5;
    else                             bit = (k5Kenar <= k33Kenar) ? KENAR_K5 : KENAR_K33;

    for (int i = 0; i < optN; i++)
        for (int j = i + 1; j < optN; j++) {
            if (!(r->kenar[i][j] & bit) || korunan[i][j]) continue;
            int d = 0;
            for (int k = 0; k < optN; k++) d += calisma[i][k] + calisma[j][k];
            puan[m] = (r->kenar[i][j] == KENAR_ORTAK ? 1000 : 0) + d;
            liste[m][0] = i;
            liste[m][1] = j;
            m++;
        }

    /* puana göre büyükten küçüğe sırala (seçmeli sıralama) */
    for (int i = 0; i < m; i++)
        for (int j = i + 1; j < m; j++)
            if (puan[j] > puan[i]) {
                int t = puan[i]; puan[i] = puan[j]; puan[j] = t;
                t = liste[i][0]; liste[i][0] = liste[j][0]; liste[j][0] = t;
                t = liste[i][1]; liste[i][1] = liste[j][1]; liste[j][1] = t;
            }
    return m;
}

static void kenarSil(int u, int v)
{
    calisma[u][v] = calisma[v][u] = 0;
    yigin[yiginN][0] = u;
    yigin[yiginN][1] = v;
    yiginN++;
}

static void kenarGeriKoy(int u, int v)      /* sadece kopyada, dal geri alınırken */
{
    calisma[u][v] = calisma[v][u] = 1;
    yiginN--;
}

static void enIyiyiKaydet(void)
{
    for (int i = 0; i < yiginN; i++) {
        O->sil[i][0] = yigin[i][0];
        O->sil[i][1] = yigin[i][1];
    }
    O->silSayisi = yiginN;
}

/* 2. adım: hızlı ama optimum olmayabilecek ilk çözüm */
static int acgozluCozum(void)
{
    static int liste[MAX_KENAR][2];
    PlanarRapor r;

    for (;;) {
        int durum = planarDegilMi(&r);
        if (durum < 0)  return 0;
        if (durum == 0) break;
        adayKenarlar(&r, liste);
        kenarSil(liste[0][0], liste[0][1]);
    }
    enIyiyiKaydet();
    return 1;
}

/* 3. adım: dallanarak en az silmeyi arar */
static void dallan(void)
{
    int liste[MAX_KENAR][2];
    PlanarRapor r;

    if (optKesildi || O->silSayisi == O->altSinir) return;   /* bundan iyisi olamaz */

    /* bu daldan en iyi çözümden daha iyisi çıkamıyorsa bırak */
    if (yiginN + altSinirHesapla(calisma) >= O->silSayisi) return;

    int durum = planarDegilMi(&r);
    if (durum < 0) return;
    if (durum == 0) { enIyiyiKaydet(); return; }               /* daha iyi çözüm */
    if (yiginN + 1 >= O->silSayisi) return;                    /* en az 1 silme daha lazım */

    int m = adayKenarlar(&r, liste);
    for (int i = 0; i < m && !optKesildi; i++) {
        int u = liste[i][0], v = liste[i][1];
        kenarSil(u, v);
        dallan();
        kenarGeriKoy(u, v);
        /* bu kenarın silindiği her çözüm denendi: sonraki dallarda silinmesin */
        korunan[u][v] = korunan[v][u] = 1;
        if (O->silSayisi == O->altSinir) break;
    }
    for (int i = 0; i < m; i++)
        korunan[liste[i][0]][liste[i][1]] = korunan[liste[i][1]][liste[i][0]] = 0;
}

static void kopyala(int adj[MAX_V][MAX_V])
{
    for (int i = 0; i < MAX_V; i++)
        for (int j = 0; j < MAX_V; j++) {
            calisma[i][j] = (i < optN && j < optN) ? adj[i][j] : 0;
            korunan[i][j] = 0;
        }
    yiginN = 0;
}

void silmeOptimizasyonu(int n, int adj[MAX_V][MAX_V], SilmeOnerisi *oneri)
{
    PlanarRapor r;

    O = oneri;
    optN = n;
    optKesildi = 0;
    O->gerekYok = O->basarili = O->optimum = O->sureDoldu = 0;
    O->silSayisi = O->altSinir = 0;
    optBitis = clock() + OPT_SURE * CLOCKS_PER_SEC;

    kopyala(adj);
    int durum = planarDegilMi(&r);
    if (durum == 0) {
        O->gerekYok = O->basarili = O->optimum = 1;
    } else if (durum > 0) {
        O->altSinir = altSinirHesapla(calisma);
        if (O->altSinir < 1) O->altSinir = 1;               /* planar değil: en az 1 */

        if (acgozluCozum()) {                               /* 2. adım */
            O->basarili = 1;
            kopyala(adj);
            dallan();                                       /* 3. adım */
            O->optimum = !optKesildi || O->silSayisi == O->altSinir;
        }
    }
    O->sureDoldu = optKesildi;
    optBitis = 0;
}
