package studio.nopen.topluyo.ui

import android.app.AlertDialog
import android.app.Notification
import android.app.NotificationManager
import android.content.Context
import android.content.Intent
import android.provider.Settings
import androidx.core.net.toUri

internal class TopluyoMenus(private val context: Context, private val navigate: (String) -> Unit) {
    fun show(action: String) {
        when (action) {
            "ayarlar" -> {
                AlertDialog.Builder(context).setTitle("Ayarlar")
                    .setItems(arrayOf("Görünüm ve Temalar", "Android bildirim ayarları")) { _, index ->
                        if (index == 0) navigate("temalar") else notificationSettings()
                    }.setNegativeButton("Kapat", null).show()
            }
            "bildirimler" -> {
                val manager = context.getSystemService(NotificationManager::class.java)
                val lines = manager?.activeNotifications.orEmpty().filter { it.tag != null }
                    .sortedByDescending { it.postTime }.take(20)
                    .mapNotNull { it.notification.extras.getCharSequence(Notification.EXTRA_TITLE) }
                AlertDialog.Builder(context).setTitle("Cihazdaki Topluyo bildirimleri")
                    .setMessage(lines.joinToString("\n").ifBlank { "Yeni bildirim yok." })
                    .setNeutralButton("Ayarlar") { _, _ -> notificationSettings() }
                    .setPositiveButton("Kapat", null).show()
            }
            "sesli sohbet" -> AlertDialog.Builder(context).setTitle("Sesli Sohbet")
                .setMessage("Sesli odaya katılım bu mobil sürümde kullanılamıyor.")
                .setPositiveButton("Kapat", null).show()
        }
    }

    fun server(link: String) {
        val entries = if (link.isBlank()) arrayOf("Kanalları göster")
        else arrayOf("Kanalları göster", "Topluyo web sayfasını aç", "Davet bağlantısını paylaş")
        AlertDialog.Builder(context).setTitle("Sunucuyu Yönet").setItems(entries) { _, index ->
            when (index) {
                0 -> navigate("kanallar")
                1 -> launch(Intent(Intent.ACTION_VIEW, link.toUri()))
                2 -> shareInvite(link)
            }
        }.setNegativeButton("Kapat", null).show()
    }

    fun shareInvite(link: String) {
        if (link.isBlank()) {
            AlertDialog.Builder(context).setTitle("Davet Bağlantısı")
                .setMessage("Paylaşılabilir bağlantı canlı sunucudan alınır.")
                .setPositiveButton("Kapat", null).show()
            return
        }
        val intent = Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT, link)
        launch(Intent.createChooser(intent, "Davet bağlantısını paylaş"))
    }

    private fun notificationSettings() = launch(Intent(Settings.ACTION_APP_NOTIFICATION_SETTINGS)
        .putExtra(Settings.EXTRA_APP_PACKAGE, context.packageName))

    private fun launch(intent: Intent) {
        if (runCatching { context.startActivity(intent) }.isFailure) {
            AlertDialog.Builder(context).setMessage("İşlem bu cihazda açılamadı.")
                .setPositiveButton("Kapat", null).show()
        }
    }
}
