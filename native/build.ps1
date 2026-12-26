param([switch]$Test)
$ErrorActionPreference='Stop'
Set-Location -LiteralPath $PSScriptRoot
if (Test-Path 'E:\mingw64\bin') { $env:Path = 'E:\mingw64\bin;' + $env:Path }
$env:TEMP=$env:TMP=Join-Path $PSScriptRoot 'build'
[void][IO.Directory]::CreateDirectory($env:TEMP)
windres.exe -O coff app.rc build\app.o
if ($LASTEXITCODE) { throw 'windres' }
$target='build\AIQuotaGlass.exe'
$opts=@()
if($Test){$target='build\CheckGlass.exe'; $opts=@('-DTEST_GLASS')}
g++.exe @opts -std=c++17 -Wall -Wextra -O2 -fno-rtti -static -s -municode -mwindows -ffunction-sections -fdata-sections '-Wl,--gc-sections' -finput-charset=UTF-8 main.cpp build\app.o -o $target -ldwmapi -lcomctl32 -lshell32 -lgdi32 -luser32 -lole32
if ($LASTEXITCODE) { throw 'g++' }
Get-Item -LiteralPath $target | Select-Object Name,Length