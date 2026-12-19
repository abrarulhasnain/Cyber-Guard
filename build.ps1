param([string]$Sfml = "C:\SFML-3.0.0")
$files = @("src\main.cpp") + (Get-ChildItem -Path modules -Recurse -Filter *.cpp | ForEach-Object { $_.FullName })
g++ -std=c++17 -Wall -Imodules -I"$Sfml\include" $files -o CyberGuard.exe -L"$Sfml\lib" -lsfml-graphics -lsfml-window -lsfml-system
if ($LASTEXITCODE -eq 0) { Write-Host "BUILD OK" -ForegroundColor Green } else { Write-Host "BUILD FAILED" -ForegroundColor Red }
