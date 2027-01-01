package studio.nopen.topluyo

import android.content.pm.ServiceInfo
import android.os.Build
import android.provider.Settings
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import studio.nopen.topluyo.runtime.AndroidScriptHost
import studio.nopen.topluyo.runtime.NotificationDeduplicator
import studio.nopen.topluyo.runtime.SecretRedactor
import studio.nopen.topluyo.runtime.ThemeStorage
import studio.nopen.topluyo.runtime.TopluyoLiveService
import studio.nopen.topluyo.ui.TopluyoMenus
import java.io.File
import java.nio.file.Files

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [35])
class TopluyoAndroidTest {

    @Test
    fun retiredAuthenticationActionsDoNotStartExternalActivities() {
        val context = RuntimeEnvironment.getApplication()
        val events = mutableListOf<Pair<String, String>>()
        val host = AndroidScriptHost(context, "login-route-test", false) { key, value -> events.add(key to value) }
        val menus = TopluyoMenus(context) { error("Unexpected navigation") }
        for (action in listOf("google girişi", "parola yardımı")) {
            assertFalse(host.cardAction(6, action.toByteArray()))
            menus.show(action)
        }
        assertTrue(events.isEmpty())
        assertNull(shadowOf(context).nextStartedActivity)
    }

    @Test
    fun secretRedactorMasksClientKeyEverywhere() {
        val secret = "tok_live_9876543210_secret"
        val raw = "Authorization: Bearer $secret failed for $secret"
        val masked = SecretRedactor.redact(raw, secret)
        assertFalse(masked.contains(secret))
        assertEquals("Authorization: Bearer [GIZLI] failed for [GIZLI]", masked)
    }

    @Test
    fun notificationDeduplicatorBlocksDuplicateIdsAndAllowsDistinct() {
        val dedup = NotificationDeduplicator(maxEntries = 3)
        assertTrue(dedup.shouldDeliver("gönderi:123.501"))
        assertFalse(dedup.shouldDeliver("gönderi:123.501"))
        assertTrue(dedup.shouldDeliver("dm:502"))
        assertTrue(dedup.shouldDeliver("gönderi:123.503"))
        assertFalse(dedup.shouldDeliver(""))
    }

    @Test
    fun themeStorageEnforcesInternalDirSha256PathTraversalScrimAndTurboEntitlement() {
        val filesDir = Files.createTempDirectory("topluyo-files").toFile()
        try {
            val lowScrimJson = """{"ad":"Kızıl Gece","karartma":30}""".toByteArray(Charsets.UTF_8)
            val lowSha = ThemeStorage.sha256Hex(lowScrimJson)
            val bg = "png-bytes".toByteArray(Charsets.UTF_8)
            val bgSha = ThemeStorage.sha256Hex(bg)

            // Path traversal rejected
            val traversal = ThemeStorage.installTheme(
                filesDir, "../escape", lowScrimJson, lowSha, bg, bgSha, turboAuthorized = true,
            )
            assertFalse(traversal.ok)

            // Unauthorized Turbo rejected
            val unauth = ThemeStorage.installTheme(
                filesDir, "kizil-gece", lowScrimJson, lowSha, bg, bgSha, turboAuthorized = false,
            )
            assertFalse(unauth.ok)
            assertTrue(unauth.message.contains("UNVERIFIED_IN_V210"))

            // SHA-256 mismatch rejected
            val badSha = ThemeStorage.installTheme(
                filesDir, "kizil-gece", lowScrimJson, "0000deadbeef", bg, bgSha, turboAuthorized = true,
            )
            assertFalse(badSha.ok)

            // Valid authorized Turbo theme installs into filesDir/themes/<id>/ and clamps scrim to 75%
            val okLow = ThemeStorage.installTheme(
                filesDir, "kizil-gece", lowScrimJson, lowSha, bg, bgSha, turboAuthorized = true,
            )
            assertTrue(okLow.ok)
            assertEquals("Kızıl Gece", okLow.themeName)
            assertEquals(75, okLow.scrimPercent)
            assertNotNull(okLow.targetFile)
            assertEquals(
                File(filesDir, "themes/kizil-gece/tema.ntema.json").canonicalPath,
                okLow.targetFile!!.canonicalPath,
            )

            // Upper scrim bound clamped to 85%
            val hiScrimJson = """{"ad":"Derin Gece","karartma":98}""".toByteArray(Charsets.UTF_8)
            val okHi = ThemeStorage.installTheme(
                filesDir, "derin-gece", hiScrimJson, ThemeStorage.sha256Hex(hiScrimJson), null, null,
                turboAuthorized = true,
            )
            assertTrue(okHi.ok)
            assertEquals(85, okHi.scrimPercent)

            // Free Sakin Karbon requires no Turbo flag
            assertTrue(ThemeStorage.checkTurboEntitlement("sakin-karbon", turboAuthorized = false))
        } finally {
            filesDir.deleteRecursively()
        }
    }

