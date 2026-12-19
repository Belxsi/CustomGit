@echo off
setlocal enabledelayedexpansion
chcp 65001 >nul

rem === Настройки ===
set "OUTFILE=combined.txt"
rem Корневая папка: первый аргумент или текущая директория
set "ROOT=%~1"
if "%ROOT%"=="" set "ROOT=%CD%"

echo Сборка из: "%ROOT%"
echo Результат:  "%OUTFILE%"

if exist "%OUTFILE%" del /f /q "%OUTFILE%"

rem === Проходим рекурсивно по всем .cpp .h .proto ===
for /r "%ROOT%" %%F in (*.cpp *.h *.proto) do (
    echo ============================================================>>"%OUTFILE%"
    echo FILE: %%~fF>>"%OUTFILE%"
    echo ============================================================>>"%OUTFILE%"
    type "%%~fF">>"%OUTFILE%"
    echo.>>"%OUTFILE%"
    echo.>>"%OUTFILE%"
)

echo Готово. Файл: "%OUTFILE%"
endlocal
pause