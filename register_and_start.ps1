$b = 'C:\Users\rkm07\muse\bedrock-injector'
$action = New-ScheduledTaskAction -Execute 'pwsh.exe' -Argument "-NoProfile -ExecutionPolicy Bypass -File `"$b\build_injector.ps1`""
$principal = New-ScheduledTaskPrincipal -UserId 'rkm07' -LogonType Interactive -RunLevel Highest
Register-ScheduledTask -TaskName 'MuseBuildBedrockInjector' -Action $action -Principal $principal -Force | Out-Null
Remove-Item "$b\build_injector.log" -ErrorAction SilentlyContinue
Remove-Item "$b\build_injector.done" -ErrorAction SilentlyContinue
Start-ScheduledTask -TaskName 'MuseBuildBedrockInjector'
Write-Output 'bedrock injector build task registered + started'
