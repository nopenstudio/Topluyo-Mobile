package studio.nopen.topluyo.ui

import android.app.AlertDialog
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.content.Intent
import studio.nopen.topluyo.runtime.TopluyoLiveService

internal class TopluyoMenus(private val context: Context, private val navigate: (String) -> Unit) {
    fun show(action: String) {
        when (action) {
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
        else confirm("Sunucuyu Yönet", "Sunucu bağlantısını kopyalayabilirsin.", "Bağlantıyı Kopyala") {
            context.getSystemService(ClipboardManager::class.java)
                .setPrimaryClip(ClipData.newPlainText("Topluyo sunucu bağlantısı", link))
        }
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
