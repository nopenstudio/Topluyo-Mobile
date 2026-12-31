package studio.nopen.topluyo

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test
import studio.nopen.topluyo.ui.AvatarLayer

class AvatarUrlTest {
    @Test fun acceptsTopluyoCdnPathsAndHttpsImages() {
        assertEquals("https://topluyo.com/!cdn/user/a.webp", AvatarLayer.safeAvatarUrl("CDN::/user/a.webp"))
        assertEquals("https://app.topluyo.com/!cdn/user/a.png",
            AvatarLayer.safeAvatarUrl("https://app.topluyo.com/!cdn/user/a.png"))
    }

    @Test fun refusesUntrustedHostAndUnsafePath() {
        for (address in listOf(
            "", "http://topluyo.com/a.png", "https://topluyo.com.example.test/a.png",
            "https://local.topluyo.com:8080/a.png", "https://topluyo.com@example.test/a.png",
            "CDN::/../a.png", "CDN::/%2e%2e/a.png", "https://topluyo.com/a.png?redirect=elsewhere",
        )) assertNull(AvatarLayer.safeAvatarUrl(address))
    }
}
