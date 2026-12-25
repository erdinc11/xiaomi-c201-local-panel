# Sorun giderme

Bu belge en sık karşılaşılan sorunları neden-sonuç ilişkisiyle listeler. Önce `/state` çıktısına bakmak çoğu sorunu hızla ayırır:

```sh
curl -s http://KAMERA_IP/state
```

## Panel / ağ

### `http://192.168.1.6/` açılmıyor

- Kamera ev ağından düşmüş ve **kurulum AP moduna** geçmiş olabilir. Telefonla `c201-wifi` ağına bağlanıp `http://192.168.1.1/` adresini açın. Panelde kurulum ekranı görünüyorsa kamera ev ağında değildir.
- Ev Wi-Fi şifresi değiştiyse veya modem kamerayı farklı bir IP ile tanımlıyorsa yönlendirici arayüzünde `c201` hostname'ini veya MAC `BC:AD:AE:3D:B3:23` adresini arayın.
- Kamera yeni açıldıysa ağ taraması ve AP/STA geçişi 30 saniye kadar sürebilir. Birkaç saniye bekleyip yenileyin.
- Telefon “internet yok” uyarısı verip ağdan çıkıyorsa mobil ayarlarda bu ağ için **Bağlı kal / Otomatik çıkma** seçeneğini açın.

### Kurulum ekranında ağ listesi boş

- Ağ taraması 2,4 GHz bandında yapılır. Modem yalnızca 5 GHz yayıyorsa SSID'yi elle yazın.
- Sayfa açıldıktan hemen sonra tarama bitmemiş olabilir; yenileyin.
- SSID özel karakter içeriyorsa listeden seçmek yerine elle yazmak daha güvenilir olabilir.

### Wi-Fi bağlanmıyor

- Parola 8–63 bayt olmalıdır (açık ağlarda boş bırakılır). Baştaki/sondaki boşluklara dikkat edin.
- Kurulum başarısızsa kamera AP moduna döner ve `bad` işareti `1` olur; panelde “Bağlanamadım” mesajı çıkar. Telefonunuzu tekrar `c201-wifi` ağına bağlayıp yeniden deneyin.
- WPA2-PSK hedeflenir; WPA3-only veya kurumsal (802.1X) ağlar desteklenmez.
- Kayıtlı ağı silip baştan denemek için cihaz butonuna 2 s aralıklarla 15 kez basın.

### Kurulum ağı parolasını unuttum

Parola imaj içindeki `/etc/c201-ap` dosyasındadır; `src/ap.conf` dosyanızda yazan değerdir. Unuttuysanız yeni bir `ap.conf` ile rootfs imajı üretip UART'tan yüklemeniz gerekir. 15 basış sıfırlaması parolayı değiştirmez.

## Görüntü ve gece görüşü

### Görüntü bekliyor / siyah ekran

- `/state` içinde `frames` artıyor mu? Artmıyorsa `c201web` kamera akışını açamıyor olabilir; `/res` ile farklı çözünürlük deneyin (kamera yeniden başlar) veya cihazı güç döngüsüne sokun.
- `frames` artıyor ama panel bekliyor diyorsa tarayıcı önbelleği/ağ engeli olabilir; **Yenile** düğmesine basın veya sayfayı yeniden yükleyin.
- PTZ mekanik sınıra dayanmışsa görüntü kararmış/bozulmuş olabilir; ters yöne hareket ettirin ya da `/res` ile yeniden başlatın.
- Kamera 13 saniyede kare üretemezse yeni denenen çözünürlükten veya kayıtlı çözünürlükten 360p'ye düşer; bu davranış normaldir.

### Gece modu geçiş yapmıyor

- Modun **Otomatik** (`mode=2`) olduğundan emin olun. Otomatik mod AE bilgisi her 500 ms okunur; eşik aşımı 8 kez üst üste gelmeli ve son geçişten en az 20 saniye geçmiş olmalıdır.
- Açılıştan sonra sensörün oturması için bir kez tam gündüz/gece çevrimi yapılır; ilk 16 saniye içinde kararsız görünebilir.
- Gündüz/Gece düğmeleri elle sabitler; ışık değişse bile otomatik geçiş yapılmaz.

