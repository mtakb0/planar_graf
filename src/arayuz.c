#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define _CRT_SECURE_NO_WARNINGS

#include <windows.h>
#include <windowsx.h>
#include <stdio.h>
#include <math.h>
#include <wchar.h>
#include <string.h>
#include <stdarg.h>
#include "planarlik_kontrol.h"        /* MAX_V burada tanımlı */
#include "planar_cizim.h"

#define WIN_W    1280
#define WIN_H    720
#define PANEL_X  780
#define TERM_Y   590                  /* terminalin başladığı yer */
#define TERM_SATIR 6
#define RADIUS   18
#define DOSYA    "graf.txt"

typedef struct { float x, y; } Vec2;

/* ---------------- graf verisi ---------------- */
static int     n = 0;                 /* köşe sayısı           */
static Vec2    pos[MAX_V];            /* köşe konumları        */
static wchar_t label[MAX_V];          /* köşe isimleri (A..Z)  */
static int     adj[MAX_V][MAX_V];     /* komşuluk matrisi      */

/* ---------------- arayüz durumu ---------------- */
static HWND    g_hwnd;
static int     selected  = -1;
static int     dragging  = -1;
static int     dragMoved = 0;
static Vec2    pressPos;
static Vec2    mouse;
static wchar_t msg[160] = L"";

static wchar_t term[TERM_SATIR][200];  /* terminal satırları    */
static COLORREF termRenk[TERM_SATIR];
static int     termN = 0;

static PlanarRapor rapor;               /* son planarlık kontrolünün sonucu */
static int     raporVar = 0;          /* graf değişince 0 olur, renkler kalkar */
static SilmeOnerisi oneri;             /* son silme optimizasyonunun sonucu */
static int     oneriVar = 0;

/* çizimdeki renkler */
#define RENK_K5     RGB(255, 140,   0)
#define RENK_K33    RGB(  0, 120, 215)
#define RENK_ORTAK  RGB(220,  20,  60)
#define RENK_SIL    RGB( 40,  40,  40)
#define RENK_YENI   RGB( 30, 160,  70)

/* A tuşu: kesişmesiz çizimi köşe köşe kurarak gösterir */
#define ANIM_KARE  30                  /* yeni kenarların uzama süresi (kare) */
static int     adimModu = 0;          /* 1: adım adım çizim gösteriliyor        */
static int     adimNo;                /* ekranda olan köşe sayısı               */
static int     sira[MAX_V];           /* köşelerin ekleniş sırası (A, B, C, …)  */
static int     gorunur[MAX_V];        /* köşe ekrana geldi mi                   */
static Vec2    adimBas[MAX_V];        /* eski konumlar (Esc ile geri dönülür)   */
static int     animKare = 0;          /* kalan animasyon karesi                 */

/* Y tuşu: planar çizimin aşamalarını hesaplarıyla tek tek gösterir */
#define Y_ANIM     28                  /* adımlar arası kayma süresi (kare)      */
#define Y_DOSYA    "planar_adimlar.txt"
static PlanarAdimlar yKayit;           /* bütün adımlar (konum + açıklama)       */
static int     yModu = 0;
static int     yAdim = 0;             /* gösterilen adım                         */
static int     yAnim = 0;             /* kalan animasyon karesi                  */
static Vec2    yBas[MAX_V];           /* Y'den önceki konumlar (Esc ile dönülür) */
static Vec2    yAnimBas[MAX_V];       /* animasyonun başladığı konumlar          */
static Vec2    ySon[MAX_V];           /* bitmiş çizim                            */
static int     yOnceKes, ySonKes;

static HFONT   fTitle, fNormal, fSmall, fLabel, fTerm, fPanel;

/* ============================================================ */
/*                     yardımcı fonksiyonlar                    */
/* ============================================================ */

static void setMsg(const wchar_t *m)
{
    wcsncpy(msg, m, 159);
    msg[159] = 0;
    SetTimer(g_hwnd, 1, 3000, NULL);           /* 3 sn sonra sil */
}

/* terminale satır ekler, doluysa en eski satır yukarıdan düşer */
static void termYaz(COLORREF renk, const wchar_t *s)
{
    if (termN == TERM_SATIR) {
        for (int i = 1; i < TERM_SATIR; i++) {
            wcscpy(term[i - 1], term[i]);
            termRenk[i - 1] = termRenk[i];
        }
        termN--;
    }
    wcsncpy(term[termN], s, 199);
    term[termN][199] = 0;
    termRenk[termN++] = renk;
}

/* graf değişti: eski kontrol sonucu artık geçersiz */
static void grafDegisti(void)
{
    raporVar = 0;
    oneriVar = 0;
}

/* s'nin sonuna yazı ekler, taşarsa keser */
static void satirEkle(wchar_t *s, int *u, int boy, const wchar_t *fmt, ...)
{
    va_list ap;
    if (*u >= boy - 1) return;
    va_start(ap, fmt);
    int k = _vsnwprintf(s + *u, boy - *u, fmt, ap);
    va_end(ap);
    if (k < 0 || *u + k >= boy) *u = boy - 1;
    else                         *u += k;
    s[*u] = 0;
}

static float dist(Vec2 a, Vec2 b)
{
    float dx = a.x - b.x, dy = a.y - b.y;
    return sqrtf(dx * dx + dy * dy);
}

static float distToSegment(Vec2 p, Vec2 a, Vec2 b)
{
    float vx = b.x - a.x, vy = b.y - a.y;
    float L  = vx * vx + vy * vy;
    float t  = (L > 0) ? ((p.x - a.x) * vx + (p.y - a.y) * vy) / L : 0;
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    Vec2 q = { a.x + t * vx, a.y + t * vy };
    return dist(p, q);
}

static int vertexAt(Vec2 p)
{
    for (int i = n - 1; i >= 0; i--)
        if (dist(p, pos[i]) <= RADIUS) return i;
    return -1;
}

static int edgeAt(Vec2 p, int *u, int *w)
{
    float best = 6.0f;
    int found = 0;
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            if (adj[i][j]) {
                float d = distToSegment(p, pos[i], pos[j]);
                if (d < best) { best = d; *u = i; *w = j; found = 1; }
            }
    return found;
}

static wchar_t nextLabel(void)
{
    for (wchar_t c = L'A'; c <= L'Z'; c++) {
        int used = 0;
        for (int i = 0; i < n; i++) if (label[i] == c) used = 1;
        if (!used) return c;
    }
    return L'?';
}

/* ============================================================ */
/*                       graf işlemleri                         */
/* ============================================================ */

static void addVertex(Vec2 p)
{
    if (n >= MAX_V) { setMsg(L"En fazla 26 köşe eklenebilir"); return; }
    pos[n]   = p;
    label[n] = nextLabel();
    for (int i = 0; i <= n; i++) adj[n][i] = adj[i][n] = 0;
    n++;
    grafDegisti();
}

