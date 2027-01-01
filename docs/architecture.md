# Topluyo Mobile ekran modülleri

| Kaynak | Paket | Sorumluluk |
| --- | --- | --- |
| `src/main.ns` | `Topluyo.app` | Sayfa yönlendirme, başlangıç aşamaları ve canlı olay döngüsü |
| `libs/kabuk-gezinme.ns` | `kabuk-gezinme.nbl` | Paylaşılan üst çubuk, alt menü, arama ve sayfa değişiminde görünürlük |
| `libs/kabuk-yonlendirici.ns` | `kabuk-yonlendirici.nbl` | Sayfa geçişlerini bağımsız ekran fiillerine yönlendirir |
| `libs/ekran-giris.ns` | `ekran-giris.nbl` | Hesap, cihaz anahtarı ve önizleme girişi |
| `libs/ekran-sunucular.ns` | `ekran-sunucular.nbl` | Üye olunan sunucular ve seçilen sunucunun kanalları |
| `libs/ekran-sunucum.ns` | `ekran-sunucum.nbl` | Sahiplik durumu, sunucu özeti ve boş hesap çağrısı |
| `libs/ekran-dm.ns` | `ekran-dm.nbl` | DM görünümü ve dinamik arkadaş sekmesi |
| `libs/ekran-arkadaslar.ns` | `ekran-arkadaslar.nbl` | Arkadaş listesi, filtreler ve istek işlemleri |
| `libs/ekran-kanallar.ns` | `ekran-kanallar.nbl` | Sunucunun kanal listesi ve arama |
| `libs/ekran-yonetim.ns` | `ekran-yonetim.nbl` | Sunucu profili, yönetim ve silme eylemleri |
| `libs/ekran-ayarlar.ns` | `ekran-ayarlar.nbl` | Görünüm, bağlantı ve hesap tercihleri |
| `libs/ekran-bildirimler.ns` | `ekran-bildirimler.nbl` | Bildirim gelen kutusu ve okundu durumu |
| `libs/ekran-ses.ns` | `ekran-ses.nbl` | Sesli oda arayüzü ve önizleme denetimleri |
| `libs/ekran-olustur.ns` | `ekran-olustur.nbl` | Sunucu oluşturma, kullanıcı adıyla sohbet ve davet formları |
| `libs/ekran-kesfet.ns` | `ekran-kesfet.nbl` | Keşif afişi, filtreler ve topluluğa katılım |
| `libs/ekran-profil.ns` | `ekran-profil.nbl` | Profil, düzenleme, paylaşma, bağlı topluluklar ve temalar |
| `libs/ekran-sohbet.ns` | `ekran-sohbet.nbl` | Kanal ve DM geçmişi, mesaj düzeni ve gönderim |

Her ekran modülünde `// @arayüz` işaretinden sonraki bölüm yerleşimi tanımlar.
`scripts/build.py` ekran fiillerini ayrı paketler olarak derler ve yerleşimleri NopenUI
belge derleyicisine tek sabit sahne olarak verir. Topluyo'nun kullandığı arayüz
prototipleri doğrulayıcı sınırına sığacak şekilde derlemede daraltılır. Yerleşik
motor ve arayüz köprüsünün ABI'si aynı kalır. Bu işlem depo dışındaki kaynakları
değiştirmez.

`nopen.project.json` standart dil seçimini ve `dependencies` dizisini kullanır.
Derleme, manifestteki paketlerle üretilen uygulama paketlerinin kümesini karşılaştırır.
Android paketleyici ve C11 doğrulama betikleri aynı üretilen kitaplık listesini
okur. `scripts/test-manifest.py`, metadata biçimini sabitlenmiş NopenScript proje
komutuyla sınar. Vulkan belgesinin ürün derlemesini `scripts/build.py` yapar.

Android, seçilen sunucu, kanal ve DM kartlarının eylemlerini sayısal sunucu
kimliğine bağlar. Aynı görünen adı taşıyan topluluklar ayrı kayıtlardır.
Uygulama ön plandayken ayrı bir iş parçacığı `/!direct` bağlantısını yönetir.
Kanal değişiminde abonelik güncellenir ve gelen çerçeveler belge olay kuyruğuna aktarılır.
