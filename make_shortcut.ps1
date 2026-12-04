$desktop = [Environment]::GetFolderPath('Desktop')
$ws = New-Object -ComObject WScript.Shell
$path = Join-Path $desktop 'Bedrock Injector.lnk'
$lnk = $ws.CreateShortcut($path)
$lnk.TargetPath = 'C:\Users\rkm07\muse\bedrock-injector\BedrockInjector.exe'
$lnk.WorkingDirectory = 'C:\Users\rkm07\muse\bedrock-injector'
$lnk.Description = 'Bedrock Injector - standalone client DLL injector'
$lnk.Save()
if (Test-Path $path) { "shortcut created: $path" } else { "SHORTCUT FAILED" }