/* matristen v. satırı ve v. sütunu siler */
static void deleteVertex(int v)
{
    for (int i = v; i < n - 1; i++) {
        pos[i]   = pos[i + 1];
        label[i] = label[i + 1];
    }
    for (int i = v; i < n - 1; i++)            /* satır kaydır */
        for (int j = 0; j < n; j++) adj[i][j] = adj[i + 1][j];
    for (int j = v; j < n - 1; j++)            /* sütun kaydır */
        for (int i = 0; i < n - 1; i++) adj[i][j] = adj[i][j + 1];
    n--;
    grafDegisti();
}

static void saveGraph(void)
{
    FILE *f = fopen(DOSYA, "w");
    if (!f) { setMsg(L"Dosya yazılamadı!"); return; }
    fprintf(f, "%d\n", n);
    for (int i = 0; i < n; i++)
        fprintf(f, "%c %.0f %.0f\n", (char)label[i], pos[i].x, pos[i].y);
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) fprintf(f, "%d ", adj[i][j]);
        fprintf(f, "\n");
    }
    fclose(f);
    setMsg(L"graf.txt dosyasına kaydedildi");
}

static void loadGraph(void)
{
    FILE *f = fopen(DOSYA, "r");
    if (!f) { setMsg(L"graf.txt bulunamadı"); return; }

    int  m;
    Vec2 tp[MAX_V];
    char tl[MAX_V];
    int  ta[MAX_V][MAX_V];

    if (fscanf(f, "%d", &m) != 1 || m < 0 || m > MAX_V) goto hata;
    for (int i = 0; i < m; i++)
        if (fscanf(f, " %c %f %f", &tl[i], &tp[i].x, &tp[i].y) != 3) goto hata;
    for (int i = 0; i < m; i++)
        for (int j = 0; j < m; j++)
            if (fscanf(f, "%d", &ta[i][j]) != 1) goto hata;
    fclose(f);

    n = m;
    for (int i = 0; i < n; i++) {
        pos[i] = tp[i];
        if (pos[i].y > TERM_Y - RADIUS) pos[i].y = TERM_Y - RADIUS;  /* terminalin altında kalmasın */
        label[i] = (wchar_t)tl[i];
    }
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            adj[i][j] = (i != j) && (ta[i][j] || ta[j][i]);   /* simetrik, 0/1 */
    selected = -1;
    grafDegisti();
    setMsg(L"graf.txt yüklendi");
    return;

hata:
    fclose(f);
    setMsg(L"graf.txt okunamadı (bozuk format)");
}

/* matrisi metin olarak panoya kopyalar */
static void copyMatrix(void)
{
    static wchar_t buf[8192];
    int k = 0;
    k += _snwprintf(buf + k, 8192 - k, L"   ");
    for (int j = 0; j < n; j++) k += _snwprintf(buf + k, 8192 - k, L"%lc ", label[j]);
    k += _snwprintf(buf + k, 8192 - k, L"\r\n");
    for (int i = 0; i < n; i++) {
        k += _snwprintf(buf + k, 8192 - k, L"%lc  ", label[i]);
        for (int j = 0; j < n; j++) k += _snwprintf(buf + k, 8192 - k, L"%d ", adj[i][j]);
        k += _snwprintf(buf + k, 8192 - k, L"\r\n");
    }
    buf[k] = 0;

    size_t bytes = (k + 1) * sizeof(wchar_t);
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!h) return;
    memcpy(GlobalLock(h), buf, bytes);
    GlobalUnlock(h);
    if (OpenClipboard(g_hwnd)) {
        EmptyClipboard();
        SetClipboardData(CF_UNICODETEXT, h);
        CloseClipboard();
        setMsg(L"Matris panoya kopyalandı (Ctrl+V)");
    } else {
        GlobalFree(h);
    }
}

/* terminal satırı: "K5   : bulundu {A, B, C, D, E}   yollar: A-B  A-F-C ..." */
static void yapiSatiri(const wchar_t *ad, AramaSonuc sonuc, const Kuratowski *k,
                       int dalSayisi, COLORREF renk)
{
    wchar_t s[200];
    int u = 0;

    if (sonuc == YOK) {
        satirEkle(s, &u, 200, L"%ls: bulunamadı", ad);
        termYaz(RGB(150, 150, 150), s);
        return;
    }
    if (sonuc == SURE_DOLDU) {
        satirEkle(s, &u, 200, L"%ls: arama 5 saniyede bitmedi, kesin değil", ad);
        termYaz(RGB(240, 200, 80), s);
        return;
    }

    satirEkle(s, &u, 200, L"%ls: bulundu {", ad);
    for (int i = 0; i < dalSayisi; i++) {
        if (i == 3 && dalSayisi == 6) satirEkle(s, &u, 200, L"} | {");
        else if (i > 0)               satirEkle(s, &u, 200, L", ");
        satirEkle(s, &u, 200, L"%lc", label[k->dal[i]]);
    }
    satirEkle(s, &u, 200, L"}   yollar:");

    /* A-B direkt kenar, A-F-B araya F girmiş */
    for (int i = 0; i < k->yolSayisi; i++) {
        satirEkle(s, &u, 200, L" ");
        for (int j = 0; j < k->yolUz[i]; j++)
            satirEkle(s, &u, 200, j ? L"-%lc" : L" %lc", label[k->yol[i][j]]);
    }
    termYaz(renk, s);
}

/* K5 ve K3,3'ün ikisini de arar, sonucu terminale yazar */
static void planarlikYazdir(void)
{
    wchar_t s[200];
    int u = 0;

    HCURSOR eski = SetCursor(LoadCursor(NULL, IDC_WAIT));
    planarlikKontrol(n, adj, &rapor);
    SetCursor(eski);
    raporVar = 1;

    termYaz(RGB(150, 150, 150), L"> planarlık kontrolü");
    yapiSatiri(L"K5  ", rapor.k5Sonuc,  &rapor.k5,  5, RGB(255, 165,  60));
    yapiSatiri(L"K3,3", rapor.k33Sonuc, &rapor.k33, 6, RGB(100, 170, 255));

    /* ortak kenarlar sadece ikisi de bulunduysa anlamlı */
    if (rapor.k5Sonuc == BULUNDU && rapor.k33Sonuc == BULUNDU) {
        if (rapor.ortakSayisi == 0) {
            termYaz(RGB(210, 210, 210), L"Ortak kenar yok");
        } else {
            satirEkle(s, &u, 200, L"Ortak kenarlar (%d):", rapor.ortakSayisi);
            for (int i = 0; i < n; i++)
                for (int j = i + 1; j < n; j++)
                    if (rapor.kenar[i][j] == KENAR_ORTAK)
                        satirEkle(s, &u, 200, L"  %lc-%lc", label[i], label[j]);
            termYaz(RGB(255, 90, 90), s);
        }
    }

    if (rapor.k5Sonuc == BULUNDU || rapor.k33Sonuc == BULUNDU)
        termYaz(RGB(255, 110, 110), L"Sonuç: graf PLANAR DEĞİL");
    else if (rapor.k5Sonuc == YOK && rapor.k33Sonuc == YOK)
        termYaz(RGB(90, 220, 120), L"Sonuç: K5 ve K3,3 yok  ->  graf PLANAR");
    else
        termYaz(RGB(240, 200, 80), L"Sonuç: kesin değil (graf çok büyük)");
}

