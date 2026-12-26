"""Сборка отчёта Word из документов проекта (python-docx)."""
import re
from pathlib import Path
from docx import Document
from docx.enum.text import WD_ALIGN_PARAGRAPH
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Cm, Pt, RGBColor

ROOT = Path(__file__).resolve().parents[1]
DOCS = ROOT / "docs"


def plain(text):
    text = re.sub(r"\[([^]]+)\]\([^)]+\)", r"\1", text)
    return text.replace("**", "").replace("`", "")


def font(run, size=14, bold=False):
    run.font.name = "Times New Roman"
    run.font.size = Pt(size)
    run.font.bold = bold
    run.font.color.rgb = RGBColor(0, 0, 0)
    run._element.get_or_add_rPr().get_or_add_rFonts().set(qn("w:eastAsia"), "Times New Roman")


def paragraph(doc, text, style=None):
    p = doc.add_paragraph(style=style)
    font(p.add_run(plain(text)))
    if style is None:
        p.alignment = WD_ALIGN_PARAGRAPH.JUSTIFY
    return p


def add_table(doc, lines):
    rows = [[plain(cell.strip()) for cell in line.strip().strip("|").split("|")]
            for line in lines if not re.match(r"^\|\s*[-:]", line)]
    table = doc.add_table(rows=1, cols=len(rows[0]))
    table.style = "Table Grid"
    table.autofit = False
    widths = [1.8, 4.7, 7.0, 3.0] if len(rows[0]) == 4 else [16.5 / len(rows[0])] * len(rows[0])
    for column, width in zip(table.columns, widths):
        column.width = Cm(width)
    for index, values in enumerate(rows):
        table_row = table.rows[0] if index == 0 else table.add_row()
        table_row._tr.get_or_add_trPr().append(OxmlElement("w:cantSplit"))
        cells = table_row.cells
        for cell, value, width in zip(cells, values, widths):
            cell.width = Cm(width)
            p = cell.paragraphs[0]
            p.paragraph_format.first_line_indent = Cm(0)
            p.paragraph_format.line_spacing = 1.5
            font(p.add_run(value), bold=index == 0)
        if index == 0:
            header = OxmlElement("w:tblHeader")
            table.rows[0]._tr.get_or_add_trPr().append(header)
    doc.add_paragraph()


def markdown(doc, content, omit_title=False):
    lines = content.splitlines()
    index = 0
    while index < len(lines):
        line = lines[index].strip()
        if not line:
            index += 1
            continue
        if line.startswith("# ") and omit_title:
            index += 1
            continue
        if line.startswith("|"):
            table_lines = []
            while index < len(lines) and lines[index].strip().startswith("|"):
                table_lines.append(lines[index])
                index += 1
            add_table(doc, table_lines)
            continue
        if line.startswith("```"):
            index += 1
            while index < len(lines) and not lines[index].startswith("```"):
                p = paragraph(doc, lines[index])
                p.paragraph_format.first_line_indent = Cm(0)
                index += 1
            index += 1
            continue
        image = re.fullmatch(r"!\[([^]]*)\]\(([^)]+)\)", line)
        if image:
            p = doc.add_paragraph()
            p.paragraph_format.first_line_indent = Cm(0)
            p.alignment = WD_ALIGN_PARAGRAPH.CENTER
            p.add_run().add_picture(str(DOCS / image[2]), width=Cm(16.3))
            caption = paragraph(doc, image[1])
            caption.alignment = WD_ALIGN_PARAGRAPH.CENTER
            caption.paragraph_format.first_line_indent = Cm(0)
            index += 1
            continue
        heading = re.match(r"^(#{1,3})\s+(.+)", line)
        if heading:
            level = max(1, len(heading[1]) - 1)
            p = doc.add_heading(plain(heading[2]), level=level)
            for run in p.runs:
                font(run, bold=True)
            index += 1
            continue
        if line.startswith("**") and line.endswith("**"):
            p = doc.add_heading(plain(line), level=3)
            for run in p.runs:
                font(run, bold=True)
            index += 1
            continue
        if line.startswith("- "):
            paragraph(doc, line[2:], "List Bullet")
            index += 1
            continue
        parts = [line]
        index += 1
        while index < len(lines) and lines[index].strip() and not re.match(r"^(#|\||```|!\[|- )", lines[index]):
            parts.append(lines[index].strip())
            index += 1
        paragraph(doc, " ".join(parts))


