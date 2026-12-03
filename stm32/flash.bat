@echo off
chcp 65001 >nul
echo ============================================
echo  yehuo 固件烧录（ST-Link）
echo ============================================

set "CLI=C:\Users\14153\AppData\Local\STM32Cube\bundles\programmer\2.23.0\bin\STM32_Programmer_CLI.exe"
set "ELF=%~dp0build\Debug\yehuo.elf"

if not exist "%ELF%" (
    echo [错误] 找不到 %ELF%
    echo 请先在 VSCode 里执行 Build 任务。
    pause
    exit /b 1
)

echo 正在烧录: %ELF%
echo.
"%CLI%" -c port=SWD freq=4000 -w "%ELF%" -v -rst

if errorlevel 1 (
    echo.
    echo [失败] 烧录出错。请检查：
    echo   1. 板子是否已上电（电源指示灯亮）
    echo   2. ST-Link 的 SWDIO / SWCLK / GND / 3.3V 是否接到板子 SWD 排针且没接反
    echo   3. 板子上是否有别的程序把 SWD 引脚占用了（可按住复位再执行，松开复位）
) else (
    echo.
    echo [成功] 烧录完成并已复位运行。
)
pause
