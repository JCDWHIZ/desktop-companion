param(
    [Parameter(Mandatory = $true)]
    [int]$ProcessId,

    [ValidateRange(5, 300)]
    [int]$DurationSeconds = 20,

    [ValidateRange(100, 5000)]
    [int]$SampleIntervalMilliseconds = 1000,

    [ValidateSet("idle", "wave", "sleep", "unspecified")]
    [string]$Scenario = "unspecified",

    [ValidateSet("twoDimensional", "threeDimensional", "placeholder", "unspecified")]
    [string]$Renderer = "unspecified",

    [string]$OutputPath = ""
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

$process = Get-Process -Id $ProcessId -ErrorAction Stop
$logicalProcessors = [Environment]::ProcessorCount
$startingCpuSeconds = $process.CPU
$samples = @()
$stopwatch = [System.Diagnostics.Stopwatch]::StartNew()

while ($stopwatch.Elapsed.TotalSeconds -lt $DurationSeconds) {
    Start-Sleep -Milliseconds $SampleIntervalMilliseconds
    $process = Get-Process -Id $ProcessId -ErrorAction Stop
    $samples += [pscustomobject]@{
        WorkingSetBytes = $process.WorkingSet64
        PrivateMemoryBytes = $process.PrivateMemorySize64
    }
}

$stopwatch.Stop()
$process = Get-Process -Id $ProcessId -ErrorAction Stop
$elapsedSeconds = $stopwatch.Elapsed.TotalSeconds
$cpuPercent = (($process.CPU - $startingCpuSeconds) / $elapsedSeconds / $logicalProcessors) * 100

$result = [ordered]@{
    processId = $ProcessId
    processName = $process.ProcessName
    scenario = $Scenario
    renderer = $Renderer
    sampleDurationSeconds = [math]::Round($elapsedSeconds, 3)
    sampleIntervalMilliseconds = $SampleIntervalMilliseconds
    logicalProcessors = $logicalProcessors
    averageCpuPercent = [math]::Round($cpuPercent, 3)
    averageWorkingSetMB = [math]::Round((($samples | Measure-Object WorkingSetBytes -Average).Average / 1MB), 2)
    peakWorkingSetMB = [math]::Round((($samples | Measure-Object WorkingSetBytes -Maximum).Maximum / 1MB), 2)
    averagePrivateMemoryMB = [math]::Round((($samples | Measure-Object PrivateMemoryBytes -Average).Average / 1MB), 2)
    sampledAtUtc = [DateTime]::UtcNow.ToString("o")
}

$json = $result | ConvertTo-Json
if ($OutputPath) {
    $outputDirectory = Split-Path -Parent $OutputPath
    if ($outputDirectory) {
        New-Item -ItemType Directory -Path $outputDirectory -Force | Out-Null
    }
    Set-Content -LiteralPath $OutputPath -Value $json -Encoding utf8
}

$json