### IR gece lambası veya durum LED'i yanmıyor

- `/state` içindeki `lamp`, `g60`, `g80`, `g81` değerlerini kontrol edin. Lamba açıkken `lamp:1` ve `g60:1` beklenir; durum LED'i için `g80:1`, `g81:0` beklenir.
- Yazılım değerleri doğruysa ışık hâlâ görünmüyorsa cihaz açılırken **ön LED/IR kartı konnektörü veya flex kablosu** yerine oturmamış/çıkmış olabilir. Bu bir donanım bağlantısı sorunudur; kartı açıp kabloyu kontrol etmek gerekir (cihazı güçten kesin).
- Gece modunda lamba otomatik açılır; Gündüz modunda kapanır. Elle `POST /lamp` ile açtığınız lamba bir sonraki mod geçişine kadar kalır.

## PTZ / motor

### Yön düğmesi çalışmıyor

- `/state` içinde `motor:0` ise `/bin/motor` çalışmıyor veya `libdevice_hal` yüklenemiyor demektir. İmajın düzgün paketlendiğini ve `/bin/motor` izinlerini kontrol edin.
- `/ptz` yanıtı `NO` dönüyorsa motor onayı (`Y`) alınamıyor olabilir; kamera yeniden başlatmayı deneyin.
- Kamera mekanik sınırda olabilir; ters yöne hareket ettirin veya `/res` ile yeniden başlatın.

### Hareket çok yavaş veya çok hızlı

- Varsayılan hız `/mnt/data/c201.ptzspeed` dosyasındadır. Kurulu varsayılan `d` hızlı overclock seviyesidir; yavaşlatmak için `POST /speed` ile `7`, `6` gibi yerleşik hızlar gönderilebilir.
- `e..h` seviyelerinde motor hareket etmez; `d` en hızlı güvenilir seviyedir.
- Tek `POST /ptz` komutu 500 ms sonra güvenlik nedeniyle durur; sürekli hareket panelin 200 ms tazelemesiyle olur.

## Ses

### Mikrofon sesi gelmiyor

- Panelde **Ses** düğmesine basın; tarayıcı otomatik oynatma politikası nedeniyle kullanıcı tıklaması gerekir.
- `/state` içinde `mic:0` ise mikrofon yakalama başlamamıştır; kamera ses donanımını açamıyor olabilir.
- Sekme gizlenince ses kapanır; geri dönüp yeniden açın.

### Sesli anons yok

- İmajda `/etc/ip.ulaw` var mı? yoksa `web.c` sessizce anonsı atlar. `tools/build_voice_pack.py` ile üretip `tools/pack-rootfs.sh` ile paketleyin.
- Kurulum ekranında **Anonsu sustur** açık kalmış olabilir (`mute:1`); düğmeyle açın.
- Anonslar 15 saniyelik aralıklarla çalınır; hemen ses beklemeyin.
- Online bağlantıda IP anonsı yalnızca ilk bağlantıda 3 kez çalınır.

## UART / firmware yükleme

### U-Boot istemi yakalanmıyor

- `bootdelay=0` nedeniyle Enter'ı önyükleme başlamadan önce göndermek gerekir; seri portu kameradan önce açın ve güç verirken sürekli `\r` gönderin.
- Kablo yönünü kontrol edin: kameranın TX'i adaptörün RXD'sine, kameranın RX'i adaptörün TXD'sine. GND ortak olmalı.
- Seviye 3.3V olmalı; 5V adaptör kamera UART'ına zarar verebilir.
- PL2303 takıldıysa sürücüyü yenileyin:

```sh
echo 1-5:1.0 | sudo tee /sys/bus/usb/drivers/pl2303/unbind
sleep 1
echo 1-5:1.0 | sudo tee /sys/bus/usb/drivers/pl2303/bind
```

### Yükleyici "mevcut flash CRC uyuşmuyor" diyor

