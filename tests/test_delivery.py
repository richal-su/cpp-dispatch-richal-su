"""Проверки импорта старых данных и структуры выгрузки Excel."""
import csv
import io
import os
import subprocess
import sys
import tempfile
import time
import unittest
import zipfile
from pathlib import Path
from xml.etree import ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
os.environ["PYTHONIOENCODING"] = "utf-8"


class DeliveryTests(unittest.TestCase):
    def test_import_cp1251(self):
        """ПИ-08: корректные строки переносятся, ошибки перечисляются."""
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / "imported.csv"
            result = subprocess.run(
                [sys.executable, str(ROOT / "tools/import_legacy.py"),
                 str(ROOT / "checks/py13/data/legacy.csv"), str(output)],
                capture_output=True, encoding="utf-8", check=False)
            self.assertEqual(result.returncode, 1)
            self.assertIn("перенесено заявок: 34, пропущено строк: 6", result.stdout)
            self.assertEqual(output.read_bytes(), (ROOT / "checks/py13/data/expected.csv").read_bytes())
            self.assertEqual(len(result.stderr.strip().splitlines()), 6)

    def test_import_50000(self):
        """НФ-05: 50 000 строк Windows-1251 быстрее 60 секунд."""
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "legacy.csv"
            output = Path(directory) / "imported.csv"
            with source.open("w", encoding="cp1251", newline="") as stream:
                writer = csv.writer(stream, delimiter=";")
                writer.writerow(["Дата", "Адрес", "Телефон", "Текст заявки", "Исполнитель", "Отметка"])
                for _ in range(50000):
                    writer.writerow(["05.10.2026 08:15", "ул. Лесная, д. 12, кв. 45", "+79161234567", "Течёт кран", "", ""])
            start = time.perf_counter()
            result = subprocess.run(
                [sys.executable, str(ROOT / "tools/import_legacy.py"), str(source), str(output)],
                capture_output=True, encoding="utf-8", timeout=60, check=False)
            elapsed = time.perf_counter() - start
            self.assertEqual(result.returncode, 0, result.stderr[:1000])
            self.assertIn("перенесено заявок: 50000, пропущено строк: 0", result.stdout)
            self.assertLess(elapsed, 60)
            self.assertEqual(len(output.read_text(encoding="utf-8-sig").splitlines()), 50001)
            print(f"Импорт 50 000 строк: {elapsed:.3f} с")

    def test_excel_package(self):
        """ПИ-06: целая книга, два листа, таблицы и диаграмма с правильным диапазоном."""
        path = Path(tempfile.gettempdir()) / "dispatch-acceptance/report.xlsx"
        with zipfile.ZipFile(path) as book:
            self.assertIsNone(book.testzip())
            for name in book.namelist():
                if name.endswith((".xml", ".rels")):
                    ET.fromstring(book.read(name))
            workbook = ET.fromstring(book.read("xl/workbook.xml"))
            namespace = {"s": "http://schemas.openxmlformats.org/spreadsheetml/2006/main"}
            self.assertEqual([sheet.attrib["name"] for sheet in workbook.findall("s:sheets/s:sheet", namespace)],
                             ["Сводка", "По дням"])
            chart = book.read("xl/charts/chart1.xml").decode("utf-8")
            self.assertIn("'По дням'!$A$2:$A$32", chart)
            self.assertIn("'По дням'!$B$2:$B$32", chart)

    def test_excel_csv(self):
        """ПИ-12: описание с разделителем остаётся одним полем CSV."""
        path = Path(tempfile.gettempdir()) / "dispatch-acceptance/requests.csv"
        data = path.read_bytes()
        self.assertTrue(data.startswith(b"\xef\xbb\xbf"))
        rows = list(csv.reader(io.StringIO(data.decode("utf-8-sig")), delimiter=";"))
        self.assertTrue(all(len(row) == 12 for row in rows))
        self.assertEqual(rows[1][11], "Течёт кран; нужна замена")


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    sys.stderr.reconfigure(encoding="utf-8")
    unittest.main()
