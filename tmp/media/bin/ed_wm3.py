f = "/home/claude/wt/media/build/mediasrc/build/wsrc/b/wm_reader.c"
s = open(f).read()
a = '''    wg_parser_stream_seek(reader->streams[0].wg_stream, 1.0, start, start + duration,
            AM_SEEKING_AbsolutePositioning, duration ? AM_SEEKING_AbsolutePositioning : AM_SEEKING_NoPositioning);
'''
b = '''    /* (a duration of 0 is up to the end of the file, whatever the range was before) */
    wg_parser_stream_seek(reader->streams[0].wg_stream, 1.0, start, duration ? start + duration : 0,
            AM_SEEKING_AbsolutePositioning, AM_SEEKING_AbsolutePositioning);
'''
assert s.count(a) == 1
open(f, "w").write(s.replace(a, b))
