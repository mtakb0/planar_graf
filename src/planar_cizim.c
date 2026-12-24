/*
 * Planar çizim
 *
 * 1. Üçgenleme: grafın bir kopyasına, planar kaldığı sürece kenar ekle
 *    (önce birbirine yakın köşeler). Sonuçta her yüzü üçgen olan bir
 *    graf çıkar. Eklenen kenarlar sadece yerleşim içindir, çizilmez.
 * 2. Dış yüz: kaldırınca grafı bölmeyen bir üçgen seç, köşelerini
 *    büyük bir üçgenin köşelerine koy.
 * 3. Tutte yerleşimi: diğer her köşeyi komşularının ortalamasına taşı,
 *    yerleşene kadar tekrarla. Tutte teoremine göre sonuç kesişmesizdir.
 * 4. Gevşetme: köşeleri birbirinden it, kenarlarla çek; ama sadece
 *    kesişme oluşturmayan hareketleri kabul et. Çizim açılır, düzleşir.
 * 5. Hâlâ birbirine çok yakın köşe varsa, etrafında kesişme yaratmayan
 *    rastgele yerler dene, en çok boşluk açanı seç.
 *
 * planarCizAdimli() aynı işi yapar; ayrıca her aşamada köşe konumlarını,
 * açıklamayı ve yapılan hesapları bir PlanarAdim kaydına yazar. Arayüz bu
 * kayıtları Y tuşuyla tek tek gösterir.
 */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "planar_cizim.h"

static int    N;
static int  (*G)[MAX_V];          /* asıl graf                 */
static int    T[MAX_V][MAX_V];    /* üçgenlenmiş kopya         */
static float *X, *Y;
static float  R;

/* ---------------- adım kaydı ---------------- */

static PlanarAdimlar *K;            /* NULL: kayıt tutulmuyor          */
static const wchar_t *Etk;          /* köşe isimleri                   */
static int    disK[3] = { -1, -1, -1 };
static int    ekGoster;             /* yardımcı kenarlar gösterilsin mi */

static wchar_t ad(int v) { return Etk ? Etk[v] : (wchar_t)(L'A' + v); }

/* buf'ın sonuna biçimli yazı ekler, taşarsa keser */
static void ekle(wchar_t *buf, int boy, const wchar_t *fmt, ...)
{
    int u = (int)wcslen(buf);
    if (u >= boy - 1) return;
    va_list ap;
    va_start(ap, fmt);
    int k = _vsnwprintf(buf + u, boy - u, fmt, ap);
    va_end(ap);
    if (k < 0 || u + k >= boy) buf[boy - 1] = 0;
}

/* a NULL ise (kayıt yoksa) hiçbir şey hesaplanmaz */
#define yaz(a, ...)     do { if (a) ekle((a)->metin, ADIM_METIN, __VA_ARGS__); } while (0)
#define ozetYaz(a, ...) do { if (a) { (a)->ozet[0] = 0; ekle((a)->ozet, 200, __VA_ARGS__); } } while (0)

static void kayitKonum(PlanarAdim *a)
{
    if (!a) return;
    for (int v = 0; v < N; v++) { a->x[v] = X[v]; a->y[v] = Y[v]; }
    a->kesisim = kesisimSay(N, G, X, Y);
}

static PlanarAdim *adimAc(AdimTuru tur, const wchar_t *baslik)
{
    if (!K) return NULL;
    /* son yer her zaman sonuç adımına ayrılır */
    if (K->sayi >= MAX_ADIM - (tur == ADIM_SONUC ? 0 : 1)) return NULL;

    PlanarAdim *a = &K->adim[K->sayi++];
    a->tur = tur;
    wcsncpy(a->baslik, baslik, 119);
    a->baslik[119] = 0;
    a->ozet[0] = 0;
    a->metin[0] = 0;
    a->yeni[0] = a->yeni[1] = -1;
    for (int i = 0; i < 3; i++) a->dis[i] = disK[i];
    for (int v = 0; v < MAX_V; v++) a->vurgu[v] = 0;
    for (int i = 0; i < MAX_V; i++)
        for (int j = 0; j < MAX_V; j++)
            a->ekKenar[i][j] = (unsigned char)(ekGoster && i < N && j < N && T[i][j] && !G[i][j]);
    kayitKonum(a);
    return a;
}

/* hareketin yönü (ekranda y aşağı doğru artar) */
static const wchar_t *yonAdi(float dx, float dy)
{
    float ax = fabsf(dx), ay = fabsf(dy);
    if (ax < 0.5f && ay < 0.5f) return L"(yerinde)";
    if (ay < 0.4f * ax) return dx < 0 ? L"sola" : L"sağa";
    if (ax < 0.4f * ay) return dy < 0 ? L"yukarı" : L"aşağı";
    if (dy < 0) return dx < 0 ? L"sol-yukarı" : L"sağ-yukarı";
    return dx < 0 ? L"sol-aşağı" : L"sağ-aşağı";
}

/* ---------------- geometri ---------------- */

static float yon(float ax, float ay, float bx, float by, float cx, float cy)
{
    return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
}

/* ab ve cd doğru parçaları birbirini kesiyor mu? (uçlar ortak değilken) */
static int parcalarKesisir(float ax, float ay, float bx, float by,
                           float cx, float cy, float dx, float dy)
{
    float d1 = yon(cx, cy, dx, dy, ax, ay), d2 = yon(cx, cy, dx, dy, bx, by);
    float d3 = yon(ax, ay, bx, by, cx, cy), d4 = yon(ax, ay, bx, by, dx, dy);
    return ((d1 > 0 && d2 < 0) || (d1 < 0 && d2 > 0)) &&
           ((d3 > 0 && d4 < 0) || (d3 < 0 && d4 > 0));
}

/* p noktasının ab doğru parçasına uzaklığı */
static float parcayaUzaklik(float px, float py, float ax, float ay, float bx, float by)
{
    float vx = bx - ax, vy = by - ay, L = vx * vx + vy * vy;
    float t = (L > 0) ? ((px - ax) * vx + (py - ay) * vy) / L : 0;
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    float qx = ax + t * vx - px, qy = ay + t * vy - py;
    return sqrtf(qx * qx + qy * qy);
}

