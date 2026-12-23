# Benchmarks

`brotli.library` 1.0 (Brotli 1.2.1) on emulated Amigas, December 2026.

Speeds are in KB/s of unpacked data. The data is `tests/bench.dat`: two chunks of
128 KB, one of text and C source and one of 68k program code. The columns are Brotli's
qualities, all with a window of 128 KB. "Unpack" is for data packed at quality 5; the
others are within 12% of it.

## Real machines

**None yet. Yours could be the first**, and a PiStorm would be especially useful:
no emulator can tell how fast that is. The release archive has the benchmark
ready to run, in `Bench`. `BENCH.txt` there (`release/BENCH.txt` in the source)
says how, and how to send the results. It takes a minute or two.

## Copperline

| Machine | 0 | 1 | 2 | 5 | Unpack |
|---|---:|---:|---:|---:|---:|
| A1200, 68EC020 14 MHz, 8 MB fast | 28 | 27 | 14 | 5.7 | 53 |
| A3000, 68030 25 MHz, 16 MB fast | 52 | 51 | 25 | 11 | 97 |
| A4000, 68040 25 MHz, 16 MB fast | 125 | 121 | 70 | 25 | 257 |
| A4000, 68060 50 MHz, 16 MB fast | 213 | 187 | 106 | 34 | 357 |
| Space saved | 57.2% | 58.4% | 61.4% | 64.7% | |

These run Copperline's AROS ROM. An A500 with 8 MB of fast memory unpacks this data at 13
to 15 KB/s. The packer, built for a 68000, packs at 4.2 KB/s there at quality 0 and 2.8 at
quality 2, which is why it is not released.

## volamos, with the memory times of real cards

| Machine | 0 | 1 | 2 | 5 | Unpack |
|---|---:|---:|---:|---:|---:|
| 68040 25 MHz, A3640 | 118 | 113 | 66 | 30 | 297 |
| 68060 50 MHz, BFG9060 | 566 | 503 | 286 | 102 | 1126 |

## Web pages

Such data unpacks faster, as it packs better. These are six files from real web
sites, 1.4 MB in all: pages, scripts and style sheets, packed at quality 5 and with
gzip, and unpacked in pieces of 4 KB. The files are not in the source.

| Machine | gzip (zlib), KB/s | Brotli, KB/s |
|---|---:|---:|
| A500, 68000 7 MHz, 68000 build | 29 | 30 |
| A1200, 68EC020 14 MHz | 149 | 115 |
| 68040 25 MHz | 464 | 572 |
| 68060 50 MHz | 2025 | 2190 |

The Brotli files were 13% smaller. Brotli needed 60 to 390 KB of memory for most of
them and 1.1 MB for a page of 700 KB; gzip needs 38 KB for any.

All of these machines have fast memory. On the A500 a page of 27 KB takes a second and
one of 233 KB seven seconds, with either.

## Memory for packing

In KB, by how much data there is and the window:

| Quality | 32 KB, 128 KB window | 128 KB, 128 KB window | 1 MB, 128 KB window | 1 MB, 4 MB window |
|---:|---:|---:|---:|---:|
| 0 | 135 | 135 | 135 | 2184 |
| 1 | 295 | 1159 | 1159 | 3207 |
| 2, 3 | 804 | 868 | 1114 | 9294 |
| 4 | 1041 | 1958 | 5781 | 16005 |
| 5 | 1839 | 2758 | 3196 | 15182 |
| 6 | 3119 | 4038 | 4471 | 17736 |
| 7 | 8783 | 9702 | 10137 | 20809 |
| 8 | 16975 | 17894 | 18325 | 28995 |
| 9 | 33359 | 35110 | 35543 | 47092 |
| 10 | 1837 | 6029 | 6541 | 51636 |
| 11 | 2986 | 10634 | 11146 | 59146 |

These were counted in a 64-bit build, on the benchmark data. An Amiga needs slightly
less. Quality 0 needs 0.3 MB more if the output buffer is small. The packer itself takes
0.6 MB.

Quality 2 is a good choice for speed and quality 5 for size. Quality 1 needs more memory
than 2 and saves less, and 7 to 9 hardly save more than 5.

## How far to trust them

- **68020:** Copperline's timing is checked against test vectors and a real A1200,
  so this should be the closest.
- **68030:** Copperline uses the 68020's tables and is close to a real 25 MHz
  board in its own tests.
- **68040:** the two emulators are within a factor of 1.2 of each other.
- **68060:** volamos is 2.7 to 3.2 times faster than Copperline. They model caches and
  memory differently, which may be why. Only a real 68060 can settle it.

The CPU's caches are on in every run, as they are after `SetPatch`.

## Running them in the emulators

    tools/crosstools cmake --preset amiga
    tools/crosstools cmake --build --preset amiga
    tools/bench.py
