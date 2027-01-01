# Topluyo Mobile (`studio.nopen.topluyo`)

Açık kaynak (`Apache-2.0`) **NopenScript v2 + NopenUI Vulkan** tabanlı bağımsız Topluyo mobil istemcisi.

## Öne Çıkanlar

- **Sakin Karbon Tasarımı:** 15 ekran için ayrı NopenScript modülleri. `#0B0D12` zemin, `#141720` kartlar, `#232836` kenarlık, aktif eylemlerde `#D946EF` macenta ve `#22C55E` çevrimiçi göstergesi. Topluyo logosu ve önizleme görselleri, sağlanan 01–07 tasarım paketinden gelir.
- **Canlı `/!apis` + `/!direct` Vulkan Bağlantısı:**
  - Canlı oturum uygulama içi e-posta ve parola veya cihaz anahtarıyla açılır. Google ile kayıtlı kullanıcılar webdeki Ayarlar → Cihazlarım anahtarını uygulamaya yapıştırabilir. Önizleme Modu için oturum gerekmez.
  - Oturum anahtarı Android Keystore AES-256-GCM özel deposunda korunur ve loglarda `[GIZLI]` olarak maskelenir.
  - Gerçek `POST /!apis` (`group/list`, `message/list/user`, `user/friends`, `user/info`, `group/popular`, `channel/list`, `badge/list`, `group/online`, `post/list`) ve sayısal `channel_id` (`int`) ile `/!api/post/add`.
  - `/!direct` WebSocket akışıyla tek kare uyandırma (boşta `0 FPS`) ve `bildirim.nbl` üzerinden tekilleştirilmiş Android sistem bildirimleri.
  - `kodluyo/TOPLUYO_v210` kaynağında doğrulanmayan ikincil alanlar `UNVERIFIED_IN_V210` olarak zarif boş/yerel durum gösterir; uydurma API ucu eklenmez.
- **Açık Kaynak Tema Motoru (`libs/tema-motoru.ns` & `ThemeStorage.kt`):**
  - Uygulama içine yalnızca ücretsiz `Sakin Karbon` gömülüdür.
  - İndirilebilir Turbo temalar yalnızca `Context.filesDir/themes/<tema_id>/` dizinine iner; yol kaçışı (`..`) reddi, SHA-256 doğrulama, zorunlu `%75–%85` karartma perdesi (`scrim`) ve `TurboYetkiKontrol` kancası uygulanır.
- **Bağımsız `Topluyo.apk` (`android/`):**
  - Gömülü `Topluyo.app` ve tüm `.nbl` kitaplıklarıyla haricî Runtime veya dosya seçici gerektirmeden doğrudan Vulkan yüzeyinde açılır.
  - Çift ABI (`arm64-v8a` + `x86_64`) **16 KiB ELF + ZIP** hizalama, Android 14+ `ForegroundService` (`remoteMessaging|dataSync`), `ConnectivityManager.NetworkCallback`, kısa süreli kapsamlı `PARTIAL_WAKE_LOCK`, `POST_NOTIFICATIONS` ve pil optimizasyonu muafiyet yönlendirmesi.

## Görsel doğrulama

`bash scripts/render-screens.sh` derlenmiş uygulamadan 16 adet 1080 × 1920 PNG ve boşta çizim ölçümlerini üretir. Girişin her iki sekmesi ayrı ayrı çizilir. Lavapipe Vulkan ile arayüzü çizer. Python ve Pillow, Android’in kullandığı varlıkları aynı görünür alanlara ekler. Canlı hesap görselleri Topluyo’dan yüklenir.

## Lisans

Bu depo **Apache License 2.0** ([LICENSE](LICENSE)) ile lisanslanmıştır.
