#define _POSIX_C_SOURCE 200809L
#include "canvas.h"
#include "host_providers.h"
#include "nopenui/document.h"
#include "nopenui/modern.h"
#include "nopenui/vulkan.h"
#include "topluyo_cards.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#include <uchar.h>

#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); exit(1); } \
} while (0)

enum { WIDTH = 1080, HEIGHT = 1920 };
static const float SCALE = 2.5f;

struct search {
    const char *title;
    nui_handle handle;
    float visible_fraction;
};

static void match(void *data, const nui_paint_item_v3 *paint)
{
    struct search *query = data;
    size_t length = strlen(query->title);
    if (!((paint->base.item.text_bytes == length && !memcmp(paint->base.item.text, query->title, length)) ||
        (paint->placeholder_bytes == length && !memcmp(paint->placeholder, query->title, length)))) return;
    const nui_rect bounds = paint->base.item.bounds, clip = paint->base.item.clip;
    if (bounds.width <= 0 || bounds.height <= 0) return;
    const float visible = clip.width * clip.height / (bounds.width * bounds.height);
    if (visible < query->visible_fraction) return;
    query->visible_fraction = visible;
    query->handle = paint->handle;
}

static nui_handle lookup(nui_document *document, const char *title)
{
    struct search query = {.title = title};
    CHECK(nui_visit_v3(nui_document_ui(document), match, &query) == NUI_OK);
    return query.handle;
}

static nui_handle find(nui_document *document, const char *title)
{
    nui_handle handle = lookup(document, title);
    if (!handle) fprintf(stderr, "Missing control: %s\n", title);
    CHECK(handle != 0);
    return handle;
}

static enum topluyo_card_action card_action(nui_document *document, const char *title,
                                           char value[NUI_ACCESS_LABEL_LIMIT + 1])
{
    nui_rect bounds;
    CHECK(nui_bounds(nui_document_ui(document), find(document, title), &bounds) == NUI_OK);
    enum topluyo_card_action action;
    nui_input input = {
        .action = NUI_POINTER_DOWN,
        .x = (bounds.x + bounds.width / 2) * SCALE,
        .y = (bounds.y + bounds.height / 2) * SCALE,
    };
    CHECK(topluyo_input(document, &input, &action, value) == NUI_OK);
    input.action = NUI_POINTER_UP;
    CHECK(topluyo_input(document, &input, &action, value) == NUI_OK);
    return action;
}
static void tap_at(nui_document *document, float x, float y)
{
    nui_input input = {.action = NUI_POINTER_DOWN, .x = x * SCALE, .y = y * SCALE};
    enum topluyo_card_action action;
    char value[NUI_ACCESS_LABEL_LIMIT + 1];
    CHECK(topluyo_input(document, &input, &action, value) == NUI_OK);
    input.action = NUI_POINTER_UP;
    CHECK(topluyo_input(document, &input, &action, value) == NUI_OK);
}

static void click(nui_document *document, const char *title)
{
    nui_rect bounds;
    CHECK(nui_bounds(nui_document_ui(document), find(document, title), &bounds) == NUI_OK);
    tap_at(document, bounds.x + bounds.width / 2, bounds.y + bounds.height / 2);
}

static void search_enter(nui_document *document, const char *placeholder, const char *query)
{
    click(document, placeholder);
    nui_context *ui = nui_document_ui(document);
    const nui_handle field = nui_focused(ui);
    CHECK(field && nui_set_text(ui, field, query, (uint32_t)strlen(query)) == NUI_OK);
    const nui_input enter = {.action = NUI_KEY_DOWN, .key = NUI_KEY_ENTER};
    enum topluyo_card_action action;
    char value[NUI_ACCESS_LABEL_LIMIT + 1];
    CHECK(topluyo_input(document, &enter, &action, value) == NUI_OK);
    CHECK(!nui_focused(ui));
}

static nui_document_package read_package(const char *path)
{
    FILE *file = fopen(path, "rb");
    CHECK(file != NULL && fseek(file, 0, SEEK_END) == 0);
    long length = ftell(file);
    CHECK(length > 0 && fseek(file, 0, SEEK_SET) == 0);
    uint8_t *data = malloc((size_t)length);
    CHECK(data && fread(data, 1, (size_t)length, file) == (size_t)length && fclose(file) == 0);
    return (nui_document_package){data, (size_t)length};
}

