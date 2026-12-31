#include "topluyo_cards.h"
#include "nopenui/icon.h"
#include "internal.h"

#include <math.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

enum {
    CANVAS = 0x0b0d12ff, CARD = 0x141720ff, BORDER = 0x232836ff, TEXT = 0xf3f4f6ff,
    MUTED = 0x9ca3afff, ACCENT = 0xd946efff, STRONG = 0xa21cafff, ONLINE = 0x22c55eff,
    ICON_BG = 0x0d111bff
};

static uint32_t labeled(nui_context *ui, const char *label)
{
    for (uint32_t i = 1; i < NUI_SLOTS; ++i)
        if (ui->nodes[i].id && !strcmp(ui->nodes[i].label, label)) return i;
    return 0;
}

static void color(nui_context *ui, nui_handle node, uint32_t fill, uint32_t border, float radius)
{
    if (!node) return;
    nui_set_style(ui, node, &(nui_style){
        .mask = NUI_STYLE_BACKGROUND | NUI_STYLE_BORDER | NUI_STYLE_BORDER_WIDTH | NUI_STYLE_RADIUS,
        .background = fill, .border = border, .border_width = border ? 1 : 0, .radius = radius,
    });
}

static nui_handle element(nui_context *ui, nui_handle parent, nui_kind kind, nui_rect box)
{
    nui_handle shape = 0;
    if (nui_node_create(ui, kind, &shape) != NUI_OK) return 0;
    if (nui_append(ui, parent, shape) != NUI_OK || nui_place(ui, shape, &box) != NUI_OK) {
        nui_node_destroy(ui, shape);
        return 0;
    }
    return shape;
}

static nui_handle panel(nui_context *ui, nui_handle parent, nui_rect box, uint32_t fill,
                        uint32_t border, float radius)
{
    nui_handle control = element(ui, parent, NUI_PANEL, box);
    color(ui, control, fill, border, radius);
    return control;
}

static void label(nui_context *ui, nui_handle parent, nui_rect box, const char *value,
                  float size, uint32_t fg, bool bold, bool center)
{
    if (!*value) return;
    nui_handle control = element(ui, parent, NUI_TEXT, box);
    if (!control) return;
    nui_set_text(ui, control, value, (uint32_t)strlen(value));
    nui_set_style(ui, control, &(nui_style){
        .mask = NUI_STYLE_FONT_SIZE | NUI_STYLE_FOREGROUND, .font_size = size, .foreground = fg,
    });
    nui_set_appearance(ui, control, &(nui_appearance){
        .version = NUI_MODERN_VERSION,
        .flags = NUI_ELLIPSIS | NUI_TEXT_FIT | (bold ? NUI_TEXT_BOLD : 0) |
            (center ? NUI_TEXT_CENTER : NUI_TEXT_START),
    });
}

static void icon(nui_context *ui, nui_handle parent, nui_rect box, enum nui_path_icon glyph)
{
    nui_handle control = element(ui, parent, NUI_PANEL, box);
    if (control) nui_set_icon_v1(ui, control, glyph);
}

static void pill(nui_context *ui, nui_handle parent, nui_rect box, const char *value,
                 uint32_t fill, uint32_t stroke, uint32_t foreground)
{
    nui_handle rounded = panel(ui, parent, box, fill, stroke, box.height * .5f);
    if (rounded) label(ui, rounded, (nui_rect){0, 0, box.width, box.height}, value, 13, foreground, true, true);
}

static void button(nui_context *ui, nui_handle parent, nui_rect box, const char *value,
                   const char *action, uint32_t variant)
{
    nui_handle control = element(ui, parent, NUI_BUTTON, box);
    if (!control) return;
    nui_set_text(ui, control, value, (uint32_t)strlen(value));
    nui_set_access_label(ui, control, action, (uint32_t)strlen(action));
    nui_set_style(ui, control, &(nui_style){.mask = NUI_STYLE_FONT_SIZE, .font_size = 13});
    nui_set_appearance(ui, control, &(nui_appearance){
        .version = NUI_MODERN_VERSION, .variant = variant,
        .flags = NUI_TEXT_FIT | NUI_TEXT_BOLD, .corner = {15, 15, 15, 15},
    });
}

