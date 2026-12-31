package studio.nopen.topluyo

import android.Manifest
import android.content.pm.PackageManager
import android.os.Build
import android.os.Bundle
import android.view.Gravity
import android.view.View
import android.widget.FrameLayout
import android.widget.TextView
import androidx.activity.ComponentActivity
import androidx.activity.result.contract.ActivityResultContracts
import androidx.core.content.ContextCompat
import androidx.core.view.ViewCompat
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import studio.nopen.topluyo.runtime.TopluyoLiveService
import studio.nopen.topluyo.ui.TopluyoDocumentView
import studio.nopen.topluyo.ui.AvatarLayer
import studio.nopen.topluyo.ui.LoginStatus

/**
 * Standalone entry point for Topluyo. Opens the bundled Topluyo.app and its
 * .nbl libraries directly on a Vulkan NopenUI surface with zero external
 * runtime or file-picker steps.
 */
class TopluyoActivity : ComponentActivity() {
    private lateinit var root: FrameLayout
    private var documentView: TopluyoDocumentView? = null
    private var loginStatus: TextView? = null

    private val requestNotifications =
        registerForActivityResult(ActivityResultContracts.RequestPermission()) { _ ->
            TopluyoLiveService.start(this)
        }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        WindowCompat.setDecorFitsSystemWindows(window, false)
        WindowCompat.getInsetsController(window, window.decorView).apply {
            isAppearanceLightStatusBars = false
            isAppearanceLightNavigationBars = false
        }

        root = FrameLayout(this).apply { setBackgroundColor(0xFF0B0D12.toInt()) }
        ViewCompat.setOnApplyWindowInsetsListener(root) { view, insets ->
            val safe = insets.getInsets(WindowInsetsCompat.Type.systemBars() or WindowInsetsCompat.Type.displayCutout())
            val imeBottom = insets.getInsets(WindowInsetsCompat.Type.ime()).bottom
            view.setPadding(safe.left, safe.top, safe.right, maxOf(safe.bottom, imeBottom))
            insets
        }
        setContentView(root)
        ensureNotificationPermissionAndStartService()
        openBundledTopluyo()
    }

    override fun onResume() {
        super.onResume()
        documentView?.resumeRendering()
    }

    override fun onPause() {
        documentView?.pauseRendering()
        super.onPause()
    }

    private var avatarLayer: AvatarLayer? = null

    override fun onDestroy() {
        documentView?.close()
        documentView = null
        avatarLayer?.close()
        avatarLayer = null
        super.onDestroy()
    }

    private fun ensureNotificationPermissionAndStartService() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU &&
            ContextCompat.checkSelfPermission(this, Manifest.permission.POST_NOTIFICATIONS) !=
            PackageManager.PERMISSION_GRANTED
        ) {
            requestNotifications.launch(Manifest.permission.POST_NOTIFICATIONS)
        } else {
            TopluyoLiveService.start(this)
        }
    }

    private fun openBundledTopluyo() {
        val loaded = runCatching {
            val appBytes = assets.open("$BUNDLE_DIR/Topluyo.app").use { it.readBytes() }
            val names = assets.open("$BUNDLE_DIR/topluyo-libraries.txt").bufferedReader().use { it.readLines() }
            require(names.isNotEmpty() && names.size <= 64 && names.distinct() == names)
            val libs = names.map { name ->
                require(BUNDLE_LIBRARY.matches(name))
                assets.open("$BUNDLE_DIR/$name").use { it.readBytes() }
            }
            appBytes to libs
        }
        val (appBytes, libs) = loaded.getOrElse {
            showFallbackError(getString(R.string.topluyo_open_failed))
            return
        }
        val avatars = AvatarLayer(this)
        val view = runCatching {
            TopluyoDocumentView(
                this, appBytes, libs, allowNotifications = true,
                report = ::showFallbackError, showLoginState = ::showLoginState, showAvatars = avatars::show,
            )
        }.getOrNull()
        if (view == null || !view.opened) {
            view?.close()
            avatars.close()
            showFallbackError(getString(R.string.topluyo_open_failed))
            return
        }
        documentView = view
        root.removeAllViews()
        root.addView(
            view,
            FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT,
                FrameLayout.LayoutParams.MATCH_PARENT,
            ),
        )
        avatarLayer = avatars
        root.addView(avatars, FrameLayout.LayoutParams(-1, -1))
        loginStatus = TextView(this).apply {
            visibility = View.GONE
            accessibilityLiveRegion = View.ACCESSIBILITY_LIVE_REGION_POLITE
            textSize = 14f
            setTextColor(0xFFF3F4F6.toInt())
            setBackgroundColor(0xFF141720.toInt())
            val inset = (16 * resources.displayMetrics.density).toInt()
            setPadding(inset, inset, inset, inset)
        }.also {
            root.addView(it, FrameLayout.LayoutParams(-1, -2, Gravity.BOTTOM).apply {
                bottomMargin = (66 * resources.displayMetrics.density).toInt()
            })
        }
        view.resumeRendering()
    }

    private fun showLoginState(state: String) {
        val strip = loginStatus ?: return
        val safe = LoginStatus.display(state)
        strip.text = safe
        strip.visibility = View.VISIBLE
        if (safe == "Bağlandı") strip.postDelayed({
            if (strip.text == "Bağlandı") strip.visibility = View.GONE
        }, 1800)
    }

    private fun showFallbackError(message: String) {
        runOnUiThread {
            root.removeAllViews()
            root.addView(
                TextView(this).apply {
                    text = message
                    setTextColor(0xFFF3F4F6.toInt())
                    gravity = Gravity.CENTER
                    setPadding(48, 48, 48, 48)
                },
                FrameLayout.LayoutParams(
                    FrameLayout.LayoutParams.MATCH_PARENT,
                    FrameLayout.LayoutParams.MATCH_PARENT,
                ),
            )
        }
    }

    companion object {
        private const val BUNDLE_DIR = "topluyo"
        private val BUNDLE_LIBRARY = Regex("[\\p{L}0-9-]+\\.nbl")
    }
}
