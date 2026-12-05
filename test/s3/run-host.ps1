# Windows 桌面測試入口。-Compiler 可傳編譯器路徑，預設優先讀取環境變數 CC。
param(
    [string]$Compiler = $(if ($env:CC) { $env:CC } else { 'gcc' })
)

$ErrorActionPreference = 'Stop'
# Get-Command 尋找可執行的編譯器，失敗就提示安裝路徑或 -Compiler 用法。
$gcc = Get-Command -Name $Compiler -CommandType Application -ErrorAction SilentlyContinue |
    Select-Object -First 1
if (-not $gcc) {
    throw "C compiler '$Compiler' not found. Add MSYS2 UCRT64 gcc to PATH or pass -Compiler. See test/s3/README.md."
}

# 每組的 Defines 會成為 GCC 的 -D 巨集。Label 顯示在終端機及錯誤訊息。
$configurations = @(
    @{ Label = 'Car 1 / nRF';                  Defines = @('-DNODE_ID=1') }
    @{ Label = 'Car 2 / nRF';                  Defines = @('-DNODE_ID=2') }
    @{ Label = 'Car 1 / drive only';           Defines = @('-DNODE_ID=1', '-DS3_DRIVE_ONLY=1') }
    @{ Label = 'Car 2 / drive only / free';    Defines = @('-DNODE_ID=2', '-DS3_DRIVE_ONLY=1', '-DFREE_DRIVE=1') }
)

# 每次使用獨立暫存目錄。以腳本所在位置反推 repo 根目錄，讓相對路徑可用。
$buildDir = Join-Path ([IO.Path]::GetTempPath()) ('pic-kart-s3-' + [Guid]::NewGuid().ToString('N'))
$binary = Join-Path $buildDir 'test_car.exe'
$repoRoot = Join-Path $PSScriptRoot '..\..'
New-Item -ItemType Directory -Path $buildDir | Out-Null
Push-Location -LiteralPath $repoRoot
try {
    foreach ($config in $configurations) {
        Write-Host "== $($config.Label) =="
        # 用 C99 編譯，將警告視為錯誤。桌面測試的暫存器宣告從 -I 路徑讀入。
        $compilerArgs = @('-std=c99', '-Wall', '-Wextra', '-Werror', '-pedantic', '-Itest/s3/host') +
            $config.Defines +
            @('test/s3/host/test_car.c', 'car/drive.c', 'car/battery.c', 'car/fx.c', '-o', $binary)

        & $gcc.Source @compilerArgs  # 以獨立的命令引數呼叫 GCC
        if ($LASTEXITCODE -ne 0) {
            throw "Compilation failed for $($config.Label) (exit $LASTEXITCODE)."
        }

        & $binary  # 編譯成功後執行測試，回傳非零代表該組出錯
        if ($LASTEXITCODE -ne 0) {
            throw "Host tests failed for $($config.Label) (exit $LASTEXITCODE)."
        }
    }
} finally {
    # 不論成功或失敗都返回原目錄，清除本次的編譯產物。
    Pop-Location
    Remove-Item -LiteralPath $buildDir -Recurse -Force
}