static bool is(const char *a, const char *b) { return strcmp(a, b) == 0; }

struct community { const char *name, *description; enum nui_path_icon glyph; const char *unread; };

static const struct community communities[] = {
    {"Nopen Community", "Ortak vizyonlar, ortak sınırlar ve ortak gelişim.", NUI_PATH_ICON_TERMINAL, "7"},
    {"Destek", "Topluyo resmi destek sunucusu.", NUI_PATH_ICON_SMILE, "2"},
    {"Oyun Kulübü", "Haftalık turnuvalar ve canlı sohbet.", NUI_PATH_ICON_CHIP, ""},
    {"Siber Güvenlik", "Topluyo'nun Siber Güvenlik sunucusu.", NUI_PATH_ICON_SHIELD, ""},
    {"Turkish Developers", "Türk geliştiricileri bir araya getiren topluluk.", NUI_PATH_ICON_TERMINAL, ""},
    {"Tasarım Atölyesi", "Tasarım ve üretim üzerine sohbet.", NUI_PATH_ICON_PHOTO, ""},
};

static const struct community *community(const char *title)
{
    for (size_t i = 0; i < sizeof(communities) / sizeof(communities[0]); ++i)
        if (is(communities[i].name, title)) return &communities[i];
    return NULL;
}

static void chart(nui_context *ui, nui_handle row, float width)
{
    const unsigned char samples[24] = {6, 10, 17, 8, 12, 22, 14, 10, 16, 21, 31, 15,
                                      18, 24, 15, 19, 28, 33, 20, 29, 17, 30, 35, 39};
    float step = (width - 30) / 24, bar = step * .66f;
    for (size_t i = 0; i < sizeof(samples); ++i)
        panel(ui, row, (nui_rect){15 + i * step, 80 - samples[i], bar, samples[i]}, ACCENT, 0, 2);
    pill(ui, row, (nui_rect){width - 70, 9, 58, 24}, "+%18", 0x10291fff, 0x1a5736ff, ONLINE);
}

static void horizontal_words(nui_context *ui, nui_handle row, float width,
                             const char *const *words, size_t count, bool selectable)
{
    const float cell = (width - 16) / count;
    const float categories[] = {.16f, .18f, .14f, .30f, .22f};
    float x = 8;
    for (size_t i = 0; i < count; ++i) {
        float step = selectable && count == 5 ? (width - 16) * categories[i] : cell;
        nui_rect box = {x, 4, step - 5, 32};
        x += step;
        if (selectable) button(ui, row, box, words[i], "Kart Filtresi", i ? NUI_SECONDARY : NUI_PRIMARY);
        else pill(ui, row, box, words[i], i ? CARD : STRONG, i ? BORDER : 0, i ? MUTED : TEXT);
    }
}

static void metrics(nui_context *ui, nui_handle row, float width, bool profile)
{
    static const char *const server_values[] = {"1.248", "42", "7", "3"};
    static const char *const server_names[] = {"Üye", "Çevrimiçi", "Oda", "İstek"};
    static const char *const profile_values[] = {"12", "24", "3", "42"};
    static const char *const profile_names[] = {"Topluluk", "Arkadaş", "Rozet", "Gönderi"};
    const float cell = (width - 16) / 4;
    for (size_t i = 0; i < 4; ++i) {
        float x = 8 + cell * i;
        label(ui, row, (nui_rect){x, 4, cell, 26},
              profile ? profile_values[i] : server_values[i], 18, TEXT, true, true);
        label(ui, row, (nui_rect){x, 31, cell, 18},
              profile ? profile_names[i] : server_names[i], 12, MUTED, false, true);
        if (i) panel(ui, row, (nui_rect){x, 8, 1, 36}, BORDER, 0, 0);
    }
}

