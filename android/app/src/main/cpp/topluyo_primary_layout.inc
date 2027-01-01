/* Reference coordinates are in pixels on the supplied 1080 × 1920 artboards. */
static nui_rect design_box(float x, float y, float w, float h, float sx, float sy)
{
    return (nui_rect){x * sx, y * sy, w * sx, h * sy};
}

#include "topluyo_login_layout.inc"

static bool primary_reference(const nui_context *ui, const char *page)
{
    return ui->height >= ui->width * 1.62f &&
           (is(page, "sunucular") || is(page, "sunucum") || is(page, "dm") ||
            is(page, "keşfet") || is(page, "sohbet") || is(page, "profil"));
}

static void reference_search(nui_context *ui, const char *page)
{
    const uint32_t old = labeled(ui, "Arama Çerçevesi"), field = labeled(ui, "Sunucu Arama");
    const bool visible = primary_reference(ui, page) &&
        (is(page, "sunucular") || is(page, "dm") || is(page, "keşfet"));
    if (!field) return;
    if (old) nui_set_visible(ui, ui->nodes[old].id, visible);
    if (!visible) {
        color(ui, ui->nodes[field].id, CARD, BORDER, 10);
        return;
    }
    const float sx = ui->width / 1080.f, sy = ui->height / 1920.f;
    const float y = is(page, "keşfet") ? 572.f : 327.f;
    const nui_rect bounds = design_box(38, y, 1004, 96, sx, sy);
    nui_handle frame = old ? ui->nodes[old].id : panel(ui, ui->nodes[ui->root].id, bounds, CARD, BORDER, 11);
    if (!frame) return;
    if (!old) {
        nui_set_access_label(ui, frame, "Arama Çerçevesi", sizeof("Arama Çerçevesi") - 1);
        icon_button(ui, frame, (nui_rect){4, 0, 34, bounds.height}, "Arama Alanına Git", NUI_PATH_ICON_SEARCH);
    }
    nui_place(ui, frame, &bounds);
    const uint32_t icon_slot = labeled(ui, "Arama Alanına Git");
    if (icon_slot)
        nui_place(ui, ui->nodes[icon_slot].id, &((nui_rect){7 * sx, 16 * sy, 68 * sx, 64 * sy}));
    color(ui, ui->nodes[field].id, 0, 0, 0);
    nui_place(ui, ui->nodes[field].id, &((nui_rect){bounds.x + 71 * sx, bounds.y, bounds.width - 71 * sx, bounds.height}));
    nui_layer(ui, ui->nodes[field].id, 1, 0);
}

static void controls_reference(nui_context *ui, const char *page)
{
    if (!primary_reference(ui, page)) return;
    const float sx = ui->width / 1080.f, sy = ui->height / 1920.f;
    place_named(ui, "Marka Adı", design_box(38, 35, 1004, 99, sx, sy));
    if (!is(page, "sohbet"))
        place_named(ui, "Alt Menü", design_box(0, 1751, 1080, 169, sx, sy));
    if (is(page, "sunucular") || is(page, "sunucum") || is(page, "dm")) {
        const bool own = is(page, "sunucum"), dm = is(page, "dm");
        const float height = own ? 97 : 102;
        place_named(ui, dm ? "Mesaj Anahtarı" : "Sunucu Anahtarı",
                    design_box(38, own ? 177 : 188, 1004, height, sx, sy));
        place_named(ui, dm ? "Mesajlar Sekmesi" : "Sunucularım Sekmesi", design_box(0, 0, 502, height, sx, sy));
        place_named(ui, dm ? "Arkadaşlar Sekmesi" : "Sunucum Sekmesi", design_box(502, 0, 502, height, sx, sy));
    }
    if (is(page, "keşfet")) place_named(ui, "Keşif Afişi", design_box(37, 171, 1005, 377, sx, sy));
    if (is(page, "profil")) {
        place_named(ui, "Profil Kimliği", design_box(37, 177, 1005, 453, sx, sy));
        place_named(ui, "Profil Eylemleri", design_box(369, 496, 638, 93, sx, sy));
        place_named(ui, "Profil Düzenleme", design_box(0, 0, 346, 93, sx, sy));
        place_named(ui, "Profil Paylaşma", design_box(367, 0, 271, 93, sx, sy));
        const uint32_t actions = labeled(ui, "Profil Eylemleri");
        if (actions) nui_layer(ui, ui->nodes[actions].id, 1, 0);
    }
    if (is(page, "sohbet"))
        place_named(ui, "Sohbet İşlemleri", design_box(25, 1779, 1030, 111, sx, sy));
}

static void reference_list(nui_context *ui, const char *page, nui_node *list, nui_rect *bounds, bool preview)
{
    if (!primary_reference(ui, page)) return;
    const float sx = ui->width / 1080.f, sy = ui->height / 1920.f;
    if (is(page, "sunucum") && list->first &&
        (is(ui->nodes[list->first].text, "Henüz bir sunucun yok") ||
         is(ui->nodes[list->first].label, "Henüz bir sunucun yok"))) return;
    if (is(page, "profil")) {
        const uint32_t form = labeled(ui, "Profil Düzenleme Formu");
        if (form && !(ui->nodes[form].modern.flags & NUI_HIDDEN)) {
            nui_place(ui, ui->nodes[form].id, &(nui_rect){37 * sx, 649 * sy, 1005 * sx, 198});
            bounds->y = 649 * sy + 207;
        } else bounds->y = 657 * sy;
    } else if (is(page, "sohbet")) {
        const uint32_t search = labeled(ui, "Sunucu Arama");
        if (!search || (ui->nodes[search].modern.flags & NUI_HIDDEN)) bounds->y = 23 * sy;
    } else bounds->y = (is(page, "sunucular") ? 462 : is(page, "dm") ? 452 :
                       is(page, "sunucum") ? 301 : 698) * sy;
    bounds->x = (is(page, "sohbet") ? 23 : 38) * sx;
    bounds->width = (is(page, "sohbet") ? 1035 : 1004) * sx;
    const uint32_t themes = labeled(ui, "Temalara Git");
    if (themes && is(page, "profil") && preview) nui_set_visible(ui, ui->nodes[themes].id, 0);
}
