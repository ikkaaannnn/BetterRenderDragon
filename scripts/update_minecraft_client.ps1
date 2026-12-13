<#
.SYNOPSIS
    Script auto-update Minecraft Bedrock Edition (Client Windows 10/11) ke versi terbaru.
#>

Write-Host "[+] Memeriksa update untuk Minecraft Bedrock Client via Winget..." -ForegroundColor Cyan

if (Get-Command winget -ErrorAction SilentlyContinue) {
    winget upgrade --id Mojang.Minecraft -e --accept-source-agreements --accept-package-agreements
} else {
    Write-Host "[!] Winget tidak ditemukan. Silakan update melalui Microsoft Store." -ForegroundColor Yellow
}
