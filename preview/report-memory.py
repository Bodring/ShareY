"""Compare two M1 runs. Read the measurement CSVs, never start the apps or edit the profile."""
import argparse
import csv
from pathlib import Path
from statistics import median

STATES = (
    'Старт в трей', 'Захват', 'Внешний вид', 'Галерея',
    'После 10 открытий и закрытий просмотра', 'Трей через 5 с',
    'Трей через 60 с', 'Повторное открытие'
)


def read_run(filename, expected):
    with filename.open('r', encoding='utf-8-sig', newline='') as stream:
        for row in csv.DictReader(stream, delimiter=';'):
            if row['version'] != str(expected) or int(row['files']) not in (0, 1250):
                raise ValueError(f'Wrong benchmark in {filename}')
            count, browsers = int(row['processes']), int(row['webview'])
            names = row['tree'].lower().split(',')
            if count != len(names) or browsers != sum('webview' in name for name in names):
                raise ValueError(f'Process tree mismatch in {filename}')
            if expected == 4 and (count != 1 or browsers):
                raise ValueError(f'Unexpected child in {filename}')
            yield ((int(row['files']), row['state'], int(row['round'])),
                   (float(row['pws']), float(row['commit']), count, browsers), row['notes'])


def data(base, look, views, version):
    samples = {}
    for path, extra in ((base, None), (look, STATES[2]), (views, STATES[4])):
        if not path:
            continue
        for key, values, notes in read_run(path, version):
            if extra and key[1] != extra:
                continue
            if key in samples:
                raise ValueError(f'Duplicate {key} in {path}')
            samples[key] = values, notes
    return samples


def number(value):
    return f'{value:.2f}'.replace('.', ',')


def table(left, right):
    if not left or left.keys() != right.keys():
        raise ValueError('Different libraries, states or round counts')
    for key in left:
        if left[key][1] != right[key][1]:
            raise ValueError(f'Different display, window or delay for {key}')
    yield ['Библиотека','Состояние','Резидентная 3, МиБ','Резидентная 4, МиБ','Изменение, %',
           'Private Bytes 3, МиБ','Private Bytes 4, МиБ','Процессы 3','Процессы 4','WebView2 3','WebView2 4']
    for count in (0, 1250):
        for state in STATES:
            keys = sorted(k for k in left if k[:2] == (count, state))
            if not keys:
                continue
            if [key[2] for key in keys] != [1,2,3]:
                raise ValueError(f'Expected rounds 1, 2, 3 for {count}, {state}')
            a, b = ([median(samples[key][0][i] for key in keys) for i in range(4)]
                    for samples in (left, right))
            yield ['1250 файлов' if count else 'Пусто', state,
                   number(a[0]), number(b[0]), number(100*(b[0]/a[0]-1)),
                   number(a[1]), number(b[1]), a[2], b[2], a[3], b[3]]


def updated_table(older, previous, current):
    # Keep the original report shape intact for scripts that call table().
    original = list(table(older, previous))
    revised = list(table(older, current))
    if len(original) != 16 or len(revised) != len(original):
        raise ValueError('Need all 15 comparable scenarios including appearance and viewer')
    yield ['Библиотека', 'Состояние', 'Резидентная 3, МиБ', 'Резидентная 4, МиБ',
           'Резидентная Update 1, МиБ', 'К Preview 3, %', 'К Preview 4, %',
           'Private Bytes 3, МиБ', 'Private Bytes 4, МиБ', 'Private Bytes Update 1, МиБ',
           'Процессы 3', 'Процессы 4', 'Процессы Update 1', 'WebView2 3', 'WebView2 4', 'WebView2 Update 1']
    for before, after in zip(original[1:], revised[1:]):
        if before[:3] != after[:3]:
            raise ValueError('Different scenario order')
        pws = float(before[3].replace(',', '.'))
        new = float(after[3].replace(',', '.'))
        yield [*before[:4], after[3], after[4], number(100*(new/pws-1)), *before[5:7], after[6],
               *before[7:9], after[8], *before[9:11], after[10]]


def main():
    cmd = argparse.ArgumentParser(description=__doc__)
    cmd.add_argument('base',type=Path, nargs=2, metavar='CSV')
    cmd.add_argument('--appearance',type=Path,nargs=2,default=(None,None),metavar='CSV')
    cmd.add_argument('--views',type=Path,nargs=2,default=(None,None),metavar='CSV')
    cmd.add_argument('--update', type=Path, nargs=3, metavar=('LONG', 'LOOK', 'VIEWS'),
                     help='Additional three Preview 4 files to compare with the first two builds')
    cmd.add_argument('--output',type=Path,required=True)
    args = cmd.parse_args()
    older, previous = (data(args.base[i], args.appearance[i], args.views[i], i+3) for i in (0,1))
    if args.update:
        rows = list(updated_table(older, previous, data(*args.update, 4)))
    else:
        rows = list(table(older, previous))
    with args.output.open('x',encoding='utf-8-sig',newline='') as stream:
        csv.writer(stream,delimiter=';',quoting=csv.QUOTE_ALL).writerows(rows)


if __name__ == '__main__':
    main()
