#ifndef TOPLUYO_CARDS_H
#define TOPLUYO_CARDS_H

#include "nopenui/document.h"

/* Upgrade the document's retained list entries in place. Their handles still
 * belong to the document, including clearing and reload of individual pages. */
void topluyo_style_page(nui_document *document, const char *page, bool preview);
nui_status topluyo_bootstrap_step(nui_document *document);
void topluyo_card_tap(nui_document *document, float pixel_x, float pixel_y);
void topluyo_search_cards(nui_document *document);

#endif
