$b = 'C:\Users\rkm07\muse\bedrock-injector'
New-Item -ItemType Directory -Path "$b\ref" -Force | Out-Null
$action = New-ScheduledTaskAction -Execute 'pwsh.exe' -Argument "-NoProfile -ExecutionPolicy Bypass -File `"$b\git_publish.ps1`""
$principal = New-ScheduledTaskPrincipal -UserId 'rkm07' -LogonType Interactive -RunLevel Highest
Register-ScheduledTask -TaskName 'MuseGitPublishInjector' -Action $action -Principal $principal -Force | Out-Null
Write-Output 'task-registered; ref dir created'
