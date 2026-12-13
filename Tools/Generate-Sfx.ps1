<#
.SYNOPSIS
  Bulk-generates Devour sound effects from sfx_manifest.json with the ElevenLabs Sound Effects API.

.DESCRIPTION
  Reads the manifest, calls the text-to-sound-effects endpoint once per file, and saves the results.
  Files that already exist are skipped, so you can re-run after a failure. Your API key is read from
  the ELEVENLABS_API_KEY environment variable and is never written to disk by this script.

.EXAMPLE
  $env:ELEVENLABS_API_KEY = "your-key"
  .\Generate-Sfx.ps1 -DryRun                       # list what would be generated and how many files
  .\Generate-Sfx.ps1 -Priority P1                  # only P1 files
  .\Generate-Sfx.ps1 -Only "Boss"                  # only names containing "Boss"
  .\Generate-Sfx.ps1 -Priority P2 -Force           # regenerate everything up to P2, overwriting
#>
[CmdletBinding()]
param(
    [string]$Manifest = "",
    [string]$OutDir   = "",
    [ValidateSet("P1", "P2", "P3")][string]$Priority = "P3",   # generate this priority and anything more important
    [string]$Only = "",                                         # substring filter on the file name
    [string]$Format = "mp3_44100_128",                          # an ElevenLabs output_format value
    [string]$ModelId = "eleven_text_to_sound_v2",
    [double]$PromptInfluence = 0.5,                             # 0 to 1, higher follows the prompt more literally
    [int]$DelayMs = 400,                                        # pause between calls to stay under rate limits
    [switch]$DryRun,
    [switch]$Force
)

$ErrorActionPreference = "Stop"
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
if (-not $Manifest) { $Manifest = Join-Path $here "sfx_manifest.json" }
if (-not $OutDir)   { $OutDir   = Join-Path $here "sfx_out" }

if (-not (Test-Path $Manifest)) { throw "Manifest not found: $Manifest" }
$key = $env:ELEVENLABS_API_KEY
if (-not $DryRun -and [string]::IsNullOrWhiteSpace($key)) {
    throw "Set your key first:  `$env:ELEVENLABS_API_KEY = 'your-key'"
}

$extension = if ($Format -like "mp3*") { "mp3" } elseif ($Format -like "pcm*") { "pcm" } elseif ($Format -like "ulaw*") { "ulaw" } else { "bin" }
$rank = @{ "P1" = 1; "P2" = 2; "P3" = 3 }
$entries = Get-Content $Manifest -Raw -Encoding UTF8 | ConvertFrom-Json

# expand each entry into one job per variation
$jobs = @()
foreach ($e in $entries) {
    if ($rank[$e.pri] -gt $rank[$Priority]) { continue }
    if ($Only -and $e.name -notlike "*$Only*") { continue }
    $count = [int]$e.count
    for ($i = 1; $i -le $count; $i++) {
        $fileName = if ($count -gt 1) { "{0}_{1:00}.{2}" -f $e.name, $i, $extension } else { "{0}.{1}" -f $e.name, $extension }
        $jobs += [pscustomobject]@{
            File     = $fileName
            # a list of prompts is shared out across the variations in order
            Prompt   = @($e.prompt)[($i - 1) % @($e.prompt).Count]
            Duration = $e.duration
            Loop     = [bool]$e.loop
            Variant  = $i
        }
    }
}

Write-Host ("{0} files selected (priority up to {1}{2})." -f $jobs.Count, $Priority, $(if ($Only) { ", filter '$Only'" } else { "" }))
if ($DryRun) {
    $jobs | ForEach-Object { Write-Host ("  {0}  {1}s  loop={2}" -f $_.File.PadRight(32), $_.Duration, $_.Loop) }
    Write-Host "Dry run only, nothing was generated. Each file costs credits on your plan, so check your balance first."
    return
}

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$headers = @{ "xi-api-key" = $key; "Content-Type" = "application/json" }
$uri = "https://api.elevenlabs.io/v1/sound-generation?output_format=$Format"

$made = 0; $skipped = 0; $failed = @()
foreach ($job in $jobs) {
    $path = Join-Path $OutDir $job.File
    # skip when the sound exists in ANY format, so a hand-picked foley .wav is never replaced by a generated .mp3
    $baseName = [IO.Path]::GetFileNameWithoutExtension($job.File)
    $existing = Get-ChildItem -Path $OutDir -Filter "$baseName.*" -File -ErrorAction SilentlyContinue
    if ($existing -and -not $Force) { $skipped++; continue }

    $body = @{
        text             = $job.Prompt
        model_id         = $ModelId
        prompt_influence = $PromptInfluence
    }
    if ($job.Duration) { $body.duration_seconds = [double]$job.Duration }
    if ($job.Loop)     { $body.loop = $true }
    $json = $body | ConvertTo-Json -Compress

    # a variation of the same prompt comes out different on its own; a retry handles rate limits
    $attempt = 0; $ok = $false
    while (-not $ok -and $attempt -lt 4) {
        $attempt++
        try {
            Invoke-WebRequest -Uri $uri -Method Post -Headers $headers -Body ([Text.Encoding]::UTF8.GetBytes($json)) -OutFile $path -UseBasicParsing | Out-Null
            $ok = $true
        } catch {
            $status = 0
            if ($_.Exception.Response) { $status = [int]$_.Exception.Response.StatusCode }
            if (Test-Path $path) { Remove-Item $path -Force -ErrorAction SilentlyContinue }
            if ($status -eq 429 -or $status -ge 500) {
                $wait = 2 * $attempt * $attempt
                Write-Warning ("{0}: HTTP {1}, retrying in {2}s" -f $job.File, $status, $wait)
                Start-Sleep -Seconds $wait
            } else {
                Write-Warning ("{0}: failed (HTTP {1}) {2}" -f $job.File, $status, $_.Exception.Message)
                # the response body says why, e.g. bad key, missing permission or no credits
                if ($_.ErrorDetails.Message) { Write-Warning $_.ErrorDetails.Message }
                break
            }
        }
    }

    if ($ok) { $made++; Write-Host ("  ok  {0}" -f $job.File) } else { $failed += $job.File }
    Start-Sleep -Milliseconds $DelayMs
}

Write-Host ""
Write-Host ("Done. {0} generated, {1} skipped (already there), {2} failed." -f $made, $skipped, $failed.Count)
if ($failed.Count -gt 0) {
    Write-Host "Failed files (re-run to retry them; a rejected prompt may need rewording in the manifest):"
    $failed | ForEach-Object { Write-Host "  $_" }
}
Write-Host "Output: $OutDir"
Write-Host "Next: listen to everything, keep the best take of each, and convert to 48 kHz WAV, for example:"
Write-Host "  ffmpeg -i in.mp3 -ar 48000 out.wav"
