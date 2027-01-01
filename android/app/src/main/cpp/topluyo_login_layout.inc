static void login_button(nui_context *ui, uint32_t slot, uint32_t fill, uint32_t ink, float radius)
{
    if (!slot) return;
    const nui_handle button_id = ui->nodes[slot].id;
    nui_appearance style = ui->nodes[slot].modern;
    style.variant = NUI_GHOST;
    style.flags |= NUI_TEXT_BOLD | NUI_TEXT_FIT;
    style.flags &= ~(NUI_GRADIENT | NUI_ACCENT_GRADIENT | NUI_HIGHLIGHT);
    nui_set_appearance(ui, button_id, &style);
    color(ui, button_id, fill, 0, radius);
    foreground(ui, button_id, ink);
}

static void login_submit(nui_context *ui, uint32_t slot, nui_handle art, nui_rect box, float radius)
{
    if (!slot) return;
    login_button(ui, slot, 0, TEXT, radius);
    nui_layer(ui, ui->nodes[slot].id, 1, 0);
    if (!art) return;
    const nui_handle gradient = panel(ui, art, box, 0xc026d3ff, 0, radius);
    nui_set_appearance(ui, gradient, &(nui_appearance){
        .version = NUI_MODERN_VERSION, .flags = NUI_ROUND_CLIP,
        .corner = {radius, radius, radius, radius},
    });
    const unsigned steps = 16;
    for (unsigned i = 0; i < steps; i++) {
        const uint32_t ink = ((192 + 25 * i / (steps - 1)) << 24) |
                             ((38 + 32 * i / (steps - 1)) << 16) |
                             ((211 + 28 * i / (steps - 1)) << 8) | 255u;
        panel(ui, gradient, (nui_rect){0, box.height * i / steps, box.width,
                                       box.height / steps + .5f}, ink, 0, 0);
    }
}

static void login_surface(nui_context *ui, uint32_t slot, uint32_t fill, uint32_t border, float radius)
{
    if (slot) color(ui, ui->nodes[slot].id, fill, border, radius);
}

