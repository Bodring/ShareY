"""Compare two complete measure-native.py runs for ShareY 1.0.0 or Preview 4, without opening ShareY."""
import argparse
import csv
import re
import sys
from decimal import Decimal, InvalidOperation
from pathlib import Path
from statistics import median


COLUMNS = 'version files state round pws commit processes webview notes tree'.split()
EXTRA = ['handles', 'gdi', 'user']
DESCRIPTIONS = {'pws': 'Резидентная, МиБ', 'commit': 'Private Bytes, МиБ',
                'handles': 'Дескрипторы', 'gdi': 'GDI', 'user': 'USER'}


def quantity(raw):
    if not re.fullmatch(r'[0-9]{1,10}(?:\.[0-9]{1,2})?', raw):
        raise ValueError('Expected a nonnegative MiB value with up to two decimals')
    try:
        x = Decimal(raw)
    except InvalidOperation as exc:
        raise ValueError('Expected a number in MiB') from exc
    if not x.is_finite() or not 0 <= x <= 10**9 or x.as_tuple().exponent < -2:
        raise ValueError('Expected a nonnegative number with at most two decimals')
    return x


def series(path):
    groups = {}
    with path.open(encoding='utf-8-sig', newline='') as fp:
        reader = csv.DictReader(fp, delimiter=';')
        if reader.fieldnames not in (COLUMNS, COLUMNS + EXTRA):
            raise ValueError(f'{path.name}: unsupported CSV columns')
        metrics = ['pws', 'commit'] + (EXTRA if reader.fieldnames == COLUMNS + EXTRA else [])
        screen = None
        version = None
        for i, row in enumerate(reader, 2):
            def require(ok, reason):
                if not ok:
                    raise ValueError(f'{path.name}, row {i}: {reason}')
            require(None not in row and all(row.values()), 'missing or extra fields')
            if version is None:
                version = row['version']
                require(version in ('4', '1.0.0'), 'expected Preview 4 or 1.0.0')
            require(row['version'] == version, 'mixed versions in one series')
            n, state, cycle = int(row['files']), row['state'], int(row['round'])
            require(n >= 0 and cycle > 0 and re.fullmatch(r'[А-ЯЁа-яёA-Za-z][А-ЯЁа-яёA-Za-z0-9 ×-]{0,100}', state),
                    'invalid library, state or repetition')
            target = ['ShareY.exe' if version == '1.0.0' else 'ShareY Preview.exe'] + (['tool.exe'] if state == 'Модуль открыт' else [])
            require(row['webview'] == '0' and int(row['processes']) == len(target)
                    and sorted(row['tree'].split(',')) == target, 'unexpected process tree')
            geometry, separator, pause = row['notes'].rpartition(', ')
            require(separator and re.fullmatch(r'\d+×\d+, \d+ DPI, \d+×\d+, M1', geometry)
                    and re.fullmatch(r'\d+ s', pause), 'invalid display or delay')
            if screen is None:
                screen = geometry
            require(geometry == screen, 'display or window changed within run')
            values = [quantity(row[k]) for k in metrics]
            require(0 < values[0] <= values[1] and all(v == int(v) for v in values[2:]), 'invalid counters')
            block = groups.setdefault((n, state), {})
            require(cycle not in block, 'duplicate repetition')
            block[cycle] = row['notes'], values
    if not groups:
        raise ValueError(f'{path.name}: empty series')
    counts = {len(block) for block in groups.values()}
    if len(counts) != 1:
        raise ValueError(f'{path.name}: missing measurements')
    for (n, state), block in groups.items():
        if set(block) != set(range(1, len(block)+1)) or len({v[0] for v in block.values()}) != 1:
            raise ValueError(f'{path.name}: incomplete sequence or different delays for {n}, {state}')
        for expected in ('Старт в трей', 'Захват'):
            if (n, expected) not in groups:
                raise ValueError(f'{path.name}: missing {expected}')
        if state in ('Модуль открыт', 'Модуль закрыт') and not all(
                (n, label) in groups for label in ('Модуль открыт', 'Модуль закрыт')):
            raise ValueError(f'{path.name}: incomplete module test')
    return groups, metrics


def compare(before, after, limit=None):
    a, keys = series(before)
    b, other = series(after)
    if keys != other or a.keys() != b.keys():
        raise ValueError('Incompatible libraries, states or counters')
    rows = []
    over = 0
    for index in a:
        left, right = a[index], b[index]
        if left.keys() != right.keys() or left[1][0] != right[1][0]:
            raise ValueError(f'Incompatible display, size, delay or repetition count for {index}')
        for pos, name in enumerate(keys):
            x, y = ([v[1][pos] for v in block.values()] for block in (left, right))
            start, end = median(x), median(y)
            delta = end - start
            flag = ''
            if name == 'pws' and limit is not None:
                flag = 'Выше' if delta > limit else 'В пределах'
                over += int(delta > limit)
            def fmt(v):
                places = max(2 if pos < 2 else 0, -v.as_tuple().exponent)
                return format(v, f'.{places}f').replace('.', ',')
            rows.append([*index, len(x), DESCRIPTIONS[name], fmt(start), fmt(end), fmt(delta),
                         fmt(min(x)), fmt(max(x)), fmt(min(y)), fmt(max(y)),
                         2 if index[1] == 'Модуль открыт' else 1,
                         left[1][0], fmt(limit) if flag else '', flag])
    return rows, over


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('before', type=Path)
    parser.add_argument('after', type=Path)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--max-growth', type=quantity, metavar='MIB',
                        help='Optional allowed increase in resident median for any state. Exit 3 on excess')
    args = parser.parse_args(argv)
    try:
        rows, over = compare(args.before, args.after, args.max_growth)
        with args.output.open('x', encoding='utf-8-sig', newline='') as fp:
            writer = csv.writer(fp, delimiter=';', quoting=csv.QUOTE_ALL)
            writer.writerow(['Файлов', 'Состояние', 'Повторов', 'Показатель', 'До', 'После', 'Изменение',
                             'Минимум до', 'Максимум до', 'Минимум после', 'Максимум после',
                             'Процессы', 'Окно и пауза', 'Порог роста, МиБ', 'Результат'])
            writer.writerows(rows)
    except (ValueError, OSError, csv.Error) as exc:
        parser.error(str(exc))
    summary = f', {over} over limit' if args.max_growth is not None else ''
    print(f'{len(rows)} comparisons{summary}. {args.output}')
    return 3 if over else 0


if __name__ == '__main__':
    sys.exit(main())
