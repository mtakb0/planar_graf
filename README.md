# Planar Graf – Graf Çizici ve Planarlık Analizcisi

Fare ile graf çizip grafın **planar** (düzlemsel) olup olmadığını inceleyen, planar değilse onu planar yapmak için **en az kaç kenarın silinmesi gerektiğini** bulan ve planar grafı **kesişmesiz olarak yeniden çizen** bir Windows masaüstü uygulaması. Saf C ve Win32 API ile yazıldı, dış kütüphane kullanmıyor.

Program, sonucu vermenin yanında her adımı ekranda renklerle ve terminal satırlarıyla açıklıyor. Bu yüzden ayrık matematik / graf teorisi derslerinde planarlık konusunu adım adım göstermek için kullanılabilir.

![Başlangıç](docs/1_baslangic.png)

---

## Özellikler

| Tuş | İşlem |
|---|---|
| **K** | Planarlık kontrolü: grafta **K5** ve **K3,3** (araya köşe girmiş halleri dahil) arar, bulunanları renklendirir, ortak kenarları gösterir |
| **O** | Silme önerisi: grafı planar yapmak için silinmesi gereken **en az** kenarı bulur, optimum olup olmadığını söyler |
| **D** | Öneriyi uygula: önerilen kenarları siler ve kontrolü yeniden yapar |
| **Y** | Planar çizim (adım adım): üçgenleme → dış yüz → Tutte yerleşimi → gevşetme. Her adım hesaplarıyla birlikte gösterilir ve `planar_adimlar.txt` dosyasına yazılır |
| **A** | Kesişmesiz çizimi köşe köşe kurarak gösterir |
| **S / L** | Grafı `graf.txt` dosyasına kaydeder / dosyadan yükler |
| **P** | Komşuluk matrisini panoya kopyalar |
| **C** | Grafı temizler |

**Fare ile:**
- Boş alana sol tık: köşe ekler (A, B, C, … diye isimlenir)
- Bir köşeye, ardından başka bir köşeye sol tık: aralarına kenar ekler, kenar varsa siler
- Köşeyi sürükleme: köşeyi taşır
- Köşeye veya kenara sağ tık: siler
- Esc: seçimi ya da adım adım gösterimi iptal eder

Y modunda **→ / Boşluk / Enter** sonraki adıma, **← / Backspace** önceki adıma geçer, **Esc** eski çizime döner.

Sağ paneldeki **komşuluk matrisi** graf değiştikçe anında güncellenir.

---

## Ekran görüntüleri

**K – Planarlık kontrolü.** Turuncu kenarlar yalnızca K5'e, mavi kenarlar yalnızca K3,3'e, kırmızı kenarlar ikisine de ait. Halkalar ana köşeleri gösteriyor.

![Planarlık kontrolü](docs/2_planarlik_kontrolu.png)

**O – Silme önerisi.** Silinecek kenar siyah kesikli çizgiyle gösteriliyor.

![Silme önerisi](docs/3_silme_onerisi.png)

**Y – Dış yüz seçimi** (sağ panelde aday üçgenler, puanları ve hangi üçgenlerin ayıran olduğu listeleniyor)

![Dış yüz](docs/4_dis_yuz.png)

**Y – Tutte yerleşimi**, 1. tur ve yakınsamış hali

![Tutte tur 1](docs/5_tutte_tur1.png)
![Tutte yakınsadı](docs/6_tutte_yakinsadi.png)

---

## Kullanılan yöntemler

### 1. Kuratowski araması (`planarlik_kontrol.c`)
Kuratowski teoremine göre bir graf ancak ve ancak K5'in ya da K3,3'ün bir alt bölünmesini içeriyorsa planar değildir.
- **K5** için derecesi ≥ 4 olan köşeler, **K3,3** için derecesi ≥ 3 olan köşeler ana köşe adayı olarak alınır.
- Ana köşe çiftleri önce doğrudan kenarla, olmazsa diğer köşelerden geçen **ayrık yollarla** (DFS + geri izleme) bağlanmaya çalışılır. Ulaşılamayan bir çift varsa BFS ile erkenden budanır.
- İki yapı da ayrı ayrı aranır ve **ortak kenarlar** işaretlenir.
- Her arama için 5 saniyelik bir süre sınırı vardır.

### 2. Hızlı planarlık testi: DMP (`hizliPlanarMi`)
- Önce Euler sınırı uygulanır: E > 3V − 6 ise graf planar değildir.
- Graf, Tarjan algoritmasıyla **2-bağlı bloklara** ayrılır.
- Her blok **Demoucron–Malgrange–Pertuiset** algoritmasıyla test edilir: bir çevrimle başlanır, fragmanlar bulunur ve her adımda en az yüze sığan fragmandan bir yol eklenir.

