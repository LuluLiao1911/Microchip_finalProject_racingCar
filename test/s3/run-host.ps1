param(
    [string]$Compiler = $(if ($env:CC) { $env:CC } else { 'gcc' })
)

$ErrorActionPreference = 'Stop'
$gcc = Get-Command -Name $Compiler -CommandType Application -ErrorAction SilentlyContinue |
    Select-Object -First 1
if (-not $gcc) {
    throw "C compiler '$Compiler' not found. Add MSYS2 UCRT64 gcc to PATH or pass -Compiler. See test/s3/README.md."
}

$configurations = @(
    @{ Label = 'Car 1 / UART';              Defines = @('-DNODE_ID=1', '-DUART_STUB=1') }
    @{ Label = 'Car 2 / UART / FREE_DRIVE'; Defines = @('-DNODE_ID=2', '-DUART_STUB=1', '-DFREE_DRIVE=1') }
    @{ Label = 'Car 1 / nRF';               Defines = @('-DNODE_ID=1') }
    @{ Label = 'Car 2 / nRF';               Defines = @('-DNODE_ID=2') }
)

$buildDir = Join-Path ([IO.Path]::GetTempPath()) ('pic-kart-s3-' + [Guid]::NewGuid().ToString('N'))
$binary = Join-Path $buildDir 'test_car.exe'
$repoRoot = Join-Path $PSScriptRoot '..\..'
New-Item -ItemType Directory -Path $buildDir | Out-Null
Push-Location -LiteralPath $repoRoot
try {
    foreach ($config in $configurations) {
        Write-Host "== $($config.Label) =="
        $compilerArgs = @('-std=c99', '-Wall', '-Wextra', '-Werror', '-pedantic', '-Itest/s3/host') +
            $config.Defines +
            @('test/s3/host/test_car.c', 'car/drive.c', 'car/battery.c', 'car/fx.c', '-o', $binary)

        & $gcc.Source @compilerArgs
        if ($LASTEXITCODE -ne 0) {
            throw "Compilation failed for $($config.Label) (exit $LASTEXITCODE)."
        }

        & $binary
        if ($LASTEXITCODE -ne 0) {
            throw "Host tests failed for $($config.Label) (exit $LASTEXITCODE)."
        }
    }
} finally {
    Pop-Location
    Remove-Item -LiteralPath $buildDir -Recurse -Force
}
