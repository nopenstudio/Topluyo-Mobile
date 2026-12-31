package studio.nopen.topluyo.ui

internal object LoginStatus {
    const val Connecting = "Bağlanıyor..."
    const val Validating = "Sunucu yanıtı doğrulanıyor..."
    private const val noResponse = "Hata: Sunucudan HTTP yanıtı alınamadı. [GIZLI]"
    private const val invalidResponse = "Hata: Sunucu yanıtı eksik veya geçersiz. [GIZLI]"
    private const val fallback = "Hata: Oturum doğrulanamadı. [GIZLI]"
    private val http = Regex("Hata: HTTP [1-5][0-9]{2}\\. \\[GIZLI\\]")
    private val messages = setOf(
        Connecting, Validating, "Bağlandı",
        "Hata: Oturum anahtarı boş.",
        "Hata: Sunucu oturum anahtarını doğrulamadı. [GIZLI]",
        "Hata: Panoda geçerli bir oturum anahtarı yok.",
        "Hata: Oturum güvenli biçimde kaydedilemedi.",
        "Hata: Sunucu giriş isteğini reddetti. [GIZLI]",
        noResponse, invalidResponse,
        "Hata: Oturum açıldı ancak başlangıç verileri yüklenemedi.",
        "Topluluğa katılmak için canlı oturum açın.", "Topluluğa katılma isteği kabul edildi.",
        "Hata: Topluluk kimliği doğrulanamadı.", "Hata: Topluluğa katılma isteği reddedildi.",
        "Sesli oda bu önizlemede kullanılamıyor.",
    )

    fun display(value: String): String = if (value in messages || http.matches(value)) value else fallback

    fun interrupted(progress: String?): String? = when (progress) {
        Connecting -> noResponse
        Validating -> invalidResponse
        else -> null
    }
}
