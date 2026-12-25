# HTTP API referansı

Kamera `:80` portunda küçük, tek iş parçacıklı bağlantı başına işleyen bir HTTP/1.0 sunucusu çalıştırır. Tüm yollar aynı kök altındadır.

## Ortak kurallar

- **Taban URL:** `http://KAMERA_IP/`
- **POST başlığı:** `X-C201: 1` başlığı zorunludur; yoksa istek reddedilir.
- **Yanıt gövdesi:** Başarılı POST'larda `OK`, hatalı isteklerde `NO` (HTTP 400).
- **İstek gövdesi sınırı:** En fazla 160 bayt; `Content-Length` tam olarak gövde uzunluğu olmalıdır.
- **Yanıt başlıkları:** `Cache-Control: no-store`, `X-Frame-Options: DENY`, `X-Content-Type-Options: nosniff`, `Cross-Origin-Resource-Policy: same-origin`, `Content-Length`, `Connection: close`.
- **Kimlik doğrulama yoktur.** `X-C201: 1` yalnızca tarayıcı formlarının yanlışlıkla POST atmasını engellemeye yönelik bir işarettir; güvenlik sınırı değildir. Kamera yalnızca güvenilir yerel ağda kullanılmalıdır.
- CORS başlığı gönderilmez; API aynı kökenli panel tarafından kullanılır.

Örnek:

```sh
curl -s http://192.168.1.6/state
curl -s -X POST -H 'X-C201: 1' --data '0d' http://192.168.1.6/ptz
curl -s -X POST -H 'X-C201: 1' --data 'S'  http://192.168.1.6/ptz
```

## GET uçları

### `GET /`

Panel HTML'ini döndürür (`/etc/panel.html`). Kurulum modundaysa aynı HTML kurulum ekranını gösterir. `Content-Type: text/html; charset=utf-8`.

### `GET /state`

Kamera durumunu JSON olarak döndürür.

```json
{"setup":0,"bad":0,"mute":0,"h":1080,"mode":2,"night":0,"lamp":0,"mic":1,"motor":1,"samples":1000,"frames":100,"ao":0,"iq":38,"iqFail":0,"g60":0,"g80":1,"g81":0,"btn":1,"bn":0}
```

