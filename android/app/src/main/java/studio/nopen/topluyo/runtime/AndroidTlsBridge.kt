package studio.nopen.topluyo.runtime

import androidx.annotation.Keep
import java.io.ByteArrayInputStream
import java.io.File
import java.nio.ByteBuffer
import java.security.KeyStore
import java.security.cert.CertPathBuilderException
import java.security.cert.CertPathValidatorException
import java.security.cert.CertificateException
import java.security.cert.CertificateFactory
import java.security.cert.X509Certificate
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.atomic.AtomicLong
import javax.net.ssl.SNIHostName
import javax.net.ssl.SSLContext
import javax.net.ssl.SSLEngine
import javax.net.ssl.SSLEngineResult.HandshakeStatus
import javax.net.ssl.SSLEngineResult.Status
import javax.net.ssl.SSLHandshakeException
import javax.net.ssl.SSLPeerUnverifiedException
import javax.net.ssl.TrustManagerFactory
import javax.net.ssl.X509TrustManager

/**
 * Real Android / JVM TLS 1.2/1.3 backend bridging NopenOS API 3.5's `tls.h`
 * to platform `SSLEngine` + `X509TrustManager` with mandatory SNI, hostname
 * verification (`HTTPS`), custom CA PEM/file support, and strict F1 close_notify tracking.
 */
@Keep
internal object AndroidTlsBridge {
    const val STEP_DONE = 0
    const val STEP_NEED_WRITE = 1
    const val STEP_NEED_READ = 2
    const val STEP_IO_ERROR = -1
    const val STEP_CERT_ERROR = -2
    const val RW_NEED_READ = -3
    const val RW_NEED_WRITE = -4

    private const val MAX_BUFFER_BYTES = 2 * 1024 * 1024
    private val EMPTY_BUF: ByteBuffer = ByteBuffer.allocate(0)
    private val IPV4_REGEX = Regex("^\\d{1,3}(\\.\\d{1,3}){3}$")
    private val PEM_CERT_REGEX = Regex(
        "-----BEGIN CERTIFICATE-----[\\s\\S]*?-----END CERTIFICATE-----"
    )

    private val nextId = AtomicLong(1L)
    private val contexts = ConcurrentHashMap<Long, SSLContext>()
    private val engines = ConcurrentHashMap<Long, EngineSession>()

    private class EngineSession(val engine: SSLEngine) {
        var netIn: ByteBuffer = ByteBuffer.allocate(engine.session.packetBufferSize.coerceAtLeast(16384))
        var netOut: ByteBuffer = ByteBuffer.allocate(engine.session.packetBufferSize.coerceAtLeast(16384))
        var appIn: ByteBuffer = ByteBuffer.allocate(engine.session.applicationBufferSize.coerceAtLeast(16384))
        var cleanCloseReceived: Boolean = false
        var closed: Boolean = false

        fun ensureNetInRoom(extra: Int): Boolean {
            if (netIn.remaining() >= extra) return true
            val needed = netIn.position() + extra
            if (needed > MAX_BUFFER_BYTES) return false
            val nextCap = maxOf(netIn.capacity() * 2, needed).coerceAtMost(MAX_BUFFER_BYTES)
            val grown = ByteBuffer.allocate(nextCap)
            netIn.flip()
            grown.put(netIn)
            netIn = grown
            return true
        }

        fun growNetOut(): Boolean {
            val target = maxOf(netOut.capacity() * 2, engine.session.packetBufferSize + netOut.position())
            if (target > MAX_BUFFER_BYTES) return false
            val grown = ByteBuffer.allocate(target)
            netOut.flip()
            grown.put(netOut)
            netOut = grown
            return true
        }

        fun growAppIn(): Boolean {
            val target = maxOf(appIn.capacity() * 2, engine.session.applicationBufferSize + appIn.position())
            if (target > MAX_BUFFER_BYTES) return false
            val grown = ByteBuffer.allocate(target)
            appIn.flip()
            grown.put(appIn)
            appIn = grown
            return true
        }

        fun drainAppIn(out: ByteArray): Int {
            appIn.flip()
            val take = minOf(out.size, appIn.remaining())
            if (take > 0) appIn.get(out, 0, take)
            appIn.compact()
            return take
        }