static void login_layout(nui_context *ui)
{
    const uint32_t screen = labeled(ui, "Giriş Ekranı");
    if (!screen || (ui->nodes[screen].modern.flags & NUI_HIDDEN)) return;
    const float width = fminf(420, ui->width - 32);
    const float unit = fminf(1, fminf(ui->height / 570, width / 318));
    if (unit <= 0) return;
    const float left = (ui->width - width) * .5f;
    const float top = fmaxf(12 * unit, (ui->height - 518 * unit) * .5f);
    const float card_y = top + 164 * unit, card_h = 346 * unit;
    const float inset = 17 * unit, content = width - 2 * inset;
    const uint32_t form = place_named(ui, "Giriş Formu", (nui_rect){left, card_y, width, card_h});
    if (!form) return;

    const nui_handle screen_id = ui->nodes[screen].id;
    nui_place(ui, screen_id, &(nui_rect){0, 0, ui->width, ui->height});
    nui_layout_options form_layout = ui->nodes[form].layout;
    form_layout.padding = 0;
    nui_set_layout(ui, ui->nodes[form].id, &form_layout);
    login_surface(ui, screen, CANVAS, 0, 0);
    login_surface(ui, form, CARD, BORDER, 16);

    const float tab_h = 44 * unit, half = content * .5f, gap = 3 * unit;
    const uint32_t segmented = place_named(ui, "Giriş Seçenekleri", (nui_rect){inset, inset, content, tab_h});
    login_surface(ui, segmented, CARD, BORDER, tab_h * .5f);
    const uint32_t email_tab = place_named(ui, "Hesap Sekmesi",
        (nui_rect){gap, gap, half - gap, tab_h - 2 * gap});
    const uint32_t key_tab = place_named(ui, "Cihaz Sekmesi",
        (nui_rect){half, gap, half - gap, tab_h - 2 * gap});
    const nui_rect fields = {inset, 76 * unit, content, 191 * unit};
    const uint32_t account = place_named(ui, "Hesap Girişi", fields);
    const uint32_t device = place_named(ui, "Cihaz Girişi", fields);
    const bool email_active = account && !(ui->nodes[account].modern.flags & NUI_HIDDEN);
    login_button(ui, email_tab, email_active ? 0xc026d3ff : 0, email_active ? TEXT : MUTED, tab_h * .5f);
    login_button(ui, key_tab, email_active ? 0 : 0xc026d3ff, email_active ? MUTED : TEXT, tab_h * .5f);
    login_surface(ui, account, 0, 0, 0);
    login_surface(ui, device, 0, 0, 0);

    const uint32_t old = labeled(ui, "Giriş Referans Çizimi");
    if (old) nui_node_destroy(ui, ui->nodes[old].id);
    const nui_handle art = panel(ui, screen_id, (nui_rect){0, 0, ui->width, ui->height}, 0, 0, 0);
    nui_set_access_label(ui, art, "Giriş Referans Çizimi", sizeof("Giriş Referans Çizimi") - 1);
    const float mark_size = 77 * unit;
    const nui_handle mark = panel(ui, art,
        (nui_rect){(ui->width - mark_size) * .5f, top, mark_size, mark_size}, STRONG, 0, 22 * unit);
    icon(ui, mark, (nui_rect){12 * unit, 12 * unit, 53 * unit, 53 * unit}, NUI_PATH_ICON_SMILE);
    local_image(ui, mark, "login-logo", false);
    label(ui, art, (nui_rect){left, top + 86 * unit, width, 42 * unit}, "Topluyo", 32 * unit, TEXT, true, true);
    label(ui, art, (nui_rect){left, top + 129 * unit, width, 22 * unit},
          "Topluluklarına yeniden bağlan.", 13 * unit, MUTED, false, true);

    const uint32_t previous_fields = labeled(ui, "Giriş Eylem Zemini");
    if (previous_fields) nui_node_destroy(ui, ui->nodes[previous_fields].id);
    const uint32_t active = email_active ? account : device;
    if (!active) return;
    const nui_handle actions = panel(ui, ui->nodes[active].id, (nui_rect){0, 0, content, fields.height}, 0, 0, 0);
    nui_set_access_label(ui, actions, "Giriş Eylem Zemini", sizeof("Giriş Eylem Zemini") - 1);

    const float field_h = 46 * unit, action_w = 83 * unit;
    const nui_rect submit = {0, 145 * unit, content, 46 * unit};
    const uint32_t demo = place_named(ui, "Önizleme", (nui_rect){inset, 294 * unit, content, 36 * unit});
    login_button(ui, demo, 0, ACCENT, 10);
    if (email_active) {
        const uint32_t email = place_named(ui, "E Posta Adresi", (nui_rect){0, 22 * unit, content, field_h});
        login_surface(ui, email, 0x0f121aff, BORDER, 10);
        place_named(ui, "E Posta Etiketi", (nui_rect){1, 0, content, 18 * unit});
        place_named(ui, "Parola Etiketi", (nui_rect){1, 77 * unit, content, 18 * unit});
        const uint32_t wrap = place_named(ui, "Parola Kutusu", (nui_rect){0, 99 * unit, content, field_h});
        login_surface(ui, wrap, 0x0f121aff, BORDER, 10);
        const uint32_t password = place_named(ui, "Hesap Parolası", (nui_rect){0, 0, content - field_h, field_h});
        login_surface(ui, password, 0, 0, 10);
        if (wrap) {
            const uint32_t old_eye = labeled(ui, "Parola Görünürlüğü");
            if (old_eye) nui_node_destroy(ui, ui->nodes[old_eye].id);
            const uint32_t old_glyph = labeled(ui, "Parola Gözü");
            if (old_glyph) nui_node_destroy(ui, ui->nodes[old_glyph].id);
            const bool masked = password && (ui->nodes[password].modern.flags & NUI_MASK_TEXT);
            const nui_handle glyph = icon(ui, ui->nodes[wrap].id,
                (nui_rect){content - field_h + 11 * unit, 11 * unit, 24 * unit, 24 * unit},
                                          masked ? NUI_PATH_ICON_EYE : NUI_PATH_ICON_EYE_OFF);
            nui_set_access_label(ui, glyph, "Parola Gözü", sizeof("Parola Gözü") - 1);
            foreground(ui, glyph, MUTED);
            button(ui, ui->nodes[wrap].id, (nui_rect){content - field_h, 0, field_h, field_h},
                   "", "Parola Görünürlüğü", NUI_GHOST);
        }
        const nui_rect lower_submit = {submit.x, submit.y + 12 * unit, submit.width, submit.height};
        nui_place(ui, actions, &(nui_rect){0, 0, content, 203 * unit});
        nui_place(ui, ui->nodes[account].id, &(nui_rect){fields.x, fields.y, content, 203 * unit});
        login_submit(ui, place_named(ui, "Hesapla Bağlan", lower_submit), actions, lower_submit, 10);
    } else {
        place_named(ui, "Giriş Başlığı", (nui_rect){1, 0, content, 18 * unit});
        const uint32_t wrap = place_named(ui, "Anahtar Kutusu", (nui_rect){0, 22 * unit, content, field_h});
        login_surface(ui, wrap, 0x0f121aff, BORDER, 10);
        const uint32_t key = place_named(ui, "Oturum Anahtarı", (nui_rect){0, 0, content - action_w, field_h});
        login_surface(ui, key, 0, 0, 10);
        const uint32_t paste = place_named(ui, "Panodan Al",
            (nui_rect){content - action_w, 0, action_w, field_h});
        login_button(ui, paste, 0, ACCENT, 10);
        const uint32_t device_help = place_named(ui, "Cihaz Yardımı", (nui_rect){1, 79 * unit, content, 19 * unit});
        const uint32_t key_help = place_named(ui, "Anahtar Yardımı", (nui_rect){1, 100 * unit, content, 19 * unit});
        if (device_help) foreground(ui, ui->nodes[device_help].id, MUTED);
        if (key_help) foreground(ui, ui->nodes[key_help].id, MUTED);
        if (account) {
            const uint32_t password = labeled(ui, "Hesap Parolası");
            if (password) {
                nui_appearance style = ui->nodes[password].modern;
                style.flags |= NUI_MASK_TEXT;
                nui_set_appearance(ui, ui->nodes[password].id, &style);
            }
        }
        login_submit(ui, place_named(ui, "Bağlanma", submit), actions, submit, 10);
    }
}
