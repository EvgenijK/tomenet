# Additional scratch-only targets, read after src/makefile.sv.
P1_PREVIEW_DIR := ../.scratch/sv-ui-c015-c016/cursor/pan-p1-client-preview
P1_PREVIEW_MODULE := $(P1_PREVIEW_DIR)/preview-cursor.o
P1_PREVIEW_BIN := $(P1_PREVIEW_DIR)/tomenet-sv-cursor-preview

.PHONY: cursor-preview cursor-preview-probe
cursor-preview: $(P1_PREVIEW_BIN)
cursor-preview-probe: $(P1_PREVIEW_DIR)/probe

$(P1_PREVIEW_MODULE): $(P1_PREVIEW_DIR)/preview-cursor.c $(P1_PREVIEW_DIR)/preview-images.h client/sv/ui/cursor.h
	$(SV_CC) $(SV_CFLAGS) -c $< -o $@

$(P1_PREVIEW_BIN): $(filter-out $(SV_OUT)/ui/cursor.o,$(SV_OBJECTS)) $(P1_PREVIEW_MODULE)
	$(SV_CC) $(CFLAGS) $(LDFLAGS) $(SV_LINK) -Wl,--gc-sections $^ $(SV_LIBS) -o $@

$(P1_PREVIEW_DIR)/probe: $(P1_PREVIEW_DIR)/probe.c $(P1_PREVIEW_MODULE)
	$(SV_CC) $(SV_CFLAGS) $^ $(SV_LIBS) -o $@
