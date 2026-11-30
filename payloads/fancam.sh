# fancam: the S24's (S928BXXS6EZK1) media-context analyzer and reframing libraries.
# The tweak patches the four paths in libmediacontextanalyzer.so at apply time, so the
# input stays an unmodified vendor file. The TFLite shim itself is built from src/snaptfl.
PAYLOAD=fancam-S918WVLU8GZIF.tar.gz
INPUTS="S928B/libmediacontextanalyzer.so S928B/libauto-reframing-arm64-v8a.so S928B/libvideo-highlight-arm64-v8a.so"
build() { for n in $INPUTS; do put "$n" "${n#*/}"; done; }
