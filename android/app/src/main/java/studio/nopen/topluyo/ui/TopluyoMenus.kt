package studio.nopen.topluyo.ui

import android.app.AlertDialog
import android.content.Context
import android.content.Intent
import androidx.core.net.toUri
import studio.nopen.topluyo.runtime.TopluyoLiveService

internal class TopluyoMenus(private val context: Context, private val navigate: (String) -> Unit) {
    fun show(action: String) {
        when (action) {
            "google girişi" -> launch(Intent(Intent.ACTION_VIEW,
                "https://topluyo.com/!auth/!login/google/?go=topluyo.com".toUri()))
            "parola yardımı" -> confirm("Parolamı Unuttum",
                "Hesap yardımı için Topluyo giriş sayfasını tarayıcıda açabilirsin.", "Topluyo'yu Aç") {
                launch(Intent(Intent.ACTION_VIEW, "https://topluyo.com/?!login=1".toUri()))
            }
            "pil muafiyeti" -> launch(TopluyoLiveService.batteryOptimizationExemptionIntent(context))
            "cihaz bilgisi" -> confirm("Oturum ve Cihazlarım", "Cihaz anahtarı giriş ekranını aç.", "Aç") {
                navigate("cihaz girişi")
            }
            "çıkış isteği" -> confirm("Çıkış Yap", "Bu cihazda kayıtlı Topluyo oturumu kapatılacak.", "Çıkış Yap") {
                navigate("çıkış yap")
            }
            "kanal işlemleri" -> notice("Kanal işlemleri", "Kanalın üzerine dokunarak sohbeti açabilirsin.")
            "ses sohbet" -> notice("Sohbete Geç", "Metin sohbetini kanal listesinden açabilirsin.")
            "turbo tema" -> notice("Topluyo Turbo", "Bu tema için sunucudan Turbo yetkisi gerekiyor.")
            "oluşturma seçenekleri" -> notice("Sunucu ayarları", "İkon ve görünürlük Topluyo web ayarlarından düzenlenebilir.")
            "önizleme silme" -> notice("Sunucuyu Sil", "Bu örnek sunucu yalnızca önizlemede gösteriliyor.")
        }
    }

    fun confirmDeletion() {
        confirm("Sunucuyu Sil", "Sunucu ve kanalları kalıcı olarak silinecek. Bu işlemi geri alamazsın.", "Sunucuyu Sil") {
            navigate("sunucu sil")
        }
    }

    fun openServer(link: String) {
        if (link.isBlank()) notice("Sunucuyu Yönet", "Sunucu ayarlarına canlı hesabınla erişebilirsin.")
        else launch(Intent(Intent.ACTION_VIEW, link.toUri()))
    }

    fun shareInvite(link: String) {
        if (link.isBlank()) {
            notice("Davet Bağlantısı", "Paylaşılabilir bağlantı canlı sunucudan alınır.")
            return
        }
        val intent = Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT, link)
        launch(Intent.createChooser(intent, "Davet bağlantısını paylaş"))
    }

    private fun confirm(title: String, message: String, button: String, onConfirm: () -> Unit) {
        AlertDialog.Builder(context).setTitle(title).setMessage(message)
            .setNegativeButton("Vazgeç", null).setPositiveButton(button) { _, _ -> onConfirm() }.show()
    }

    private fun notice(title: String, message: String) {
        AlertDialog.Builder(context).setTitle(title).setMessage(message).setPositiveButton("Kapat", null).show()
    }

    private fun launch(intent: Intent) {
        if (runCatching { context.startActivity(intent) }.isFailure) notice("Topluyo", "İşlem bu cihazda açılamadı.")
    }
}