def main():
    doc = Document()
    section = doc.sections[0]
    section.page_width = Cm(21)
    section.page_height = Cm(29.7)
    section.top_margin = Cm(2)
    section.bottom_margin = Cm(2)
    section.left_margin = Cm(3)
    section.right_margin = Cm(1.5)
    section.different_first_page_header_footer = True
    normal = doc.styles["Normal"]
    normal.font.name = "Times New Roman"
    normal.font.size = Pt(14)
    normal.paragraph_format.line_spacing = 1.5
    normal.paragraph_format.space_after = Pt(0)
    normal.paragraph_format.first_line_indent = Cm(1.25)
    normal.paragraph_format.widow_control = True
    for name in ["Heading 1", "Heading 2", "Heading 3", "List Bullet"]:
        style = doc.styles[name]
        style.font.name = "Times New Roman"
        style.font.size = Pt(14)
        style.font.color.rgb = RGBColor(0, 0, 0)
        style.paragraph_format.line_spacing = 1.5
        style.paragraph_format.first_line_indent = Cm(0)
        style.paragraph_format.space_before = Pt(12)
        style.paragraph_format.space_after = Pt(6)
    doc.styles["Heading 1"].paragraph_format.page_break_before = True
    header = section.header.paragraphs[0]
    header.alignment = WD_ALIGN_PARAGRAPH.RIGHT
    header.paragraph_format.first_line_indent = Cm(0)
    font(header.add_run("Диспетчер · Отчёт по проекту"))
    footer = section.footer.paragraphs[0]
    footer.alignment = WD_ALIGN_PARAGRAPH.CENTER
    footer.paragraph_format.first_line_indent = Cm(0)
    field = OxmlElement("w:fldSimple")
    field.set(qn("w:instr"), "PAGE")
    footer._p.append(field)
    for text in ["Курс «C++ и Qt»", "", "ОТЧЁТ ПО ПРОЕКТУ", "«ДИСПЕТЧЕР»", "Версия 1.0.0"]:
        p = paragraph(doc, text)
        p.alignment = WD_ALIGN_PARAGRAPH.CENTER
        p.paragraph_format.first_line_indent = Cm(0)
    for _ in range(3):
        doc.add_paragraph()
    for text in ["Выполнил: Щипунов Дмитрий Владимирович", "Группа: ИСТ04", "Студия: «Точка сборки»", "Заказчик: УК «Северный квартал»"]:
        p = paragraph(doc, text)
        p.alignment = WD_ALIGN_PARAGRAPH.RIGHT
        p.paragraph_format.first_line_indent = Cm(0)
    p = paragraph(doc, "2026")
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.first_line_indent = Cm(0)
    doc.add_page_break()
    p = paragraph(doc, "Содержание")
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.first_line_indent = Cm(0)
    font(p.runs[0], bold=True)
    toc = OxmlElement("w:fldSimple")
    toc.set(qn("w:instr"), 'TOC \\o "1-1" \\h \\z \\u')
    doc.add_paragraph()._p.append(toc)
    source = (DOCS / "REPORT.md").read_text(encoding="utf-8")
    # Титульные сведения уже вынесены на отдельную страницу.
    source = source[source.index("## 1."):]
    markdown(doc, source)
    p = doc.add_heading("Приложение А. Протокол приёмочных испытаний", 1)
    for run in p.runs:
        font(run, bold=True)
    acceptance = (DOCS / "ACCEPTANCE.md").read_text(encoding="utf-8")
    acceptance = re.sub(r"^## (.+)$", r"### \1", acceptance, flags=re.MULTILINE)
    markdown(doc, acceptance[acceptance.index("Основание:"):])
    p = doc.add_heading("Приложение Б. Руководство оператора", 1)
    for run in p.runs:
        font(run, bold=True)
    guide = (DOCS / "USER_GUIDE.md").read_text(encoding="utf-8")
    # В приложении номера основных разделов руководства становятся подзаголовками.
    guide = guide[guide.index("## 1."):]
    guide = re.sub(r"^## (.+)$", r"### \1", guide, flags=re.MULTILINE)
    guide = re.sub(r"^### (3\.\d+\..+)$", r"#### \1", guide, flags=re.MULTILINE)
    # Непосредственное использование четвёртого уровня не добавляет запись в содержание.
    guide = re.sub(r"^#### (.+)$", r"**\1**", guide, flags=re.MULTILINE)
    markdown(doc, guide)
    doc.core_properties.title = "Диспетчер — отчёт по проекту"
    doc.core_properties.author = "Щипунов Дмитрий Владимирович"
    doc.core_properties.subject = "C++ и Qt, ИСТ04"
    doc.save(DOCS / "REPORT.docx")
    print("Отчёт Word собран")


if __name__ == "__main__":
    main()