        fun drainNetOut(out: ByteArray): Int {
            netOut.flip()
            val take = minOf(out.size, netOut.remaining())
            if (take > 0) netOut.get(out, 0, take)
            netOut.compact()
            return take
        }

        fun runDelegatedTasks() {
            while (true) {
                (engine.delegatedTask ?: break).run()
            }
        }
    }

    @Keep
    @JvmStatic
    fun createContext(caFile: ByteArray?, caPem: ByteArray?): Long {
        return try {
            val tmf = TrustManagerFactory.getInstance(TrustManagerFactory.getDefaultAlgorithm())
            if (caPem != null && caPem.isNotEmpty()) {
                tmf.init(buildKeyStoreFromPem(caPem))
            } else if (caFile != null && caFile.isNotEmpty()) {
                val path = caFile.toString(Charsets.UTF_8)
                val file = File(path)
                if (!file.isFile) return 0L
                tmf.init(buildKeyStoreFromPem(file.readBytes()))
            } else {
                // Uses Android's system trust store (AndroidCAStore) or JVM cacerts.
                tmf.init(null as KeyStore?)
            }
            val trustManagers = tmf.trustManagers
            if (trustManagers.none { it is X509TrustManager }) return 0L
            val sslContext = try {
                SSLContext.getInstance("TLSv1.3")
            } catch (_: Exception) {
                SSLContext.getInstance("TLS")
            }
            sslContext.init(null, trustManagers, null)
            val id = nextId.getAndIncrement()
            contexts[id] = sslContext
            id
        } catch (_: Throwable) {
            0L
        }
    }

    @Keep
    @JvmStatic
    fun destroyContext(ctxId: Long) {
        contexts.remove(ctxId)
    }

    @Keep
    @JvmStatic
    fun createEngine(ctxId: Long, hostname: String): Long {
        val sslContext = contexts[ctxId] ?: return 0L
        if (hostname.isEmpty()) return 0L
        return try {
            val engine = sslContext.createSSLEngine(hostname, 443)
            engine.useClientMode = true
            val allowedProtocols = engine.supportedProtocols.filter {
                it == "TLSv1.3" || it == "TLSv1.2"
            }.toTypedArray()
            if (allowedProtocols.isEmpty()) return 0L
            engine.enabledProtocols = allowedProtocols

            val params = engine.sslParameters
            params.endpointIdentificationAlgorithm = "HTTPS"
            if (!isIpLiteral(hostname)) {
                params.serverNames = listOf(SNIHostName(hostname))
            }
            engine.sslParameters = params
            engine.beginHandshake()

            val id = nextId.getAndIncrement()
            engines[id] = EngineSession(engine)
            id
        } catch (_: Throwable) {
            0L
        }
    }

    @Keep
    @JvmStatic
    fun destroyEngine(engineId: Long) {
        val session = engines.remove(engineId) ?: return
        synchronized(session) {
            session.closed = true
            runCatching { session.engine.closeOutbound() }
        }
    }

    @Keep
    @JvmStatic
    fun feedNetIn(engineId: Long, data: ByteArray, len: Int): Int {
        val session = engines[engineId] ?: return STEP_IO_ERROR
        if (len < 0 || len > data.size) return STEP_IO_ERROR
        synchronized(session) {
            if (session.closed) return STEP_IO_ERROR
            if (len == 0) return 0
            if (!session.ensureNetInRoom(len)) return STEP_IO_ERROR
            session.netIn.put(data, 0, len)
            return 0
        }
    }

    @Keep
    @JvmStatic
    fun drainNetOut(engineId: Long, out: ByteArray): Int {
        val session = engines[engineId] ?: return STEP_IO_ERROR
        synchronized(session) {
            return session.drainNetOut(out)
        }
    }

