<#
.SYNOPSIS
    Quick-start entry point for Desktop Companion.
#>
[CmdletBinding()]
param(
    [ValidateSet("windows-debug", "windows-release", "msys2-ucrt64-3d")]
    [string]$Preset,

    [switch]$Release,

    [string]$QtRoot = "",

    [switch]$Reconfigure,

    [switch]$BuildOnly,

    [switch]$SkipTests,

    [string[]]$ApplicationArguments = @()
)

$scriptPath = Join-Path $PSScriptRoot "scripts\start-project.ps1"
& $scriptPath @PSBoundParameters
