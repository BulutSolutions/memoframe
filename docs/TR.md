# MemoFrame · Türkçe rehber

[English](../README.md) · [28 saniyelik tanıtım](memoframe.mp4) · [Örnek deste](../examples/turkish.txt)

MemoFrame, Waveshare ESP32-S3-Touch-AMOLED-2.16 üzerinde çalışan ücretsiz bir kart ve not uygulamasıdır. Hesap, aktivasyon, abonelik veya başka bir başlatıcı gerektirmez. Tüm çalışma modları ilk açılıştan itibaren kullanılabilir.

İngilizce bir kelimeyi üstte, Türkçe karşılığını altta gösterebilirsiniz. Alt satırı boş bıraktığınızda tek bir not tüm ekranı kullanır.

![Emülatörde örnek kelime kartı](images/question.png)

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

## İlk kullanım

1. Açılış ekranına dokunun. İlk deste, hareketleri öğreten 10 karttan oluşur.
2. Sola veya sağa kaydırarak kart değiştirin. Yukarı kaydırarak deste değiştirin. Ayarlar için aşağı kaydırın veya dişliye dokunun.
3. **Settings → Web Manager** ekranındaki anahtarı açın. Kayıtlı bir ağa bağlanılamazsa cihaz geçici bir erişim noktası oluşturur.
4. Telefonda QR kodu okutun veya ekrandaki ağ adı ve parolayla bağlanın. Telefon internet bağlantısı bulamadığını söylerse bu ağda kalın. Ekranda gösterilen yerel adresi tarayıcıda açın.
5. Tarayıcıdan kart ve deste ekleyin, çok sayıda kartı tek seferde içe aktarın veya kitaplığın JSON yedeğini alın. Tarayıcı cihazın saatini ve desteklenen saat dilimini de ayarlar.

Sıralı ve karışık gösterim, dokunarak yanıt açma, yıldızlı kartlar ve zorluğa göre ağırlıklı tekrar desteklenir. Kart süresini ve geçişi, yazı renklerini, parlaklığı, gece karartmasını, uyku zamanını ve durum göstergelerini ayarlayabilirsiniz. Kartlar normal kullanımda çevrim dışı çalışır.

## İlk desteniz

**Cards → Manage Decks** menüsünde bir deste oluşturun. **Import** sekmesinde bu desteyi seçin. Aşağıdaki satırları yapıştırıp **Import Lines to Deck** düğmesine basın.

```text
Good morning - Günaydın
How are you? - Nasılsın?
Thank you - Teşekkür ederim
```

**Settings → Study Behavior → Reveal** altında **Tap to Reveal Bottom** seçeneğini açın. Web Manager'ı kapatın. Cevabı görmek için karta dokunun. Yeni kelime eklemek için **Add → Save & Preview on Device** düğmesini kullanın.

![Web Manager ile örnek deste](images/cards.png)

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