static void channels(nui_context *ui, nui_handle row, float width)
{
    const char *const names[] = {"# duyurular", "# genel", "# geliştirme", "Sesli Sohbet"};
    label(ui, row, (nui_rect){13, 6, width - 26, 25}, "Kanallar", 17, TEXT, true, false);
    for (size_t i = 0; i < 4; ++i) {
        float y = 34 + i * 25;
        panel(ui, row, (nui_rect){12, y, width - 24, 1}, BORDER, 0, 0);
        if (i < 3) {
            button(ui, row, (nui_rect){13, y + 1, width - 30, 23}, names[i], "Kanal Aç", NUI_GHOST);
        } else label(ui, row, (nui_rect){21, y + 1, width - 50, 23}, names[i], 13, TEXT, false, false);
        icon(ui, row, (nui_rect){width - 27, y + 6, 12, 12}, NUI_PATH_ICON_CHEVRON_RIGHT);
    }
}

static void quick_access(nui_context *ui, nui_handle row, float width)
{
    const char *people[] = {"Deniz", "Mert", "Zeynep", "Kerem", "Selin"};
    const uint32_t colors[] = {0x37234eff, 0x193044ff, 0x4c243cff, 0x24423fff, 0x3a284eff};
    label(ui, row, (nui_rect){8, 1, width - 16, 22}, "Hızlı Erişim", 15, TEXT, true, false);
    float cell = (width - 16) / 5;
    for (size_t i = 0; i < 5; ++i) {
        float x = 8 + cell * i + cell * .5f - 20;
        nui_handle avatar = panel(ui, row, (nui_rect){x, 25, 40, 40}, colors[i], BORDER, 20);
        icon(ui, avatar, (nui_rect){9, 9, 22, 22}, NUI_PATH_ICON_USER);
        panel(ui, row, (nui_rect){x + 31, 56, 9, 9}, ONLINE, 0, 4.5f);
        label(ui, row, (nui_rect){8 + cell * i, 66, cell, 20}, people[i], 12, TEXT, true, true);
    }
}

static void banner(nui_context *ui, nui_handle row, float width)
{
    /* Rounded SDF layers under an 80% mask. Text is painted after the mask. */
    panel(ui, row, (nui_rect){width - 139, 7, 102, 102}, 0xdb2eefff, 0, 51);
    panel(ui, row, (nui_rect){width - 128, 16, 82, 82}, 0x321339ff, 0, 41);
    panel(ui, row, (nui_rect){1, 1, width - 2, 116}, 0x080a10cc, 0, 11);
    label(ui, row, (nui_rect){17, 15, width - 34, 29}, "Toplulukların", 23, TEXT, true, false);
    label(ui, row, (nui_rect){17, 42, width - 34, 30}, "Buluşma Noktası", 23, TEXT, true, false);
    label(ui, row, (nui_rect){17, 78, width - 34, 25}, "İlgi alanlarına uygun topluluklara katıl.", 14, MUTED, false, false);
}

