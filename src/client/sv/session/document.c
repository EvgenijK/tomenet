#include "session/document.h"
#include <string.h>

void sv_document_begin(SvDocument *document, int map_rows)
{
    int rows = map_rows == 44 ? 44 : 22;
    *document = (SvDocument){.rows = rows, .page_size = rows - 2};
}

bool sv_document_dismiss_on_press(const SvDocument *document)
{
    if (!document) return false;
    /* SPECIAL_OTHER has no document type. Allow dismissal while the
     * caption is loading, and recognise the captions used for item info. */
    if (!document->title.present) return true;
    const char *title = document->title.text;
    return strstr(title, "Item Details") || strstr(title, "Basic Item Information") ||
        strstr(title, "Cheque Details") || !strcmp(title, "Information") ||
        strstr(title, "\377wInformation\377W]");
}

void sv_document_requested(SvDocument *document, int32_t first, bool searching)
{
    document->requested = true;
    ++document->page_revision;
    document->searching = searching;
    document->first = first;
    memset(document->lines, 0, sizeof(document->lines));
}

void sv_document_position(SvDocument *document, int32_t first)
{
    if (document->requested && first >= 0) document->first = first;
}

void sv_document_line(SvDocument *document, int32_t total, int32_t row,
    unsigned char attr, const char text[SV_DOCUMENT_TEXT_BYTES])
{
    if (!document->requested || row < -1) return;
    int longest_page = document->rows - 1;
    if (row >= longest_page) {
        int64_t divisor = (int64_t)row - longest_page + 1;
        if (divisor <= longest_page)
            document->page_size = longest_page - longest_page % divisor;
        return;
    }

    document->total = total > 0 ? total : 0;
    if (row == longest_page - 1) document->page_size = longest_page;
    if (!document->searching && document->first < document->total &&
        document->first > document->total - document->page_size) {
        document->first = document->total - document->page_size;
        if (document->first < 0) document->first = 0;
    }

    if (row == 0) memset(document->lines, 0, sizeof(document->lines));
    SvDocumentLine *line = row == -1 ? &document->title : &document->lines[row];
    memcpy(line->text, text, sizeof(line->text));
    line->attr = attr;
    line->present = true;
}
