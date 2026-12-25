# Kullanım kılavuzu

Kamera açıldıktan sonra tarayıcıdan `http://KAMERA_IP/` adresini açın. İki ekran vardır: **izleme** ve **Wi-Fi kurulumu**.

## 1. İzleme ekranı

![Masaüstü panel](../assets/images/panel-desktop.png)

### Görüntü ve durum

- Görüntü, kamera içindeki JPEG kodlayıcıdan gelen son karedir. Panel kareyi indirir indirmez yenisini ister; bağlantı koparsa 1,2 saniyede bir yeniden dener.
- Sol üstteki **Canlı / Bekliyor** rozeti yayın durumunu, sağ üstteki saat kameraya bağlanan tarayıcının saatini gösterir.
- Sol alttaki **Yenile** düğmesi yayını ve durumu hemen yeniler.
- Alt çubukta etkin çözünürlük (`1080p` gibi), bağlantı durumu ve tarih görünür.

### Araçlar

| Düğme | Ne yapar? | Ayrıntı |
|---|---|---|
| **Fotoğraf çek** | Son kareyi `C201-<zaman>.jpg` olarak indirir | Yalnızca yayın canlıyken etkindir |
| **Tam ekran** | Görüntü alanını tam ekran yapar | `Esc` veya tekrar basma çıkarır |
| **Ses kapalı / açık** | Kameradan canlı dinleme | 16 kHz mono PCM; tarayıcı ses izni isteyebilir; sekme gizlenince kapanır |

### PTZ — kamera yönü

![PTZ demosu](../assets/gifs/ptz-demo.gif)

- Dört yön düğmesine **basıldığı anda** hareket başlar; basılı tutarken panel 200 ms'de bir aynı yönü tazeler.
- Parmak/fare kalktığında, düğme odağı kaybolduğunda, pencere gizlendiğinde veya sayfa kapandığında **hemen `S` (dur)** gönderilir.
- Klavyede `← ↑ → ↓` tuşları da aynı işi yapar (metin kutusu odaklı değilken).
- Dokunmatik ekranda düğmeye kısa dokunma ~110 ms hareket ettirir; basılı tutmak sürekli harekettir.
- Motor yardımcısı 500 ms komut gelmezse kendini durdurur; panel 200 ms tazelemeyle bu süreyi aşmaz.

Hız seçimi panelde ayrı bir düğme olarak yer almaz; varsayılan hız `/mnt/data/c201.ptzspeed` dosyasından okunur. Geliştirme/ölçüm için API'den `POST /speed` veya `POST /ptz` ile ikinci karakter verilebilir. En hızlı güvenilir seviye `d`'dir; `e..h` seviyelerinde hareket gözlenmedi. Ayrıntı: [API.md](API.md).

> Mekanik sınırlara dayanmak görüntünün kararmasına yol açabilir. Uzun süre aynı yöne basmayın; gerekirse çözünürlük değiştirip kamerayı yeniden başlatın veya ters yöne hareket ettirin.

## 2. Gece görüşü ve gece lambası

![Mod ve lamba demosu](../assets/gifs/modes-demo.gif)

### Modlar

| Düğme | Mod | Davranış |
|---|---|---|
| **Otomatik** | `mode=2` | AE parlaklık/pozlama bilgisine göre gece/gündüz geçişi yapar; histerezis, sayım ve 20 saniyelik geçiş bekleme süresi vardır. Açılıştan sonra sensörün oturması için bir kez tam gündüz/gece çevrimi yapar. |
| **Gündüz** | `mode=0` | Gündüz filtresi; IR lamba kapatılır. |
| **Gece** | `mode=1` | Gece modu; IR lamba açılır. |

Seçim `/mnt/data/c201.mode` dosyasına yazılır ve açılışta geri yüklenir. Sağ üstteki küçük etiket (`Gece` / `Gündüz`) sensörün o anki durumunu gösterir.

### Gece lambası (IR LED)

- **Gece lambası** düğmesi ön IR LED'i (GPIO60) açar/kapatır; durum `/mnt/data/c201.lamp` dosyasında kalıcıdır.
- Mod değişince lamba moda göre güncellenir: Gündüz → kapalı, Gece → açık, Otomatik → gecenin durumuna göre.
- Düğmeyle elle aç/kapa yapmak mod tercihini değiştirmez; bir sonraki mod geçişine kadar geçerli olur.