static void row_card(nui_context *ui, nui_node *item, const char *page, float width, bool preview)
{
    char source[NUI_TEXT_LIMIT + 1];
    memcpy(source, item->text, item->bytes + 1u);
    char *body = strstr(source, " · ");
    if (body) {
        *body = '\0';
        body += strlen(" · ");
    } else {
        body = source + strlen(source);
    }
    size_t title_length = strlen(source);
    while (title_length && source[title_length - 1] == ' ') source[--title_length] = '\0';
    const char *title = source;
    const bool discover = is(page, "keşfet"), dm = is(page, "dm"), friends = is(page, "arkadaşlar");
    const bool directory = is(page, "sunucular") || discover;
    const bool chat = is(page, "sohbet");
    const bool chat_header = chat && title[0] == '#';
    const bool chat_code = chat && preview && is(title, "Kod örneği");
    const bool voice = chat && preview && is(title, "Sesli Sohbet");
    const bool header = discover && is(title, "Toplulukların Buluşma Noktası");
    const bool quick = dm && is(title, "Hızlı Erişim");
    const bool filters = is(title, "Tümü") && (dm || discover);
    const bool stats = is(page, "sunucum") && is(title, "Etkinlik (Son 24 Saat)") && preview;
    const bool server_metrics = is(page, "sunucum") && is(title, "1.248 Üye") && preview;
    const bool profile_metrics = is(page, "profil") && is(title, "12 Topluluk") && preview;
    const bool channel_list = is(page, "sunucum") && is(title, "Kanallar") && preview;
    const bool roles = is(page, "profil") && is(title, "Rozetler") && preview;
    const bool management = is(page, "sunucum") && is(title, "Üyeler");
    const bool pair = (is(page, "profil") && is(title, "Profili Düzenle")) ||
                      (is(page, "sunucum") && is(title, "Sunucuyu Yönet"));
    const struct community *entry = directory && preview ? community(title) : NULL;
    const char *badge = entry && !discover ? entry->unread : "";
    if (dm && preview && is(title, "Mert")) badge = "3";
    if (dm && preview && is(title, "Zeynep")) badge = "1";
    float height = header ? 118 : channel_list ? 140 : quick ? 88 : filters || pair ? 40 : stats ? 94 :
                   chat_code ? 65 : voice ? 47 :
                   directory ? discover ? 62 : 78 : dm || friends ? 58 : chat ? 58 : 56;
    const nui_handle row = item->id;
    /* Preserve the lexical label after converting the document-owned leaf. */
    if (title_length <= NUI_ACCESS_LABEL_LIMIT) nui_set_access_label(ui, row, title, (uint32_t)title_length);
    nui_set_text(ui, row, "", 0);
    item->kind = NUI_PANEL;
    nui_set_layout(ui, row, &(nui_layout_options){.height = height});
    nui_set_appearance(ui, row, &(nui_appearance){
        .version = NUI_MODERN_VERSION, .flags = NUI_ROUND_CLIP, .corner = {12, 12, 12, 12},
    });
    color(ui, row, filters || quick || chat ? 0 : CARD, filters || quick || chat ? 0 : *badge ? ACCENT : BORDER, 12);
    if (header) {
        banner(ui, row, width);
    } else if (quick) {
        quick_access(ui, row, width);
    } else if (filters) {
        const char *const dm_filters[] = {"Tümü", "Okunmamış", "Sabitlenen"};
        const char *const discover_filters[] = {"Tümü", "Yazılım", "Oyun", "Siber Güvenlik", "Tasarım"};
        horizontal_words(ui, row, width, dm ? dm_filters : discover_filters, dm ? 3 : 5, true);
    } else if (server_metrics || profile_metrics) {
        metrics(ui, row, width, profile_metrics);
    } else if (channel_list) {
        channels(ui, row, width);
    } else if (roles) {
        const char *const badges[] = {"Kurucu", "Topluluk Lideri", "Geliştirici", "Erken Üye"};
        const uint32_t fills[] = {0x442255ff, 0x1e3953ff, 0x174347ff, 0x53421eff};
        label(ui, row, (nui_rect){13, 4, width - 26, 20}, title, 14, TEXT, true, false);
        float cell = (width - 20) / 4;
        for (size_t i = 0; i < 4; ++i)
            pill(ui, row, (nui_rect){10 + i * cell, 26, cell - 5, 22}, badges[i], fills[i], 0, TEXT);
    } else if (pair) {
        const char *const buttons[] = {title, is(page, "profil") ? "Paylaş" : "Davet Bağlantısı"};
        horizontal_words(ui, row, width, buttons, 2, false);
    } else if (management) {
        color(ui, row, 0, 0, 0);
        float half = (width - 8) * .5f;
        nui_handle members = panel(ui, row, (nui_rect){0, 0, half, height}, CARD, BORDER, 12);
        nui_handle moderation = panel(ui, row, (nui_rect){half + 8, 0, half, height}, CARD, BORDER, 12);
        label(ui, members, (nui_rect){12, 5, half - 24, 22}, "Üyeler", 16, TEXT, true, false);
        label(ui, moderation, (nui_rect){12, 5, half - 24, 22}, "Moderasyon", 16, TEXT, true, false);
        label(ui, members, (nui_rect){12, 29, half - 24, 20}, preview ? "+99 üye" : "Üye özeti", 13, MUTED, false, false);
        label(ui, moderation, (nui_rect){12, 29, half - 24, 20}, preview ? "3 bekleyen rapor" : "Henüz veri yok",
              13, preview ? 0xfbbf24ff : MUTED, false, false);
    } else if (chat_header) {
        label(ui, row, (nui_rect){56, 5, width - 120, 27}, title, 21, TEXT, true, false);
        panel(ui, row, (nui_rect){57, 37, 8, 8}, ONLINE, 0, 4);
        label(ui, row, (nui_rect){72, 31, width - 131, 22}, body, 13, MUTED, false, false);
        icon(ui, row, (nui_rect){width - 51, 13, 20, 20}, NUI_PATH_ICON_PHONE);
        icon(ui, row, (nui_rect){width - 25, 13, 20, 20}, NUI_PATH_ICON_SEARCH);
    } else if (chat_code) {
        color(ui, row, CARD, BORDER, 12);
        label(ui, row, (nui_rect){14, 7, 31, 22}, "kat", 15, 0xf472b6ff, true, false);
        label(ui, row, (nui_rect){47, 7, 116, 22}, "\"topluyo\".", 15, 0xfb923cff, false, false);
        label(ui, row, (nui_rect){14, 34, 160, 22}, "\"Merhaba Topluyo!\"", 15, 0xfb923cff, false, false);
        label(ui, row, (nui_rect){172, 34, 30, 22}, ">>", 15, 0xffffffffu, true, false);
        label(ui, row, (nui_rect){203, 34, 110, 22}, "yanıtla.", 15, TEXT, false, false);
    } else if (voice) {
        color(ui, row, CARD, BORDER, 18);
        panel(ui, row, (nui_rect){16, 19, 9, 9}, ONLINE, 0, 4.5f);
        label(ui, row, (nui_rect){33, 8, width - 112, 31}, "Sesli Sohbet · 4 kişi", 15, TEXT, true, false);
        pill(ui, row, (nui_rect){width - 74, 8, 62, 30}, "Katıl", STRONG, 0, TEXT);
    } else if (directory || dm || friends || chat) {
        const float side = directory && !discover ? 46 : 34;
        nui_handle avatar = panel(ui, row, (nui_rect){12, (height - side) * .5f, side, side},
            entry && entry->glyph == NUI_PATH_ICON_SMILE ? STRONG : ICON_BG, BORDER, dm || friends ? side * .5f : 10);
        icon(ui, avatar, (nui_rect){7, 7, side - 14, side - 14},
             entry ? entry->glyph : directory ? NUI_PATH_ICON_GRID : NUI_PATH_ICON_USER);
        float x = side + 25;
        float end = discover ? 66 : *badge ? 42 : directory ? 30 : 14;
        label(ui, row, (nui_rect){x, directory && !discover ? 8 : 5, width - x - end, 24},
              title, directory ? 17 : 15, TEXT, true, false);
        if (directory && entry) {
            label(ui, row, (nui_rect){x, directory && !discover ? 31 : 26, width - x - end, 19},
                  entry->description, 12, MUTED, false, false);
        }
        float baseline = directory ? directory && !discover ? 55 : 44 : 30;
        if (directory && *body) {
            panel(ui, row, (nui_rect){x, baseline + 5, 7, 7}, ONLINE, 0, 3.5f);
            x += 13;
        }
        label(ui, row, (nui_rect){x, baseline, width - x - end, 18}, body, directory ? 12 : 13, MUTED, false, false);
        if (discover && !header)
            button(ui, row, (nui_rect){width - 61, 18, 52, 26}, "Katıl", "Topluluğa Katıl", NUI_PRIMARY);
        else if (*badge) pill(ui, row, (nui_rect){width - 38, (height - 21) * .5f, 26, 21}, badge, STRONG, 0, TEXT);
        else if (directory) icon(ui, row, (nui_rect){width - 23, (height - 16) * .5f, 16, 16}, NUI_PATH_ICON_CHEVRON_RIGHT);
    } else {
        label(ui, row, (nui_rect){13, 7, width - 26, 25}, title, 16, TEXT, true, false);
        label(ui, row, (nui_rect){13, 32, width - 26, 17}, body, 12, MUTED, false, false);
        if (stats) chart(ui, row, width);
    }
}

