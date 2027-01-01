package studio.nopen.topluyo.ui

import android.annotation.SuppressLint
import android.content.ClipboardManager
import android.content.Context
import android.os.Handler
import android.os.HandlerThread
import android.text.Editable
import android.text.Selection
import android.text.SpannableStringBuilder
import android.os.SystemClock
import android.text.InputType
import android.view.GestureDetector
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.Surface
import android.view.SurfaceHolder
import android.view.SurfaceView
import android.view.inputmethod.BaseInputConnection
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputConnection
import android.view.inputmethod.InputMethodManager
import android.widget.OverScroller
import androidx.annotation.Keep
import studio.nopen.topluyo.runtime.AndroidScriptHost
import studio.nopen.topluyo.runtime.DirectLink

@Keep
private object NativeTopluyoDocument {
    init {
        System.loadLibrary("topluyo_jni")
    }

    external fun open(app: ByteArray, libraries: Array<ByteArray>, host: AndroidScriptHost?): Long
    external fun surface(handle: Long, surface: Surface?, width: Int, height: Int, density: Float): Int
    external fun frame(handle: Long, time: Long): Long
    external fun avatarTargets(handle: Long): ByteArray
    external fun input(handle: Long, action: Int, x: Float, y: Float, key: Int, text: ByteArray?): Int
    external fun focusInfo(handle: Long): Long
    external fun bootstrap(handle: Long): Int
    external fun focusedText(handle: Long): ByteArray
    external fun editText(handle: Long, text: ByteArray, loginField: Boolean, focus: Long): Boolean
    external fun scroll(handle: Long, x: Float, y: Float, delta: Float)
    external fun powerSave(handle: Long, enabled: Boolean)
    external fun close(handle: Long)
}

