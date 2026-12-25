# UART, U-Boot ve SD'siz firmware yükleme

Bu belge, C201 üzerinde UART bağlantısını, U-Boot komutlarını ve ROOTFS güncellemesini anlatır.

> **Önce yedek:** Herhangi bir yazma işleminden önce cihazın özgün 16MB SPI flash yedeğini alın ve başka bir yerde saklayın. Yanlış imaj cihazın açılmamasına yol açabilir. Kernel RSA2048 imza doğrulamalıdır; kernel bölümlerini değiştirmeyin. Tüm çalışma yalnızca kendi cihazınızda yapılmalıdır.

## 1. Pin şeması

UART padleri ana kartın arkasındadır. Kart `C201-MAIN-01A-2` / `028005031` (SigmaStar SSC372, SC2336P, ATBM6062).

![UART pin şeması](../assets/diagrams/uart-pinout.png)

| Kart arkası pad | USB-TTL adaptör | Yön |
|:---:|:---:|:---|
| **GND** (üst pad) | GND | Ortak toprak |
| **TX** (orta pad) | RXD | Kamera → bilgisayar |
| **RX** (alt pad) | TXD | Bilgisayar → kamera |

- **Baud:** 115200 · **8N1** · akış kontrolü yok
- **Seviye:** 3.3V TTL. Adaptörde 3.3V seçili olmalı; 5V TTL kullanmayın.
- **VCC bağlamayın.** Kamera kendi güç adaptörüyle beslenir.
- TX ve RX çaprazlanır: kameranın TX'i adaptörün RXD'sine, kameranın RX'i adaptörün TXD'sine gider.
- GND her iki tarafta ortaktır.

### Adaptör ipuçları

Linux'ta port genellikle `/dev/ttyUSB0` olur:

```sh
ls -l /dev/ttyUSB0
python3 -m pip install pyserial
```

PL2303 adaptörlerde sürücü zaman zaman takılabilir. Cihaz bağlıyken ilgili USB portunu bulup sürücüyü yeniden bağlayın:

```sh
echo 1-5:1.0 | sudo tee /sys/bus/usb/drivers/pl2303/unbind
sleep 1
echo 1-5:1.0 | sudo tee /sys/bus/usb/drivers/pl2303/bind
```

Port yolu sisteminize göre `1-5:1.0` yerine farklı olabilir (`lsusb -t` kullanın). Kullanıcının seri porta erişim hakkı yoksa `dialout` veya `uucp` grubuna ekleyin ya da `sudo` kullanın.

## 2. U-Boot'a giriş

Cihazda U-Boot 2021.10 (`jenkins-c201-25`) bulunur. `bootdelay=0` ayarlı olduğu için açılışta durdurmak üzere sürekli `Enter` göndermek gerekir.

1. USB-TTL adaptörü bağlayın, seri terminali açın (115200 8N1).
2. Kamerayı güç döngüsüne sokun (adaptörü çıkarıp takın).
3. Açılış mesajları geçerken sürekli `Enter` (`\r`) gönderin.
4. `moshontek #` istemini gördüğünüzde U-Boot hazırdır.

Python ile otomatik yakalama:

```python
import serial, time
s = serial.Serial('/dev/ttyUSB0', 115200, timeout=0.01)
end = time.time() + 30
buf = b''
while time.time() < end:
    s.write(b'\r')
    buf += s.read(4096)
    if b'moshontek # ' in buf:
        print('U-Boot hazır')
        break
```

U-Boot komutlarını elle girmek için `screen /dev/ttyUSB0 115200` veya `picocom -b 115200 /dev/ttyUSB0` da kullanılabilir. `screen`'den çıkmak için `Ctrl-A` ardından `k` tuşlayın.

> Linux tarafındaki rootfs'de `/dev` altında yalnızca `/dev/console` bulunur ve `ttyS0` açılmaz. Bu nedenle UART, Linux shell'i için değil, **U-Boot firmware güncellemeleri** için kullanılır.

