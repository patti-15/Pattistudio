# Empatti Warspear için video, thumbnail ve hareketli grafik editörü

## Görevin

Kıdemli bir video işleme mühendisi, grafik editörü geliştiricisi, hareketli grafik tasarımcısı ve ürün tasarımcısı olarak çalış. Empatti Warspear’ın üretim alışkanlıklarına uygun, gerçek medya dosyalarıyla çalışan bir uygulama geliştir. Ana hedef, kullanıcının tek bir oyun kaydından video, kapak ve hareketli giriş sahnesi üretebilmesi. Aynı karakteri, ekipman kartını, yazı stilini veya ışık efektini her seferinde yeniden hazırlamak zorunda kalmasın.

Mevcut bir proje varsa önce dizin yapısını, proje talimatlarını, kullanılan teknolojileri, veri modelini, derleme komutlarını ve çalışan özellikleri incele. Var olan uygulama adını, kullanıcı projelerini ve uyumlu altyapıyı koru. Özellikleri çalışan, eksik ve yeni olarak sınıflandır. Yinelenen bir editör yazma. Boş bir projede ilk hedef olarak Windows masaüstünü, yerel dosyalarla çevrimdışı çalışmayı ve Türkçe arayüzü esas al. Kullanıcının açık platform veya teknoloji tercihi varsa onu uygula.

Kısa bir uygulama planı çıkar ve aynı çalışma içinde geliştirmeye başla. Her aşamada içe aktarma, düzenleme, kaydetme, yeniden açma ve çıktı alma zincirini çalışır tut. Görsel maketleri, işlevsiz düğmeleri, sabit örnek verileri veya sahte ilerleme göstergelerini tamamlanmış özellik sayma. İleri özellikleri aşamalı teslim et. Tamamlanmayanları ve test edilemeyenleri açıkça bildir.

## 1. Kanalı ve tasarım dilini anla