static void check_glyphs(FT_Face font, const char *text, uint32_t length)
{
    mbstate_t decoder = {0};
    for (uint32_t offset = 0; offset < length;) {
        char32_t codepoint = 0;
        size_t bytes = mbrtoc32(&codepoint, text + offset, length - offset, &decoder);
        CHECK(bytes > 0 && bytes <= length - offset);
        CHECK(codepoint != 0x25af && codepoint != 0xfffd);
        CHECK(FT_Get_Char_Index(font, codepoint) != 0);
        offset += (uint32_t)bytes;
    }
}

static void validate_text(void *context, const nui_paint_item_v3 *item)
{
    preview_canvas *canvas = context;
    check_glyphs(canvas->face, item->base.item.text, item->base.item.text_bytes);
    check_glyphs(canvas->face, item->placeholder, item->placeholder_bytes);
    for (const char *const *forbidden = (const char *const[]){"%80 koyu perde", "[Katıl]", "[2]", NULL};
         *forbidden; ++forbidden) {
        const char *text = item->base.item.text;
        if (text) CHECK(!strstr(text, *forbidden));
    }
}

static void capture_and_verify_idle(nui_document *doc, preview_canvas *canvas, nui_vk *vk,
                                    const char *out_dir, const char *name, uint64_t *clock_ms)
{
    nui_context *ui = nui_document_ui(doc);
    CHECK(nui_visit_v3(ui, validate_text, canvas) == NUI_OK);
    /* Settle any transition animations cleanly before idle measurement. */
    for (int settle = 0; settle < 20; settle++) {
        *clock_ms += 100;
        if (nui_document_animate(doc, *clock_ms) == 0 && nui_document_wake_ms(doc) == UINT32_MAX)
            break;
    }

    const void *pixels = NULL;
    nui_vk_damage_v1 damage = {0};
    CHECK(canvas_draw_modern(canvas, ui, WIDTH, HEIGHT, 1.0f, 1.0f));
    CHECK(nui_vk_read_shapes_damage_v1(vk, WIDTH, HEIGHT, canvas->shapes, canvas->shape_count,
                                       VK_TRUE, &pixels, &damage) == VK_SUCCESS);
    CHECK(pixels != NULL && nui_vk_draw_calls(vk) > 0);

    char path[4096];
    CHECK(snprintf(path, sizeof(path), "%s/%s.ppm", out_dir, name) < (int)sizeof(path));
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL);
    fprintf(f, "P6\n%u %u\n255\n", WIDTH, HEIGHT);
    uint8_t row[WIDTH * 3];
    for (uint32_t y = 0; y < HEIGHT; y++) {
        const uint8_t *src = (const uint8_t *)pixels + (size_t)y * WIDTH * 4;
        for (uint32_t x = 0; x < WIDTH; x++) {
            row[x * 3 + 0] = src[x * 4 + 2];
            row[x * 3 + 1] = src[x * 4 + 1];
            row[x * 3 + 2] = src[x * 4 + 0];
        }
        CHECK(fwrite(row, 1, sizeof(row), f) == sizeof(row));
    }
    CHECK(fclose(f) == 0);

    char images[16384] = {0};
    const size_t image_bytes = topluyo_image_targets(doc, images, sizeof(images));
    CHECK(snprintf(path, sizeof(path), "%s/%s.images.tsv", out_dir, name) < (int)sizeof(path));
    f = fopen(path, "wb");
    CHECK(f && fwrite(images, 1, image_bytes, f) == image_bytes && fclose(f) == 0);

    /* Verify 0 FPS idle over >=350 ms: zero animations, zero revision changes, zero GPU draws. */
    uint32_t wake_ms = nui_document_wake_ms(doc);
    uint64_t rev_before = nui_revision(ui);
    uint32_t idle_draws = 0;
    for (int step = 0; step < 7; step++) {
        *clock_ms += 50;
        uint32_t animated = nui_document_animate(doc, *clock_ms);
        CHECK(animated == 0);
        CHECK(nui_revision(ui) == rev_before);
        CHECK(canvas_draw_modern(canvas, ui, WIDTH, HEIGHT, 1.0f, 1.0f));
        CHECK(nui_vk_read_shapes_damage_v1(vk, WIDTH, HEIGHT, canvas->shapes, canvas->shape_count,
                                           VK_FALSE, &pixels, &damage) == VK_SUCCESS);
        idle_draws += nui_vk_draw_calls(vk);
    }
    CHECK(idle_draws == 0);
    printf("PASS RENDER_1080x1920 screen=%s shapes=%u idle_350ms_draws=%u wake_ms=%u missing_glyphs=0\n",
           name, canvas->shape_count, idle_draws, wake_ms);
}

