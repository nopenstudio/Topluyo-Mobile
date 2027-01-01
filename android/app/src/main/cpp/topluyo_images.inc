typedef struct {
    nui_context *ui;
    char *data;
    size_t capacity;
    size_t length;
} avatar_snapshot;

static void visit_avatar(void *user, const nui_paint_item_v3 *paint)
{
    avatar_snapshot *snapshot = user;
    nui_context *ui = snapshot->ui;
    const uint32_t index = nui_slot(ui, paint->handle);
    if (!index) return;
    const nui_node *node = &ui->nodes[index];
    static const char circular[] = "Topluyo Daire Görsel:";
    static const char square[] = "Topluyo Kare Görsel:";
    bool circle = !strncmp(node->label, circular, sizeof(circular) - 1);
    static const char local[] = "Yerel Görsel ";
    char target[32];
    const char *title;
    if (!strncmp(node->label, local, sizeof(local) - 1)) {
        const char *mode = node->label + sizeof(local) - 1;
        if ((mode[0] != '0' && mode[0] != '1') || mode[1] != ':') return;
        circle = mode[0] == '1';
        snprintf(target, sizeof(target), "ref:%.19s", mode + 2);
        title = target;
    } else {
        if (!circle && strncmp(node->label, square, sizeof(square) - 1)) return;
        const char *id = node->label + (circle ? sizeof(circular) : sizeof(square)) - 1;
        if (*id) snprintf(target, sizeof(target), "id:%.19s", id);
        title = *id ? target : ui->nodes[node->parent].label;
    }
    if (!*title || strpbrk(title, "\t\r\n")) return;
    const nui_rect b = paint->base.item.bounds, clip = paint->base.item.clip;
    if (clip.width <= 0 || clip.height <= 0) return;
    const float scale = ui->scale;
    const size_t left = snapshot->capacity - snapshot->length;
    const int used = snprintf(snapshot->data + snapshot->length, left,
        "%d\t%.1f\t%.1f\t%.1f\t%.1f\t%.1f\t%.1f\t%.1f\t%.1f\t%s\n", circle,
        b.x * scale, b.y * scale, b.width * scale, b.height * scale,
        clip.x * scale, clip.y * scale, clip.width * scale, clip.height * scale, title);
    if (used > 0 && (size_t)used < left) snapshot->length += (size_t)used;
}


size_t topluyo_image_targets(nui_document *document, char *output, size_t capacity)
{
    nui_context *ui = nui_document_ui(document);
    if (!ui || !output || !capacity) return 0;
    avatar_snapshot snapshot = {.ui = ui, .data = output, .capacity = capacity};
    nui_visit_v3(ui, visit_avatar, &snapshot);
    return snapshot.length;
}