### Durum LED'leri

`c201web` açılışta GPIO80'i 1 (sarı), GPIO81'i 0 (mavi) yapar. `/state` içindeki `g60`, `g80`, `g81` alanları gerçek GPIO değerlerini döndürür. Yazılımda doğru değerler görünmesine rağmen ön LED/IR ışığı fiziksel olarak yanmıyorsa cihaz açılırken ön LED/IR kartının konnektörü veya flex kablosu yerinden çıkmış olabilir; donanım bağlantısını kontrol edin.

## 3. Çözünürlük

- Seçenekler: **1920×1080**, **1280×720**, **960×540**, **640×360**.
- Seçim değiştirilince `POST /res` çağrılır; panel “Kamera yeniden başlıyor…” mesajıyla yayını duraklatır (45 saniyeye kadar bekler).
- Yeni çözünürlük `/mnt/data/c201.try` dosyasına yazılır ve kamera yeniden başlar. Açılışta yeni yükseklikle en az **5 JPEG kare** alınırsa `/mnt/data/c201.height` dosyasına kalıcı yazılır.
- 13 saniye içinde kare gelmezse kamera eski kayıtlı yüksekliğe geri döner. Kayıtlı yükseklik de açılamazsa 360p'ye düşülür.

## 4. Wi-Fi kurulum ekranı

![Wi-Fi kurulum demosu](../assets/gifs/setup-demo.gif)

Kamera kayıtlı ağına bağlanamazsa veya 15 basışla sıfırlanırsa `c201-wifi` kurulum AP'sini açar:

- **Adres:** `192.168.1.1`
- **Ağ:** `c201-wifi` (WPA2-PSK, 2,4 GHz)
- **Parola:** `src/ap.conf` içinde belirlediğiniz değer

Ekran öğeleri:

| Öğe | Açıklama |
|---|---|
| **Anonsu sustur** | Kurulum oturumu boyunca sesli anonsları kapatır (`POST /mute`). |
| **Yakındaki ağlar** | `wpa_cli scan_results` sonucu; güçlü sinyal üstte. 2,4 GHz ağları listelenir. |
| Ağ satırı | Tıklayınca SSID alanına yazar; açık ağlarda “Açık”, diğerlerinde Güçlü/Orta/Zayıf etiketi görünür. |
| **Ağ adı** | Listeden seçilebilir veya elle yazılabilir (1–32 bayt). |
| **Wi-Fi parolası** | Açık ağlarda boş bırakılır; kapalı ağlarda 8–63 bayt. Göz düğmesi parolayı gösterir/gizler. |
| **Bağlan** | `POST /join` ile `ssid\nparola` gönderir; kamera kaydı dener. |

Bağlantı akışı:

1. **Bağlan**'a basınca kamera AP ve DHCP hizmetini durdurur, `wpa_supplicant` ile seçilen ağa bağlanır ve DHCP ile IP alır.
2. Başarılıysa ağ bilgisi `/mnt/data/c201.net` dosyasına yazılır, kurulum işaretleri ve `/tmp/mute` temizlenir, kamera normal yayına geçer.
3. Başarısızsa kamera tekrar ağları tarar ve `c201-wifi` AP'sini açar; panelde “Bağlanamadım. Ağ adını ve parolayı kontrol et.” mesajı görünür.
4. Kurulum sırasında telefonunuzu da seçtiğiniz ev ağına bağlayıp yönlendiricinin kameraya verdiği IP'yi açın. IP'yi yönlendirici arayüzünden veya yerel ağ taramasından öğrenebilirsiniz.

Kurulum modundayken normal izleme ve PTZ/lamba uçları kapalıdır. Kurulum ağı parolası imaj içinde sabittir; 15 basışla sıfırlama bu parolayı değiştirmez.

## 5. Fiziksel sıfırlama — 15 basış

Kamera çalışırken cihaz butonuna (GPIO44) **2 saniyeden kısa aralıklarla 15 kez** basın:

