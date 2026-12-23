# Host build and test of the portable parts. The packer is built as for the Amiga, with
# its own log2(), so that both make the same files.
CC     ?= cc
CFLAGS ?= -O2 -g -Wall -Wextra
include sources.mk

# Per system: the amiga-dev container shares this directory.
B    = build/host-$(shell uname -s)
# Fused multiply-add would round differently from the Amiga.
FLAGS = $(CFLAGS) $(BROINC) -Wno-unknown-warning-option -ffp-contract=off
OBJS = $(patsubst upstream/%.c,$(B)/%.o,$(COMMON) $(DEC) $(ENC)) $(addprefix $(B)/,brocore.o brolog.o bropack.o)

.PHONY: test asan clean
test: $(B)/test_softfp $(B)/test_core $(B)/host_client $(B)/test_corpus
	$(B)/test_softfp
	$(B)/test_core
	$(B)/host_client
	$(B)/test_corpus tests/corpus/
# In a directory of its own, so that it does not mix with the normal build. Brotli adds
# to a NULL pointer before it checks for lack of memory, which is harmless.
asan:
	$(MAKE) test B=build/asan-$(shell uname -s) CFLAGS="-O1 -g -fsanitize=address,undefined -fno-sanitize=pointer-overflow -fno-sanitize-recover=all"
$(B)/%.o: upstream/%.c $(HEADERS) Makefile sources.mk
	@mkdir -p $(@D)
	$(CC) $(FLAGS) $(BRODEFS) -c -o $@ $<
$(B)/%.o: core/%.c $(HEADERS) Makefile sources.mk
	@mkdir -p $(@D)
	$(CC) $(FLAGS) -DBROTLI_ENCODER_CLEANUP_ON_OOM -c -o $@ $<
$(B)/test_softfp: tests/test_softfp.c core/softfp.c $(B)/brolog.o
	$(CC) $(FLAGS) -o $@ $< $(B)/brolog.o -lm
$(B)/test_core: tests/test_core.c $(OBJS)
	$(CC) $(FLAGS) -o $@ $< $(OBJS)
$(B)/host_client: tests/test_library.c $(OBJS)
	$(CC) $(FLAGS) -o $@ $< $(OBJS)
$(B)/test_corpus: tests/test_corpus.c $(OBJS)
	$(CC) $(FLAGS) -o $@ $< $(OBJS)
clean:
	rm -rf build
