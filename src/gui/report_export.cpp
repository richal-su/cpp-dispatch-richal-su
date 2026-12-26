#include "report_export.hpp"

#include <QByteArray>
#include <QDataStream>
#include <QSaveFile>
#include <QStringList>
#include <array>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>
namespace {
struct Entry {
    QByteArray name;
    QByteArray data;
    quint32 crc;
    quint32 offset = 0;
};
quint32 crc32(const QByteArray& data) {
    quint32 crc = 0xFFFFFFFFU;
    for (const auto byte : data) {
        crc ^= static_cast<unsigned char>(byte);
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1U) ^ ((crc & 1U) ? 0xEDB88320U : 0U);
        }
    }
    return ~crc;
}
void zip(const QString& path, std::vector<Entry> entries) {
    QByteArray bytes;
    QDataStream out(&bytes, QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::LittleEndian);
    for (auto& entry : entries) {
        if (entry.name.size() > std::numeric_limits<quint16>::max() ||
            entry.data.size() > std::numeric_limits<int>::max()) {
            throw std::runtime_error("слишком большой лист книги Excel");
        }
        entry.crc = crc32(entry.data);
        entry.offset = static_cast<quint32>(bytes.size());
        out << quint32(0x04034B50) << quint16(20) << quint16(0) << quint16(0) << quint16(0) << quint16(33)
            << entry.crc << quint32(entry.data.size()) << quint32(entry.data.size())
            << quint16(entry.name.size()) << quint16(0);
        out.writeRawData(entry.name.constData(), static_cast<int>(entry.name.size()));
        out.writeRawData(entry.data.constData(), static_cast<int>(entry.data.size()));
    }
    const auto offset = static_cast<quint32>(bytes.size());
    for (const auto& entry : entries) {
        out << quint32(0x02014B50) << quint16(20) << quint16(20) << quint16(0) << quint16(0) << quint16(0)
            << quint16(33) << entry.crc << quint32(entry.data.size()) << quint32(entry.data.size())
            << quint16(entry.name.size()) << quint16(0) << quint16(0) << quint16(0) << quint16(0)
            << quint32(0) << entry.offset;
        out.writeRawData(entry.name.constData(), static_cast<int>(entry.name.size()));
    }
    const auto size = static_cast<quint32>(bytes.size()) - offset;
    out << quint32(0x06054B50) << quint16(0) << quint16(0) << quint16(entries.size())
        << quint16(entries.size()) << size << offset << quint16(0);
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) {
        throw std::runtime_error("не сохранить книгу Excel");
    }
}
QString cell(int col, int row, const QString& text, bool number = false, bool heading = false) {
    const auto reference = QString(QChar('A' + col)) + QString::number(row);
    const auto style = heading ? QStringLiteral(" s=\"1\"") : QString();
    if (number) {
        return QStringLiteral("<c r=\"%1\"%2><v>%3</v></c>").arg(reference, style, text);
    }
    return QStringLiteral("<c r=\"%1\" t=\"inlineStr\"%2><is><t xml:space=\"preserve\">%3</t></is></c>")
        .arg(reference, style, text.toHtmlEscaped());
}
QString row(int index, const QStringList& values, bool heading = false) {
    QString result = QStringLiteral("<row r=\"%1\">").arg(index);
    for (int col = 0; col < values.size(); ++col) {
        result += cell(col, index, values[col], !heading && col > 0, heading);
    }
    return result + QStringLiteral("</row>");
}
const QString sheet_start = QStringLiteral(
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?><worksheet "
    "xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
    "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><sheetViews><sheetView "
    "workbookViewId=\"0\"/>"
    "</sheetViews><cols><col min=\"1\" max=\"1\" width=\"30\" customWidth=\"1\"/><col min=\"2\" max=\"4\" "
    "width=\"20\" customWidth=\"1\"/></cols><sheetData>");
}  // namespace
void export_report(const dispatch::PeriodReport& report, const QString& path) {
    QString summary = sheet_start;
    summary += row(1,
                   {QStringLiteral("Отчёт за период"), QString::fromStdString(report.from),
                    QString::fromStdString(report.to)},
                   true);
    summary += row(3,
                   {QStringLiteral("Вид работ"), QStringLiteral("Всего"), QStringLiteral("В срок"),
                    QStringLiteral("Просрочено")},
                   true);
    int index = 4;
    for (const auto& [kind, counts] : report.kinds) {
        summary += row(index++, {QString::fromStdString(kind), QString::number(counts.total),
                                 QString::number(counts.on_time), QString::number(counts.late)});
    }
    summary += row(index++, {QStringLiteral("Итого"), QString::number(report.totals.total),
                             QString::number(report.totals.on_time), QString::number(report.totals.late)});
    summary += row(++index, {QStringLiteral("Мастер"), QStringLiteral("Закрыто заявок")}, true);
    for (const auto& [master, count] : report.masters) {
        summary += row(++index, {QString::fromStdString(master), QString::number(count)});
    }
    summary += QStringLiteral("</sheetData></worksheet>");
    QString days = sheet_start + row(1, {QStringLiteral("Дата"), QStringLiteral("Заявок")}, true);
    index = 2;
    for (const auto& [day, count] : report.days) {
        days += row(index++, {QString::fromStdString(day), QString::number(count)});
    }
    days += QStringLiteral("</sheetData><drawing r:id=\"rId1\"/></worksheet>");
    const auto last = QString::number(report.days.size() + 1);
    const QString chart =
        QStringLiteral(
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?><c:chartSpace "
            "xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" "
            "xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\"><c:lang "
            "val=\"ru-RU\"/><c:chart><c:autoTitleDeleted val=\"1\"/>"
            "<c:plotArea><c:layout/><c:barChart><c:barDir val=\"col\"/><c:grouping "
            "val=\"clustered\"/><c:ser><c:idx val=\"0\"/><c:order val=\"0\"/>"
            "<c:tx><c:v>Заявки по дням</c:v></c:tx><c:cat><c:strRef><c:f>'По "
            "дням'!$A$2:$A$%1</c:f></c:strRef></c:cat>"
            "<c:val><c:numRef><c:f>'По дням'!$B$2:$B$%1</c:f></c:numRef></c:val></c:ser><c:axId "
            "val=\"1\"/><c:axId val=\"2\"/></c:barChart>"
            "<c:catAx><c:axId val=\"1\"/><c:scaling><c:orientation val=\"minMax\"/></c:scaling><c:axPos "
            "val=\"b\"/><c:crossAx val=\"2\"/>"
            "<c:crosses val=\"autoZero\"/></c:catAx><c:valAx><c:axId val=\"2\"/><c:scaling><c:orientation "
            "val=\"minMax\"/></c:scaling>"
            "<c:axPos val=\"l\"/><c:majorGridlines/><c:numFmt formatCode=\"0\" "
            "sourceLinked=\"0\"/><c:crossAx val=\"1\"/>"
            "<c:crosses val=\"autoZero\"/><c:crossBetween "
            "val=\"between\"/></c:valAx></c:plotArea><c:plotVisOnly val=\"1\"/>"
            "</c:chart></c:chartSpace>")
            .arg(last);
    const QByteArray rel_start =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?><Relationships "
        "xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">";
    const QByteArray rel_end = "</Relationships>";
    const QByteArray rel_base = "http://schemas.openxmlformats.org/officeDocument/2006/relationships/";
    auto relation = [&rel_base](const QByteArray& id, const QByteArray& type, const QByteArray& target) {
        return "<Relationship Id=\"" + id + "\" Type=\"" + rel_base + type + "\" Target=\"" + target + "\"/>";
    };
    const QByteArray workbook =
        QStringLiteral(
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?><workbook "
            "xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
            "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><sheets>"
            "<sheet name=\"Сводка\" sheetId=\"1\" r:id=\"rId1\"/><sheet name=\"По дням\" sheetId=\"2\" "
            "r:id=\"rId2\"/></sheets></workbook>")
            .toUtf8();
    const QByteArray drawing =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?><xdr:wsDr "
        "xmlns:xdr=\"http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing\" "
        "xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/"
        "main\"><xdr:twoCellAnchor><xdr:from><xdr:col>3</xdr:col><xdr:colOff>0</xdr:colOff>"
        "<xdr:row>1</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:from><xdr:to><xdr:col>14</"
        "xdr:col><xdr:colOff>0</xdr:colOff>"
        "<xdr:row>22</xdr:row><xdr:rowOff>0</xdr:rowOff></xdr:to><xdr:graphicFrame "
        "macro=\"\"><xdr:nvGraphicFramePr>"
        "<xdr:cNvPr id=\"2\" name=\"Заявки по "
        "дням\"/><xdr:cNvGraphicFramePr/></xdr:nvGraphicFramePr><xdr:xfrm>"
        "<a:off x=\"0\" y=\"0\"/><a:ext cx=\"0\" cy=\"0\"/></xdr:xfrm><a:graphic><a:graphicData "
        "uri=\"http://schemas.openxmlformats.org/drawingml/2006/chart\">"
        "<c:chart xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" "
        "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
        "r:id=\"rId1\"/></a:graphicData></a:graphic></xdr:graphicFrame><xdr:clientData/></"
        "xdr:twoCellAnchor></xdr:wsDr>";
    const QByteArray styles =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?><styleSheet "
        "xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        "<fonts count=\"2\"><font><sz val=\"11\"/><name val=\"Calibri\"/></font><font><b/><sz "
        "val=\"11\"/><name val=\"Calibri\"/></font></fonts>"
        "<fills count=\"2\"><fill><patternFill patternType=\"none\"/></fill><fill><patternFill "
        "patternType=\"gray125\"/></fill></fills>"
        "<borders count=\"1\"><border/></borders><cellStyleXfs count=\"1\"><xf/></cellStyleXfs><cellXfs "
        "count=\"2\">"
        "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/><xf numFmtId=\"0\" "
        "fontId=\"1\" fillId=\"0\" borderId=\"0\" xfId=\"0\" applyFont=\"1\"/>"
        "</cellXfs><cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" "
        "builtinId=\"0\"/></cellStyles></styleSheet>";
    const QByteArray types =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?><Types "
        "xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
        "<Default Extension=\"rels\" "
        "ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
        "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
        "<Override PartName=\"/xl/workbook.xml\" "
        "ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
        "<Override PartName=\"/xl/worksheets/sheet1.xml\" "
        "ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>"
        "<Override PartName=\"/xl/worksheets/sheet2.xml\" "
        "ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>"
        "<Override PartName=\"/xl/styles.xml\" "
        "ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>"
        "<Override PartName=\"/xl/drawings/drawing1.xml\" "
        "ContentType=\"application/vnd.openxmlformats-officedocument.drawing+xml\"/>"
        "<Override PartName=\"/xl/charts/chart1.xml\" "
        "ContentType=\"application/vnd.openxmlformats-officedocument.drawingml.chart+xml\"/></Types>";
    zip(path,
        {{"[Content_Types].xml", types, 0},
         {"_rels/.rels", rel_start + relation("rId1", "officeDocument", "xl/workbook.xml") + rel_end, 0},
         {"xl/workbook.xml", workbook, 0},
         {"xl/_rels/workbook.xml.rels",
          rel_start + relation("rId1", "worksheet", "worksheets/sheet1.xml") +
              relation("rId2", "worksheet", "worksheets/sheet2.xml") +
              relation("rId3", "styles", "styles.xml") + rel_end,
          0},
         {"xl/styles.xml", styles, 0},
         {"xl/worksheets/sheet1.xml", summary.toUtf8(), 0},
         {"xl/worksheets/sheet2.xml", days.toUtf8(), 0},
         {"xl/worksheets/_rels/sheet2.xml.rels",
          rel_start + relation("rId1", "drawing", "../drawings/drawing1.xml") + rel_end, 0},
         {"xl/drawings/drawing1.xml", drawing, 0},
         {"xl/drawings/_rels/drawing1.xml.rels",
          rel_start + relation("rId1", "chart", "../charts/chart1.xml") + rel_end, 0},
         {"xl/charts/chart1.xml", chart.toUtf8(), 0}});
}