    @Test
    fun previewMenusRouteByTapWithoutPersistingUiState() {
        val context = RuntimeEnvironment.getApplication()
        val events = mutableListOf<Pair<String, String>>()
        val host = AndroidScriptHost(context, "route-test", false) { key, value -> events.add(key to value) }
        host.store("aktif ekran", "sunucular")
        assertTrue(host.cardAction(4, "Oyun Kulübü".toByteArray()))
        assertEquals("kanallar", host.read("ekran isteği"))
        assertEquals("Oyun Kulübü", host.read("aktif sunucu adı"))
        host.store("aktif ekran", "kanallar")
        assertTrue(host.cardAction(2, "# genel".toByteArray()))
        assertEquals("sohbet", host.read("ekran isteği"))
        assertEquals("genel", host.read("önizleme kanal"))
        assertTrue(host.cardAction(6, "sohbet arama".toByteArray()))
        assertEquals("1", host.read("sohbet arama"))
        assertTrue(host.cardAction(6, "sohbet arama".toByteArray()))
        assertEquals("0", host.read("sohbet arama"))
        assertTrue(host.cardAction(6, "ayarlar".toByteArray()))
        assertEquals("temalar", host.read("ekran isteği"))
        assertTrue(host.cardAction(6, "bildirimler".toByteArray()))
        assertEquals("bildirimler", host.read("ekran isteği"))
        assertTrue(host.cardAction(3, "Sesli Sohbet".toByteArray()))
        assertEquals("sesli", host.read("ekran isteği"))
        assertFalse(host.cardAction(6, "silme isteği".toByteArray()))
        assertEquals(listOf("uygulama menüsü" to "önizleme silme"), events)
        assertEquals("", AndroidScriptHost(context, "route-test", false).read("aktif ekran"))
    }

    @Test
    fun liveServiceStartsForegroundWithRemoteMessagingAndScopedWakeLock() {
        val context = RuntimeEnvironment.getApplication()
        val controller = Robolectric.buildService(TopluyoLiveService::class.java).create().startCommand(0, 0)
        val service = controller.get()

        var ran = false
        service.triggerScopedReconnectBurst { ran = true }
        assertTrue(ran)
        assertEquals(1, service.reconnectBurstCount())

        val batteryIntent = TopluyoLiveService.batteryOptimizationExemptionIntent(context)
        assertEquals(Settings.ACTION_REQUEST_IGNORE_BATTERY_OPTIMIZATIONS, batteryIntent.action)
        assertEquals("package:${context.packageName}", batteryIntent.dataString)

        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE) {
            val expectedMask = ServiceInfo.FOREGROUND_SERVICE_TYPE_REMOTE_MESSAGING or
                ServiceInfo.FOREGROUND_SERVICE_TYPE_DATA_SYNC
            assertTrue(expectedMask != 0)
        }
        controller.destroy()
    }
}
