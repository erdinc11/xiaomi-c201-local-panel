# Kurulum ve derleme

Bu belge, projeyi kaynaktan derleyip C201 kamerasına yükleme adımlarını anlatır. Hedef donanım: **Xiaomi Smart Camera C201**, kart `C201-MAIN-01A-2` / `028005031`, sensör SC2336P, 16MB SPI flash.

> **Sorumluluk:** Kendi cihazınızda yapılan yerel bakım/onarım çalışmasıdır. Başka model veya yazılım sürümlerinde çalışacağı garanti edilmez. Yükleme öncesi tam flash yedeği alın.

## 1. Bileşenler

| Bileşen | Kaynak | Kameradaki yeri |
|---|---|---|
| HTTP panel + kamera + ses + Wi-Fi API | `src/web.c`, `src/mi.c`, `src/iq_groups.h` | `/bin/c201web` |
| PTZ / IR filtre yardımcısı | `src/motor.c` | `/bin/motor` |
| Arayüz | `src/panel.html` (kaynak: `panel.src.html`) | `/etc/panel.html` |
| Wi-Fi yöneticisi | `src/net.sh` | `/bin/c201net` |
| Açılış betiği | `src/start.sh` (rcS'e eklenir) | `/etc/init.d/rcS` |
| Kurulum AP ayarı | `src/ap.conf` | `/etc/c201-ap` |
| Kurulum DHCP | `src/dhcp.sh`, `src/pool` | `/etc/c201-dhcp`, `/etc/c201-pool` |
| wpa_supplicant / wpa_cli | wpa_supplicant 2.11 | `/usr/bin/` |
| Sesli anons paketi (isteğe bağlı) | `tools/build_voice_pack.py` | `/etc/ip.ulaw` |
| Kamera katmanı | [openlens-fw](https://github.com/mlaify/openlens-fw) (MIT) | `mi.c` içinde derlenir |

`mi.c`, `mi.h` ve `iq_groups.h`, openlens-fw projesinden uyarlanmıştır. Kalan dosyalar bu projeye aittir.

## 2. Gereksinimler

### Derleme makinesi

- Linux x86_64 (veya uyumlu ARM çapraz derleme ortamı)
- Python 3 ve **Zig 0.13.0** Python paketi: `python3 -m pip install ziglang==0.13.0`
  - `c201web` için `arm-linux-musleabihf` hedefi
  - `motor` için `arm-linux-gnueabihf` nesne üretimi
- `arm-linux-gnueabihf-ld` (motor yardımcısının bağlanması için)
- `squashfs-tools` (`mksquashfs`, `unsquashfs`)
- `wpa_supplicant 2.11` kaynakları ve `libnl-tiny` (statik ARM derlemesi)
- `pyserial` (UART yükleme için): `python3 -m pip install pyserial`
- 3.3V USB-TTL adaptör (PL2303, CH340 vb.)

### Depoda bulunmayan dosyalar

Aşağıdaki dosyalar telif/lisans veya cihaza özgü veri içerdiğinden bu depoya eklenmemiştir; kendi cihazınızdan/ortamınızdan sağlamanız gerekir:

1. **Temel rootfs ağacı** (`BASE_ROOTFS`, örn. `/tmp/c201fw/rootfs`): Uyumlu bir C201 ROOTFS imajından `unsquashfs` ile çıkarılmış dizin. İçinde `/bin`, `/etc`, `/usr`, `/mnt/usr` gibi dizinler ve `/etc/init.d/rcS`, `/etc/inittab` bulunmalıdır.
2. **Kameranın özgün kütüphaneleri** (`libdevice_hal.so`, `libc.so.0`): `motor` bağlanırken kullanılır. Özgün rootfs'den çıkarılabilir; `HW_DIR` ile yol verilir.
3. **wpa_supplicant 2.11 + libnl-tiny statik ikilileri**: `WPA_DIR` ile yol verilir.
4. **Kurulum ağı parolası**: `src/ap.conf` siz oluşturursunuz; gerçek parola depoda yoktur.
5. **Ses paketi** (`src/ip.ulaw`): İsteğe bağlı; kendi metinlerinizle üretilir.

## 3. Uygulama derleme

### 3.1 c201web

```sh
cd src
./build-web.sh
```

Betik şu komutu çalıştırır:

```sh
python -m ziglang cc -target arm-linux-musleabihf -mcpu=cortex_a7 -Oz -static -s \
  -ffunction-sections -fdata-sections -Wl,--gc-sections \
  web.c mi.c -lm -pthread -o c201web
```

Sonuç: statik ARM ELF `src/c201web` (yaklaşık 95 KB). Cihazda `libdevice_hal` çağrıları çalışma anında mevcut kamera kütüphanesine gider.

### 3.2 motor yardımcısı

`motor`, PTZ motor sürücüsü ve IR filtre aktuatorünü yönetir. Kamera üzerindeki `/lib/ld-uClibc.so.0`, `libdevice_hal.so.0` ve `libc.so.0` kütüphanelerine bağlanır.

```sh
HW_DIR=/tmp/c201hw ./build-motor.sh
```

`HW_DIR` içinde `libdevice_hal.so` ve `libc.so.0` bulunmalıdır. `arm-linux-gnueabihf-ld` bir ARM linker'ıdır (Linux dağıtımınızın `binutils-arm-linux-gnueabihf` paketi).

## 4. Yapılandırma

### 4.1 Kurulum ağı (`src/ap.conf`)

```sh
cp src/ap.conf.example src/ap.conf
chmod 600 src/ap.conf
```

Örnek dosya:

```ini
ctrl_interface=/var/run/wpa_supplicant
network={
 ssid="c201-wifi"
 mode=2
 frequency=2437
 proto=RSN
 key_mgmt=WPA-PSK
 pairwise=CCMP
 psk="degistir-beni-1234"
}
```

- `psk` değerini **kendi güçlü parolanızla** değiştirin (8–63 ASCII karakter; tırnak ve satır sonu kullanmayın).
- `frequency=2437` 2,4 GHz kanal 6'dır; gerekirse değiştirin.
- Bu dosya cihazda `/etc/c201-ap` olarak 600 izinle kurulur ve her açılışta/15 basış sıfırlamasında kullanılır.
- `ap.conf` `.gitignore` kapsamındadır; gerçek parolayı commit etmeyin.

### 4.2 Sesli anons paketi (isteğe bağlı)

`web.c`, `/etc/ip.ulaw` yoksa anonsı sessizce atlar. Paket 13 klipten oluşur ve sabit 33.859 baytlık `C2AU` kapsayıcısına yazılır:

| Klip | İçerik | Ne zaman? |
|---:|---|---|
| 0 | Kısa kurulum anonsu | Kurulum AP'si, bağlı istemci yokken 15 s'de bir |
| 1 | Adres cümlesi (örn. "Adres yüz doksan iki...") | Kurulum AP'si, telefon bağlıyken 15 s'de bir |
| 2 | "Adres" | Online bağlantıda IP'den önce |
| 3–12 | "sıfır", "bir", ..., "dokuz" | IP adresi rakamları |

MacOS'ta `say` ve `ffmpeg` ile kendi paketinizi üretin:

```sh
python3 tools/build_voice_pack.py src/ip.ulaw tools/voice.json.example
```

Kendi metinleriniz için `tools/voice.json.example` dosyasını kopyalayıp düzenleyin. `voice` alanı macOS'ta yüklü Türkçe bir ses (örn. `Yelda`), `rate` konuşma hızıdır. Toplam 33.859 bayt bütçesini aşarsanız betik hata verir; metinleri kısaltın. Paket `src/ip.ulaw` olarak kaydedilir ve `.gitignore` kapsamındadır.

### 4.3 Arayüz HTML'i

- `src/panel.src.html` düzenlenebilir kaynaktır (20.734 bayt).
- `src/panel.html` kameraya kurulan sıkıştırılmış sürümdür (yaklaşık 20 KB, aynı işlev).
- Kaynağı değiştirdikten sonra en basit yol `cp src/panel.src.html src/panel.html` yapmaktır; `web.c` dosyayı 64 KB sınırına kadar olduğu gibi sunar ve 64 KB sınırının altındadır. İsterseniz boşlukları kaldırarak küçültebilirsiniz.
- Arayüz Türkçedir ve `#171717` tabanlı nötr gri palet kullanır.

## 5. wpa_supplicant ikilileri

Cihazda `/usr/bin/wpa_supplicant` ve `/usr/bin/wpa_cli` bulunmalıdır. Bunlar wpa_supplicant 2.11 kaynaklarından `libnl-tiny` ile statik olarak derlenir:

- Hedef: `arm-linux-musleabihf`, `cortex_a7`, `-Os -static`
- `.config` içinde: `CONFIG_DRIVER_NL80211=y`, `CONFIG_LIBNL_TINY=y`, `CONFIG_AP=y`, `CONFIG_CTRL_IFACE=y`, `CONFIG_BACKEND=file`, `CONFIG_TLS=internal`, `CONFIG_INTERNAL_LIBTOMMATH=y`, `CONFIG_CRYPTO=internal`, `CONFIG_NO_RADIUS=y`, `CONFIG_NO_ACCOUNTING=y`, `CONFIG_NO_STDOUT_DEBUG=y`, `CONFIG_NO_ROAMING=y`, `CONFIG_NO_TKIP=y`
- `buildwifi` benzeri bir betikle `wpa_supplicant` ve `wpa_cli` üretilir; `pack-rootfs.sh` bunları `WPA_DIR` üzerinden alır.

## 6. ROOTFS imajını paketleme

```sh
BASE_ROOTFS=/tmp/c201fw/rootfs \
WPA_DIR=$HOME/wpa_supplicant-2.11/wpa_supplicant \
OUT_IMG=$PWD/c201-rootfs.bin \
./tools/pack-rootfs.sh
```

Betiğin yaptıkları:

1. `BASE_ROOTFS` ağacını geçici dizine kopyalar.
2. `c201web`, `motor`, `net.sh` (→ `c201net`), `panel.html`, `ap.conf` (→ `/etc/c201-ap`), `pool`, `dhcp.sh`, `wpa_supplicant`, `wpa_cli` dosyalarını yerleştirir.
3. `ip.ulaw` varsa `/etc/ip.ulaw` olarak ekler; yoksa anons devre dışı kalır.
4. `rcS` içindeki `# Start all init scripts` satırından sonrasını kesip `start.sh` içeriğini ekler; `inittab` içindeki `ttyS0::respawn:` satırını siler.
5. `mksquashfs -comp xz -b 131072` ile imajı üretir, 1.376.256 bayta tamamlar ve boyut/geri okuma doğrulaması yapar.
6. Çıktı `c201-rootfs.bin` (SHA256 yazdırılır).

Çıktı boyutu tam **1.376.256 bayt** (`0x150000`) olmalıdır. Daha büyükse temel ağaçtan gereksiz dosyaları çıkarın (örn. Bluetooth araçları zaten pakete dahil edilmez).

## 7. Kameraya yükleme

Yükleme için UART + U-Boot kullanılır. Ayrıntılı pin şeması, komutlar ve SD kart alternatifi: **[UART.md](UART.md)**.

Kısa akış:

```sh
python3 tools/flash_rootfs_uart.py \
  --old eski-rootfs.bin --new c201-rootfs.bin \
  --port /dev/ttyUSB0 --health-url http://192.168.1.6/state
```

Betik başladıktan sonra kamerayı güç döngüsüne sokun. Yükleme CRC doğrulamalıdır; eski flash içeriği `--old` ile uyuşmazsa yazma yapılmaz.

## 8. İlk açılış ve Wi-Fi kurulumu

1. Kamera açılır. Kayıtlı ağ (`/mnt/data/c201.net`) yoksa veya bağlantı başarısızsa çevreyi tarar ve `c201-wifi` AP'sini açar (`192.168.1.1`).
2. Telefonla `c201-wifi` ağına bağlanın, parola olarak `ap.conf` içinde belirlediğiniz değeri girin.
3. Telefon “internet yok” derse **Bağlı kal** seçin.
4. `http://192.168.1.1/` adresini açın. Yakındaki 2,4 GHz ağlar listelenir; ağınızı seçin veya SSID'yi elle yazın, parolayı girin, **Bağlan**'a basın.
5. Kamera bağlantıyı dener. Başarılıysa `/mnt/data/c201.net` dosyasına yazar ve `/tmp/setup` kaldırılır. Başarısızsa `c201-wifi` tekrar açılır ve panelde “Bağlanamadım...” mesajı görünür.
6. Ev ağınıza bağlanan telefon/bilgisayardan yönlendiricinin kameraya verdiği IP'yi açın: `http://KAMERA_IP/`.

Panel parolasız HTTP'dir; yalnızca güvendiğiniz yerel ağda kullanın. Kurulum ağındayken normal yayın ve kontrol uçları kapalıdır; yalnızca kurulum (`/`, `/networks`, `/join`, `/mute`, `/state`) çalışır.

## 9. Kurulum doğrulaması

```sh
curl -s http://KAMERA_IP/state
curl -s http://KAMERA_IP/frame.jpg -o kare.jpg
file kare.jpg
```

Beklenenler:

- `/state` içinde `"motor":1`, `"setup":0`, `"h":1080` (veya seçtiğiniz çözünürlük)
- `frames` değeri zamanla artar
- `frame.jpg` geçerli bir JPEG'dir
- Panelde canlı görüntü, PTZ düğmeleri ve mod düğmeleri çalışır

Sorun çıkarsa **[SORUN-GIDERME.md](SORUN-GIDERME.md)** belgesine bakın.
