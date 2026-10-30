"""Shared format v1.1, input validation, exact integer accounting. Python >=3.10."""
from dataclasses import dataclass
from pathlib import Path
import re
import io
import os

@dataclass(slots=True, frozen=True)
class Option:
    id: int
    stages: tuple  # (algorithm, input, output, compression_ns, decompression_ns)
    size: int
    time: int
    restore: int

@dataclass(slots=True)
class Object:
    id: int
    dtype: int
    original: int
    frequency: int
    priority: int
    limit: int
    fallback: int
    options: list

@dataclass(slots=True)
class Case:
    capacity: int
    budget: int
    wr: int
    wc: int
    ws: int
    objects: list

class FormatError(ValueError):
    pass

class Reader:
    def __init__(self, path):
        self.file = open(path, encoding='utf-8')
        self.tokens = self._tokens()
    def _tokens(self):
        for line in self.file:
            yield from line.split()
    def integer(self, lo, hi, name):
        try:
            token = next(self.tokens)
        except StopIteration:
            raise FormatError(f'{name}: unexpected EOF') from None
        if not re.fullmatch(r'-?[0-9]+', token) or len(token) > 40:
            raise FormatError(f'{name}: not a bounded decimal integer')
        value = int(token)
        if not lo <= value <= hi:
            raise FormatError(f'{name}: {value} outside [{lo}, {hi}]')
        return value
    def end(self):
        if next(self.tokens, None) is not None:
            raise FormatError('extra tokens after input')
    def close(self):
        self.file.close()

def option(oid, original, stages=()):
    stages = tuple(tuple(s) for s in stages)
    return Option(oid, stages, stages[-1][2] if stages else original,
                  sum(s[3] for s in stages), sum(s[4] for s in stages))

def load_cases(path):
    r = Reader(path)
    try:
        q = r.integer(1, 20, 'Q')
        total_n = total_m = 0
        for ci in range(q):
            n = r.integer(1, 100000, 'N')
            total_n += n
            if total_n > 200000:
                raise FormatError('sum N exceeds 200000')
            cap = r.integer(0, 10**17, 'Capacity')
            budget = r.integer(0, 2*10**14, 'CompressBudget')
            wr, wc, ws = [r.integer(0, 10**6, w) for w in ('Wr','Wc','Ws')]
            if wr + wc + ws == 0:
                raise FormatError('at least one weight must be positive')
            objects, ids = [], set()
            safe_size = safe_time = 0
            for oi in range(n):
                object_id = r.integer(0, 10**9, 'ObjectId')
                if object_id in ids:
                    raise FormatError('duplicate ObjectId')
                ids.add(object_id)
                dtype = r.integer(0, 5, 'DataType')
                original = r.integer(1, 10**12, 'OriginalBytes')
                frequency = r.integer(0, 10**9, 'AccessFrequency')
                priority = r.integer(1, 100, 'Priority')
                limit = r.integer(0, 2*10**9, 'MaxRestoreLatency')
                m = r.integer(1, 10, 'OptionCount')
                fallback = r.integer(0, 10**9, 'FallbackOptionId')
                total_m += m
                if total_m > 2000000:
                    raise FormatError('sum OptionCount exceeds 2000000')
                options, op_ids, sequences = [], set(), set()
                for _ in range(m):
                    op_id = r.integer(0, 10**9, 'OptionId')
                    if op_id in op_ids:
                        raise FormatError('duplicate OptionId within object')
                    op_ids.add(op_id)
                    k = r.integer(0, 2, 'StageCount')
                    stages = []
                    previous = original
                    for _ in range(k):
                        alg = r.integer(1, 3, 'AlgorithmId')
                        inp = r.integer(1, 10**12, 'InputBytes')
                        out = r.integer(1, 10**12, 'OutputBytes')
                        ct = r.integer(0, 10**9, 'CompressTimeNs')
                        dt = r.integer(0, 10**9, 'DecompressTimeNs')
                        if inp != previous:
                            raise FormatError('broken stage continuity / original input')
                        stages.append((alg, inp, out, ct, dt))
                        previous = out
                    seq = tuple(s[0] for s in stages)
                    if len(set(seq)) != len(seq):
                        raise FormatError('two-stage algorithms must differ')
                    if seq in sequences:
                        raise FormatError('duplicate algorithm sequence')
                    sequences.add(seq)
                    options.append(option(op_id, original, stages))
                if () not in sequences:
                    raise FormatError('exactly one NONE option is required')
                safe = next((p for p in options if p.id == fallback), None)
                if safe is None or safe.restore > limit:
                    raise FormatError('invalid or latency-infeasible fallback')
                safe_size += safe.size
                safe_time += safe.time
                objects.append(Object(object_id, dtype, original, frequency,
                                      priority, limit, fallback, options))
            if safe_size > cap or safe_time > budget:
                raise FormatError('fallback combination violates global resources')
            yield Case(cap, budget, wr, wc, ws, objects)
        r.end()
    finally:
        r.close()

