/* Screen-specific Vulkan cards. Data and route ownership stay in ekran-*.ns. */

static void reference_row(nui_context *ui, nui_handle row, float height, bool boxed)
{
    nui_set_layout(ui, row, &(nui_layout_options){.height = height});
    color(ui, row, boxed ? CARD : 0, boxed ? BORDER : 0, 13);
}

static nui_handle reference_button(nui_context *ui, nui_handle parent, nui_rect box,
                                   const char *title, const char *action, uint32_t variant)
{
    const nui_handle control = button(ui, parent, box, title, action, variant);
    if (variant == NUI_PRIMARY) color(ui, control, 0xc026d3ff, 0, 10);
    return control;
}

static void split_fields(char *text, char **fields, size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        fields[i] = text;
        char *next = i + 1 < count ? strchr(text, '|') : NULL;
        if (next) {
            *next = '\0';
            text = next + 1;
        } else {
            text += strlen(text);
        }
    }
}

static const uint32_t avatar_colors[] = {0xbd55caff, 0x3ebbd4ff, 0xe691b9ff, 0x8e9de9ff};
static const uint32_t avatar_backdrops[] = {0x372247ff, 0x163447ff, 0x462b43ff, 0x273246ff};

static void reference_avatar(nui_context *ui, nui_handle parent, float x, float y, float size, unsigned index)
{
    nui_handle face = panel(ui, parent, (nui_rect){x, y, size, size},
                           avatar_backdrops[index % 4], BORDER, size * .5f);
    const uint32_t ink = avatar_colors[index % 4];
    panel(ui, face, (nui_rect){size * .34f, size * .22f, size * .32f, size * .32f}, ink, 0, size * .16f);
    panel(ui, face, (nui_rect){size * .20f, size * .48f, size * .60f, size * .31f}, ink, 0, size * .14f);
}

static void detail_heading(nui_context *ui, nui_handle row, float width, const char *title)
{
    reference_row(ui, row, 24, false);
    label(ui, row, (nui_rect){2, 0, width - 4, 24}, title, 11, MUTED, true, false);
}

static void empty_server(nui_context *ui, nui_handle row, float width)
{
    reference_row(ui, row, 480, true);
    nui_handle square = panel(ui, row, (nui_rect){(width - 142) / 2, 75, 142, 115}, CARD, BORDER, 18);
    for (unsigned i = 0; i < 2; ++i) {
        panel(ui, square, (nui_rect){39, 31 + i * 29, 64, 23}, MUTED, 0, 2);
        panel(ui, square, (nui_rect){41, 33 + i * 29, 60, 19}, CARD, 0, 1);
        panel(ui, square, (nui_rect){51, 40 + i * 29, 5, 5}, MUTED, 0, 2.5f);
    }
    nui_handle add = reference_button(ui, row, (nui_rect){width / 2 + 54, 151, 38, 38}, "",
                            "Menü:sunucu oluştur", NUI_PRIMARY);
    nui_set_icon_v1(ui, add, NUI_PATH_ICON_PLUS);
    label(ui, row, (nui_rect){18, 208, width - 36, 35}, "Henüz bir sunucun yok", 20, TEXT, true, true);
    label(ui, row, (nui_rect){18, 257, width - 36, 23},
          "Kendi topluluğunu saniyeler içinde kur,", 12, MUTED, false, true);
    label(ui, row, (nui_rect){18, 280, width - 36, 23},
          "kanallarını aç ve arkadaşlarını davet et.", 12, MUTED, false, true);
    reference_button(ui, row, (nui_rect){38, 336, width - 76, 39}, "Sunucu Oluştur", "Menü:sunucu oluştur", NUI_PRIMARY);
    reference_button(ui, row, (nui_rect){38, 390, width - 76, 39}, "Davet Bağlantısıyla Katıl", "Menü:davetle katıl", NUI_SECONDARY);
}

static void channel_voice_card(nui_context *ui, nui_handle row, float width, const char *title,
                               const char *body, bool preview)
{
    const bool occupied = preview && is(title, "Sesli Sohbet");
    reference_row(ui, row, occupied ? 208 : 47, true);
    const nui_handle symbol = icon(ui, row, (nui_rect){12, 12, 20, 20}, NUI_PATH_ICON_VOLUME_2);
    foreground(ui, symbol, occupied ? ONLINE : MUTED);
    label(ui, row, (nui_rect){42, 6, width - 137, 26}, title, 16, TEXT, true, false);
    if (!occupied) {
        label(ui, row, (nui_rect){width - 100, 8, 85, 26}, body, 12, MUTED, false, true);
        reference_button(ui, row, (nui_rect){0, 0, width, 47}, "", "Menü:sesli sohbet", NUI_GHOST);
        return;
    }
    label(ui, row, (nui_rect){42, 30, width - 140, 22}, body, 12, ONLINE, false, false);
    reference_button(ui, row, (nui_rect){width - 84, 14, 68, 29}, "Katıl", "Menü:sesli sohbet", NUI_PRIMARY);
    const char *const people[] = {"Seyit Talha", "Mert", "Zeynep", "Kerem"};
    for (unsigned i = 0; i < 4; ++i) {
        const float y = 62 + i * 32;
        if (i) panel(ui, row, (nui_rect){24, y - 4, width - 48, 1}, BORDER, 0, 0);
        reference_avatar(ui, row, 24, y, 23, i);
        label(ui, row, (nui_rect){58, y, width - 113, 24}, people[i], 12, TEXT, false, false);
        icon(ui, row, (nui_rect){width - 38, y + 4, 14, 14}, i == 2 ? NUI_PATH_ICON_CLOSE : NUI_PATH_ICON_MUSIC);
    }
}

