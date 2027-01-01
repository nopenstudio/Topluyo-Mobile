#include "topluyo_cards.h"
#include "nopenui/icon.h"
#include "internal.h"
#include "utf8.h"

#include <math.h>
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
    const uint32_t slot = nui_slot(ui, node);
    if (!slot) return;
    nui_style style = ui->nodes[slot].style;
    style.mask |= NUI_STYLE_BACKGROUND | NUI_STYLE_BORDER | NUI_STYLE_BORDER_WIDTH | NUI_STYLE_RADIUS;
    style.background = fill;
    style.border = border;
    style.border_width = border ? 1 : 0;
    style.radius = radius;
    nui_set_style(ui, node, &style);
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

static nui_handle icon(nui_context *ui, nui_handle parent, nui_rect box, enum nui_path_icon glyph)
{
    nui_handle control = element(ui, parent, NUI_PANEL, box);
    if (control) nui_set_icon_v1(ui, control, glyph);
    return control;
}

static void foreground(nui_context *ui, nui_handle control, uint32_t fg)
{
    const uint32_t slot = nui_slot(ui, control);
    if (!slot) return;
    nui_style style = ui->nodes[slot].style;
    style.mask |= NUI_STYLE_FOREGROUND;
    style.foreground = fg;
    nui_set_style(ui, control, &style);
}

static void pill(nui_context *ui, nui_handle parent, nui_rect box, const char *value,
                 uint32_t fill, uint32_t stroke, uint32_t foreground)
{
    nui_handle rounded = panel(ui, parent, box, fill, stroke, box.height * .5f);
    if (rounded) label(ui, rounded, (nui_rect){0, 0, box.width, box.height}, value, 13, foreground, true, true);
}

static nui_handle button(nui_context *ui, nui_handle parent, nui_rect box, const char *value,
                   const char *action, uint32_t variant)
{
    nui_handle control = element(ui, parent, NUI_BUTTON, box);
    if (!control) return 0;
    nui_set_text(ui, control, value, (uint32_t)strlen(value));
    nui_set_access_label(ui, control, action, (uint32_t)strlen(action));
    nui_set_style(ui, control, &(nui_style){.mask = NUI_STYLE_FONT_SIZE, .font_size = 13});
    nui_set_appearance(ui, control, &(nui_appearance){
        .version = NUI_MODERN_VERSION, .variant = variant,
        .flags = NUI_TEXT_FIT | NUI_TEXT_BOLD, .corner = {15, 15, 15, 15},
    });
    if (!*value && variant == NUI_GHOST) color(ui, control, 0, 0, 0);
    return control;
}

static void icon_button(nui_context *ui, nui_handle parent, nui_rect box, const char *action,
                        enum nui_path_icon glyph)
{
    const nui_handle control = button(ui, parent, box, "", action, NUI_GHOST);
    if (control) nui_set_icon_v1(ui, control, glyph);
}

static bool is(const char *a, const char *b) { return strcmp(a, b) == 0; }

#include "topluyo_images.inc"

static void local_image(nui_context *ui, nui_handle image, const char *asset, bool circle)
{
    if (!image || !asset) return;
    char name[NUI_ACCESS_LABEL_LIMIT + 1];
    const int bytes = snprintf(name, sizeof(name), "Yerel Görsel %d:%s", circle, asset);
    if (bytes > 0 && (size_t)bytes < sizeof(name)) nui_set_access_label(ui, image, name, (uint32_t)bytes);
}

static const char *person_photo(const char *name)
{
    static const struct { const char *name, *asset; } people[] = {
        {"Deniz", "deniz"}, {"Kerem", "kerem"}, {"Mert", "mert"}, {"Selin", "selin"},
        {"Seyit Talha", "seyit"}, {"Nopen Kurucusu", "seyit"}, {"Zeynep", "zeynep"}, {"NopenBot", "logo"},
    };
    for (size_t i = 0; i < sizeof(people) / sizeof(people[0]); ++i)
        if (is(name, people[i].name)) return people[i].asset;
    return NULL;
}

static const char *row_id(const char *line)
{
    const char *last = strrchr(line, '#');
    if (!last || last - line < 2 || last[-1] != '|' || last[-2] != ' ') return NULL;
    const char *id = last + 1;
    const size_t length = strspn(id, "0123456789");
    return length && length <= 19 && id[0] != '0' && !id[length] ? id : NULL;
}

static void live_button(nui_context *ui, nui_handle parent, nui_rect box, const char *text,
                        const char *action, const char *id, uint32_t variant)
{
    char target[NUI_ACCESS_LABEL_LIMIT + 1];
    if (!id) return;
    int bytes = snprintf(target, sizeof(target), "%s:%s", action, id);
    if (bytes > 0 && (size_t)bytes < sizeof(target)) button(ui, parent, box, text, target, variant);
}

struct community { const char *name, *description; enum nui_path_icon glyph; const char *unread; };

