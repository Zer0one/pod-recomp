#pragma once
#include <stddef.h>
#include <stdint.h>
/* POD's encoded 0x4000-byte asset blocks, with per-block checksum and XOR.
 * This service owns decoded memory only. Opening paths/VFS files and reporting
 * errors belong to its caller; neither a frontend nor a renderer is required.
 * Input is borrowed during open, never retained. No decoded file is written. */
typedef struct pod_resource_stream pod_resource_stream;
typedef int (*pod_resource_reader)(void *opaque,void *destination,size_t bytes);
pod_resource_stream *pod_resource_stream_open(const void *encoded,size_t bytes);
void pod_resource_stream_close(pod_resource_stream *stream);
uint32_t pod_resource_stream_key(const pod_resource_stream *stream);
size_t pod_resource_stream_size(const pod_resource_stream *stream);
size_t pod_resource_stream_position(const pod_resource_stream *stream);
/* Failure leaves position and destination unchanged. Compatible with the
 * original renderer's synchronous read callback, without importing its ABI. */
int pod_resource_stream_read(void *stream,void *destination,size_t bytes);
int pod_resource_stream_seek(pod_resource_stream *stream,size_t decoded_offset);
/* Original file offsets count checksum words. Reject offsets into those
 * words; do not treat an unreviewed directory entry as a validated section. */
int pod_resource_stream_seek_encoded(pod_resource_stream *stream,size_t encoded_offset);
/* Advance past POD's serialized variable/reference snapshot (462514/462290).
 * A renderer loading its own graphics must not restore a second game/script
 * state. This reads/discards serialization only; failure can consume input. */
int pod_resource_skip_snapshot(pod_resource_reader read,void *opaque);