int kesisimSay(int n, int adj[MAX_V][MAX_V], const float x[], const float y[])
{
    int sayi = 0;
    for (int a = 0; a < n; a++)
        for (int b = a + 1; b < n; b++) {
            if (!adj[a][b]) continue;
            for (int c = a; c < n; c++)
                for (int d = c + 1; d < n; d++) {
                    if (!adj[c][d] || (c == a && d <= b)) continue;
                    if (c == a || c == b || d == a || d == b) continue;
                    if (parcalarKesisir(x[a], y[a], x[b], y[b], x[c], y[c], x[d], y[d])) sayi++;
                }
        }
    return sayi;
}

/* asıl grafın bağlı bileşen sayısı (Euler formülü için) */
static int bilesenSay(void)
{
    int gor[MAX_V] = { 0 }, kuyruk[MAX_V], c = 0;
    for (int s = 0; s < N; s++) {
        if (gor[s]) continue;
        c++;
        int bas = 0, son = 0;
        gor[s] = 1; kuyruk[son++] = s;
        while (bas < son) {
            int u = kuyruk[bas++];
            for (int v = 0; v < N; v++)
                if (G[u][v] && !gor[v]) { gor[v] = 1; kuyruk[son++] = v; }
        }
    }
    return c;
}

/* ---------------- 0. başlangıç ---------------- */

static void baslangicAdimi(int E, int k0)
{
    PlanarAdim *a = adimAc(ADIM_BASLANGIC, L"0. Başlangıç durumu");
    if (!a) return;

    yaz(a, L"Graf: V = %d köşe, E = %d kenar\n", N, E);
    yaz(a, L"Mevcut çizimde %d kesişen kenar çifti var.\n\n", k0);
    if (N >= 3) {
        yaz(a, L"Euler sınırı (planar graf, V ≥ 3):\n");
        yaz(a, L"  E ≤ 3V − 6 = 3·%d − 6 = %d\n", N, 3 * N - 6);
        yaz(a, L"  %d ≤ %d  → koşul sağlanıyor\n\n", E, 3 * N - 6);
    }
    yaz(a, L"DMP planarlık testi: graf PLANAR.\n");
    yaz(a, L"→ Kesişmesiz bir çizim kesin VAR; şimdi onu adım\n  adım kuracağız.\n\n");
    if (N < 4) {
        yaz(a, L"V ≤ 3 olduğu için hiçbir iki kenar kesişemez,\nçizim olduğu gibi kalır.\n");
    } else {
        yaz(a, L"İzlenecek yol:\n");
        yaz(a, L"  1. Üçgenleme (yardımcı kenar ekle)\n");
        yaz(a, L"  2. Dış yüzü seç\n");
        yaz(a, L"  3. Dış üçgeni sabitle, iç köşeleri merkeze koy\n");
        yaz(a, L"  4. Tutte yerleşimi (komşuların ortalaması)\n");
        yaz(a, L"  5. Gevşetme (itme / çekme kuvvetleri)\n");
        yaz(a, L"  6. Sıkışık köşeleri aç\n");
        yaz(a, L"  7. Sonuç ve Euler kontrolü\n");
    }
    ozetYaz(a, L"V=%d, E=%d, şu an %d kesişme. E ≤ 3V−6 = %d sağlanıyor, DMP: planar",
            N, E, k0, 3 * N - 6);
}

/* ---------------- 1. üçgenleme ---------------- */

