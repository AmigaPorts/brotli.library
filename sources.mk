COMMON   = $(wildcard upstream/common/*.c)
DEC      = $(wildcard upstream/dec/*.c)
ENC      = $(wildcard upstream/enc/*.c)
HEADERS  = $(wildcard upstream/*/*.h upstream/include/brotli/*.h core/*.h)
BROINC   = -Iupstream -Iupstream/include -Icore -DBROTLI_BUILD_ENC_EXTRA_API -Wno-vla-parameter
# For Brotli's own files.
BRODEFS  = -include core/brocore.h -DBROC_WRAP -DBROTLI_ENCODER_CLEANUP_ON_OOM
