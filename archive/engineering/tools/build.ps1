$ErrorActionPreference = 'Stop'
Push-Location (Split-Path -Parent $PSScriptRoot)
try {
    New-Item -ItemType Directory -Path build -Force | Out-Null
    $sources = @('src/model.cpp', 'src/io.cpp', 'src/exact.cpp', 'src/heuristic.cpp')
    & g++ -std=c++17 -O2 -Wall -Wextra -Wconversion -I include @sources src/main.cpp -o build/solver.exe
    if ($LASTEXITCODE -ne 0) { throw 'solver build failed' }
    & g++ -std=c++17 -O2 -Wall -Wextra -Wconversion -I include @sources tests/unit.cpp -o build/unit_tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'unit build failed' }
    & ./build/unit_tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'unit tests failed' }
} finally { Pop-Location }