static void ucgenle(void)
{
    int ciftler[MAX_KENAR][2], m = 0, E = 0;
    float uzaklik[MAX_KENAR];

    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++) {
            T[i][j] = G[i][j];
            if (i < j) E += G[i][j];
        }

    /* eklenebilecek kenarlar, kısa olan önce (çizim eskisine benzesin) */
    for (int i = 0; i < N; i++)
        for (int j = i + 1; j < N; j++)
            if (!T[i][j]) {
                ciftler[m][0] = i; ciftler[m][1] = j;
                uzaklik[m] = hypotf(X[i] - X[j], Y[i] - Y[j]);
                m++;
            }
    for (int i = 1; i < m; i++)                       /* eklemeli sıralama */
        for (int j = i; j > 0 && uzaklik[j] < uzaklik[j - 1]; j--) {
            float t = uzaklik[j]; uzaklik[j] = uzaklik[j - 1]; uzaklik[j - 1] = t;
            int a = ciftler[j][0], b = ciftler[j][1];
            ciftler[j][0] = ciftler[j - 1][0]; ciftler[j][1] = ciftler[j - 1][1];
            ciftler[j - 1][0] = a; ciftler[j - 1][1] = b;
        }

    int hedef = 3 * N - 6, eksik = hedef - E;

    PlanarAdim *a = adimAc(ADIM_UCGENLEME, L"1. Üçgenleme – amaç");
    yaz(a, L"Amaç: grafı MAKSİMAL planar yapmak (bütün yüzler\nüçgen olsun).\n\n");
    yaz(a, L"Maksimal planar grafta  E = 3V − 6 = 3·%d − 6 = %d\n", N, hedef);
    yaz(a, L"Şu an E = %d  →  eksik = %d − %d = %d kenar\n\n", E, hedef, E, eksik);
    yaz(a, L"Neden üçgenliyoruz?\n");
    yaz(a, L"• Tutte yöntemi 3-bağlı planar graf ister. Maksimal\n  planar graf (V ≥ 4) her zaman 3-bağlıdır.\n");
    yaz(a, L"• Bütün yüzler üçgen olunca dış yüz de bir üçgendir;\n  onu konveks bir üçgene sabitleyebiliriz.\n");
    yaz(a, L"• Eklenen kenarlar SADECE yerleşim hesabında\n  kullanılır, sonuçta çizilmez (ekranda kesikli yeşil).\n\n");

    if (eksik <= 0) {
        yaz(a, L"E = %d = 3V − 6  →  graf zaten maksimal planar.\n", E);
        yaz(a, L"Kenar eklemeye gerek yok; her yüz zaten üçgen.\n");
        ozetYaz(a, L"E = 3V−6 = %d: graf zaten maksimal planar, kenar eklenmedi", hedef);
        return;
    }

    yaz(a, L"Aday çiftler: komşu olmayan %d köşe çifti.\n", m);
    yaz(a, L"KISA olan önce denenir (yeni çizim eskisine benzesin):\n");
    for (int k = 0; k < m && k < 6; k++)
        yaz(a, L"  %d) %lc-%lc %4.0f px%ls", k + 1, ad(ciftler[k][0]), ad(ciftler[k][1]), uzaklik[k],
            (k % 2 == 1 || k == m - 1) ? L"\n" : L"   ");
    if (m > 6) yaz(a, L"  ... (%d aday daha)\n", m - 6);
    yaz(a, L"\nHer aday eklenir ve DMP testi yapılır:\n");
    yaz(a, L"  planar kalırsa TUTULUR, bozulursa GERİ ALINIR.\n");
    ozetYaz(a, L"Hedef 3V−6 = %d kenar, şu an %d, eksik %d; %d aday çift kısadan uzuna denenecek",
            hedef, E, eksik, m);

    /* çok kenar eklenecekse adımlar gruplanır (en fazla ~8 adım) */
    int grup = (eksik + 7) / 8, eklenen = 0, topRed = 0, bolumRed = 0, bolumEk = 0;
    int sonA = -1, sonB = -1;
    static wchar_t liste[ADIM_METIN];
    liste[0] = 0;

    for (int k = 0; k < m && E < hedef; k++) {
        int u = ciftler[k][0], w = ciftler[k][1];
        int kabul;
        T[u][w] = T[w][u] = 1;
        if (hizliPlanarMi(N, T)) { E++; kabul = 1; }
        else { T[u][w] = T[w][u] = 0; kabul = 0; }

        if (!K) continue;
        if (kabul) {
            eklenen++; bolumEk++; sonA = u; sonB = w;
            ekle(liste, ADIM_METIN, L"  + %lc-%lc (%.0f px): planar kaldı → EKLENDİ (E=%d)\n",
                 ad(u), ad(w), uzaklik[k], E);
        } else {
            topRed++; bolumRed++;
            ekle(liste, ADIM_METIN, L"  − %lc-%lc (%.0f px): planarlık bozuldu → geri alındı\n",
                 ad(u), ad(w), uzaklik[k]);
        }
        if (kabul && (eklenen % grup == 0 || E == hedef)) {
            wchar_t bas[120];
            _snwprintf(bas, 120, L"1. Üçgenleme – E = %d / %d", E, hedef);
            bas[119] = 0;
            PlanarAdim *s = adimAc(ADIM_UCGENLEME, bas);
            if (s) {
                s->yeni[0] = sonA; s->yeni[1] = sonB;
                s->vurgu[sonA] = s->vurgu[sonB] = 1;
                yaz(s, L"Bu adımda denenen adaylar:\n%ls\n", liste);
                yaz(s, L"Bu adım: %d eklendi, %d reddedildi.\n", bolumEk, bolumRed);
                yaz(s, L"Kenar sayısı: %d / %d  (toplam eklenen %d, reddedilen %d)\n\n",
                    E, hedef, eklenen, topRed);
                if (E == hedef) {
                    yaz(s, L"E = 3V − 6 = %d oldu → üçgenleme TAMAM.\n", hedef);
                    yaz(s, L"Artık bütün yüzler üçgen ve graf 3-bağlı.\n");
                } else {
                    yaz(s, L"Daha %d kenar eklenecek.\n", hedef - E);
                }
                ozetYaz(s, L"%lc-%lc eklendi (planar kaldı). E = %d/%d%ls",
                        ad(sonA), ad(sonB), E, hedef,
                        bolumRed ? L", bazı adaylar planarlığı bozduğu için reddedildi" : L"");
            }
            liste[0] = 0; bolumEk = bolumRed = 0;
        }
    }
}

/* ---------------- 2. dış yüz ---------------- */

/* a, b, c çıkarılınca kalan köşeler hâlâ birbirine bağlı mı? */
static int bolmuyor(int a, int b, int c)
{
    int gor[MAX_V] = { 0 }, kuyruk[MAX_V], bas = 0, son = 0, s = -1, kalan = 0;
    gor[a] = gor[b] = gor[c] = 1;
    for (int v = 0; v < N; v++) if (!gor[v]) { kalan++; if (s < 0) s = v; }
    if (s < 0) return 1;
    gor[s] = 1; kuyruk[son++] = s;
    while (bas < son) {
        int u = kuyruk[bas++];
        for (int v = 0; v < N; v++)
            if (T[u][v] && !gor[v]) { gor[v] = 1; kuyruk[son++] = v; }
    }
    return son == kalan;
}

typedef struct { int a, b, c, puan, yuz; } Ucgen;

