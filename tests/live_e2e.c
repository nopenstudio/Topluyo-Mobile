#include "host_providers.h"
#include "nopenui/document.h"
#include "nopenui/modern.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); exit(1); } \
} while (0)

struct search {
    const char *title;
    nui_handle handle;
    int count;
};

static void match_exact(void *data, const nui_paint_item_v3 *paint)
{
    struct search *q = data;
    size_t len = strlen(q->title);
    if ((paint->base.item.text_bytes == len && !memcmp(paint->base.item.text, q->title, len)) ||
        (paint->placeholder_bytes == len && !memcmp(paint->placeholder, q->title, len))) {
        q->handle = paint->handle;
        q->count++;
    }
}

static void check_no_secret(void *data, const nui_paint_item_v3 *paint)
{
    const char *secret = data;
    size_t slen = strlen(secret);
    if (!slen) return;
    if (paint->base.item.text_bytes >= slen && paint->base.item.text) {
        char buf[512];
        size_t n = paint->base.item.text_bytes < sizeof(buf) - 1 ? paint->base.item.text_bytes : sizeof(buf) - 1;
        memcpy(buf, paint->base.item.text, n);
        buf[n] = '\0';
        CHECK(strstr(buf, secret) == NULL);
    }
}

static nui_handle find_exact(nui_document *doc, const char *title)
{
    struct search q = {title, 0, 0};
    CHECK(nui_visit_v3(nui_document_ui(doc), match_exact, &q) == NUI_OK);
    if (!q.handle) fprintf(stderr, "Missing live UI element: %s\n", title);
    CHECK(q.handle != 0);
    return q.handle;
}

static int count_exact(nui_document *doc, const char *title)
{
    struct search q = {title, 0, 0};
    CHECK(nui_visit_v3(nui_document_ui(doc), match_exact, &q) == NUI_OK);
    return q.count;
}

static nui_status tap(nui_document *doc, const char *title)
{
    nui_context *ui = nui_document_ui(doc);
    nui_rect b;
    CHECK(nui_bounds(ui, find_exact(doc, title), &b) == NUI_OK);
    nui_input in = {.action = NUI_POINTER_DOWN, .x = b.x + b.width / 2, .y = b.y + b.height / 2};
    CHECK(nui_document_input(doc, &in) == NUI_OK);
    in.action = NUI_POINTER_UP;
    return nui_document_input(doc, &in);
}

static void click(nui_document *doc, const char *title)
{
    const nui_status status = tap(doc, title);
    if (status != NUI_OK) {
        const char *error = nui_document_error(doc);
        const char *code = strstr(error, "E_TIMEOUT") ? "E_TIMEOUT" : strstr(error, "E_RESOURCE") ?
            "E_RESOURCE" : "[GIZLI]";
        fprintf(stderr, "Control event failed: %s (status=%d, %s)\n", title, status, code);
    }
    CHECK(status == NUI_OK);
}

static void enter_text(nui_document *doc, const char *label, const char *text)
{
    click(doc, label);
    CHECK(nui_document_input(doc, &(nui_input){
        .action = NUI_TEXT_COMMIT, .text = text, .text_bytes = (uint32_t)strlen(text)
    }) == NUI_OK);
}

static nui_document_package read_package(const char *path)
{
    FILE *file = fopen(path, "rb");
    CHECK(file != NULL && fseek(file, 0, SEEK_END) == 0);
    long len = ftell(file);
    CHECK(len > 0 && fseek(file, 0, SEEK_SET) == 0);
    uint8_t *buf = malloc((size_t)len);
    CHECK(buf && fread(buf, 1, (size_t)len, file) == (size_t)len && fclose(file) == 0);
    return (nui_document_package){buf, (size_t)len};
}