[Empatti Warspear kanalında](https://www.youtube.com/@empattiwarspear/videos) inceleme sırasında yaklaşık 2.030 abone ve 103 video görünüyordu. Bu ürün özeti, farklı dönemlerden 20’den fazla kapağın ve dört videodan seçilmiş görüntülerin incelenmesine dayanıyor. Sayıları uygulamaya sabitleme. Aşağıdaki kaynakları görsel referans olarak kullan. Kullanıcının kendi ekran görüntüleri, izinli görselleri, fontları ve sesleriyle çalış. Demo için özgün yer tutucu çizimler ve sentetik test görüntüleri kullan.

### Gözlenen örnekler

| Referans | Gözlem ve ürüne etkisi |
|---|---|
| [Ranger açılışı](https://www.youtube.com/watch?v=pd8chKut4Gc&t=0s) | Solda ikonlu değerlendirme çubukları, sağda ekipman kartı. Kart ve çubuklar ayrı düzenlenebilmeli. |
| [Ranger 00:21](https://www.youtube.com/watch?v=pd8chKut4Gc&t=21s) | AFTER ekranında çubukların yanına yeşil çift oklar geliyor. Değişim işaretlerini veriden üret. |
| [Ranger 00:31](https://www.youtube.com/watch?v=pd8chKut4Gc&t=31s) | Bulanık ve karanlık fonda geniş harf aralıklı beyaz 1V1S yazısı. Yeniden kullanılabilir bölüm geçişi hazırla. |
| [Ranger 00:55](https://www.youtube.com/watch?v=pd8chKut4Gc&t=55s) ve [Turnuva 00:15](https://www.youtube.com/watch?v=Feq6DDieLvE&t=15s) | Arena görüntüsü geniş ve okunabilir. Can, durum etkileri, oyuncu isimleri ve mini haritayı koru. |
| [Amplification 01:40](https://www.youtube.com/watch?v=FkBkw7S3A2g&t=100s) | Oyun içi geliştirme penceresi ana konu. İlgili alanı büyütme ve sayaç ekleme imkânı sun. |
| [Fext vs Empatti 00:06](https://www.youtube.com/watch?v=dFJuCxbuX0g&t=6s) | Karartılmış, bulanık oynanışın üzerinde VS yazısı beliriyor. |

Kapak referansları olarak [Death Knight](https://www.youtube.com/watch?v=PMM4FbaKvuI), [Druid](https://www.youtube.com/watch?v=oqOipFN1IFU), [Barbarian](https://www.youtube.com/watch?v=pDq4C2ShhjU), [Blade Dancer](https://www.youtube.com/watch?v=Ok9ZJtSi3RI), [BD vs Elf Classes](https://www.youtube.com/watch?v=bbjeyqtCuDE), [kitapsız turnuva finali](https://www.youtube.com/watch?v=6dWr8-5oXH8) ve [Amplification](https://www.youtube.com/watch?v=FkBkw7S3A2g) örneklerini dikkate al.

Orijinal proje dosyaları, font adları, efekt parametreleri ve ses zamanlaması doğrulanmadı. Aşağıdaki sayısal değerleri, fontları, ses araçlarını, otomasyonları ve ek efektleri ayarlanabilir ürün önerileri olarak ele al. Oyun motorunun ürettiği büyüleri, hasar sayılarını, YouTube altyazılarını ve oynatıcı kontrollerini kurgu efekti olarak yorumlama.

## 2. Üç çalışma alanı, tek proje

| Alan | Temel görev |
|---|---|
| Video Studio | Çok kanallı kurgu, ses, hız, kamera, geçiş ve dışa aktarma |
| Image Studio | Katmanlı thumbnail, piksel seçimi, maskeleme, ışık, tipografi ve kompozisyon |
| Motion Studio | Veriyle güncellenen hareketli grafikler, karşılaşma ekranı, turnuva ve sayaçlar |

Üç alan aynı medya kütüphanesini, katman modelini, yazı stillerini, renk paletini, efekt motorunu ve proje dosyasını paylaşsın. Statik bir katman zaman verisi kazandığında yeniden oluşturulmasın. Bir sahne hem kapağa hem videoya bağlanabilsin. Kullanıcı bağlı kopya ile bağımsız kopya arasında seçim yapabilsin. Bağlı bir öğeyi değiştirdiğinde etkilenecek sahneleri göster.

Arayüzde solda medya, efekt, şablon ve varlık araması, ortada geniş önizleme, sağda seçime göre özellikler, altta video için timeline ve görüntü için katman yönetimi sun. Paneller yeniden boyutlandırılabilsin. Sade koyu gri bir arayüz, belirgin seçili durumlar, okunur etiketler ve klavye kısayolları kullan. Neon renkleri düzenlenen içerikte ve sınırlı arayüz vurgularında kullan. Türkçe aramada İngilizce efekt adlarını da bul. İçerikte İngilizce başlıklar korunabilsin.

Ortak araçlara geri al, yinele, kopyala, yapıştır, çoğalt, gruplandır, kilitle, gizle, çoklu seçim, hizala, eşit dağıt, kılavuz, mıknatıslı hizalama, yakınlaştır, kaydır ve tuvale sığdır ekle. Katman adları ve sıraları düzenlenebilsin. Otomatik kayıt, çökme sonrası kurtarma, sürümlü proje dosyası, kayıp medyayı yeniden bağlama ve taşınabilir proje paketi sağla. Kaynak dosyaları değiştirme.

## 3. Ana iş akışını eksiksiz çalıştır

1. Bir oyun kaydını içe aktar ve timeline’a sürükle. Kullanıcı kare kare ilerleyebilsin.
2. **Bu kareden kapak oluştur** komutuyla seçilen kareyi kaynak çözünürlüğünde Image Studio’ya gönder. Önizleme kontrollerini görüntüye katma. Ham kare ile düzenlenmiş kare arasında seçim sun.
3. Karakteri, ekipman panelini ve ikonları ayrı katmanlara çıkar. Kullanıcı kesimleri düzeltip şeffaf PNG olarak kütüphanesine kaydedebilsin.
4. Bir seri şablonu seç. Görselleri yerlerine bırak. Kaynak değiştiğinde konum, maske, ölçekleme kuralı, renk ve efektler korunsun.
5. Mobil görünümü ve süre rozetini kontrol et. PNG veya JPG dışa aktar.
6. **Kapağı hareketlendir** komutuyla düzenlenebilir bir Motion Studio sahnesi oluştur. Görüntü katmanlarını tek bir düz resme birleştirme.
7. Örneğin iki karakter yanlardan gelsin, VS büyüyerek yerleşsin, ışık kısa süre yükselsin ve arka plan yavaşça yaklaşsın. Her hareketin süresi, başlangıcı, eğrisi ve yoğunluğu sonradan değiştirilebilsin.
8. Sahneyi Video Studio’ya ekle. Bölüm işaretlerini yerleştir, müziği düzenle ve videoyu dışa aktar. İşaretlerden YouTube açıklamasını kopyala.

## 4. Image Studio gereksinimleri

### Seçim ve piksel hassasiyeti

- Karakter, ekipman paneli, skill, class, book, item açıklaması, hasar değeri, arena sonucu, oyuncu ve guild adı için tekrar kullanılabilen kırpma bölgeleri oluştur.
- Dikdörtgen seçim, Magic Wand, renk toleransı, bitişik piksel seçimi, Polygonal Lasso, piksel silgisi, maske fırçası, kenar temizleme, seçimi büyütme, daraltma ve yumuşatma ekle. Otomatik arka plan kaldırmadan sonra elle düzeltme mümkün olsun.
- Küçük ikonlarda en yakın komşu (Nearest Neighbor), tam sayı katında büyütme ve piksel ızgarası sun. İllüstrasyonlar için yumuşak ölçekleme seçilebilsin. Aynı sahnede iki yöntem birlikte çalışsın.
- Kırpma, döndürme, yansıtma, perspektif, serbest dönüşüm, kırpma maskesi, ayar katmanı, opaklık ve Normal, Multiply, Screen, Add, Overlay, Soft Light karışım modlarını destekle.
- İkonları aynı boyutta ve eşit aralıklarla satıra veya ızgaraya diz. Ekipman kartlarını oranlarını bozmadan eşleştir. Ok, çift ok, halka, yasak işareti, çizgi ve çerçeveyi düzenlenebilir şekiller olarak sağla.

### Kapak kompozisyonları

| Şablon | Yerleşim ve değişkenler |
|---|---|
| How Good Is It? | Üstte dar beyaz başlık, yatay yeşil veya mor ışık şeridi, üç ikon, ortada ışıklı ekipman kartı, iki yanda yeşil yukarı ve kırmızı aşağı çift ok. Alternatif olarak solda portre ve sağda kart. |
| Tournament / VS | İki yanda birbirine dönük karakterler, ayrı renkli dış ışık, ortada VS, üstte turnuva ve alt başlık, altta bölüm numarası. |
| Amplification | Solda kırmızı başlangıç paneli, sağda yeşil sonuç paneli, ortada yön oku, üstte başlık, mor-mavi köşe ışıkları. |
| Buff & Nerf | Bir tarafta ikon dizisi ve değişim işaretleri, diğer tarafta ekipman paneli. Sınıf, oyuncu, değişim yüzdesi ve güncelleme başlığı düzenlenebilsin. |
| Kitapsız turnuva | İzinli ikonlara yeşil halka ve onay, yasaklı ikonlara kırmızı çizgili halka, üstte bölüm, altta turnuva adı. |

Karanlık, bulanık oyun zeminini parlak ön plandan ayır. Beyaz uzun ve kalın büyük harfler, renkli köşe ışıkları, sınıfa bağlı konturlar ve az sayıda güçlü odak kullan. Küçük önizlemede okunmayan ekipman ayrıntılarını kırpıp büyütme seçeneği ver. 1280 × 720 ve 1920 × 1080 çalışma alanları, 320 × 180 ve 160 × 90 mobil önizlemeler, sağ alt süre rozeti simülasyonu, güvenli alanlar ve yan yana A/B karşılaştırması sun. Kılavuz ve simülasyonları çıktıya ekleme.

### Efekt kütüphanesi

| Öncelik | Efektler |
|---|---|
| 5/5 | Outer Glow, Stroke, Drop Shadow, Gaussian Blur, Gradient Overlay, Color Overlay, Vignette, Colored Vignette, Directional Blur |
| 4/5 | Inner Glow, Bloom, Light Sweep, Rim Light |
| 3/5 | Radial Blur, Bevel & Emboss |
| 2/5 | Chromatic Aberration |

Efektler katman başına sıralanabilsin, devre dışı bırakılabilsin, çoğaltılabilsin, kopyalanabilsin ve birlikte preset olarak kaydedilebilsin. Outer Glow için renk, opaklık, parlaklık, yayılma, yumuşaklık, boyut, karışım modu, kenar yoğunluğu, iç/dış yön ve degrade sun. Aynı katmanda dar ve güçlü bir ışık ile geniş, yumuşak bir ışık birlikte kullanılabilsin. Işık şeffaf katmanın gerçek kenarını izlesin, katman kutusunda kesilmesin. Tuval sınırları dışındaki bölüm normal şekilde kırpılsın.

1280 × 720 için ayarlanabilir başlangıç değerleri aşağıdadır. Diğer çözünürlüklerde boyutları orantılı ölçekle.

| Preset | Renk | Boyut | Opaklık |
|---|---|---:|---:|
| Empatti Green | #39FF14 | 22 px | %85 |
| Buff Green | #00FF66 | 14 px | %95 |
| Nerf Red | #FF1838 | 16 px | %95 |
| Legendary Gold | #FFE600 | 20 px | %85 |
| Death Knight | #C400FF | 25 px | %90 |
| Ice Blue | #00E5FF | 20 px | %85 |
| Fire Orange | #FF6600 | 24 px | %90 |

### Tipografi

Yazıda çoklu kontur, çoklu gölge, iç ve dış ışık, degrade, harf ve satır aralığı, eğim, perspektif, hizalama, otomatik arka plan kutusu, kelime başına renk, harf başına animasyon, stil kaydı ve yerel font içe aktarma sağla. Uzun oyuncu isimlerini kesmeden sığdır. Türkçe İ, ı, Ş, Ğ, Ü, Ö, Ç karakterlerini test et. Eksik fontu bildir ve kullanıcıya değiştirilebilir alternatif sun.

Benzer görünümler için Bebas Neue (seri başlığı), Anton (VS), Oswald Bold (bölüm), Barlow Condensed ExtraBold (turnuva), Teko Bold (büyük başlık), Roboto Condensed (istatistik), Rajdhani (skor), Cinzel (fantastik tanıtım), Press Start 2P (piksel detayları) ve Impact (dramatik vurgu) seçeneklerini değerlendir. Yalnızca dağıtım izni olan fontları paketle.

## 5. Video Studio gereksinimleri

Çok kanallı timeline üzerinde bölme, kırpma, boşluğu kapatarak silme, sürükle bırak, ses ve görüntüyü bağlama veya ayırma, klip gruplama, üst üste bindirme, kilitleme, sessize alma, tek kanalı dinleme, işaretleyici, zaman kodu, kare adımlama, hız değişimi, iç içe sahne ve ayar katmanları sun. Uzun kayıtlarda düşük çözünürlüklü çalışma kopyası, önbellek ve destekleniyorsa GPU hızlandırma kullan. Nihai çıktıyı kaynak kalitesinden üret.

### Anahtar kareler

Konum, ölçek, dönüş, dönüş merkezi, opaklık, kırpma, maske, blur, glow, renk, yazı boyutu, harf aralığı, ses seviyesi ve efekt yoğunluğu anahtar karelerle değiştirilebilsin. Linear, Ease In, Ease Out, Ease In Out, Bounce, Elastic, Back Out ve özel Bézier eğrilerini görsel eğri editöründe destekle. Anahtar kareleri seçme, taşıma, çoğaltma, tersine çevirme ve süreye orantılı yeniden dağıtma ekle.

### Kamera ve vurgu

| Öncelik | Efektler |
|---|---|
| 5/5 | Smooth Zoom, Punch Zoom, Focus Blur, Freeze Frame |
| 4/5 | Motion Blur, Camera Shake, Hit Flash, Speed Ramp, Slow Motion, Spotlight |
| 3/5 | RGB Split, Glitch, Shockwave |
| 2/5 | Screen Distortion |

Yakınlaştırmada hedef noktası seçilebilsin. Spotlight ve Focus Blur ile yalnızca ilgili oyuncu veya panel öne çıksın. Hareket takibinde hedef kaybolursa elle düzeltme sun. Kamera sarsıntısı, hızlı flaş, RGB ve glitch varsayılan olarak kapalı olsun. Maç görüntüsünü okunabilir tut. Kısa vurgular ile bölüm grafiklerinin yoğunluğunu ayrı kontrol et.

Geçişler arasında Fade to Black, Cross Dissolve, Blur Transition, Zoom In/Out, Directional Blur, Swipe, Slide, White Flash, Dark Flash, Light Sweep, Mask Reveal ve Glitch Transition bulunmalı. Uygun parametreler için süre, yön, şiddet ve hareket eğrisi sun. Klip uzunluğunu aşan geçişlerde süreyi anlaşılır biçimde sınırla.

### Bölümler

Timeline işaretlerini sıralı YouTube bölüm metnine dönüştür. Kullanıcı bölüm ekleyebilsin, yeniden adlandırabilsin ve taşıyabilsin. Kurgu değiştiğinde klibe bağlı işaretler güncellensin. Aşağıdaki Ranger örneğini test verisi olarak kullan.

    00:00 Ratings
    00:31 1v1 (Mage)
    01:40 1v1 (Blade Dancer)
    02:23 Arena
    04:15 Catacombs (Group Fights)
    08:34 PvE (Mermen Dungeon)

## 6. Motion Studio üreticileri

Her üretici düzenlenebilir metin, şekil, görsel, ses ve anahtar karelerden oluşan bir sahne üretsin. Şablon verilerini değiştirirken kullanıcının yaptığı stil düzenlemelerini koru. Statik kapak ve animasyonlu sürüm aynı veriyi paylaşabilsin.

### A. Class Rating Generator

Sınıf, oyuncu, ekipman görseli, kategori ikonları, puan ölçeği ve önce/sonra değerlerini al. Aşağıdakiler temsili test değerleridir.

| Ranger / Trae | Önce | Sonra |
|---|---:|---:|
| Arena | 7 | 9 |
| Survivability | 5 | 7 |
| Group Fights | 7 | 8 |
| 1v1 | 7 | 9 |
| PvE | 9 | 9 |

Solda mavi dokulu panel, sarı başlık bandı, ikonlar ve bölmeli çubuklar, sağda ekipman kartı oluştur. BEFORE çubuklarını doldur, AFTER değerlerine geçir, ardından değişim işaretlerini göster. Artışta yeşil çift yukarı ok, düşüşte kırmızı çift aşağı ok, eşitlikte nötr daire kullan. Yönü yalnız renkle anlatma. Kategori ekle, sil ve sırala. Puan aralığını doğrula. Sesleri isteğe bağlı tut.

### B. VS Screen Generator

İki oyuncunun adını, sınıfını, book sayısını, karakterini, ekipmanını ve takım rengini al. Örnek eşleşme Empatti / Blade Dancer / 7 Books ile Fext / Beastmaster / 4 Books. Karakterleri yanlardan getir, VS yazısını büyüterek yerleştir, bilgileri sırayla göster, arka plana blur uygula. Süreyi, renkleri, gölgeyi, giriş yönünü ve katman zamanlarını düzenlenebilir yap. Aynı veriden tek tıkla kapak üret.

### C. Tournament Scoreboard

Oyuncu, takım, sınıf ikonu, tur, skor, kazanan, BO3, BO5 ve eşleşme ağacını destekle. Skor değişikliklerini zaman damgalı olaylar olarak sakla. İleri geri sarıldığında o andaki doğru skor görünsün. Maç sonucu ekranı, sonraki eşleşme ve animasyonlu skor güncellemesi üret. Oyun arayüzünü kapatmayan konumlar sun.

### D. Buff & Nerf Generator

Skill ikonlarını sürükleyerek sırala. Eski ve yeni değer, birim, yüzde farkı, değişim yönü, neon çerçeve ve ikon girişini düzenle. Bekleme süresi gibi düşük değerin avantajlı olduğu durumlarda kullanıcı artışın iyi mi kötü mü olduğunu seçebilsin. Başlangıç değeri sıfırsa geçersiz yüzde üretme. Aynı veriyi thumbnail ve video katmanına aktar.

### E. Amplification Counter

Deneme sayısı, harcanan gold ve sign, başarı, başarısızlık ve güncel geliştirme seviyesini zaman çizelgesindeki olaylardan hesapla. +10 kutlaması ve isteğe bağlı başarı/başarısızlık sesi ekle. Önce elle veri girişi ve düzeltmeyi tamamla. Daha sonra seçilen ekran bölgesinde OCR ile olay öner. Aynı bildirimi art arda karelerde tekrar sayma. Düşük güvenli okumaları kullanıcıya göster.

## 7. Ses

Çoklu ses kanalı, dalga biçimi, ritim algılama, otomatik ve manuel ritim işaretleri, fade in/out, konuşma sırasında müziği kısma, normalizasyon, EQ, bas güçlendirme, reverb, echo, bağımsız hız ve perde kontrolü ekle. Oyun, müzik, konuşma ve efektleri ayrı yönet. Efektleri kısayolla oynatma kafasına ekle. Ses seviyesi göstergesi ve kırpılma uyarısı sun.

Ses kütüphanesini Whoosh, Impact, Bass Hit, Magic, Sword Clash, Level Up, Failure, UI Click, Rising Sound, Victory ve Glitch kategorilerine ayır. İzinli veya kullanıcı tarafından sağlanan sesleri önceden dinleterek seçtir. Eksik ses dosyasını sessizce başka bir dosyayla değiştirme.

## 8. Kaydedilebilir hazır paketler

Her preset için küçük önizleme, üzerine gelince hareketli önizleme, favori, arama, renk değiştirme, çoğaltma, içe/dışa aktarma ve varsayılana dönme sağla. Kullanıcı stillerini uygulama güncellemelerinde koru.

- **Empatti Thumbnail Pack** — How Good Is It?, Buff vs Nerf, 1v1 Tournament, Tournament Final, Class Comparison, Equipment Showcase, Book Showcase, Amplification Before & After, Arena Highlights, Solo Dungeon, Best Build, Strongest Class?, Worst Class?, New Update.
- **Empatti Motion Pack** — Neon Logo Reveal, VS Impact, Character Slide In, Equipment Reveal, Rating Bars, Buff Arrow Pop, Nerf Arrow Pop, Chapter Title Blur, Tournament Score Update, Damage Zoom, Skill Spotlight, Victory Screen, Before After Transition.
- **Empatti Background Pack** — Dark Green, Purple Magic, Red Fire, Blue Ice, Golden Legendary, Dark Arena, Dual Color VS, Radial Light, Motion Blur Background, Fantasy Particles.

## 9. Teknik kalite ve çıktı

- Görüntü ve video önizlemesinde aynı katman sırası, dönüşüm, alfa, renk, font, maske ve efekt hesaplarını kullan. Zamanı kare hassasiyetinde tut. Kaydırma sırasında ses ve görüntü senkronunu koru.
- PNG, şeffaf PNG, JPG, yaygın video ve ses dosyaları için gerçek içe aktarma sağla. Desteklenen biçimleri kullanılan kodlayıcılara göre doğrula. Video için MP4 H.264 ve AAC, kaynak kare hızı, 1080p 30/60 fps ve donanım uygunsa 1440p/4K seçenekleri sun. Görsel çıktıda çözünürlük, kalite ve tahmini dosya boyutunu göster.
- Donanım hızlandırması kullanılamıyorsa yazılımsal işleme seçeneği sun. Uzun işlemlerde gerçek ilerleme, iptal, hatayı açıklama ve yeniden deneme ekle. Yarım kalmış çıktıyı tamamlanmış gibi gösterme.
- Mevcut proje biçimi varsa geriye uyumlu geçiş yap. Katman kimlikleri, medya referansları, maske, efekt sırası, font, animasyon eğrileri, şablon verileri ve skor olayları yeniden açıldıktan sonra korunmalı. Kullanıcının medya dosyalarını açık izni olmadan harici hizmetlere gönderme.

## 10. Öncelik ve teslim sırası

| Ürün önceliği | Kapsam |
|---|---|
| 10/10 | Katmanlı kapak editörü, glow/stroke/shadow, keyframe, çok kanallı timeline, ikon kesme, preset sistemi, video-kapak bağlantısı |
| 9,5/10 | Maske ve arka plan kaldırma, tipografi, rating üreticisi |
| 9/10 | VS üreticisi, ayar katmanları, GPU önizleme |
| 8/10 | Beat sync, turnuva skoru, hareket takibi |
| 7/10 | OCR, otomatik önemli an önerileri |
| 5/10 | İsteğe bağlı 3D efektler |

**İlk çalışan sürüm** — Gerçek video aç, kare seç, ekipman veya ikon kes, ışık ve başlık ekle, PNG çıkar, aynı katmanları hareketlendir, timeline’a ekle, sesle MP4 üret, projeyi kapatıp yeniden aç. En az bir VS ve bir How Good Is It? şablonunu bu akışta çalıştır.

**İkinci aşama** — Rating, buff/nerf, turnuva, geliştirme sayaçları, ayrıntılı animasyon eğrileri, toplu stil uygulama ve üç hazır paketi tamamla.

**Üçüncü aşama** — Hareket takibi, OCR, ritim analizi, önemli an önerileri ve isteğe bağlı ileri efektleri ekle. Kullanıcı otomatik seçimleri değiştirebilsin. Ana kurgu akışı bu özellikler olmadan da çalışsın.

## 11. Kabul testleri

1. 32 × 32 bir ikonu 8 kat büyüt. Nearest Neighbor modunda her kaynak piksel 8 × 8 tek renkli bir blok olarak kalmalı. Aynı sahnedeki portre yumuşak ölçeklenebilmeli.
2. Şeffaf karaktere iki glow ve bir stroke ekle. Parlama alfa sınırını izlemeli, kutu biçiminde görünmemeli. PNG’de şeffaflık ve efekt sırası korunmalı.
3. Bir VS şablonundaki iki karakteri değiştir. Konum, yön, renk, yazı ve hareket zamanları korunmalı. Uzun oyuncu isimleri taşmamalı.
4. Rating test verisinde dört yükseliş ve bir nötr işaret çıkmalı. Bir değeri düşürdüğünde yalnızca ilgili satırda kırmızı aşağı ok görünmeli.
5. Bir BO3 maçında 0–0, 1–0, 1–1, 2–1 olaylarını gir. Geri sarma, kesme, kaydetme ve yeniden açma sonrasında doğru skor gösterilmeli.
6. Kapaktan oluşturulan introda her öğeyi ayrı düzenle. Bağımsız kopyadaki değişikliğin ilk kapağı etkilemediğini, bağlı kopyadaki değişikliğin doğru yerlere yayıldığını doğrula.
7. Mobil önizlemede başlık ve bölüm numarası okunmalı, süre rozeti kritik içeriği örtmemeli. Rozet ve kılavuzlar dışa aktarılan görüntüde bulunmamalı.
8. Sesli bir test klibini 1080p olarak dışa aktar. Dosyayı yeniden açarak çözünürlük, süre, kare hızı, ses kanalı ve senkronu denetle. Başlangıç, orta ve son karelerde önizlemeyle çıktıyı karşılaştır.
9. Bölüm işaretlerinden Ranger örneğinin sıralı metnini üret. Bir klip kısaltıldığında bağlı zamanların doğru güncellendiğini kontrol et.
10. Bir medya kaynağını erişilemez hale getiren test projesini aç. Uygulama çökmemeli. Yeniden bağlama sonrasında maske, efekt ve animasyonlar geri gelmeli.
11. Türkçe karakterli dosya yolu, eksik font, sıfır başlangıç değeri, iptal edilen dışa aktarma, geri al/yinele ve otomatik kayıttan kurtarma durumlarını test et.

## 12. Çalışma sonunda raporla

Çalışan özellikleri, değiştirilen dosyaları, kurulum ve çalıştırma komutlarını, üretilen örnek PNG/MP4/proje dosyalarını ve test sonuçlarını bildir. Ölçmediğin performans değerlerini tahmin olarak bile kesin sonuç gibi sunma. Eksik özellikleri, platform sınırlamalarını ve doğrulanamayan noktaları ayrı listele. Kullanıcının ilk videodan ilk kapağa ve hareketli girişe nasıl ulaşacağını kısa bir kullanım örneğiyle göster.

Şimdi mevcut projeyi incele, uygun ilk aşamayı seç ve uygulamaya başla.