/* O tuşu: en az kaç kenar silinmeli, hangileri? (henüz silmez) */
static void oneriYazdir(void)
{
    wchar_t s[200];
    int u = 0;

    HCURSOR eski = SetCursor(LoadCursor(NULL, IDC_WAIT));
    silmeOptimizasyonu(n, adj, &oneri);
    SetCursor(eski);

    termYaz(RGB(150, 150, 150), L"> silme optimizasyonu");

    if (oneri.gerekYok) {
        oneriVar = 0;
        termYaz(RGB(90, 220, 120), L"Graf zaten planar, kenar silmeye gerek yok");
        return;
    }
    if (!oneri.basarili) {
        oneriVar = 0;
        termYaz(RGB(240, 200, 80), L"Arama 20 saniyede bitmedi, öneri yok (graf çok büyük)");
        return;
    }
    oneriVar = 1;

    _snwprintf(s, 200, L"Alt sınır: en az %d kenar silinmeli  (planar grafta en fazla 3V-6 kenar olur)",
               oneri.altSinir);
    termYaz(RGB(210, 210, 210), s);

    satirEkle(s, &u, 200, L"Önerilen silme (%d):", oneri.silSayisi);
    for (int i = 0; i < oneri.silSayisi; i++)
        satirEkle(s, &u, 200, L"  %lc-%lc", label[oneri.sil[i][0]], label[oneri.sil[i][1]]);
    if (oneri.optimum) {
        satirEkle(s, &u, 200, L"   ->  OPTİMUM, daha azıyla olmaz");
        termYaz(RGB(255, 110, 110), s);
    } else {
        satirEkle(s, &u, 200, L"   ->  süre doldu, optimum olduğu kanıtlanamadı");
        termYaz(RGB(240, 200, 80), s);
    }
    termYaz(RGB(150, 150, 150), L"D tuşu: önerilen kenarları sil");
}

/* D tuşu: önerilen kenarları gerçekten siler, sonra tekrar kontrol eder */
static void oneriUygula(void)
{
    wchar_t s[200];
    int u = 0;

    if (!oneriVar) {
        termYaz(RGB(240, 200, 80), L"Önce O tuşuyla silme önerisi al");
        return;
    }
    satirEkle(s, &u, 200, L"> %d kenar silindi:", oneri.silSayisi);
    for (int i = 0; i < oneri.silSayisi; i++) {
        int a = oneri.sil[i][0], b = oneri.sil[i][1];
        adj[a][b] = adj[b][a] = 0;
        satirEkle(s, &u, 200, L"  %lc-%lc", label[a], label[b]);
    }
    termYaz(RGB(210, 210, 210), s);
    grafDegisti();
    planarlikYazdir();                     /* gerçekten planar oldu mu, göster */
}

/* ---------------- Y tuşu: planar çizim adım adım ---------------- */

/* wchar_t yazıyı UTF-8 olarak dosyaya yazar */
static void utf8Yaz(FILE *f, const wchar_t *s)
{
    static char buf[4 * ADIM_METIN + 16];
    int k = WideCharToMultiByte(CP_UTF8, 0, s, -1, buf, (int)sizeof buf, NULL, NULL);
    if (k > 0) fputs(buf, f);
}

/* bütün adımları rapor için metin dosyasına yazar */
static int yDosyaYaz(void)
{
    wchar_t s[300];
    FILE *f = fopen(Y_DOSYA, "w");
    if (!f) return 0;
    fputs("\xEF\xBB\xBF", f);                               /* UTF-8 BOM */
    _snwprintf(s, 300, L"PLANAR ÇİZİM – ADIM ADIM  (V = %d, %d adım)\n\n", n, yKayit.sayi);
    utf8Yaz(f, s);
    for (int i = 0; i < yKayit.sayi; i++) {
        PlanarAdim *a = &yKayit.adim[i];
        _snwprintf(s, 300, L"==================================================\n"
                           L"Adım %d/%d: %ls\n"
                           L"==================================================\n",
                   i + 1, yKayit.sayi, a->baslik);
        utf8Yaz(f, s);
        utf8Yaz(f, a->metin);
        utf8Yaz(f, L"\nKonumlar:");
        for (int v = 0; v < n; v++) {
            _snwprintf(s, 300, L"%ls%lc(%.0f,%.0f)", v % 6 ? L"  " : L"\n  ", label[v], a->x[v], a->y[v]);
            utf8Yaz(f, s);
        }
        _snwprintf(s, 300, L"\nKesişme sayısı: %d\n\n", a->kesisim);
        utf8Yaz(f, s);
    }
    fclose(f);
    return 1;
}

/* i. adıma geçer: köşeler eski yerlerinden yenilerine kayar */
static void yAdimaGit(int i)
{
    wchar_t s[200];
    PlanarAdim *a = &yKayit.adim[i];

    for (int v = 0; v < n; v++) yAnimBas[v] = pos[v];
    yAdim = i;
    yAnim = Y_ANIM;
    SetTimer(g_hwnd, 3, 15, NULL);

    _snwprintf(s, 200, L"Adım %d/%d: %ls", i + 1, yKayit.sayi, a->baslik);
    termYaz(RGB(120, 200, 255), s);
    if (a->ozet[0]) termYaz(RGB(210, 210, 210), a->ozet);
}

/* animasyon karesi: konumlar yumuşakça hedefe yaklaşır */
static void yAnimKare(void)
{
    PlanarAdim *a = &yKayit.adim[yAdim];
    if (yAnim > 0) yAnim--;
    float t = 1.0f - (float)yAnim / Y_ANIM;
    t = t * t * (3 - 2 * t);                              /* yumuşak başla, yumuşak dur */
    for (int v = 0; v < n; v++) {
        pos[v].x = yAnimBas[v].x + (a->x[v] - yAnimBas[v].x) * t;
        pos[v].y = yAnimBas[v].y + (a->y[v] - yAnimBas[v].y) * t;
    }
    if (yAnim == 0) KillTimer(g_hwnd, 3);
}

/* bitmiş çizimi bırakıp moddan çıkar */
static void yBitir(void)
{
    wchar_t s[200];
    KillTimer(g_hwnd, 3);
    yAnim = 0;
    yModu = 0;
    for (int v = 0; v < n; v++) pos[v] = ySon[v];
    _snwprintf(s, 200, L"Yeni çizim: önce %d kesişme vardı, şimdi %d kesişme var", yOnceKes, ySonKes);
    termYaz(ySonKes == 0 ? RGB(90, 220, 120) : RGB(255, 110, 110), s);
}

/* Esc: eski çizime geri dön */
static void yIptal(void)
{
    KillTimer(g_hwnd, 3);
    yAnim = 0;
    yModu = 0;
    for (int v = 0; v < n; v++) pos[v] = yBas[v];
    termYaz(RGB(150, 150, 150), L"Adım adım planar çizim iptal edildi, eski konumlara dönüldü");
}

static void yGeri(void)
{
    if (yAdim > 0) yAdimaGit(yAdim - 1);
}