static void disYuzSec(int dis[3])
{
    static Ucgen liste[400];
    int ls = 0, toplam = 0, yuzSay = 0, enIyi = -1;
    int der[MAX_V];

    for (int v = 0; v < N; v++) {
        der[v] = 0;
        for (int k = 0; k < N; k++) der[v] += T[v][k];
    }

    for (int a = 0; a < N; a++)
        for (int b = a + 1; b < N; b++) {
            if (!T[a][b]) continue;
            for (int c = b + 1; c < N; c++) {
                if (!T[a][c] || !T[b][c]) continue;
                int yuz  = bolmuyor(a, b, c);
                int puan = der[a] + der[b] + der[c];   /* derecesi büyük üçgen: çizim dengeli olur */
                toplam++;
                if (yuz) yuzSay++;
                if (yuz && puan > enIyi) { enIyi = puan; dis[0] = a; dis[1] = b; dis[2] = c; }
                if (K && ls < 400) { Ucgen u = { a, b, c, puan, yuz }; liste[ls++] = u; }
            }
        }
    for (int i = 0; i < 3; i++) disK[i] = dis[i];
    if (!K) return;

    /* gösterim için: önce yüzler (puana göre), sonra ayıranlar */
    for (int i = 1; i < ls; i++)
        for (int j = i; j > 0; j--) {
            Ucgen *p = &liste[j - 1], *q = &liste[j];
            int once = (q->yuz > p->yuz) || (q->yuz == p->yuz && q->puan > p->puan);
            if (!once) break;
            Ucgen t = *p; *p = *q; *q = t;
        }

    PlanarAdim *s = adimAc(ADIM_DISYUZ, L"2. Dış yüzün seçimi");
    if (!s) return;
    for (int i = 0; i < 3; i++) s->vurgu[dis[i]] = 1;

    yaz(s, L"Üçgenlenmiş grafta %d üçgen var: %d YÜZ, %d AYIRAN.\n\n",
        toplam, yuzSay, toplam - yuzSay);
    yaz(s, L"Kural: 3 köşesi silinince kalan graf BAĞLI kalıyorsa\n");
    yaz(s, L"üçgen bir yüzdür. Ayıran üçgenin içinde de dışında da\n");
    yaz(s, L"köşe kalır → dış yüz OLAMAZ.\n\n");
    yaz(s, L" Üçgen   Dereceler  Puan*  Silince  Durum\n");
    for (int i = 0; i < ls && i < 8; i++) {
        Ucgen *u = &liste[i];
        int secildi = u->a == dis[0] && u->b == dis[1] && u->c == dis[2];
        wchar_t dr[24];
        _snwprintf(dr, 24, L"%d+%d+%d", der[u->a], der[u->b], der[u->c]);
        dr[23] = 0;
        yaz(s, L" %lc-%lc-%lc   %-10ls %4d   %-7ls  %ls\n",
            ad(u->a), ad(u->b), ad(u->c), dr, u->puan,
            u->yuz ? L"bağlı" : L"kopuk",
            secildi ? L"<< SEÇİLDİ" : (u->yuz ? L"aday yüz" : L"ayıran"));
    }
    if (toplam > 8) yaz(s, L"  ... %d üçgen daha\n", toplam - 8);
    yaz(s, L"  * Puan = üç köşenin derece toplamı\n");

    yaz(s, L"\nSeçilen dış yüz: %lc-%lc-%lc  (puan %d)\n", ad(dis[0]), ad(dis[1]), ad(dis[2]), enIyi);
    /* puanı daha yüksek ama ayıran üçgenler neden elendi */
    for (int i = 0, m = 0; i < ls && m < 2; i++)
        if (!liste[i].yuz && liste[i].puan > enIyi) {
            yaz(s, L"%lc-%lc-%lc puanı %d ama AYIRAN → yüz değil, elendi.\n",
                ad(liste[i].a), ad(liste[i].b), ad(liste[i].c), liste[i].puan);
            m++;
        }
    yaz(s, L"\nNeden en büyük puan? Çok komşulu köşeler dışta olunca\n");
    yaz(s, L"iç köşeler dengeli dağılır, ince uzun üçgen azalır.\n");
    yaz(s, L"(Eşit puanda harf sırasında ilk gelen seçilir.)\n");
    ozetYaz(s, L"%d üçgen, %d yüz. Dış yüz = %lc-%lc-%lc (derece toplamı %d en büyük, silinince graf bağlı)",
            toplam, yuzSay, ad(dis[0]), ad(dis[1]), ad(dis[2]), enIyi);
}

/* ---------------- 3. Tutte yerleşimi ---------------- */

static int tutteKaydet(int tur)
{
    return tur == 0 || tur == 1 || tur == 2 || tur == 4 || tur == 9 || tur == 19 || tur == 49;
}