| Alan | Tip | Anlamı |
|---|---|---|
| `setup` | 0/1 | Kurulum AP modu etkin (`/tmp/setup`) |
| `bad` | 0/1 | Son Wi-Fi denemesi başarısız (`/tmp/badwifi`) |
| `mute` | 0/1 | Kurulum anonsu susturuldu (`/tmp/mute`) |
| `h` | 360/540/720/1080 | Etkin çözünürlük yüksekliği |
| `mode` | 0/1/2 | 0 gündüz, 1 gece, 2 otomatik |
| `night` | -1/0/1 | Sensörün o anki gece durumu; henüz belirlenmediyse -1 |
| `lamp` | 0/1 | IR lamba yazılımsal durumu |
| `mic` | 0/1 | Mikrofon yakalama başlatıldı |
| `motor` | 0/1 | `/bin/motor` yardımcısı hazır |
| `samples` | sayı | Toplanan toplam 16 kHz ses örneği (sayaç) |
| `frames` | sayı | Alınan toplam JPEG kare (sayaç) |
| `ao` | 0/1 | Ses çıkışı (anons) başlatıldı |
| `iq` | sayı | Uygulanan IQ grup sayısı |
| `iqFail` | sayı | Başarısız IQ grubu sayısı |
| `g60` | -1/0/1 | GPIO60 (IR lamba) gerçek sysfs değeri |
| `g80` | -1/0/1 | GPIO80 (sarı durum LED'i) gerçek değeri |
| `g81` | -1/0/1 | GPIO81 (mavi durum LED'i) gerçek değeri |
| `btn` | 0/1 | Butonun ham seviyesi (GPIO44) |
| `bn` | sayı | Mevcut ardışık buton basış sayacı |

### `GET /frame.jpg`

Son JPEG kareyi `image/jpeg` olarak döndürür. Son kare 3 saniyeden eskiyse veya hiç kare yoksa `503` ve boş gövde döner.

### `GET /audio?start=N`

Canlı ses akışını döndürür:

- İlk 4 bayt: küçük-endian (`LE`) 32-bit işaretsiz **mutlak örnek sayacı** (bir sonraki istekte `start` olarak kullanılır).
- Devamı: 16 kHz, mono, işaretli 16-bit LE PCM örnekleri.
- `start=0` veya `N` geçersizse son 2400 örneğe kadar döner; aradaki fark 8192 örneği aşarsa yine son 2400 örnek döner.
- Hata durumunda boş gövde veya kısa veri dönebilir; panel `cursor=0` ile tekrar başlar.

### `GET /networks`

Yalnızca kurulum modunda anlamlıdır. `wpa_cli scan_results` çıktısını `text/plain; charset=utf-8` olarak döndürür. Satırlar sekme ile ayrılmıştır:

```text
bssid   frequency   signal_dbm   flags   ssid
aa:bb:cc:dd:ee:ff   2437   -57   [WPA2-PSK-CCMP][ESS]   \x53\x61\x6c\x6f\x6e
```

SSID, `\xNN` biçiminde kaçışlanmış UTF-8 baytlarıdır; panel bunları çözer. Normal modda dosya bulunamazsa `400 NO` döner.

### `GET /audio`, `GET /frame.jpg` dışındaki yollar

GET ile bilinmeyen bir yol istenirse `400 NO` döner. Kurulum modunda `GET /networks` dışındaki tüm GET'ler panel HTML'ini döndürür (`/` ve diğer yollar).

## POST uçları

POST istekleri yalnızca **kurulum modu kapalıyken** aşağıdaki kontrol uçlarını kabul eder. Kurulum modundayken yalnızca `/join` ve `/mute` geçerlidir; diğer POST'lar `400 NO` döner.

### `POST /ptz`

Gövde 1 veya 2 bayttır:

| Gövde | Anlamı |
|---|---|
| `S` | Dur |
| `0` | Sağ |
| `1` | Sol |
| `2` | Yukarı |
| `3` | Aşağı |
| `0..3` + hız karakteri | Yön ve o hareket için hız |

- Hız karakteri ikinci bayttır: `0..7` yerleşik hızlar, `a..h` overclock (a=160, b=140, c=120, **d=100**, e=80, f=60, g=40, h=20 register C değeri; taban hız 6). İkinci karakter verilmezse kayıtlı varsayılan hız (`/mnt/data/c201.ptzspeed`) kullanılır.
- Kurulu varsayılan hız `d`'dir. En hızlı güvenilir seviye `d`'dir; `e..h` seviyelerinde hareket gözlenmediği için önerilmez.
- Hareket komutu motor yardımcısından onay (`Y`) alınınca `OK` döner. Motor hazır değilse `400 NO` döner.
- Motor yardımcısı son komuttan **500 ms** sonra güvenlik amacıyla durur. Tek bir `curl` komutu bu yüzden en fazla ~500 ms hareket eder; panel basılı tutarken 200 ms'de bir komutu tekrarlar ve bırakınca `S` gönderir.
- Her yeni hareket başlangıcında sürücü uyandırılıp hız yeniden uygulanır (sürücü `stop` sonrası uykuya geçer).

### `POST /speed`

Tek karakter gönderin: `0..7` veya `a..h`. Değer `/mnt/data/c201.ptzspeed` dosyasına yazılır ve sonraki hız içermeyen `/ptz` komutlarında kullanılır. Geçersiz gövde veya yazma hatası `400 NO` döndürür; hareket başlatmaz.

### `POST /mode`

Tek karakter: `0` gündüz, `1` gece, `2` otomatik.

- Tercih `/mnt/data/c201.mode` dosyasına yazılır.
- Lamba moda göre güncellenir: gündüz `lamp=0`, gece `lamp=1`, otomatikte o anki `night` durumuna göre (`night==1` ise 1).
- Aynı mod tekrar gönderilirse dosyaya yazmadan `OK` döner.

### `POST /lamp`

Tek karakter: `0` kapat, `1` aç. GPIO60'ı sürer ve `/mnt/data/c201.lamp` dosyasına yazar. Geçerli her iki değer `OK` döner.

### `POST /res`

Çözünürlük yüksekliği: `360`, `540`, `720` veya `1080` (metin olarak; örn. gövde `1080`).

- Aynı yükseklik etkinse `OK` döner ve yeniden başlatma yapmaz.
- Değer `/mnt/data/c201.try` dosyasına yazılır, `OK` gönderilir, yaklaşık 0,5 saniye sonra kamera yeniden başlar.
- Açılışta yeni yükseklikle 5 JPEG kare alınırsa `/mnt/data/c201.height` güncellenir; 13 saniyede kare gelmezse kamera önceki kayıtlı yüksekliğe döner. Kayıtlı yükseklik de açılamazsa 360p'ye düşülür.
- Geçersiz değer `400 NO` döndürür.

### `POST /join` (yalnızca kurulum modu)

Gövde: `SSID\nparola` (gerçek satır sonu karakteri, `\n` değil).

- SSID 1–32 bayt olmalıdır; herhangi bir bayt kabul edilir ve wpa_supplicant yapılandırmasına onaltılık (`ssid=...`) yazılır.
- Parola boş (açık ağ) veya 8–63 bayt olabilir; CR içeremez. Açık ağda `key_mgmt=NONE`, aksi halde `psk="..."` yazılır.
- Başarılıysa geçici yapılandırma `/tmp/trial` dosyasına yazılır ve `OK` döner; `c201net` bu ağı denenmek üzere alır. Bağlantı sonucu asenkron olarak panelin yeniden yüklenmesiyle görülür.
- Kurulum modu dışında `400 NO`.

### `POST /mute` (yalnızca kurulum modu)

Gövde `1` ise `/tmp/mute` oluşturulur, diğer değerlerde silinir (anons açılır). Kurulum modu dışında `400 NO`.

## Durum ve hata özetleri

| Durum | Anlamı |
|---|---|
| `200 OK` + `OK` | POST başarılı |
| `400 Error` + `NO` | Geçersiz gövde/yol, eksik `X-C201: 1`, motor onayı yok veya izin verilmeyen mod |
| `503 Error` + boş | Geçerli JPEG kare yok (henüz açılmamış veya 3 saniyeden eski) |
| `200` + HTML | Panel (GET `/`) |
| `200` + boş olmayan ikili | JPEG veya ses akışı |

## Küçük notlar

- Sunucu HTTP/1.0 kullanır ve her yanıtta bağlantıyı kapatır (`Connection: close`).
- Bağlantı başına bir iş parçacığı açılır; yavaş istemciler diğer istekleri kilitlemez. Çıktı tamponu kilitlidir.
- İstek başlığı tamponu 4096 bayttır; daha uzun istekler işlenmez.
- `POST` gövdesinde gömülü NUL baytı olamaz (`strlen(body) == n` kontrolü).
- Panel `POST` isteklerini `fetch` ile gönderir; `X-C201: 1` başlığını unutmayın.
