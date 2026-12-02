/* Independent wire fixtures through the same configured protocol as live ingress.
 * Included by map-ingress.c; no test-only decoder or session behavior. */
static void sv_test_temporary_passive_frame(const int version[6],
    const unsigned char *frame, size_t size, SvTemporaryKind kind,
    const char *expected_text, int32_t expected_value)
{
    for (size_t split = 0; split < size; ++split) {
        SvProtocol *protocol = sv_protocol_create(version); assert(protocol);
        SvMapDecodeConfig config = {1,1,44,0};
        assert(sv_protocol_configure_map(protocol, &config) == SV_OK);
        assert(sv_protocol_supports_configured_packet(protocol, frame[0]));
        assert(sv_protocol_receive(protocol, frame, split) == SV_OK);
        SvChange change = {0};
        assert(sv_protocol_next(protocol, &change) == SV_WAITING);
        assert(sv_protocol_pending(protocol) == split);
        unsigned char tail[300]; assert(size - split + 1 <= sizeof(tail));
        memcpy(tail, frame + split, size - split); tail[size - split] = 11;
        assert(sv_protocol_receive(protocol, tail, size - split + 1) == SV_OK);
        assert(sv_protocol_next(protocol, &change) == SV_OK);
        assert(change.kind == SV_CHANGE_TEMPORARY && change.temporary.kind == kind);
        assert(!strcmp(change.temporary.text, expected_text));
        assert(change.temporary.value == expected_value);
        assert(sv_protocol_pending(protocol) == 1);
        assert(sv_protocol_next(protocol, &change) == SV_OK);
        assert(change.kind == SV_CHANGE_NOOP && !sv_protocol_pending(protocol));
        unsigned char output[32];
        assert(!sv_protocol_output(protocol, output, sizeof(output)).size);
        sv_protocol_destroy(protocol);
    }
}

static void sv_test_page_does_not_create_message(const int version[6])
{
    SvApp *app = open_map(version, 1, 0, 22);
    SvMessageHistory *history = sv_message_history_create();
    assert(history && sv_app_set_message_history(app, history) == SV_OK);
    const unsigned char message[] = {46, 't', 'e', 'x', 't', 0};
    const unsigned char page[] = {161};
    feed(app, message, sizeof(message), 1);
    uint64_t revision = sv_app_view(app).message_topline_revision;
    assert(sv_message_history_count(history, SV_MESSAGES_ALL) == 1);

    feed(app, page, sizeof(page), 1);
    SvAppView view = sv_app_view(app);
    assert(view.active && view.message_topline_revision == revision);
    assert(view.message_topline_visible && !strcmp((const char *)view.message_topline.bytes, "text"));
    assert(sv_message_history_count(history, SV_MESSAGES_ALL) == 1);
    close_app(app);
    sv_message_history_destroy(history);
}

static void sv_test_temporary_passive(void)
{
    const int modern[6] = {4,9,4,0,0,0};
    sv_test_page_does_not_create_message(modern);
    const unsigned char spell[20] = {48};
    const unsigned char floor[2] = {49,7};
    const unsigned char sound[29] = {54};
    const unsigned char newest[] = {145,255,255,255,255};
    const unsigned char page[] = {161};
    unsigned char party[31] = {165}; party[9] = 'A';
    unsigned char inventory[34] = {175,'a'}; inventory[31] = 'B';
    const unsigned char account[] = {179,255,254};
    const unsigned char warning[] = {192};
    const unsigned char music[14] = {200};
    const unsigned char ground[] = {201,1,0,1,'g','r','o','u','n','d',0};
    unsigned char equipment[34] = {209,'a'}; equipment[14] = 'B';
    const unsigned char secondary[] = {212,0,0,0,3};
    const unsigned char macro[] = {219};
#define PASSIVE_FRAME(bytes, kind, text, value) \
    sv_test_temporary_passive_frame(modern, bytes, sizeof(bytes), kind, text, value)
    PASSIVE_FRAME(spell, SV_TEMP_NONE, "", 0);
    PASSIVE_FRAME(floor, SV_TEMP_NONE, "", 0);
    PASSIVE_FRAME(sound, SV_TEMP_NONE, "", 0);
    PASSIVE_FRAME(newest, SV_TEMP_NONE, "", 0);
    PASSIVE_FRAME(page, SV_TEMP_PAGE, "", 0);
    PASSIVE_FRAME(party, SV_TEMP_NONE, "", 0);
    PASSIVE_FRAME(inventory, SV_TEMP_NONE, "", 0);
    PASSIVE_FRAME(account, SV_TEMP_ACCOUNT, "", -2);
    PASSIVE_FRAME(warning, SV_TEMP_WARNING, "", 0);
    PASSIVE_FRAME(music, SV_TEMP_NONE, "", 0);
    PASSIVE_FRAME(ground, SV_TEMP_TEXT, "ground", 0);
    PASSIVE_FRAME(equipment, SV_TEMP_NONE, "", 0);
    PASSIVE_FRAME(secondary, SV_TEMP_NONE, "", 0);
    PASSIVE_FRAME(macro, SV_TEMP_MACRO_FAILURE, "", 0);
#undef PASSIVE_FRAME
    /* Exact legacy branch edges with externally specified wire widths. */
    const int old[6] = {4,4,4,2,0,0};
    const int before_wide[6] = {4,8,1,0,0,9};
    const int music_three[6] = {4,8,1,2,0,0};
    const unsigned char old_newest[] = {145,255};
    const unsigned char old_sound[] = {54,4};
    const unsigned char old_music[] = {200,1,2,80};
    const unsigned char three_music[] = {200,1,2,3,80};
    unsigned char old_inventory[22] = {175,'a'}; old_inventory[20] = 'B';
    sv_test_temporary_passive_frame(before_wide, old_newest, sizeof(old_newest), SV_TEMP_NONE, "", 0);
    sv_test_temporary_passive_frame(old, old_sound, sizeof(old_sound), SV_TEMP_NONE, "", 0);
    sv_test_temporary_passive_frame(old, old_music, sizeof(old_music), SV_TEMP_NONE, "", 0);
    sv_test_temporary_passive_frame(music_three, three_music, sizeof(three_music), SV_TEMP_NONE, "", 0);
    sv_test_temporary_passive_frame(old, old_inventory, sizeof(old_inventory), SV_TEMP_NONE, "", 0);
    /* An unterminated bounded target field is malformed, not a new packet. */
    unsigned char malformed[259]; memset(malformed, 'X', sizeof(malformed));
    malformed[0] = 53; malformed[1] = 1; malformed[2] = 2;
    SvProtocol *protocol = sv_protocol_create(modern); assert(protocol);
    SvMapDecodeConfig config = {1,1,44,0};
    assert(sv_protocol_configure_map(protocol, &config) == SV_OK);
    assert(sv_protocol_receive(protocol, malformed, sizeof(malformed)) == SV_OK);
    SvChange change = {0};
    assert(sv_protocol_next(protocol, &change) == SV_DECODE_ERROR);
    assert(sv_protocol_pending(protocol) == sizeof(malformed));
    sv_protocol_destroy(protocol);
}
