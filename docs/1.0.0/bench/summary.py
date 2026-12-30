"""Validate two compare.ps1 output folders, then print paired Windows medians (Python 3.10+)."""
import argparse
import csv
import json
import math
import statistics
from pathlib import Path

APPS = ('ShareY', 'ShareX')
PINS = {
    'ShareY': ('2b2d9c6cc3fd4d52cdc008ba827e047ed469f72c07a7b7949998a2de90cf1beb', 248, 19783977, 52339301),
    'ShareX': ('52c398b3fc544c5ee37530f6272f52913aec0ea1dc7666ee50de2ab78bf0df4e', 852, 232582994, 541772399),
}
RELEASES = {
    'ShareY': ('https://github.com/Bodring/ShareY/releases/download/v1.0.0/ShareY-1.0.0-win-x64.zip', '1.0.0'),
    'ShareX': ('https://github.com/ShareX/ShareX/releases/download/v22.5.0/ShareX-22.5.0-portable-x64.zip', '22.5.0.0'),
}
MIB = 1024 * 1024
FIELDS = ('TrayMs', 'HostMs', 'PrivateWSBytes', 'WSBytes', 'CommitBytes', 'OpenMs', 'WindowPrivateWSBytes')
SUMMARY = FIELDS + ('UnpackedBytes', 'ZIPBytes')
DEFAULT = Path(__file__).resolve().parent / 'results'


def require(ok, message):
    if not ok:
        raise ValueError(message)


def read(path):
    with path.open(encoding='utf-8-sig', newline='') as f:
        return list(csv.DictReader(f))


def collect(a=DEFAULT, b=DEFAULT):
    records = []
    hosts = []
    for series, directory in zip('AB', (a, b)):
        host = json.loads((directory / f'machine-{series}.json').read_text(encoding='utf-8-sig'))
        require(host['Series'] == series and host['RunId'] and host['Source'], 'Missing runner metadata')
        hosts.append(host)
        packages = read(directory / 'packages.csv')
        require(len(packages) == 2 and {p['App'] for p in packages} == set(APPS), 'Need both ZIPs')
        for row in packages:
            require((row['Url'], row['FileVersion']) == RELEASES[row['App']], 'Wrong download or build')
            fields = (row['SHA256'], int(row['Files']), int(row['ZIPBytes']), int(row['UnpackedBytes']))
            require(fields == PINS[row['App']], 'Unexpected release, hash or file count')
        rows = read(directory / f'measurements-{series}.csv')
        require(len(rows) == 9 * 2 * 3, 'Incomplete trial count')
        for pair in range(9):
            order = APPS if (pair % 2 == 1) == (series == 'A') else APPS[::-1]
            for index, app in enumerate(order, 1):
                group = rows[:3]
                del rows[:3]
                for second, row in enumerate(group, 8):
                    require((row['App'], int(row['Pair']), int(row['Order']), int(row['Second'])) ==
                            (app, pair, index, second), 'Wrong order or missing memory sample')
                    require(0 < int(row['PrivateWSBytes']) <= int(row['WSBytes']) and int(row['CommitBytes']) > 0,
                            'Invalid working set')
                    require(int(row['Processes']) > 0 and int(row['WindowProcesses']) > 0, 'Missing process')
                    require(int(row['WindowPrivateWSBytes']) > 0, 'Missing open-window measurement')
                    require(0 < float(row['HostMs']) <= 7250 and 0 < float(row['OpenMs']) <= 12250,
                            'Missing tray owner or window activation')
                    require((float(row['TrayMs']) == -1 or
                             (int(row['IconResult']) == 0 and float(row['HostMs']) <= float(row['TrayMs']) <= 7250)),
                            'Invalid notification area result')
                for key in ('HostMs', 'TrayMs', 'OpenMs', 'WindowPrivateWSBytes', 'WindowProcesses'):
                    require(len({r[key] for r in group}) == 1, f'Non-constant {key} in one launch')
                if not pair:
                    continue  # Keep warm-up data in the CSV only.
                trial = {'series': series, 'pair': pair, 'app': app, 'order': index}
                for key in FIELDS:
                    value = statistics.median(float(r[key]) for r in group)
                    require(math.isfinite(value), f'Non-finite {key}')
                    trial[key] = value / MIB if key.endswith('Bytes') else value
                trial['ZIPBytes'], trial['UnpackedBytes'] = (n / MIB for n in PINS[app][-2:])
                records.append(trial)
    require(hosts[0]['Source'] == hosts[1]['Source'] and hosts[0]['RunId'] == hosts[1]['RunId'],
            'Do not mix different runs')
    return records


def describe(records, key, series='AB'):
    values = [[r[key] for r in records if r['app'] == app and r['series'] in series] for app in APPS]
    require(all(len(group) == 8 * len(series) for group in values), 'Need complete pairs')
    if any(x <= 0 for group in values for x in group):
        return None
    y, x = map(statistics.median, values)
    return {
        'y': y, 'x': x, 'change': (y / x - 1) * 100,
        'ranges': [(min(v), max(v)) for v in values],
        'wins': sum(left < right for left, right in zip(*values))
    }


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--a', type=Path, default=DEFAULT, help='Extracted artifact A directory')
    p.add_argument('--b', type=Path, default=DEFAULT, help='Extracted artifact B directory')
    args = p.parse_args()
    results = collect(args.a, args.b)
    for group in ('A', 'B', 'AB'):
        print(f'\nSeries {group}    Memory and file sizes in MiB\n')
        print(f"{'Metric':<25} {'ShareY':>9} {'ShareX':>9} {'Change':>10}   Lower ShareY values")
        for metric in SUMMARY:
            stats = describe(results, metric, group)
            if stats is None:
                print(f'{metric:<25} unavailable in one or more trials')
                continue
            count = f"{stats['wins']}/{len(group)*8}" if metric in FIELDS else ''
            print(f"{metric:<25} {stats['y']:>9.2f} {stats['x']:>9.2f} {stats['change']:>+9.1f}%   {count}")
