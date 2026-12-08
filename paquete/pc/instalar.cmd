@echo off
rem Instala Dash @VERSION@ para este usuario: Dash en %LOCALAPPDATA%\Dash\@VERSION@ y la orden dash en el PATH del
rem usuario. No necesita permisos de administrador. Para quitarlo: borrar esa carpeta y quitarla del PATH.
setlocal
set "DESTINO=%LOCALAPPDATA%\Dash\@VERSION@"
if /i "%~dp0"=="%DESTINO%\" goto path
echo Copiando Dash a %DESTINO% ...
if exist "%DESTINO%" rmdir /s /q "%DESTINO%"
robocopy "%~dp0." "%DESTINO%" /e /nfl /ndl /njh /njs /np >nul
if errorlevel 8 (
    echo No se pudo copiar Dash a %DESTINO%
    exit /b 1
)
:path
powershell -NoProfile -Command "$d='%DESTINO%'; $p=[Environment]::GetEnvironmentVariable('Path','User'); $l=@($p -split ';' | Where-Object { $_ -and $_ -notlike '*\Dash\*' }); [Environment]::SetEnvironmentVariable('Path', (($l + $d) -join ';'), 'User')"
echo Dash @VERSION@ instalado en %DESTINO%
echo Abre otra ventana de la consola y pruebalo:
echo   dash --windows "%DESTINO%\examples\hola.dash" -o hola.exe
echo   hola.exe