int main(int argc, char **argv)
{
    CHECK(argc > 6 && argc <= 70);
    const char *port_str = argv[1];
    const char *api_url = argv[2];
    const char *ws_url = argv[3];
    nui_document_package app = read_package(argv[4]);
    const size_t library_count = (size_t)(argc - 6);
    nui_document_package libs[64];
    for (size_t i = 0; i < library_count; i++) libs[i] = read_package(argv[5 + i]);

    char secret[128] = {0};
    CHECK(fgets(secret, sizeof(secret), stdin) != NULL);
    secret[strcspn(secret, "\r\n")] = '\0';
    CHECK(secret[0] != '\0');

    topluyo_host_state host = {0};
    snprintf(host.allow_host, sizeof(host.allow_host), "127.0.0.1");
    host.allow_port = (uint16_t)atoi(port_str);
    host.allow_http = true;
    topluyo_host_set_kv(&host, "api adresi", api_url);
    topluyo_host_set_kv(&host, "soket adresi", ws_url);

    nui_document *doc = NULL;
    char diag[512];
    nui_status st = nui_document_open_hosted(app, libs, library_count, topluyo_configure_host, &host,
                                             &doc, diag, sizeof(diag));
    if (st != NUI_OK) fprintf(stderr, "live open failed: %s\n", diag);
    free((void *)app.bytes);
    for (size_t i = 0; i < library_count; i++) free((void *)libs[i].bytes);
    CHECK(st == NUI_OK);
    CHECK(nui_document_resize(doc, 432, 768, 1.0f) == NUI_OK);

    const char *scenario = argv[argc - 1];
    const bool password = !strcmp(scenario, "password");
    const bool empty_account = !strcmp(scenario, "empty-account");
    const char *credential_field = "Oturum anahtarı";
    const char *login_button = "Bağlan";
    char pass[128] = {0};
    if (password) {
        char email[128] = {0};
        CHECK(fgets(email, sizeof(email), stdin) != NULL && fgets(pass, sizeof(pass), stdin) != NULL);
        email[strcspn(email, "\r\n")] = '\0';
        pass[strcspn(pass, "\r\n")] = '\0';
        click(doc, "E-posta adresi");
        CHECK(nui_document_input(doc, &(nui_input){
            .action = NUI_TEXT_COMMIT, .text = email, .text_bytes = (uint32_t)strlen(email)
        }) == NUI_OK);
        credential_field = "Parola";
        login_button = "Giriş Yap";
    } else click(doc, "Oturum Anahtarı");
    nui_handle token_field = find_exact(doc, credential_field);
    click(doc, credential_field);
    const char *credential = password ? pass : secret;
    CHECK(nui_document_input(doc, &(nui_input){
        .action = NUI_TEXT_COMMIT, .text = credential, .text_bytes = (uint32_t)strlen(credential)
    }) == NUI_OK);
    const nui_status login = tap(doc, login_button);
    if (strcmp(scenario, "success") != 0 && !empty_account && !password) {
        CHECK(nui_visit_v3(nui_document_ui(doc), check_no_secret, secret) == NUI_OK);
        const char *status = topluyo_host_get_kv(&host, "giriş durumu");
        if (strcmp(argv[argc - 1], "reject") == 0) {
            CHECK(login == NUI_OK);
            if (strcmp(status, "Hata: Sunucu oturum anahtarını doğrulamadı. [GIZLI]"))
                fprintf(stderr, "Login rejection flags: empty=%d invalid=%d http401=%d status_set=%d\n",
                        !strcmp(status, "Hata: Oturum anahtarı boş."),
                        !strcmp(status, "Hata: Sunucu yanıtı eksik veya geçersiz. [GIZLI]"),
                        !strcmp(status, "Hata: HTTP 401. [GIZLI]"), status[0] != '\0');
            CHECK(!strcmp(status, "Hata: Sunucu oturum anahtarını doğrulamadı. [GIZLI]"));
            find_exact(doc, "Bağlan");
            puts("PASS HTTP_200_INNER_ERROR_AND_MASKED_LOGIN_STATE");
        } else if (strcmp(argv[argc - 1], "empty") == 0) {
            CHECK(login == NUI_OK);
            CHECK(!strcmp(status, "Hata: Sunucu yanıtı eksik veya geçersiz. [GIZLI]"));
            puts("PASS HTTP_200_EMPTY_RESULTS_REJECTED");
        } else {
            CHECK(!strcmp(argv[argc - 1], "network"));
            if (login == NUI_OK) {
                CHECK(!strcmp(status, "Hata: Sunucudan HTTP yanıtı alınamadı. [GIZLI]"));
            } else {
                CHECK(login == NUI_RUNTIME_ERROR);
                CHECK(!strcmp(status, "Bağlanıyor..."));
            }
            puts("PASS LOGIN_TRANSPORT_FAILURE_PROPAGATES_TO_HOST");
        }
        nui_document_close(doc);
        topluyo_host_destroy(&host);
        return 0;
    }
    CHECK(login == NUI_OK);
    CHECK(!strcmp(topluyo_host_get_kv(&host, "giriş durumu"), "Bağlandı"));
    char check_buf[128];
    uint32_t check_len = 0;
    CHECK(nui_get_text(nui_document_ui(doc), token_field, check_buf, sizeof(check_buf), &check_len) == NUI_OK);
    CHECK(check_len == 0);
    CHECK(nui_visit_v3(nui_document_ui(doc), check_no_secret, secret) == NUI_OK);
    puts("PASS LIVE_LOGIN_AND_SECRET_CLEARED");
    if (password) {
        CHECK(nui_visit_v3(nui_document_ui(doc), check_no_secret, pass) == NUI_OK);
        puts("PASS EMAIL_PASSWORD_NORMAL_USER_LOGIN");
    }

    for (unsigned stage = 0; stage < 2; ++stage) click(doc, "Canlı");
    puts("PASS LIVE_BOOTSTRAP_SEPARATE_DOCUMENT_EVENTS");
    if (empty_account) {
        click(doc, "Sunucum");
        find_exact(doc, "Henüz bir sunucun yok");
        CHECK(count_exact(doc, "# geliştirme · 42 çevrimiçi") == 0);
        click(doc, "DM");
        find_exact(doc, "Arkadaşlar (0)");
        click(doc, "Keşfet");
        find_exact(doc, "Toplulukların Buluşma Noktası");
        puts("PASS EMPTY_LIVE_ACCOUNT_NO_PREVIEW_SERVER_OR_FRIEND_COUNT");
        nui_document_close(doc);
        topluyo_host_destroy(&host);
        return 0;
    }
    if (password) {
        nui_document_close(doc);
        topluyo_host_destroy(&host);
        return 0;
    }

    /* 1. Sunucular (live /!api/group/list) */
    find_exact(doc, "Nopen Canlı Sunucu · 88 çevrimiçi |#42");
    puts("PASS LIVE_SCREEN_1_SUNUCULAR");

    /* 2. DM + Arkadaşlar (live /!api/message/list/user + /!api/user/friends) */
    click(doc, "DM");
    find_exact(doc, "Aylin · Canlı DM ulaştı! |@|0 |#4");
    click(doc, "Arkadaşlar (1)");
    find_exact(doc, "Mert · Çevrimiçi |#5");
    puts("PASS LIVE_SCREEN_2_DM_AND_FRIENDS");

    /* 3. Sunucum (live active server + honest UNVERIFIED_IN_V210 secondary) */
    click(doc, "Sunucular");
    click(doc, "Sunucum");
    find_exact(doc, "Nopen Canlı Sunucu · 11 üye · 2 istek");
    click(doc, "Canlı");
    click(doc, "Canlı");
    find_exact(doc, "# geliştirme |#123");
    find_exact(doc, "Sunucu Ölçümleri · 11|2|1|2");
    find_exact(doc, "Etkinlik (Son 24 Saat) · Henüz veri yok");
    puts("PASS LIVE_SCREEN_3_SUNUCUM_AND_UNVERIFIED_V210");

    /* 4. Profil (live /!api/user/info + connected servers) */
    click(doc, "Profil");
    find_exact(doc, "Deniz · @deniz · Topluluk üyesi");
    puts("PASS LIVE_SCREEN_4_PROFIL");

    /* 5. Keşfet (live /!api/group/popular) */
    click(doc, "Keşfet");
    find_exact(doc, "Açık Kaynak Türkiye · 142 çevrimiçi |#99");
    topluyo_host_set_kv(&host, "katılacak sunucu", "99");
    click(doc, "Canlı");
    CHECK(!strcmp(topluyo_host_get_kv(&host, "kart durumu"), "Topluluğa katılma isteği kabul edildi."));
    puts("PASS DISCOVER_JOIN_NUMERIC_GROUP_ID");
    puts("PASS LIVE_SCREEN_5_KESFET");

    /* 6. Kanal İçi Sohbet (live /!api/post/list + /!api/post/add numeric channel_id) */
    click(doc, "Sunucular");
    topluyo_host_set_kv(&host, "aktif sunucu", "43");
    topluyo_host_set_kv(&host, "aktif sunucu adı", "Ortak Topluluk");
    topluyo_host_set_kv(&host, "kart hedefi", "kanallar");
    topluyo_host_set_kv(&host, "giriş aşaması", "kanallar");
    click(doc, "Canlı");
    CHECK(!strcmp(topluyo_host_get_kv(&host, "giriş aşaması"), "kanal çizimi"));
    puts("PASS SELECTED_SERVER_CHANNEL_FETCH_SEPARATE_FROM_RENDER");
    click(doc, "Canlı");
    find_exact(doc, "# genel |#124");
    find_exact(doc, "Sesli Oda · Çalışma Odası |#125");
    puts("PASS_SELECTED_LIVE_SERVER_LOADS_ITS_OWN_CHANNELS");
    topluyo_host_set_kv(&host, "aktif sunucu", "42");
    topluyo_host_set_kv(&host, "aktif sunucu adı", "Nopen Canlı Sunucu");
    topluyo_host_set_kv(&host, "aktif kanal", "123");
    topluyo_host_set_kv(&host, "aktif kanal adı", "geliştirme");
    topluyo_host_set_kv(&host, "sohbet türü", "kanal");
    topluyo_host_set_kv(&host, "kart hedefi", "sohbet");
    topluyo_host_set_kv(&host, "giriş aşaması", "geçmiş");
    click(doc, "Canlı");
    find_exact(doc, "Kerem · İlk canlı gönderi");
    const char *msg = "Merhaba canlı ğ ü ş ı İ ö ç";
    click(doc, "İleti yaz…");
    CHECK(nui_document_input(doc, &(nui_input){
        .action = NUI_TEXT_COMMIT, .text = msg, .text_bytes = (uint32_t)strlen(msg)
    }) == NUI_OK);
    CHECK(nui_document_input(doc, &(nui_input){.action = NUI_KEY_DOWN, .key = NUI_KEY_ENTER}) == NUI_OK);
    find_exact(doc, "deniz · Merhaba canlı ğ ü ş ı İ ö ç");
    puts("PASS LIVE_SCREEN_6_SOHBET_POST_ADD_NUMERIC_INT");

    /* Live /!direct WebSocket event: 1-frame wake for chat + deduplicated bildirim.nbl notifications! */
    uint64_t rev_before = nui_revision(nui_document_ui(doc));
    click(doc, "Canlı");
    uint64_t rev_after = nui_revision(nui_document_ui(doc));
    CHECK(rev_after > rev_before);
    int live_count = count_exact(doc, "Canlı · Canlı WS iletisi geldi!");
    if (live_count != 1) {
        fprintf(stderr, "Live count=%d notices=%zu active_chat=%d selected_channel=%d\n",
                live_count, host.notif_count,
                !strcmp(topluyo_host_get_kv(&host, "aktif ekran"), "sohbet"),
                !strcmp(topluyo_host_get_kv(&host, "aktif kanal"), "123"));
    }
    CHECK(live_count == 1);
    uint64_t t = 1000;
    for (int i = 0; i < 20; i++) {
        t += 100;
        if (nui_document_animate(doc, t) == 0 && nui_document_wake_ms(doc) == UINT32_MAX) break;
    }
    uint64_t rev_settled = nui_revision(nui_document_ui(doc));
    CHECK(nui_document_animate(doc, t + 350) == 0);
    CHECK(nui_revision(nui_document_ui(doc)) == rev_settled);
    /* Verify exactly 2 notifications fired (1 DM + 1 mention; duplicate channel post suppressed!). */
    CHECK(host.notif_count == 2);
    CHECK(!strcmp(host.notifs[0].title, "Topluyo · DM") && !strcmp(host.notifs[0].tag, "dm:502"));
    CHECK(!strcmp(host.notifs[1].title, "Topluyo · Bahsetme") && !strcmp(host.notifs[1].tag, "gönderi:123.503"));
    CHECK(nui_visit_v3(nui_document_ui(doc), check_no_secret, secret) == NUI_OK);
    puts("PASS LIVE_DIRECT_WS_1FRAME_WAKE_0FPS_AND_DEDUP_NOTIFICATIONS");

    topluyo_host_set_kv(&host, "aktif kişi", "4");
    topluyo_host_set_kv(&host, "aktif kişi adı", "Aylin");
    topluyo_host_set_kv(&host, "sohbet türü", "dm");
    topluyo_host_set_kv(&host, "kart hedefi", "sohbet");
    topluyo_host_set_kv(&host, "giriş aşaması", "kişi geçmişi");
    click(doc, "Canlı");
    find_exact(doc, "Aylin · DM geçmişi");
    click(doc, "İleti yaz…");
    CHECK(nui_document_input(doc, &(nui_input){
        .action = NUI_TEXT_COMMIT, .text = "DM testi", .text_bytes = sizeof("DM testi") - 1
    }) == NUI_OK);
    CHECK(nui_document_input(doc, &(nui_input){.action = NUI_KEY_DOWN, .key = NUI_KEY_ENTER}) == NUI_OK);
    find_exact(doc, "deniz · DM testi");
    puts("PASS_LIVE_DM_HISTORY_AND_SEND");

    click(doc, "<");
    click(doc, "Oluştur +");
    click(doc, "Sunucu Oluştur");
    enter_text(doc, "Sunucu adı", "Yeni E2E Sunucusu");
    click(doc, "Sunucuyu Oluştur");
    CHECK(!strcmp(topluyo_host_get_kv(&host, "giriş aşaması"), "başlangıç"));
    click(doc, "Canlı");
    click(doc, "Canlı");
    puts("PASS_SERVER_CREATE_WITH_VERIFIED_V210_FORM");

    click(doc, "Oluştur +");
    click(doc, "Davet Bağlantısıyla Katıl");
    enter_text(doc, "Topluyo davet bağlantısı", "https://topluyo.com/ornek-sunucu");
    click(doc, "Devam Et");
    CHECK(!strcmp(topluyo_host_get_kv(&host, "giriş aşaması"), "başlangıç"));
    click(doc, "Canlı");
    click(doc, "Canlı");
    puts("PASS_INVITE_LINK_JOIN_WITH_GROUP_NICK");

    click(doc, "Oluştur +");
    click(doc, "Sohbet Başlat");
    enter_text(doc, "Kullanıcı adı", "aylin");
    click(doc, "Devam Et");
    CHECK(!strcmp(topluyo_host_get_kv(&host, "giriş aşaması"), "kişi geçmişi"));
    click(doc, "Canlı");
    find_exact(doc, "aylin · DM geçmişi");
    puts("PASS_DM_FORM_RESOLVES_REAL_USER_ID");

    click(doc, "<");
    click(doc, "Profil");
    click(doc, "Profili Düzenle");
    enter_text(doc, "Görünen ad", "Yeni Deniz");
    click(doc, "Kaydet");
    CHECK(!strcmp(topluyo_host_get_kv(&host, "kart durumu"), "Profil güncellendi."));
    puts("PASS_PROFILE_EDIT_USES_VERIFIED_V210_FORM");

    topluyo_host_set_kv(&host, "oluşturma eylemi", "arkadaş");
    topluyo_host_set_kv(&host, "ekran isteği", "oluştur");
    click(doc, "Canlı");
    enter_text(doc, "Arkadaş eklenecek kullanıcı adı", "aylin");
    CHECK(nui_document_input(doc, &(nui_input){.action = NUI_KEY_DOWN, .key = NUI_KEY_ENTER}) == NUI_OK);
    CHECK(!strcmp(topluyo_host_get_kv(&host, "kart durumu"), "Arkadaş isteği işlendi."));
    puts("PASS_FRIEND_FORM_ENTER_RESOLVES_NUMERIC_USER_ID");

    topluyo_host_set_kv(&host, "ekran isteği", "yönetim");
    click(doc, "Canlı");
    enter_text(doc, "Nopen Canlı Sunucu", "Yeni Sunucu Adı");
    topluyo_host_set_kv(&host, "ekran isteği", "sunucu kaydet");
    click(doc, "Canlı");
    CHECK(!strcmp(topluyo_host_get_kv(&host, "kart durumu"), "Sunucu bilgileri kaydedildi."));
    puts("PASS_OWNED_SERVER_EDIT_NUMERIC_ID_AND_EXISTING_ICON");

    topluyo_host_set_kv(&host, "ekran isteği", "bildirimler");
    click(doc, "Canlı");
    CHECK(!strcmp(topluyo_host_get_kv(&host, "giriş aşaması"), "bildirimler"));
    click(doc, "Canlı");
    find_exact(doc, "Bildirim · Bahsetme|Test bildirimi|||bahsetme|0");
    topluyo_host_set_kv(&host, "ekran isteği", "bildirimleri oku");
    click(doc, "Canlı");
    CHECK(!strcmp(topluyo_host_get_kv(&host, "giriş aşaması"), "bildirimler"));
    puts("PASS_LIVE_NOTIFICATIONS_LIST_AND_MARK_ALL");

    nui_document_close(doc);
    topluyo_host_destroy(&host);
    return 0;
}