### 3. Silme optimizasyonu (`silmeOptimizasyonu`)
1. **Alt sınır:** E − (3V − 6), en az 1.
2. **Açgözlü çözüm:** K5/K3,3'ün kenarlarından, tercihen ortak kenarlardan, en yüksek puanlısı silinir. Bu işlem graf planar olana kadar tekrarlanır.
3. **Dal-sınır araması:** Açgözlü çözümden daha az silmeyle bir çözüm aranır. Çözüm alt sınıra eşitse veya bütün dallar tarandıysa sonuç **OPTİMUM** olarak işaretlenir. Süre sınırı 20 saniyedir.

### 4. Kesişmesiz çizim (`planar_cizim.c`)
1. **Üçgenleme:** Graf planar kaldığı sürece yardımcı kenarlar eklenir (önce kısa olanlar) ve graf maksimal planar hale getirilir (E = 3V − 6). Böylece graf 3-bağlı olur.
2. **Dış yüz:** Grafı bölmeyen üçgenler arasından derece toplamı en büyük olanı seçilir.
3. **Tutte yerleşimi:** Dış üçgen konveks bir üçgene sabitlenir. İç köşeler, değişim 0.001 px'in altına inene kadar komşularının ağırlık merkezine taşınır (Gauss–Seidel). Tutte teoremine göre sonuç kesişmesizdir.
4. **Gevşetme:** İtme (k²/d) ve çekme (d²/k) kuvvetleri uygulanır. Yalnızca **kesişme yaratmayan** hareketler kabul edilir.
5. **Sıkışık köşeler:** Bir köşeye veya kenara fazla yakın kalan köşeler için çevrede boş yer aranır.
6. **Sonuç:** Yardımcı kenarlar kaldırılır ve Euler formülüyle (V − E + F = 2) yüz sayısı hesaplanır.

---

## Örnek: K6 − {C-F, D-F}

`ornekler/k6_eksi_iki_kenar.txt` (aynı graf kök dizindeki `graf.txt` dosyasında da var):

- V = 6, E = 13. 13 > 3·6 − 6 = 12 olduğundan graf **planar değil**.
- **K:** K5 = {A, B, C, D, E}, K3,3 = {A, B, E} | {C, D, F}. 6 ortak kenar var: A-C, A-D, B-C, B-D, C-E, D-E.
- **O:** Alt sınır 1. Program **A-C** kenarını öneriyor ve sonuç **OPTİMUM**. (Altı ortak kenardan herhangi birinin silinmesi grafı planar yapar. Diğer kenarların hiçbiri tek başına yetmez.)
- **D:** A-C silindikten sonra E = 12 = 3V − 6 olur, yani graf maksimal planar.
- **Y:** Dış yüz A-B-D seçilir (A-B-E ve B-D-E daha yüksek puanlı ama ayıran oldukları için elenir). Tutte yerleşimi 8 turda yakınsar. Kesişme sayısı **9 → 0** olur. Euler formülüne göre F = 12 − 6 + 2 = 8 yüz vardır.

Diğer örnekler: `ornekler/k5.txt` (K5) ve `ornekler/k33.txt` (K3,3).

---

## Derleme ve çalıştırma

Gerekenler: Windows ve [MSYS2](https://www.msys2.org/) / MinGW-w64 `gcc`.

```bat
build.bat
graf.exe
```

veya doğrudan:

```bat
gcc -O2 -Wall -Isrc src\arayuz.c src\planarlik_kontrol.c src\planar_cizim.c -o graf.exe -mwindows -lgdi32 -luser32 -lm
```

Programın **L** tuşu, çalıştığı klasördeki `graf.txt` dosyasını yükler. Örnek bir grafı açmak için `ornekler/` içindeki dosyayı `graf.txt` adıyla kök dizine kopyalayıp **L** tuşuna basman yeterli.

---

## Graf dosya formatı

```
6                 ← köşe sayısı
A 378 155         ← her köşe için: isim  x  y
B 240 232
...
0 1 1 1 1 1       ← komşuluk matrisi (n satır, n sütun)
1 0 1 1 1 1
...
```

---

## Proje yapısı

```
Planar Graf/
├── src/
│   ├── arayuz.c              Win32 arayüz: çizim, fare/klavye, panel, terminal
│   ├── planarlik_kontrol.c   K5/K3,3 araması, DMP testi, silme optimizasyonu
│   ├── planarlik_kontrol.h
│   ├── planar_cizim.c        Üçgenleme, Tutte yerleşimi, gevşetme, adım kaydı
│   └── planar_cizim.h
├── ornekler/                 Örnek graflar (K5, K3,3, K6 − 2 kenar)
├── docs/                     Ekran görüntüleri
├── graf.txt                  L tuşunun açtığı varsayılan graf
├── build.bat                 Derleme betiği
└── README.md
```

## Sınırlar

- En fazla **26 köşe** (A–Z) desteklenir.
- Büyük graflarda Kuratowski araması 5 saniye, silme optimizasyonu 20 saniye ile sınırlıdır. Süre dolarsa program bunu açıkça yazar ("kesin değil" / "optimum kanıtlanamadı").
# planar_graf