static void management_card(nui_context *ui, nui_handle row, float width, char *body, bool preview)
{
    reference_row(ui, row, 290, true);
    char *fields[3];
    split_fields(body, fields, 3);
    char users[52], rooms[52], invite[100];
    snprintf(users, sizeof(users), "%.36s üye", preview ? "1.248" : *fields[0] ? fields[0] : "—");
    snprintf(rooms, sizeof(rooms), "%.36s oda", preview ? "7" : *fields[1] ? fields[1] : "—");
    snprintf(invite, sizeof(invite), "%s%.77s", (preview || *fields[2]) ? "topluyo.com/" : "",
             preview ? "nopen" : fields[2]);
    const char *const titles[] = {"Kanallar ve Kategoriler", "Üyeler", "Roller ve İzinler",
                                  "Davet Bağlantıları", "Moderasyon ve Raporlar"};
    const char *const details[] = {rooms, users, preview ? "6 rol" : "", "", preview ? "3" : ""};
    const char *const actions[] = {"Menü:kanallar", "Menü:sunucu web", "Menü:sunucu web",
                                   "Menü:davet paylaş", "Menü:sunucu web"};
    const enum nui_path_icon icons[] = {NUI_PATH_ICON_GRID, NUI_PATH_ICON_USER, NUI_PATH_ICON_SHIELD,
                                       NUI_PATH_ICON_LINK, NUI_PATH_ICON_SHIELD};
    for (unsigned i = 0; i < 5; ++i) {
        float y = 3 + i * 57;
        icon(ui, row, (nui_rect){17, y + 17, 19, 19}, icons[i]);
        label(ui, row, (nui_rect){47, y + 6, width - 155, 30}, titles[i], 14, TEXT, true, false);
        label(ui, row, (nui_rect){width - 93, y + 11, 75, 26}, details[i], 12, MUTED, false, true);
        if (i == 3) label(ui, row, (nui_rect){47, y + 30, width - 101, 21}, invite, 11, MUTED, false, false);
        if (i < 4) panel(ui, row, (nui_rect){16, y + 55, width - 32, 1}, BORDER, 0, 0);
        reference_button(ui, row, (nui_rect){2, y, width - 4, 55}, "", actions[i], NUI_GHOST);
    }
}

static void theme_cards(nui_context *ui, nui_handle row, float width)
{
    reference_row(ui, row, 144, false);
    const float cell = (width - 16) / 3;
    const uint32_t accents[] = {ACCENT, 0xf32746ff, 0x38bdf8ff};
    const char *const names[] = {"Sakin Karbon", "Kızıl Gece", "Okyanus Derini"};
    const char *const actions[] = {"Menü:sakin karbon", "Menü:turbo tema", "Menü:turbo tema"};
    for (unsigned i = 0; i < 3; ++i) {
        const float x = i * (cell + 8);
        const nui_handle card = panel(ui, row, (nui_rect){x, 4, cell, 138}, CARD, i ? BORDER : ACCENT, 10);
        const nui_handle image = panel(ui, card, (nui_rect){9, 11, cell - 18, 88}, CANVAS, BORDER, 7);
        for (int line = 0; line < 3; ++line)
            panel(ui, image, (nui_rect){9, 12 + line * 23, cell - (line == 2 ? 52 : 36), 7},
                  line == 2 ? accents[i] : 0x303747ff, 0, 3.5f);
        panel(ui, image, (nui_rect){cell - 38, 8, 11, 11}, accents[i], 0, 5.5f);
        label(ui, card, (nui_rect){1, 103, cell - 2, 29}, names[i], 13, TEXT, true, true);
        if (i == 0) {
            const nui_handle check = panel(ui, card, (nui_rect){cell - 25, 0, 17, 17}, ACCENT, 0, 8.5f);
            icon(ui, check, (nui_rect){3, 3, 11, 11}, NUI_PATH_ICON_CHECK);
        }
        reference_button(ui, card, (nui_rect){0, 0, cell, 138}, "", actions[i], NUI_GHOST);
    }
}

