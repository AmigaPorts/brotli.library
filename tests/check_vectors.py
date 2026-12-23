#!/usr/bin/env python3
"""Every vector in the SFD must be called by the library test."""
import re
import sys

sfd, test = (open(p).read() for p in sys.argv[1:3])
names = re.findall(r"^\w[^=\n]*?\b(Brotli\w+)\(.*\)\(.*\)$", sfd, re.M)
test = test[test.index("static int checks"):]
missing = [n for n in names if not re.search(r"\b%s\(" % n, test)]
print("%d vectors, %d not tested %s" % (len(names), len(missing), " ".join(missing)))
sys.exit(bool(missing) or len(names) < 29)