static void navigate_reference(nui_document *doc, topluyo_host_state *host, const char *page)
{
    topluyo_host_set_kv(host, "ekran isteği", page);
    CHECK(topluyo_press(doc, "Canlı Olay Düğmesi") == NUI_OK);
    CHECK(!strcmp(topluyo_host_get_kv(host, "aktif ekran"), page));
    topluyo_style_page(doc, page, true);
}

typedef struct {
    nui_context *ui;
    const char *label;
    nui_paint_item_v3 paint;
} named_paint;

static void match_label(void *data, const nui_paint_item_v3 *paint)
{
    named_paint *query = data;
    char label[NUI_ACCESS_LABEL_LIMIT + 1];
    uint32_t length;
    if (nui_get_access_label(query->ui, paint->handle, label, sizeof(label), &length) == NUI_OK &&
        !strcmp(label, query->label)) query->paint = *paint;
}

static named_paint read_control(nui_document *doc, const char *label)
{
    named_paint query = {.ui = nui_document_ui(doc), .label = label};
    CHECK(nui_visit_v3(query.ui, match_label, &query) == NUI_OK);
    CHECK(query.paint.handle != 0);
    return query;
}

static void check_login_tabs(nui_document *doc, bool email_active)
{
    const named_paint selected = read_control(doc, email_active ? "Hesap Sekmesi" : "Cihaz Sekmesi");
    const named_paint other = read_control(doc, email_active ? "Cihaz Sekmesi" : "Hesap Sekmesi");
    CHECK(selected.paint.explicit_style.background == 0xc026d3ff);
    CHECK(other.paint.explicit_style.background == 0);
    CHECK(selected.paint.explicit_style.border_width == 0 && other.paint.explicit_style.border_width == 0);
    CHECK(!selected.paint.base.item.focused && !other.paint.base.item.focused);
    CHECK(read_control(doc, "Giriş Ekranı").paint.explicit_style.radius == 16);
    CHECK(!lookup(doc, "Google ile Giriş Yap") && !lookup(doc, "Parolamı Unuttum"));
}

