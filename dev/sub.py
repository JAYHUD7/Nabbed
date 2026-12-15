"""Exact, checked replacements for these dense files: nothing is written unless every edit matches exactly once."""
import sys
def sub(edits):
    out = {}
    for f, pairs in edits.items():
        s = open(f, encoding='utf-8', newline='').read()
        for a, b in pairs:
            n = s.count(a)
            if n != 1: sys.exit(f'{f}: found {n} times: {a[:110]!r}')
            s = s.replace(a, b)
        out[f] = s
    for f, s in out.items(): open(f, 'w', encoding='utf-8', newline='').write(s)