static void tutte(const int dis[3], float xmin, float ymin, float xmax, float ymax)
{
    int disMi[MAX_V] = { 0 };
    float cx = (xmin + xmax) / 2, cy = (ymin + ymax) / 2;

    X[dis[0]] = cx;   Y[dis[0]] = ymin;
    X[dis[1]] = xmin; Y[dis[1]] = ymax;
    X[dis[2]] = xmax; Y[dis[2]] = ymax;
    for (int i = 0; i < 3; i++) disMi[dis[i]] = 1;
    for (int v = 0; v < N; v++) if (!disMi[v]) { X[v] = cx; Y[v] = cy; }

    PlanarAdim *a = adimAc(ADIM_YERLESTIR, L"3. Dış üçgeni sabitle, iç köşeleri merkeze koy");
    if (a) {
        for (int i = 0; i < 3; i++) a->vurgu[dis[i]] = 1;
        yaz(a, L"Dış yüzün 3 köşesi büyük bir üçgene SABİTLENİR:\n");
        yaz(a, L"  %lc → üst orta  (cx, ymin)   = (%.0f, %.0f)\n", ad(dis[0]), cx, ymin);
        yaz(a, L"  %lc → sol alt   (xmin, ymax) = (%.0f, %.0f)\n", ad(dis[1]), xmin, ymax);
        yaz(a, L"  %lc → sağ alt   (xmax, ymax) = (%.0f, %.0f)\n", ad(dis[2]), xmax, ymax);
        yaz(a, L"  cx = (xmin + xmax)/2 = (%.0f + %.0f)/2 = %.0f\n", xmin, xmax, cx);
        yaz(a, L"  cy = (ymin + ymax)/2 = (%.0f + %.0f)/2 = %.0f\n\n", ymin, ymax, cy);
        yaz(a, L"Neden böyle?\n");
        yaz(a, L"• Dış üçgen bütün çizim alanını kaplar; iç köşelere\n  en geniş yer kalır.\n");
        yaz(a, L"• Alan yatay bir dikdörtgen: tabanı alt kenara yayıp\n");
        yaz(a, L"  tepeyi üst ortaya koymak alana sığan en büyük,\n");
        yaz(a, L"  dengeli (ikizkenar) üçgeni verir. Bu yüzden ilk\n");
        yaz(a, L"  köşe (%lc) YUKARI alınır.\n", ad(dis[0]));
        yaz(a, L"• Üçgen KONVEKS: içerideki her köşe komşularının\n");
        yaz(a, L"  ortalamasına gidince de üçgenin içinde kalır.\n\n");
        yaz(a, L"İç köşeler başlangıçta merkeze (%.0f, %.0f) konur:\n  ", cx, cy);
        for (int v = 0, k = 0; v < N; v++)
            if (!disMi[v]) yaz(a, k++ ? L", %lc" : L"%lc", ad(v));
        yaz(a, L"\n  (şimdilik üst üste; Tutte adımında açılacaklar)\n");
        ozetYaz(a, L"%lc üst ortaya (%.0f,%.0f), %lc sol alta (%.0f,%.0f), %lc sağ alta (%.0f,%.0f); iç köşeler merkeze (%.0f,%.0f)",
                ad(dis[0]), cx, ymin, ad(dis[1]), xmin, ymax, ad(dis[2]), xmax, ymax, cx, cy);
    }

    int sonTur = 100;
    float sonDegisim = 0;
    for (int tur = 0; tur < 100; tur++) {
        PlanarAdim *s = NULL;
        if (K && tutteKaydet(tur)) {
            wchar_t bas[120];
            _snwprintf(bas, 120, L"4. Tutte yerleşimi – tur %d", tur + 1);
            bas[119] = 0;
            s = adimAc(ADIM_TUTTE, bas);
        }
        if (s && tur == 0) {
            yaz(s, L"Her İÇ köşe, komşularının (üçgenlenmiş grafta)\nağırlık merkezine taşınır:\n");
            yaz(s, L"  x_v = (1/deg v)·Σ x_w ,  y_v = (1/deg v)·Σ y_w\n");
            yaz(s, L"Dış köşeler sabit. Bu turda hesaplanan yeni konum\n");
            yaz(s, L"hemen kullanılır (Gauss–Seidel).\n\n");
        }

        float enBuyuk = 0;
        int enV = -1, detay = 0, kisa = 0, kalan = 0;
        for (int v = 0; v < N; v++) {
            if (disMi[v]) continue;
            float sx = 0, sy = 0;
            int d = 0;
            for (int w = 0; w < N; w++)
                if (T[v][w]) { sx += X[w]; sy += Y[w]; d++; }

            if (s) {
                float nx = sx / d, ny = sy / d;
                float kay = hypotf(nx - X[v], ny - Y[v]);
                if (detay < (tur == 0 ? 3 : 4)) {
                    wchar_t kom[80] = L"", xs[160] = L"", ys[160] = L"";
                    for (int w = 0, i = 0; w < N; w++) {
                        if (!T[v][w]) continue;
                        ekle(kom, 80, i ? L",%lc" : L"%lc", ad(w));
                        if (d <= 6) {
                            ekle(xs, 160, i ? L"+%.0f" : L"%.0f", X[w]);
                            ekle(ys, 160, i ? L"+%.0f" : L"%.0f", Y[w]);
                        }
                        i++;
                    }
                    if (d > 6) {
                        _snwprintf(xs, 160, L"Σx=%.0f", sx);
                        _snwprintf(ys, 160, L"Σy=%.0f", sy);
                    }
                    yaz(s, L"%lc ← ort(%ls)  [deg %d]\n", ad(v), kom, d);
                    yaz(s, L"  x = (%ls)/%d = %.1f\n", xs, d, nx);
                    yaz(s, L"  y = (%ls)/%d = %.1f\n", ys, d, ny);
                    yaz(s, L"  (%.0f,%.0f) → (%.0f,%.0f): %.0f px %ls\n",
                        X[v], Y[v], nx, ny, kay, yonAdi(nx - X[v], ny - Y[v]));
                    s->vurgu[v] = 1;
                    detay++;
                } else if (kisa < 6) {
                    yaz(s, L"%lc: (%.0f,%.0f) → (%.0f,%.0f)  %.0f px %ls\n",
                        ad(v), X[v], Y[v], nx, ny, kay, yonAdi(nx - X[v], ny - Y[v]));
                    kisa++;
                } else {
                    kalan++;
                }
            }

            sx /= d; sy /= d;
            float h = fabsf(sx - X[v]) + fabsf(sy - Y[v]);
            if (h > enBuyuk) { enBuyuk = h; enV = v; }
            X[v] = sx; Y[v] = sy;
        }

        if (s) {
            kayitKonum(s);
            if (kalan) yaz(s, L"... ve %d köşe daha aynı şekilde\n", kalan);
            yaz(s, L"\nEn büyük değişim |Δx|+|Δy| = %.3f px (%lc)\n", enBuyuk, enV >= 0 ? ad(enV) : L'-');
            yaz(s, L"Durma koşulu: değişim < 0.001 px\n");
            yaz(s, L"Gerçek kenarlarda kesişme: %d%ls\n", s->kesisim,
                s->kesisim ? L"  (ara durum, yakınsayınca 0 olur)" : L"");
            ozetYaz(s, L"Tur %d: her iç köşe komşularının ortalamasına taşındı. En büyük değişim %.3f px, kesişme %d",
                    tur + 1, enBuyuk, s->kesisim);
        }
        sonDegisim = enBuyuk;
        if (enBuyuk < 0.001f) { sonTur = tur + 1; break; }
    }

    PlanarAdim *f = adimAc(ADIM_TUTTE, L"4. Tutte yerleşimi – yakınsadı");
    if (f) {
        if (sonTur < 100)
            yaz(f, L"Tur %d'de en büyük değişim %.4f < 0.001\n→ köşeler yerine oturdu, döngü durdu.\n\n", sonTur, sonDegisim);
        else
            yaz(f, L"100 tur doldu (son değişim %.4f px), döngü durdu.\n\n", sonDegisim);
        yaz(f, L"İç köşelerin son konumları:\n");
        for (int v = 0, k = 0; v < N; v++)
            if (!disMi[v]) {
                yaz(f, L"  %lc (%3.0f, %3.0f)%ls", ad(v), X[v], Y[v], (++k % 3 == 0) ? L"\n" : L"");
                if (k == 18) { yaz(f, L"  ...\n"); break; }
            }
        yaz(f, L"\n\nTutte teoremi (1963): 3-bağlı planar bir grafın bir\n");
        yaz(f, L"yüzü konveks çokgene sabitlenir ve diğer her köşe\n");
        yaz(f, L"komşularının ağırlık merkezine konursa çizim\n");
        yaz(f, L"KESİŞMESİZDİR ve bütün yüzler konvekstir.\n\n");
        yaz(f, L"Gerçek kenarlarda kesişme: %d\n\n", f->kesisim);
        yaz(f, L"Kalan sorun: köşeler bazen bir köşeye yığılır, bazı\n");
        yaz(f, L"yüzler çok küçük kalır → gevşetme ile açılacak.\n");
        ozetYaz(f, L"Tutte yakınsadı (%d tur). Teorem gereği kesişmesiz: şu an %d kesişme",
                sonTur, f->kesisim);
    }
}

/* ---------------- 4. kesişme yaratmadan gevşetme ---------------- */

