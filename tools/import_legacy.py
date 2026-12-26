#!/usr/bin/env python3
"""Перенос заявок из выгрузки старой программы в формат «Диспетчера»."""

import csv
import re
import sys
from datetime import datetime

OLD_HEADER = ["Дата", "Адрес", "Телефон", "Текст заявки", "Исполнитель", "Отметка"]
NEW_HEADER = ["номер", "создана", "дом", "подъезд", "квартира", "телефон", "вид",
              "срочность", "состояние", "мастер", "выполнена", "описание"]
ADDRESS = re.compile(r"^(?:(?:ул\.|пер\.|пр-т)\s*)?(.+?)\s*,\s*д\.\s*(.+?)\s*,\s*кв\.\s*(\d+)\s*$",
                     re.IGNORECASE)
KINDS = [
    ("сантехника", ("кран", "труб", "стояк", "засор", "вод", "унитаз", "канализац")),
    ("электрика", ("свет", "розетк", "щиток", "провод", "лампочк", "электричество")),
    ("лифт", ("лифт",)),
    ("отопление", ("батаре", "отопление", "радиатор")),
    ("уборка", ("мусор", "уборк", "гряз")),
]


def parse_date(value):
    if not re.fullmatch(r"\d{2}\.\d{2}\.\d{4} \d{2}:\d{2}", value):
        raise ValueError(f"дата: не дата «{value}»")
    try:
        return datetime.strptime(value, "%d.%m.%Y %H:%M")
    except ValueError as exc:
        raise ValueError(f"дата: не дата «{value}»") from exc


def convert(row, number):
    if len(row) != 6:
        raise ValueError(f"полей {len(row)}, нужно 6")
    date, address, phone, text, master, mark = (value.strip() for value in row)
    created = parse_date(date)
    match = ADDRESS.fullmatch(address)
    if not match or int(match.group(3)) <= 0 or not match.group(1).strip() or not match.group(2).strip():
        raise ValueError(f"адрес: не разобрать «{address}»")
    house = f"{match.group(1).strip()} {match.group(2).strip()}"
    digits = re.sub(r"[\s()+-]", "", phone)
    if len(digits) == 11 and digits[0] in "78":
        digits = digits[1:]
    if not re.fullmatch(r"\d{10}", digits, flags=re.ASCII):
        raise ValueError(f"телефон: не номер «{phone}»")
    if not text or "\n" in text or "\r" in text:
        raise ValueError("текст заявки: пусто или перевод строки")
    state = "назначена" if master else "новая"
    done = ""
    if mark == "отменено":
        state = "отменена"
    elif mark.startswith("выполнено "):
        finished = parse_date(mark[len("выполнено "):])
        if finished < created:
            raise ValueError("выполнено раньше создания")
        if not master:
            raise ValueError("выполнено, но нет исполнителя")
        state = "закрыта"
        done = finished.strftime("%Y-%m-%d %H:%M")
    elif mark:
        raise ValueError(f"отметка: непонятно «{mark}»")
    kind = next((name for name, words in KINDS if any(word in text.lower() for word in words)),
                "прочее")
    return [number, created.strftime("%Y-%m-%d %H:%M"), house, 1, match.group(3),
            "+7" + digits, kind, "обычная", state, master, done, text]


def main(argv):
    if len(argv) != 3:
        print("Использование: import_legacy.py старые.csv requests.csv", file=sys.stderr)
        return 2
    try:
        with open(argv[1], encoding="cp1251", newline="") as source:
            reader = csv.reader(source, delimiter=";", strict=True)
            if next(reader, None) != OLD_HEADER:
                raise ValueError("неверный заголовок файла")
            rows = []
            skipped = 0
            for row in reader:
                if not row or all(not value.strip() for value in row):
                    continue
                try:
                    rows.append(convert(row, len(rows) + 1))
                except ValueError as exc:
                    print(f"строка {reader.line_num}: {exc}", file=sys.stderr)
                    skipped += 1
        with open(argv[2], "w", encoding="utf-8-sig", newline="") as destination:
            writer = csv.writer(destination, delimiter=";", lineterminator="\r\n",
                                quoting=csv.QUOTE_NONE, escapechar=None)
            writer.writerow(NEW_HEADER)
            for row in rows:
                destination.write(";".join(map(str, row)) + "\r\n")
    except (OSError, UnicodeError, csv.Error, ValueError) as exc:
        print(f"ошибка файла: {exc}", file=sys.stderr)
        return 2
    print(f"перенесено заявок: {len(rows)}, пропущено строк: {skipped}")
    return 1 if skipped else 0


if __name__ == "__main__":
    sys.stdout.reconfigure(newline="\n")
    sys.stderr.reconfigure(newline="\n")
    sys.exit(main(sys.argv))