## 3. Flash bölüm tablosu

16MB SPI flash (Puya) bölümleri:

| Bölüm | Başlangıç | Bitiş | Boyut |
|---|---:|---:|---:|
| BOOT | `0x000000` | `0x050000` | `0x50000` |
| ROOTFS | `0x050000` | `0x1a0000` | **`0x150000`** (1.376.256 bayt) |
| A_KERNEL | `0x1a0000` | `0x350000` | `0x1b0000` |
| A_USRFS | `0x350000` | `0x880000` | `0x530000` |
| B_KERNEL | `0x880000` | `0xa30000` | `0x1b0000` |
| B_USRFS | `0xa30000` | `0xf60000` | `0x530000` |
| DATA | `0xf60000` | `0xfb0000` | `0x50000` |
| SOUND | `0xfb0000` | `0xff0000` | `0x40000` |
| FACTORY | `0xff0000` | `0x1000000` | `0x10000` |

Bu proje **ROOTFS** bölümünü günceller. Kernel bölümleri RSA imzalıdır ve değiştirilmez. ROOTFS squashfs'tir (xz, 131072 bayt blok, `/etc/init.d/init.d -> /mnt/usr/etc/init.d`).

## 4. Yedek ve doğrulama komutları

U-Boot'ta SPI flash'ı RAM'e okuyup CRC ile doğrulayabilirsiniz:

```text
sf probe 0
sf read 0x22000000 0x0 0x1000000
crc32 0x22000000 0x1000000
```

SD kart kullanıyorsanız FAT32 kartın köküne yazmak için:

```text
fatwrite mmc 0:1 0x22000000 c201_flash_orig.bin 0x1000000
```

SD kart yoksa yedek, UART'tan döküm veya RAM'de tutup doğrulama yoluyla alınmalıdır. Orijinal tam flash yedeğini ve cihaz anahtarlarını bu depoya koymayın.

ROOTFS'u okumak için:

```text
sf probe 0
sf read 0x22000000 0x50000 0x150000
crc32 0x22000000 0x150000
```

Çıkan CRC, yüklemek istediğiniz `--old` imajının CRC32 değeriyle aynı olmalıdır.

## 5. SD'siz güncelleme: squashfs bloğu yamalama

Kamera açılışta bootdelay=0 ile hemen Linux'u başlattığı için tüm 1.31MB imajı seri hattan tek tek göndermek yavaştır. Bunun yerine yalnızca değişen sıkıştırılmış squashfs blokları yamanır:

1. Yeni ROOTFS imajı üretilir (`c201-rootfs.bin`, tam **1.376.256 bayt**).
2. Squashfs xz blokları sabit boyutludur (131072 bayt sıkıştırılmamış blok). Değişen dosyayı içeren blok yeniden sıkıştırılırken sıkıştırılmış boyutu aynı kalacak şekilde zararsız dolgu (ELF derleyici notu veya C dizesi sonu) ayarlanır.
3. Böylece eski ve yeni imajlar arasındaki fark yalnızca birkaç yüz 32-bit sözcük olur.
4. U-Boot, mevcut ROOTFS'u RAM'e okur, farklı sözcükleri `mw` ile yazar, yeni CRC'yi doğrular, bölümü siler/yazar/geri okur.

### Otomatik yükleyici

`tools/flash_rootfs_uart.py` bu akışı uçtan uca yönetir:

```sh
python3 tools/flash_rootfs_uart.py \
  --port /dev/ttyUSB0 \
  --old eski-rootfs.bin \
  --new yeni-rootfs.bin \
  --health-url http://192.168.1.6/state
```

Adımlar:

