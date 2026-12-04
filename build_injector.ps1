$b = 'C:\Users\rkm07\muse\bedrock-injector'
$log = "$b\build_injector.log"
"build started $(Get-Date -Format o)" | Set-Content $log
Set-Location $b
Remove-Item (Join-Path $b 'build\Release\BedrockInjector.exe') -ErrorAction SilentlyContinue
cmake -B build -G "Visual Studio 17 2022" -A x64 *>> $log
"configure exit: $LASTEXITCODE" | Add-Content $log
if ($LASTEXITCODE -eq 0) {
  cmake --build build --config Release *>> $log
  "build exit: $LASTEXITCODE" | Add-Content $log
}
$built = Join-Path $b 'build\Release\BedrockInjector.exe'
if (Test-Path $built) {
  $target = Join-Path $b 'BedrockInjector.exe'
  Copy-Item $built $target -Force -ErrorAction SilentlyContinue
  $builtHash = (Get-FileHash $built -Algorithm MD5).Hash
  $targetHash = if (Test-Path $target) { (Get-FileHash $target -Algorithm MD5).Hash } else { '' }
  if ($targetHash -ne $builtHash) {
    # The target is probably a still-running older build (Windows
    # locks a running exe against overwrite, but not rename): move
    # it aside and copy the fresh build into place.
    $old = Join-Path $b 'BedrockInjector.exe.old'
    Remove-Item $old -ErrorAction SilentlyContinue
    Rename-Item $target 'BedrockInjector.exe.old' -ErrorAction SilentlyContinue
    Copy-Item $built $target -Force -ErrorAction SilentlyContinue
    $targetHash = if (Test-Path $target) { (Get-FileHash $target -Algorithm MD5).Hash } else { '' }
    "swap: renamed locked exe aside; root now matches build: $($targetHash -eq $builtHash)" | Add-Content $log
  }
  $exe = Get-Item (Join-Path $b 'BedrockInjector.exe')
  "EXE: $($exe.FullName) $($exe.Length) bytes" | Add-Content $log
  $dumpbin = Get-ChildItem 'C:\Program Files\Microsoft Visual Studio\2022\*\VC\Tools\MSVC\*\bin\Hostx64\x64\dumpbin.exe' -ErrorAction SilentlyContinue | Select-Object -First 1
  if ($dumpbin) {
    '--- dumpbin /dependents ---' | Add-Content $log
    & $dumpbin.FullName /dependents $exe.FullName *>> $log
  }
}
'DONE' | Set-Content "$b\build_injector.done"
