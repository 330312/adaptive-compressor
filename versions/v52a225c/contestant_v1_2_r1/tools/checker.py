#!/usr/bin/env python3
"""Feasibility + objective checker. Exit 0 accepted, 1 rejected, 2 bad setup."""
import argparse
import json
import sys
from fractions import Fraction
from common import load_cases, parse_output, evaluate, FormatError

def score(j, base, target):
    if not 0 <= target <= base:
        raise ValueError('metadata requires 0 <= Jtarget <= Jbase')
    if base == target:
        return Fraction(int(j <= target), 1)
    return min(Fraction(1), max(Fraction(0), Fraction(base-j, base-target)))

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('input')
    p.add_argument('output')
    p.add_argument('--metadata', help='single-case organizer JSON')
    a = p.parse_args()
    try:
        meta = json.load(open(a.metadata, encoding='utf-8')) if a.metadata else None
        results = []
        for i, (c, choices) in enumerate(parse_output(a.output, load_cases(a.input)),1):
            key = evaluate(c, choices)
            item = dict(case=i, valid=True, J=str(key[0]), totalStoredBytes=key[1],
                        totalCompressTimeNs=key[2], totalRestoreTimeNs=key[3])
            if meta:
                if i != 1:
                    raise ValueError('--metadata supports only Q=1')
                r = score(key[0], int(meta['Jbase'] if 'Jbase' in meta else meta['Jfallback']), int(meta['Jtarget']))
                item.update(optimization_ratio_numerator=str(r.numerator),
                            optimization_ratio_denominator=str(r.denominator),
                            optimization_ratio=float(r))
            results.append(item)
        print(json.dumps(dict(accepted=True, cases=results), ensure_ascii=False, indent=2))
        return 0
    except (FormatError, UnicodeError) as e:
        print(json.dumps(dict(accepted=False, error=str(e)), ensure_ascii=False))
        return 1
    except (OSError, ValueError, KeyError) as e:
        print(f'checker setup error: {e}', file=sys.stderr)
        return 2

if __name__ == '__main__':
    sys.exit(main())
