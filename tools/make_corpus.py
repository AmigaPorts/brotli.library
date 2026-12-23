#!/usr/bin/env python3
"""Make the files in tests/corpus. They are committed and must not change without a
reason: this records where they came from.

usage: tools/make_corpus.py

Needs the brotli command (1.2.1 was used). It packs the good files, and says what
must come out of the damaged ones. A line of manifest.txt is

    FILE ok|error|cut SIZE CRC32 [large] [dict=FILE]

"error" is anything but success; "cut" means that the input ends too early. SIZE and CRC32 are those of the unpacked data."""
import os
import subprocess
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = f'{ROOT}/tests/corpus'
WORDS = ('amiga copper blitter exec library chip ram guru workbench intuition the a of and to is '
         'information available screen window gadget signal message <div class=" </a></li> '
         'href="http://www. .com/ function return').split()
lines = []


class Random:
    """A fixed generator: Python's own may change."""
    def __init__(self, seed):
        self.x = seed

    def __call__(self, n):
        self.x = (self.x * 1103515245 + 12345) & 0x7FFFFFFF
        return (self.x >> 8) % n


def text(n, r):
    out = ''
    while len(out) < n:
        out += WORDS[r(len(WORDS)) * r(len(WORDS)) // len(WORDS)]
        out += '.\n' if r(12) == 0 else ', ' if r(9) == 0 else ' '
    return out[:n].encode()


def noise(n, r):
    return bytes(r(256) for _ in range(n))


def put(name, data):
    with open(f'{OUT}/{name}', 'wb') as f:
        f.write(data)


def pack(data, *args):
    return subprocess.run(['brotli', '-c', *args], input=data, stdout=subprocess.PIPE, check=True).stdout


def add(name, packed, *args, note=''):
    """The brotli command says what the result is."""
    put(name, packed)
    r = subprocess.run(['brotli', '-dc', *args], input=packed, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if r.returncode == 0:
        line = f'{name} ok {len(r.stdout)} {zlib.crc32(r.stdout):08x}'
    else:
        line = f'{name} {"cut" if name.startswith("cut") else "error"} 0 0'
    lines.append(line + note)
    return r


def main():
    for f in os.listdir(OUT):
        if f != 'packed.txt':
            os.remove(f'{OUT}/{f}')
    r = Random(1)
    words, other = text(60000, r), text(9000, r)
    mixed = words[:20000] + noise(5000, r) + bytes(20000) + words[30000:40000]
    good = {}
    for q in (0, 1, 2, 4, 5, 9, 11):
        good[q] = pack(words, '-q', str(q), '-w', '18')
        assert add(f'text-{q}.br', good[q]).stdout == words
    assert add('mixed.br', pack(mixed, '-q', '6', '-w', '16')).stdout == mixed
    assert add('small-window.br', pack(words, '-q', '5', '-w', '10')).stdout == words
    assert add('large-window.br', pack(words, '-q', '5', '--large_window=25'), '--large_window=30',
               note=' large').stdout == words
    noisy = noise(3000, r)
    assert add('noise.br', pack(noisy, '-q', '5')).stdout == noisy
    assert add('zeros.br', pack(bytes(1000000), '-q', '9', '-w', '20')).stdout == bytes(1000000)
    assert add('empty.br', pack(b'')).stdout == b''
    put('dictionary.bin', words[:9000])
    d = f'{OUT}/dictionary.bin'
    with_dict = pack(words[4000:6000] + other[:1000] + words[1000:4000], '-q', '9', '-D', d)
    add('dictionary.br', with_dict, '-D', d, note=' dict=dictionary.bin')

    add('bad-no-dictionary.br', with_dict)
    # The command always takes large windows, the library only when told to.
    put('bad-large-window.br', pack(words, '-q', '5', '--large_window=25'))
    lines.append('bad-large-window.br error 0 0')
    add('bad-nothing-packed.br', b'This is not Brotli data. ' * 4)
    r = Random(7)
    n, tries = 0, 0
    while n < 8:                    # most changes are noticed, but there is no checksum
        tries += 1
        packed = bytearray(good[(1, 5, 11)[n % 3]])
        packed[r(len(packed))] ^= 1 << r(8)
        if add(f'bad-bit-{n}.br', bytes(packed)).returncode or n >= 6:
            n += 1
        else:
            lines.pop()
    add('cut-data.br', good[5][:len(good[5]) // 2])
    add('cut-end.br', good[11][:-1])
    add('cut-all.br', b'')
    with open(f'{OUT}/manifest.txt', 'w') as f:
        f.write('\n'.join(lines) + '\n')
    print(f'{len(lines)} files')


main()
