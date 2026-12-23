# Thunderbird AutoPrint 0.9.1 RC1 — диагностика Windows

## Сборка
Используйте Qt 6.11.x (Core, Sql), CMake и совместимый MinGW/MSVC. CI настроен на 6.11.2; доступность SDK не проверена. Из корня исходников:

```powershell
cmake -S engine -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
cmake --install build --config Release --prefix package
windeployqt --release --compiler-runtime package/bin/AutoPrintEngine.exe
python installer/package.py
```

Закройте Thunderbird, сохраните копию прежнего EXE и базы queue.sqlite. Замените комплект bin целиком совместимыми DLL и EXE, установите XPI 0.9.1 через менеджер дополнений. Если путь к EXE изменился, повторите регистрацию штатным скриптом. Не удаляйте прежнюю очередь. Не нажимайте повтор для старых заданий до проверки принтера.

## Диагностика
В PowerShell (путь к новому EXE при необходимости исправьте):

```powershell
$exe = 'D:\AutoPrintTest\bin\AutoPrintEngine.exe'
New-Item -ItemType Directory -Path 'H:\temp\1' -Force
Set-Content -LiteralPath 'H:\temp\1\test.txt' -Value 'AutoPrint diagnostic ASCII'
& $exe --diagnostic-print 'H:\temp\1\test.txt'
$LASTEXITCODE
$dir = Join-Path $env:LOCALAPPDATA 'LabFT\AutoPrintEngine'
New-Item -ItemType Directory -Path $dir -Force
$file = Join-Path $dir 'diagnostic.txt'
Set-Content -LiteralPath $file -Value 'AutoPrint diagnostic profile'
& $exe --diagnostic-print $file
$LASTEXITCODE
Get-Content -LiteralPath (Join-Path $dir 'autoprint-debug.log') -Encoding UTF8
```

Каждый вызов может распечатать один лист. Код 0 означает принятие Shell-запроса, не физическую печать. Сравните с `Start-Process -FilePath $file -Verb Print`. Затем запустите Thunderbird, проверьте подключение, выполните одну тестовую печать и дождитесь обработки очереди. Пришлите журнал и сообщите, какие листы вышли. Журнал содержит локальные пути; при необходимости обезличьте их.

## Ограничения
Windows-сборка и физическая печать не проверены в среде разработки. Изменены режим показа, рабочий каталог, получение дескриптора процесса и ожидание до 5 секунд. Это диагностическая гипотеза, не доказанное исправление. COM и Unicode Shell API уже присутствовали в 0.9.0. Хранилище не перенесено; H:\temp\1 используется только для отдельного теста. Мониторинг spooler и исходные имена вложений отложены. Старые задания не переотправляются автоматически.
