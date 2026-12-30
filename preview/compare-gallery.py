"""Compare measure-stages runs with --idle 2 --cycles 100, one round per folder."""
import argparse
import csv
from pathlib import Path
from statistics import median


def summary(folder):
    with (folder / 'samples.csv').open(newline='') as f:
        rows = list(csv.DictReader(f))
    data = {r['state']: r for r in rows}
    expected = ['tray', 'capture', 'close-capture', 'settings', 'close-settings',
                'gallery', 'close-gallery', 'idle-2']
    opens = ['reopen'] + [f'reopen-{i}' for i in range(2, 101)]
    for key in opens:
        expected.extend((key, 'close-' + key))
    if [r['state'] for r in rows] != expected + ['final']:
        raise ValueError(f'{folder}: expected one complete 100-cycle run')
    if any(r['processes'] != '1' for r in rows):
        raise ValueError(f'{folder}: process count changed, review CPU manually')

    def value(key, field):
        return float(data[key][field])

    result = {}
    for key in ['tray', 'idle-2', 'close-reopen', 'close-reopen-10',
                'close-reopen-25', 'close-reopen-50', 'close-reopen-75',
                'close-reopen-100', 'final']:
        result[key + ' MiB'] = value(key, 'privateWS') / 2**20
    result['growth MiB'] = result['final MiB'] - result['idle-2 MiB']
    result['final commit MiB'] = value('final', 'commit') / 2**20
    for field in ('handles', 'gdi', 'user'):
        result['final ' + field] = value('final', field)
    for field, unit, divisor in [('cpu_ms', 'ms', 1), ('cpu_cycles', 'Mcycles', 1e6)]:
        start = 'idle-2'
        for i in range(25, 101, 25):
            end = f'close-reopen-{i}'
            result[f'CPU {i-24}-{i} {unit}'] = (value(end, field) - value(start, field)) / divisor
            start = end
        result['CPU total ' + unit] = (value('final', field) - value('idle-2', field)) / divisor
    result['startup ms'] = value('tray', 'ms')
    result['index ms'] = value('gallery', 'indexed_ms')
    times = sorted(value(key, 'ms') for key in opens)
    result['reopen median ms'] = median(times)
    result['reopen p95 ms'] = times[94]
    hidden = sorted(value('close-' + key, 'ms') for key in opens)
    result['hide median ms'] = median(hidden)
    result['hide p95 ms'] = hidden[94]
    result['hide max ms'] = hidden[-1]
    result['runtime bytes'] = value('tray', 'runtime_bytes')
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for side in ('before', 'after'):
        parser.add_argument('--' + side, nargs='+', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    paths = args.before + args.after
    runs = [summary(p) for p in paths]
    split = len(args.before)
    with args.output.open('x', newline='') as out:
        writer = csv.writer(out)
        writer.writerow(['metric', *(p.name for p in paths), 'before median', 'after median'])
        for key in runs[0]:
            a = [run[key] for run in runs]
            writer.writerow([key, *(round(v, 4) for v in a + [median(a[:split]), median(a[split:])])])
