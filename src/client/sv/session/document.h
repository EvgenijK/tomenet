#ifndef SV_DOCUMENT_H
#define SV_DOCUMENT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { SV_DOCUMENT_TEXT_BYTES = 160, SV_DOCUMENT_ROWS = 43 };

typedef struct {
    bool present;
    unsigned char attr;
    char text[SV_DOCUMENT_TEXT_BYTES];
} SvDocumentLine;

typedef struct {
    bool requested, searching;
    uint64_t page_revision;
    int rows, page_size;
    int32_t first, total;
    SvDocumentLine title, lines[SV_DOCUMENT_ROWS];
} SvDocument;

void sv_document_begin(SvDocument *, int map_rows);
bool sv_document_dismiss_on_press(const SvDocument *);
void sv_document_requested(SvDocument *, int32_t first, bool searching);
void sv_document_line(SvDocument *, int32_t total, int32_t row,
    unsigned char attr, const char text[SV_DOCUMENT_TEXT_BYTES]);
void sv_document_position(SvDocument *, int32_t first);

#endif