static void tab(nui_context *ui, const char *name, bool selected, bool navigation)
{
    const uint32_t slot = labeled(ui, name);
    if (!slot) return;
    nui_node *control = &ui->nodes[slot];
    nui_appearance style = control->modern;
    style.flags |= NUI_TEXT_BOLD;
    style.variant = selected && !navigation ? NUI_PRIMARY : navigation ? NUI_GHOST : NUI_SECONDARY;
    for (size_t i = 0; i < 4; ++i) style.corner[i] = navigation ? 4 : 17;
    nui_set_appearance(ui, control->id, &style);
    nui_set_style(ui, control->id, &(nui_style){
        .mask = NUI_STYLE_FOREGROUND | NUI_STYLE_FONT_SIZE,
        .foreground = navigation && selected ? ACCENT : selected ? TEXT : MUTED,
        .font_size = navigation ? 12 : 15,
    });
}

static void brand(nui_context *ui, bool in_chat)
{
    const uint32_t slot = labeled(ui, "Marka Adı");
    if (!slot) return;
    nui_node *node = &ui->nodes[slot];
    nui_set_visible(ui, node->id, !in_chat);
    if (in_chat || node->kind == NUI_PANEL) return;
    nui_rect bounds;
    if (nui_bounds(ui, node->id, &bounds) != NUI_OK || bounds.width < 140 || bounds.height < 20) return;
    const float size = fminf(35, bounds.height);
    nui_set_text(ui, node->id, "", 0);
    nui_set_icon_v1(ui, node->id, NUI_PATH_ICON_COUNT);
    node->kind = NUI_PANEL;
    nui_handle mark = panel(ui, node->id, (nui_rect){4, 0, size, size}, STRONG, 0, 9);
    icon(ui, mark, (nui_rect){4, 4, size - 8, size - 8}, NUI_PATH_ICON_SMILE);
    label(ui, node->id, (nui_rect){size + 14, 0, bounds.width - size - 110, size}, "Topluyo", 27, TEXT, true, false);
    icon(ui, node->id, (nui_rect){bounds.width - 70, 4, 23, 23}, NUI_PATH_ICON_BELL);
    icon(ui, node->id, (nui_rect){bounds.width - 33, 4, 23, 23}, NUI_PATH_ICON_SETTINGS);
}

