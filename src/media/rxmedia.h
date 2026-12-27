/*
 * rxmedia.h - REXMEDIA.DLL: what Wine's filters use of RetroExtender's side
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#ifndef RXMEDIA_H
#define RXMEDIA_H

/* reads n bytes at offset into buf: how many it got (0 the end, below 0 an error) */
typedef int (*rx_read_t)(void *ctx, LONGLONG offset, void *buf, int n);
void rx_parser_set_reader(wg_parser_t parser, rx_read_t read, void *ctx);
void rx_backend_init(void);
/* a stream's media type from what the file says, for codecs struct wg_format has no word for */
bool rx_stream_media_type(wg_parser_stream_t stream, AM_MEDIA_TYPE *mt);
/* whole: every sample is one whole frame (it comes from a splitter of this DLL) */
HRESULT rx_transform_create(const AM_MEDIA_TYPE *in, const AM_MEDIA_TYPE *out, const struct wg_transform_attrs *attrs, bool whole, wg_transform_t *transform);
/* another output format while the decoder goes on */
HRESULT rx_transform_set_output(wg_transform_t transform, const AM_MEDIA_TYPE *out);
/* what the file says of itself: its i-th entry under Windows Media's name (name: 80 characters; *value: free() it); false: no more */
bool rx_parser_tag(wg_parser_t parser, unsigned i, WCHAR *name, WCHAR **value);
struct rx_info { INT64 bitrate; DWORD packet; bool guarded, pictures, asf; };       /* packet: the longest of an ASF file; guarded: encrypted by its publisher */
void rx_parser_info(wg_parser_t parser, struct rx_info *info);
DWORD rx_stream_bitrate(wg_parser_stream_t stream);
/* asked of the pin before a decoder: does it give whole frames? */
extern const GUID IID_RxWholeFrames;     /* rxmain.c */

#endif
