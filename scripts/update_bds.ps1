<#
.SYNOPSIS
    Script auto-update Minecraft Bedrock Dedicated Server (BDS) ke versi terbaru.
#>

param (
    [string]$ServerDir = ".\bedrock-server"
)

$downloadPageUrl = "https://www.minecraft.net/en-us/download/server/bedrock"

Write-Host "[+] Memeriksa versi terbaru Minecraft Bedrock Server..." -ForegroundColor Cyan

try {
    $headers = @{
        "User-Agent" = "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36"
    }
    $pageContent = Invoke-WebRequest -Uri $downloadPageUrl -Headers $headers -UseBasicParsing

    # Match Windows Bedrock Server zip link
    if ($pageContent.Content -match '(https://[^"]+bin-win/bedrock-server-[^"]+\.zip)') {
        $downloadUrl = $matches[1]
        $fileName = [System.IO.Path]::GetFileName($downloadUrl)
        Write-Host "[+] Link download ditemukan: $downloadUrl" -ForegroundColor Green
    } else {
        Write-Error "[-] Gagal menemukan link download BDS Windows dari halaman Mojang."
        exit 1
    }

    $tempZip = Join-Path $env:TEMP $fileName
    Write-Host "[+] Mengunduh $fileName..." -ForegroundColor Yellow
    Invoke-WebRequest -Uri $downloadUrl -OutFile $tempZip -Headers $headers

    if (-not (Test-Path $ServerDir)) {
        New-Item -ItemType Directory -Path $ServerDir | Out-Null
    }

    # Backup konfigurasi & dunia penting jika server sudah ada
    $backupDir = "$ServerDir\_backup_$(Get-Date -Format 'yyyyMMdd_HHmmss')"
    $importantFiles = @("server.properties", "allowlist.json", "permissions.json", "worlds")

    $hasBackup = $false
    foreach ($item in $importantFiles) {
        $itemPath = Join-Path $ServerDir $item
        if (Test-Path $itemPath) {
            if (-not $hasBackup) {
                New-Item -ItemType Directory -Path $backupDir | Out-Null
                $hasBackup = $true
            }
            Copy-Item -Path $itemPath -Destination $backupDir -Recurse -Force
            Write-Host "[+] Backup disimpan: $item -> $backupDir" -ForegroundColor Gray
        }
    }

    # Extract ZIP (overwrite binaries, update server)
    Write-Host "[+] Mengekstrak update BDS..." -ForegroundColor Yellow
    Expand-Archive -Path $tempZip -DestinationPath $ServerDir -Force

    # Restore data penting jika ter-overwrite
    if ($hasBackup) {
        foreach ($item in $importantFiles) {
            $backupItem = Join-Path $backupDir $item
            if (Test-Path $backupItem) {
                Copy-Item -Path $backupItem -Destination $ServerDir -Recurse -Force
            }
        }
        Write-Host "[+] Konfigurasi & Worlds berhasil dipulihkan dari backup." -ForegroundColor Green
    }

    Remove-Item $tempZip -Force
    Write-Host "[v] Minecraft Bedrock Server berhasil diupdate ke versi terbaru!" -ForegroundColor Green
}
catch {
    Write-Error "[-] Gagal melakukan update BDS: $_"
}
