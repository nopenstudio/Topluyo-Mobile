package studio.nopen.topluyo.ui

import android.annotation.SuppressLint
import android.content.Context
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

@Keep
private object NativeTopluyoDocument {
    init {
        System.loadLibrary("topluyo_jni")
    }

    external fun open(app: ByteArray, libraries: Array<ByteArray>, host: AndroidScriptHost?): Long
    external fun surface(handle: Long, surface: Surface?, width: Int, height: Int, density: Float): Int
    external fun frame(handle: Long, time: Long): Long
    external fun input(handle: Long, action: Int, x: Float, y: Float, key: Int, text: ByteArray?): Int
    external fun scroll(handle: Long, x: Float, y: Float, delta: Float)
    external fun close(handle: Long)
}

@SuppressLint("ViewConstructor")
class TopluyoDocumentView(
    context: Context,
    app: ByteArray,
    libraries: List<ByteArray>,
    allowNotifications: Boolean = true,
    private val report: (String) -> Unit,
) : SurfaceView(context), SurfaceHolder.Callback, AutoCloseable {
    private var handle = NativeTopluyoDocument.open(
        app,
        libraries.toTypedArray(),
        AndroidScriptHost(context.applicationContext, "studio.nopen.topluyo", allowNotifications),
    )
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

    val opened: Boolean get() = handle != 0L

    init {
        isFocusableInTouchMode = true
        holder.addCallback(this)
    }

    fun resumeRendering() {
        active = true
        attachSurface(holder.surfaceFrame.width(), holder.surfaceFrame.height())
    }

    fun pauseRendering() {
        active = false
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
        if (!active || !opened || !holder.surface.isValid || width <= 0 || height <= 0) return
        bound = NativeTopluyoDocument.surface(handle, holder.surface, width, height, density) == 0
        if (bound) schedule() else report("Android Vulkan yüzeyi açılamadı.")
    }

    private fun detachSurface() {
        removeCallbacks(drawFrame)
        if (bound && opened) NativeTopluyoDocument.surface(handle, null, 0, 0, density)
        bound = false
    }

    private fun schedule(delay: Long = 0L) {
        if (!bound) return
        removeCallbacks(drawFrame)
        postDelayed(drawFrame, delay)
    }

    private fun drawDocument() {
        if (!bound || !opened) return
        val flinging = scroller.computeScrollOffset()
        if (flinging) {
            val current = scroller.currY
            NativeTopluyoDocument.scroll(handle, flingX, flingY, (current - previousFling) / density)
            previousFling = current
        }
        val delay = NativeTopluyoDocument.frame(handle, SystemClock.uptimeMillis())
        if (delay < 0L) {
            detachSurface()
            report("Android Vulkan çizimi durdu.")
        } else if (flinging || delay != NO_FRAME) {
            schedule(if (flinging) minOf(delay, 16L) else delay)
        }
    }

    private fun scrollAt(x: Float, y: Float, pixels: Float) {
        if (!bound) return
        NativeTopluyoDocument.scroll(handle, x, y, pixels / density)
        schedule()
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
        outAttrs.inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
        outAttrs.imeOptions = EditorInfo.IME_ACTION_SEND or EditorInfo.IME_FLAG_NO_EXTRACT_UI or
            EditorInfo.IME_FLAG_NO_PERSONALIZED_LEARNING
        outAttrs.initialSelStart = 0
        outAttrs.initialSelEnd = 0
        return object : BaseInputConnection(this, false) {
            override fun commitText(text: CharSequence?, newCursorPosition: Int): Boolean =
                send(TEXT_COMMIT, text = text?.toString().orEmpty())

            override fun setComposingText(text: CharSequence?, newCursorPosition: Int): Boolean =
                send(TEXT_PREEDIT, text = text?.toString().orEmpty())

            override fun finishComposingText(): Boolean = send(TEXT_PREEDIT, text = "")

            override fun deleteSurroundingText(beforeLength: Int, afterLength: Int): Boolean {
                repeat(beforeLength.coerceIn(0, 256)) { send(KEY_DOWN, key = BACKSPACE) }
                repeat(afterLength.coerceIn(0, 256)) { send(KEY_DOWN, key = DELETE) }
                return true
            }

            override fun deleteSurroundingTextInCodePoints(beforeLength: Int, afterLength: Int): Boolean =
                deleteSurroundingText(beforeLength, afterLength)

            override fun performEditorAction(actionCode: Int): Boolean = send(KEY_DOWN, key = ENTER)
        }
    }

    override fun onKeyDown(keyCode: Int, event: KeyEvent): Boolean {
        if (textFocused) {
            when (keyCode) {
                KeyEvent.KEYCODE_ENTER -> return send(KEY_DOWN, key = ENTER)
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
    ): Boolean {
        if (!opened) return false
        val focus = NativeTopluyoDocument.input(handle, action, x, y, key, text?.toByteArray(Charsets.UTF_8))
        if (focus < 0) return false
        val changed = textFocused != (focus == 1)
        textFocused = focus == 1
        if (changed) {
            ime?.restartInput(this)
            if (!textFocused) ime?.hideSoftInputFromWindow(windowToken, 0)
        }
        if (textFocused && requestIme) {
            requestFocus()
            ime?.showSoftInput(this, InputMethodManager.SHOW_IMPLICIT)
        }
        schedule()
        return true
    }

    override fun close() {
        if (!opened) return
        pauseRendering()
        holder.removeCallback(this)
        NativeTopluyoDocument.close(handle)
        handle = 0
    }

    private companion object {
        const val POINTER_DOWN = 2
        const val POINTER_UP = 3
        const val WINDOW_BLUR = 4
        const val KEY_DOWN = 5
        const val TEXT_COMMIT = 6
        const val TEXT_PREEDIT = 7
        const val ENTER = 2
        const val BACKSPACE = 4
        const val DELETE = 5
        const val NO_FRAME = 4_294_967_295L
    }
}
