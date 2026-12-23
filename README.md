# brotli.library

[Brotli](https://github.com/google/brotli) 1.2.1 as a shared library for AmigaOS. It is
meant above all for unpacking what web servers send as `Content-Encoding: br`. A sister
of [lz4.library](https://github.com/sidick/lz4.library),
[zstd.library](https://github.com/sidick/zstd.library) and
[lzma.library](https://github.com/sidick/lzma.library), with the same layout.

All testing so far is in emulators, [volamos](https://github.com/sidick/volamos) and
Copperline: **it has not run on a real Amiga**. `release/README.txt` says what was
tested.

There are two files:

- `brotli.library`, 165 KB, has all the functions, 29 of them, under Brotli's own
  names. It does the unpacking. This is the one that programs open.
- `brotlienc.library`, 640 KB, is the packer, and optional. `brotli.library` opens it when
  a program first packs something. Without it the functions for packing fail, in the way
  Brotli's documentation allows. Both files must be of the same release.

Unpacking works on any CPU: there is a build for the 68020 and up, and one for the
68000. **Packing needs a 68020.** On anything less the packer does not open, which is as
if it were not installed.

The three functions for a `BrotliSharedDictionary` are left out, as nothing else in
Brotli takes one. The library's version number is its own, starting at 1.0; the Brotli
version is in the ID string. The build makes an autodoc, `build/gen/brotli.doc`, from
`library/sfd/brotli_lib.sfd` and `autodocs/brotli.txt`. `examples/unbrotli.c` unpacks data as
it arrives.

Packed data is the same, byte for byte, on every CPU, including a modern host. For
that, the packer has its own floating point and `log2()` (`core/softfp.c`,
`core/brolog.c`), and it needs no maths library.

## A flaw in Brotli

If Brotli 1.2.1 has no memory for its first buffer when packing, it reports success and
makes a valid file of nothing. `core/bropack.c` checks for that: here,
`BrotliEncoderCompressStream()` fails, and `BrotliEncoderCompress()` stores the data as it
is. Brotli's own files, in `upstream/`, are unmodified.

## Building

    make test                          # the portable parts, on the host
    make asan                          # the same with memory checking
    tools/amiga-make test              # the Amiga build and its tests, in a container

The Amiga build needs Docker. The libraries end up in `build/amiga-68020`. They run on
a 68020, 68030, 68040 and 68060, and do not open on anything older. `CPU=68000` builds
for a 68000, in `build/amiga-68000`. Of that build only `brotli.library` is released: its
packer passes the tests, but is too slow and large to be of use.

    tools/amiga-make test-dist         # build/dist/brotli_library.lha, tested

The tests include the fixed files in `tests/corpus`: good and damaged files, made with
the `brotli` command, and what packing must give.

A daily job, `tools/check_brotli.py`, opens an issue when there is a newer Brotli.

## Speed

See `docs/benchmarks.md`. Every figure is from an emulator.
**Results from real machines are welcome**, the PiStorm above all: the archive has a
benchmark that is ready to run. `release/BENCH.txt` says how, and how to send the
results.

## Licence

BSD 2-Clause: see `LICENSE`. Brotli is by the Brotli Authors, under the MIT licence; its
source is in `upstream/`, unmodified, with its own `LICENSE`.

The benchmark data, `tests/bench.dat`, has parts of Zstandard, by Meta Platforms, Inc.
and affiliates, and of `zstd.library`. Zstandard's BSD licence is in
`tests/bench.dat.LICENSE`.
