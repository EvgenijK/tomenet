#include "input/document.h"
#include <stdlib.h>
#include <string.h>

void sv_document_input_reset(SvDocumentInput *input)
{
    input->column = 0;
    input->edit = SV_DOCUMENT_EDIT_NONE;
    input->show_end = false;
}

SvDocumentInputView sv_document_input_view(const SvDocumentInput *input)
{
    SvDocumentInputView view = {.edit = input->edit, .column = input->column,
        .show_end = input->show_end};
    if (input->edit != SV_DOCUMENT_EDIT_NONE) {
        memcpy(view.draft, input->field.bytes, input->field.length + 1);
        view.cursor = input->field.cursor;
        view.anchor = input->field.anchor;
    }
    return view;
}

static void page(SvDocumentCommand *command, const SvDocument *document,
    int64_t row, bool regexp, const char *query, bool reverse)
{
    int32_t last = document->total > document->page_size ?
        document->total - document->page_size : 0;
    bool searching = query && *query;
    if (row >= document->total) row = 0;
    else if (row < 0) row = last;
    else if (!searching && row > last) row = last;
    *command = (SvDocumentCommand){.first = (int32_t)row, .requested = true,
        .searching = searching, .regexp = regexp};
    if (searching) {
        if (reverse) command->text[0] = (char)251;
        memcpy(command->text + reverse, query, strlen(query) + 1);
    }
}

static void begin_edit(SvDocumentInput *input, SvDocumentEdit edit)
{
    input->edit = edit;
    if (edit == SV_DOCUMENT_EDIT_GOTO) sv_text_begin(&input->field, "0", 10, false);
    else sv_text_begin(&input->field, input->last_search, SV_DOCUMENT_SEARCH_BYTES, false);
}

SvResult sv_document_input_edit(SvDocumentInput *input, const SvDocument *document,
    bool regexp, SvEditKey key, SvDocumentCommand *command)
{
    SvDocumentEdit edit = input->edit;
    if (edit == SV_DOCUMENT_EDIT_NONE) return SV_WAITING;
    sv_text_key(&input->field, key);
    if (!input->field.cancelled && !input->field.accepted) return SV_OK;
    input->edit = SV_DOCUMENT_EDIT_NONE;
    if (edit == SV_DOCUMENT_EDIT_GOTO) {
        if (input->field.accepted)
            page(command, document, strtoll(input->field.bytes, NULL, 10),
                regexp && input->regexp, NULL, false);
    } else {
        /* Legacy switches regexp mode even when its editor is cancelled. */
        input->regexp = edit == SV_DOCUMENT_EDIT_REGEXP;
        if (input->field.accepted) {
            memcpy(input->last_search, input->field.bytes, input->field.length + 1);
            page(command, document, document->first, regexp && input->regexp,
                input->last_search, false);
        }
    }
    if(command->requested)input->show_end=false;
    return SV_OK;
}

SvResult sv_document_input_text(SvDocumentInput *input, const char *text, bool paste)
{
    if (input->edit == SV_DOCUMENT_EDIT_NONE) return SV_WAITING;
    if (!text) return SV_INVALID;
    SvTextResult result = paste ? sv_text_paste(&input->field, text, strlen(text)) :
        sv_text_insert_utf8(&input->field, text);
    return result == SV_TEXT_OK || result == SV_TEXT_TRUNCATED ? SV_OK : SV_INVALID;
}

SvResult sv_document_input_key(SvDocumentInput *input, const SvDocument *document,
    bool search, bool regexp, unsigned char key, SvDocumentCommand *command)
{
    if (input->edit != SV_DOCUMENT_EDIT_NONE) {
        SvEditKey edit;
        switch (key) {
        case 27:edit=SV_EDIT_CANCEL;break;
        case '\r':case '\n':edit=SV_EDIT_ACCEPT;break;
        case 1:edit=SV_EDIT_LEFT;break;
        case 19:edit=SV_EDIT_RIGHT;break;
        case 17:edit=SV_EDIT_WORD_LEFT;break;
        case 23:edit=SV_EDIT_WORD_RIGHT;break;
        case 22:edit=SV_EDIT_HOME;break;
        case 2:edit=SV_EDIT_END;break;
        case 5:edit=SV_EDIT_WORD_DELETE;break;
        case 4:edit=SV_EDIT_DELETE;break;
        case 8:case 127:edit=SV_EDIT_BACKSPACE;break;
        default: {
            if (key < 32 || key > 126) return SV_WAITING;
            const char text[] = {(char)key, 0};
            return sv_document_input_text(input, text, false);
        }
        }
        return sv_document_input_edit(input, document, regexp, edit, command);
    }
    if (key == 27 || key == 17) {
        *command = (SvDocumentCommand){.close = true};
        return SV_OK;
    }
    if (!document->requested) return SV_WAITING;
    switch (key) {
    case '#': begin_edit(input, SV_DOCUMENT_EDIT_GOTO);return SV_OK;
    case 's':
        if (!search) return SV_WAITING;
        begin_edit(input, SV_DOCUMENT_EDIT_SEARCH);return SV_OK;
    case 'r':
        if (!regexp) return SV_WAITING;
        begin_edit(input, SV_DOCUMENT_EDIT_REGEXP);return SV_OK;
    case 'd':case 'D':
        if (!search || !*input->last_search) return SV_WAITING;
        page(command, document, document->first, regexp && input->regexp,
            input->last_search, key == 'D');
        input->show_end = false;
        return SV_OK;
    case '4':case '<':case 'h':
        if (input->column >= 40) input->column -= 40;
        return SV_OK;
    case '6':case '>':case 'l':
        if (input->column + 40 < SV_DOCUMENT_TEXT_BYTES) input->column += 40;
        return SV_OK;
    default:break;
    }
    int64_t next = document->first;
    int current = document->first, size = document->page_size;
    switch (key) {
    case 'g': next = 0;break;
    case 'G': next = document->total - size;break;
    case '\n':case '\r':case 'j':case '2': ++next;break;
    case 'k':case '8':case 8: --next;break;
    case '-': next -= 10;if (next < 0 && current > 0) next = 0;break;
    case 'b':case 'p':case 21: next -= size;if (next < 0 && current > 0) next = 0;break;
    case ' ':case 4: next += size;break;
    default:return SV_WAITING;
    }
    page(command, document, next, regexp && input->regexp, NULL, false);
    input->show_end = key == 'G';
    return SV_OK;
}
