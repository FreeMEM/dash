@echo off
rem Dash @VERSION@ para Windows: la orden dash (el Python y el llvm-mingw que trae el paquete)
setlocal
set "PATH=%~dp0terceros\llvm-mingw\bin;%PATH%"
"%~dp0python\python.exe" "%~dp0dash" %*
