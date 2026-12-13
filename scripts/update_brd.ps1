<#
.SYNOPSIS
    Script auto-update BetterRenderDragon DLL ke versi terbaru dari GitHub Release.
#>

$repoOwner = "QYCottage"
$repoName  = "BetterRenderDragon"
$apiUrl    = "https://api.github.com/repos/$repoOwner/$repoName/releases/latest"
$outputDll = Join-Path $PSScriptRoot "..\BetterRenderDragon.dll"

Write-Host "[+] Memeriksa versi terbaru BetterRenderDragon dari GitHub..." -ForegroundColor Cyan

try {
    $headers = @{ "User-Agent" = "PowerShell-AutoUpdate-Script" }
    $release = Invoke-RestMethod -Uri $apiUrl -Headers $headers -Method Get

    $latestTag = $release.tag_name
    Write-Host "[+] Versi terbaru ditemukan: $latestTag" -ForegroundColor Green

    # Cari asset BetterRenderDragon.dll
    $asset = $release.assets | Where-Object { $_.name -like "*.dll" } | Select-Object -First 1

    if (-not $asset) {
        Write-Error "[-] File DLL tidak ditemukan di release terbaru GitHub."
        exit 1
    }

    $downloadUrl = $asset.browser_download_url
    Write-Host "[+] Mengunduh $($asset.name) dari $downloadUrl..." -ForegroundColor Yellow

    Invoke-WebRequest -Uri $downloadUrl -OutFile $outputDll

    Write-Host "[v] BetterRenderDragon berhasil diupdate ke versi $latestTag!" -ForegroundColor Green
    Write-Host "[v] File disimpan di: $outputDll" -ForegroundColor Green
}
catch {
    Write-Error "[-] Gagal melakukan update: $_"
}