/* Y: ilk basışta bütün adımları hesaplar, sonra her basışta bir adım ilerler */
static void yTusu(void)
{
    if (yModu) {
        if (yAdim + 1 < yKayit.sayi) yAdimaGit(yAdim + 1);
        else                         yBitir();
        return;
    }
    if (n == 0) {
        termYaz(RGB(240, 200, 80), L"Önce bir graf çiz");
        return;
    }

    float x[MAX_V], y[MAX_V];
    for (int i = 0; i < n; i++) { x[i] = pos[i].x; y[i] = pos[i].y; }
    yOnceKes = kesisimSay(n, adj, x, y);

    HCURSOR eski = SetCursor(LoadCursor(NULL, IDC_WAIT));
    int ok = planarCizAdimli(n, adj, x, y, RADIUS + 20, RADIUS + 20,
                             PANEL_X - RADIUS - 20, TERM_Y - RADIUS - 100, RADIUS,
                             label, &yKayit);
    SetCursor(eski);

    if (!ok) {
        termYaz(RGB(240, 200, 80), L"Graf planar değil: önce O ile silme önerisi al, D ile uygula");
        return;
    }
    ySonKes = kesisimSay(n, adj, x, y);
    for (int i = 0; i < n; i++) {
        yBas[i] = pos[i];
        ySon[i] = (Vec2){ x[i], y[i] };
    }

    yModu    = 1;
    selected = -1;
    termYaz(RGB(150, 150, 150), L"> planar çizim adım adım   (Y / → : sonraki   ← : önceki   Esc : iptal)");
    if (yDosyaYaz())
        termYaz(RGB(150, 150, 150), L"Bütün adımlar ve hesaplar " Y_DOSYA L" dosyasına yazıldı");
    yAdimaGit(0);
}

/* ---------------- A tuşu: kesişmesiz çizimi köşe köşe kur ---------------- */

/* "C eklendi  ->  kenarlar: C-A, C-B" : son gelen köşe ve ekrandaki köşelere kenarları */
static void yeniKenarYazisi(wchar_t *s, int boy)
{
    int u = 0, m = 0, v = sira[adimNo - 1];
    s[0] = 0;
    satirEkle(s, &u, boy, L"%lc eklendi", label[v]);
    for (int i = 0; i < adimNo - 1; i++)
        if (adj[v][sira[i]])
            satirEkle(s, &u, boy, m++ ? L", %lc-%lc" : L"  ->  kenarlar: %lc-%lc",
                      label[v], label[sira[i]]);
    if (m == 0)
        satirEkle(s, &u, boy, adimNo == 1 ? L"  (ilk köşe)" : L"  (ekrandaki köşelere kenarı yok)");
}

/* sıradaki köşeyi ekrana getirir, kenarlarını uzatarak çizer */
static void adimSonraki(void)
{
    wchar_t s[200], t[200];

    gorunur[sira[adimNo]] = 1;
    adimNo++;
    animKare = ANIM_KARE;
    SetTimer(g_hwnd, 2, 15, NULL);

    yeniKenarYazisi(t, 200);
    _snwprintf(s, 200, L"Adım %d/%d: %ls", adimNo, n, t);
    termYaz(RGB(210, 210, 210), s);

    if (adimNo == n) {
        float x[MAX_V], y[MAX_V];
        int m = 0;
        for (int i = 0; i < n; i++) { x[i] = pos[i].x; y[i] = pos[i].y; }
        for (int i = 0; i < n; i++)
            for (int j = i + 1; j < n; j++) m += adj[i][j];
        int k = kesisimSay(n, adj, x, y);
        _snwprintf(s, 200, L"Bitti: %d köşe, %d kenar, %d kesişme   (A: kapat)", n, m, k);
        termYaz(k == 0 ? RGB(90, 220, 120) : RGB(255, 110, 110), s);
    }
}

static void adimBitir(void)
{
    animKare = 0;
    KillTimer(g_hwnd, 2);
    adimModu = 0;
}

/* Esc: eski konumlara geri dön */
static void adimIptal(void)
{
    adimBitir();
    for (int i = 0; i < n; i++) pos[i] = adimBas[i];
    termYaz(RGB(150, 150, 150), L"Adım adım çizim iptal edildi, eski konumlara dönüldü");
}

static void adimTusu(void)
{
    if (!adimModu) {
        float x[MAX_V], y[MAX_V];

        if (n == 0) {
            termYaz(RGB(240, 200, 80), L"Önce bir graf çiz");
            return;
        }
        /* önce kesişmesiz son çizimi hesapla (Y ile aynı) */
        for (int i = 0; i < n; i++) { x[i] = pos[i].x; y[i] = pos[i].y; }
        HCURSOR eski = SetCursor(LoadCursor(NULL, IDC_WAIT));
        int ok = planarCiz(n, adj, x, y, RADIUS + 20, RADIUS + 20,
                           PANEL_X - RADIUS - 20, TERM_Y - RADIUS - 100, RADIUS);
        SetCursor(eski);
        if (!ok) {
            termYaz(RGB(240, 200, 80), L"Graf planar değil: önce O ile silme önerisi al, D ile uygula");
            return;
        }

        /* köşeler son yerlerine konur ama hepsi gizli başlar */
        for (int i = 0; i < n; i++) {
            adimBas[i] = pos[i];
            pos[i]     = (Vec2){ x[i], y[i] };
            gorunur[i] = 0;
            sira[i]    = i;
        }
        for (int i = 1; i < n; i++)                   /* harf sırası: A, B, C, … */
            for (int j = i; j > 0 && label[sira[j]] < label[sira[j - 1]]; j--) {
                int t = sira[j]; sira[j] = sira[j - 1]; sira[j - 1] = t;
            }

        adimModu = 1;
        adimNo   = 0;
        selected = -1;
        termYaz(RGB(150, 150, 150), L"> kesişmesiz çizim köşe köşe kuruluyor   (A: sonraki köşe, Esc: iptal)");
        adimSonraki();
        return;
    }
    if (adimNo == n) {
        adimBitir();
        termYaz(RGB(90, 220, 120), L"Çizim tamamlandı, yeni konumlar kaldı");
        return;
    }
    adimSonraki();
}

static void drawLine(HDC dc, Vec2 a, Vec2 b, int w, COLORREF c, int style);
static void drawText(HDC dc, HFONT f, int x, int y, COLORREF c, const wchar_t *s);

/* adım modunda kenarlar: ekrandaki köşeler arası eski kenarlar gri,
   son gelen köşenin kenarları yeşil ve o köşeden komşuya doğru uzar */
static void adimCiz(HDC dc)
{
    int   yeni = sira[adimNo - 1];
    float t    = 1.0f - (float)animKare / ANIM_KARE;      /* 0 → 1 */

    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            if (adj[i][j] && gorunur[i] && gorunur[j] && i != yeni && j != yeni)
                drawLine(dc, pos[i], pos[j], 2, RGB(80, 80, 80), PS_SOLID);

    for (int j = 0; j < n; j++)
        if (j != yeni && adj[yeni][j] && gorunur[j]) {
            Vec2 uc = { pos[yeni].x + (pos[j].x - pos[yeni].x) * t,
                        pos[yeni].y + (pos[j].y - pos[yeni].y) * t };
            drawLine(dc, pos[yeni], uc, 4, RENK_YENI, PS_SOLID);
        }

    wchar_t s[80], k[200];
    _snwprintf(s, 80, L"Adım %d/%d", adimNo, n);
    yeniKenarYazisi(k, 200);
    drawText(dc, fLabel, 12, 8, RGB(0, 70, 160), s);
    drawText(dc, fSmall, 12, 34, RGB(90, 90, 90), k);
    drawText(dc, fSmall, 12, 54, RGB(130, 130, 130),
             adimNo < n ? L"A: sonraki köşe   Esc: iptal" : L"A: bitir   Esc: iptal");
}