`--old` olarak verdiğiniz imaj kameradaki mevcut ROOTFS içeriğiyle birebir aynı değilse betik güvenlik amacıyla durur. Flash'tan mevcut ROOTFS'u okuyup (`sf read 0x22000000 0x50000 0x150000`) doğru eski imajı kullanın veya SD kart ile tam imaj yazın. Asla doğrulanmamış bir farkı `sf write` ile yazmayın.

### Yükleme sonrası kamera açılmıyor

- U-Boot hâlâ yakalanabiliyorsa `sf probe 0`, `sf read ...`, `crc32 ...` ile ROOTFS'u kontrol edin ve bilinen iyi imajı tekrar yazın.
- Kernel bölümlerine dokunulmadıysa açılış sorunu büyük olasılıkla ROOTFS'tadır; bilinen iyi `--old`/yedek imajına dönün.
- Orijinal 16MB SPI flash yedeğiniz varsa tüm bölümleri geri yükleyebilirsiniz; bu Wi-Fi kaydı ve ayarları da siler.

### `pyserial` / port erişimi hatası

```sh
python3 -m pip install pyserial
ls -l /dev/ttyUSB0
# gerekirse:
sudo usermod -aG dialout "$USER"   # yeniden oturum açın
```

## Derleme / paketleme

### `c201web` derlenmiyor

- `python3 -m pip show ziglang` sürümünün **0.13.0** olduğundan emin olun.
- `mi.c`, `mi.h`, `iq_groups.h` dosyalarının `src/` içinde olduğunu kontrol edin.
- Hedef `arm-linux-musleabihf`, `-static` ve `-pthread` gerektirir.

### `motor` bağlanmıyor

- `HW_DIR` içinde `libdevice_hal.so` ve `libc.so.0` bulunmalıdır.
- `arm-linux-gnueabihf-ld` kurulu olmalıdır (`binutils-arm-linux-gnueabihf`).
- Motor, kameranın uClibc dinamik yükleyicisine (`/lib/ld-uClibc.so.0`) bağlanacak şekilde üretilmelidir; Zig'in musl dinamik yükleyicisiyle karıştırmayın.

### `pack-rootfs.sh` hata veriyor

- `src/ap.conf` yoksa `cp src/ap.conf.example src/ap.conf` yapın.
- `BASE_ROOTFS` içinde `/bin`, `/etc`, `/usr`, `/mnt` düzeni ve `/etc/init.d/rcS` bulunmalıdır.
- `WPA_DIR` altında `wpa_supplicant` ve `wpa_cli` ikilileri olmalıdır.
- İmaj 1.376.256 baytı aşarsa temel ağaçtan gereksiz dosyaları çıkarın.

### Ses paketi bütçeyi aşıyor

`tools/build_voice_pack.py` sabit 33.859 baytlık kapsayıcıya yazar. Metinleri kısaltın veya `rate` değerini artırın. 13 klip sırası web.c ile sabittir (kurulum anonsu, adres cümlesi, "Adres", 0–9).

## Hızlı teşhis komutları

```sh
# Durum
curl -s http://KAMERA_IP/state

# Belirli alanlar
curl -s http://KAMERA_IP/state | python3 -c 'import sys,json; s=json.load(sys.stdin); print({k:s[k] for k in ("setup","h","mode","lamp","motor","mic","frames","g60","g80","g81")})'

# Son kare
curl -s http://KAMERA_IP/frame.jpg -o /tmp/c201.jpg && file /tmp/c201.jpg

# PTZ testi (sağ yön, varsayılan hız, 500 ms sonra kendiliğinden durur)
curl -s -X POST -H 'X-C201: 1' --data '0' http://KAMERA_IP/ptz

# Çözünürlüğü 720p'ye al (kamera yeniden başlar)
curl -s -X POST -H 'X-C201: 1' --data '720' http://KAMERA_IP/res
```

Cihazınızda hâlâ açıklanamayan bir sorun varsa orijinal flash yedeğinizi koruyun ve değişiklikleri tek tek deneyin; böylece hangi adımın soruna yol açtığını daha kolay bulursunuz.