static void active_indicator(nui_context *ui, const char *page)
{
    uint32_t slot = labeled(ui, "Topluyo Alt Sekme İşareti");
    nui_handle indicator = slot ? ui->nodes[slot].id : 0;
    if (is(page, "sohbet")) {
        if (indicator) nui_set_visible(ui, indicator, 0);
        return;
    }
    const char *label_name = is(page, "dm") || is(page, "arkadaşlar") ? "Mesaj Sekmesi" :
        is(page, "profil") || is(page, "temalar") ? "Profil Sekmesi" :
        is(page, "keşfet") ? "Keşif Sekmesi" : is(page, "oluştur") ? "Oluşturma" : "Sunucu Sekmesi";
    const uint32_t selected = labeled(ui, label_name);
    nui_rect box;
    if (!selected || nui_bounds(ui, ui->nodes[selected].id, &box) != NUI_OK || box.width < 12) return;
    const nui_rect bar = {box.x + box.width * .27f, box.y - 2, box.width * .46f, 2};
    if (!indicator) {
        indicator = panel(ui, ui->nodes[ui->root].id, bar, ACCENT, 0, 1);
        if (indicator) nui_set_access_label(ui, indicator, "Topluyo Alt Sekme İşareti", sizeof("Topluyo Alt Sekme İşareti") - 1);
    } else {
        nui_place(ui, indicator, &bar);
        nui_set_visible(ui, indicator, 1);
    }
}

