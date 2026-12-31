#include "host_providers.h"
#include "nopenui/document.h"
#include "nopenui/modern.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); exit(1); } \
} while (0)

struct search {
    const char *title;
    nui_handle handle;
};

static void match(void *data, const nui_paint_item_v3 *paint)
{
    struct search *query = data;
    size_t length = strlen(query->title);
    if ((paint->base.item.text_bytes == length && !memcmp(paint->base.item.text, query->title, length)) ||
        (paint->placeholder_bytes == length && !memcmp(paint->placeholder, query->title, length)))
        query->handle = paint->handle;
}

static nui_handle find(nui_document *document, const char *title)
{
    struct search query = {title, 0};
    CHECK(nui_visit_v3(nui_document_ui(document), match, &query) == NUI_OK);
    if (!query.handle) fprintf(stderr, "Görünür bileşen bulunamadı: %s\n", title);
    CHECK(query.handle != 0);
    return query.handle;
}

static void click(nui_document *document, const char *title)
{
    nui_context *ui = nui_document_ui(document);
    nui_rect bounds;
    CHECK(nui_bounds(ui, find(document, title), &bounds) == NUI_OK);
    nui_input input = {.action = NUI_POINTER_DOWN, .x = bounds.x + bounds.width / 2,
                       .y = bounds.y + bounds.height / 2};
    CHECK(nui_document_input(document, &input) == NUI_OK);
    input.action = NUI_POINTER_UP;
    nui_status status = nui_document_input(document, &input);
    if (status != NUI_OK) fprintf(stderr, "%s (%u): %s\n", title, status, nui_document_error(document));
    CHECK(status == NUI_OK);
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

int main(int argc, char **argv)
{
    CHECK(argc == 9);
    nui_document_package app = read_package(argv[1]);
    nui_document_package libraries[7];
    for (int i = 0; i < 7; i++) libraries[i] = read_package(argv[i + 2]);
    topluyo_host_state host = {0};
    nui_document *document = NULL;
    char diagnostic[512];
    nui_status status = nui_document_open_hosted(app, libraries, 7, topluyo_configure_host, &host,
                                                 &document, diagnostic, sizeof(diagnostic));
    if (status != NUI_OK) fprintf(stderr, "Önizleme açılamadı: %s\n", diagnostic);
    free((void *)app.bytes);
    for (int i = 0; i < 7; i++) free((void *)libraries[i].bytes);
    CHECK(status == NUI_OK);
    CHECK(nui_document_resize(document, 432, 768, 1) == NUI_OK);

    nui_tokens colors;
    nui_get_tokens(nui_document_ui(document), &colors);
    CHECK(colors.canvas == 0x0b0d12ff && colors.card == 0x141720ff && colors.accent == 0xd946efff);
    puts("PASS Sakin Karbon belge paleti");

    click(document, "Önizleme Modu");
    find(document, "Nopen Community · ● 42 çevrimiçi · 7 okunmamış");
    click(document, "DM");
    find(document, "Hızlı Erişim · ● Deniz  ● Mert  ● Zeynep  ● Kerem  ● Selin");
    click(document, "Mesajlar   |   Arkadaşlar (2)");
    find(document, "Deniz · ● Çevrimiçi · Nopen Community");
    click(document, "Arkadaşlar (2)   |   Mesajlar");
    find(document, "Deniz · Yarınki planı konuştuk, onaylandı.   22:40");
    click(document, "Sunucular");
    click(document, "Sunucularım   |   Sunucum");
    find(document, "# geliştirme · 42 çevrimiçi");
    click(document, "# geliştirme · 42 çevrimiçi");
    find(document, "kat");
    find(document, "\"topluyo\" · \"Merhaba!\"");
    const char *placeholder = "İleti yaz…";
    nui_handle field = find(document, placeholder);
    click(document, placeholder);
    const char turkish[] = "ğ ü ş ı İ ö ç";
    CHECK(nui_document_input(document, &(nui_input){
        .action = NUI_TEXT_COMMIT, .text = turkish, .text_bytes = sizeof(turkish) - 1
    }) == NUI_OK);
    char input_text[64];
    uint32_t input_bytes;
    CHECK(nui_get_text(nui_document_ui(document), field, input_text, sizeof(input_text), &input_bytes) == NUI_OK);
    CHECK(!strcmp(input_text, turkish));
    CHECK(nui_document_input(document, &(nui_input){.action = NUI_KEY_DOWN, .key = NUI_KEY_ENTER}) == NUI_OK);
    CHECK(nui_get_text(nui_document_ui(document), field, input_text, sizeof(input_text), &input_bytes) == NUI_OK);
    CHECK(input_bytes == 0);
    puts("PASS Türkçe UTF-8 ve Enter ile önizleme gönderimi");
    click(document, "←");
    click(document, "Profil");
    find(document, "Deniz · @deniz · ● Çevrimiçi");
    click(document, "Görünüm ve Temalar");
    click(document, "Kilitli tema");
    find(document, "Sunucudan tema yetkisi alınamadı (UNVERIFIED_IN_V210)");
    click(document, "Keşfet");
    find(document, "Toplulukların Buluşma Noktası · %80 koyu perde");
    puts("PASS altı ekran, sohbet dönüşü, renkli kod bloğu ve kilitli tema");

    nui_document_close(document);
    topluyo_host_destroy(&host);
    return 0;
}
