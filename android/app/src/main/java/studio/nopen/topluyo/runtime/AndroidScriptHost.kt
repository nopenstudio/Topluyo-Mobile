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

    fun visualPage(): String {
        val page = read("aktif ekran")
        if (page !in setOf("sunucular", "sunucum", "dm", "arkadaşlar", "keşfet", "profil", "sohbet", "oluştur", "temalar")) {
            return ""
        }
        return (if (read("canlı mod") == "1") "1" else "0") + page
    }

    fun cardAction(action: Int, label: ByteArray): Boolean {
        if (action == 3) {
            uiEvent?.invoke("kart durumu", "Sesli oda bu önizlemede kullanılamıyor.")
            return false
        }
        val title = label.toString(Charsets.UTF_8)
        if (action == 2) {
            return read("canlı mod") != "1" &&
                title in setOf("# duyurular", "# genel", "# geliştirme") &&
                store("önizleme kanal", title.removePrefix("# "))
        }
        if (action != 1) return false
        if (read("canlı mod") != "1") {
            uiEvent?.invoke("kart durumu", "Topluluğa katılmak için canlı oturum açın.")
            return false
        }
        val id = runCatching {
            val response = JSONObject(read("başlangıç veri"))
            check(response.optString("status") == "success")
            val result = response.getJSONObject("data").getJSONObject("4")
            check(result.optString("status") == "success")
            val groups = result.getJSONArray("data")
            (0 until groups.length()).map(groups::getJSONObject)
                .filter { it.optString("name") == title }
                .single().getLong("id").takeIf { it > 0 }
        }.getOrNull()
        if (id != null && store("katılacak sunucu", id.toString())) return true
        uiEvent?.invoke("kart durumu", "Hata: Topluluk kimliği doğrulanamadı.")
        return false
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
                if (uiEvent != null && key in setOf("giriş durumu", "pano isteği", "başlangıç isteği", "kart durumu")) {
                    uiEvent.invoke(key, values[1])
                    result(true)
                } else result(store(key, values[1]))
            }
            else -> byteArrayOf()
        }
    }.getOrDefault(byteArrayOf())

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

    fun store(key: String, value: String): Boolean = store.write(key, value)
    fun read(key: String): String = store.read(key).orEmpty()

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