@SuppressLint("ViewConstructor")
class TopluyoDocumentView(
    context: Context,
    app: ByteArray,
    libraries: List<ByteArray>,
    allowNotifications: Boolean = true,
    private val report: (String) -> Unit,
    private val showLoginState: (String) -> Unit,
    private val showAvatars: (ByteArray, Map<String, String>) -> Unit,
) : SurfaceView(context), SurfaceHolder.Callback, AutoCloseable {
    private val scriptHost = AndroidScriptHost(context.applicationContext, "studio.nopen.topluyo", allowNotifications, ::hostEvent)
    private var handle = NativeTopluyoDocument.open(
        app,
        libraries.toTypedArray(),
        scriptHost,
    )
    private val thread = HandlerThread("Topluyo Vulkan").apply { start() }
    private val worker = Handler(thread.looper)
    private var foregroundSession = false
    private val menus = TopluyoMenus(context, ::navigateFromMenu)
    private val direct = DirectLink { payload ->
        worker.post {
            if (foregroundSession && handle != 0L && scriptHost.read("giriş aşaması").isEmpty()) {
                scriptHost.store("bekleyen olay", payload)
                NativeTopluyoDocument.bootstrap(handle)
                post { schedule() }
            }
        }
    }
    private var closed = false
    private var surfaceGeneration = 0
    private var loginProgress: String? = null
    private var editValue = ""
    private var focusTarget = 0L
    private val focusKind: Int get() = (focusTarget and 7L).toInt()
    private var frameDue = Long.MAX_VALUE
    private var frameInFlight = false
    private var bootstrapRequested = false
    private var active = false
    private var bound = false
    private var textFocused = false
    private var tapped = false
    private var previousFling = 0
    private var flingX = 0f
    private var flingY = 0f
    private val density = resources.displayMetrics.density
    private val scroller = OverScroller(context)
    private val ime = context.getSystemService(InputMethodManager::class.java)
    private val drawFrame = Runnable { drawDocument() }

    private val gestures = GestureDetector(context, object : GestureDetector.SimpleOnGestureListener() {
        override fun onDown(event: MotionEvent): Boolean {
            scroller.forceFinished(true)
            return true
        }

        override fun onSingleTapUp(event: MotionEvent): Boolean {
            tapped = true
            send(POINTER_DOWN, event.x, event.y)
            send(POINTER_UP, event.x, event.y, requestIme = true)
            return true
        }

        override fun onScroll(start: MotionEvent?, current: MotionEvent, distanceX: Float, distanceY: Float): Boolean {
            scrollAt(current.x, current.y, distanceY)
            return true
        }

        override fun onFling(start: MotionEvent?, end: MotionEvent, speedX: Float, speedY: Float): Boolean {
            flingX = end.x
            flingY = end.y
            previousFling = 0
            scroller.fling(0, 0, 0, -speedY.toInt(), 0, 0, -100_000, 100_000)
            schedule()
            return true
        }
    })

    val opened: Boolean get() = handle != 0L && !closed

    init {
        isFocusableInTouchMode = true
        holder.addCallback(this)
    }

    fun resumeRendering() {
        active = true
        worker.post { foregroundSession = true; syncDirect() }
        attachSurface(holder.surfaceFrame.width(), holder.surfaceFrame.height())
    }

    fun pauseRendering() {
        active = false
        worker.post { foregroundSession = false; direct.update("") }
        send(WINDOW_BLUR)
        scroller.forceFinished(true)
        detachSurface()
    }

    override fun surfaceCreated(holder: SurfaceHolder) = Unit
    override fun surfaceChanged(holder: SurfaceHolder, format: Int, width: Int, height: Int) =
        attachSurface(width, height)

    override fun surfaceDestroyed(holder: SurfaceHolder) {
        detachSurface()
    }

    private fun attachSurface(width: Int, height: Int) {
        val surface = holder.surface
        if (!active || !opened || !surface.isValid || width <= 0 || height <= 0) return
        val generation = ++surfaceGeneration
        worker.post {
            val attached = surface.isValid &&
                NativeTopluyoDocument.surface(handle, surface, width, height, density) == 0
            if (attached) NativeTopluyoDocument.powerSave(handle, scriptHost.read("boşta güç tasarrufu") != "0")
            post {
                if (closed || !active || generation != surfaceGeneration) return@post
                bound = attached
                if (bound) schedule() else report("Android Vulkan yüzeyi açılamadı.")
            }
        }
    }

    private fun detachSurface() {
        surfaceGeneration++
        removeCallbacks(drawFrame)
        frameDue = Long.MAX_VALUE
        showAvatars(byteArrayOf(), emptyMap())
        bound = false
        if (opened) worker.post { NativeTopluyoDocument.surface(handle, null, 0, 0, density) }
    }

    private fun schedule(delay: Long = 0L) {
        if (!bound || closed) return
        val due = SystemClock.uptimeMillis() + delay
        if (due >= frameDue) return
        frameDue = due
        if (!frameInFlight) {
            removeCallbacks(drawFrame)
            postDelayed(drawFrame, delay)
        }
    }

    private fun drawDocument() {
        frameDue = Long.MAX_VALUE
        if (!bound || !opened) return
        frameInFlight = true
        val generation = surfaceGeneration
        val flinging = scroller.computeScrollOffset()
        val current = scroller.currY
        val delta = if (flinging) (current - previousFling) / density else 0f
        previousFling = current
        val x = flingX
        val y = flingY
        worker.post {
            if (delta != 0f) NativeTopluyoDocument.scroll(handle, x, y, delta)
            val delay = NativeTopluyoDocument.frame(handle, SystemClock.uptimeMillis())
            val avatars = if (delay >= 0) NativeTopluyoDocument.avatarTargets(handle) else byteArrayOf()
            val urls = if (avatars.isNotEmpty()) scriptHost.avatarUrls() else emptyMap()
            post {
                frameInFlight = false
                if (closed) return@post
                val pending = frameDue
                frameDue = Long.MAX_VALUE
                if (generation != surfaceGeneration) {
                    if (bound) schedule()
                    return@post
                }
                showAvatars(avatars, urls)
                if (delay < 0L) {
                    detachSurface()
                    report("Android Vulkan çizimi durdu.")
                } else {
                    if (pending != Long.MAX_VALUE) schedule((pending - SystemClock.uptimeMillis()).coerceAtLeast(0))
                    if (flinging || delay != NO_FRAME) schedule(if (flinging) minOf(delay, 16L) else delay)
                    if (bootstrapRequested && pending == Long.MAX_VALUE) {
                        bootstrapRequested = false
                        bootstrap()
                    }
                }
            }
        }
    }

    private fun scrollAt(x: Float, y: Float, pixels: Float) {
        if (!bound || !opened) return
        worker.post {
            NativeTopluyoDocument.scroll(handle, x, y, pixels / density)
            post { schedule() }
        }
    }

    private fun hostEvent(key: String, value: String) {
        post {
            if (closed) return@post
            when (key) {
                "giriş durumu" -> {
                    loginProgress = value.takeIf { it == LoginStatus.Connecting || it == LoginStatus.Validating }
                    showLoginState(value)
                }
                "pano isteği" -> pasteLogin()
                "başlangıç isteği" -> {
                    bootstrapRequested = true
                    schedule()
                }
                "kart durumu" -> showLoginState(value)
                "uygulama menüsü" -> menus.show(value)
                "sunucu web" -> menus.openServer(value)
                "sunucu silme onayı" -> menus.confirmDeletion()
                "davet paylaş" -> menus.shareInvite(value)
            }
        }
    }

    private fun navigateFromMenu(page: String) {
        if (!opened) return
        worker.post {
            if (scriptHost.menuRoute(page)) {
                NativeTopluyoDocument.bootstrap(handle)
                syncDirect()
                post { schedule() }
            } else {
                post { showLoginState("Bu işlem için canlı oturum açın.") }
            }
        }
    }

    private fun syncDirect() {
        val live = foregroundSession && scriptHost.read("canlı mod") == "1"
        if (live && scriptHost.read("giriş aşaması").isNotEmpty()) return
        val key = if (live) scriptHost.read("oturum anahtarı") else ""
        val channel = if (scriptHost.read("sohbet türü") == "kanal") scriptHost.read("aktif kanal").toLongOrNull() ?: 0 else 0
        val server = if (channel > 0) scriptHost.read("aktif sunucu").toLongOrNull() ?: 0 else 0
        direct.update(key, server, channel)
    }

    private fun bootstrap() {
        if (!opened) return
        worker.post {
            val status = NativeTopluyoDocument.bootstrap(handle)
            syncDirect()
            post {
                if (!closed && status != 0) {
                    showLoginState("Hata: Oturum açıldı ancak başlangıç verileri yüklenemedi.")
                }
                schedule()
            }
        }
    }

    private fun pasteLogin() {
        val clipboard = context.getSystemService(ClipboardManager::class.java)
        val clip = clipboard?.primaryClip?.takeIf { it.itemCount > 0 }
        val value = clip?.getItemAt(0)?.text?.toString()?.trim().orEmpty()
        if (value.isEmpty() || value.toByteArray(Charsets.UTF_8).size > MAX_INPUT_BYTES) {
            showLoginState("Hata: Panoda geçerli bir oturum anahtarı yok.")
            return
        }
        setEditorText(value, loginField = true)
    }

    override fun onTouchEvent(event: MotionEvent): Boolean {
        tapped = false
        val handled = gestures.onTouchEvent(event)
        if (tapped) performClick()
        return handled
    }

    override fun performClick(): Boolean {
        super.performClick()
        return true
    }

    override fun onCheckIsTextEditor(): Boolean = textFocused

    override fun onCreateInputConnection(outAttrs: EditorInfo): InputConnection? {
        if (!textFocused || !opened) return null
        val connectionFocus = focusTarget
        val secret = focusKind == 2
        outAttrs.inputType = InputType.TYPE_CLASS_TEXT or if (secret) {
            InputType.TYPE_TEXT_VARIATION_PASSWORD
        } else InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
        outAttrs.imeOptions = (if (focusKind == 3) EditorInfo.IME_ACTION_SEARCH else EditorInfo.IME_ACTION_SEND) or
            EditorInfo.IME_FLAG_NO_EXTRACT_UI or
            EditorInfo.IME_FLAG_NO_PERSONALIZED_LEARNING
        val value = SpannableStringBuilder(editValue).apply { Selection.setSelection(this, length) }
        outAttrs.initialSelStart = value.length
        outAttrs.initialSelEnd = value.length
        return object : BaseInputConnection(this, true) {
            override fun getEditable(): Editable = value

            private fun update(success: Boolean): Boolean {
                if (success && connectionFocus == focusTarget) setEditorText(value.toString(), loginField = false)
                return success
            }

            override fun commitText(text: CharSequence?, newCursorPosition: Int): Boolean =
                update(super.commitText(text, newCursorPosition))

            override fun setComposingText(text: CharSequence?, newCursorPosition: Int): Boolean =
                update(super.setComposingText(text, newCursorPosition))

            override fun finishComposingText(): Boolean = update(super.finishComposingText())

            override fun deleteSurroundingText(beforeLength: Int, afterLength: Int): Boolean =
                update(super.deleteSurroundingText(beforeLength, afterLength))

            override fun deleteSurroundingTextInCodePoints(beforeLength: Int, afterLength: Int): Boolean =
                update(super.deleteSurroundingTextInCodePoints(beforeLength, afterLength))

            override fun performEditorAction(actionCode: Int): Boolean {
                if (connectionFocus != focusTarget) return false
                setEditorText(value.toString(), loginField = false)
                return send(KEY_DOWN, key = ENTER, expectedFocus = connectionFocus)
            }
        }
    }

    private fun setEditorText(value: String, loginField: Boolean) {
        val bytes = value.toByteArray(Charsets.UTF_8)
        if (bytes.size > MAX_INPUT_BYTES || !opened) return
        editValue = value
        val expectedFocus = focusTarget ushr 3
        worker.post {
            val changed = try {
                NativeTopluyoDocument.editText(handle, bytes, loginField, expectedFocus)
            } finally {
                bytes.fill(0)
            }
            post {
                if (closed) return@post
                if (changed) schedule()
            }
        }
    }

    override fun onKeyDown(keyCode: Int, event: KeyEvent): Boolean {
        if (textFocused) {
            when (keyCode) {
                KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_NUMPAD_ENTER ->
                    return event.repeatCount > 0 || send(KEY_DOWN, key = ENTER, expectedFocus = focusTarget)
                KeyEvent.KEYCODE_DEL -> return send(KEY_DOWN, key = BACKSPACE)
                KeyEvent.KEYCODE_FORWARD_DEL -> return send(KEY_DOWN, key = DELETE)
            }
            val codepoint = event.unicodeChar
            if (codepoint > 0 && Character.isValidCodePoint(codepoint)) {
                return send(TEXT_COMMIT, text = String(Character.toChars(codepoint)))
            }
        }
        return super.onKeyDown(keyCode, event)
    }

    private fun send(
        action: Int,
        x: Float = 0f,
        y: Float = 0f,
        key: Int = 0,
        text: String? = null,
        requestIme: Boolean = false,
        expectedFocus: Long = 0L,
    ): Boolean {
        if (!opened) return false
        val bytes = text?.toByteArray(Charsets.UTF_8)
        worker.post {
            val result = try {
                if (expectedFocus != 0L && NativeTopluyoDocument.focusInfo(handle) != expectedFocus) return@post
                NativeTopluyoDocument.input(handle, action, x, y, key, bytes)
            } finally {
                bytes?.fill(0)
            }
            if (action == POINTER_UP || action == KEY_DOWN) {
                syncDirect()
                NativeTopluyoDocument.powerSave(handle, scriptHost.read("boşta güç tasarrufu") != "0")
            }
            val focus = NativeTopluyoDocument.focusInfo(handle)
            val current = if (focus != 0L && (requestIme || action == KEY_DOWN || action == TEXT_COMMIT)) {
                NativeTopluyoDocument.focusedText(handle).let { snapshot ->
                    try { snapshot.toString(Charsets.UTF_8) } finally { snapshot.fill(0) }
                }
            } else null
            post {
                if (closed) return@post
                val loginError = if (result < 0) LoginStatus.interrupted(loginProgress) else null
                val previous = focusTarget
                focusTarget = focus
                textFocused = focus != 0L
                if (current != null) editValue = current
                if (!textFocused) editValue = ""
                if (loginError != null) {
                    loginProgress = null
                    setEditorText("", loginField = true)
                    showLoginState(loginError)
                }
                if (previous != focus || loginError != null || action == TEXT_COMMIT ||
                    (action == KEY_DOWN && key != ENTER)) {
                    ime?.restartInput(this)
                    if (!textFocused) ime?.hideSoftInputFromWindow(windowToken, 0)
                }
                if (textFocused && requestIme) {
                    requestFocus()
                    ime?.showSoftInput(this, InputMethodManager.SHOW_IMPLICIT)
                }
                schedule()
            }
        }
        return true
    }

    override fun close() {
        if (closed) return
        pauseRendering()
        closed = true
        editValue = ""
        holder.removeCallback(this)
        val previous = handle
        worker.post {
            direct.close()
            handle = 0L
            if (previous != 0L) NativeTopluyoDocument.close(previous)
            thread.quitSafely()
        }
    }

    private companion object {
        const val POINTER_DOWN = 2
        const val POINTER_UP = 3
        const val WINDOW_BLUR = 4
        const val KEY_DOWN = 5
        const val TEXT_COMMIT = 6
        const val MAX_INPUT_BYTES = 1024
        const val ENTER = 2
        const val BACKSPACE = 4
        const val DELETE = 5
        const val NO_FRAME = 4_294_967_295L
    }
}