/* v'nin kenarları başka bir kenarı kesiyor mu? */
static int vKesisiyor(int v)
{
    for (int w = 0; w < N; w++) {
        if (!G[v][w]) continue;
        for (int c = 0; c < N; c++)
            for (int d = c + 1; d < N; d++) {
                if (!G[c][d] || c == v || d == v || c == w || d == w) continue;
                if (parcalarKesisir(X[v], Y[v], X[w], Y[w], X[c], Y[c], X[d], Y[d])) return 1;
            }
    }
    return 0;
}

/* v'nin çevresindeki boşluk: 1'den küçükse köşe başka bir köşeye ya da
   kenara fazla yakın (kenar köşenin üstünden geçiyor gibi görünür) */
static float aciklik(int v)
{
    float m = 1e9f, kk = 2 * R + 30, kn = R + 22;
    for (int u = 0; u < N; u++) {
        if (u == v) continue;
        float d = hypotf(X[u] - X[v], Y[u] - Y[v]) / kk;
        if (d < m) m = d;
    }
    for (int c = 0; c < N; c++)
        for (int d = c + 1; d < N; d++) {
            if (!G[c][d]) continue;
            if (c != v && d != v) {                   /* v'ye yakın geçen kenar */
                float u = parcayaUzaklik(X[v], Y[v], X[c], Y[c], X[d], Y[d]) / kn;
                if (u < m) m = u;
            } else {                                  /* v'nin kenarına yakın köşe */
                int w = (c == v) ? d : c;
                for (int k = 0; k < N; k++) {
                    if (k == v || k == w) continue;
                    float u = parcayaUzaklik(X[k], Y[k], X[v], Y[v], X[w], Y[w]) / kn;
                    if (u < m) m = u;
                }
            }
        }
    return m;
}

static float ortKenar(void)
{
    float t = 0;
    int m = 0;
    for (int i = 0; i < N; i++)
        for (int j = i + 1; j < N; j++)
            if (G[i][j]) { t += hypotf(X[i] - X[j], Y[i] - Y[j]); m++; }
    return m ? t / m : 0;
}

/* gevşetmenin ilk adımı: formüller ve bir köşe için örnek hesap */
static void gevsetGiris(float k, float alan, float xmin, float ymin, float xmax, float ymax)
{
    PlanarAdim *a = adimAc(ADIM_GEVSET, L"5. Gevşetme – kuvvetler");
    if (!a) return;

    yaz(a, L"Tutte çizimi doğru ama sıkışık olabilir. Artık sadece\n");
    yaz(a, L"GERÇEK kenarlar kullanılır (yardımcılar bırakıldı).\n\n");
    yaz(a, L"İdeal kenar uzunluğu:\n");
    yaz(a, L"  k = 0.75·√(alan/V) = 0.75·√(%.0f·%.0f/%d) = %.1f px\n",
        xmax - xmin, ymax - ymin, N, k);
    yaz(a, L"İtme  (her köşe çifti) : F = k²/d\n");
    yaz(a, L"Çekme (kenar uçları)   : F = d²/k\n");
    yaz(a, L"Sıcaklık: t = (k/2)·(1 − tur/400) + 1  → adım sınırı\n\n");

    /* örnek köşe: ilk iç köşe */
    int v = -1;
    for (int i = 0; i < N && v < 0; i++)
        if (i != disK[0] && i != disK[1] && i != disK[2]) v = i;
    if (v < 0) v = 0;
    a->vurgu[v] = 1;

    yaz(a, L"Örnek: %lc köşesi (%.0f, %.0f)\n", ad(v), X[v], Y[v]);
    float fx = 0, fy = 0;
    int satir = 0;
    for (int u = 0; u < N; u++) {
        if (u == v) continue;
        float dx = X[v] - X[u], dy = Y[v] - Y[u];
        float d = sqrtf(dx * dx + dy * dy) + 0.01f;
        float itme = k * k / d, cekme = G[u][v] ? d * d / k : 0;
        fx += dx / d * itme; fy += dy / d * itme;
        if (G[u][v]) { fx -= dx / d * cekme; fy -= dy / d * cekme; }
        if (satir < 8) {
            if (G[u][v]) yaz(a, L"  %lc: d=%5.1f  itme=%6.1f  çekme=%6.1f\n", ad(u), d, itme, cekme);
            else         yaz(a, L"  %lc: d=%5.1f  itme=%6.1f  (kenar yok)\n", ad(u), d, itme);
        }
        satir++;
    }
    if (satir > 8) yaz(a, L"  ... %d köşe daha\n", satir - 8);
    float f = sqrtf(fx * fx + fy * fy), t0 = k * 0.5f + 1.0f;
    float adim = f < t0 ? f : t0;
    yaz(a, L"  Net kuvvet = (%.1f, %.1f), |F| = %.1f  → %ls\n", fx, fy, f, yonAdi(fx, fy));
    yaz(a, L"  Adım = min(|F|, t=%.1f) = %.1f px\n\n", t0, adim);

    yaz(a, L"Hareket KABUL koşulları:\n");
    yaz(a, L"  1) yeni konumda hiçbir kenar kesişmiyor\n");
    yaz(a, L"  2) köşenin açıklığı azalmıyor\n");
    yaz(a, L"Değilse adım yarıya indirilir, tekrar denenir.\n");
    yaz(a, L"→ Kesişme sayısı hiçbir zaman artmaz.\n");
    (void)alan;
    ozetYaz(a, L"k = %.1f px. İtme k²/d, çekme d²/k; sadece kesişme yaratmayan hareketler kabul edilir", k);
}