static void settings_rows(nui_context *ui, nui_handle row, float width, char *body, bool account, bool preview)
{
    const char *const settings[] = {"Anlık Arka Plan Bildirimleri", "Pil Optimizasyonu Muafiyeti", "Boşta 0 FPS Güç Tasarrufu"};
    const char *const accounts[] = {"Profili Düzenle", "Oturum ve Cihazlarım", "Çıkış Yap"};
    const char *const settings_actions[] = {"Menü:bildirim değiştir", "Menü:pil muafiyeti", "Menü:tasarruf değiştir"};
    const char *const account_actions[] = {"Menü:profil düzenle", "Menü:cihaz bilgisi", "Menü:çıkış isteği"};
    const enum nui_path_icon icons[] = {NUI_PATH_ICON_BELL, NUI_PATH_ICON_SHIELD, NUI_PATH_ICON_CHIP};
    const enum nui_path_icon account_icons[] = {NUI_PATH_ICON_USER, NUI_PATH_ICON_LOCK, NUI_PATH_ICON_POWER};
    reference_row(ui, row, account ? 155 : 204, true);
    char *values[3] = {NULL};
    if (!account) split_fields(body, values, 3);
    float height = account ? 50 : 65;
    for (unsigned i = 0; i < 3; ++i) {
        const float y = 4 + i * height;
        const uint32_t text_color = account && i == 2 ? 0xf55055ff : TEXT;
        const nui_handle glyph = icon(ui, row, (nui_rect){14, y + 15, 21, 21}, account ? account_icons[i] : icons[i]);
        foreground(ui, glyph, account && i == 2 ? text_color : MUTED);
        label(ui, row, (nui_rect){43, y + 6, width - 116, 28}, account ? accounts[i] : settings[i],
              14, text_color, true, false);
        if (!account && i == 0)
            label(ui, row, (nui_rect){43, y + 30, width - 110, 20}, "Uygulama kapalıyken anında ilet", 11, MUTED, false, false);
        if (!account) {
            const bool on = i == 1 ? is(values[i], "1") || (preview && !*values[i]) : !is(values[i], "0");
            if (i == 1) pill(ui, row, (nui_rect){width - 74, y + 13, 57, 23}, on ? "Etkin" : "Aç",
                             on ? 0x14291fff : CARD, on ? 0x28583dff : BORDER, on ? ONLINE : MUTED);
            else {
                const float x = width - 53;
                panel(ui, row, (nui_rect){x, y + 15, 36, 20}, on ? STRONG : BORDER, 0, 10);
                panel(ui, row, (nui_rect){x + (on ? 18 : 3), y + 18, 14, 14}, TEXT, 0, 7);
            }
        } else if (!i) {
            char nick[96];
            snprintf(nick, sizeof(nick), "%s%.90s", *body ? "@" : "", body);
            label(ui, row, (nui_rect){width - 99, y + 9, 86, 22}, nick, 11, MUTED, false, true);
        }
        if (i < 2) panel(ui, row, (nui_rect){14, y + height - 3, width - 28, 1}, BORDER, 0, 0);
        reference_button(ui, row, (nui_rect){0, y, width, height}, "", account ? account_actions[i] : settings_actions[i], NUI_GHOST);
    }
}

static void notification_card(nui_context *ui, nui_handle row, float width, char *body, bool preview)
{
    char *fields[6];
    split_fields(body, fields, 6);
    const bool unread = !is(fields[5], "1");
    const bool invite = preview && is(fields[4], "davet");
    reference_row(ui, row, invite ? 102 : 90, true);
    if (unread) {
        color(ui, row, CARD, 0x623077ff, 13);
        panel(ui, row, (nui_rect){5, 19, 6, 6}, ACCENT, 0, 3);
    }
    const char *semantic = is(fields[4], "bahsetme") ? "Bildirim Bahsetme" : is(fields[4], "davet") ?
        "Bildirim Davet" : "Bildirim Diğer";
    nui_set_access_label(ui, row, semantic, (uint32_t)strlen(semantic));
    reference_avatar(ui, row, 17, 11, 36, is(fields[4], "bahsetme") ? 1 : invite ? 3 : 2);
    label(ui, row, (nui_rect){62, 7, width - 168, 24}, fields[0], 15, TEXT, true, false);
    label(ui, row, (nui_rect){width - 88, 8, 78, 19}, fields[3], 10, MUTED, false, true);
    label(ui, row, (nui_rect){62, 30, width - 78, 20}, fields[1], 12, MUTED, false, false);
    label(ui, row, (nui_rect){62, 48, width - 77, 23}, fields[2], 12, TEXT, false, false);
    if (invite) {
        reference_button(ui, row, (nui_rect){62, 61, 98, 29}, "Kabul Et", "Menü:örnek istek kabul", NUI_PRIMARY);
        reference_button(ui, row, (nui_rect){168, 61, 89, 29}, "Reddet", "Menü:örnek istek ret", NUI_SECONDARY);
    }
}

