#include "XlsxReader.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <QTextStream>

static bool writeFile(const QString &path, const QString &content)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qWarning() << file.errorString();
        return false;
    }

    QTextStream stream(&file);
    stream << content;
    return true;
}

static bool zipDirectory(const QString &sourceDir, const QString &zipPath)
{
    const QString intermediateZip = zipPath + ".zip";
    QProcess process;
    process.setProgram(QStringLiteral("powershell"));
    process.setWorkingDirectory(sourceDir);
    process.setArguments({
        QStringLiteral("-NoProfile"),
        QStringLiteral("-ExecutionPolicy"),
        QStringLiteral("Bypass"),
        QStringLiteral("-Command"),
        QStringLiteral("Compress-Archive -Path * -DestinationPath '%1' -Force").arg(intermediateZip)
    });
    process.start();
    const bool compressed = process.waitForFinished(60000)
        && process.exitStatus() == QProcess::NormalExit
        && process.exitCode() == 0;
    return compressed && QFile::copy(intermediateZip, zipPath);
}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    Q_UNUSED(app);

    QTemporaryDir tempDir;
    if (!tempDir.isValid()) {
        qWarning() << "temporary directory is invalid";
        return 1;
    }

    const QString root = tempDir.path() + "/xlsx-root";
    if (!QDir().mkpath(root + "/_rels")
        || !QDir().mkpath(root + "/xl/_rels")
        || !QDir().mkpath(root + "/xl/worksheets")) {
        qWarning() << "failed to create xlsx folders";
        return 1;
    }

    const bool wroteFiles =
        writeFile(root + "/[Content_Types].xml",
                  R"(<?xml version="1.0" encoding="UTF-8"?>
<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">
  <Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>
  <Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>
  <Override PartName="/xl/sharedStrings.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sharedStrings+xml"/>
</Types>)")
        && writeFile(root + "/_rels/.rels",
                     R"(<?xml version="1.0" encoding="UTF-8"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
  <Relationship Id="rId1" Target="xl/workbook.xml" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument"/>
</Relationships>)")
        && writeFile(root + "/xl/workbook.xml",
                     R"(<?xml version="1.0" encoding="UTF-8"?>
<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">
  <sheets><sheet name="OEM" sheetId="1" r:id="rId1"/></sheets>
</workbook>)")
        && writeFile(root + "/xl/_rels/workbook.xml.rels",
                     R"(<?xml version="1.0" encoding="UTF-8"?>
<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">
  <Relationship Id="rId1" Target="worksheets/sheet1.xml" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet"/>
</Relationships>)")
        && writeFile(root + "/xl/sharedStrings.xml",
                     R"(<?xml version="1.0" encoding="UTF-8"?>
<sst xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">
  <si><t>OEM REF</t></si>
  <si><t>A11-350111</t></si>
  <si><t>VWF 0601</t></si>
</sst>)")
        && writeFile(root + "/xl/worksheets/sheet1.xml",
                     R"(<?xml version="1.0" encoding="UTF-8"?>
<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main">
  <sheetData>
    <row r="1"><c r="A1" t="s"><v>0</v></c></row>
    <row r="2"><c r="A2" t="s"><v>1</v></c><c r="B2" t="s"><v>2</v></c></row>
  </sheetData>
</worksheet>)");

    if (!wroteFiles) {
        return 1;
    }

    const QString xlsxPath = tempDir.path() + "/sample.xlsx";
    if (!zipDirectory(root, xlsxPath)) {
        qWarning() << "failed to create xlsx archive";
        return 1;
    }

    QString error;
    const auto rows = XlsxReader::readFile(xlsxPath, &error);
    if (!error.isEmpty()) {
        qWarning() << error;
        return 1;
    }

    if (rows.size() != 2
        || rows.at(1).sheetName != QStringLiteral("OEM")
        || rows.at(1).rowNumber != 2
        || rows.at(1).cells.value(0) != QStringLiteral("A11-350111")
        || rows.at(1).cells.value(1) != QStringLiteral("VWF 0601")) {
        qWarning() << "unexpected rows" << rows.size();
        return 1;
    }

    return 0;
}