static void fillRect(HDC dc, int x, int y, int w, int h, COLORREF c);
static void drawRing(HDC dc, Vec2 p, int r, COLORREF c);

/* Y modunda kenarlar: dış yüz açık kırmızı, yardımcı kenarlar kesikli yeşil,
   bu adımda eklenen kenar kalın yeşil */
static void yCiz(HDC dc)
{
    PlanarAdim *a = &yKayit.adim[yAdim];
    int d0 = a->dis[0], d1 = a->dis[1], d2 = a->dis[2];

    if (d0 >= 0) {
        POINT p[3] = { { (LONG)pos[d0].x, (LONG)pos[d0].y },
                       { (LONG)pos[d1].x, (LONG)pos[d1].y },
                       { (LONG)pos[d2].x, (LONG)pos[d2].y } };
        HBRUSH  b  = CreateSolidBrush(RGB(255, 232, 232));
        HGDIOBJ ob = SelectObject(dc, b);
        HGDIOBJ op = SelectObject(dc, GetStockObject(NULL_PEN));
        Polygon(dc, p, 3);
        SelectObject(dc, ob);
        SelectObject(dc, op);
        DeleteObject(b);
    }

    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            if (a->ekKenar[i][j])
                drawLine(dc, pos[i], pos[j], 1, RGB(30, 160, 80), PS_DASH);

    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            if (adj[i][j]) drawLine(dc, pos[i], pos[j], 2, RGB(80, 80, 80), PS_SOLID);

    if (d0 >= 0) {
        drawLine(dc, pos[d0], pos[d1], 3, RGB(220, 40, 40), PS_SOLID);
        drawLine(dc, pos[d1], pos[d2], 3, RGB(220, 40, 40), PS_SOLID);
        drawLine(dc, pos[d2], pos[d0], 3, RGB(220, 40, 40), PS_SOLID);
    }
    if (a->yeni[0] >= 0)
        drawLine(dc, pos[a->yeni[0]], pos[a->yeni[1]], 4, RENK_YENI, PS_SOLID);
}

/* köşelerin üstüne: dış yüz köşeleri kırmızı, üzerinde durulanlar turuncu halka */
static void yHalkalar(HDC dc)
{
    PlanarAdim *a = &yKayit.adim[yAdim];
    for (int v = 0; v < n; v++) {
        int dis = (v == a->dis[0] || v == a->dis[1] || v == a->dis[2]);
        if (dis)         drawRing(dc, pos[v], RADIUS + 5, RGB(220, 40, 40));
        if (a->vurgu[v]) drawRing(dc, pos[v], RADIUS + (dis ? 10 : 5), RGB(255, 140, 0));
    }
}

/* tuvalin altı: adım başlığı, renklerin anlamı, tuşlar */
static void yAltBilgi(HDC dc)
{
    PlanarAdim *a = &yKayit.adim[yAdim];
    wchar_t s[200];
    int y = TERM_Y - 92;

    fillRect(dc, 0, y - 6, PANEL_X, TERM_Y - y + 6, RGB(236, 242, 252));
    _snwprintf(s, 200, L"Adım %d/%d  –  %ls", yAdim + 1, yKayit.sayi, a->baslik);
    drawText(dc, fLabel, 12, y, RGB(0, 70, 160), s);

    int x = 12, ly = y + 32;
    if (a->dis[0] >= 0) {
        drawLine(dc, (Vec2){ x, ly + 9 }, (Vec2){ x + 26, ly + 9 }, 3, RGB(220, 40, 40), PS_SOLID);
        drawText(dc, fSmall, x + 32, ly, RGB(60, 60, 60), L"dış yüz");
        x += 110;
    }
    int ekVar = 0;
    for (int i = 0; i < n && !ekVar; i++)
        for (int j = 0; j < n; j++) if (a->ekKenar[i][j]) { ekVar = 1; break; }
    if (ekVar) {
        drawLine(dc, (Vec2){ x, ly + 9 }, (Vec2){ x + 26, ly + 9 }, 1, RGB(30, 160, 80), PS_DASH);
        drawText(dc, fSmall, x + 32, ly, RGB(60, 60, 60), L"yardımcı kenar");
        x += 150;
    }
    drawRing(dc, (Vec2){ x + 10, ly + 9 }, 8, RGB(255, 140, 0));
    drawText(dc, fSmall, x + 26, ly, RGB(60, 60, 60), L"bu adımda incelenen köşe");
    x += 210;
    _snwprintf(s, 200, L"kesişme: %d", a->kesisim);
    drawText(dc, fSmall, x, ly, a->kesisim ? RGB(200, 40, 40) : RGB(30, 140, 60), s);

    drawText(dc, fSmall, 12, ly + 24, RGB(110, 110, 110),
             yAdim + 1 < yKayit.sayi
                 ? L"Y / → / Boşluk: sonraki adım     ← : önceki adım     Esc: iptal (eski çizime dön)"
                 : L"Y: bitir (yeni çizim kalır)     ← : önceki adım     Esc: iptal (eski çizime dön)");
}