int main(int argc, char **argv)
{
    CHECK(argc > 4 && argc <= 68);
    CHECK(setlocale(LC_CTYPE, "C.UTF-8") != NULL);
    const char *out_dir = argv[1];
    const char *font_path = argv[2];
    nui_document_package app = read_package(argv[3]);
    const size_t library_count = (size_t)(argc - 4);
    nui_document_package libs[64];
    for (size_t i = 0; i < library_count; i++) libs[i] = read_package(argv[4 + i]);

    topluyo_host_state host = {0};
    nui_document *doc = NULL;
    char diag[512];
    nui_status st = nui_document_open_hosted(app, libs, library_count, topluyo_configure_host, &host,
                                             &doc, diag, sizeof(diag));
    if (st != NUI_OK) fprintf(stderr, "open failed: %s\n", diag);
    free((void *)app.bytes);
    for (size_t i = 0; i < library_count; i++) free((void *)libs[i].bytes);
    CHECK(st == NUI_OK);

    preview_canvas canvas = {0};
    CHECK(canvas_open(&canvas, font_path));
    canvas_bold_font(&canvas, "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf");
    canvas_scale(&canvas, nui_document_ui(doc), SCALE);
    CHECK(nui_document_resize(doc, WIDTH, HEIGHT, SCALE) == NUI_OK);

    nui_vk *vk = NULL;
    CHECK(nui_vk_create_offscreen(VK_TRUE, &vk) == VK_SUCCESS);
    const VkPhysicalDeviceProperties *device = nui_vk_device(vk);
    CHECK(device && device->deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU && strstr(device->deviceName, "llvmpipe"));
    printf("VULKAN_DEVICE %s\n", device->deviceName);

    uint64_t clock_ms = 1000;
    topluyo_style_page(doc, "giriş", true);
    find(doc, "Önizleme Modu");
    check_login_tabs(doc, true);
    capture_and_verify_idle(doc, &canvas, vk, out_dir, "topluyo-07-giris", &clock_ms);
    const named_paint eye = read_control(doc, "Parola Görünürlüğü");
    const nui_rect glyph_box = read_control(doc, "Parola Gözü").paint.base.item.bounds;
    CHECK(glyph_box.width == glyph_box.height && glyph_box.width < eye.paint.base.item.bounds.width);
    const nui_rect eye_box = eye.paint.base.item.bounds;
    tap_at(doc, eye_box.x + eye_box.width * .5f, eye_box.y + eye_box.height * .5f);
    CHECK(!(read_control(doc, "Hesap Parolası").paint.appearance.flags & NUI_MASK_TEXT));
    click(doc, "Oturum Anahtarı");
    topluyo_style_page(doc, "giriş", true);
    check_login_tabs(doc, false);
    find(doc, "Google ile kayıtlıysan web Ayarlar");
    find(doc, "→ Cihazlarım anahtarını yapıştır.");
    const named_paint key_input = read_control(doc, "Oturum Anahtarı");
    const named_paint paste = read_control(doc, "Panodan Al");
    CHECK(key_input.paint.appearance.flags & NUI_MASK_TEXT);
    CHECK(paste.paint.base.item.bounds.y == key_input.paint.base.item.bounds.y);
    CHECK(paste.paint.base.item.bounds.x > key_input.paint.base.item.bounds.x);
    capture_and_verify_idle(doc, &canvas, vk, out_dir, "topluyo-07-oturum-anahtari", &clock_ms);
    click(doc, "Yapıştır");
    CHECK(!strcmp(topluyo_host_get_kv(&host, "pano isteği"), "1"));
    click(doc, "E-posta & Parola");
    topluyo_style_page(doc, "giriş", true);
    check_login_tabs(doc, true);
    CHECK(read_control(doc, "Hesap Parolası").paint.appearance.flags & NUI_MASK_TEXT);
    puts("PASS LOGIN_TABS_EXCLUSIVE_WITH_INLINE_PASTE_AND_NO_EXTERNAL_AUTH_CONTROLS");
    click(doc, "Önizleme Modu");
    topluyo_style_page(doc, "sunucular", true);
    find(doc, "Nopen Community");
    find(doc, "7");
    capture_and_verify_idle(doc, &canvas, vk, out_dir, "topluyo-01-sunucular", &clock_ms);

    click(doc, "Oluştur");
    topluyo_style_page(doc, "oluştur", true);
    find(doc, "Yeni bir başlangıç");
    find(doc, "Sunucu Oluştur");
    find(doc, "Sohbet Başlat");
    find(doc, "Davet Bağlantısıyla Katıl");
    click(doc, "Sunucu Oluştur");
    find(doc, "Sunucu adı");
    puts("PASS CREATE_NAVIGATION_HAS_ITS_OWN_SCREEN");

    click(doc, "DM");
    topluyo_style_page(doc, "dm", true);
    find(doc, "Okunmamış");
    capture_and_verify_idle(doc, &canvas, vk, out_dir, "topluyo-02-dm", &clock_ms);

    click(doc, "Sunucular");
    click(doc, "Sunucum");
    topluyo_style_page(doc, "sunucum", true);
    find(doc, "+%18");
    capture_and_verify_idle(doc, &canvas, vk, out_dir, "topluyo-03-sunucum", &clock_ms);
    char value[NUI_ACCESS_LABEL_LIMIT + 1] = {0};
    CHECK(card_action(doc, "# duyurular", value) == TOPLUYO_ACTION_CHANNEL && !strcmp(value, "# duyurular"));
    puts("PASS PREVIEW_CHANNEL_CARD_ACTION");

    click(doc, "Profil");
    topluyo_style_page(doc, "profil", true);
    find(doc, "Topluluk Lideri");
    find(doc, "Seyit Talha");
    capture_and_verify_idle(doc, &canvas, vk, out_dir, "topluyo-04-profil", &clock_ms);
    nui_input gear = {.action = NUI_POINTER_DOWN, .x = 991, .y = 82};
    enum topluyo_card_action action;
    CHECK(topluyo_input(doc, &gear, &action, value) == NUI_OK);
    gear.action = NUI_POINTER_UP;
    CHECK(topluyo_input(doc, &gear, &action, value) == NUI_OK);
    CHECK(action == TOPLUYO_ACTION_MENU && !strcmp(value, "ayarlar"));
    navigate_reference(doc, &host, "temalar");
    find(doc, "Sakin Karbon");
    puts("PASS_PROFILE_SETTINGS_AND_THEME_ROUTE");

    navigate_reference(doc, &host, "keşfet");
    nui_rect discover_title, discover_search;
    CHECK(nui_bounds(nui_document_ui(doc), find(doc, "Buluşma Noktası"), &discover_title) == NUI_OK);
    CHECK(nui_bounds(nui_document_ui(doc), find(doc, "Topluluk keşfet..."), &discover_search) == NUI_OK);
    CHECK(discover_title.y < discover_search.y);
    find(doc, "Katıl");
    capture_and_verify_idle(doc, &canvas, vk, out_dir, "topluyo-05-kesfet", &clock_ms);
    CHECK(card_action(doc, "Katıl", value) == TOPLUYO_ACTION_JOIN && *value);
    puts("PASS DISCOVER_JOIN_CARD_ACTION");
    tap_at(doc, discover_search.x - 12, discover_search.y + discover_search.height * .5f);
    CHECK(nui_focused(nui_document_ui(doc)) == find(doc, "Topluluk keşfet..."));
    puts("PASS DISCOVER_SEARCH_ICON_FOCUSES_INPUT");
    search_enter(doc, "Topluluk keşfet...", "GÜVENLİK");
    CHECK(lookup(doc, "Siber Güvenlik") && !lookup(doc, "Elraenn"));
    search_enter(doc, "Topluluk keşfet...", "eşleşmeyen sorgu");
    CHECK(lookup(doc, "Sonuç bulunamadı."));
    search_enter(doc, "Topluluk keşfet...", "");
    CHECK(lookup(doc, "Elraenn") && !lookup(doc, "Sonuç bulunamadı."));
    CHECK(card_action(doc, "Tasarım", value) == TOPLUYO_ACTION_NONE);
    CHECK(lookup(doc, "Tasarım Atölyesi") && !lookup(doc, "Elraenn"));
    puts("PASS DISCOVER_ENTER_FILTER_TURKISH_AND_EMPTY_STATE");

    click(doc, "Sunucular");
    click(doc, "Sunucum");
    click(doc, "# geliştirme · 42 çevrimiçi");
    topluyo_style_page(doc, "sohbet", true);
    find(doc, "kat");
    find(doc, "\"Merhaba Topluyo!\"");
    find(doc, ">>");
    find(doc, "Kurucu");
    find(doc, "Mert adlı kullanıcıya yanıt");
    CHECK(card_action(doc, "Katıl", value) == TOPLUYO_ACTION_VOICE_PREVIEW);
    CHECK(!lookup(doc, "Oluştur +"));
    capture_and_verify_idle(doc, &canvas, vk, out_dir, "topluyo-06-sohbet", &clock_ms);

    click(doc, "<");
    topluyo_host_set_kv(&host, "canlı mod", "1");
    topluyo_host_set_kv(&host, "başlangıç veri",
        "{\"status\":\"success\",\"data\":{\"0\":{\"status\":\"success\",\"data\":["
        "{\"id\":42,\"name\":\"Aynı Ad\",\"online\":2},{\"id\":43,\"name\":\"Aynı Ad\",\"online\":3}]}}}");
    click(doc, "Sunucular");
    topluyo_style_page(doc, "sunucular", false);
    CHECK(card_action(doc, "Aynı Ad", value) == TOPLUYO_ACTION_SERVER && !strcmp(value, "id:43"));
    puts("PASS_EQUAL_DISPLAY_NAMES_USE_DISTINCT_SERVER_IDS");

    CHECK(nui_document_resize(doc, 810, 1215, SCALE) == NUI_OK);
    topluyo_style_page(doc, "sunucular", false);
    const char *controls[] = {"DM", "Oluştur", "Profil", "Keşfet", "Sunucular"};
    const char *pages[] = {"dm", "oluştur", "profil", "keşfet", "sunucular"};
    for (size_t i = 0; i < sizeof(controls) / sizeof(controls[0]); ++i) {
        click(doc, controls[i]);
        CHECK(!strcmp(topluyo_host_get_kv(&host, "aktif ekran"), pages[i]));
        topluyo_style_page(doc, pages[i], false);
    }
    // The released v0.2 bar ignored both the top and bottom of the painted tab.
    nui_rect discover_label;
    CHECK(nui_bounds(nui_document_ui(doc), find(doc, "Keşfet"), &discover_label) == NUI_OK);
    const float discover_x = discover_label.x + discover_label.width / 2;
    tap_at(doc, discover_x, discover_label.y - 25);
    CHECK(!strcmp(topluyo_host_get_kv(&host, "aktif ekran"), "keşfet"));
    topluyo_style_page(doc, "keşfet", false);
    nui_rect profile_label;
    CHECK(nui_bounds(nui_document_ui(doc), find(doc, "Profil"), &profile_label) == NUI_OK);
    tap_at(doc, profile_label.x + profile_label.width / 2, profile_label.y + profile_label.height);
    CHECK(!strcmp(topluyo_host_get_kv(&host, "aktif ekran"), "profil"));
    puts("PASS MOBILE_SHORT_SURFACE_ALL_NAV_TABS_USE_VISIBLE_HIT_TARGET");

    CHECK(nui_document_resize(doc, WIDTH, HEIGHT, SCALE) == NUI_OK);
    topluyo_host_set_kv(&host, "canlı mod", "0");
    topluyo_host_set_kv(&host, "oluşturma eylemi", "sunucu");
    navigate_reference(doc, &host, "oluştur");
    find(doc, "Görünürlük");
    capture_and_verify_idle(doc, &canvas, vk, out_dir, "topluyo-08-olustur", &clock_ms);

    topluyo_host_set_kv(&host, "aktif sunucu adı", "Nopen Community");
    navigate_reference(doc, &host, "kanallar");
    find(doc, "METİN KANALLARI");
    capture_and_verify_idle(doc, &canvas, vk, out_dir, "topluyo-09-kanallar", &clock_ms);
    CHECK(card_action(doc, "# geliştirme", value) == TOPLUYO_ACTION_CHANNEL);

    topluyo_host_set_kv(&host, "önizleme sunucu boş", "1");
    navigate_reference(doc, &host, "sunucum");
    find(doc, "Henüz bir sunucun yok");
    capture_and_verify_idle(doc, &canvas, vk, out_dir, "topluyo-10-sunucum-bos", &clock_ms);
    CHECK(card_action(doc, "Davet Bağlantısıyla Katıl", value) == TOPLUYO_ACTION_MENU);

    navigate_reference(doc, &host, "yönetim");
    find(doc, "Sunucuyu Yönet");
    capture_and_verify_idle(doc, &canvas, vk, out_dir, "topluyo-11-yonetim", &clock_ms);
    CHECK(card_action(doc, "Sunucuyu Sil", value) == TOPLUYO_ACTION_MENU);

    navigate_reference(doc, &host, "arkadaşlar");
    find(doc, "Kişi Ekle");
    find(doc, "Elraenn");
    capture_and_verify_idle(doc, &canvas, vk, out_dir, "topluyo-12-arkadaslar", &clock_ms);

    navigate_reference(doc, &host, "temalar");
    find(doc, "Okyanus Derini");
    find(doc, "Anlık Arka Plan Bildirimleri");
    capture_and_verify_idle(doc, &canvas, vk, out_dir, "topluyo-13-ayarlar", &clock_ms);

    navigate_reference(doc, &host, "bildirimler");
    find(doc, "Tümünü okundu yap");
    find(doc, "Zeynep");
    capture_and_verify_idle(doc, &canvas, vk, out_dir, "topluyo-14-bildirimler", &clock_ms);
    CHECK(card_action(doc, "Bahsetmeler (@)", value) == TOPLUYO_ACTION_NONE);
    CHECK(lookup(doc, "Mert") && !lookup(doc, "Zeynep"));

    navigate_reference(doc, &host, "sesli");
    find(doc, "Seyit Talha");
    find(doc, "Ayrıl");
    capture_and_verify_idle(doc, &canvas, vk, out_dir, "topluyo-15-sesli", &clock_ms);
    puts("PASS REFERENCE_08_15_VULKAN_LAYOUTS_AND_ROUTES");

    nui_vk_destroy(vk);
    canvas_close(&canvas);
    nui_document_close(doc);
    topluyo_host_destroy(&host);
    puts("PASS LAVAPIPE_16_STATES_1080x1920_AND_0FPS");
    return 0;
}