static void voice_participants(nui_context *ui, nui_handle row, float width, bool muted)
{
    reference_row(ui, row, 420, false);
    const char *const people[] = {"Seyit Talha", "Mert", "Zeynep", "Kerem"};
    const float cell = (width - 10) / 2;
    for (unsigned i = 0; i < 4; ++i) {
        const float x = (cell + 10) * (i % 2);
        const float y = 5 + 215 * (i / 2);
        const nui_handle person = panel(ui, row, (nui_rect){x, y, cell, 203}, CARD,
                                        i == 0 && !muted ? ONLINE : BORDER, 12);
        reference_avatar(ui, person, (cell - 87) / 2, 33, 87, i);
        label(ui, person, (nui_rect){5, 126, cell - 10, 31}, people[i], 16, TEXT, true, true);
        if (i == 0) pill(ui, person, (nui_rect){(cell - 62) / 2, 161, 62, 22}, "Kurucu", CARD, STRONG, ACCENT);
        const nui_handle action = icon(ui, person, (nui_rect){cell - 28, 11, 15, 15},
                                       i == 2 || (!i && muted) ? NUI_PATH_ICON_CLOSE : NUI_PATH_ICON_MUSIC);
        foreground(ui, action, i == 2 || (!i && muted) ? 0xf55055ff : MUTED);
    }
}

static void voice_controls(nui_context *ui, nui_handle row, float width, char *body)
{
    reference_row(ui, row, 78, true);
    const char *const actions[] = {"Menü:mikrofon", "Menü:hoparlör", "Menü:ses sohbet", "Menü:geri"};
    const char *const titles[] = {"Mikrofon", "Hoparlör", "Sohbete Geç", "Ayrıl"};
    const enum nui_path_icon icons[] = {NUI_PATH_ICON_MUSIC, NUI_PATH_ICON_VOLUME_2,
                                       NUI_PATH_ICON_DOCUMENT, NUI_PATH_ICON_POWER};
    char *values[2];
    split_fields(body, values, 2);
    const float cell = width / 4;
    for (unsigned i = 0; i < 4; ++i) {
        const float mid = (i + .5f) * cell;
        const nui_handle control = reference_button(ui, row, (nui_rect){mid - 25, 7, 50, 50}, "",
                                          actions[i], i == 3 ? NUI_DANGER : NUI_SECONDARY);
        if (i) nui_set_icon_v1(ui, control, icons[i]);
        const uint32_t fill = i == 3 ? 0xef4444ff : i < 2 && !is(values[i], "0") ? TEXT : 0x242a36ff;
        color(ui, control, fill, BORDER, 25);
        const uint32_t ink = fill == TEXT ? CANVAS : TEXT;
        foreground(ui, control, ink);
        if (!i) {
            panel(ui, row, (nui_rect){mid - 3.5f, 20, 7, 14}, ink, 0, 3.5f);
            panel(ui, row, (nui_rect){mid - 6.5f, 29, 13, 9}, ink, 0, 4.5f);
            panel(ui, row, (nui_rect){mid - 4.5f, 28, 9, 8}, fill, 0, 3.5f);
            panel(ui, row, (nui_rect){mid - 1, 37, 2, 5}, ink, 0, 1);
        }
        label(ui, row, (nui_rect){i * cell + 2, 57, cell - 4, 19}, titles[i], 11,
              i == 3 ? 0xf55055ff : MUTED, false, true);
    }
}

