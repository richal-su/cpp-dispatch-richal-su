param([string]$OutputDirectory = (Join-Path $env:TEMP 'dispatch-windows'))
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$deliveryDirectory = [IO.Path]::GetFullPath($OutputDirectory)
# MinGW objdump не принимает путь с кириллицей: сборка комплекта идёт в TEMP.
$OutputDirectory = Join-Path $env:TEMP ('dispatch-package-' + [guid]::NewGuid().ToString('N'))
$build = Join-Path $env:TEMP 'dispatch-package-build'
$env:Path = "C:\msys64\mingw64\bin;C:\msys64\usr\bin;" + $env:Path
cmake -S $root -B $build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSAN=OFF
if ($LASTEXITCODE -ne 0) { throw 'Не настроена сборка' }
cmake --build $build
if ($LASTEXITCODE -ne 0) { throw 'Ошибка сборки' }
New-Item -ItemType Directory -Force -Path $OutputDirectory | Out-Null
Copy-Item -LiteralPath (Join-Path $build 'dispatch.exe'), (Join-Path $build 'dispatch-gui.exe') -Destination $OutputDirectory -Force
windeployqt --release --no-translations --compiler-runtime (Join-Path $OutputDirectory 'dispatch-gui.exe')
if ($LASTEXITCODE -ne 0) { throw 'Не удалось собрать библиотеки Qt' }
foreach ($dll in @('libstdc++-6.dll', 'libgcc_s_seh-1.dll', 'libwinpthread-1.dll')) {
    Copy-Item -LiteralPath (Join-Path 'C:\msys64\mingw64\bin' $dll) -Destination $OutputDirectory -Force
}
$queue = [Collections.Generic.Queue[string]]::new()
$seen = [Collections.Generic.HashSet[string]]::new()
Get-ChildItem -LiteralPath $OutputDirectory -Recurse -File | Where-Object { $_.Extension -in @('.dll', '.exe') } | ForEach-Object { $queue.Enqueue($_.FullName) }
while ($queue.Count -gt 0) {
    $binary = $queue.Dequeue()
    if (-not $seen.Add($binary)) { continue }
    $imports = & objdump -p $binary
    if ($LASTEXITCODE -ne 0) { throw "Не прочитаны зависимости: $binary" }
    foreach ($line in $imports) {
        if ($line -notmatch 'DLL Name:\s*(\S+)') { continue }
        $name = $Matches[1]
        $destination = Join-Path $OutputDirectory $name
        $source = Join-Path 'C:\msys64\mingw64\bin' $name
        if ((-not (Test-Path -LiteralPath $destination)) -and (Test-Path -LiteralPath $source)) {
            Copy-Item -LiteralPath $source -Destination $destination
            $queue.Enqueue($destination)
        }
    }
}
foreach ($directory in @('data', 'docs', 'tools')) {
    Copy-Item -LiteralPath (Join-Path $root $directory) -Destination $OutputDirectory -Recurse -Force
}
Copy-Item -LiteralPath (Join-Path $root 'README.md'), (Join-Path $root 'CHANGELOG.md') -Destination $OutputDirectory -Force
New-Item -ItemType Directory -Force -Path $deliveryDirectory | Out-Null
Get-ChildItem -LiteralPath $OutputDirectory | ForEach-Object {
    Copy-Item -LiteralPath $_.FullName -Destination $deliveryDirectory -Recurse -Force
}
$archive = $deliveryDirectory + '.zip'
Compress-Archive -Path (Join-Path $OutputDirectory '*') -DestinationPath $archive -Force
Write-Output "Комплект Windows: $deliveryDirectory"
Write-Output "Архив: $archive"
