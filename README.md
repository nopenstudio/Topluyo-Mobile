# Topluyo Mobil

Topluyo'nun NopenScript v2 Android istemcisi. Bu dal, NopenUI önizlemesini
ve normal kullanıcı protokolü için bağımsız istemci kütüphanesini içerir.
Önizleme verileri yereldir. Tasarımdaki bazı kartlar, eylemler ve görseller
henüz etkileşimli veya ayrıntılı değildir. Profil, yazılı şartnameye göre
hazırlandı. Canlı oturum bağlantısı, Android bildirim yönlendirmesi ve ücretli tema
sunucu doğrulaması beklemede.

## Derleme ve test

CI, sabitlenmiş NopenEngine, NopenScript ve nopenos kaynaklarını kullanır.
Derleme için `NOPEN_ENGINE_DIR`, `NOPEN_SDK_DIR` ve `NOPEN_COMPILER_DLL`
değişkenlerini ayarlayın, ardından `python3 scripts/build.py` çalıştırın.
CI, kullanılan revizyonları ve ön koşul derleme komutlarını içerir.

`scripts/test-navigation.sh` derlenmiş NopenUI belgesini açar.
`NOPEN_RUNTIME` değişkeni C11 nopenruntime çalıştırıcısını göstermelidir.
`python3 tests/mock_protocol.py` yerel sunucu ile oturum, REST ve
WebSocket davranışını denetler. Üretim protokolünün kaynak referansları
[protokol belgesinde](docs/PROTOCOL_USER.md) bulunur.

## Android önizleme

`Topluyo.app`, `arayüz.nbl`, `tema-motoru.nbl` ve
`topluyo-önizleme.nbl` dosyalarını aynı klasöre kopyalayın. Vulkan destekli
Nopen Runtime'da **Klasörde .app ara** ile klasörü seçin.
**Topluyo.app → Çalıştır → Önizleme Modu** ile yerel ekranları açın.

Android bildirim yönlendiricisini de derlemek için
`NOPEN_ANDROID_NOTIFICATION_NBL` değişkenini NopenEditor'den üretilen
`bildirim.nbl` dosyasına ayarlayın. NPM2 bildirimi aynı klasörde bulunur.
Yerel protokol testi, yönlendiricinin bildirim fiiline gönderdiği çağrıları
test sağlayıcısıyla sayar. [Tema yetki sözleşmesi](docs/TEMA_YETKISI.md)