static bool reference_content(nui_context *ui, nui_handle row, const char *page,
                              const char *title, char *body, float width, bool preview, const char *id)
{
    if (is(title, "Henüz bir sunucun yok")) empty_server(ui, row, width);
    else if (is(title, "Metin Kanalları")) detail_heading(ui, row, width, "METİN KANALLARI");
    else if (is(title, "Sesli Odalar")) detail_heading(ui, row, width, "SESLİ ODALAR");
    else if (is(title, "Kanal Başlığı") || is(title, "Ses Başlığı")) {
        /* The separate title bar reads the same dynamic row. */
        reference_row(ui, row, 0, false);
    } else if (is(page, "kanallar") && is(title, "Sesli Oda")) {
        reference_row(ui, row, 48, true);
        icon(ui, row, (nui_rect){13, 14, 20, 20}, NUI_PATH_ICON_VOLUME_2);
        label(ui, row, (nui_rect){43, 4, width - 72, 40}, body, 15, TEXT, true, false);
        live_button(ui, row, (nui_rect){0, 0, width, 48}, "", "Menü:sesli oda", id, NUI_GHOST);
    } else if (is(page, "kanallar") && (is(title, "Sesli Sohbet") || is(title, "Çalışma Odası"))) {
        channel_voice_card(ui, row, width, title, body, preview);
    } else if (is(title, "Sunucu Yönetim İşlemleri")) management_card(ui, row, width, body, preview);
    else if (is(title, "Sunucu Silme")) {
        reference_row(ui, row, 101, false);
        const nui_handle del = reference_button(ui, row, (nui_rect){0, 12, width, 52},
                                      "Sunucuyu Sil", "Menü:silme isteği", NUI_DANGER);
        color(ui, del, 0x281b1dff, 0x963f46ff, 11);
        foreground(ui, del, 0xf55055ff);
        label(ui, row, (nui_rect){2, 74, width - 4, 22}, "Bu işlem geri alınamaz. Sunucu verilerini kontrol et.",
              11, MUTED, false, false);
    } else if (is(title, "Tema Kartları")) theme_cards(ui, row, width);
    else if (is(title, "Bağlantı Tercihleri") || is(title, "Hesap İşlemleri"))
        settings_rows(ui, row, width, body, is(title, "Hesap İşlemleri"), preview);
    else if (is(title, "Görünüm ve Temalar") || is(title, "Bildirim ve Bağlantı") || is(title, "Hesap"))
        detail_heading(ui, row, width, title);
    else if (is(title, "Arkadaş Süzgeci") || is(title, "Bildirim Süzgeci")) {
        reference_row(ui, row, 40, false);
        const char *const friends[] = {"Tümü", "Çevrimiçi", "İstekler"};
        const char *const notices[] = {"Tümü", "Bahsetmeler (@)", "Davetler"};
        horizontal_words(ui, row, width, is(title, "Arkadaş Süzgeci") ? friends : notices, 3, true);
    } else if (is(page, "arkadaşlar") && (is(title, "Arkadaşlar") || !strncmp(title, "Bekleyen İstekler", 18))) {
        detail_heading(ui, row, width, title);
    } else if (is(title, "Arkadaş İsteği")) {
        reference_row(ui, row, 58, true);
        char *fields[2];
        split_fields(body, fields, 2);
        reference_avatar(ui, row, 12, 11, 36, 1);
        label(ui, row, (nui_rect){59, 5, width - 225, 25}, fields[0], 15, TEXT, true, false);
        label(ui, row, (nui_rect){59, 31, width - 221, 19}, fields[1], 12, MUTED, false, false);
        if (preview) {
            reference_button(ui, row, (nui_rect){width - 156, 14, 88, 30}, "Kabul Et", "Menü:örnek istek kabul", NUI_PRIMARY);
            icon_button(ui, row, (nui_rect){width - 50, 11, 36, 36}, "Menü:örnek istek ret", NUI_PATH_ICON_CLOSE);
        } else {
            live_button(ui, row, (nui_rect){width - 156, 14, 88, 30}, "Kabul Et", "Menü:istek kabul", id, NUI_PRIMARY);
            live_button(ui, row, (nui_rect){width - 61, 14, 51, 30}, "Reddet", "Menü:istek ret", id, NUI_SECONDARY);
        }
    } else if (is(page, "bildirimler") && is(title, "Bildirim"))
        notification_card(ui, row, width, body, preview);
    else if (is(title, "Ses Katılımcıları")) voice_participants(ui, row, width, is(body, "0"));
    else if (is(title, "Ses Denetimleri")) voice_controls(ui, row, width, body);
    else if (is(title, "Ses Bağlantısı")) {
        reference_row(ui, row, 78, false);
        pill(ui, row, (nui_rect){(width - 244) / 2, 29, 244, 30}, body, 0x12261eff, 0x245637ff, ONLINE);
    } else return false;
    return true;
}

static uint32_t place_named(nui_context *ui, const char *name, nui_rect box)
{
    const uint32_t slot = labeled(ui, name);
    if (slot) nui_place(ui, ui->nodes[slot].id, &box);
    return slot;
}

static bool detail_page(const char *page)
{
    return is(page, "kanallar") || is(page, "yönetim") || is(page, "temalar") ||
           is(page, "bildirimler") || is(page, "sesli");
}

