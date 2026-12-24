/* Diagnostic observation only. FILE ownership and paths belong to the host.
 * Called on the guest render thread; host installs/removes output while guest
 * execution is stopped. Records retain raw words, without guessed semantics. */
#include <stdio.h>
#include "win32hle.h"
static FILE *output;
static unsigned epoch, bucket, records;
static int started;
void pod_render_probe_output(FILE *file) {
    output = file;
    started = 0;
    bucket = 0;
    records = 0;
}
void pod_render_probe_polygon(uint32_t dispatch, uint32_t record) {
    if (!output || !record) return;
    unsigned now = hle_ticks_ms();
    if (!started) { epoch = now; started = 1; }
    unsigned elapsed = now - epoch;
    /* Sample this polygon path across menus and race, with bounded output. */
    if (elapsed >= 60000) return;
    unsigned current = elapsed / 1000;
    if (current != bucket) {
        bucket = current;
        records = 0;
    }
    if (records >= 16) return;
    unsigned count = MEM8(record + 14);
    uint32_t vertices = MEM32(record);
    if (!vertices || count < 3 || count > 16) return;
    fprintf(output, "{\"elapsed_ms\":%u,\"dispatch\":%u,\"record\":%u,"
        "\"flags\":%u,\"resource_word\":%u,\"vertices\":[",
        elapsed, dispatch, record, MEM16(record + 12), MEM32(record + 8));
    for (unsigned i = 0; i < count; i++) {
        fprintf(output, "%s[", i ? "," : "");
        for (unsigned j = 0; j < 8; j++)
            fprintf(output, "%s%u", j ? "," : "", MEM32(vertices + i * 32 + j * 4));
        fputs("]", output);
    }
    fputs("]}\n", output);
    fflush(output);
    records++;
}