static const struct community communities[] = {
    {"Nopen Community", "Ortak vizyonlar, ortak sınırlar ve ortak gelişim.", NUI_PATH_ICON_TERMINAL, "7"},
    {"Destek", "Topluyo resmi destek sunucusu.", NUI_PATH_ICON_SMILE, "2"},
    {"Elraenn", "Oyun, yayın ve topluluk buluşmaları.", NUI_PATH_ICON_CHIP, ""},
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

static const char *community_art(const char *title)
{
    if (is(title, "Nopen Community")) return "nopen";
    if (is(title, "Destek")) return "logo";
    if (is(title, "Elraenn")) return "game";
    if (is(title, "Siber Güvenlik")) return "shield";
    if (is(title, "Turkish Developers")) return "code";
    return NULL;
}

static void chart(nui_context *ui, nui_handle row, float width)
{
    const unsigned char samples[24] = {13, 22, 29, 26, 19, 32, 27, 17, 24, 31, 47, 24,
                                      26, 36, 22, 27, 41, 30, 36, 48, 32, 40, 50, 56};
    float step = (width - 30) / 24, bar = step * .66f;
    for (size_t i = 0; i < sizeof(samples); ++i) {
        const float height = samples[i] * 1.08f;
        panel(ui, row, (nui_rect){15 + i * step, 101 - height, bar, height}, ACCENT, 0, 2);
    }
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

static void metrics(nui_context *ui, nui_handle row, float width, bool profile, char *live)
{
    static const char *const server_values[] = {"1.248", "42", "7", "3"};
    static const char *const server_names[] = {"Üye", "Çevrimiçi", "Oda", "İstek"};
    static const char *const profile_values[] = {"12", "24", "3", "42"};
    static const char *const profile_names[] = {"Sunucu", "Arkadaş", "Rozet", "DM"};
    const float cell = (width - 16) / 4;
    for (size_t i = 0; i < 4; ++i) {
        float x = 8 + cell * i;
        const char *number = profile ? profile_values[i] : server_values[i];
        if (live) {
            char *split = strchr(live, '|');
            if (split) *split = '\0';
            number = *live ? live : "—";
            live = split ? split + 1 : live + strlen(live);
        }
        label(ui, row, (nui_rect){x, 4, cell, 26}, number, 18, TEXT, true, true);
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
        const nui_handle action = button(ui, row, (nui_rect){12, y + 1, width - 24, 23}, names[i],
               i < 3 ? "Kanal Aç" : "Sesli Odaya Katıl", NUI_GHOST);
        color(ui, action, 0, 0, 0);
        foreground(ui, action, 0);
        label(ui, row, (nui_rect){22, y + 1, width - 60, 23}, names[i], 13, TEXT, false, false);
        icon(ui, row, (nui_rect){width - 27, y + 6, 12, 12}, NUI_PATH_ICON_CHEVRON_RIGHT);
    }
}

static void quick_access(nui_context *ui, nui_handle row, float width, bool preview)
{
    const char *people[] = {"Deniz", "Mert", "Zeynep", "Kerem", "Selin"};
    char titles[5][NUI_ACCESS_LABEL_LIMIT + 1] = {{0}};
    const char *ids[5] = {0};
    size_t count = 5;
    if (!preview) {
        count = 0;
        const uint32_t slot = nui_slot(ui, row);
        for (uint32_t next = slot ? ui->nodes[slot].next : 0; next && count < 5; next = ui->nodes[next].next) {
            const char *raw = ui->nodes[next].text;
            const char *separator = strstr(raw, " · ");
            const char *id = row_id(raw);
            if (!id || !separator || separator == raw || separator - raw > NUI_ACCESS_LABEL_LIMIT) continue;
            ids[count] = id;
            memcpy(titles[count], raw, (size_t)(separator - raw));
            people[count] = titles[count];
            ++count;
        }
    }
    const uint32_t colors[] = {0x37234eff, 0x193044ff, 0x4c243cff, 0x24423fff, 0x3a284eff};
    label(ui, row, (nui_rect){2, 0, width - 6, 22}, "Hızlı Erişim", 15, TEXT, true, false);
    const float size = fminf(58, width / 6.2f);
    const float cell = (width - 12) / 5;
    for (size_t i = 0; i < count; ++i) {
        const float x = 6 + cell * (i + .5f) - size / 2;
        nui_handle avatar = panel(ui, row, (nui_rect){x, 24, size, size}, colors[i], BORDER, size / 2);
        icon(ui, avatar, (nui_rect){size * .23f, size * .23f, size * .54f, size * .54f}, NUI_PATH_ICON_USER);
        if (preview) {
            local_image(ui, avatar, person_photo(people[i]), true);
            panel(ui, row, (nui_rect){x + size - 7, 20 + size - 8, 9, 9}, ONLINE, CANVAS, 4.5f);
        }
        label(ui, row, (nui_rect){6 + cell * i, 27 + size, cell, 21}, people[i], 12, TEXT, true, true);
        const nui_handle target = panel(ui, row, (nui_rect){6 + cell * i, 24, cell, size + 24}, 0, 0, 0);
        if (!target) continue;
        nui_set_access_label(ui, target, people[i], (uint32_t)strlen(people[i]));
        if (preview) button(ui, target, (nui_rect){0, 0, cell, size + 24}, "", "Önizleme DM", NUI_GHOST);
        else live_button(ui, target, (nui_rect){0, 0, cell, size + 24}, "", "DM Aç", ids[i], NUI_GHOST);
    }
}

static void banner(nui_context *ui, nui_handle row, float width, float height)
{
    /* The landscape is built from retained SDF fields. Foreground text sits
     * above the dark scrim and stays clear when the surface is resized. */
    color(ui, row, 0x2b1037ff, BORDER, 12);
    nui_set_appearance(ui, row, &(nui_appearance){
        .version = NUI_MODERN_VERSION, .flags = NUI_ROUND_CLIP, .corner = {12, 12, 12, 12},
    });
    const float sun = fminf(162, width * .40f), sun_x = width * .60f;
    const nui_handle eclipse = panel(ui, row, (nui_rect){sun_x, 24, sun, sun}, 0xed3effff, 0, sun / 2);
    nui_glow(ui, eclipse, 0xe12cfdff, 24);
    panel(ui, row, (nui_rect){sun_x + 2, 26, sun - 4, sun - 4}, 0x30123cff, 0, sun / 2 - 2);
    for (unsigned i = 0; i < 88; ++i) {
        const float f = (float)i / 88.f, x = width * f, w = width / 88.f + 1;
        const float hill = height - 33 - 16 * sinf(f * 3.9f) - 11 * sinf(f * 9.4f) + 4 * sinf(f * 24.f);
        const float ridge = height - 15 + 8 * sinf(f * 12.0f + 1.2f) - 5 * f;
        panel(ui, row, (nui_rect){x, hill, w, height + 4 - hill}, 0x1b112bff, 0, 2);
        panel(ui, row, (nui_rect){x, ridge - 2, w, 6}, 0x5d196dff, 0, 2);
        panel(ui, row, (nui_rect){x, ridge, w, 2}, 0xe632f6ff, 0, 1);
    }
    panel(ui, row, (nui_rect){1, 1, width - 2, height - 1}, 0x080a10cc, 0, 11);
    label(ui, row, (nui_rect){23, 17, width - 46, 38}, "Toplulukların", 23, TEXT, true, false);
    label(ui, row, (nui_rect){23, 44, width - 46, 38}, "Buluşma Noktası", 23, TEXT, true, false);
    label(ui, row, (nui_rect){23, 79, width - 47, 21},
          "İlgi alanlarına uygun sunuculara katıl,", 13, MUTED, false, false);
    label(ui, row, (nui_rect){23, 98, width - 47, 21}, "topluluğunu büyüt.", 13, MUTED, false, false);
}

static void discovery_banner(nui_context *ui)
{
    const uint32_t slot = labeled(ui, "Keşif Afişi");
    if (!slot || ui->nodes[slot].modern.flags & NUI_HIDDEN) return;
    const nui_handle card = ui->nodes[slot].id;
    nui_rect box;
    if (nui_bounds(ui, card, &box) != NUI_OK || box.width < 150) return;
    ui->nodes[slot].kind = NUI_PANEL;
    const uint32_t heading = labeled(ui, "Keşif Başlığı"), existing = labeled(ui, "Keşif Afişi Çizimi");
    if (heading) nui_set_visible(ui, ui->nodes[heading].id, 0);
    if (existing && fabsf(ui->nodes[existing].position.width - box.width) < .01f &&
        fabsf(ui->nodes[existing].position.height - box.height) < .01f) return;
    if (existing) nui_node_destroy(ui, ui->nodes[existing].id);
    const nui_handle art = panel(ui, card, (nui_rect){0, 0, box.width, box.height}, CARD, BORDER, 12);
    if (!art) return;
    nui_set_access_label(ui, art, "Keşif Afişi Çizimi", sizeof("Keşif Afişi Çizimi") - 1);
    banner(ui, art, box.width, box.height);
    if (box.height >= 120) local_image(ui, art, "discover-cover", false);
}

static void chat_message(nui_context *ui, nui_handle row, float width,
                         const char *title, const char *body, bool preview)
{
    const bool founder = preview && is(title, "Nopen Kurucusu");
    const bool developer = preview && is(title, "Mert");
    const bool bot = preview && is(title, "NopenBot");
    const bool last = preview && is(title, "Zeynep");
    const float y = bot ? 21 : 0;
    if (bot) {
        panel(ui, row, (nui_rect){62, 9, 2, 20}, BORDER, 0, 1);
        panel(ui, row, (nui_rect){62, 8, 11, 2}, BORDER, 0, 1);
        label(ui, row, (nui_rect){78, 0, width - 89, 19}, "Mert adlı kullanıcıya yanıt", 12, MUTED, false, false);
    }
    nui_handle avatar = panel(ui, row, (nui_rect){11, y + 5, 43, 43},
        bot ? STRONG : founder ? 0x332547ff : developer ? 0x1b2e48ff : 0x3b293dff, BORDER, 10);
    icon(ui, avatar, (nui_rect){8, 8, 27, 27}, bot ? NUI_PATH_ICON_SMILE : NUI_PATH_ICON_USER);
    if (preview) local_image(ui, avatar, person_photo(title), developer || last);
    const char *role = founder ? "Kurucu" : developer ? "Geliştirici" : bot ? "BOT" : "";
    const char *time = founder ? "22:41" : developer || bot ? "22:42" : last ? "22:44" : "";
    const float name_width = founder ? 121 : developer ? 44 : bot ? 82 : width - 120;
    const float role_width = founder ? 62 : developer ? 80 : 42;
    const float x = 66;
    label(ui, row, (nui_rect){x, y + 3, name_width, 24}, title, 15, TEXT, true, false);
    if (*role)
        pill(ui, row, (nui_rect){x + name_width + 5, y + 5, role_width, 20}, role,
             developer ? 0x174347ff : 0x442255ff, 0, developer ? 0x5eead4ff : TEXT);
    label(ui, row, (nui_rect){width - 46, y + 3, 38, 24}, time, 11, MUTED, false, true);
    const char *first = founder ? "Yeni mobil istemci tasarımını sadeleştirdik," :
        last ? "Anlık bildirim de geliyorsa artık mesaj" : body;
    const char *second = founder ? "gereksiz parlamaları attık." :
        last ? "kaçırma derdi biter :)" : "";
    label(ui, row, (nui_rect){x, y + 31, width - x - 10, 22}, first, 14, TEXT, false, false);
    label(ui, row, (nui_rect){x, y + 53, width - x - 10, 22}, second, 14, TEXT, false, false);
}

static void live_avatar(nui_context *ui, nui_handle panel, bool preview, bool circular, const char *id)
{
    if (preview || !panel) return;
    char name[NUI_ACCESS_LABEL_LIMIT + 1];
    const int bytes = snprintf(name, sizeof(name), "%s:%s",
                               circular ? "Topluyo Daire Görsel" : "Topluyo Kare Görsel", id ? id : "");
    if (bytes > 0 && (size_t)bytes < sizeof(name)) nui_set_access_label(ui, panel, name, (uint32_t)bytes);
}

static void code_reaction(nui_context *ui, nui_handle row, float x, enum nui_path_icon glyph, const char *count)
{
    const nui_handle reaction = panel(ui, row, (nui_rect){x, 65, 46, 23}, CARD, BORDER, 11);
    icon(ui, reaction, (nui_rect){6, 5, 13, 13}, glyph);
    label(ui, reaction, (nui_rect){24, 1, 17, 21}, count, 12, TEXT, true, true);
}

#include "topluyo_reference_rows.inc"

static void row_card(nui_context *ui, nui_node *item, const char *page, float width, bool preview)
{
    char source[NUI_TEXT_LIMIT + 1];
    memcpy(source, item->text, item->bytes + 1u);
    const bool record = is(page, "sunucular") || is(page, "keşfet") || is(page, "dm") ||
        is(page, "arkadaşlar") || is(page, "kanallar") || is(page, "sunucum") || is(page, "profil");
    const char *id = !preview && record ? row_id(source) : NULL;
    if (id) source[id - source - 3] = '\0';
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
    const bool chat_header = chat && (title[0] == '#' || (title[0] == '@' && title[1] == ' '));
    const bool chat_code = chat && preview && is(title, "Kod örneği");
    const bool voice = chat && preview && is(title, "Sesli Sohbet");
    const bool quick = dm && is(title, "Hızlı Erişim");
    const bool filters = is(title, "Tümü") && (dm || discover);
    const bool stats = is(page, "sunucum") && is(title, "Etkinlik (Son 24 Saat)") && preview;
    const bool server_summary = is(page, "sunucum") && is(title, "Nopen Community") && preview;
    const bool profile_metrics = is(page, "profil") &&
        (is(title, "Önizleme Profil Ölçümleri") || is(title, "Profil Ölçümleri"));
    const bool live_server_metrics = !preview && is(page, "sunucum") && is(title, "Sunucu Ölçümleri");
    const bool channel_list = is(page, "sunucum") && is(title, "Kanallar") && preview;
    const bool roles = is(page, "profil") && is(title, "Rozetler") && preview;
    const bool profile_summary = is(page, "profil") && body[0] == '@';
    const bool section_heading = is(page, "profil") && is(title, "Bağlı Topluluklar") && !preview;
    const bool profile_groups = is(page, "profil") && is(title, "Bağlı Topluluklar") && preview;
    const bool management = is(page, "sunucum") && is(title, "Üyeler");
    const bool pair = (is(page, "profil") && is(title, "Profili Düzenle")) ||
                      (is(page, "sunucum") && is(title, "Sunucuyu Yönet"));
    const struct community *entry = directory && preview ? community(title) : NULL;
    const char *badge = entry && !discover ? entry->unread : "";
    if (dm && preview && is(title, "Mert")) badge = "3";
    if (dm && preview && is(title, "Zeynep")) badge = "1";
    char read_time[6] = {0}, read_badge[8] = {0};
    if (dm && !preview) {
        char *metadata = NULL;
        for (char *found = strstr(body, " |@"); found; found = strstr(found + 3, " |@"))
            metadata = found;
        char *split = metadata ? strrchr(metadata + 3, '|') : NULL;
        if (split) {
            if (split - metadata >= 19) memcpy(read_time, metadata + 14, 5);
            const char *digits = split + 1;
            const size_t count = strspn(digits, "0123456789");
            if (count && digits[count] == '\0' && digits[0] != '0') {
                if (count > 2) memcpy(read_badge, "99+", 4);
                else memcpy(read_badge, digits, count);
                badge = read_badge;
            }
            *metadata = '\0';
        }
    }
    const bool tall = ui->height >= ui->width * 1.62f;
    float height = channel_list ? 161 : quick ? 109 : filters || pair ? 40 : stats ? 115 :
                   server_summary ? 121 : management ? 79 : profile_metrics ? 68 : roles ? 96 :
                   profile_summary ? (tall ? 178 : 76) : profile_groups ? 208 : section_heading ? 32 :
                   chat_code ? 110 : voice ? 53 : chat && preview && is(title, "NopenBot") ? 92 :
                   directory ? discover ? 63 : 89 : dm ? 63 : friends ? 58 :
                   chat ? (preview && !chat_header ? 78 : 58) : 56;
    const nui_handle row = item->id;
    /* Preserve the lexical label after converting the document-owned leaf. */
    if (title_length <= NUI_ACCESS_LABEL_LIMIT) nui_set_access_label(ui, row, title, (uint32_t)title_length);
    nui_set_text(ui, row, "", 0);
    item->kind = NUI_PANEL;
    nui_set_layout(ui, row, &(nui_layout_options){.height = height});
    nui_set_appearance(ui, row, &(nui_appearance){
        .version = NUI_MODERN_VERSION, .flags = NUI_ROUND_CLIP, .corner = {12, 12, 12, 12},
    });
    color(ui, row, filters || quick || chat ? 0 : CARD, filters || quick || chat ? 0 : *badge && (!dm || !preview) ? ACCENT : BORDER, 12);
    if (reference_content(ui, row, page, title, body, width, preview, id)) return;
    if (quick) {
        quick_access(ui, row, width, preview);
    } else if (filters) {
        const char *const dm_filters[] = {"Tümü", "Okunmamış", "Sabitlenen"};
        const char *const discover_filters[] = {"Tümü", "Yazılım", "Oyun", "Siber Güvenlik", "Tasarım"};
        horizontal_words(ui, row, width, dm ? dm_filters : discover_filters, dm ? 3 : 5, true);
    } else if (server_summary) {
        const nui_handle mark = panel(ui, row, (nui_rect){15, 12, 52, 52}, ICON_BG, BORDER, 12);
        label(ui, mark, (nui_rect){0, 0, 52, 52}, "N", 35, TEXT, true, true);
        local_image(ui, mark, "nopen", false);
        const nui_handle cover = panel(ui, row, (nui_rect){width * .73f, 1, width * .27f - 1, 65}, 0x201526ff, 0, 10);
        local_image(ui, cover, "server-cover", false);
        panel(ui, row, (nui_rect){81, 13, 1, 51}, BORDER, 0, 0);
        label(ui, row, (nui_rect){97, 14, width - 119, 27}, title, 18, TEXT, true, false);
        label(ui, row, (nui_rect){97, 43, width - 119, 22},
              "Topluluğunu yönet ve etkinliği izle.", 12, MUTED, false, false);
        panel(ui, row, (nui_rect){14, 73, width - 28, 1}, BORDER, 0, 0);
        const nui_handle counts = panel(ui, row, (nui_rect){0, 75, width, 46}, 0, 0, 0);
        metrics(ui, counts, width, false, NULL);
    } else if (profile_metrics || live_server_metrics) {
        metrics(ui, row, width, profile_metrics, body);
    } else if (channel_list) {
        channels(ui, row, width);
    } else if (roles) {
        const char *const badges[] = {"Kurucu", "Topluluk Lideri", "Geliştirici", "Erken Üye"};
        const uint32_t fills[] = {0x442255ff, 0x1e3953ff, 0x174347ff, 0x53421eff};
        icon(ui, row, (nui_rect){13, 13, 18, 18}, NUI_PATH_ICON_PLUS);
        label(ui, row, (nui_rect){41, 6, width - 54, 28}, title, 18, TEXT, true, false);
        float cell = (width - 20) / 4;
        for (size_t i = 0; i < 4; ++i)
            pill(ui, row, (nui_rect){10 + i * cell, 54, cell - 5, 29}, badges[i], fills[i], 0, TEXT);
    } else if (profile_summary) {
        const float side = tall ? fminf(106, width * .27f) : 50;
        const float y = tall ? 14 : 13;
        nui_handle avatar = panel(ui, row, (nui_rect){14, y, side, side}, 0x322348ff, BORDER, 12);
        icon(ui, avatar, (nui_rect){side * .2f, side * .2f, side * .6f, side * .6f}, NUI_PATH_ICON_USER);
        if (preview) local_image(ui, avatar, "seyit", false);
        else live_avatar(ui, avatar, false, false, NULL);
        panel(ui, row, (nui_rect){side + 3, y + side - 12, 12, 12}, ONLINE, CANVAS, 6);
        char *bio = strstr(body, " · ");
        if (bio) { *bio = 0; bio += strlen(" · "); }
        const float x = side + 29, info = width - x - 16;
        label(ui, row, (nui_rect){x, 13, info, tall ? 32 : 24}, title, tall ? 22 : 18, TEXT, true, false);
        label(ui, row, (nui_rect){x, tall ? 46 : 35, info, 21}, body, 14, MUTED, false, false);
        if (bio && tall) {
            char *line = strchr(bio, ',');
            if (line) { *line = 0; ++line; if (*line == ' ') ++line; }
            label(ui, row, (nui_rect){x, 68, info, 21}, bio, 13, MUTED, false, false);
            if (line) label(ui, row, (nui_rect){x, 90, info, 21}, line, 12, MUTED, false, false);
        }
    } else if (section_heading) {
        color(ui, row, 0, 0, 0);
        label(ui, row, (nui_rect){2, 3, width - 4, 26}, title, 16, TEXT, true, false);
    } else if (profile_groups) {
        const char *const names[] = {"Nopen Community", "Siber Güvenlik", "Turkish Developers", "Destek"};
        icon(ui, row, (nui_rect){14, 10, 21, 21}, NUI_PATH_ICON_GRID);
        label(ui, row, (nui_rect){43, 5, width - 56, 32}, title, 18, TEXT, true, false);
        for (size_t i = 0; i < 4; ++i) {
            const struct community *entry = community(names[i]);
            const float y = 43 + i * 40;
            if (i) panel(ui, row, (nui_rect){12, y - 4, width - 24, 1}, BORDER, 0, 0);
            const nui_handle badge = panel(ui, row, (nui_rect){13, y, 33, 33}, ICON_BG, 0, 7);
            icon(ui, badge, (nui_rect){5, 5, 23, 23}, entry->glyph);
            if (!i) label(ui, badge, (nui_rect){0, 0, 33, 33}, "N", 23, TEXT, true, true);
            local_image(ui, badge, community_art(names[i]), false);
            panel(ui, row, (nui_rect){56, y, 1, 33}, BORDER, 0, 0);
            label(ui, row, (nui_rect){67, y - 2, width - 111, 19}, names[i], 14, TEXT, true, false);
            label(ui, row, (nui_rect){67, y + 16, width - 111, 17}, entry->description, 10, MUTED, false, false);
            icon(ui, row, (nui_rect){width - 26, y + 7, 15, 15}, NUI_PATH_ICON_CHEVRON_RIGHT);
            button(ui, row, (nui_rect){3, y-2, width-6, 39}, names[i], "Önizleme Sunucusu", NUI_GHOST);
            const uint32_t hit = ui->nodes[nui_slot(ui,row)].last;
            color(ui, ui->nodes[hit].id, 0, 0, 0);
            foreground(ui, ui->nodes[hit].id, 0);
        }
    } else if (pair) {
        const float cell = (width - 20) / 2;
        button(ui, row, (nui_rect){7, 3, cell, 34}, "Sunucuyu Yönet", "Menü:sunucu yönet", NUI_PRIMARY);
        button(ui, row, (nui_rect){13 + cell, 3, cell, 34}, "Davet Bağlantısı", "Menü:davet paylaş", NUI_SECONDARY);
    } else if (management) {
        color(ui, row, 0, 0, 0);
        float half = (width - 8) * .5f;
        nui_handle members = panel(ui, row, (nui_rect){0, 0, half, height}, CARD, BORDER, 12);
        nui_handle moderation = panel(ui, row, (nui_rect){half + 8, 0, half, height}, CARD, BORDER, 12);
        icon(ui, members, (nui_rect){13, 8, 22, 22}, NUI_PATH_ICON_USER);
        icon(ui, moderation, (nui_rect){13, 8, 21, 21}, NUI_PATH_ICON_SHIELD);
        label(ui, members, (nui_rect){45, 5, half - 53, 28}, "Üyeler", 16, TEXT, true, false);
        label(ui, moderation, (nui_rect){45, 5, half - 53, 28}, "Moderasyon", 16, TEXT, true, false);
        if (preview) {
            const char *const faces[] = {"deniz", "mert", "zeynep"};
            for (unsigned i = 0; i < sizeof(faces) / sizeof(faces[0]); ++i) {
                const nui_handle face = panel(ui, members, (nui_rect){21 + 30 * i, 37, 34, 34}, CARD, BORDER, 17);
                local_image(ui, face, faces[i], true);
            }
            pill(ui, members, (nui_rect){111, 37, 34, 34}, "+99", 0x343a4bff, BORDER, TEXT);
            pill(ui, moderation, (nui_rect){(half - 145) * .5f, 37, 145, 29}, "3 bekleyen rapor",
                 0x3d3219ff, 0x80692cff, 0xf4c452ff);
        } else {
            label(ui, members, (nui_rect){12, 36, half - 24, 20}, "Üye özeti", 13, MUTED, false, false);
            label(ui, moderation, (nui_rect){12, 36, half - 24, 20}, "Henüz veri yok", 13, MUTED, false, false);
        }
    } else if (chat_header) {
        label(ui, row, (nui_rect){56, 5, width - 120, 27}, title, 21, TEXT, true, false);
        panel(ui, row, (nui_rect){57, 37, 8, 8}, ONLINE, 0, 4);
        label(ui, row, (nui_rect){72, 31, width - 131, 22}, body, 13, MUTED, false, false);
        icon_button(ui, row, (nui_rect){width - 81, 4, 36, 40}, "Menü:sesli sohbet", NUI_PATH_ICON_PHONE);
        icon_button(ui, row, (nui_rect){width - 42, 4, 36, 40}, "Menü:sohbet arama", NUI_PATH_ICON_SEARCH);
    } else if (chat_code) {
        const float inset = 66, code_width = width - inset - 6;
        const float step = (code_width - 36) / 29;
        const nui_handle code = panel(ui, row, (nui_rect){inset, 0, code_width, 59}, CARD, BORDER, 9);
        label(ui, code, (nui_rect){6, 6, 20, 21}, "1", 12, MUTED, false, true);
        label(ui, code, (nui_rect){6, 31, 20, 21}, "2", 12, MUTED, false, true);
        panel(ui, code, (nui_rect){29, 9, 1, 41}, BORDER, 0, 0);
        label(ui, code, (nui_rect){36, 6, step * 4, 22}, "kat", 14, 0xf472b6ff, true, false);
        label(ui, code, (nui_rect){36 + step * 4, 6, step * 11, 22}, "\"topluyo\".", 14, 0xfb923cff, false, false);
        label(ui, code, (nui_rect){36, 31, step * 19, 22}, "\"Merhaba Topluyo!\"", 14, 0xfb923cff, false, false);
        label(ui, code, (nui_rect){36 + step * 19, 31, step * 3, 22}, ">>", 14, 0xffffffffu, true, false);
        label(ui, code, (nui_rect){36 + step * 22, 31, step * 7, 22}, "yanıtla.", 14, TEXT, false, false);
        code_reaction(ui, row, inset, NUI_PATH_ICON_PULSE, "4");
        code_reaction(ui, row, inset + 52, NUI_PATH_ICON_CHARGING, "3");
    } else if (voice) {
        color(ui, row, CARD, BORDER, 18);
        panel(ui, row, (nui_rect){16, 19, 9, 9}, ONLINE, 0, 4.5f);
        const bool wide = width >= 360;
        button(ui, row, (nui_rect){30, 7, width - (wide ? 230 : 114), 32}, "Sesli Sohbet · 4 kişi",
               "Sesli Oda Ayrıntısı", NUI_GHOST);
        if (wide) {
            const char *const faces[] = {"seyit", "mert", "zeynep", "deniz"};
            panel(ui, row, (nui_rect){width - 223, 10, 1, 33}, BORDER, 0, 0);
            for (unsigned i = 0; i < sizeof(faces) / sizeof(faces[0]); ++i) {
                const nui_handle face = panel(ui, row, (nui_rect){width - 207 + i * 26, 10, 29, 29}, CARD, BORDER, 15);
                local_image(ui, face, faces[i], true);
            }
        }
        button(ui, row, (nui_rect){width - 75, 8, 63, 31}, "Katıl", "Sesli Odaya Katıl", NUI_PRIMARY);
    } else if (chat) {
        chat_message(ui, row, width, title, body, preview);
    } else if (directory || dm || friends) {
        const float side = directory ? (discover ? 45 : 55) : dm ? 43 : 34;
        const float avatar_y = (height - side) * .5f;
        if (friends && preview) {
            const unsigned accent = is(title, "Elraenn") ? 0 : is(title, "Mert") ? 1 : is(title, "Zeynep") ? 2 : 3;
            reference_avatar(ui, row, 12, avatar_y, side, accent);
            icon(ui, row, (nui_rect){width - 45, 19, 20, 20}, NUI_PATH_ICON_DOCUMENT);
        } else {
            nui_handle avatar = panel(ui, row, (nui_rect){12, avatar_y, side, side},
                entry && entry->glyph == NUI_PATH_ICON_SMILE ? STRONG : ICON_BG, BORDER, dm || friends ? side * .5f : 10);
            if (preview && is(title, "Nopen Community")) {
                label(ui, avatar, (nui_rect){5, 0, side - 10, side}, "N", side * .76f, TEXT, true, true);
                panel(ui, avatar, (nui_rect){side * .71f, side * .20f, side * .085f, side * .60f},
                      0xe3363fff, 0, 1.2f);
            } else {
                icon(ui, avatar, (nui_rect){7, 7, side - 14, side - 14},
                     entry ? entry->glyph : directory ? NUI_PATH_ICON_GRID : NUI_PATH_ICON_USER);
            }
            if (preview && (dm || friends)) local_image(ui, avatar, person_photo(title), true);
            else if (preview) local_image(ui, avatar, community_art(title), false);
            else live_avatar(ui, avatar, preview, dm || friends, id);
        }
        const bool friend_online = friends && !strncmp(body, "Çevrimiçi", sizeof("Çevrimiçi") - 1);
        if ((preview && dm) || friend_online)
            panel(ui, row, (nui_rect){12 + side - 8, (height + side) * .5f - 9, 9, 9}, ONLINE, CANVAS, 4.5f);
        const float ruler = side + (directory ? 22 : 18);
        panel(ui, row, (nui_rect){ruler, 10, 1, height - 20}, BORDER, 0, 0);
        float x = ruler + 13;
        const char *time = read_time;
        if (dm && preview) {
            time = is(title, "Deniz") ? "14:27" : is(title, "Mert") ? "13:50" :
                is(title, "Zeynep") ? "12:16" : is(title, "Kerem") ? "10:42" :
                is(title, "Selin") ? "Dün 21:07" : "";
        }
        label(ui, row, (nui_rect){width - 74, 4, 66, 18}, time, 11, MUTED, false, true);
        float end = discover ? 66 : *time ? 72 : *badge ? 42 : directory ? 30 : 14;
        label(ui, row, (nui_rect){x, directory && !discover ? 8 : 5, width - x - end, 24},
              title, directory ? 17 : 15, TEXT, true, false);
        if (directory && entry) {
            label(ui, row, (nui_rect){x, directory && !discover ? 31 : 26, width - x - end, 19},
                  entry->description, 12, MUTED, false, false);
        }
        float baseline = directory ? !discover ? 55 : 44 : 32;
        if (directory && *body) {
            panel(ui, row, (nui_rect){x, baseline + 5, 7, 7}, ONLINE, 0, 3.5f);
            x += 13;
        }
        label(ui, row, (nui_rect){x, baseline, width - x - end, 18}, body, directory ? 12 : 13,
              friend_online ? ONLINE : MUTED, false, false);
        if (discover && preview)
            button(ui, row, (nui_rect){width - 61, 18, 52, 26}, "Katıl", "Topluluğa Katıl", NUI_PRIMARY);
        else if (discover && id)
            live_button(ui, row, (nui_rect){width - 61, 18, 52, 26}, "Katıl", "Topluluğa Katıl", id, NUI_PRIMARY);
        else if (*badge)
            pill(ui, row, (nui_rect){width - 38, *time ? 31 : (height - 21) * .5f, 26, 21}, badge, STRONG, 0, TEXT);
        else if (directory) icon(ui, row, (nui_rect){width - 23, (height - 16) * .5f, 16, 16}, NUI_PATH_ICON_CHEVRON_RIGHT);
        if (is(page, "sunucular")) {
            if (preview) button(ui, row, (nui_rect){0, 0, width, height}, "", "Önizleme Sunucusu", NUI_GHOST);
            else live_button(ui, row, (nui_rect){0, 0, width, height}, "", "Sunucu Aç", id, NUI_GHOST);
        }
        if (dm || friends) {
            if (preview) button(ui, row, (nui_rect){0, 0, width, height}, "", "Önizleme DM", NUI_GHOST);
            else live_button(ui, row, (nui_rect){0, 0, width, height}, "", "DM Aç", id, NUI_GHOST);
            if (preview && is(title, "Deniz")) {
                const nui_handle pin = panel(ui, row, (nui_rect){0, 0, 0, 0}, 0, 0, 0);
                if (pin) nui_set_access_label(ui, pin, "Sabit İleti", sizeof("Sabit İleti") - 1);
            }
        }
    } else if ((is(page, "kanallar") || is(page, "sunucum")) && !strncmp(title, "# ", 2)) {
        if (is(page, "kanallar")) {
            reference_row(ui, row, 41, true);
            icon(ui, row, (nui_rect){13, 11, 17, 17}, NUI_PATH_ICON_GRID);
            if (preview && *body) pill(ui, row, (nui_rect){width - 39, 11, 27, 20}, body, STRONG, 0, TEXT);
            if (preview && is(title, "# geliştirme")) color(ui, row, CARD, 0x763586ff, 12);
            label(ui, row, (nui_rect){40, 4, width - 94, 33}, title, 14, TEXT,
                  preview && is(title, "# geliştirme"), false);
            if (preview) button(ui, row, (nui_rect){0, 0, width, 41}, title, "Kanal Aç", NUI_GHOST);
            else live_button(ui, row, (nui_rect){0, 0, width, 41}, title, "Kanal Aç", id, NUI_GHOST);
            const uint32_t hit = ui->nodes[nui_slot(ui, row)].last;
            color(ui, ui->nodes[hit].id, 0, 0, 0);
            foreground(ui, ui->nodes[hit].id, 0);
            if (!*body) icon(ui, row, (nui_rect){width - 29, 13, 13, 13}, NUI_PATH_ICON_CHEVRON_RIGHT);
            return;
        }
        if (preview) button(ui, row, (nui_rect){9, 4, width - 18, height - 8}, title, "Kanal Aç", NUI_GHOST);
        else live_button(ui, row, (nui_rect){9, 4, width - 18, height - 8}, title, "Kanal Aç", id, NUI_GHOST);
        icon(ui, row, (nui_rect){width - 26, (height - 14) * .5f, 14, 14}, NUI_PATH_ICON_CHEVRON_RIGHT);
    } else {
        label(ui, row, (nui_rect){13, 7, width - 26, 25}, title, 16, TEXT, true, false);
        label(ui, row, (nui_rect){13, 32, width - 26, 17}, body, 12, MUTED, false, false);
        if (stats) chart(ui, row, width);
    }
}

static void tab(nui_context *ui, const char *name, bool selected)
{
    const uint32_t slot = labeled(ui, name);
    if (!slot) return;
    nui_node *control = &ui->nodes[slot];
    nui_appearance style = control->modern;
    style.flags |= NUI_TEXT_BOLD;
    style.variant = selected ? NUI_PRIMARY : NUI_SECONDARY;
    for (size_t i = 0; i < 4; ++i) style.corner[i] = 17;
    nui_set_appearance(ui, control->id, &style);
    nui_set_style(ui, control->id, &(nui_style){
        .mask = NUI_STYLE_FOREGROUND | NUI_STYLE_FONT_SIZE,
        .foreground = selected ? TEXT : MUTED,
        .font_size = 15,
    });
}

#include "topluyo_primary_layout.inc"

static void brand(nui_context *ui, const char *page, bool preview)
{
    const uint32_t slot = labeled(ui, "Marka Adı");
    if (!slot) return;
    nui_node *node = &ui->nodes[slot];
    const bool hidden = is(page, "giriş") || is(page, "sohbet") || detail_page(page);
    nui_set_visible(ui, node->id, !hidden);
    if (hidden) return;
    nui_rect bounds;
    if (nui_bounds(ui, node->id, &bounds) != NUI_OK || bounds.width < 150 || bounds.height < 20) return;
    const uint32_t divider = labeled(ui, "Marka Bölüm Adı");
    const uint32_t live = labeled(ui, "Canlı Durum Noktası");
    if (node->kind == NUI_PANEL && divider && live &&
        fabsf(ui->nodes[divider].position.width - fmaxf(28, bounds.width - 261)) < .01f) {
        nui_set_visible(ui, ui->nodes[divider].id, is(page, "keşfet") || is(page, "profil"));
        const uint32_t title = labeled(ui, "Marka Sayfa Metni");
        if (title) {
            const char *mode = is(page, "profil") ? "Profil" : "Keşfet";
            nui_set_text(ui, ui->nodes[title].id, mode, (uint32_t)strlen(mode));
        }
        const uint32_t notices = labeled(ui, "Menü:bildirimler"), friends = labeled(ui, "Menü:arkadaş");
        const uint32_t plus = labeled(ui, "Marka Artı İşareti");
        if (notices) nui_set_visible(ui, ui->nodes[notices].id, !is(page,"profil"));
        if (friends) nui_set_visible(ui, ui->nodes[friends].id, !is(page,"profil"));
        if (plus) nui_set_visible(ui, ui->nodes[plus].id, !is(page,"profil"));
        nui_set_visible(ui, ui->nodes[live].id, !preview);
        const uint32_t create = labeled(ui, "Oluştur Bölüm Adı");
        if (create) nui_set_visible(ui, ui->nodes[create].id, is(page, "oluştur"));
        return;
    }
    while (node->first) nui_node_destroy(ui, ui->nodes[node->first].id);
    const float size = fminf(38, bounds.height);
    nui_set_text(ui, node->id, "", 0);
    nui_set_icon_v1(ui, node->id, NUI_PATH_ICON_COUNT);
    node->kind = NUI_PANEL;
    nui_handle mark = panel(ui, node->id, (nui_rect){4, 0, size, size}, STRONG, 0, 9);
    icon(ui, mark, (nui_rect){4, 4, size - 8, size - 8}, NUI_PATH_ICON_SMILE);
    local_image(ui, mark, "logo", false);
    label(ui, node->id, (nui_rect){size + 13, 0, 102, size}, "Topluyo", 24, TEXT, true, false);
    const nui_handle creator = panel(ui, node->id, (nui_rect){size + 11, 0, 105, size}, CANVAS, 0, 0);
    nui_set_access_label(ui, creator, "Oluştur Bölüm Adı", sizeof("Oluştur Bölüm Adı") - 1);
    label(ui, creator, (nui_rect){2, 0, 100, size}, "Oluştur", 20, TEXT, true, false);
    nui_set_visible(ui, creator, is(page, "oluştur"));
    const float label_width = fmaxf(28, bounds.width - 261);
    const nui_handle section = panel(ui, node->id, (nui_rect){150, 1, label_width, size - 2}, 0, 0, 0);
    nui_set_access_label(ui, section, "Marka Bölüm Adı", sizeof("Marka Bölüm Adı") - 1);
    panel(ui, section, (nui_rect){1, 4, 1, size - 10}, BORDER, 0, 0);
    label(ui, section, (nui_rect){10, 0, label_width - 10, size - 2}, is(page, "profil") ? "Profil" : "Keşfet",
          18, TEXT, true, false);
    const uint32_t section_slot = nui_slot(ui, section);
    if (section_slot && ui->nodes[section_slot].last)
        nui_set_access_label(ui, ui->nodes[ui->nodes[section_slot].last].id, "Marka Sayfa Metni",
                             sizeof("Marka Sayfa Metni") - 1);
    nui_set_visible(ui, section, is(page, "keşfet") || is(page, "profil"));
    icon_button(ui, node->id, (nui_rect){bounds.width - 118, 0, 38, size}, "Menü:bildirimler", NUI_PATH_ICON_BELL);
    icon_button(ui, node->id, (nui_rect){bounds.width - 78, 0, 38, size}, "Menü:arkadaş", NUI_PATH_ICON_USER);
    const nui_handle plus = icon(ui, node->id, (nui_rect){bounds.width - 55, 4, 10, 10}, NUI_PATH_ICON_PLUS);
    nui_set_access_label(ui, plus, "Marka Artı İşareti", sizeof("Marka Artı İşareti") - 1);
    if (is(page, "profil")) {
        nui_set_visible(ui, plus, 0);
        const uint32_t notices = labeled(ui, "Menü:bildirimler"), friends = labeled(ui, "Menü:arkadaş");
        if (notices) nui_set_visible(ui, ui->nodes[notices].id, 0);
        if (friends) nui_set_visible(ui, ui->nodes[friends].id, 0);
    }
    icon_button(ui, node->id, (nui_rect){bounds.width - 38, 0, 38, size}, "Menü:ayarlar", NUI_PATH_ICON_SETTINGS);
    const nui_handle state = panel(ui, node->id, (nui_rect){bounds.width - 85, 4, 7, 7}, ONLINE, CANVAS, 4);
    nui_set_access_label(ui, state, "Canlı Durum Noktası", sizeof("Canlı Durum Noktası") - 1);
    nui_set_visible(ui, state, !preview);
}

static void chat_bubble(nui_context *ui, nui_handle parent, float middle, uint32_t fg)
{
    panel(ui, parent, (nui_rect){middle - 11, 10, 22, 16}, fg, 0, 5);
    panel(ui, parent, (nui_rect){middle - 9, 12, 18, 12}, 0x10131bff, 0, 4);
    panel(ui, parent, (nui_rect){middle - 8, 24, 2, 5}, fg, 0, 1);
    panel(ui, parent, (nui_rect){middle - 7, 26, 4, 2}, fg, 0, 1);
}

static void navigation(nui_context *ui, const char *page)
{
    static const struct {
        const char *control, *label;
        enum nui_path_icon glyph;
    } tabs[] = {
        {"Sunucu Sekmesi", "Sunucular", NUI_PATH_ICON_GRID},
        {"Mesaj Sekmesi", "DM", NUI_PATH_ICON_COUNT},
        {"Oluşturma", "Oluştur", NUI_PATH_ICON_PLUS},
        {"Keşif Sekmesi", "Keşfet", NUI_PATH_ICON_GLOBE},
        {"Profil Sekmesi", "Profil", NUI_PATH_ICON_USER},
    };
    const uint32_t menu = labeled(ui, "Alt Menü");
    if (!menu) return;
    nui_node *bar = &ui->nodes[menu];
    if (is(page, "sohbet") || (bar->modern.flags & NUI_HIDDEN)) return;
    nui_rect box;
    if (nui_bounds(ui, bar->id, &box) != NUI_OK || box.width < 150) return;
    const uint32_t active = is(page, "dm") || is(page, "arkadaşlar") ? 1u :
        is(page, "oluştur") ? 2u : is(page, "keşfet") ? 3u :
        is(page, "profil") || is(page, "temalar") ? 4u : 0u;
    nui_layer(ui, bar->id, 3, 0);
    color(ui, bar->id, 0x10131bff, BORDER, 0);
    const float width = box.width / (sizeof(tabs) / sizeof(tabs[0]));
    const uint32_t adorned = labeled(ui, "Alt Menü Görselleri");
    const uint32_t variant = active + 1;
    const bool same = adorned && fabsf(ui->nodes[adorned].position.width - box.width) < .01f &&
        fabsf(ui->nodes[adorned].position.height - box.height) < .01f &&
        ui->nodes[adorned].value == (float)variant;
    nui_handle art = same ? ui->nodes[adorned].id : 0;
    if (!same) {
        if (adorned) nui_node_destroy(ui, ui->nodes[adorned].id);
        art = panel(ui, bar->id, (nui_rect){0, 0, box.width, box.height}, 0, 0, 0);
        if (art) {
            nui_set_access_label(ui, art, "Alt Menü Görselleri", sizeof("Alt Menü Görselleri") - 1);
            nui_layer(ui, art, 2, 0);
            /* Keep the visual reuse marker off the event-bearing controls. */
            ui->nodes[nui_slot(ui, art)].value = (float)variant;
        }
    }
    for (uint32_t i = 0; i < sizeof(tabs) / sizeof(tabs[0]); ++i) {
        const uint32_t slot = labeled(ui, tabs[i].control);
        if (!slot) continue;
        nui_node *control = &ui->nodes[slot];
        const float x = i * width, middle = x + width * .5f;
        nui_place(ui, control->id, &(nui_rect){x, 0, width, box.height});
        nui_set_text(ui, control->id, "", 0);
        nui_appearance appearance = control->modern;
        appearance.variant = NUI_GHOST;
        nui_set_appearance(ui, control->id, &appearance);
        color(ui, control->id, 0, 0, 0);
        if (same || !art) continue;
        const uint32_t fg = i == active ? ACCENT : TEXT;
        if (tabs[i].glyph == NUI_PATH_ICON_COUNT) chat_bubble(ui, art, middle, fg);
        else {
            const nui_handle glyph = icon(ui, art, (nui_rect){middle - 11, 9, 22, 22}, tabs[i].glyph);
            foreground(ui, glyph, fg);
        }
        label(ui, art, (nui_rect){x, 32, width, 18}, tabs[i].label, 12, fg, i == active, true);
        if (i == active) panel(ui, art, (nui_rect){middle - 16, 1, 32, 3}, ACCENT, 0, 1.5f);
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
    ui->nodes[composer].kind = NUI_PANEL;
    nui_place(ui, ui->nodes[add].id, &(nui_rect){0, 0, 42, 42});
    nui_place(ui, ui->nodes[input].id, &(nui_rect){49, 0, box.width - 99, 42});
    nui_place(ui, ui->nodes[send].id, &(nui_rect){box.width - 42, 0, 42, 42});
    nui_set_text(ui, ui->nodes[send].id, "", 0);
    nui_set_icon_v1(ui, ui->nodes[send].id, NUI_PATH_ICON_CHEVRON_RIGHT);
    nui_appearance style = ui->nodes[send].modern;
    for (size_t i = 0; i < 4; ++i) style.corner[i] = 20;
    nui_set_appearance(ui, ui->nodes[send].id, &style);
}

static void place_profile_footer(nui_context *ui, const nui_node *list, nui_rect bounds)
{
    const uint32_t themes = labeled(ui, "Temalara Git"), menu = labeled(ui, "Alt Menü");
    nui_rect bar;
    if (!themes || !menu || nui_bounds(ui, ui->nodes[menu].id, &bar) != NUI_OK) return;
    const float available = bar.y - bounds.y - 56;
    if (available < 70) return;
    float filled = 0;
    for (uint32_t child = list->first; child; child = ui->nodes[child].next) {
        const nui_node *row = &ui->nodes[child];
        if (!(row->modern.flags & NUI_HIDDEN)) filled += row->layout.height + list->layout.gap;
    }
    const float height = fminf(available, fmaxf(50, filled));
    nui_place(ui, list->id, &(nui_rect){bounds.x, bounds.y, bounds.width, height});
    nui_place(ui, ui->nodes[themes].id, &(nui_rect){bounds.x, bounds.y + height + 6, bounds.width, 42});
}

void topluyo_style_page(nui_document *document, const char *page, bool preview)
{
    nui_context *ui = nui_document_ui(document);
    if (!ui || !page || !*page) return;
    controls_reference(ui, page);
    reference_search(ui, page);
    brand(ui, page, preview);
    if (is(page, "giriş")) login_layout(ui);
    else {
        const uint32_t login_brand = labeled(ui, "Giriş Referans Çizimi");
        if (login_brand) nui_node_destroy(ui, ui->nodes[login_brand].id);
    }
    tab(ui, "Sunucularım Sekmesi", is(page, "sunucular"));
    tab(ui, "Sunucum Sekmesi", is(page, "sunucum"));
    tab(ui, "Mesajlar Sekmesi", is(page, "dm"));
    tab(ui, "Arkadaşlar Sekmesi", is(page, "arkadaşlar"));
    navigation(ui, page);
    if (is(page, "keşfet")) discovery_banner(ui);
    const uint32_t search = labeled(ui, "Sunucu Arama");
    if (search) {
        const char *hint = is(page, "keşfet") ? "Topluluk keşfet..." :
            is(page, "sohbet") ? "Sohbette ara..." : is(page, "kanallar") ? "Kanal ara..." :
            is(page, "dm") || is(page, "arkadaşlar") ? "Mesaj veya kişi ara..." : "Sunucu ara...";
        nui_set_placeholder(ui, ui->nodes[search].id, hint, (uint32_t)strlen(hint));
    }

    if (is(page, "profil")) {
        const uint32_t title = labeled(ui, "Profil Kimliği");
        if (title) {
            nui_node *identity = &ui->nodes[title];
            nui_rect box;
            if (nui_bounds(ui, identity->id, &box) == NUI_OK && box.width > 140) {
                color(ui, identity->id, CANVAS, 0, 0);
                nui_set_layout(ui, identity->id, &(nui_layout_options){.height = box.height});
                for (uint32_t child = identity->first; child; child = ui->nodes[child].next)
                    if (ui->nodes[child].kind == NUI_TEXT)
                        row_card(ui, &ui->nodes[child], page, box.width, preview);
            }
        }
    }
    uint32_t slot = labeled(ui, "Ekran İçeriği");
    if (!slot) return;
    nui_node *list = &ui->nodes[slot];
    nui_rect bounds;
    if (nui_bounds(ui, list->id, &bounds) != NUI_OK || bounds.width < 140) return;
    const uint32_t footer = labeled(ui, is(page, "sohbet") ? "Sohbet İşlemleri" : "Alt Menü");
    nui_rect footer_box;
    float foot = ui->height - 13;
    if (footer && !(ui->nodes[footer].modern.flags & NUI_HIDDEN) &&
        nui_bounds(ui, ui->nodes[footer].id, &footer_box) == NUI_OK) foot = footer_box.y - 5;
    detail_chrome(ui, page, preview, list);
    if (detail_page(page)) bounds.y = is(page, "kanallar") ? 111 : is(page, "sesli") ? 84 : 66;
    if (is(page, "kanallar") && search)
        nui_place(ui, ui->nodes[search].id, &(nui_rect){bounds.x, 65, bounds.width, 36});
    reference_forms(ui, page, &bounds, foot, preview);
    if (is(page, "sunucum") && list->first &&
        (is(ui->nodes[list->first].text, "Henüz bir sunucun yok") ||
         is(ui->nodes[list->first].label, "Henüz bir sunucun yok"))) bounds.y = 141;
    reference_list(ui, page, list, &bounds, preview);
    bounds.height = fmaxf(0, foot - bounds.y);
    nui_place(ui, list->id, &bounds);
    if (is(page, "sohbet")) chat_controls(ui, bounds);
    color(ui, list->id, CANVAS, 0, 0);
    nui_layout_options layout = list->layout;
    layout.gap = is(page, "sunucular") && primary_reference(ui, page) ? 11.4f : 7;
    layout.padding = 0;
    nui_set_layout(ui, list->id, &layout);
    for (uint32_t child = list->first; child; child = ui->nodes[child].next)
        if (ui->nodes[child].kind == NUI_TEXT)
            row_card(ui, &ui->nodes[child], page, bounds.width, preview);
    if (is(page, "profil") && (!preview || !primary_reference(ui, page))) place_profile_footer(ui, list, bounds);
    topluyo_search_cards(document);
}

nui_status topluyo_press(nui_document *document, const char *name)
{
    nui_context *ui = nui_document_ui(document);
    if (!ui) return NUI_INVALID;
    uint32_t slot = labeled(ui, name);
    if (!slot || (ui->nodes[slot].modern.flags & NUI_HIDDEN)) return NUI_EMPTY;
    const nui_handle previous = nui_focused(ui);
    const nui_status focused = nui_focus_control(ui, ui->nodes[slot].id);
    if (focused != NUI_OK) return focused;
    const nui_input enter = {.action = NUI_KEY_DOWN, .key = NUI_KEY_ENTER};
    const nui_status status = nui_document_input(document, &enter);
    if (!previous || nui_focus_control(ui, previous) != NUI_OK) nui_focus(ui, 0);
    return status;
}

static uint32_t search_fold(uint32_t cp)
{
    switch (cp) {
        case 'I': case 0x130: case 0x131: return 'i';
        case 0x00c7: return 0x00e7; /* Ç */
        case 0x00d6: return 0x00f6; /* Ö */
        case 0x00dc: return 0x00fc; /* Ü */
        case 0x011e: return 0x011f; /* Ğ */
        case 0x015e: return 0x015f; /* Ş */
        default: return cp >= 'A' && cp <= 'Z' ? cp + ('a' - 'A') : cp;
    }
}

static bool contains_word(const char *title, const char *query)
{
    const uint32_t length = (uint32_t)strlen(title), count = (uint32_t)strlen(query);
    if (!count) return true;
    for (uint32_t from = 0; from < length; nui_utf8_next(title, length, &from)) {
        uint32_t src = from, dst = 0;
        while (src < length && dst < count &&
               search_fold(nui_utf8_next(title, length, &src)) ==
               search_fold(nui_utf8_next(query, count, &dst))) {
            if (dst == count) return true;
        }
    }
    return false;
}

static bool matches_text(nui_context *ui, const nui_node *node, const char *query)
{
    if (contains_word(node->label, query) || (node->bytes && contains_word(node->text, query))) return true;
    for (uint32_t child = node->first; child; child = ui->nodes[child].next)
        if (matches_text(ui, &ui->nodes[child], query)) return true;
    return false;
}

static bool matches_filter(nui_context *ui, const nui_node *card, const char *filter)
{
    const char *title = card->label;
    if (is(filter, "Bahsetmeler (@)")) return is(title, "Bildirim Bahsetme");
    if (is(filter, "Davetler")) return is(title, "Bildirim Davet");
    if (!strncmp(filter, "Çevrimiçi", sizeof("Çevrimiçi") - 1)) return matches_text(ui, card, "çevrimiçi") && !is(title, "Arkadaş İsteği");
    if (!strncmp(filter, "İstekler", sizeof("İstekler") - 1)) return is(title, "Arkadaş İsteği");
    if (is(filter, "Okunmamış")) return card->style.border == ACCENT;
    if (is(filter, "Sabitlenen")) {
        for (uint32_t child = card->first; child; child = ui->nodes[child].next)
            if (is(ui->nodes[child].label, "Sabit İleti")) return true;
        return false;
    }
    if (is(filter, "Yazılım"))
        return is(title, "Turkish Developers") || is(title, "Nopen Community") ||
               matches_text(ui, card, "yazılım");
    if (is(filter, "Oyun") && is(title, "Elraenn")) return true;
    return !*filter || is(filter, "Tümü") || matches_text(ui, card, filter);
}

void topluyo_search_cards(nui_document *document)
{
    nui_context *ui = nui_document_ui(document);
    if (!ui) return;
    const uint32_t list = labeled(ui, "Ekran İçeriği"), search = labeled(ui, "Sunucu Arama");
    if (!list || !search) return;
    const bool only_filter = labeled(ui, "Bildirim Süzgeci") || labeled(ui, "Arkadaş Süzgeci");
    if ((ui->nodes[search].modern.flags & NUI_HIDDEN) && !only_filter) {
        const uint32_t empty = labeled(ui, "Arama Boş Durumu");
        if (empty) nui_node_destroy(ui, ui->nodes[empty].id);
        for (uint32_t row = ui->nodes[list].first; row; row = ui->nodes[row].next)
            nui_set_visible(ui, ui->nodes[row].id, 1);
        return;
    }
    const char *query = only_filter ? "" : ui->nodes[search].text;
    while (*query == ' ' || *query == '\t') ++query;
    const char *filter = "";
    for (uint32_t i = 1; i < NUI_SLOTS; ++i)
        if (ui->nodes[i].id && is(ui->nodes[i].label, "Kart Filtresi") &&
            ui->nodes[i].modern.variant == NUI_PRIMARY) filter = ui->nodes[i].text;
    const bool channel_search = labeled(ui, "Kanal Başlığı") != 0;
    uint32_t results = 0, empty = 0;
    for (uint32_t row = ui->nodes[list].first; row; row = ui->nodes[row].next) {
        nui_node *card = &ui->nodes[row];
        const char *title = card->label;
        if (is(title, "Arama Boş Durumu")) { empty = row; continue; }
        if (is(title, "Hızlı Erişim") || is(title, "Tümü") || is(title, "Arkadaş Süzgeci") ||
            is(title, "Bildirim Süzgeci") || (title[0] == '#' && !channel_search) ||
            title[0] == '@' || is(title, "Sesli Sohbet") || is(title, "Kanal Başlığı") ||
            is(title, "Metin Kanalları") || is(title, "Sesli Odalar") ||
            is(title, "Arkadaşlar") || !strncmp(title, "Bekleyen İstekler", 18)) continue;
        const bool found = matches_text(ui, card, query) && matches_filter(ui, card, filter);
        nui_set_visible(ui, card->id, found);
        if (found) ++results;
    }
    bool show_empty = !results && (*query || (*filter && !is(filter, "Tümü")));
    if (show_empty && !empty) {
        nui_handle message;
        if (nui_node_create(ui, NUI_PANEL, &message) == NUI_OK) {
            nui_append(ui, ui->nodes[list].id, message);
            nui_set_access_label(ui, message, "Arama Boş Durumu", sizeof("Arama Boş Durumu") - 1);
            nui_set_layout(ui, message, &(nui_layout_options){.height = 38});
            label(ui, message, (nui_rect){8, 0, ui->nodes[list].bounds.width - 16, 38},
                  "Sonuç bulunamadı.", 14, MUTED, false, false);
            empty = nui_slot(ui, message);
        }
    }
    if (empty) nui_set_visible(ui, ui->nodes[empty].id, show_empty);
}

static enum topluyo_card_action card_action(nui_document *document, uint32_t slot,
                                           char value[NUI_ACCESS_LABEL_LIMIT + 1])
{
    nui_context *ui = nui_document_ui(document);
    nui_node *event = &ui->nodes[slot];
    if (!event->id || event->kind != NUI_BUTTON) return TOPLUYO_ACTION_NONE;
    const uint32_t group = event->parent;
    static const struct {
        const char *prefix;
        enum topluyo_card_action action;
    } targets[] = {
        {"Topluluğa Katıl:", TOPLUYO_ACTION_JOIN}, {"Sunucu Aç:", TOPLUYO_ACTION_SERVER},
        {"DM Aç:", TOPLUYO_ACTION_DM}, {"Kanal Aç:", TOPLUYO_ACTION_CHANNEL},
        {"Menü:", TOPLUYO_ACTION_MENU},
    };
    for (size_t ix = 0; ix < sizeof(targets) / sizeof(targets[0]); ++ix) {
        const size_t length = strlen(targets[ix].prefix);
        if (!strncmp(event->label, targets[ix].prefix, length)) {
            snprintf(value, NUI_ACCESS_LABEL_LIMIT + 1, "%s%s",
                     targets[ix].action == TOPLUYO_ACTION_MENU ? "" : "id:", event->label + length);
            return targets[ix].action;
        }
    }
    static const struct {
        const char *label;
        enum topluyo_card_action action;
    } entries[] = {
        {"Topluluğa Katıl", TOPLUYO_ACTION_JOIN}, {"Kanal Aç", TOPLUYO_ACTION_CHANNEL},
        {"Önizleme Sunucusu", TOPLUYO_ACTION_SERVER}, {"Önizleme DM", TOPLUYO_ACTION_DM},
        {"Sesli Odaya Katıl", TOPLUYO_ACTION_VOICE_PREVIEW},
    };
    for (size_t ix = 0; ix < sizeof(entries) / sizeof(entries[0]); ++ix) {
        if (!is(event->label, entries[ix].label)) continue;
        const char *title = *event->text ? event->text : ui->nodes[group].label;
        if (entries[ix].action == TOPLUYO_ACTION_JOIN) title = ui->nodes[group].label;
        snprintf(value, NUI_ACCESS_LABEL_LIMIT + 1, "%.*s", (int)NUI_ACCESS_LABEL_LIMIT, title);
        return entries[ix].action;
    }
    if (is(event->label, "Arama Alanına Git")) {
        const uint32_t field = labeled(ui, "Sunucu Arama");
        if (field) nui_focus_control(ui, ui->nodes[field].id);
    } else if (is(event->label, "Hesapla Bağlan")) {
        const uint32_t field = labeled(ui, "Hesap Parolası");
        if (field) {
            nui_appearance style = ui->nodes[field].modern;
            style.flags |= NUI_MASK_TEXT;
            nui_set_appearance(ui, ui->nodes[field].id, &style);
        }
    } else if (is(event->label, "Parola Görünürlüğü")) {
        const uint32_t field = labeled(ui, "Hesap Parolası");
        if (field) {
            nui_appearance style = ui->nodes[field].modern;
            style.flags ^= NUI_MASK_TEXT;
            nui_set_appearance(ui, ui->nodes[field].id, &style);
        }
    } else if (is(event->label, "Önizleme Görünürlüğü")) {
        const uint32_t marker = labeled(ui, "Görünürlük İşareti");
        if (marker) {
            nui_rect dot = ui->nodes[marker].position;
            dot.y = event->position.y + 11;
            nui_place(ui, ui->nodes[marker].id, &dot);
        }
    } else if (is(event->label, "Sesli Oda Ayrıntısı")) {
        const uint32_t join = labeled(ui, "Sesli Odaya Katıl");
        if (join) {
            const bool expanded = (ui->nodes[join].modern.flags & NUI_HIDDEN) != 0;
            nui_set_visible(ui, ui->nodes[join].id, expanded);
            const char *title = expanded ? "Sesli Sohbet · 4 kişi" : "Sesli Sohbet";
            nui_set_text(ui, event->id, title, (uint32_t)strlen(title));
        }
    } else if (is(event->label, "Kart Filtresi")) {
        for (uint32_t child = ui->nodes[group].first; child; child = ui->nodes[child].next) {
            nui_appearance style = ui->nodes[child].modern;
            style.variant = child == slot ? NUI_PRIMARY : NUI_SECONDARY;
            nui_set_appearance(ui, ui->nodes[child].id, &style);
        }
        topluyo_search_cards(document);
    }
    return TOPLUYO_ACTION_NONE;
}

nui_status topluyo_input(nui_document *document, const nui_input *input,
                         enum topluyo_card_action *action, char value[NUI_ACCESS_LABEL_LIMIT + 1])
{
    nui_context *ui = nui_document_ui(document);
    if (!ui) return NUI_INVALID;
    const uint32_t captured = ui->capture, focus = ui->focus;
    const nui_handle original_capture = ui->nodes[captured].id, original_focus = ui->nodes[focus].id;
    const bool search = focus && is(ui->nodes[focus].label, "Sunucu Arama");
    const bool activate = input->action == NUI_KEY_DOWN &&
                          (input->key == NUI_KEY_ENTER || input->key == NUI_KEY_SPACE);
    *action = TOPLUYO_ACTION_NONE;
    value[0] = '\0';
    nui_status status = nui_document_input(document, input);
    if (status != NUI_OK) return status;
    if (search && (input->action == NUI_KEY_DOWN || input->action == NUI_TEXT_COMMIT)) {
        topluyo_search_cards(document);
        if (input->key == NUI_KEY_ENTER) {
            nui_focus(ui, 0);
            const uint32_t list = labeled(ui, "Ekran İçeriği");
            if (list) nui_scroll_to(ui, ui->nodes[list].id, 0);
        }
    }
    if (input->action == NUI_POINTER_UP && captured && captured == ui->hover &&
        ui->nodes[captured].id == original_capture) {
        *action = card_action(document, captured, value);
        if ((is(ui->nodes[ui->nodes[captured].parent].label, "Alt Menü") ||
             is(ui->nodes[ui->nodes[captured].parent].label, "Giriş Seçenekleri")) && ui->focus == captured)
            nui_focus(ui, 0);
    } else if (activate && focus && ui->nodes[focus].id == original_focus) {
        *action = card_action(document, focus, value);
    }
    return NUI_OK;
}