static void detail_chrome(nui_context *ui, const char *page, bool preview, const nui_node *list)
{
    const uint32_t old = labeled(ui, "Ayrıntı Üst Çubuğu");
    char detail[NUI_TEXT_LIMIT + 1] = {0};
    const bool channels_page = is(page, "kanallar"), voice_page = is(page, "sesli");
    const nui_node *leading = &ui->nodes[list->first];
    const char *separator = strstr(leading->text, " · ");
    if (separator && (channels_page || voice_page))
        snprintf(detail, sizeof(detail), "%s", separator + strlen(" · "));
    else if (old && (channels_page || voice_page)) {
        const uint32_t old_text = labeled(ui, "Ayrıntı Üst Başlığı");
        if (old_text) snprintf(detail, sizeof(detail), "%s", ui->nodes[old_text].text);
    }
    if (old) nui_node_destroy(ui, ui->nodes[old].id);
    if (!detail_page(page)) return;

    const nui_handle root = ui->nodes[ui->root].id;
    nui_rect box;
    if (nui_bounds(ui, root, &box) != NUI_OK || box.width < 190) return;
    const nui_handle bar = panel(ui, root, (nui_rect){12, 9, box.width - 24, 45}, 0, 0, 0);
    if (!bar) return;
    nui_set_access_label(ui, bar, "Ayrıntı Üst Çubuğu", sizeof("Ayrıntı Üst Çubuğu") - 1);
    nui_layer(ui, bar, 4, 0);
    icon_button(ui, bar, (nui_rect){0, 2, 30, 41}, "Menü:geri", NUI_PATH_ICON_CHEVRON_LEFT);
    const char *title = channels_page ? (*detail ? detail : "Kanallar") :
        is(page, "yönetim") ? "Sunucuyu Yönet" : is(page, "temalar") ? "Ayarlar ve Görünüm" :
        voice_page ? "Sesli Sohbet" : "Bildirimler";
    float left = 46;
    if (channels_page) {
        const nui_handle badge = panel(ui, bar, (nui_rect){33, 2, 38, 38}, ICON_BG, BORDER, 10);
        label(ui, badge, (nui_rect){0, 0, 38, 38}, "N", 24, TEXT, true, true);
        left = 81;
    }
    nui_handle heading = element(ui, bar, NUI_TEXT, (nui_rect){left, 0, box.width - left - 133, 29});
    if (heading) {
        nui_set_access_label(ui, heading, "Ayrıntı Üst Başlığı", sizeof("Ayrıntı Üst Başlığı") - 1);
        nui_set_text(ui, heading, title, (uint32_t)strlen(title));
        nui_set_style(ui, heading, &(nui_style){.mask = NUI_STYLE_FOREGROUND | NUI_STYLE_FONT_SIZE,
                                               .foreground = TEXT, .font_size = 19});
        nui_set_appearance(ui, heading, &(nui_appearance){.version = NUI_MODERN_VERSION,
                                                         .flags = NUI_TEXT_BOLD | NUI_ELLIPSIS});
    }
    if (channels_page && preview)
        label(ui, bar, (nui_rect){left, 27, box.width - left - 120, 17},
              "42 çevrimiçi · 1.248 üye", 11, MUTED, false, false);
    if (voice_page && *detail)
        label(ui, bar, (nui_rect){left, 27, box.width - left - 100, 17}, detail, 11, MUTED, false, false);
    if (channels_page) {
        icon_button(ui, bar, (nui_rect){box.width - 111, 4, 37, 36}, "Menü:arkadaş", NUI_PATH_ICON_USER);
        icon_button(ui, bar, (nui_rect){box.width - 68, 4, 38, 36}, "Menü:kanal işlemleri", NUI_PATH_ICON_MENU);
    } else if (is(page, "yönetim")) {
        const nui_handle save = reference_button(ui, bar, (nui_rect){box.width - 100, 4, 75, 35},
                                       "Kaydet", "Menü:sunucu kaydet", NUI_GHOST);
        foreground(ui, save, ONLINE);
    } else if (is(page, "bildirimler")) {
        const nui_handle read = reference_button(ui, bar, (nui_rect){box.width - 145, 4, 120, 35},
                                       "Tümünü okundu yap", "Menü:bildirimleri oku", NUI_GHOST);
        foreground(ui, read, ACCENT);
    } else if (voice_page) {
        icon_button(ui, bar, (nui_rect){box.width - 66, 4, 39, 36}, "Menü:hoparlör", NUI_PATH_ICON_VOLUME_2);
    }
}

static void form_heading(nui_context *ui, nui_handle parent, float width, const char *name,
                         const char *title, float y)
{
    const uint32_t previous = labeled(ui, name);
    if (previous) nui_node_destroy(ui, ui->nodes[previous].id);
    const nui_handle art = panel(ui, parent, (nui_rect){0, 0, width, y + 28}, 0, 0, 0);
    if (!art) return;
    nui_set_access_label(ui, art, name, (uint32_t)strlen(name));
    label(ui, art, (nui_rect){17, y, width - 40, 26}, title, 18, TEXT, true, false);
}

