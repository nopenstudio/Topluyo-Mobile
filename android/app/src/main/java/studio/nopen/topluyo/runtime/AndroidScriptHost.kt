package studio.nopen.topluyo.runtime

import android.Manifest
import android.annotation.SuppressLint
import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationChannelGroup
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.os.Build
import android.os.PowerManager
import android.net.Uri
import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyProperties
import android.util.Base64
import androidx.core.content.ContextCompat
import androidx.annotation.Keep
import org.json.JSONObject
import java.security.KeyStore
import java.security.MessageDigest
import javax.crypto.Cipher
import javax.crypto.KeyGenerator
import javax.crypto.SecretKey
import javax.crypto.spec.GCMParameterSpec

@Keep
internal class AndroidScriptHost(
    private val context: Context,
    projectId: String,
    private val allowNotifications: Boolean,
    private val uiEvent: ((String, String) -> Unit)? = null,
) {
    private val namespace = MessageDigest.getInstance("SHA-256")
        .digest(projectId.toByteArray(Charsets.UTF_8)).joinToString("") { "%02x".format(it) }
    private val manager = context.getSystemService(NotificationManager::class.java)
    private val store = PrivateProjectStore(context, namespace)
    // Routing, API snapshots and pending events belong to this VM. Only
    // credentials and explicit preferences cross process boundaries.
    private val state = mutableMapOf<String, String>()
    private val persistent = setOf("oturum anahtarı", "etkin tema", "sessiz kanallar",
        "arka plan bildirimi", "boşta güç tasarrufu")

    fun visualPage(): String {
        val page = read("aktif ekran").ifBlank { "giriş" }
        if (page !in setOf("giriş", "sunucular", "sunucum", "kanallar", "dm", "arkadaşlar", "keşfet", "profil", "sohbet", "oluştur", "temalar", "yönetim", "bildirimler", "sesli")) {
            return ""
        }
        return (if (read("canlı mod") == "1") "1" else "0") + page
    }

    private fun rows(key: String, index: Int): List<JSONObject> = runCatching {
        val response = JSONObject(read(key))
        check(response.optString("status") == "success")
        val result = response.getJSONObject("data").getJSONObject(index.toString())
        check(result.optString("status") == "success")
        val items = result.optJSONArray("data") ?: return@runCatching emptyList()
        (0 until items.length()).mapNotNull(items::optJSONObject)
    }.getOrDefault(emptyList())

    fun avatarUrls(): Map<String, String> {
        if (read("canlı mod") != "1") return emptyMap()
        return when (read("aktif ekran")) {
            "sunucular" -> rows("başlangıç veri", 0).associate { "id:${it.optLong("id")}" to it.optString("image") }
            "keşfet" -> rows("başlangıç veri", 4).associate { "id:${it.optLong("id")}" to it.optString("image") }
            "dm" -> rows("başlangıç veri", 1).associate { "id:${it.optLong("user_id")}" to it.optString("user_image") }
            "arkadaşlar" -> rows("başlangıç veri", 2).associate { "id:${it.optLong("id")}" to it.optString("image") }
            "profil" -> {
                val label = read("kullanıcı adı").ifBlank { read("kullanıcı takma") }
                mapOf(label to read("kullanıcı görseli"))
            }
            else -> emptyMap()
        }
    }

    fun cardAction(action: Int, label: ByteArray): Boolean {
        val title = label.toString(Charsets.UTF_8)
        val live = read("canlı mod") == "1"
        if (action == 6) return menu(title)
        if (action == 3) {
            return openScreen("sesli")
        }
        if (!live) return previewCard(action, title)

        val page = read("aktif ekran")
        val id = title.removePrefix("id:").takeIf { title.startsWith("id:") }?.toLongOrNull() ?: 0
        val selected = when (action) {
            1 -> rows("başlangıç veri", 4).singleOrNull { it.optLong("id") == id }
            2 -> rows("sunucu veri", 0).singleOrNull { it.optLong("id") == id && it.optInt("type") == 1 }
            4 -> rows("başlangıç veri", 0).singleOrNull { it.optLong("id") == id }
            5 -> {
                if (page == "arkadaşlar") rows("başlangıç veri", 2).singleOrNull {
                    it.optLong("id") == id && it.optInt("accept") == 1
                } else rows("başlangıç veri", 1).singleOrNull { it.optLong("user_id") == id }
            }
            else -> null
        }
        val display = when {
            action == 2 -> selected?.optString("title")
            action == 5 -> selected?.optString(if (page == "arkadaşlar") "nick" else "user_nick")
            else -> selected?.optString("name")
        }
        if (id <= 0 || display.isNullOrBlank()) {
            uiEvent?.invoke("kart durumu", "Hata: Seçilen kaydın kimliği doğrulanamadı.")
            return false
        }

        return when (action) {
            1 -> store("katılacak sunucu", id.toString())
            2 -> store("aktif kanal", id.toString()) &&
                store("aktif kanal adı", display) &&
                store("sohbet türü", "kanal") && store("sohbet dönüşü", page) &&
                store("kanal veri", "") && store("giriş aşaması", "geçmiş") &&
                store("ekran isteği", "sohbet")
            4 -> store("aktif sunucu", id.toString()) &&
                store("aktif sunucu adı", display) && store("sunucu veri", "") &&
                store("giriş aşaması", "kanallar") && openScreen("kanallar")
            5 -> store("aktif kişi", id.toString()) && store("aktif kişi adı", display) &&
                store("sohbet türü", "dm") && store("sohbet dönüşü", page) &&
                store("kanal veri", "") && store("giriş aşaması", "kişi geçmişi") &&
                store("ekran isteği", "sohbet")
            else -> false
        }
    }

    private fun previewCard(action: Int, title: String): Boolean {
        val page = read("aktif ekran")
        return when (action) {
            1 -> {
                uiEvent?.invoke("kart durumu", "Topluluğa katılmak için canlı oturum açın.")
                false
            }
            2 -> title.startsWith("# ") && store("önizleme kanal", title.removePrefix("# ")) &&
                store("sohbet türü", "kanal") && store("sohbet dönüşü", page) && store("ekran isteği", "sohbet")
            4 -> store("aktif sunucu adı", title) && openScreen("kanallar")
            5 -> store("aktif kişi adı", title) && store("sohbet türü", "dm") &&
                store("sohbet dönüşü", page) && store("ekran isteği", "sohbet")
            else -> false
        }
    }

    private fun openScreen(page: String): Boolean {
        val current = read("aktif ekran").ifBlank { "giriş" }
        if (current != page) store("ekran dönüşü:$page", current)
        return store("ekran isteği", page)
    }

    private fun toggle(key: String, defaultOn: Boolean): Boolean {
        val current = read(key)
        val on = if (current.isEmpty()) defaultOn else current == "1"
        return store(key, if (on) "0" else "1")
    }

    private fun ownerGroup(): JSONObject? {
        val id = read("sahip sunucu").toLongOrNull() ?: return null
        val owner = read("kullanıcı kimlik").toLongOrNull() ?: return null
        return rows("başlangıç veri", 0).singleOrNull { it.optLong("id") == id && it.optLong("owner_id") == owner }
    }

    private fun ownedLink(): String {
        val nick = ownerGroup()?.optString("nick").orEmpty()
        return if (nick.isBlank()) "" else "https://topluyo.com/${Uri.encode(nick)}"
    }

    private fun pendingFriend(action: String): Boolean {
        val id = action.substringAfter(':').toLongOrNull() ?: return false
        val pending = rows("başlangıç veri", 2).any {
            it.optLong("id") == id && it.optInt("accept") == 0 && it.optInt("direction") == -1
        }
        if (!pending) return false
        store("arkadaş istek kimliği", id.toString())
        store("arkadaş kabul", if (action.startsWith("istek kabul:")) "1" else "0")
        return store("ekran isteği", "arkadaş isteğini tamamla")
    }

    private fun menu(action: String): Boolean {
        val page = read("aktif ekran").ifBlank { "giriş" }
        val live = read("canlı mod") == "1"
        if (action.startsWith("istek kabul:") || action.startsWith("istek ret:")) return pendingFriend(action)
        if (action.startsWith("sesli oda:")) {
            val id = action.substringAfter(':').toLongOrNull() ?: return false
            val room = rows("sunucu veri", 0).singleOrNull { it.optLong("id") == id && it.optInt("type") == 2 }
                ?: return false
            store("aktif sesli oda", room.optString("title"))
            return openScreen("sesli")
        }
        return when (action) {
            "arkadaş" -> openScreen("arkadaşlar")
            "bildirimler" -> {
                store("bildirim yüklendi", "")
                openScreen("bildirimler")
            }
            "ayarlar" -> menuRoute("temalar")
            "google girişi", "parola yardımı" -> platform("uygulama menüsü", action)
            "sunucu yönet" -> (!live || ownerGroup() != null) && openScreen("yönetim")
            "sunucu kaydet" -> store("ekran isteği", "sunucu kaydet")
            "sunucu web" -> platform("sunucu web", ownedLink())
            "davet paylaş" -> platform("davet paylaş", ownedLink())
            "silme isteği" -> {
                if (live && ownerGroup() != null) platform("sunucu silme onayı")
                else platform("uygulama menüsü", "önizleme silme")
            }
            "kanallar" -> menuRoute("kanallar")
            "kanal işlemleri" -> platform("uygulama menüsü", "kanal işlemleri")
            "sunucu oluştur", "davetle katıl" -> {
                store("oluşturma eylemi", if (action == "sunucu oluştur") "sunucu" else "davet")
                openScreen("oluştur")
            }
            "oluştur kapat" -> store("oluşturma eylemi", "") && store("ekran isteği", "oluştur")
            "sunucu ikon", "herkese açık", "sadece davetle" -> platform("uygulama menüsü", "oluşturma seçenekleri")
            "sesli sohbet" -> store("aktif sesli oda", "") && openScreen("sesli")
            "ses sohbet" -> {
                val previous = read("ekran dönüşü:sesli")
                if (previous == "sohbet") store("ekran isteği", previous)
                else if (!live) {
                    store("sohbet türü", "kanal")
                    store("sohbet dönüşü", "kanallar")
                    store("önizleme kanal", "geliştirme")
                    store("ekran isteği", "sohbet")
                } else platform("uygulama menüsü", "ses sohbet")
            }
            "mikrofon", "hoparlör" -> !live && toggle("önizleme $action", true) && store("ekran isteği", "sesli")
            "sohbet arama" -> toggle("sohbet arama", false) && store("ekran isteği", "sohbet arama")
            "bildirimleri oku" -> store("ekran isteği", action)
            "örnek istek kabul", "örnek istek ret" -> {
                store("önizleme arkadaş isteği", "0")
                store("önizleme kabul", if (action == "örnek istek kabul") "1" else "0")
                store("ekran isteği", page)
            }
            "bildirim değiştir", "tasarruf değiştir" -> {
                val key = if (action == "bildirim değiştir") "arka plan bildirimi" else "boşta güç tasarrufu"
                toggle(key, true) && store("ekran isteği", "temalar")
            }
            "pil muafiyeti" -> platform("uygulama menüsü", "pil muafiyeti")
            "sakin karbon" -> store("etkin tema", "sakin-karbon") && store("ekran isteği", "temalar")
            "turbo tema" -> platform("uygulama menüsü", "turbo tema")
            "profil düzenle" -> store("profil aç", "1") && openScreen("profil")
            "cihaz bilgisi" -> platform("uygulama menüsü", "cihaz bilgisi")
            "çıkış isteği" -> platform("uygulama menüsü", "çıkış isteği")
            "geri" -> store("ekran isteği", read("ekran dönüşü:$page").ifBlank { "sunucular" })
            else -> false
        }
    }

    private fun platform(event: String, value: String = ""): Boolean {
        uiEvent?.invoke(event, value)
        return false
    }

    fun menuRoute(page: String): Boolean = when (page) {
        "kanallar" -> {
            val id = read("sahip sunucu")
            if (id.isNotBlank() && id != read("aktif sunucu")) {
                store("aktif sunucu", id)
                store("aktif sunucu adı", read("sahip sunucu adı"))
                store("sunucu veri", "")
                store("giriş aşaması", "kanallar")
            } else if (id.isBlank() && read("canlı mod") != "1") {
                store("aktif sunucu adı", "Nopen Community")
            }
            openScreen(page)
        }
        "temalar" -> {
            val power = context.getSystemService(PowerManager::class.java)
            store("pil muafiyeti", if (power?.isIgnoringBatteryOptimizations(context.packageName) == true) "1" else "0")
            openScreen(page)
        }
        "sunucu sil" -> ownerGroup() != null && store("ekran isteği", page)
        "çıkış yap" -> {
            if (store("oturum anahtarı", "")) {
                state.clear()
                store("ekran isteği", "giriş")
            } else false
        }
        "cihaz girişi" -> store("cihaz sekmesi açık", "1") && store("ekran isteği", "giriş")
        else -> false
    }

    fun androidCall(operation: Int, arguments: Array<ByteArray>, options: Int): ByteArray = runCatching {
        val values = arguments.map { it.toString(Charsets.UTF_8) }
        fun result(ok: Boolean): ByteArray = byteArrayOf(if (ok) 1 else 0)
        when (operation) {
            0 -> result(post(values[0], values[1], values[2], values[3], options and 1 != 0, options and 2 != 0))
            1 -> result(clear(values[0]))
            2 -> read(values[0]).toByteArray(Charsets.UTF_8)
            3 -> {
                val key = values[0]
                if (key == "profil paylaş") return@runCatching result(shareProfile())
                if (uiEvent != null && key in setOf("giriş durumu", "pano isteği", "başlangıç isteği", "kart durumu")) {
                    uiEvent.invoke(key, values[1])
                    result(true)
                } else result(store(key, values[1]))
            }
            else -> byteArrayOf()
        }
    }.getOrDefault(byteArrayOf())

    private fun shareProfile(): Boolean {
        val nick = if (read("canlı mod") == "1") read("kullanıcı takma") else "deniz"
        if (nick.isBlank()) return false
        val link = "https://topluyo.com/@${Uri.encode(nick)}"
        val send = Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT, link)
        val chooser = Intent.createChooser(send, "Topluyo profilini paylaş").addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
        return runCatching { context.startActivity(chooser) }.isSuccess
    }

    fun post(title: String, body: String, group: String, id: String, sound: Boolean, vibration: Boolean): Boolean {
        val notifications = manager ?: return false
        if (!canNotify(notifications) || id.isBlank() || id.length > 128 || group.length > 96) return false
        val groupId = "$namespace:${group.ifBlank { "Nopen" }}"
        notifications.createNotificationChannelGroup(NotificationChannelGroup(groupId, group.ifBlank { "Nopen" }))
        val channelId = "$groupId:${if (sound) 1 else 0}${if (vibration) 1 else 0}"
        val channel = NotificationChannel(
            channelId, group.ifBlank { "Nopen" },
            if (sound || vibration) NotificationManager.IMPORTANCE_DEFAULT else NotificationManager.IMPORTANCE_LOW,
        ).apply {
            this.group = groupId
            if (!sound) setSound(null, null)
            enableVibration(vibration)
        }
        notifications.createNotificationChannel(channel)
        val notification = Notification.Builder(context, channelId)
            .setSmallIcon(android.R.drawable.ic_dialog_email)
            .setContentTitle(title.take(128))
            .setContentText(body.take(1024))
            .setStyle(Notification.BigTextStyle().bigText(body.take(4096)))
            .setGroup(groupId)
            .setAutoCancel(true)
            .setOnlyAlertOnce(true)
            .setVisibility(Notification.VISIBILITY_PRIVATE)
        context.packageManager.getLaunchIntentForPackage(context.packageName)?.let {
            it.addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP or Intent.FLAG_ACTIVITY_CLEAR_TOP or Intent.FLAG_ACTIVITY_NEW_TASK)
            notification.setContentIntent(PendingIntent.getActivity(
                context, 0, it, PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT,
            ))
        }
        return runCatching {
            notifications.notify("$namespace:$id", 1, notification.build())
        }.isSuccess
    }

    fun clear(id: String): Boolean {
        val notifications = manager ?: return false
        if (!allowNotifications) return false
        if (id.isEmpty()) {
            notifications.activeNotifications.filter { it.tag?.startsWith("$namespace:") == true }
                .forEach { notifications.cancel(it.tag, it.id) }
        } else {
            notifications.cancel("$namespace:$id", 1)
        }
        return true
    }

    fun store(key: String, value: String): Boolean {
        if (key.isBlank() || key.length > 128 || value.length > 262144) return false
        if (key in persistent && !store.write(key, value)) return false
        state[key] = value
        return true
    }

    fun read(key: String): String = when (key) {
        "platform canlı bağlantısı" -> "1"
        else -> state[key] ?: if (key in persistent) state.getOrPut(key) { store.read(key).orEmpty() } else ""
    }

    private fun canNotify(notifications: NotificationManager): Boolean =
        allowNotifications && read("arka plan bildirimi") != "0" && notifications.areNotificationsEnabled() &&
            (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU ||
                ContextCompat.checkSelfPermission(context, Manifest.permission.POST_NOTIFICATIONS) ==
                PackageManager.PERMISSION_GRANTED)
}

