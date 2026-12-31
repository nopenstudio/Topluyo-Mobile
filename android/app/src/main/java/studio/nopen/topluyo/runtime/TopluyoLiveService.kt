package studio.nopen.topluyo.runtime

import android.annotation.SuppressLint
import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.net.ConnectivityManager
import android.net.Network
import android.net.NetworkCapabilities
import android.net.NetworkRequest
import android.os.Build
import android.os.IBinder
import android.os.PowerManager
import android.provider.Settings
import androidx.core.content.ContextCompat
import androidx.core.net.toUri
import studio.nopen.topluyo.R
import studio.nopen.topluyo.TopluyoActivity
import java.util.Collections
import java.util.concurrent.atomic.AtomicInteger

object SecretRedactor {
    fun redact(text: String, secret: String): String =
        if (secret.isEmpty()) text else text.replace(secret, "[GIZLI]")
}

class NotificationDeduplicator(private val maxEntries: Int = 512) {
    private val seen = Collections.synchronizedSet(LinkedHashSet<String>())

    fun shouldDeliver(eventId: String): Boolean {
        if (eventId.isBlank()) return false
        synchronized(seen) {
            if (!seen.add(eventId)) return false
            if (seen.size > maxEntries) {
                val oldest = seen.iterator().next()
                seen.remove(oldest)
            }
            return true
        }
    }
}

/**
 * Android 14+ ForegroundService keeping Topluyo's /!direct live connection
 * resilient across Doze and network handovers using ConnectivityManager.NetworkCallback
 * and strictly bounded short PARTIAL_WAKE_LOCK bursts (never held indefinitely).
 */
class TopluyoLiveService : Service() {
    private var connectivityManager: ConnectivityManager? = null
    private var networkCallback: ConnectivityManager.NetworkCallback? = null
    private val reconnectCounter = AtomicInteger(0)

    override fun onBind(intent: Intent?): IBinder? = null

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        ensureChannel()
        val notification = buildForegroundNotification()
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE) {
            startForeground(
                NOTIFICATION_ID,
                notification,
                ServiceInfo.FOREGROUND_SERVICE_TYPE_REMOTE_MESSAGING or
                    ServiceInfo.FOREGROUND_SERVICE_TYPE_DATA_SYNC,
            )
        } else {
            startForeground(NOTIFICATION_ID, notification)
        }
        registerNetworkCallback()
        return START_STICKY
    }

    override fun onDestroy() {
        unregisterNetworkCallback()
        super.onDestroy()
    }

    private fun ensureChannel() {
        val manager = getSystemService(NotificationManager::class.java) ?: return
        val channel = NotificationChannel(
            CHANNEL_ID,
            getString(R.string.live_service_channel_name),
            NotificationManager.IMPORTANCE_LOW,
        ).apply {
            description = getString(R.string.live_service_channel_desc)
            setShowBadge(false)
        }
        manager.createNotificationChannel(channel)
    }

    private fun buildForegroundNotification(): Notification {
        val launchIntent = Intent(this, TopluyoActivity::class.java).apply {
            addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP or Intent.FLAG_ACTIVITY_CLEAR_TOP)
        }
        val pendingIntent = PendingIntent.getActivity(
            this,
            0,
            launchIntent,
            PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT,
        )
        return Notification.Builder(this, CHANNEL_ID)
            .setSmallIcon(R.drawable.ic_launcher_foreground)
            .setContentTitle(getString(R.string.app_name))
            .setContentText(getString(R.string.live_service_status))
            .setContentIntent(pendingIntent)
            .setOngoing(true)
            .build()
    }

    private fun registerNetworkCallback() {
        if (networkCallback != null) return
        val manager = getSystemService(ConnectivityManager::class.java) ?: return
        val callback = object : ConnectivityManager.NetworkCallback() {
            override fun onAvailable(network: Network) {
                triggerScopedReconnectBurst()
            }
        }
        val request = NetworkRequest.Builder()
            .addCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET)
            .build()
        runCatching {
            manager.registerNetworkCallback(request, callback)
            connectivityManager = manager
            networkCallback = callback
        }
    }

    private fun unregisterNetworkCallback() {
        val callback = networkCallback ?: return
        runCatching { connectivityManager?.unregisterNetworkCallback(callback) }
        networkCallback = null
    }

    fun triggerScopedReconnectBurst(work: () -> Unit = {}) {
        reconnectCounter.incrementAndGet()
        withScopedWakeLock(this, MAX_WAKE_LOCK_MS, work)
    }

    fun reconnectBurstCount(): Int = reconnectCounter.get()

    companion object {
        const val CHANNEL_ID = "topluyo_live_connection"
        const val NOTIFICATION_ID = 701
        const val MAX_WAKE_LOCK_MS = 5_000L

        fun start(context: Context) {
            val intent = Intent(context, TopluyoLiveService::class.java)
            ContextCompat.startForegroundService(context, intent)
        }

        fun stop(context: Context) {
            val intent = Intent(context, TopluyoLiveService::class.java)
            context.stopService(intent)
        }

        @SuppressLint("WakelockTimeout")
        fun withScopedWakeLock(context: Context, durationMs: Long = MAX_WAKE_LOCK_MS, block: () -> Unit) {
            val bounded = durationMs.coerceIn(250L, MAX_WAKE_LOCK_MS)
            val pm = context.getSystemService(PowerManager::class.java)
            val lock = pm?.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "studio.nopen.topluyo:direct-burst")
            lock?.setReferenceCounted(false)
            try {
                lock?.acquire(bounded)
                block()
            } finally {
                if (lock?.isHeld == true) {
                    runCatching { lock.release() }
                }
            }
        }

        fun isIgnoringBatteryOptimizations(context: Context): Boolean {
            val pm = context.getSystemService(PowerManager::class.java) ?: return false
            return pm.isIgnoringBatteryOptimizations(context.packageName)
        }

        @SuppressLint("BatteryLife")
        fun batteryOptimizationExemptionIntent(context: Context): Intent =
            Intent(Settings.ACTION_REQUEST_IGNORE_BATTERY_OPTIMIZATIONS).apply {
                data = "package:${context.packageName}".toUri()
            }
    }
}
