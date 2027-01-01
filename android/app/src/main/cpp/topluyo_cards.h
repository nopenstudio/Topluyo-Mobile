#ifndef TOPLUYO_CARDS_H
#define TOPLUYO_CARDS_H

#include <stddef.h>
#include "nopenui/document.h"

enum topluyo_card_action {
    TOPLUYO_ACTION_NONE, TOPLUYO_ACTION_JOIN, TOPLUYO_ACTION_CHANNEL, TOPLUYO_ACTION_VOICE_PREVIEW,
    TOPLUYO_ACTION_SERVER, TOPLUYO_ACTION_DM, TOPLUYO_ACTION_MENU,
};

/* Upgrade the document's retained list entries in place. Their handles still
 * belong to the document, including clearing and reload of individual pages. */
void topluyo_style_page(nui_document *document, const char *page, bool preview);
nui_status topluyo_press(nui_document *document, const char *label);
nui_status topluyo_input(nui_document *, const nui_input *, enum topluyo_card_action *,
                         char value[NUI_ACCESS_LABEL_LIMIT + 1]);
size_t topluyo_image_targets(nui_document *, char *, size_t);
void topluyo_search_cards(nui_document *document);

#endif
