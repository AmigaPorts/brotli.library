brotli.library: Brotli 1.2.1 as a shared library

What has been tested

  Everything so far has been tested in emulators, not on a real Amiga. The
  libraries pass their tests under volamos, as a 68000, 68020, 68040 and
  68060, and on an emulated A1200 with the Kickstart 3.2 ROM (Copperline). The
  68000 version also passes them on an emulated A500 with the AROS ROM.
  They are written for Kickstart 2.0 and up, but no real Kickstart older than
  3.2 has been tried.

Is it for your Amiga?

  Unpacking works on every Amiga with Kickstart 2.0, packing only with a 68020
  or better.

  Install it if a program asks for it. Brotli is what many web servers use for
  pages. An A1200 with fast memory unpacks about 115 KB of a web page a
  second, and an A500 with fast memory about 30 KB. That takes 60 to 400 KB of
  memory for most pages, besides the 165 KB of the library.

Installing

  With a 68020 or better:

    Copy Libs/brotli.library to LIBS:
    Copy Libs/brotlienc.library to LIBS: as well, if you want programs to be
    able to pack. It is not needed for unpacking.

  With a 68000 or 68010:

    Copy Libs/68000/brotli.library to LIBS:
    There is no packer for these. brotlienc.library does no harm there, but
    does not open.

  The 68000 version also works on a better CPU, but slower. The other one does
  not open on a 68000.

  Always take both from the same release. brotli.library does not use a
  brotlienc.library of another one, and packing then fails.

  Example/unbrotli is a small Shell program that unpacks a .br file:

      unbrotli page.html.br page.html

Writing programs

  Put Developer/include on the compiler's include path and include
  <proto/brotli.h>. Define struct Library *BrotliBase and open the library
  with OpenLibrary("brotli.library", 1). The functions are Brotli's own;
  Developer/autodocs/brotli.doc describes them. The headers are tested with
  gcc, in C and C++. Never open brotlienc.library yourself.

  The autodoc's section "http" shows how to unpack a page while it arrives,
  and Example/unbrotli.c does the same with files.

  Packing can fail because brotlienc.library is not there, or because the CPU
  is a 68000, so check for it.
  Always set the quality and the window: Brotli's defaults need far too much
  time and memory. The autodoc's section "packing" has a table.

  Docs/benchmarks.md has speeds for several CPUs, all from emulators, and says
  how far to trust them.

Timing your Amiga

  The Bench directory has a benchmark that takes a minute or two. Results from
  real machines are very welcome, PiStorms above all, as there are none yet.
  Bench/BENCH.txt says how to run it and where to send the results.

Licence

  BSD 2-Clause for the library: LICENSE. Brotli is by the Brotli Authors, under
  the MIT licence: LICENSE-BROTLI.

  The benchmark's data, Bench/bench.dat, has parts of Zstandard, under a BSD
  3-Clause licence: LICENSE-ZSTD. The libraries have nothing of it.