    @Keep
    @JvmStatic
    fun handshakeStep(engineId: Long): Int {
        val session = engines[engineId] ?: return STEP_IO_ERROR
        synchronized(session) {
            if (session.closed) return STEP_IO_ERROR
            return try {
                while (true) {
                    if (session.netOut.position() > 0) return STEP_NEED_WRITE
                    when (session.engine.handshakeStatus) {
                        HandshakeStatus.FINISHED, HandshakeStatus.NOT_HANDSHAKING -> return STEP_DONE
                        HandshakeStatus.NEED_TASK -> session.runDelegatedTasks()
                        HandshakeStatus.NEED_WRAP -> {
                            val res = session.engine.wrap(EMPTY_BUF, session.netOut)
                            when (res.status) {
                                Status.OK -> if (session.netOut.position() > 0) return STEP_NEED_WRITE
                                Status.BUFFER_OVERFLOW -> if (!session.growNetOut()) return STEP_IO_ERROR
                                Status.CLOSED, Status.BUFFER_UNDERFLOW -> return STEP_IO_ERROR
                            }
                        }
                        HandshakeStatus.NEED_UNWRAP -> {
                            if (session.netIn.position() == 0) return STEP_NEED_READ
                            session.netIn.flip()
                            val res = try {
                                session.engine.unwrap(session.netIn, session.appIn)
                            } finally {
                                session.netIn.compact()
                            }
                            when (res.status) {
                                Status.OK -> Unit
                                Status.BUFFER_UNDERFLOW -> {
                                    return if (session.netOut.position() > 0) STEP_NEED_WRITE else STEP_NEED_READ
                                }
                                Status.BUFFER_OVERFLOW -> if (!session.growAppIn()) return STEP_IO_ERROR
                                Status.CLOSED -> return STEP_IO_ERROR
                            }
                        }
                        else -> return STEP_IO_ERROR
                    }
                }
                STEP_IO_ERROR
            } catch (error: Throwable) {
                classifyHandshakeError(error)
            }
        }
    }

    @Keep
    @JvmStatic
    fun wrapPlaintext(engineId: Long, data: ByteArray, len: Int): Int {
        val session = engines[engineId] ?: return STEP_IO_ERROR
        if (len < 0 || len > data.size) return STEP_IO_ERROR
        synchronized(session) {
            if (session.closed) return STEP_IO_ERROR
            if (len == 0) return 0
            return try {
                val src = ByteBuffer.wrap(data, 0, len)
                while (true) {
                    val hs = session.engine.handshakeStatus
                    if (hs == HandshakeStatus.NEED_TASK) {
                        session.runDelegatedTasks()
                        continue
                    }
                    if (hs == HandshakeStatus.NEED_UNWRAP) {
                        return if (src.position() > 0) src.position() else RW_NEED_READ
                    }
                    val res = session.engine.wrap(src, session.netOut)
                    when (res.status) {
                        Status.OK -> {
                            if (src.position() > 0) return src.position()
                            if (res.handshakeStatus == HandshakeStatus.NEED_TASK) {
                                session.runDelegatedTasks()
                                continue
                            }
                            if (res.handshakeStatus == HandshakeStatus.NEED_UNWRAP) return RW_NEED_READ
                            if (session.netOut.position() > 0) return RW_NEED_WRITE
                            return STEP_IO_ERROR
                        }
                        Status.BUFFER_OVERFLOW -> if (!session.growNetOut()) return STEP_IO_ERROR
                        Status.CLOSED, Status.BUFFER_UNDERFLOW -> return STEP_IO_ERROR
                    }
                }
                STEP_IO_ERROR
            } catch (error: Throwable) {
                classifyHandshakeError(error)
            }
        }
    }

