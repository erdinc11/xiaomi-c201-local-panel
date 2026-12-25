<div align="center">
  <img src="assets/images/banner.png" alt="Xiaomi C201 Local Camera Panel" width="100%">

  <h1>Xiaomi C201 · Local Camera Panel</h1>

  <p><strong>Bulutsuz, hesapsız ve tamamen yerel ağda çalışan modern kamera paneli.</strong><br>
  1080p canlı görüntü, tepkisel PTZ, gece görüşü, IR lamba, Wi-Fi kurulum AP'si ve sesli anons — tek bir web arayüzünde.</p>

  <p>
    <img alt="100% Local" src="https://img.shields.io/badge/100%25-Yerel-171717?style=flat-square">
    <img alt="C201" src="https://img.shields.io/badge/Xiaomi-C201-171717?style=flat-square">
    <img alt="1080p JPEG" src="https://img.shields.io/badge/1080p-JPEG-171717?style=flat-square">
    <img alt="MIT License" src="https://img.shields.io/badge/Lisans-MIT-171717?style=flat-square">
  </p>
</div>

> **Not:** Bu dal yalnızca Türkçe dokümantasyon içindir. Firmware arayüzü ve ana proje (`main` dalı) tamamen İngilizcedir; arayüzdeki düğme adları İngilizce olabilir.
> İngilizce sürüm: [main dalı](https://github.com/erdinc11/xiaomi-c201-local-panel)

---

## Neden bu proje?

Xiaomi Smart Camera C201, hesaplı ve bulut bağlantılı bir kamera olarak geliyor. Bu proje, cihazı **kendi donanımı üzerinde çalışan bağımsız bir yerel kameraya** dönüştürüyor: kamera kendi Wi-Fi ağına bağlanır, kendi web panelini sunar ve görüntü/kontrol trafiği yalnızca yerel ağda kalır. Amaç, eski bir kamerayı bulut hesabına ihtiyaç duymadan tekrar kullanılabilir tutmak ve elektronik atığa dönüşmesini önlemek.

- **Kamera içinde tek ikili:** `c201web` (C, statik ARM) HTTP sunucusu, kamera, PTZ, lamba, Wi-Fi ve anonsu yönetir.
- **Dış sunucu yok:** go2rtc, bulut köprüsü, hesap veya internet bağlantısı gerekmez.
- **SD kart gerekmez:** Firmware güncellemesi UART + U-Boot üzerinden yapılır.
- **Sıfırlamaya dayanıklı:** Wi-Fi ayarları `/mnt/data` bölümünde kalır; kurulum ağı parolası imaj içinde sabittir.

> **Hedef donanım:** Xiaomi Smart Camera C201 · `C201-MAIN-01A-2` / `028005031` · SigmaStar SSC372 · SC2336P sensör · ATBM6062 Wi-Fi. Başka kamera sürümlerinde denemeyin.

---

## Özellikler

| | |
|---|---|
| **Canlı görüntü** | Kamera içi JPEG akışı: 1080p (1920×1080), 720p, 540p, 360p. Tarayıcıda gecikmesiz `fetch` döngüsü. |
| **PTZ kontrol** | Dört yön, basılı tutunca 200 ms'de bir tazeleme, bırakınca anında duruş. Klavye okları ve dokunmatik destek. Overclock hız seviyeleri. |
| **Gece görüşü** | Gündüz / Gece / Otomatik; otomatik mod AE bilgisine göre histerezisli geçiş yapar. |
| **IR gece lambası** | GPIO60 üzerinden aç/kapa; modla senkron ve cihazda kalıcı. |
| **Wi-Fi kurulumu** | Telefonla bağlanılan `c201-wifi` kurulum AP'si (`192.168.1.1`), ağ tarama, WPA2 bağlantısı ve otomatik STA geçişi. |
| **Fiziksel sıfırlama** | Cihaz butonuna 2 saniye arayla 15 basış → kayıtlı ağ silinir, kamera kurulum AP'sine döner. |
| **Sesli anons** | Kurulum ağında kısa anons/adres cümlesini, online bağlantıda IP adresini Türkçe sesle anons eder; susturma düğmesi vardır. |
| **Sesli dinleme** | Mikrofon isteğe bağlı açılır; 16 kHz PCM Web Audio ile çalınır. |
| **Fotoğraf & tam ekran** | Son kareyi indirir; tam ekran görünüm. |
| **Modern arayüz** | `#171717` tabanlı nötr gri palet, masaüstünde 100dvh içine kaydırmasız sığan iki ekran, mobil uyumlu düzen. |
| **Hafif yönetim** | API üzerinden durum, çözünürlük, mod, lamba, hız ve anons kontrolü. |

---

## Ekran görüntüleri

| Masaüstü — Gündüz | Gece görüşü + IR lamba |
|:---:|:---:|
| ![Masaüstü panel](assets/images/panel-desktop.png) | ![Gece modu](assets/images/panel-night.png) |

| Wi-Fi kurulum ekranı | Mobil görünüm | Mobil kurulum |
|:---:|:---:|:---:|
| ![Kurulum ekranı](assets/images/panel-setup.png) | ![Mobil panel](assets/images/panel-mobile.png) | ![Mobil kurulum](assets/images/panel-setup-mobile.png) |

> Ekran görüntülerindeki kamera sahnesi, gizlilik dostu bir illüstrasyondur; gerçek kamera kaydı içermez.

---

## Animasyonlu demolar

### PTZ — basılı tut, anında dur

![PTZ demosu](assets/gifs/ptz-demo.gif)

### Gece / gündüz / otomatik + IR lamba

![Mod ve lamba demosu](assets/gifs/modes-demo.gif)

### Wi-Fi kurulumu

![Wi-Fi kurulum demosu](assets/gifs/setup-demo.gif)

---

## Sistem mimarisi

![Sistem mimarisi](assets/diagrams/architecture.png)

```text
Telefon / tarayıcı
       │  HTTP (:80, yalnızca yerel ağ)
       ▼
┌───────────────────────────────┐
│  Xiaomi C201                  │
│  c201web  ── HTTP + JPEG + API│
│  c201net  ── wpa_supplicant   │
│  /bin/motor ── PTZ + IR filtre│
│  libdevice_hal ── sensör/ISP  │
└───────────────────────────────┘
```

---

## Hızlı başlangıç

### 1. Kamerayı ağa bağla

Kamera açıldığında kayıtlı 2,4 GHz ağını dener. Bağlanamazsa çevreyi tarar ve `c201-wifi` kurulum ağına geçer.

1. Telefonu `c201-wifi` ağına bağla. Parola, imajı derlerken `src/ap.conf` içine yazdığın değerdir (bu depodaki örnek dosyada gerçek parola yoktur).
2. Telefon “internet yok” derse **Bağlı kal** seçeneğini seç.
3. Tarayıcıda `http://192.168.1.1/` adresini aç.
4. Ağını seç veya adını yaz, parolayı gir ve **Bağlan**'a bas.
5. Bağlantı kurulunca kamera `/mnt/data/c201.net` dosyasına ağı kaydeder. Yönlendiricide kameranın aldığı IP adresini bul (örn. `192.168.1.6`) ve normal ağdaki telefon/bilgisayardan `http://KAMERA_IP/` adresini aç.

Kurulum ekranındaki **Anonsu sustur** düğmesi, kurulum sırasındaki sesli anonsları kapatır.

### 2. Wi-Fi'yi sıfırla (15 basış)

Cihaz butonuna (GPIO44) 2 saniyeden kısa aralıklarla **15 kez** bas. Kamera `/mnt/data/c201.net` dosyasını siler, yeniden başlar ve tekrar `c201-wifi` kurulum ağına geçer. Başarılı bir kurulumdan sonra sıfırlama işareti temizlenir.

### 3. Paneli kullan

| Kontrol | Nasıl? |
|---|---|
| Yön | Dört yön düğmesine basılı tut veya klavye okları (`← ↑ → ↓`). Bırakınca anında durur. |
| Fotoğraf | **Fotoğraf çek** son JPEG kareyi indirir. |
| Tam ekran | Sağ alttaki büyüteç düğmesi; `Esc` ile çıkılır. |
| Ses | **Ses kapalı/açık** düğmesi; mikrofon akışını başlatır/durdurur. |
| Gece görüşü | **Otomatik / Gündüz / Gece** düğmeleri. |
| Gece lambası | **Gece lambası** düğmesi IR LED'i (GPIO60) açar/kapatır. |
| Çözünürlük | Seçim değişince kamera yeniden başlar; 5 kare alınınca ayar kalıcı olur, açılamazsa eski değere döner. |
| Bağlantı | 3 saniyede bir `/state` yoklanır; yayın koparsa panel otomatik beklemeye geçer. |

---

## UART bağlantısı ve pinler

Firmware yüklemek için kartın arkasındaki üç UART padine 3,3V USB-TTL adaptör bağlanır. **VCC bağlanmaz**; kamera kendi adaptörüyle beslenir.

![UART pin şeması](assets/diagrams/uart-pinout.png)

| Kart arkası pad (yukarıdan aşağı) | USB-TTL adaptör | Not |
|:---:|:---:|:---|
| **GND** (üst) | GND | Ortak toprak |
| **TX** (orta) | RXD | Kameradan gelen veri (çapraz) |
| **RX** (alt) | TXD | Kameraya giden veri (çapraz) |

- Ayar: **115200 baud, 8N1, 3.3V TTL**
- Adaptörde mutlaka **3.3V** seviye seçili olmalıdır.
- U-Boot `bootdelay=0` ile gelir; yakalamak için seri port açıkken kamerayı yeniden başlatıp sürekli `Enter` gönderin.
- PL2303 adaptör takılırsa sürücüyü yenilemek gerekebilir:

```sh
echo 1-5:1.0 | sudo tee /sys/bus/usb/drivers/pl2303/unbind
# 1 saniye bekleyin
echo 1-5:1.0 | sudo tee /sys/bus/usb/drivers/pl2303/bind
```

Ayrıntılı pin şeması, U-Boot komutları, bölüm tablosu ve SD'siz yükleme akışı: **[docs/UART.md](docs/UART.md)**

---

## Kurulum

> Kaynak kodu derlemek için uyumlu bir Linux derleme ortamı, Zig 0.13.0 (`python -m ziglang`), `mksquashfs`, wpa_supplicant 2.11 + libnl-tiny ikilileri ve kameranın temel rootfs ağacı gerekir. Temel rootfs ağacı ve tescilli kamera kütüphaneleri bu depoya dahil değildir.

Adım adım kurulum: **[docs/KURULUM.md](docs/KURULUM.md)**

Kısa özet:

```sh
# 1) Uygulamayı derle
cd src
./build-web.sh                         # → c201web (ARM, statik)
HW_DIR=/tmp/c201hw ./build-motor.sh    # → motor   (uClibc, libdevice_hal)

# 2) Kurulum ağı ayarı (gerçek parolayı kendin belirle)
cp ap.conf.example ap.conf && chmod 600 ap.conf

# 3) İsteğe bağlı sesli anons paketi (macOS say + ffmpeg)
python3 ../tools/build_voice_pack.py ip.ulaw ../tools/voice.json.example

# 4) ROOTFS imajını paketle (0x150000 bayt)
BASE_ROOTFS=/tmp/c201fw/rootfs WPA_DIR=~/wpa_supplicant-2.11/wpa_supplicant \
  ../tools/pack-rootfs.sh
```

### U-Boot ile SD'siz yükleme

Kamera açılırken UART'tan `moshontek #` istemi yakalanır. Klasik akış:

```text
sf probe 0
sf read 0x22000000 0x50000 0x150000
crc32 0x22000000 0x150000
# 0x22000000'deki imajın yalnızca değişen sözcükleri mw ile yamalanır
crc32 0x22000000 0x150000
sf erase 0x50000 0x150000
sf write 0x22000000 0x50000 0x150000
sf read 0x23000000 0x50000 0x150000
crc32 0x23000000 0x150000
reset
```

Proven akışı otomatikleştiren yardımcı:

```sh
python3 tools/flash_rootfs_uart.py --old eski-rootfs.bin --new c201-rootfs.bin \
  --health-url http://192.168.1.6/state
```

Bu betik fark sözcüklerini `mw` ile yazar, CRC'leri doğrular, bölümü silip yazar, geri okur ve kamerayı yeniden başlatır. Komutların ayrıntısı ve SD kart alternatifi için **[docs/UART.md](docs/UART.md)**.

---

## HTTP API

Tüm uçlar kamera üzerindeki `:80` portundadır. `POST` isteklerinde `X-C201: 1` başlığı zorunludur; yanıtlar `OK` veya `NO` metnidir. Arayüz aynı API'yi kullanır.

| Metot | Yol | Gövde / Parametre | Açıklama |
|:---:|---|---|---|
| GET | `/` | — | Panel HTML'i (kurulum modunda kurulum ekranı) |
| GET | `/state` | — | JSON durum bilgisi |
| GET | `/frame.jpg` | — | Son JPEG kare (3 sn'den eskiyse `503`) |
| GET | `/audio?start=N` | örnek sayacı | 4 bayt LE sayaç + 16 kHz mono PCM (s16le) |
| GET | `/networks` | — | Kurulum modunda ağ tarama sonuçları |
| POST | `/ptz` | `0..3` + isteğe bağlı hız; `S` | Yön: 0 sağ, 1 sol, 2 yukarı, 3 aşağı; `S` dur |
| POST | `/speed` | tek karakter | Varsayılan PTZ hızını kaydeder (`0..7`, `a..h`) |
| POST | `/mode` | `0` / `1` / `2` | Gündüz / Gece / Otomatik; lambayı da günceller |
| POST | `/lamp` | `0` / `1` | IR gece lambasını açar/kapatır (GPIO60) |
| POST | `/res` | `360`, `540`, `720`, `1080` | Çözünürlük değiştirir ve kamerayı yeniden başlatır |
| POST | `/join` | `ssid\nparola` | Yalnızca kurulum modunda: Wi-Fi bağlantısı dener |
| POST | `/mute` | `1` / `0` | Yalnızca kurulum modunda: anonsu susturur/açar |

`/state` örneği:

```json
{
  "setup": 0, "bad": 0, "mute": 0, "h": 1080,
  "mode": 2, "night": 0, "lamp": 0,
  "mic": 1, "motor": 1, "samples": 1000, "frames": 100,
  "ao": 0, "iq": 38, "iqFail": 0,
  "g60": 0, "g80": 1, "g81": 0, "btn": 1, "bn": 0
}
```

Tam alan açıklamaları, hata kodları ve örnek `curl` komutları: **[docs/API.md](docs/API.md)**

---

## PTZ hızları ve teknik notlar

- `POST /ptz` gövdesinin ikinci karakteri hız seçicidir: `0..7` yerleşik hızlar, `a..h` overclock seviyeleri. Varsayılan hız `/mnt/data/c201.ptzspeed` dosyasında tutulur.
- Yerleşik en yüksek hız `7`; en hızlı güvenilir overclock seviyesi **`d`** (C=100, hız 6 tabanı) olarak ölçüldü. `e..h` denemelerinde hareket gözlenmedi.
- Sürücü `hal_motor_stop` sonrasında uykuya geçtiği için her hareket başlangıcında `hal_motor_speed_set` yeniden çağrılır.
- Motor yardımcısı 500 ms komut gelmezse güvenlik amacıyla hareketi durdurur; panel basılı tutarken 200 ms'de bir komut yeniler.
- Kontrol istekleri ayrı iş parçacıklarında işlenir; `TCP_NODELAY` açıktır, yanıt süresi tipik olarak 15–40 ms'dir.
- Mekanik limite dayanıldığında görüntü kararabilir veya boş kalabilir; uzun basışlardan kaçının. Gerekirse `/res` ile yeniden başlatma motor sürücüsünü sıfırlar.

Ölçüm aracı: `C201_URL=http://192.168.1.6 python3 tools/measure_speed.py d 7`

---

## Sorun giderme

| Belirti | Olası neden / çözüm |
|---|---|
| Panel açılmıyor | Kamera kurulum AP'sinde olabilir; `c201-wifi` ağına bağlanıp `http://192.168.1.1/` adresini aç veya yönlendiricideki güncel IP'yi bul. |
| Kurulumda ağ görünmüyor | Kamera 2,4 GHz tarar; 5 GHz ağları listelenmez. SSID'yi elle yazabilirsin. |
| Wi-Fi bağlanmıyor | Parolanın 8–63 bayt olduğundan emin ol; açık ağda boş bırak. Bağlantı başarısızsa kurulum ağı yeniden açılır. |
| Görüntü siyah / karanlık | PTZ mekanik limite dayanmış olabilir; `Bağlan` sonrası `/res` ile yeniden başlat veya farklı yöne hareket ettir. |
| IR lamba yanmıyor | Yazılımda `g60=1` görünüyorsa ön LED/IR kartı konnektörü veya flex kablosu yerinden çıkmış olabilir; cihaz açıldıktan sonra kontrol edin. |
| Durum LED'i yanmıyor | GPIO80=1 / GPIO81=0 yazılımsal olarak sürülür; aynı konnektör/flex kaynaklı olabilir. |
| U-Boot yakalanmıyor | Seri portu açıp kamerayı güç döngüsüne sokarken sürekli `Enter` gönderin; PL2303 sürücüsünü unbind/bind ile yenileyin. |
| Ses anonsu yok | İmajda `/etc/ip.ulaw` yoksa veya bozuksa anons sessizce devre dışı kalır; `tools/build_voice_pack.py` ile üretip paketleyin. |
| `motor` bağlı değil | `/bin/motor` veya `libdevice_hal` eksik olabilir; `/state` içinde `motor:0` görünür. |

Daha fazlası: **[docs/SORUN-GIDERME.md](docs/SORUN-GIDERME.md)**

---

## Proje yapısı

```text
.
├── assets/
│   ├── diagrams/          # UART pin şeması, mimari diyagram (SVG + PNG)
│   ├── gifs/              # PTZ, modlar, Wi-Fi kurulum demoları
│   └── images/            # Banner, ekran görüntüleri
├── docs/
│   ├── API.md             # HTTP API referansı
│   ├── KURULUM.md         # Derleme, paketleme, Wi-Fi ayarı
│   ├── KULLANIM.md        # Panel kullanımı ve davranışlar
│   ├── SORUN-GIDERME.md   # Sık karşılaşılan sorunlar
│   └── UART.md            # Pin şeması, U-Boot, SD'siz firmware yükleme
├── src/
│   ├── web.c              # HTTP sunucusu, kamera, PTZ, lamba, ses, Wi-Fi
│   ├── motor.c            # PTZ + IR filtre yardımcısı
│   ├── panel.src.html     # Düzenlenebilir arayüz kaynağı
│   ├── panel.html         # Küçültülmüş, kameraya kurulan HTML
│   ├── net.sh             # Wi-Fi kurulum / STA yönetimi (c201net)
│   ├── start.sh           # Açılış betiği
│   ├── dhcp.sh, pool      # Kurulum AP'si DHCP ayarları
│   ├── ap.conf.example    # Kurulum ağı örneği (parola değiştirin)
│   ├── mi.c, mi.h, iq_groups.h  # openlens-fw tabanlı kamera katmanı
│   └── build-*.sh         # Zig derleme betikleri
├── third_party/openlens-fw/  # MIT lisansı ve kaynak notu
├── tools/
│   ├── pack-rootfs.sh     # squashfs ROOTFS paketleyici
│   ├── flash_rootfs_uart.py  # U-Boot + UART yama/yükleme aracı
│   ├── build_voice_pack.py   # ip.ulaw ses paketi üretici
│   ├── measure_speed.py      # PTZ hız ölçümü
│   └── voice.json.example    # Anons metinleri örneği
├── .gitignore
├── LICENSE
└── README.md
```

---

## Güvenlik, sınırlar ve yasal not

- Bu proje **yalnızca kendi cihazınız için yerel bakım/onarım** amacı taşır. Kamera yerel ağda HTTP (şifresiz) ve parolasız panel sunar; güvenilmeyen veya paylaşılan ağlara açmayın.
- Internet bağlantısı, Xiaomi hesabı, bulut veya mobil uygulama kullanılmaz. Cihazdaki kişisel Wi-Fi bilgileri ve anahtarlar depoya dahil edilmemiştir; kendi kurulumunuzda bunları ayrı tutun.
- Firmware yükleme risklidir: yanlış imaj veya yanlış cihaz kalıcı hasara yol açabilir. Yükleme öncesi tam SPI flash yedeği alın.
- Bu depoda gerçek kurulum ağı parolası, ses kaydı veya cihaz anahtarı bulunmaz; `ap.conf.example` yalnızca örnektir.
- Görsellerdeki kamera sahnesi bir illüstrasyondur; ekran görüntüleri gerçek bir kameradan alınmış kişisel görüntü içermez.
- Kamera üzerindeki üçüncü taraf bileşenler `openlens-fw` (MIT) kaynaklıdır; ayrıntılar `third_party/openlens-fw/` altındadır. Bu proje MIT lisansıyla sunulur.

---

## Belgeler

- [Kurulum ve derleme](docs/KURULUM.md)
- [Kullanım kılavuzu](docs/KULLANIM.md)
- [HTTP API referansı](docs/API.md)
- [UART, U-Boot ve firmware yükleme](docs/UART.md)
- [Sorun giderme](docs/SORUN-GIDERME.md)

---

## English summary

A fully local web panel for the Xiaomi Smart Camera C201 (`C201-MAIN-01A-2`). The camera serves its own 1080p JPEG stream, PTZ controls, night mode, IR lamp, Wi-Fi setup AP, physical 15-press reset and optional voice announcements — no cloud, account or external server. Firmware is built around a small static ARM binary, a squashfs rootfs and UART/U-Boot updates; no SD card is required. See the Turkish documentation for installation, UART pinout and API details.

## Credits

- Local camera layer and low-level helpers are based on [mlaify/openlens-fw](https://github.com/mlaify/openlens-fw) (MIT).
- Panel, motor helper, Wi-Fi setup flow, voice engine, docs and visuals were developed for this project.