def local_cost(c, o, p):
    return c.wr * o.priority * o.frequency * p.restore + c.wc*p.time + c.ws*p.size

def local_key(c, o, p):
    return (local_cost(c, o, p), p.size, p.time, p.restore, p.id)

def evaluate(c, choices):
    if len(choices) != len(c.objects):
        raise FormatError('wrong number of decisions')
    size = time = restore = j = 0
    for o, oid in zip(c.objects, choices):
        p = next((p for p in o.options if p.id == oid), None)
        if p is None:
            raise FormatError(f'unknown option {oid} for object {o.id}')
        if p.restore > o.limit:
            raise FormatError(f'restore latency exceeded for object {o.id}')
        size += p.size
        time += p.time
        restore += p.restore
        j += local_cost(c, o, p)
    if size > c.capacity or time > c.budget:
        raise FormatError(f'global resource exceeded: size={size}, time={time}')
    return (j, size, time, restore, tuple(choices))

def parse_output(path, cases):
    # cases may be a generator: only one large case is retained at a time.
    with open(path, encoding='utf-8') as f:
        tokens = (t for line in f for t in line.split())
        def take():
            try:
                return next(tokens)
            except StopIteration:
                raise FormatError('output ends early') from None
        for ci, c in enumerate(cases, 1):
            if take() != 'Case' or take() != f'#{ci}:':
                raise FormatError(f'expected Case #{ci}:')
            choices = []
            for o in c.objects:
                try:
                    a, b = int(take()), int(take())
                except ValueError as e:
                    raise FormatError('output decision must contain integers') from e
                if a != o.id:
                    raise FormatError('wrong ObjectId or wrong input order')
                choices.append(b)
            yield c, choices
        if next(tokens, None) is not None:
            raise FormatError('extra tokens after output')

def write_input(path, cases):
    with io.StringIO() as f:
        f.write(str(len(cases))+'\n')
        for c in cases:
            f.write(f'{len(c.objects)} {c.capacity} {c.budget} {c.wr} {c.wc} {c.ws}\n')
            for o in c.objects:
                f.write(f'{o.id} {o.dtype} {o.original} {o.frequency} {o.priority} {o.limit} {len(o.options)} {o.fallback}\n')
                for p in o.options:
                    f.write(f'{p.id} {len(p.stages)}\n')
                    for s in p.stages:
                        f.write(' '.join(map(str,s))+'\n')

        data=f.getvalue().encode('utf-8')
    temp=Path(str(path)+'.writing')
    with open(temp,'wb') as stream:
        stream.write(data)
        stream.flush()
        os.fsync(stream.fileno())
    os.replace(temp,path)

def atomic_bytes(path,data):
    temp=Path(str(path)+'.writing')
    with open(temp,'wb') as f:
        f.write(data);f.flush();os.fsync(f.fileno())
    os.replace(temp,path)

def write_output(path,cases,selections):
    with io.StringIO() as f:
        for ci,(c,choices) in enumerate(zip(cases,selections),1):
            f.write(f'Case #{ci}:\n')
            for o,oid in zip(c.objects,choices):
                f.write(f'{o.id} {oid}\n')
        data=f.getvalue().encode('utf-8')
    atomic_bytes(path,data)
