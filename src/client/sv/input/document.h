#ifndef SV_DOCUMENT_INPUT_H
#define SV_DOCUMENT_INPUT_H
#include "input/text-field.h"
#include "session/document.h"
#include "result.h"

enum { SV_DOCUMENT_SEARCH_BYTES = 60 };
typedef enum {
    SV_DOCUMENT_EDIT_NONE, SV_DOCUMENT_EDIT_GOTO,
    SV_DOCUMENT_EDIT_SEARCH, SV_DOCUMENT_EDIT_REGEXP
} SvDocumentEdit;

typedef struct {
    SvDocumentEdit edit;
    bool search_available, regexp_available, show_end;
    int column;
    size_t cursor, anchor;
    char draft[SV_DOCUMENT_SEARCH_BYTES + 1];
} SvDocumentInputView;

typedef struct {
    int32_t first;
    bool requested, searching, regexp, close;
    char text[SV_DOCUMENT_SEARCH_BYTES + 2]; /* Optional reverse prefix + NUL. */
} SvDocumentCommand;

typedef struct {
    int column;
    SvDocumentEdit edit;
    SvTextField field;
    bool regexp, show_end;
    char last_search[SV_DOCUMENT_SEARCH_BYTES + 1];
} SvDocumentInput;

void sv_document_input_reset(SvDocumentInput *);
SvDocumentInputView sv_document_input_view(const SvDocumentInput *);
SvResult sv_document_input_key(SvDocumentInput *, const SvDocument *, bool search,
    bool regexp, unsigned char key, SvDocumentCommand *);
SvResult sv_document_input_edit(SvDocumentInput *, const SvDocument *, bool regexp,
    SvEditKey, SvDocumentCommand *);
SvResult sv_document_input_text(SvDocumentInput *, const char *text, bool paste);

#endif
