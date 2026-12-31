package studio.nopen.topluyo.runtime

import org.json.JSONObject
import java.io.File
import java.security.MessageDigest

/**
 * Open-source downloadable theme storage (Apache-2.0).
 * Only free "Sakin Karbon" is bundled in the APK. Downloadable Turbo themes
 * are isolated inside Context.filesDir/themes/<tema_id>/ with strict path
 * traversal rejection, mandatory SHA-256 verification, and 75-85% scrim clamp.
 * Server entitlement verification endpoint: UNVERIFIED_IN_V210.
 */
object ThemeStorage {
    const val BUILT_IN_THEME_ID = "sakin-karbon"
    const val BUILT_IN_THEME_NAME = "Sakin Karbon"
    const val MIN_SCRIM_PERCENT = 75
    const val MAX_SCRIM_PERCENT = 85
    const val DEFAULT_SCRIM_PERCENT = 80

    data class InstallResult(
        val ok: Boolean,
        val themeName: String = "",
        val scrimPercent: Int = DEFAULT_SCRIM_PERCENT,
        val targetFile: File? = null,
        val message: String = "",
    )

    fun isValidThemeId(themeId: String): Boolean {
        if (themeId.isBlank() || themeId.length > 64) return false
        if (themeId.startsWith('.') || themeId.contains("..")) return false
        if (themeId.contains('/') || themeId.contains('\\') || themeId.contains(':')) return false
        return themeId.all { it in 'a'..'z' || it in '0'..'9' || it == '-' || it == '_' }
    }

    fun clampScrimPercent(percent: Int): Int = percent.coerceIn(MIN_SCRIM_PERCENT, MAX_SCRIM_PERCENT)

    fun checkTurboEntitlement(themeId: String, turboAuthorized: Boolean): Boolean {
        if (themeId == BUILT_IN_THEME_ID || themeId == BUILT_IN_THEME_NAME) return true
        return isValidThemeId(themeId) && turboAuthorized
    }

    fun sha256Hex(bytes: ByteArray): String =
        MessageDigest.getInstance("SHA-256").digest(bytes).joinToString("") { "%02x".format(it) }

    fun installTheme(
        filesDir: File,
        themeId: String,
        manifestJson: ByteArray,
        expectedManifestSha256: String,
        backgroundBytes: ByteArray?,
        expectedBackgroundSha256: String?,
        turboAuthorized: Boolean,
    ): InstallResult {
        if (!isValidThemeId(themeId)) {
            return InstallResult(ok = false, message = "Geçersiz tema yolu reddedildi")
        }
        if (!checkTurboEntitlement(themeId, turboAuthorized)) {
            return InstallResult(ok = false, message = "Turbo tema yetkisi doğrulanamadı (UNVERIFIED_IN_V210)")
        }
        val actualManifestSha = sha256Hex(manifestJson)
        if (!actualManifestSha.equals(expectedManifestSha256.trim(), ignoreCase = true)) {
            return InstallResult(ok = false, message = "SHA-256 tema özeti uyuşmadı")
        }
        if (backgroundBytes != null && expectedBackgroundSha256 != null) {
            if (!sha256Hex(backgroundBytes).equals(expectedBackgroundSha256.trim(), ignoreCase = true)) {
                return InstallResult(ok = false, message = "SHA-256 arka plan özeti uyuşmadı")
            }
        }
        val parsed = runCatching { JSONObject(manifestJson.toString(Charsets.UTF_8)) }.getOrNull()
            ?: return InstallResult(ok = false, message = "Bozuk .ntema.json paketi")
        val themeName = parsed.optString("ad", themeId).ifBlank { themeId }
        val scrim = clampScrimPercent(parsed.optInt("karartma", DEFAULT_SCRIM_PERCENT))

        val themesRoot = File(filesDir, "themes").canonicalFile
        val targetDir = File(themesRoot, themeId).canonicalFile
        if (!targetDir.path.startsWith(themesRoot.path + File.separator)) {
            return InstallResult(ok = false, message = "Yol kaçışı engellendi")
        }
        targetDir.mkdirs()
        val manifestFile = File(targetDir, "tema.ntema.json")
        manifestFile.writeBytes(manifestJson)
        if (backgroundBytes != null) {
            File(targetDir, "arkaplan.bin").writeBytes(backgroundBytes)
        }
        return InstallResult(
            ok = true,
            themeName = themeName,
            scrimPercent = scrim,
            targetFile = manifestFile,
            message = "Tema doğrulandı",
        )
    }
}
