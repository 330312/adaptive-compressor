param([string]$InputFile = 'reports/memory.in', [string]$Method = 'auto')
$ErrorActionPreference = 'Stop'
Push-Location (Split-Path -Parent $PSScriptRoot)
try {
    if (-not (Test-Path -LiteralPath $InputFile)) {
        & node tools/generate.mjs $InputFile 100000 17 10 mixed
        if ($LASTEXITCODE -ne 0) { throw 'generation failed' }
    }
    $solverPath = (Resolve-Path -LiteralPath 'build/solver.exe').Path
    $inputPath = (Resolve-Path -LiteralPath $InputFile).Path
    $outPath = Join-Path (Get-Location) 'reports/memory.out'
    $errPath = Join-Path (Get-Location) 'reports/memory.stderr'
    $watch = [Diagnostics.Stopwatch]::StartNew()
    $proc = Start-Process -FilePath $solverPath -ArgumentList @('--method', $Method, '--ms', '1000') -RedirectStandardInput $inputPath -RedirectStandardOutput $outPath -RedirectStandardError $errPath -WindowStyle Hidden -PassThru
    $peak = 0L
    while (-not $proc.HasExited) {
        $proc.Refresh()
        $peak = [Math]::Max($peak, $proc.PeakWorkingSet64)
        Start-Sleep -Milliseconds 10
    }
    $proc.WaitForExit()
    $watch.Stop()
    if ($proc.ExitCode -ne 0) { throw (Get-Content -LiteralPath $errPath -Raw) }
    & node tools/validate.mjs $InputFile $outPath
    if ($LASTEXITCODE -ne 0) { throw 'independent validation failed' }
    $result = [ordered]@{method=$Method;input=$InputFile;elapsedMs=$watch.Elapsed.TotalMilliseconds;peakWorkingSetBytes=$peak;note='Windows PeakWorkingSet64 sampled from solver process; not Linux RSS'}
    $result | ConvertTo-Json | Set-Content -LiteralPath 'reports/memory.json' -Encoding UTF8
    $result
} finally { Pop-Location }