static void reference_forms(nui_context *ui, const char *page, nui_rect *bounds, float foot, bool preview)
{
    const float w = bounds->width, x = bounds->x;
    if (is(page, "yönetim")) {
        const uint32_t form = place_named(ui, "Yönetim Formu", (nui_rect){x, 58, w, 150});
        if (form) {
            color(ui, ui->nodes[form].id, CARD, BORDER, 12);
            place_named(ui, "Yönetilen Sunucu Adı", (nui_rect){80, 31, w - 94, 36});
            place_named(ui, "Yönetilen Sunucu Açıklaması", (nui_rect){14, 96, w - 28, 39});
            const uint32_t previous = labeled(ui, "Yönetim Formu Süsleri");
            if (previous) nui_node_destroy(ui, ui->nodes[previous].id);
            const nui_handle art = panel(ui, ui->nodes[form].id, (nui_rect){0, 0, w, 149}, 0, 0, 0);
            if (art) {
                nui_set_access_label(ui, art, "Yönetim Formu Süsleri", sizeof("Yönetim Formu Süsleri") - 1);
                const nui_handle mark = panel(ui, art, (nui_rect){15, 17, 52, 52}, ICON_BG, BORDER, 12);
                label(ui, mark, (nui_rect){0, 0, 52, 52}, "N", 29, TEXT, true, true);
                icon_button(ui, art, (nui_rect){44, 54, 26, 25}, "Menü:sunucu web", NUI_PATH_ICON_EDIT);
                label(ui, art, (nui_rect){80, 6, w - 95, 24}, "Sunucu Adı", 12, MUTED, false, false);
                label(ui, art, (nui_rect){14, 73, w - 28, 23}, "Açıklama", 12, MUTED, false, false);
            }
        }
        bounds->y = 226;
    } else if (is(page, "arkadaşlar")) {
        const uint32_t obsolete_art = labeled(ui, "Yapım Formu Denetimleri");
        if (obsolete_art) nui_node_destroy(ui, ui->nodes[obsolete_art].id);
        const uint32_t form = labeled(ui, "Yapım Formu");
        if (form) {
            nui_rect tabs;
            const uint32_t tab = labeled(ui, "Mesaj Anahtarı");
            if (tab && nui_bounds(ui, ui->nodes[tab].id, &tabs) == NUI_OK) {
                const float y = tabs.y + tabs.height + 11;
                nui_place(ui, ui->nodes[form].id, &(nui_rect){x, y, w, 74});
                nui_layer(ui, ui->nodes[form].id, 0, 0);
                color(ui, ui->nodes[form].id, CARD, 0x633278ff, 11);
                form_heading(ui, ui->nodes[form].id, w, "Yapım Formu Başlığı", "Kişi Ekle", 3);
                place_named(ui, "İşlem Girdisi", (nui_rect){13, 33, w - 106, 31});
                place_named(ui, "İşlemi Onayla", (nui_rect){w - 86, 33, 72, 31});
                bounds->y = y + 82;
            }
        }
    } else if (is(page, "oluştur")) {
        const uint32_t options = place_named(ui, "Yapım İşlemleri", (nui_rect){x, 54, w, 242});
        if (options) {
            color(ui, ui->nodes[options].id, 0, 0, 0);
            place_named(ui, "Yapım Başlığı", (nui_rect){1, 0, w - 2, 26});
            const uint32_t previous = labeled(ui, "Oluşturma Kartı Ayrıntıları");
            if (previous) nui_node_destroy(ui, ui->nodes[previous].id);
            const nui_handle art = panel(ui, ui->nodes[options].id, (nui_rect){0, 0, w, 242}, 0, 0, 0);
            if (art) {
                nui_set_access_label(ui, art, "Oluşturma Kartı Ayrıntıları", sizeof("Oluşturma Kartı Ayrıntıları") - 1);
                label(ui, art, (nui_rect){1, 25, w - 4, 21},
                      "Topluluk oluştur veya arkadaşlarınla bağlantı kur.", 12, MUTED, false, false);
                const char *const names[] = {"Sunucu Yapma Seçimi", "Sohbet Başlat Seçimi", "Davetle Katıl Seçimi"};
                const char *const titles[] = {"Sunucu Oluştur", "Sohbet Başlat", "Davet Bağlantısıyla Katıl"};
                const char *const lines[] = {"Kendi topluluğunu kur.", "Arkadaşlarınla özel sohbet başlat.",
                                             "Var olan bir sunucuya katıl."};
                const enum nui_path_icon icons[] = {NUI_PATH_ICON_GRID, NUI_PATH_ICON_DOCUMENT, NUI_PATH_ICON_LINK};
                for (unsigned i = 0; i < 3; ++i) {
                    float y = 53 + i * 66;
                    const uint32_t slot = place_named(ui, names[i], (nui_rect){0, y, w, 57});
                    if (slot) {
                        color(ui, ui->nodes[slot].id, CARD, BORDER, 12);
                        foreground(ui, ui->nodes[slot].id, 0);
                    }
                    label(ui, art, (nui_rect){54, y + 5, w - 99, 26}, titles[i], 15, TEXT, true, false);
                    icon(ui, art, (nui_rect){14, y + 17, 22, 22}, icons[i]);
                    label(ui, art, (nui_rect){54, y + 30, w - 94, 23}, lines[i], 11, MUTED, false, false);
                    icon(ui, art, (nui_rect){w - 33, y + 22, 13, 13}, NUI_PATH_ICON_CHEVRON_RIGHT);
                }
            }
        }
        const uint32_t form = labeled(ui, "Yapım Formu");
        if (form && !(ui->nodes[form].modern.flags & NUI_HIDDEN)) {
            const uint32_t desc = labeled(ui, "Sunucu Açıklaması");
            const uint32_t confirm = labeled(ui, "İşlemi Onayla");
            const bool creating = confirm && is(ui->nodes[confirm].text, "Sunucuyu Oluştur");
            if (desc && creating && preview) nui_set_visible(ui, ui->nodes[desc].id, 0);
            const float y = fminf(foot - 152, 314), height = fmaxf(152, foot - y - 4);
            nui_place(ui, ui->nodes[form].id, &(nui_rect){0, y, w + 2 * x, height});
            nui_layer(ui, ui->nodes[form].id, 1, 0);
            color(ui, ui->nodes[form].id, CARD, BORDER, 16);
            form_heading(ui, ui->nodes[form].id, w + 2 * x, "Yapım Formu Başlığı",
                         creating ? "Sunucu Oluştur" : "Oluştur veya katıl", 23);
            const uint32_t input = place_named(ui, "İşlem Girdisi", (nui_rect){creating ? 116 : 18, 103,
                                                           creating ? w - 111 : w - 12, 38});
            if (input && creating) {
                static const char example[] = "Örn: Nopen Geliştiriciler";
                nui_set_placeholder(ui, ui->nodes[input].id, example, sizeof(example) - 1);
            }
            if (creating && !preview) place_named(ui, "Sunucu Açıklaması", (nui_rect){18, 155, w - 12, 34});
            place_named(ui, "İşlemi Onayla", (nui_rect){18, height - 47, w - 12, 40});
            const uint32_t marker = labeled(ui, "Görünürlük İşareti");
            const bool invite_only = marker && ui->nodes[marker].position.y > 247;
            const uint32_t previous = labeled(ui, "Yapım Formu Denetimleri");
            if (previous) nui_node_destroy(ui, ui->nodes[previous].id);
            const nui_handle art = panel(ui, ui->nodes[form].id, (nui_rect){0, 0, w + 2*x, height}, 0, 0, 0);
            if (art) {
                nui_set_access_label(ui, art, "Yapım Formu Denetimleri", sizeof("Yapım Formu Denetimleri") - 1);
                panel(ui, art, (nui_rect){(w + 2*x - 69) / 2, 10, 69, 4}, MUTED, 0, 2);
                icon_button(ui, art, (nui_rect){w - 18, 22, 29, 27}, "Menü:oluştur kapat", NUI_PATH_ICON_CLOSE);
                if (creating) {
                    const nui_handle circle = panel(ui, art, (nui_rect){27, 86, 66, 66}, CARD, MUTED, 33);
                    panel(ui, circle, (nui_rect){5, 5, 56, 56}, CARD, BORDER, 28);
                    icon_button(ui, circle, (nui_rect){9, 9, 48, 48}, "Menü:sunucu ikon", NUI_PATH_ICON_PHOTO);
                    label(ui, art, (nui_rect){27, 157, 66, 19}, "İkon Seç", 10, MUTED, false, true);
                    label(ui, art, (nui_rect){116, 76, w - 122, 24}, "Sunucu Adı", 13, TEXT, true, false);
                    if (height >= 305) {
                        label(ui, art, (nui_rect){20, 185, w - 18, 21}, "Görünürlük", 14, TEXT, true, false);
                        const char *const names[] = {"Herkese Açık", "Sadece Davetle"};
                        const char *const actions[] = {"Menü:herkese açık", "Menü:sadece davetle"};
                        for (unsigned i = 0; i < 2; ++i) {
                            const float row_y = 209 + i * 43;
                            panel(ui, art, (nui_rect){18, row_y, w - 12, 34}, 0x11141cff, BORDER, 9);
                            icon(ui, art, (nui_rect){29, row_y + 8, 17, 17}, i ? NUI_PATH_ICON_LOCK : NUI_PATH_ICON_GLOBE);
                            label(ui, art, (nui_rect){54, row_y + 1, w - 102, 32}, names[i], 13, TEXT, !i, false);
                            panel(ui, art, (nui_rect){w - 28, row_y + 11, 12, 12}, 0, MUTED, 6);
                            reference_button(ui, art, (nui_rect){18, row_y, w - 12, 34}, "",
                                             preview ? "Önizleme Görünürlüğü" : actions[i], NUI_GHOST);
                        }
                        const nui_handle dot = panel(ui, art, (nui_rect){w - 28, invite_only ? 263.f : 220.f, 12, 12},
                                                     ACCENT, 0, 6);
                        nui_set_access_label(ui, dot, "Görünürlük İşareti", sizeof("Görünürlük İşareti") - 1);
                    }
                }
            }
        }
    }
}