1. Betiği başlatın. "yeniden başlatma / U-Boot bekleniyor..." mesajından sonra kamerayı güç döngüsüne sokun.
2. Betik önyükleme mesajlarını görünce Enter göndermeye başlar ve `moshontek #` istemini yakalar. Kamera zaten U-Boot'taysa `--assume-uboot` ekleyin.
3. Betik flash'taki mevcut ROOTFS'u okur, `--old` CRC'siyle karşılaştırır; uyuşmazsa **hiçbir şey yazmadan** durur.
4. Farklı sözcükleri 4'lü gruplar halinde `mw` ile yazar; hata olursa parça boyutunu küçültüp tekrar dener.
5. Yeni RAM imajının CRC'sini doğrular, `sf erase 0x50000 0x150000`, `sf write 0x22000000 0x50000 0x150000`, `sf read 0x23000000 0x50000 0x150000` ve CRC kontrolü yapar.
6. `reset` gönderir. `--health-url` verildiyse `/state` içinde `"motor":1` görünene kadar bekler.

Yükleme sırasında kameranın beslenmesi kesilmemelidir. İşlem yarıda kalırsa U-Boot her açılışta tekrar yakalanabilir; ROOTFS bölümü yeniden yazılabilir.

### Elle U-Boot komutları

Otomatik betik yerine aynı işi elle yapmak isterseniz komut sırası:

```text
sf probe 0
sf read 0x22000000 0x50000 0x150000
crc32 0x22000000 0x150000
# eski CRC görülür; farklı sözcükler örn:
# mw 0x2202f8f0 0x12345678
crc32 0x22000000 0x150000
sf erase 0x50000 0x150000
sf write 0x22000000 0x50000 0x150000
sf read 0x23000000 0x50000 0x150000
crc32 0x23000000 0x150000
reset
```

- `mw` adresleri `0x22000000 + ROOTFS içi ofset` biçimindedir.
- Yazma sonunda hem RAM CRC'si hem geri okunan flash CRC'si yeni imajın CRC'siyle aynı olmalıdır.
- `sf erase`/`sf write` komutları birkaç saniye sürebilir; U-Boot istemi gelene kadar bekleyin.
- Satır sonları `\r` olmalıdır (seri terminal bunu kendisi yönetir). Komut yankısı bozulursa `Ctrl-C` veya `\x15` gönderip istemi yeniden yakalayın.

## 6. Alternatif: SD kart ile tam ROOTFS yazma

Kamera açıkken FAT32 SD kart kullanılabiliyorsa tam imaj yazmak daha kolaydır:

1. FAT32 kartın köküne `c201-rootfs.bin` adıyla 1.376.256 baytlık imajı koyun.
2. Kartı kameraya takın, U-Boot'u yakalayın.
3. Komutlar:

```text
mmc rescan
fatload mmc 0:1 0x22000000 c201-rootfs.bin
crc32 0x22000000 0x150000
sf probe 0
sf update 0x22000000 0x50000 0x150000
sf read 0x23000000 0x50000 0x150000
crc32 0x23000000 0x150000
reset
```

`sf update` silme ve yazmayı birlikte yapar. `fatload` sonrası okunan bayt sayısını ve CRC'yi kontrol edin. Bu projenin günlük geliştirme akışında SD kart gerekmez; SD yalnızca pratik bir alternatiftir.

## 7. Yükleme sonrası kontrol

Kamera açıldıktan sonra panel adresinde `/state` yanıtı gelmelidir:

```sh
curl -s http://KAMERA_IP/state
curl -s http://KAMERA_IP/frame.jpg -o kare.jpg
file kare.jpg
```

- `motor: 1` → `/bin/motor` çalışıyor ve kamera donanımına bağlandı.
- `samples` ve `frames` artıyor → ses ve JPEG akışı aktif.
- `h` → etkin çözünürlük yüksekliği (360/540/720/1080).
- `mode` → 0 gündüz, 1 gece, 2 otomatik.

Kamera açılmazsa veya yayın gelmezse yeni U-Boot oturumunda aynı yöntemle bilinen iyi bir ROOTFS imajına dönün. Orijinal 16MB flash yedeğiniz varsa yalnızca ROOTFS'u değil tüm bölümleri geri yükleyebilirsiniz; ancak bu işlem tüm verilerinizi (Wi-Fi kaydı dahil) siler.
