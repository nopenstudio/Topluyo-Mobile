package studio.nopen.topluyo.ui

internal object LoginStatus {
    private const val fallback = "Hata: Oturum doğrulanamadı. [GIZLI]"
    private val http = Regex("Hata: HTTP [1-5][0-9]{2}\\. \\[GIZLI\\]")
    private val messages = setOf(
        "Bağlanıyor...", "Sunucu yanıtı doğrulanıyor...", "Bağlandı",
        "Hata: Oturum anahtarı boş.",
        "Hata: Sunucu oturum anahtarını doğrulamadı. [GIZLI]",
        "Hata: Panoda geçerli bir oturum anahtarı yok.",
        "Hata: Oturum güvenli biçimde kaydedilemedi.",
        "Hata: Ağ veya TLS bağlantısı kurulamadı. [GIZLI]",
        "Hata: Oturum açıldı ancak başlangıç verileri yüklenemedi.",
        "Topluluğa katılmak için canlı oturum açın.", "Topluluğa katılma isteği kabul edildi.",
        "Hata: Topluluk kimliği doğrulanamadı.", "Hata: Topluluğa katılma isteği reddedildi.",
    )

    fun display(value: String): String = if (value in messages || http.matches(value)) value else fallback
}
