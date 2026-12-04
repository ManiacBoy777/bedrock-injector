$ErrorActionPreference = 'Continue'
$env:GIT_TERMINAL_PROMPT = '0'
$b = 'C:\Users\rkm07\muse\bedrock-injector'
$log = "$b\publish.log"
$done = "$b\publish.done"
Remove-Item $log, $done -ErrorAction SilentlyContinue
function Log($m) { $m | Tee-Object -FilePath $log -Append }

try {
    Set-Location $b
    Log '=== cleanup PC-side scratch ==='
    foreach ($f in @('build_errors.ps1','check_build_output.ps1','find_styles.ps1','list_assets.ps1','swap_exe.ps1','style_search.txt','git_probe.ps1')) {
        if (Test-Path "$b\$f") { Remove-Item "$b\$f" -Force; Log "removed $f" }
    }
    Get-ChildItem "$b\assets\media-generation-*" -ErrorAction SilentlyContinue | ForEach-Object { Remove-Item $_.FullName -Force; Log "removed assets\$($_.Name)" }

    Log '=== github credential ==='
    $credOut = "protocol=https`nhost=github.com`n" | git credential fill 2>$null
    $token = $null
    foreach ($line in $credOut) { if ($line -like 'password=*') { $token = $line.Substring(9) } }
    if (-not $token) { Log 'NO TOKEN from git credential fill'; throw 'no credential' }
    Log 'token acquired (not logged)'
    $headers = @{ Authorization = "Bearer $token"; Accept = 'application/vnd.github+json'; 'X-GitHub-Api-Version' = '2022-11-28' }

    Log '=== create repo ==='
    $repoBody = @{ name = 'bedrock-injector'; description = 'A tiny, self-contained DLL injector for Minecraft Bedrock Edition, styled after the Bedrock Launcher.'; private = $false } | ConvertTo-Json
    try {
        $repo = Invoke-RestMethod -Method Post -Uri 'https://api.github.com/user/repos' -Headers $headers -ContentType 'application/json' -Body $repoBody
        Log "repo created: $($repo.html_url)"
    } catch {
        $code = $_.Exception.Response.StatusCode.value__
        Log "create repo returned $code (may already exist)"
    }

    Log '=== git init / commit / push ==='
    if (-not (Test-Path "$b\.git")) { git init | Out-Null }
    git add -A
    $status = git status --porcelain
    Log "staged entries: $(($status | Measure-Object).Count)"
    git commit -m 'Bedrock Injector 1.0 - initial release' | ForEach-Object { Log $_ }
    git branch -M main
    $remotes = git remote
    if ($remotes -contains 'origin') { git remote set-url origin https://github.com/ManiacBoy777/bedrock-injector.git }
    else { git remote add origin https://github.com/ManiacBoy777/bedrock-injector.git }
    git push -u origin main 2>&1 | ForEach-Object { Log $_ }
    Log "push exit: $LASTEXITCODE"

    Log '=== create release 1.0 ==='
    $notes = @"
First release of Bedrock Injector - a single, portable DLL injector for Minecraft Bedrock Edition, styled after the Bedrock Launcher.

**Download:** ``BedrockInjector.exe`` below (1,874,432 bytes, MD5 ``0FB71A4995B790DBC45E04DDE4F56AB4``). No installer, no dependencies - just run it.

- Pick a DLL, press Inject - the game is launched automatically if it isn't running
- Borderless launcher-style window with the Bedrock Launcher's own art, button textures and Minecraft Ten font
- Everything embedded in one exe (static CRT, Windows system DLLs only)
- Custom syringe-and-bedrock icon with transparent background
"@
    $relBody = @{ tag_name = '1.0'; name = 'Bedrock Injector 1.0'; body = $notes } | ConvertTo-Json
    $rel = $null
    try {
        $rel = Invoke-RestMethod -Method Post -Uri 'https://api.github.com/repos/ManiacBoy777/bedrock-injector/releases' -Headers $headers -ContentType 'application/json' -Body $relBody
        Log "release created: $($rel.html_url)"
    } catch {
        Log "create release failed: $($_.Exception.Message)"
    }
    if ($rel) {
        $uploadBase = ($rel.upload_url -replace '\{.*\}', '')
        $exe = "$b\BedrockInjector.exe"
        $asset = Invoke-RestMethod -Method Post -Uri "$uploadBase`?name=BedrockInjector.exe" -Headers $headers -ContentType 'application/octet-stream' -InFile $exe
        Log "asset uploaded: $($asset.name) ($($asset.size) bytes) state=$($asset.state)"
        Log "asset download: $($asset.browser_download_url)"
    }
    Log '=== ALL DONE ==='
} catch {
    Log "FATAL: $($_.Exception.Message)"
} finally {
    New-Item -ItemType File -Path $done -Force | Out-Null
}
