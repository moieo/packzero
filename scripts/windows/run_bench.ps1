# Run bench_compare.exe N times and merge results into a median CSV.
# Usage: powershell -File run_bench.ps1 -Exe <bench_compare.exe> -OutDir <dir> [-Runs 5] [-PathPrepend <dir>]
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$OutDir,
    [int]$Runs = 5,
    [string]$PathPrepend = ""
)

if ($PathPrepend -ne "") {
    $env:PATH = "$PathPrepend;$env:PATH"
}

New-Item -ItemType Directory -Path $OutDir -Force | Out-Null
$rawDir = Join-Path $OutDir "runs"
New-Item -ItemType Directory -Path $rawDir -Force | Out-Null

for ($i = 1; $i -le $Runs; $i++) {
    $log = Join-Path $rawDir ("run_{0}.csv" -f $i)
    & $Exe > $log 2>&1
    Write-Output ("run {0}/{1} exit={2}" -f $i, $Runs, $LASTEXITCODE)
}

$data = @{}
$order = New-Object System.Collections.Generic.List[string]
foreach ($i in 1..$Runs) {
    $log = Join-Path $rawDir ("run_{0}.csv" -f $i)
    foreach ($line in (Get-Content -LiteralPath $log)) {
        $p = $line.Split(',')
        if ($p.Length -eq 5 -and $p[0] -ne "RESULT_HEADER") {
            $v = 0.0
            if ([double]::TryParse($p[2], [System.Globalization.NumberStyles]::Float, [System.Globalization.CultureInfo]::InvariantCulture, [ref]$v)) {
                $key = $p[0] + "|" + $p[1]
                if (-not $data.ContainsKey($key)) {
                    $data[$key] = New-Object System.Collections.Generic.List[double]
                    $order.Add($key)
                }
                $data[$key].Add($v)
            }
        }
    }
}

$median = {
    param($list)
    $a = @($list | Sort-Object)
    $n = $a.Count
    if ($n -eq 0) { return 0.0 }
    if ($n % 2 -eq 1) { return $a[($n - 1) / 2] }
    return ($a[$n / 2 - 1] + $a[$n / 2]) / 2.0
}

$outCsv = Join-Path $OutDir "bench_median.csv"
$lines = New-Object System.Collections.Generic.List[string]
$lines.Add("library,scenario,ns_per_op_median")
foreach ($key in $order) {
    $pair = $key.Split('|')
    $m = & $median $data[$key]
    $lines.Add(("{0},{1},{2}" -f $pair[0], $pair[1], $m.ToString("0.00", [System.Globalization.CultureInfo]::InvariantCulture)))
}
Set-Content -LiteralPath $outCsv -Value $lines -Encoding ASCII
Get-Content -LiteralPath $outCsv