static void chat_controls(nui_context *ui, nui_rect list)
{
    const uint32_t back = labeled(ui, "Kanallara Dön"), composer = labeled(ui, "Sohbet İşlemleri");
    const uint32_t add = labeled(ui, "Ekleme"), input = labeled(ui, "İleti Kutusu"), send = labeled(ui, "Gönderme");
    if (back) {
        nui_place(ui, ui->nodes[back].id, &(nui_rect){list.x + 5, list.y + 7, 38, 38});
        nui_layer(ui, ui->nodes[back].id, 1, 0);
    }
    if (!composer || !add || !input || !send) return;
    nui_rect box;
    if (nui_bounds(ui, ui->nodes[composer].id, &box) != NUI_OK || box.width < 160) return;
    nui_place(ui, ui->nodes[add].id, &(nui_rect){0, 0, 42, 42});
    nui_place(ui, ui->nodes[input].id, &(nui_rect){49, 0, box.width - 106, 42});
    nui_place(ui, ui->nodes[send].id, &(nui_rect){box.width - 51, 0, 51, 42});
    nui_appearance style = ui->nodes[send].modern;
    for (size_t i = 0; i < 4; ++i) style.corner[i] = 20;
    nui_set_appearance(ui, ui->nodes[send].id, &style);
}

void topluyo_style_page(nui_document *document, const char *page, bool preview)
{
    nui_context *ui = nui_document_ui(document);
    if (!ui || !page || !*page) return;
    brand(ui, is(page, "sohbet"));
    tab(ui, "Sunucularım Sekmesi", is(page, "sunucular"), false);
    tab(ui, "Sunucum Sekmesi", is(page, "sunucum"), false);
    tab(ui, "Mesajlar Sekmesi", is(page, "dm"), false);
    tab(ui, "Arkadaşlar Sekmesi", is(page, "arkadaşlar"), false);
    tab(ui, "Sunucu Sekmesi", is(page, "sunucular") || is(page, "sunucum"), true);
    tab(ui, "Mesaj Sekmesi", is(page, "dm") || is(page, "arkadaşlar"), true);
    tab(ui, "Oluşturma", is(page, "oluştur"), true);
    tab(ui, "Keşif Sekmesi", is(page, "keşfet"), true);
    tab(ui, "Profil Sekmesi", is(page, "profil") || is(page, "temalar"), true);
    active_indicator(ui, page);
    const uint32_t search = labeled(ui, "Sunucu Arama");
    if (search) {
        const char *hint = is(page, "keşfet") ? "Topluluk keşfet..." :
            is(page, "dm") || is(page, "arkadaşlar") ? "Mesaj veya kişi ara..." : "Sunucu ara...";
        nui_set_placeholder(ui, ui->nodes[search].id, hint, (uint32_t)strlen(hint));
    }

    uint32_t slot = labeled(ui, "Ekran İçeriği");
    if (!slot) return;
    nui_node *list = &ui->nodes[slot];
    nui_rect bounds;
    if (nui_bounds(ui, list->id, &bounds) != NUI_OK || bounds.width < 140) return;
    if (is(page, "sohbet")) chat_controls(ui, bounds);
    color(ui, list->id, CANVAS, 0, 0);
    nui_layout_options layout = list->layout;
    layout.gap = 7;
    layout.padding = 0;
    nui_set_layout(ui, list->id, &layout);
    for (uint32_t child = list->first; child; child = ui->nodes[child].next)
        if (ui->nodes[child].kind == NUI_TEXT)
            row_card(ui, &ui->nodes[child], page, bounds.width, preview);
}

nui_status topluyo_press(nui_document *document, const char *name)
{
    nui_context *ui = nui_document_ui(document);
    if (!ui) return NUI_INVALID;
    uint32_t slot = labeled(ui, name);
    if (!slot || (ui->nodes[slot].modern.flags & NUI_HIDDEN)) return NUI_EMPTY;
    nui_rect box;
    nui_status status = nui_bounds(ui, ui->nodes[slot].id, &box);
    if (status != NUI_OK) return status;
    const float scale = ui->scale;
    nui_input click = {
        .action = NUI_POINTER_DOWN,
        .x = (box.x + box.width * .5f) * scale,
        .y = (box.y + box.height * .5f) * scale,
    };
    status = nui_document_input(document, &click);
    if (status != NUI_OK) return status;
    click.action = NUI_POINTER_UP;
    return nui_document_input(document, &click);
}

