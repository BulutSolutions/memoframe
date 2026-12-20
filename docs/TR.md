# MemoFrame · Türkçe rehber

[English](../README.md) · [28 saniyelik tanıtım](memoframe.mp4) · [Örnek deste](../examples/sample.txt)

MemoFrame, Waveshare ESP32-S3-Touch-AMOLED-2.16 ekranını masaüstü not panosuna dönüştürür. Gün içinde görmek istediğiniz hatırlatmaları, formülleri ve kısa bilgileri telefonunuzun veya bilgisayarınızın tarayıcısından ekleyin. Ekran kartları çevrim dışı gösterir. Tüm özellikler ücretsizdir ve hesap gerekmez.

<p align="center">
  <img src="images/reminder.png" width="31%" alt="Tam ekran mola hatırlatması">
  <img src="images/formula.png" width="31%" alt="Ohm yasası ve formülü">
  <img src="images/question.png" width="31%" alt="Dokununca cevabı açılan soru">
</p>

## USB ile kurulum

480 × 480 CO5300 ekranlı, 16 MB flash ve 8 MB OPI PSRAM'li Waveshare ESP32-S3-Touch-AMOLED-2.16, veri aktarabilen bir USB-C kablosu ve [PlatformIO Core](https://platformio.org/install/cli) gerekir. SD kart gerekmez.

> [!WARNING]
> Ayrı bir kart kullanın ve kurulumdan önce yedek alın. Bu bağımsız yazılım kendi bölüm tablosunu yazar. Kartta kurulu başka bir sistemi ve verilerini kaybedebilirsiniz.

Kaynak ZIP dosyasını açın veya repoyu klonlayın. Terminalde `platformio.ini` dosyasının bulunduğu dizine geçin. İlk komut yazılımı derler, ikincisi bağlı cihazları listeler.

```sh
pio run -e memoframe
pio device list
```

Aşağıdaki komutta `PORT` yerine kartın bağlantı noktasını yazın.

```sh
pio run -e memoframe -t upload --upload-port PORT
```

## İlk kartınızı ekleyin

1. Açılış ekranına dokunun. Aşağı kaydırıp **Web Manager** seçeneğini açın.
2. Telefondan Wi-Fi QR kodunu okutun. İnternet bağlantısı uyarısı çıkarsa bu ağda kalın ve **http://192.168.4.1/** adresini açın.
3. **Add** bölümünde notunuzu yazın. Tek satırlık bir hatırlatma için alt alanı boş bırakın. Bir formül veya cevap göstermek için ikinci alanı doldurun. **Save & Preview on Device** ile kaydedin.

Toplu eklemek için [örnek listeyi](../examples/sample.txt) **Import** alanına yapıştırın ve **Import Lines to Deck** düğmesine basın. Her satır ayrı bir karttır. İki bölümü ` - ` ile ayırın.

![Hatırlatmalar, formüller ve kısa bilgiler](images/cards.png)

## Ekranı kullanın

- Sola veya sağa kaydırarak kartı, yukarı kaydırarak desteyi değiştirin. Ayarlar için aşağı kaydırın. Saati görmek için ekrana uzun basın.
- Hatırlatmalar kartlar döndükçe ekrana gelir. Belirli bir saatte alarm vermez.
- Bilginizi sınamak için **Settings → Study Behavior → Reveal → Tap to Reveal Bottom** seçeneğini açın. [Cevabı görmek](images/answer.png) için karta dokunun.
- Kartların sırasını, gösterim süresini, geçişleri, yazı renklerini ve gece parlaklığını ayarlayabilirsiniz.

En fazla 16 deste ve deste başına 500 kart oluşturabilirsiniz. Metin uzunluğu ve boş bellek toplam kapasiteyi etkiler. Önemli kartları yıldızlayın veya zorlandıklarınızı **Hard** olarak işaretleyip **Spaced Repetition** modunda daha sık görün. **Import → Export JSON Backup** ile yedek alın.

## Ev ağı ve gizlilik

- Ev ağını kaydetmek için cihazın kendi erişim noktasına bağlanıp web sayfasında **Settings → Device** bölümünü açın. Beş adede kadar ağ kaydedilebilir. Aynı ağ adını tekrar kaydetmek parolayı günceller. **Forget network** için ağ adını yazın.
- Cihazdaki Web Manager’ı kapatıp yeniden açın. Kayıtlı ağa bağlandığında telefonunuzu aynı ağa alın. Tarayıcıda kullanıcı adı olarak **memo** ve cihazda gösterilen oturuma özel parolayı kullanın.
- Farklı bir ağı yönetmek için önce Web Manager’ı kapatın. Aynı ekranda **Set up Wi-Fi** seçeneğine dokunup onaylayın. Ağ bilgileri yalnızca cihazın geçici erişim noktası üzerinden düzenlenebilir.
- Oturum 10 dakika hareketsizlikten sonra veya en geç 60 dakikada kapanır. Tarayıcı bağlantısı yerel HTTP kullanır. Güvendiğiniz bir ağ kullanın. Cihazı internete açmayın.
- Kartlar cihazdaki LittleFS alanına, kayıtlı Wi-Fi bilgileri ve ayarlar cihazın kalıcı belleğine yazılır. Bu projede depolama şifrelemesi yapılandırılmadı. JSON dışa aktarımı tüm kart metinlerinizi içerir. Yedekleri ve ağ bilgilerinin göründüğü ekran fotoğraflarını gizli tutun.
- Uygulama kartları bir bulut hizmetine eşitlemez. Wi-Fi kapalı başlar. Yerel ağ bağlantısında saat için SNTP ve yerel ağda keşif için mDNS kullanılır. Saat dilimi tarayıcıdan gelir.
- BOOT düğmesini beş saniye basılı tutarak sistem menüsünü açabilirsiniz. Fabrika ayarlarına dönüş kartları, ayarları ve kayıtlı ağları siler. Web sayfasından başlatılan sıfırlama için ayrıca cihaz üzerinde onay gerekir.

[Geliştirici notları](BUILD.md) · [MIT lisansı](../LICENSE) · [Üçüncü taraf lisansları](../THIRD_PARTY_NOTICES.md)
