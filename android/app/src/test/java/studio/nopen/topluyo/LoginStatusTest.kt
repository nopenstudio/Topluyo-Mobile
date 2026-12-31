package studio.nopen.topluyo

import org.junit.Assert.assertEquals
import org.junit.Test
import studio.nopen.topluyo.ui.LoginStatus

class LoginStatusTest {
    @Test fun displaysProgressAndSafeErrors() {
        for (status in listOf(
            "Bağlanıyor...", "Sunucu yanıtı doğrulanıyor...", "Bağlandı",
            "Hata: Sunucu oturum anahtarını doğrulamadı. [GIZLI]",
            "Hata: Ağ veya TLS bağlantısı kurulamadı. [GIZLI]",
            "Hata: HTTP 429. [GIZLI]",
        )) assertEquals(status, LoginStatus.display(status))
    }

    @Test fun neverDisplaysUnstructuredServerDiagnostics() {
        assertEquals("Hata: Oturum doğrulanamadı. [GIZLI]", LoginStatus.display("Ham sunucu tanısı"))
        assertEquals("Hata: Oturum doğrulanamadı. [GIZLI]",
            LoginStatus.display("Hata: HTTP 200. [GIZLI] Ham sunucu tanısı"))
    }
}