private class PrivateProjectStore(context: Context, namespace: String) {
    private val preferences = context.getSharedPreferences("nopen-private-$namespace", Context.MODE_PRIVATE)
    private val alias = "nopen-project-$namespace"

    // SharedPreferences.edit from KTX discards the synchronous commit result.
    @SuppressLint("UseKtx")
    fun write(key: String, value: String): Boolean {
        if (!validKey(key) || value.length > 262144) return false
        if (value.isEmpty()) return preferences.edit().remove(key).commit()
        return runCatching {
            val cipher = Cipher.getInstance(TRANSFORMATION)
            cipher.init(Cipher.ENCRYPT_MODE, secretKey())
            cipher.updateAAD(key.toByteArray(Charsets.UTF_8))
            val encrypted = cipher.doFinal(value.toByteArray(Charsets.UTF_8))
            val encoded = Base64.encodeToString(cipher.iv + encrypted, Base64.NO_WRAP)
            preferences.edit().putString(key, encoded).commit()
        }.getOrDefault(false)
    }

    fun read(key: String): String? {
        if (!validKey(key)) return null
        val stored = preferences.getString(key, null) ?: return null
        return runCatching {
            val bytes = Base64.decode(stored, Base64.NO_WRAP)
            require(bytes.size >= IV_BYTES + TAG_BITS / 8)
            val cipher = Cipher.getInstance(TRANSFORMATION)
            cipher.init(Cipher.DECRYPT_MODE, secretKey(), GCMParameterSpec(TAG_BITS, bytes, 0, IV_BYTES))
            cipher.updateAAD(key.toByteArray(Charsets.UTF_8))
            cipher.doFinal(bytes, IV_BYTES, bytes.size - IV_BYTES).toString(Charsets.UTF_8)
        }.getOrNull()
    }

    private fun secretKey(): SecretKey = synchronized(keyLock) {
        val keyStore = KeyStore.getInstance("AndroidKeyStore").apply { load(null) }
        (keyStore.getKey(alias, null) as? SecretKey) ?: KeyGenerator.getInstance(
            KeyProperties.KEY_ALGORITHM_AES, "AndroidKeyStore",
        ).apply {
            init(KeyGenParameterSpec.Builder(alias, KeyProperties.PURPOSE_ENCRYPT or KeyProperties.PURPOSE_DECRYPT)
                .setBlockModes(KeyProperties.BLOCK_MODE_GCM)
                .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE)
                .setKeySize(256)
                .build())
        }.generateKey()
    }

    private fun validKey(key: String): Boolean = key.isNotBlank() && key.length <= 128

    private companion object {
        private const val TRANSFORMATION = "AES/GCM/NoPadding"
        private const val IV_BYTES = 12
        private const val TAG_BITS = 128
        private val keyLock = Any()
    }
}
