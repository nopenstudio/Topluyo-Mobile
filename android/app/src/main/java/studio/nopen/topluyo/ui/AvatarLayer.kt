package studio.nopen.topluyo.ui

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Path
import android.graphics.Rect
import android.graphics.RectF
import android.util.LruCache
import android.view.View
import androidx.core.graphics.withClip
import java.io.ByteArrayOutputStream
import java.net.URI
import java.util.concurrent.Executors
import javax.net.ssl.HttpsURLConnection

/** Non-interactive, clipped image layer over Vulkan's vector fallbacks. */
internal class AvatarLayer(context: Context) : View(context), AutoCloseable {
    private data class Target(val url: String, val box: RectF, val clip: RectF, val circle: Boolean)

    private val worker = Executors.newFixedThreadPool(2)
    private val cache = object : LruCache<String, Bitmap>(4 * 1024 * 1024) {
        override fun sizeOf(key: String, value: Bitmap): Int = value.allocationByteCount
    }
    private val failures = object : LruCache<String, Unit>(128) {}
    private val pending = mutableSetOf<String>()
    private val mask = Path()
    private val crop = Rect()
    private val brush = Paint(Paint.ANTI_ALIAS_FLAG or Paint.FILTER_BITMAP_FLAG)
    private var targets = emptyList<Target>()
    private var closed = false

    init { importantForAccessibility = IMPORTANT_FOR_ACCESSIBILITY_NO }

    fun show(geometry: ByteArray, urls: Map<String, String>) {
        if (closed) return
        val selected = geometry.toString(Charsets.UTF_8).lineSequence().take(40).mapNotNull { line ->
            val values = line.split('\t', limit = 10)
            if (values.size != 10) return@mapNotNull null
            val key = values[9]
            val url = if (key in LOCAL_IMAGES) key else safeAvatarUrl(urls[key].orEmpty()) ?: return@mapNotNull null
            val points = values.subList(1, 9).map { it.toFloatOrNull()?.takeIf(Float::isFinite) ?: return@mapNotNull null }
            Target(
                url,
                RectF(points[0], points[1], points[0] + points[2], points[1] + points[3]),
                RectF(points[4], points[5], points[4] + points[6], points[5] + points[7]),
                values[0] == "1",
            )
        }.toList()
        if (selected == targets) return
        targets = selected
        targets.map(Target::url).distinct().forEach(::load)
        invalidate()
    }

    private fun load(url: String) {
        if (cache[url] != null || failures[url] != null || pending.size >= 32 || !pending.add(url)) return
        worker.execute {
            val bitmap = runCatching {
                if (url in LOCAL_IMAGES) context.assets.open("reference/${url.substringAfter(':')}.png")
                    .use { BitmapFactory.decodeStream(it) }
                else download(url)
            }.getOrNull()
            post {
                pending.remove(url)
                if (!closed) {
                    if (bitmap != null) cache.put(url, bitmap) else failures.put(url, Unit)
                    targets.map(Target::url).distinct().forEach(::load)
                    invalidate()
                }
            }
        }
    }

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        for ((url, box, clip, circle) in targets) {
            val bitmap = cache[url] ?: continue
            val cover = url in LOCAL_COVERS
            val radius = box.width() * if (cover || url == "ref:logo") 0f else if (circle) .5f else .21f
            mask.rewind()
            mask.addRoundRect(box, radius, radius, Path.Direction.CW)
            if (cover) {
                crop.set(0, 0, bitmap.width, bitmap.height)
            } else {
                val side = minOf(bitmap.width, bitmap.height)
                val x = (bitmap.width - side) / 2
                val y = (bitmap.height - side) / 2
                crop.set(x, y, x + side, y + side)
            }
            canvas.withClip(clip) { withClip(mask) { drawBitmap(bitmap, crop, box, brush) } }
        }
    }

    override fun close() {
        closed = true
        targets = emptyList()
        worker.shutdownNow()
        cache.evictAll()
        failures.evictAll()
    }

    private fun download(url: String): Bitmap? {
        val connection = URI(url).toURL().openConnection() as HttpsURLConnection
        return try {
            connection.instanceFollowRedirects = false
            connection.connectTimeout = 4_000
            connection.readTimeout = 4_000
            connection.setRequestProperty("Accept", "image/png,image/jpeg,image/webp")
            if (connection.responseCode != 200 || connection.contentLengthLong > MAX_ENCODED_BYTES ||
                connection.contentType?.substringBefore(';') !in IMAGE_TYPES
            ) return null
            val image = connection.inputStream.use { source ->
                val buffer = ByteArray(8192)
                val out = ByteArrayOutputStream()
                while (true) {
                    val read = source.read(buffer)
                    if (read < 0) break
                    if (out.size() + read > MAX_ENCODED_BYTES) return null
                    out.write(buffer, 0, read)
                }
                out.toByteArray()
            }
            val bounds = BitmapFactory.Options().apply { inJustDecodeBounds = true }
            BitmapFactory.decodeByteArray(image, 0, image.size, bounds)
            if (bounds.outWidth !in 1..4096 || bounds.outHeight !in 1..4096) return null
            var sample = 1
            while (maxOf(bounds.outWidth, bounds.outHeight) / sample > 192) sample *= 2
            BitmapFactory.decodeByteArray(image, 0, image.size, BitmapFactory.Options().apply { inSampleSize = sample })
        } finally {
            connection.disconnect()
        }
    }

    companion object {
        private const val MAX_ENCODED_BYTES = 512 * 1024
        private val LOCAL_COVERS = setOf("ref:discover-cover", "ref:server-cover")
        private val LOCAL_IMAGES = setOf("deniz", "kerem", "logo", "login-logo", "mert", "selin", "seyit", "zeynep", "nopen", "game", "shield", "code")
            .map { "ref:$it" }.toSet() + LOCAL_COVERS
        private val IMAGE_TYPES = setOf("image/png", "image/jpeg", "image/webp")

        internal fun safeAvatarUrl(value: String): String? = runCatching {
            val address = if (value.startsWith("CDN::/")) {
                "https://topluyo.com/!cdn/" + value.removePrefix("CDN::/")
            } else value
            val uri = URI(address)
            val host = uri.host?.lowercase()
            check(uri.scheme == "https" && uri.userInfo == null && uri.port in setOf(-1, 443) &&
                (host == "topluyo.com" || host?.endsWith(".topluyo.com") == true) &&
                uri.rawPath?.startsWith('/') == true && uri.normalize().rawPath == uri.rawPath &&
                uri.rawPath?.contains('%') == false && uri.rawQuery == null && uri.rawFragment == null)
            uri.toASCIIString()
        }.getOrNull()
    }
}