/* sağ panel: matris yerine adımın açıklaması ve hesapları */
static void yPanel(HDC dc)
{
    PlanarAdim *a = &yKayit.adim[yAdim];
    wchar_t s[64];
    int x0 = PANEL_X + 20;

    _snwprintf(s, 64, L"Adım %d / %d", yAdim + 1, yKayit.sayi);
    drawText(dc, fTitle, x0, 12, RGB(60, 60, 60), s);

    /* ilerleme çubuğu */
    int w = WIN_W - x0 - 20;
    fillRect(dc, x0, 46, w, 6, RGB(215, 220, 230));
    fillRect(dc, x0, 46, w * (yAdim + 1) / yKayit.sayi, 6, RGB(0, 110, 210));

    RECT rb = { x0, 60, WIN_W - 16, 86 };
    SelectObject(dc, fNormal);
    SetTextColor(dc, RGB(0, 70, 160));
    DrawTextW(dc, a->baslik, -1, &rb, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

    RECT r = { x0, 92, WIN_W - 12, TERM_Y - 40 };
    SelectObject(dc, fPanel);
    SetTextColor(dc, RGB(30, 30, 30));
    DrawTextW(dc, a->metin, -1, &r, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX | DT_EXPANDTABS);
}

/* ============================================================ */
/*                        GDI çizim                             */
/* ============================================================ */

static HFONT mkFont(int h, int bold)
{
    return CreateFontW(-h, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, 0, 0, 0,
                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
}

static void drawLine(HDC dc, Vec2 a, Vec2 b, int w, COLORREF c, int style)
{
    HPEN pen = CreatePen(style, w, c);
    HGDIOBJ old = SelectObject(dc, pen);
    MoveToEx(dc, (int)a.x, (int)a.y, NULL);
    LineTo(dc, (int)b.x, (int)b.y);
    SelectObject(dc, old);
    DeleteObject(pen);
}

static void fillRect(HDC dc, int x, int y, int w, int h, COLORREF c)
{
    RECT r = { x, y, x + w, y + h };
    HBRUSH b = CreateSolidBrush(c);
    FillRect(dc, &r, b);
    DeleteObject(b);
}

static void frameRect(HDC dc, int x, int y, int w, int h, COLORREF c)
{
    RECT r = { x, y, x + w, y + h };
    HBRUSH b = CreateSolidBrush(c);
    FrameRect(dc, &r, b);
    DeleteObject(b);
}

static void drawText(HDC dc, HFONT f, int x, int y, COLORREF c, const wchar_t *s)
{
    SelectObject(dc, f);
    SetTextColor(dc, c);
    TextOutW(dc, x, y, s, (int)wcslen(s));
}

static void drawTextCenter(HDC dc, HFONT f, RECT r, COLORREF c, const wchar_t *s)
{
    SelectObject(dc, f);
    SetTextColor(dc, c);
    DrawTextW(dc, s, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

/* kesikli kalın çizgi (silinecek kenarlar için) */
static void drawDashed(HDC dc, Vec2 a, Vec2 b, int w, COLORREF c)
{
    float L = dist(a, b);
    if (L < 1) return;
    drawLine(dc, a, b, w + 4, RGB(255, 255, 255), PS_SOLID);   /* altına beyaz zemin */
    for (float t = 0; t < L; t += 18) {
        float t2 = (t + 11 < L) ? t + 11 : L;
        Vec2 p = { a.x + (b.x - a.x) * t / L,  a.y + (b.y - a.y) * t / L };
        Vec2 q = { a.x + (b.x - a.x) * t2 / L, a.y + (b.y - a.y) * t2 / L };
        drawLine(dc, p, q, w, c, PS_SOLID);
    }
}

/* köşenin etrafına içi boş halka çizer (ana köşeleri göstermek için) */
static void drawRing(HDC dc, Vec2 p, int r, COLORREF c)
{
    HPEN   pen = CreatePen(PS_SOLID, 3, c);
    HGDIOBJ op = SelectObject(dc, pen);
    HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Ellipse(dc, (int)p.x - r, (int)p.y - r, (int)p.x + r, (int)p.y + r);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(pen);
}

static void drawCircle(HDC dc, Vec2 p, int r, COLORREF fill, COLORREF border)
{
    HBRUSH b   = CreateSolidBrush(fill);
    HPEN   pen = CreatePen(PS_SOLID, 2, border);
    HGDIOBJ ob = SelectObject(dc, b);
    HGDIOBJ op = SelectObject(dc, pen);
    Ellipse(dc, (int)p.x - r, (int)p.y - r, (int)p.x + r, (int)p.y + r);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(b);
    DeleteObject(pen);
}

/* ---------------- sağ panel: matris ---------------- */
static void drawPanel(HDC dc)
{
    wchar_t s[128];
    int x0 = PANEL_X + 20;

    fillRect(dc, PANEL_X, 0, WIN_W - PANEL_X, WIN_H, RGB(244, 245, 250));
    fillRect(dc, PANEL_X, 0, 1, WIN_H, RGB(200, 200, 200));

    if (yModu) {
        yPanel(dc);
    } else {
    drawText(dc, fTitle, x0, 12, RGB(60, 60, 60), L"Komşuluk Matrisi");

    if (n == 0) {
        drawText(dc, fSmall, x0, 60, RGB(130, 130, 130), L"Boş graf. Sol tıkla köşe ekle.");
    } else {
        int cols  = n + 1;                        /* etiket + n */
        int avail = WIN_W - PANEL_X - 40;
        int cell  = avail / cols;
        if (cell > 30) cell = 30;
        int fs = (int)(cell * 0.55f);
        if (fs < 9) fs = 9;
        HFONT fm  = mkFont(fs, 0);
        HFONT fmb = mkFont(fs, 1);
        int y0 = 56;

        /* üst başlık */
        for (int j = 0; j < n; j++) {
            RECT r = { x0 + (j + 1) * cell, y0, x0 + (j + 2) * cell, y0 + cell };
            _snwprintf(s, 128, L"%lc", label[j]);
            drawTextCenter(dc, fmb, r, (j == selected) ? RGB(230, 130, 0) : RGB(0, 60, 140), s);
        }

        for (int i = 0; i < n; i++) {
            int ry = y0 + (i + 1) * cell;
            RECT rl = { x0, ry, x0 + cell, ry + cell };
            _snwprintf(s, 128, L"%lc", label[i]);
            drawTextCenter(dc, fmb, rl, (i == selected) ? RGB(230, 130, 0) : RGB(0, 60, 140), s);

            for (int j = 0; j < n; j++) {
                int cx = x0 + (j + 1) * cell;
                COLORREF bg = RGB(255, 255, 255);
                if (i == j)          bg = RGB(225, 225, 225);
                else if (adj[i][j])  bg = RGB(200, 240, 200);
                if (selected >= 0 && (i == selected || j == selected) && i != j && !adj[i][j])
                    bg = RGB(255, 240, 215);
                fillRect(dc, cx, ry, cell, cell, bg);
                frameRect(dc, cx, ry, cell + 1, cell + 1, RGB(210, 210, 210));
                RECT rc = { cx, ry, cx + cell, ry + cell };
                _snwprintf(s, 128, L"%d", adj[i][j]);
                drawTextCenter(dc, fm, rc, adj[i][j] ? RGB(0, 0, 0) : RGB(160, 160, 160), s);
            }
        }
        DeleteObject(fm);
        DeleteObject(fmb);
    }
    }

    if (msg[0])
        drawText(dc, fNormal, x0, TERM_Y - 32, RGB(0, 70, 160), msg);
}

static void drawHelp(HDC dc)
{
    if (yModu) { yAltBilgi(dc); return; }
    int y = TERM_Y - 88;
    COLORREF c = RGB(130, 130, 130);
    drawText(dc, fSmall, 12, y,      c, L"Sol tık boş alan: köşe ekle   |   Sol tık köşe → köşe: kenar ekle/sil");
    drawText(dc, fSmall, 12, y + 20, c, L"Sürükle: köşeyi taşı   |   Sağ tık köşe/kenar: sil   |   Esc: seçimi iptal");
    drawText(dc, fSmall, 12, y + 40, c, L"K: planarlık   O: silme önerisi   D: öneriyi uygula   Y: planar çiz (adım adım)   S: kaydet   L: yükle   P: panoya   C: temizle");
    drawText(dc, fSmall, 12, y + 60, c, L"A: kesişmesiz çizimi köşe köşe kur   |   Seçili köşe varken boş alana tık: seçimi iptal eder");
}

/* ---------------- alt terminal ---------------- */
static void drawTerminal(HDC dc)
{
    fillRect(dc, 0, TERM_Y, WIN_W, WIN_H - TERM_Y, RGB(30, 30, 30));
    if (termN == 0)
        drawText(dc, fTerm, 12, TERM_Y + 8, RGB(150, 150, 150),
                 L"> K tuşuna bas: grafın planar olup olmadığını kontrol et");
    for (int i = 0; i < termN; i++)
        drawText(dc, fTerm, 12, TERM_Y + 8 + i * 19, termRenk[i], term[i]);
}

/* sol üstte renklerin anlamı */
static void drawLegend(HDC dc)
{
    int y = 12;
    if (raporVar && rapor.k5Sonuc == BULUNDU) {
        drawLine(dc, (Vec2){ 12, y + 9 }, (Vec2){ 40, y + 9 }, 4, RENK_K5, PS_SOLID);
        drawText(dc, fSmall, 48, y, RGB(60, 60, 60), L"K5 (halka: ana köşe)");
        y += 22;
    }
    if (raporVar && rapor.k33Sonuc == BULUNDU) {
        drawLine(dc, (Vec2){ 12, y + 9 }, (Vec2){ 40, y + 9 }, 4, RENK_K33, PS_SOLID);
        drawText(dc, fSmall, 48, y, RGB(60, 60, 60), L"K3,3 (halka: ana köşe)");
        y += 22;
    }
    if (raporVar && rapor.ortakSayisi > 0) {
        drawLine(dc, (Vec2){ 12, y + 9 }, (Vec2){ 40, y + 9 }, 6, RENK_ORTAK, PS_SOLID);
        drawText(dc, fSmall, 48, y, RGB(60, 60, 60), L"ortak kenar (ikisinde de var)");
        y += 22;
    }
    if (oneriVar) {
        drawDashed(dc, (Vec2){ 12, y + 9 }, (Vec2){ 40, y + 9 }, 4, RENK_SIL);
        drawText(dc, fSmall, 48, y, RGB(60, 60, 60), L"silinecek kenar (öneri, D ile sil)");
    }
}

static void paint(HDC dc)
{
    SetBkMode(dc, TRANSPARENT);
    fillRect(dc, 0, 0, WIN_W, WIN_H, RGB(250, 250, 250));

    int inCanvas = mouse.x < PANEL_X && mouse.y < TERM_Y;
    int hv = inCanvas ? vertexAt(mouse) : -1;
    int he = 0, ha = -1, hb = -1;
    if (inCanvas && hv < 0 && dragging < 0) he = edgeAt(mouse, &ha, &hb);

    if (adimModu) adimCiz(dc);
    if (yModu)    yCiz(dc);

    /* kenarlar: önce yapıya girmeyenler, sonra K5 / K3,3 kenarları üstte kalsın */
    for (int gecis = 0; gecis < 2 && !adimModu && !yModu; gecis++)
        for (int i = 0; i < n; i++)
            for (int j = i + 1; j < n; j++) {
                if (!adj[i][j]) continue;
                int tur = raporVar ? rapor.kenar[i][j] : 0;
                if ((tur != 0) != gecis) continue;

                int yapiVar = raporVar && (rapor.k5Sonuc == BULUNDU || rapor.k33Sonuc == BULUNDU);
                COLORREF c = yapiVar ? RGB(180, 180, 180) : RGB(80, 80, 80);   /* yapı dışı soluk */
                int w = 2;
                if      (tur == KENAR_ORTAK) { c = RENK_ORTAK; w = 6; }
                else if (tur == KENAR_K5)    { c = RENK_K5;    w = 4; }
                else if (tur == KENAR_K33)   { c = RENK_K33;   w = 4; }
                if (he && i == ha && j == hb) { c = RGB(30, 30, 30); w = 4; }   /* farenin altındaki */
                drawLine(dc, pos[i], pos[j], w, c, PS_SOLID);
            }

    /* silme önerisi: kesikli, her şeyin üstünde */
    if (oneriVar && !adimModu && !yModu)
        for (int i = 0; i < oneri.silSayisi; i++)
            drawDashed(dc, pos[oneri.sil[i][0]], pos[oneri.sil[i][1]], 4, RENK_SIL);

    /* seçili köşeden fareye kesikli çizgi */
    if (selected >= 0 && inCanvas)
        drawLine(dc, pos[selected], mouse, 1, RGB(255, 150, 0), PS_DOT);

    /* köşeler */
    for (int i = 0; i < n; i++) {
        if (adimModu && !gorunur[i]) continue;          /* henüz eklenmedi */
        COLORREF fill = RGB(102, 191, 255);
        if (i == selected) fill = RGB(255, 161, 0);
        else if (i == hv)  fill = RGB(160, 215, 255);
        drawCircle(dc, pos[i], RADIUS, fill, RGB(0, 60, 140));
        RECT r = { (int)pos[i].x - RADIUS, (int)pos[i].y - RADIUS,
                   (int)pos[i].x + RADIUS, (int)pos[i].y + RADIUS };
        wchar_t s[2] = { label[i], 0 };
        drawTextCenter(dc, fLabel, r, RGB(0, 0, 0), s);
    }

    /* ana köşelerin halkaları: K5 içte turuncu, K3,3 dışta mavi */
    if (raporVar && !adimModu && !yModu) {
        for (int i = 0; i < 5 && rapor.k5Sonuc == BULUNDU; i++)
            drawRing(dc, pos[rapor.k5.dal[i]], RADIUS + 5, RENK_K5);
        for (int i = 0; i < 6 && rapor.k33Sonuc == BULUNDU; i++)
            drawRing(dc, pos[rapor.k33.dal[i]], RADIUS + 10, RENK_K33);
    }
    /* adım modunda son gelen köşe yeşil halkalı */
    if (adimModu) drawRing(dc, pos[sira[adimNo - 1]], RADIUS + 5, RENK_YENI);
    if (yModu)    yHalkalar(dc);
    if ((raporVar || oneriVar) && !adimModu && !yModu) drawLegend(dc);

    drawHelp(dc);
    drawPanel(dc);
    drawTerminal(dc);
}

/* ============================================================ */
/*                     pencere mesajları                        */
/* ============================================================ */

static LRESULT CALLBACK WndProc(HWND hwnd, UINT m, WPARAM wp, LPARAM lp)
{
    wchar_t s[96];

    switch (m) {
    case WM_CREATE:
        fTitle  = mkFont(24, 1);
        fNormal = mkFont(18, 0);
        fSmall  = mkFont(15, 0);
        fLabel  = mkFont(20, 1);
        fTerm   = CreateFontW(-15, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                              OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                              FIXED_PITCH | FF_MODERN, L"Consolas");
        fPanel  = CreateFontW(-13, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                              OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                              FIXED_PITCH | FF_MODERN, L"Consolas");
        return 0;

    case WM_LBUTTONDOWN: {
        Vec2 p = { (float)GET_X_LPARAM(lp), (float)GET_Y_LPARAM(lp) };
        mouse = p;
        if (p.x >= PANEL_X || p.y >= TERM_Y) break;
        if (yModu) {                        /* adım adım gösterimde graf değiştirilmez */
            setMsg(L"Adım adım planar çizim açık: Y ile devam, Esc ile çık");
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (adimModu) {                     /* adım adım çizimde graf değiştirilmez */
            setMsg(L"Adım adım çizim açık: A ile devam, Esc ile çık");
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        SetCapture(hwnd);
        int v = vertexAt(p);
        if (v >= 0) {
            dragging  = v;
            dragMoved = 0;
            pressPos  = p;
        } else if (selected >= 0) {
            selected = -1;
        } else if (p.x < PANEL_X - RADIUS && p.y < TERM_Y - RADIUS) {
            addVertex(p);
        }
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }

    case WM_MOUSEMOVE: {
        Vec2 p = { (float)GET_X_LPARAM(lp), (float)GET_Y_LPARAM(lp) };
        mouse = p;
        if (dragging >= 0 && (wp & MK_LBUTTON)) {
            if (dist(p, pressPos) > 4.0f) dragMoved = 1;
            if (dragMoved) {
                if (p.x < RADIUS)            p.x = RADIUS;
                if (p.x > PANEL_X - RADIUS)  p.x = PANEL_X - RADIUS;
                if (p.y < RADIUS)            p.y = RADIUS;
                if (p.y > TERM_Y - RADIUS)   p.y = TERM_Y - RADIUS;
                pos[dragging] = p;
            }
        }
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }

    case WM_LBUTTONUP:
        ReleaseCapture();
        if (dragging >= 0) {
            if (!dragMoved) {
                int v = dragging;
                if (selected < 0) {
                    selected = v;
                } else if (selected == v) {
                    selected = -1;
                } else {
                    int u = selected;
                    if (adj[u][v]) {
                        adj[u][v] = adj[v][u] = 0;
                        _snwprintf(s, 96, L"Kenar silindi: %lc-%lc", label[u], label[v]);
                    } else {
                        adj[u][v] = adj[v][u] = 1;
                        _snwprintf(s, 96, L"Kenar eklendi: %lc-%lc", label[u], label[v]);
                    }
                    grafDegisti();
                    setMsg(s);
                    selected = -1;
                }
            }
            dragging = -1;
        }
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;

    case WM_RBUTTONDOWN: {
        Vec2 p = { (float)GET_X_LPARAM(lp), (float)GET_Y_LPARAM(lp) };
        if (p.x >= PANEL_X || p.y >= TERM_Y) break;
        if (yModu) {
            setMsg(L"Adım adım planar çizim açık: Y ile devam, Esc ile çık");
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (adimModu) {
            setMsg(L"Adım adım çizim açık: A ile devam, Esc ile çık");
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        int v = vertexAt(p), a, b;
        if (v >= 0) {
            _snwprintf(s, 96, L"Köşe silindi: %lc", label[v]);
            deleteVertex(v);
            selected = -1;
            setMsg(s);
        } else if (edgeAt(p, &a, &b)) {
            adj[a][b] = adj[b][a] = 0;
            grafDegisti();
            _snwprintf(s, 96, L"Kenar silindi: %lc-%lc", label[a], label[b]);
            setMsg(s);
        }
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }

    case WM_KEYDOWN:
        /* Y modu: ileri / geri / iptal; başka bir tuş bitmiş çizimi bırakıp çıkar */
        if (yModu) {
            int bitti = 0;
            switch (wp) {
            case 'Y': case VK_RIGHT: case VK_SPACE: case VK_RETURN: yTusu();  bitti = 1; break;
            case VK_LEFT: case VK_BACK:                             yGeri();  bitti = 1; break;
            case VK_ESCAPE:                                         yIptal(); bitti = 1; break;
            default:                                                yBitir(); break;
            }
            if (bitti) { InvalidateRect(hwnd, NULL, FALSE); return 0; }
        }
        /* adım modundayken başka bir tuş: modu kapat, o anki konumlar kalsın */
        if (adimModu && wp != 'A' && wp != VK_ESCAPE) adimBitir();
        switch (wp) {
        case 'A': adimTusu(); break;
        case 'K': planarlikYazdir(); break;
        case 'O': oneriYazdir();     break;
        case 'D': oneriUygula();     break;
        case 'Y': yTusu();           break;
        case 'S': saveGraph();  break;
        case 'L': loadGraph();  break;
        case 'P': copyMatrix(); break;
        case 'C':
            if (MessageBoxW(hwnd, L"Tüm graf silinsin mi?", L"Temizle",
                            MB_YESNO | MB_ICONQUESTION) == IDYES) {
                n = 0; selected = -1; termN = 0; grafDegisti(); setMsg(L"Temizlendi");
            }
            break;
        case VK_ESCAPE:
            if (adimModu) adimIptal();
            selected = -1;
            break;
        }
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;

    case WM_TIMER:
        if (wp == 3) {                         /* Y modu: köşeler yeni yerlerine kayıyor */
            if (yModu) yAnimKare();
            else       KillTimer(hwnd, 3);
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        if (wp == 2) {                         /* yeni kenarlar uzuyor */
            if (animKare > 0) animKare--;
            if (animKare == 0) KillTimer(hwnd, 2);
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        KillTimer(hwnd, 1);
        msg[0] = 0;
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;

    case WM_ERASEBKGND:
        return 1;                              /* titremeyi önle */

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        /* çift tamponlama: önce belleğe çiz, sonra ekrana kopyala */
        HDC     mem    = CreateCompatibleDC(hdc);
        HBITMAP bmp    = CreateCompatibleBitmap(hdc, WIN_W, WIN_H);
        HGDIOBJ oldBmp = SelectObject(mem, bmp);
        paint(mem);
        BitBlt(hdc, 0, 0, WIN_W, WIN_H, mem, 0, 0, SRCCOPY);
        SelectObject(mem, oldBmp);
        DeleteObject(bmp);
        DeleteDC(mem);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_DESTROY:
        DeleteObject(fTitle);
        DeleteObject(fNormal);
        DeleteObject(fSmall);
        DeleteObject(fLabel);
        DeleteObject(fTerm);
        DeleteObject(fPanel);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, m, wp, lp);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR cmd, int show)
{
    (void)hPrev; (void)cmd;

    WNDCLASSW wc;
    ZeroMemory(&wc, sizeof wc);
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hInst;
    wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = L"GrafCizici";
    RegisterClassW(&wc);

    DWORD style = WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME & ~WS_MAXIMIZEBOX;
    RECT r = { 0, 0, WIN_W, WIN_H };
    AdjustWindowRect(&r, style, FALSE);

    g_hwnd = CreateWindowW(L"GrafCizici", L"Graf Çizici",
                           style, CW_USEDEFAULT, CW_USEDEFAULT,
                           r.right - r.left, r.bottom - r.top,
                           NULL, NULL, hInst, NULL);
    if (!g_hwnd) return 1;

    ShowWindow(g_hwnd, show);
    UpdateWindow(g_hwnd);

    MSG mm;
    while (GetMessageW(&mm, NULL, 0, 0) > 0) {
        TranslateMessage(&mm);
        DispatchMessageW(&mm);
    }
    return 0;
}