static void gevset(float xmin, float ymin, float xmax, float ymax)
{
    float alan = (xmax - xmin) * (ymax - ymin);
    float k = 0.75f * sqrtf(alan / (N > 0 ? N : 1));   /* ideal kenar uzunluğu */
    int TUR = 400;

    /* kayıt için */
    int kabul = 0, redKes = 0, redAcik = 0, bolumBas = 0;
    float bx[MAX_V], by[MAX_V];

    ekGoster = 0;                                       /* yardımcı kenarlar artık yok */
    gevsetGiris(k, alan, xmin, ymin, xmax, ymax);
    for (int v = 0; v < N; v++) { bx[v] = X[v]; by[v] = Y[v]; }

    for (int tur = 0; tur < TUR; tur++) {
        float sicaklik = k * 0.5f * (1.0f - (float)tur / TUR) + 1.0f;
        for (int v = 0; v < N; v++) {
            float fx = 0, fy = 0;
            for (int u = 0; u < N; u++) {
                if (u == v) continue;
                float dx = X[v] - X[u], dy = Y[v] - Y[u];
                float d = sqrtf(dx * dx + dy * dy) + 0.01f;
                float itme = k * k / d;                       /* herkes birbirini iter */
                fx += dx / d * itme; fy += dy / d * itme;
                if (G[u][v]) {                                /* kenarlar çeker */
                    float cekme = d * d / k;
                    fx -= dx / d * cekme; fy -= dy / d * cekme;
                }
            }
            float f = sqrtf(fx * fx + fy * fy);
            if (f < 1e-6f) continue;

            float eskiX = X[v], eskiY = Y[v], eskiAciklik = aciklik(v);
            float esik = eskiAciklik < 1 ? eskiAciklik : 1;
            for (float adim = (f < sicaklik ? f : sicaklik); adim > 0.5f; adim /= 2) {
                X[v] = eskiX + fx / f * adim;
                Y[v] = eskiY + fy / f * adim;
                if (X[v] < xmin) X[v] = xmin;
                if (X[v] > xmax) X[v] = xmax;
                if (Y[v] < ymin) Y[v] = ymin;
                if (Y[v] > ymax) Y[v] = ymax;
                int kes = vKesisiyor(v);
                if (!kes && aciklik(v) >= esik) { kabul++; break; }   /* kabul */
                if (kes) redKes++; else redAcik++;
                X[v] = eskiX; Y[v] = eskiY;                           /* geri al */
            }
        }

        if (K && (tur == 49 || tur == 149 || tur == TUR - 1)) {
            wchar_t bas[120];
            _snwprintf(bas, 120, L"5. Gevşetme – tur %d–%d", bolumBas + 1, tur + 1);
            bas[119] = 0;
            PlanarAdim *s = adimAc(ADIM_GEVSET, bas);
            if (s) {
                float t1 = k * 0.5f * (1.0f - (float)bolumBas / TUR) + 1.0f;
                float t2 = sicaklik;
                yaz(s, L"Turlar %d–%d,  sıcaklık %.1f → %.1f px\n\n", bolumBas + 1, tur + 1, t1, t2);
                yaz(s, L"Kabul edilen hareket : %d\n", kabul);
                yaz(s, L"Reddedilen deneme    : %d (kesişme yaratıyordu)\n", redKes);
                yaz(s, L"                       %d (köşe/kenara fazla yakın)\n\n", redAcik);
                yaz(s, L"Köşelerin bu bölümdeki toplam hareketi:\n");
                int sat = 0;
                for (int v = 0; v < N; v++) {
                    float mx = X[v] - bx[v], my = Y[v] - by[v];
                    if (sat < 14) {
                        yaz(s, L"  %lc: (%3.0f,%3.0f) → (%3.0f,%3.0f) %4.0f px %ls\n", ad(v),
                            bx[v], by[v], X[v], Y[v], hypotf(mx, my), yonAdi(mx, my));
                        if (hypotf(mx, my) > 3) s->vurgu[v] = 1;
                    }
                    sat++;
                }
                if (sat > 14) yaz(s, L"  ... %d köşe daha\n", sat - 14);
                float ort = ortKenar();
                yaz(s, L"\nOrtalama kenar uzunluğu: %.1f px (ideal k = %.1f)\n", ort, k);
                yaz(s, L"Gerçek kenarlarda kesişme: %d\n", s->kesisim);
                if (tur == TUR - 1) {
                    yaz(s, L"\nSıcaklık ≈ 1 px'e indi: köşeler artık neredeyse\n");
                    yaz(s, L"kıpırdamıyor → gevşetme bitti.\n");
                }
                ozetYaz(s, L"Tur %d–%d: %d hareket kabul, %d red (kesişme), ort. kenar %.0f px, kesişme %d",
                        bolumBas + 1, tur + 1, kabul, redKes, ort, s->kesisim);
            }
            kabul = redKes = redAcik = 0;
            bolumBas = tur + 1;
            for (int v = 0; v < N; v++) { bx[v] = X[v]; by[v] = Y[v]; }
        }
    }
}

/* sıkışık köşeler için etrafta rastgele yerler dene; kesişme yaratmayan
   ve köşeye en çok boşluk açanı seç */
static unsigned rastgele = 12345;
static float rastgele01(void)
{
    rastgele = rastgele * 1103515245u + 12345u;
    return (float)((rastgele >> 8) & 0xFFFF) / 65536.0f;
}

