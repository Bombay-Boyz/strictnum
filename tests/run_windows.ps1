$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$build = Join-Path $env:TEMP ("strictnum-win-" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $build | Out-Null
try {
  Push-Location $root
  & cl.exe /nologo /std:c11 /W4 /WX /I. tests\test_strictnum.c "/Fe:$build\strictnum.exe"
  if ($LASTEXITCODE -ne 0) { throw 'MSVC strict suite compilation failed' }
  & "$build\strictnum.exe"
  if ($LASTEXITCODE -ne 0) { throw 'MSVC strict suite failed' }

  & cl.exe /nologo /std:c11 /W4 /WX /I. tests\test_portable.c "/Fe:$build\portable-c.exe"
  if ($LASTEXITCODE -ne 0) { throw 'MSVC portable C suite compilation failed' }
  & "$build\portable-c.exe"
  if ($LASTEXITCODE -ne 0) { throw 'MSVC portable C suite failed' }

  & cl.exe /nologo /std:c11 /W4 /WX /I. tests\test_header_namespace.c "/Fe:$build\namespace.exe"
  if ($LASTEXITCODE -ne 0) { throw 'MSVC namespace-hygiene compilation failed' }
  & "$build\namespace.exe"
  if ($LASTEXITCODE -ne 0) { throw 'MSVC namespace-hygiene test failed' }

  & cl.exe /nologo /std:c11 /W4 /WX /I. tests\multi_tu\first.c tests\multi_tu\second.c tests\multi_tu\main.c "/Fe:$build\multi-tu.exe"
  if ($LASTEXITCODE -ne 0) { throw 'MSVC multi-translation-unit compilation failed' }
  & "$build\multi-tu.exe"
  if ($LASTEXITCODE -ne 0) { throw 'MSVC multi-translation-unit test failed' }

  & cl.exe /nologo /std:c11 /W4 /WX /I. examples\port.c "/Fe:$build\port.exe"
  if ($LASTEXITCODE -ne 0) { throw 'MSVC port example compilation failed' }
  $portOutput = & "$build\port.exe" 8080
  if ($LASTEXITCODE -ne 0 -or $portOutput -notmatch 'port = 8080') { throw 'MSVC port example failed' }
  # Capture the expected failure through .NET rather than PowerShell's native
  # stderr stream, which can become a terminating NativeCommandError when
  # ErrorActionPreference is Stop.
  $portProcess = New-Object System.Diagnostics.Process
  $portProcess.StartInfo = New-Object System.Diagnostics.ProcessStartInfo
  $portProcess.StartInfo.FileName = Join-Path $build 'port.exe'
  $portProcess.StartInfo.Arguments = '0'
  $portProcess.StartInfo.UseShellExecute = $false
  $portProcess.StartInfo.RedirectStandardError = $true
  if (-not $portProcess.Start()) { throw 'Could not start MSVC port example negative test' }
  $portError = $portProcess.StandardError.ReadToEnd()
  $portProcess.WaitForExit()
  $portExitCode = $portProcess.ExitCode
  $portProcess.Dispose()
  if ($portExitCode -eq 0) { throw 'MSVC port example accepted port zero' }
  if ($portError -notmatch 'invalid port "0": number out of range') {
    throw 'MSVC port example did not emit the expected port-zero diagnostic'
  }

  # Extended API (bounded parsing, platform types, flags, scans, overloads).
  # /wd4127: the test branches on compile-time constants on purpose.
  & cl.exe /nologo /std:c11 /W4 /WX /wd4127 /I. tests\test_extended.c "/Fe:$build\extended-c.exe"
  if ($LASTEXITCODE -ne 0) { throw 'MSVC extended C suite compilation failed' }
  & "$build\extended-c.exe"
  if ($LASTEXITCODE -ne 0) { throw 'MSVC extended C suite failed' }
  & cl.exe /nologo /std:c++17 /TP /W4 /WX /wd4127 /I. tests\test_extended.c "/Fe:$build\extended-cpp.exe"
  if ($LASTEXITCODE -ne 0) { throw 'MSVC extended C++ suite compilation failed' }
  & "$build\extended-cpp.exe"
  if ($LASTEXITCODE -ne 0) { throw 'MSVC extended C++ suite failed' }

  foreach ($standard in @('c++14', 'c++17', 'c++20')) {
    $exe = Join-Path $build ("portable-" + $standard + '.exe')
    & cl.exe /nologo "/std:$standard" /TP /W4 /WX /I. tests\test_portable.c "/Fe:$exe"
    if ($LASTEXITCODE -ne 0) { throw "MSVC $standard portable C++ compilation failed" }
    & $exe
    if ($LASTEXITCODE -ne 0) { throw "MSVC $standard portable C++ suite failed" }
  }
  # Language-neutral semantic vectors through every public entry point.
  & cl.exe /nologo /std:c11 /W4 /WX /wd4127 /D_CRT_SECURE_NO_WARNINGS /I. tests\test_vectors.c "/Fe:$build\vectors.exe"
  if ($LASTEXITCODE -ne 0) { throw 'MSVC vectors compilation failed' }
  & "$build\vectors.exe" (Join-Path $root 'tests\vectors\strictnum-vectors-v1.csv')
  if ($LASTEXITCODE -ne 0) { throw 'MSVC vectors failed' }

  # Install, relocation and consumption of the CMake package (NMake generator
  # so the active vcvars architecture is used). pkg-config is not required
  # on Windows runners, so only the CMake package is checked here.
  if (Get-Command cmake.exe -ErrorAction SilentlyContinue) {
    $prefix = Join-Path $build 'prefix one\inst'
    & cmake.exe -S $root -B (Join-Path $build 'inst-b') -G 'NMake Makefiles' "-DCMAKE_INSTALL_PREFIX=$prefix" -DSTRICTNUM_BUILD_TESTS=OFF | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'CMake install-tree configure failed' }
    & cmake.exe --build (Join-Path $build 'inst-b') | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'CMake install-tree build failed' }
    & cmake.exe --install (Join-Path $build 'inst-b') | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'CMake install failed' }
    foreach ($rel in @('include\strictnum\strictnum.h', 'share\cmake\strictnum\strictnumConfig.cmake', 'share\pkgconfig\strictnum.pc')) {
      if (-not (Test-Path (Join-Path $prefix $rel))) { throw "installed tree is missing $rel" }
    }
    # Relocate: move the prefix, then require that nothing in it names a
    # build-machine path and that a consumer still finds it.
    $moved = Join-Path $build 'moved prefix\relocated'
    New-Item -ItemType Directory -Path (Split-Path $moved) | Out-Null
    Move-Item $prefix $moved
    foreach ($bad in @($root, (Join-Path $build 'inst-b'), $prefix)) {
      $hit = Get-ChildItem -Recurse -File $moved | Select-String -SimpleMatch -Pattern $bad
      if ($hit) { throw "installed files leak the path $bad" }
    }
    $consumerSrc = Join-Path $build 'consumer-src'
    Copy-Item -Recurse (Join-Path $root 'tests\cmake_consumer') $consumerSrc
    & cmake.exe -S $consumerSrc -B (Join-Path $build 'consumer') -G 'NMake Makefiles' -DSTRICTNUM_CONSUMER_MODE=package "-DCMAKE_PREFIX_PATH=$moved" | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'find_package consumer configure failed after relocation' }
    & cmake.exe --build (Join-Path $build 'consumer') | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'find_package consumer build failed after relocation' }
    Push-Location (Join-Path $build 'consumer')
    & ctest.exe --output-on-failure
    $ctestExit = $LASTEXITCODE
    Pop-Location
    if ($ctestExit -ne 0) { throw 'find_package consumer tests failed after relocation' }
  } else {
    Write-Host 'SKIP[cmake]: cmake.exe not found; install/relocation test not run'
  }
} finally {
  Pop-Location
  Remove-Item -Recurse -Force $build -ErrorAction SilentlyContinue
}
