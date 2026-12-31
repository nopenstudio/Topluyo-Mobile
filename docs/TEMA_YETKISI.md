# Tema yetki sözleşmesi

Sakin Karbon ücretsizdir ve yerel tema şemasından yüklenir. Şema renk
paletini, duvar kâğıdı karartma yüzdesini, rozet kenar genişliğini ve silik
metin rengini taşır. Önizleme paleti kullanır.

`tema yetki kontrol` ücretsiz tema dışındaki seçimleri kilitli tutar.
`TemaYetkiKontrol` sağlayıcısı bağlandığında ücretli bir paketi etkinleştirmek
için sunucunun doğruladığı oturum sahibi, tema kimliği ve sürümü, paket özeti
ve yetki bitiş tarihini aynı imzalı yetki yanıtına bağlaması gerekir.
İndirilen baytlar doğrulanmış paket özetiyle eşleşince kullanılabilir.
Bu sağlayıcının Topluyo V210 adresi ve anahtar dağıtım sözleşmesi
`UNVERIFIED_IN_V210` durumundadır.
