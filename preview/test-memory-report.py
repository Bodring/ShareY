"""Offline tests for compare-memory.py. No app, screenshots or profile required."""
import csv
from contextlib import redirect_stdout, redirect_stderr
from io import StringIO
from pathlib import Path
import runpy
from tempfile import TemporaryDirectory
import unittest


compare = runpy.run_path(str(Path(__file__).with_name('compare-memory.py')))
HOST = 'ShareY Preview.exe'


class Comparison(unittest.TestCase):
    def setUp(self):
        folder = TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.dir = Path(folder.name)
        self.rows = []
        for n, pws in enumerate(('10.00', '15.00', '12.00'), 1):
            for state in ('Старт в трей', 'Захват', 'Модуль открыт', 'Модуль закрыт'):
                tool = state == 'Модуль открыт'
                pause = 3 if tool or state == 'Старт в трей' else 5
                self.rows.append(['4', '1250', state, str(n), pws, '60.00', str(1 + tool), '0',
                                  f'3840×2160, 144 DPI, 1665×1185, M1, {pause} s',
                                  ('tool.exe,' if tool else '') + HOST])
        self.first = self.save('before.csv', self.rows)
        self.out = self.dir/'result.csv'

    def save(self, name, rows):
        path = self.dir/name
        with path.open('w', encoding='utf-8-sig', newline='') as fp:
            writer = csv.writer(fp, delimiter=';')
            writer.writerow(compare['COLUMNS'] + (compare['EXTRA'] if rows and len(rows[0]) == 13 else []))
            writer.writerows(rows)
        return path

    def run_cli(self, *opts):
        with redirect_stdout(StringIO()), redirect_stderr(StringIO()):
            return compare['main']([str(self.first), str(self.save('новая серия.csv',self.rows)),
                                    '--output',str(self.out), *opts])

    def test_repeats_and_process_order(self):
        self.rows.reverse()
        for row in self.rows:
            if row[2] == 'Модуль открыт':
                row[9] = HOST + ',tool.exe'
        self.assertEqual(self.run_cli('--max-growth','0'),0)
        with self.out.open('r', encoding='utf-8-sig', newline='') as fp:
            entries = list(csv.reader(fp, delimiter=';'))
        self.assertEqual(len(entries),9)
        self.assertEqual(entries[1][4:11],['12,00','12,00','0,00','10,00','15,00','10,00','15,00'])
        self.assertEqual(entries[5][11],'2')

    def test_release_and_preview(self):
        for row in self.rows:
            row[0] = '1.0.0'
            row[9] = row[9].replace(HOST, 'ShareY.exe')
        self.assertEqual(self.run_cli('--max-growth','0'), 0)
        release = self.save('release.csv', self.rows)
        self.assertEqual(compare['compare'](release, release)[1], 0)
        self.rows[0][9] = HOST
        with self.assertRaises(ValueError):
            compare['series'](self.save('wrong-host.csv', self.rows))
        self.rows[0][0] = '4'
        with self.assertRaises(ValueError):
            compare['series'](self.save('mixed.csv', self.rows))

    def test_optional_threshold_is_strict(self):
        self.rows[9][4]='12.31'
        self.assertEqual(self.run_cli('--max-growth','0.30'),3)
        self.assertIn('Выше',self.out.read_text('utf-8-sig'))
        self.out=self.dir/'equal.csv'
        self.assertEqual(self.run_cli('--max-growth','0.31'),0)

    def test_protect_existing_output(self):
        self.out.write_bytes(b'keep')
        with self.assertRaises(SystemExit) as error:
            self.run_cli()
        self.assertEqual(error.exception.code,2)
        self.assertEqual(self.out.read_bytes(),b'keep')

    def test_bad_value(self):
        for column, value in [(0,'3'), (1,'0'), (2,'=bad'), (3,'2'), (4,'nan'), (4,'inf'),
                              (4,'-1'), (5,'0'), (6,'2'), (7,'1'), (8,'96 DPI'),
                              (9,'msedgewebview2.exe'),(9,'tool.exe')]:
            with self.subTest(value=value):
                old = self.rows[0][column]
                self.rows[0][column]=value
                with self.assertRaises(ValueError):
                    compare['series'](self.save('bad.csv', self.rows))
                self.rows[0][column]=old

    def test_incomplete_or_incompatible_data(self):
        for rows in ([], self.rows[:-1], self.rows[:8], self.rows[4:],
                     self.rows + [self.rows[1]], [r for r in self.rows if r[2]!='Модуль закрыт'],
                     [r[:8]+[r[8].replace('1665','1670')]+r[9:] for r in self.rows],
                     [r[:8]+[r[8].replace('144','96')]+r[9:] for r in self.rows],
                     [r[:8]+[r[8].replace('3 s','4 s')]+r[9:] for r in self.rows]):
            with self.assertRaises(ValueError):
                compare['compare'](self.first, self.save('bad.csv',rows))

    def test_resource_counters(self):
        rows=[v+['402','74','36'] for v in self.rows]
        path=self.save('long.csv',rows)
        result,over=compare['compare'](path,path)
        self.assertEqual(len(result),20)
        self.assertEqual(over,0)
        self.assertEqual(result[2][4:7],['402','402','0'])
        with self.assertRaises(ValueError):
            compare['compare'](self.first,path)


if __name__=='__main__':
    unittest.main(verbosity=2)
