import pefile,sys
p=pefile.PE(sys.argv[1],fast_load=True); p.parse_data_directories([0]); b=p.OPTIONAL_HEADER.ImageBase
for e in p.DIRECTORY_ENTRY_EXPORT.symbols:
    n=(e.name or b'').decode()
    if n in sys.argv[2:] or '#%d'%e.ordinal in sys.argv[2:]: print(n,hex(b+e.address),e.forwarder)
