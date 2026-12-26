param([string]$Directory = (Join-Path $env:TEMP 'dispatch-acceptance'))
$ErrorActionPreference = 'Stop'
$excel = New-Object -ComObject Excel.Application
$excel.Visible = $false
$excel.DisplayAlerts = $false
try {
    $book = $excel.Workbooks.Open((Join-Path $Directory 'report.xlsx'), 0, $true)
    if ($book.Worksheets.Count -ne 2) { throw 'В отчёте должно быть два листа' }
    if ($book.Worksheets.Item(2).ChartObjects().Count -ne 1) { throw 'Нет диаграммы по дням' }
    if ($book.Worksheets.Item(2).UsedRange.Rows.Count -ne 32) { throw 'Неверное количество дней' }
    Write-Output 'ПИ-06: книга и диаграмма открыты в Microsoft Excel'
    $book.Close($false)
    $excel.Workbooks.OpenText((Join-Path $Directory 'requests.csv'), 65001, 1, 1, 1, $false, $false, $true, $false, $false, $false)
    $book = $excel.ActiveWorkbook
    $sheet = $book.Worksheets.Item(1)
    if ($sheet.UsedRange.Columns.Count -ne 12) { throw 'В CSV должно быть 12 столбцов' }
    if ($sheet.Cells.Item(1, 1).Text -ne 'номер') { throw 'Не читается русский заголовок' }
    if ($sheet.Cells.Item(2, 12).Text -ne 'Течёт кран; нужна замена') { throw 'Описание прочитано неверно' }
    Write-Output 'ПИ-12: CSV прочитан в Microsoft Excel, 12 столбцов, русский текст сохранён'
    $book.Close($false)
} finally {
    $excel.Quit()
    [void][Runtime.InteropServices.Marshal]::FinalReleaseComObject($excel)
}
