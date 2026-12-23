brotli.library: Brotli 1.2.1 as a shared library

What has been tested

  Everything so far has been tested in emulators, not on a real Amiga. The
  libraries pass their tests under volamos, as a 68020, 68040 and 68060, and
  on an emulated A1200 with a 68040 and the Kickstart 3.2 ROM (Copperline).
  They are written for Kickstart 2.0 and up, but no real Kickstart older than
  3.2 has been tried.

Is it for your Amiga?

  It needs a 68020 or better, and does not open on anything older.

  Install it if a program asks for it. Brotli is what many web servers use for
  pages. An A1200 with fast memory unpacks about 115 KB of a web page a
  second, which takes 60 to 400 KB of memory for most pages.

Installing

  Copy Libs/brotli.library to LIBS:
  Copy Libs/brotlienc.library to LIBS: as well, if you want programs to be able
  to pack. It is not needed for unpacking.

  Always take both from the same release. brotli.library does not use a
  brotlienc.library of another one, and packing then fails.

  Example/unbrotli is a small Shell program that unpacks a .br file:

      unbrotli page.html.br page.html

Writing programs

  Put Developer/include on the compiler's include path and include
  <proto/brotli.h>. Define struct Library *BrotliBase and open the library with
  OpenLibrary("brotli.library", 1). The functions are Brotli's own;
  Developer/autodocs/brotli.doc describes them. The headers are tested with
  gcc, in C and C++. Never open brotlienc.library yourself.

  The autodoc's section "http" shows how to unpack a page while it arrives,
  and Example/unbrotli.c does the same with files.

  Packing can fail because brotlienc.library is not there, so check for it.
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