static void sikisiklariAc(float xmin, float ymin, float xmax, float ymax)
{
    float k = 0.75f * sqrtf((xmax - xmin) * (ymax - ymin) / N);
    float ilkA[MAX_V], ilkX[MAX_V], ilkY[MAX_V];
    int   sikisikSay = 0, turSay = 0;
    PlanarAdim *a = NULL;

    if (K) {
        for (int v = 0; v < N; v++) {
            ilkA[v] = aciklik(v); ilkX[v] = X[v]; ilkY[v] = Y[v];
            if (ilkA[v] < 1) sikisikSay++;
        }
        a = adimAc(ADIM_SIKISIK, L"6. Sıkışık köşeler – tespit");
        yaz(a, L"Açıklık(v) = min( en yakın köşe uzaklığı / (2R+30),\n");
        yaz(a, L"                  en yakın kenar uzaklığı / (R+22) )\n");
        yaz(a, L"R = %.0f  →  köşe-köşe ≥ %.0f px, köşe-kenar ≥ %.0f px\n", R, 2 * R + 30, R + 22);
        yaz(a, L"Açıklık < 1: köşe başka bir köşeye ya da kenara çok\n");
        yaz(a, L"yakın (kenar köşenin üstünden geçiyor gibi görünür).\n\n");
        yaz(a, L"Her köşenin açıklığı:\n");
        for (int v = 0, sat = 0; v < N; v++) {
            if (sat < 16 || ilkA[v] < 1) {
                yaz(a, L"  %lc: %.2f  %ls\n", ad(v), ilkA[v], ilkA[v] < 1 ? L"← SIKIŞIK" : L"tamam");
                if (ilkA[v] < 1 && a) a->vurgu[v] = 1;
                sat++;
            }
        }
        if (sikisikSay == 0) {
            yaz(a, L"\nHiçbir köşe sıkışık değil → bu adım atlanır.\n");
            ozetYaz(a, L"Bütün köşelerin açıklığı ≥ 1, sıkışık köşe yok");
        } else {
            yaz(a, L"\n%d sıkışık köşe var. Yöntem: köşenin çevresinde\n", sikisikSay);
            yaz(a, L"r ≤ k/2 = %.0f px içinde 24 rastgele nokta denenir;\n", k * 0.5f);
            yaz(a, L"kesişme yaratmayan ve açıklığı en çok artıran seçilir.\n");
            ozetYaz(a, L"%d köşenin açıklığı < 1 (fazla yakın), çevrelerinde boş yer aranacak", sikisikSay);
        }
    }

    for (int tur = 0; tur < 300; tur++) {
        int sikisikVar = 0;
        for (int v = 0; v < N; v++) {
            float enIyi = aciklik(v);
            if (enIyi >= 1) continue;
            sikisikVar = 1;
            float eskiX = X[v], eskiY = Y[v], iyiX = eskiX, iyiY = eskiY;
            for (int deneme = 0; deneme < 24; deneme++) {
                float r = k * 0.5f * rastgele01(), aci = 6.2831853f * rastgele01();
                X[v] = eskiX + r * cosf(aci);
                Y[v] = eskiY + r * sinf(aci);
                if (X[v] < xmin || X[v] > xmax || Y[v] < ymin || Y[v] > ymax) continue;
                if (vKesisiyor(v)) continue;
                float a2 = aciklik(v);
                if (a2 > enIyi) { enIyi = a2; iyiX = X[v]; iyiY = Y[v]; }
            }
            X[v] = iyiX; Y[v] = iyiY;
        }
        turSay = tur + 1;
        if (!sikisikVar) break;
    }

    if (K && sikisikSay > 0) {
        PlanarAdim *s = adimAc(ADIM_SIKISIK, L"6. Sıkışık köşeler – açıldı");
        if (s) {
            int hala = 0;
            yaz(s, L"%d tur sonra:\n\n", turSay);
            for (int v = 0; v < N; v++) {
                if (ilkA[v] >= 1) continue;
                float yeni = aciklik(v);
                if (yeni < 1) hala++;
                s->vurgu[v] = 1;
                yaz(s, L"  %lc: (%3.0f,%3.0f) → (%3.0f,%3.0f)\n", ad(v), ilkX[v], ilkY[v], X[v], Y[v]);
                yaz(s, L"     açıklık %.2f → %.2f  %ls\n", ilkA[v], yeni, yeni >= 1 ? L"tamam" : L"(daha iyisi yok)");
            }
            yaz(s, L"\nGerçek kenarlarda kesişme: %d\n", s->kesisim);
            ozetYaz(s, L"%d sıkışık köşe taşındı, %d tanesi hâlâ dar; kesişme %d",
                    sikisikSay, hala, s->kesisim);
        }
    }
}

/* ---------------- 7. sonuç ---------------- */

static void sonucAdimi(int k0, int E)
{
    ekGoster = 0;
    disK[0] = disK[1] = disK[2] = -1;
    PlanarAdim *a = adimAc(ADIM_SONUC, L"7. Sonuç");
    if (!a) return;

    int C = bilesenSay(), F = E - N + 1 + C;
    yaz(a, L"Eski çizim: %d kesişme  →  yeni çizim: %d kesişme\n\n", k0, a->kesisim);
    if (C == 1) {
        yaz(a, L"Euler formülü (bağlı planar graf):\n");
        yaz(a, L"  V − E + F = 2\n");
        yaz(a, L"  F = E − V + 2 = %d − %d + 2 = %d yüz (dış yüz dahil)\n\n", E, N, F);
    } else {
        yaz(a, L"Euler formülü (%d bileşenli graf):\n", C);
        yaz(a, L"  V − E + F = 1 + C\n");
        yaz(a, L"  F = E − V + 1 + C = %d − %d + 1 + %d = %d yüz\n\n", E, N, C, F);
    }
    yaz(a, L"Yardımcı (üçgenleme) kenarları çizimden kaldırıldı;\n");
    yaz(a, L"ekranda sadece grafın kendi kenarları var.\n\n");
    yaz(a, L"Son koordinatlar:\n");
    for (int v = 0; v < N; v++)
        yaz(a, L"  %lc (%3.0f, %3.0f)%ls", ad(v), X[v], Y[v], (v % 3 == 2 || v == N - 1) ? L"\n" : L"");
    ozetYaz(a, L"Önce %d kesişme, şimdi %d. Euler: F = E − V + %d = %d yüz", k0, a->kesisim, 1 + C, F);
}

/* ---------------- dışa açık fonksiyonlar ---------------- */

int planarCizAdimli(int n, int adj[MAX_V][MAX_V], float x[], float y[],
                    float xmin, float ymin, float xmax, float ymax, float r,
                    const wchar_t etiket[], PlanarAdimlar *kayit)
{
    int dis[3] = { 0, 1, 2 };

    if (kayit) kayit->sayi = 0;
    if (!hizliPlanarMi(n, adj)) return 0;

    N = n; G = adj; X = x; Y = y; R = r;
    K = kayit; Etk = etiket; ekGoster = 1;
    disK[0] = disK[1] = disK[2] = -1;
    rastgele = 12345;                        /* aynı graf hep aynı çizilsin */

    int E = 0;
    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++) {
            T[i][j] = G[i][j];
            if (i < j) E += G[i][j];
        }
    int k0 = kesisimSay(N, G, X, Y);
    baslangicAdimi(E, k0);

    if (n >= 4) {                            /* 3 köşede kesişme olamaz */
        ucgenle();
        disYuzSec(dis);
        tutte(dis, xmin, ymin, xmax, ymax);
        gevset(xmin, ymin, xmax, ymax);
        sikisiklariAc(xmin, ymin, xmax, ymax);
    }
    sonucAdimi(k0, E);

    K = NULL; Etk = NULL;
    return 1;
}

int planarCiz(int n, int adj[MAX_V][MAX_V], float x[], float y[],
              float xmin, float ymin, float xmax, float ymax, float r)
{
    return planarCizAdimli(n, adj, x, y, xmin, ymin, xmax, ymax, r, NULL, NULL);
}
