@echo off
rem ==========================================================================
rem  JS LAUNCHER - build no Windows (OpenOrbis PS4 Toolchain)
rem  Uso: dar dois cliques ou rodar "build.bat" na pasta do projeto.
rem  Resultado: build\IV0000-JSLN00001_00-JSLAUNCHER000000.pkg
rem ==========================================================================
setlocal EnableDelayedExpansion
cd /d "%~dp0"

rem ---- Informacoes do pacote ------------------------------------------------
set PKG_TITLE=JS LAUNCHER
set PKG_VERSION=3.00
set PKG_TITLE_ID=JSLN00001
set PKG_CONTENT_ID=IV0000-JSLN00001_00-JSLAUNCHER000000

rem ---- Bibliotecas -----------------------------------------------------------
set LIBS=-lc -lkernel -lc++ -lSceRtc -lSceUserService -lSceSystemService -lSceLncUtil -lSceVideoOut -lSceAudioOut -lScePad -lSceSysmodule -lSceFreeType -lSDL2

rem ---- Checagens -------------------------------------------------------------
if "%OO_PS4_TOOLCHAIN%"=="" (
    echo [ERRO] A variavel OO_PS4_TOOLCHAIN nao esta definida.
    echo        Instale o OpenOrbis Toolchain e abra um terminal novo.
    goto fail
)
set TC=%OO_PS4_TOOLCHAIN%
set BIN=%TC%\bin\windows

where clang >nul 2>nul || ( echo [ERRO] clang nao encontrado no PATH. & goto fail )
where ld.lld >nul 2>nul || ( echo [ERRO] ld.lld nao encontrado no PATH. & goto fail )

if not exist build\obj mkdir build\obj
del /q build\obj\*.o 2>nul

rem ---- Arquivos de sistema (copiados do sample SDL2 do toolchain) ------------
set SAMPLE=%TC%\samples\SDL2
if not exist sce_module\libc.prx       copy /y "%SAMPLE%\sce_module\libc.prx" sce_module\ >nul
if not exist sce_module\libSceFios2.prx copy /y "%SAMPLE%\sce_module\libSceFios2.prx" sce_module\ >nul
if not exist sce_sys\about\right.sprx   copy /y "%SAMPLE%\sce_sys\about\right.sprx" sce_sys\about\ >nul
for %%f in (sce_module\libc.prx sce_module\libSceFios2.prx sce_sys\about\right.sprx) do (
    if not exist %%f (
        echo [ERRO] Faltando %%f. Copie de %SAMPLE%
        goto fail
    )
)

rem ---- Compilar --------------------------------------------------------------
echo [1/5] Compilando...
for %%f in (src\*.c) do (
    clang --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -O2 -fno-math-errno -isysroot "%TC%" -isystem "%TC%\include" -c "%%f" -o "build\obj\%%~nf.o"
    if errorlevel 1 goto fail
)

set OBJS=
for %%f in (build\obj\*.o) do set OBJS=!OBJS! "%%f"

rem ---- Linkar e gerar eboot.bin ---------------------------------------------
echo [2/5] Linkando...
ld.lld -m elf_x86_64 -pie --script "%TC%\link.x" --eh-frame-hdr -o build\JSLauncher.elf !OBJS! "-L%TC%\lib" %LIBS% "%TC%\lib\crt1.o"
if errorlevel 1 goto fail

echo [3/5] Gerando eboot.bin...
"%BIN%\create-fself.exe" -in build\JSLauncher.elf --out build\JSLauncher.oelf --eboot eboot.bin --paid 0x3800000000000011
if errorlevel 1 goto fail

rem ---- param.sfo -------------------------------------------------------------
echo [4/5] Gerando param.sfo...
set SFO=sce_sys/param.sfo
"%BIN%\PkgTool.Core.exe" sfo_new %SFO%
"%BIN%\PkgTool.Core.exe" sfo_setentry %SFO% APP_TYPE --type Integer --maxsize 4 --value 1
"%BIN%\PkgTool.Core.exe" sfo_setentry %SFO% APP_VER --type Utf8 --maxsize 8 --value %PKG_VERSION%
"%BIN%\PkgTool.Core.exe" sfo_setentry %SFO% ATTRIBUTE --type Integer --maxsize 4 --value 0
"%BIN%\PkgTool.Core.exe" sfo_setentry %SFO% CATEGORY --type Utf8 --maxsize 4 --value gd
"%BIN%\PkgTool.Core.exe" sfo_setentry %SFO% CONTENT_ID --type Utf8 --maxsize 48 --value %PKG_CONTENT_ID%
"%BIN%\PkgTool.Core.exe" sfo_setentry %SFO% DOWNLOAD_DATA_SIZE --type Integer --maxsize 4 --value 0
"%BIN%\PkgTool.Core.exe" sfo_setentry %SFO% SYSTEM_VER --type Integer --maxsize 4 --value 0
"%BIN%\PkgTool.Core.exe" sfo_setentry %SFO% TITLE --type Utf8 --maxsize 128 --value "%PKG_TITLE%"
"%BIN%\PkgTool.Core.exe" sfo_setentry %SFO% TITLE_ID --type Utf8 --maxsize 12 --value %PKG_TITLE_ID%
"%BIN%\PkgTool.Core.exe" sfo_setentry %SFO% VERSION --type Utf8 --maxsize 8 --value %PKG_VERSION%
if errorlevel 1 goto fail

rem ---- Montar o .pkg ---------------------------------------------------------
echo [5/5] Montando o .pkg...
set FILES=eboot.bin sce_sys/about/right.sprx sce_sys/param.sfo sce_sys/icon0.png sce_sys/pic1.png assets/images/logo.png
for %%f in (sce_module\*.prx) do set FILES=!FILES! sce_module/%%~nxf
for %%f in (assets\fonts\*.ttf) do set FILES=!FILES! assets/fonts/%%~nxf

rem (o .gp4 fica na raiz porque os caminhos dentro dele sao relativos)
"%BIN%\create-gp4.exe" -out pkg.gp4 --content-id=%PKG_CONTENT_ID% --files "!FILES!"
if errorlevel 1 goto fail

"%BIN%\PkgTool.Core.exe" pkg_build pkg.gp4 .
if errorlevel 1 goto fail
move /y %PKG_CONTENT_ID%.pkg build\ >nul
move /y eboot.bin build\ >nul
move /y pkg.gp4 build\ >nul

echo.
echo Pronto! Pacote em build\%PKG_CONTENT_ID%.pkg
endlocal
exit /b 0

:fail
echo.
echo Build falhou.
endlocal
pause
exit /b 1
