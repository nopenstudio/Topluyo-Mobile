package studio.nopen.topluyo

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test
import studio.nopen.topluyo.ui.LoginStatus

class LoginStatusTest {
    @Test fun displaysProgressAndSafeErrors() {
        for (status in listOf(
            "Bağlanıyor...", "Sunucu yanıtı doğrulanıyor...", "Bağlandı",
            "Hata: Sunucu oturum anahtarını doğrulamadı. [GIZLI]",
            "Hata: Sunucudan HTTP yanıtı alınamadı. [GIZLI]",
            "Hata: Sunucu yanıtı eksik veya geçersiz. [GIZLI]",
            "Hata: Sunucu giriş isteğini reddetti. [GIZLI]",
            "Hata: HTTP 429. [GIZLI]",
        )) assertEquals(status, LoginStatus.display(status))
    }

    @Test fun interruptionReportsTheCompletedPhase() {
        assertEquals("Hata: Sunucudan HTTP yanıtı alınamadı. [GIZLI]", LoginStatus.interrupted(LoginStatus.Connecting))
        assertEquals("Hata: Sunucu yanıtı eksik veya geçersiz. [GIZLI]", LoginStatus.interrupted(LoginStatus.Validating))
        assertNull(LoginStatus.interrupted(null))
    }

    @Test fun neverDisplaysUnstructuredServerDiagnostics() {
        assertEquals("Hata: Oturum doğrulanamadı. [GIZLI]", LoginStatus.display("Ham sunucu tanısı"))
        assertEquals("Hata: Oturum doğrulanamadı. [GIZLI]",
            LoginStatus.display("Hata: HTTP 200. [GIZLI] Ham sunucu tanısı"))
    }
}