1. `c201web` buton girişini 25 ms debounce ile okur; ardışık basışları sayar.
2. 15. basışta `/mnt/data/c201.net`, `/tmp/trial`, `/tmp/sta.conf` silinir; `/mnt/data/c201.reset` yazılır ve kamera yeniden başlar.
3. Açılışta `c201net`, sıfırlama işaretini görüp kayıtlı ağa bağlanmaz; ağları tarar ve `c201-wifi` AP'sine geçer.
4. Yeni ağ başarıyla kaydedilince `/mnt/data/c201.reset` silinir.

`/state` içindeki `btn` ham buton değerini, `bn` ise mevcut ardışık basış sayacını gösterir. Sıfırlama sırasında kamera kapanıp açılacağı için panel birkaç saniye bağlantı kaybeder.

## 6. Sesli anonslar

| Durum | Anons |
|---|---|
| Kurulum AP'si açık, bağlı telefon yok | 15 saniyede bir klip 0 (kısa kurulum anonsu) |
| Kurulum AP'si açık, telefon bağlı | 15 saniyede bir klip 1 (adres cümlesi) |
| Ev Wi-Fi'ye ilk bağlantı | “Adres” + IP adresi rakamları; 3 kez, 15 saniye arayla |
| Kurulumda **Anonsu sustur** | `/tmp/mute` oluşturulur; kurulum anonsları çalınmaz |

- Ses seviyesi, PCM örnekleri yarıya ölçeklenerek (`s/2`) düşürülmüştür.
- IP adresi okunurken noktalar kısa duraklamaya dönüşür, rakamlar tek tek okunur.
- `/etc/ip.ulaw` yoksa veya bozuksa anons sessizce devre dışı kalır; panel çalışmaya devam eder.
- `tools/build_voice_pack.py` ile kendi metinlerinizi içeren paket üretilebilir.

## 7. Kalıcı ayarlar ve geçici işaretler

| Yol | Anlamı |
|---|---|
| `/mnt/data/c201.net` | Kayıtlı Wi-Fi ağı (`wpa_supplicant` ağ bloğu) |
| `/mnt/data/c201.reset` | 15 basış sıfırlama işareti; sonraki açılışta AP'ye zorlar |
| `/mnt/data/c201.mode` | Gece görüşü tercihi: 0 gündüz, 1 gece, 2 otomatik |
| `/mnt/data/c201.lamp` | IR lamba durumu: 0/1 |
| `/mnt/data/c201.height` | Kayıtlı çözünürlük yüksekliği (360/540/720/1080) |
| `/mnt/data/c201.try` | Denenen yeni çözünürlük; başarılı açılışta silinir |
| `/mnt/data/c201.ptzspeed` | Varsayılan PTZ hız seçici karakteri |
| `/tmp/setup` | Kurulum AP modu etkin |
| `/tmp/client` | Kurulum AP'sine bağlı istemci var |
| `/tmp/online` | Ev Wi-Fi bağlantısı tamamlandı (DHCP) |
| `/tmp/trial` | Kurulum ekranından denenen yeni Wi-Fi ağı |
| `/tmp/mute` | Kurulum anonsları susturuldu |
| `/tmp/badwifi` | Son Wi-Fi denemesi başarısız |

Bu dosyalar `umask 077` ile yazılır. Ayar dosyalarını silmek ilgili ayarı varsayılana döndürür (`ptzspeed` varsayılanı kodda `7`, `mode` varsayılanı `2`, `height` varsayılanı `360`).

## 8. Yerel kullanım sınırları

- Panel HTTP üzerinden parolasız çalışır; aynı ağdaki herkes erişebilir. Güvenilmeyen ağlara açmayın.
- Kurulum AP'si 2,4 GHz'e odaklıdır; 5 GHz ağlarını listelemez.
- Aynı anda tek panel oturumu zorunlu değildir, ancak çok sayıda eşzamanlı istemci kameranın küçük işlemcisini yorabilir.
- Kamera üzerindeki mikrofon/ses donanımı ve IR/durum LED'leri donanım bağlantılarına bağlıdır; yazılımsal durum `/state` ile doğrulanabilir.
