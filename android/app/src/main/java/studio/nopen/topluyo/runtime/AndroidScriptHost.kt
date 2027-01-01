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
    private var pendingDirectFrame = ""

    fun visualPage(): String {
        val page = read("aktif ekran")
        if (page !in setOf("sunucular", "sunucum", "kanallar", "dm", "arkadaşlar", "keşfet", "profil", "sohbet", "oluştur", "temalar")) {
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
        if (action == 3) {
            uiEvent?.invoke("kart durumu", "Sesli oda bu önizlemede kullanılamıyor.")
            return false
        }
        if (!live) {
            if (action == 2 && title in setOf("# duyurular", "# genel", "# geliştirme")) {
                return store("önizleme kanal", title.removePrefix("# "))
            }
            if (action == 1) uiEvent?.invoke("kart durumu", "Topluluğa katılmak için canlı oturum açın.")
            return false
        }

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
                store("kart hedefi", "sohbet")
            4 -> store("aktif sunucu", id.toString()) &&
                store("aktif sunucu adı", display) && store("sunucu veri", "") &&
                store("giriş aşaması", "kanallar") && store("kart hedefi", "kanallar")
            5 -> store("aktif kişi", id.toString()) && store("aktif kişi adı", display) &&
                store("sohbet türü", "dm") && store("sohbet dönüşü", page) &&
                store("kanal veri", "") && store("giriş aşaması", "kişi geçmişi") &&
                store("kart hedefi", "sohbet")
            else -> false
        }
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
        if (key == "bekleyen olay") {
            pendingDirectFrame = value
            return true
        }
        return store.write(key, value)
    }

    fun read(key: String): String = when (key) {
        "bekleyen olay" -> pendingDirectFrame
        "platform canlı bağlantısı" -> "1"
        else -> store.read(key).orEmpty()
    }

    private fun canNotify(notifications: NotificationManager): Boolean =
        allowNotifications && notifications.areNotificationsEnabled() &&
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