static bool contains_word(const char *title, const char *query)
{
    if (!*query) return true;
    const size_t length = strlen(query);
    for (const char *start = title; strlen(start) >= length; ++start) {
        size_t next = 0;
        while (next < length &&
               tolower((unsigned char)start[next]) == tolower((unsigned char)query[next])) ++next;
        if (next == length) return true;
    }
    return false;
}

void topluyo_search_cards(nui_document *document)
{
    nui_context *ui = nui_document_ui(document);
    uint32_t list = labeled(ui, "Ekran İçeriği"), search = labeled(ui, "Sunucu Arama");
    if (!list || !search || (ui->nodes[search].modern.flags & NUI_HIDDEN)) return;
    const char *query = ui->nodes[search].text;
    const char *filter = "";
    for (uint32_t i = 1; i < NUI_SLOTS; ++i)
        if (ui->nodes[i].id && is(ui->nodes[i].label, "Kart Filtresi") &&
            ui->nodes[i].modern.variant == NUI_PRIMARY) filter = ui->nodes[i].text;
    for (uint32_t row = ui->nodes[list].first; row; row = ui->nodes[row].next) {
        nui_node *card = &ui->nodes[row];
        const char *title = card->label;
        if (is(title, "Hızlı Erişim") || is(title, "Tümü") || is(title, "Toplulukların Buluşma Noktası")) continue;
        bool matches = contains_word(title, query);
        if (is(filter, "Okunmamış")) matches &= card->style.border == ACCENT;
        if (is(filter, "Sabitlenen")) matches &= is(title, "Deniz");
        if (is(filter, "Yazılım")) matches &= is(title, "Turkish Developers") || is(title, "Nopen Community");
        if (is(filter, "Oyun")) matches &= is(title, "Oyun Kulübü");
        if (is(filter, "Siber Güvenlik")) matches &= is(title, "Siber Güvenlik");
        if (is(filter, "Tasarım")) matches &= is(title, "Tasarım Atölyesi");
        nui_set_visible(ui, card->id, matches);
    }
}

enum topluyo_card_action topluyo_card_tap(nui_document *document, float pixel_x, float pixel_y,
                                         char value[NUI_ACCESS_LABEL_LIMIT + 1])
{
    nui_context *ui = nui_document_ui(document);
    if (!ui || ui->scale <= 0) return TOPLUYO_ACTION_NONE;
    float x = pixel_x / ui->scale, y = pixel_y / ui->scale;
    for (uint32_t i = 1; i < NUI_SLOTS; ++i) {
        nui_node *event = &ui->nodes[i];
        if (!event->id || event->kind != NUI_BUTTON) continue;
        nui_rect clip = event->clip;
        if (x < clip.x || y < clip.y || x >= clip.x + clip.width || y >= clip.y + clip.height) continue;
        const uint32_t group = event->parent;
        if (is(event->label, "Topluluğa Katıl") && group) {
            memcpy(value, ui->nodes[group].label, ui->nodes[group].label_bytes + 1);
            return TOPLUYO_ACTION_JOIN;
        }
        if (is(event->label, "Kanal Aç") && event->bytes <= NUI_ACCESS_LABEL_LIMIT) {
            memcpy(value, event->text, event->bytes + 1);
            return TOPLUYO_ACTION_CHANNEL;
        }
        if (!is(event->label, "Kart Filtresi")) continue;
        for (uint32_t child = ui->nodes[group].first; child; child = ui->nodes[child].next) {
            nui_appearance style = ui->nodes[child].modern;
            style.variant = child == i ? NUI_PRIMARY : NUI_SECONDARY;
            nui_set_appearance(ui, ui->nodes[child].id, &style);
        }
        topluyo_search_cards(document);
        return TOPLUYO_ACTION_NONE;
    }
    return TOPLUYO_ACTION_NONE;
}
