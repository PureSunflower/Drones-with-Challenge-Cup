$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    New-Item -ItemType Directory -Force build | Out-Null
    & gcc -save-temps=obj -std=c11 -Wall -Wextra -Wconversion -Werror -pedantic -Iinclude src/frame.c src/bench_node.c tests/test_bench.c -o build/test_bench.exe
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    & ./build/test_bench.exe
    exit $LASTEXITCODE
} finally {
    Pop-Location
}
