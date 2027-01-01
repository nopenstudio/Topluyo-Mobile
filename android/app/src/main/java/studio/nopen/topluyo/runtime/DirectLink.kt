package studio.nopen.topluyo.runtime

import android.os.Handler
import android.os.HandlerThread
import androidx.annotation.Keep

@Keep
private object NativeDirectLink {
    init { System.loadLibrary("topluyo_jni") }

    external fun open(key: ByteArray, server: Long, channel: Long): Long
    external fun receive(handle: Long): ByteArray?
    external fun close(handle: Long)
}

/** Keeps one authenticated V210 subscription while the mobile document is active. */
internal class DirectLink(private val onText: (String) -> Unit) : AutoCloseable {
    private class Session(val key: String, val server: Long, val channel: Long)

    private val thread = HandlerThread("Topluyo direct").apply { start() }
    private val handler = Handler(thread.looper)
    private var target: Session? = null
    private var connection = 0L
    private var retry = 500L
    private val pump = Runnable { poll() }

    fun update(key: String, server: Long = 0, channel: Long = 0) {
        handler.post {
            val previous = target
            if (previous?.key == key && previous.server == server && previous.channel == channel) return@post
            handler.removeCallbacks(pump)
            disconnect()
            target = if (key.isBlank()) null else Session(key, server, channel)
            retry = 500
            if (target != null) handler.post(pump)
        }
    }

    private fun poll() {
        val session = target ?: return
        if (connection == 0L) {
            val key = session.key.toByteArray(Charsets.UTF_8)
            connection = try {
                NativeDirectLink.open(key, session.server, session.channel)
            } finally {
                key.fill(0)
            }
        }
        val data = if (connection == 0L) null else NativeDirectLink.receive(connection)
        if (data == null) {
            disconnect()
            handler.postDelayed(pump, retry)
            retry = (retry * 2).coerceAtMost(30_000)
            return
        }
        retry = 500
        if (data.isNotEmpty()) onText(SecretRedactor.redact(data.toString(Charsets.UTF_8), session.key))
        handler.post(pump)
    }

    private fun disconnect() {
        if (connection != 0L) NativeDirectLink.close(connection)
        connection = 0L
    }

    override fun close() {
        handler.post {
            target = null
            handler.removeCallbacks(pump)
            disconnect()
            thread.quitSafely()
        }
    }
}