    @Keep
    @JvmStatic
    fun unwrapPlaintext(engineId: Long, out: ByteArray): Int {
        val session = engines[engineId] ?: return STEP_IO_ERROR
        synchronized(session) {
            if (session.closed) return STEP_IO_ERROR
            if (session.appIn.position() > 0) return session.drainAppIn(out)
            if (session.cleanCloseReceived || session.engine.isInboundDone) return 0
            if (session.netOut.position() > 0) return RW_NEED_WRITE
            return try {
                while (true) {
                    if (session.appIn.position() > 0) return session.drainAppIn(out)
                    when (session.engine.handshakeStatus) {
                        HandshakeStatus.NEED_TASK -> {
                            session.runDelegatedTasks()
                            continue
                        }
                        HandshakeStatus.NEED_WRAP -> {
                            val res = session.engine.wrap(EMPTY_BUF, session.netOut)
                            if (res.status == Status.BUFFER_OVERFLOW) {
                                if (!session.growNetOut()) return STEP_IO_ERROR
                                continue
                            }
                            if (session.netOut.position() > 0) return RW_NEED_WRITE
                            if (res.status == Status.CLOSED) {
                                session.cleanCloseReceived = true
                                return 0
                            }
                            continue
                        }
                        else -> Unit
                    }
                    if (session.netIn.position() == 0) return RW_NEED_READ
                    session.netIn.flip()
                    val res = try {
                        session.engine.unwrap(session.netIn, session.appIn)
                    } finally {
                        session.netIn.compact()
                    }
                    when (res.status) {
                        Status.OK -> {
                            if (session.appIn.position() > 0) return session.drainAppIn(out)
                            if (res.handshakeStatus == HandshakeStatus.NEED_TASK) {
                                session.runDelegatedTasks()
                                continue
                            }
                            if (res.handshakeStatus == HandshakeStatus.NEED_WRAP) continue
                            if (res.bytesConsumed() == 0) return RW_NEED_READ
                        }
                        Status.BUFFER_OVERFLOW -> if (!session.growAppIn()) return STEP_IO_ERROR
                        Status.BUFFER_UNDERFLOW -> return RW_NEED_READ
                        Status.CLOSED -> {
                            session.cleanCloseReceived = true
                            return if (session.appIn.position() > 0) session.drainAppIn(out) else 0
                        }
                    }
                }
                STEP_IO_ERROR
            } catch (error: Throwable) {
                classifyHandshakeError(error)
            }
        }
    }

    @Keep
    @JvmStatic
    fun hasPending(engineId: Long): Boolean {
        val session = engines[engineId] ?: return false
        synchronized(session) {
            return session.appIn.position() > 0 || session.netIn.position() > 0
        }
    }

    @Keep
    @JvmStatic
    fun beginClose(engineId: Long) {
        val session = engines[engineId] ?: return
        synchronized(session) {
            if (session.closed) return
            runCatching {
                session.engine.closeOutbound()
                repeat(4) {
                    val res = session.engine.wrap(EMPTY_BUF, session.netOut)
                    if (res.status == Status.BUFFER_OVERFLOW && !session.growNetOut()) return
                    if (session.engine.isOutboundDone || res.bytesProduced() == 0) return
                }
            }
        }
    }

    private fun buildKeyStoreFromPem(pemBytes: ByteArray): KeyStore {
        val text = pemBytes.toString(Charsets.UTF_8)
        val blocks = PEM_CERT_REGEX.findAll(text).map { it.value }.toList()
        val factory = CertificateFactory.getInstance("X.509")
        val certs = if (blocks.isNotEmpty()) {
            blocks.map { block ->
                factory.generateCertificate(ByteArrayInputStream(block.toByteArray(Charsets.US_ASCII))) as X509Certificate
            }
        } else {
            factory.generateCertificates(ByteArrayInputStream(pemBytes)).filterIsInstance<X509Certificate>()
        }
        require(certs.isNotEmpty()) { "No X.509 certificates in PEM bundle" }
        return KeyStore.getInstance(KeyStore.getDefaultType()).apply {
            load(null, null)
            certs.forEachIndexed { index, cert -> setCertificateEntry("ca-$index", cert) }
        }
    }

    private fun isIpLiteral(host: String): Boolean =
        ':' in host || IPV4_REGEX.matches(host)

    private fun classifyHandshakeError(error: Throwable): Int {
        var current: Throwable? = error
        while (current != null) {
            if (current is CertificateException ||
                current is CertPathValidatorException ||
                current is CertPathBuilderException ||
                current is SSLPeerUnverifiedException
            ) {
                return STEP_CERT_ERROR
            }
            val msg = current.message.orEmpty()
            if (current is SSLHandshakeException && (
                    msg.contains("certificate", ignoreCase = true) ||
                    msg.contains("hostname", ignoreCase = true) ||
                    msg.contains("subject alternative", ignoreCase = true) ||
                    msg.contains("PKIX", ignoreCase = true) ||
                    msg.contains("Trust anchor", ignoreCase = true)
                )
            ) {
                return STEP_CERT_ERROR
            }
            current = current.cause
        }
        return STEP_IO_ERROR
    }
}
