# Builds the fuzzer (MSVC, libFuzzer with AddressSanitizer) and runs it. Corpus and crashing inputs stay in build\fuzz.
#
#   powershell -File fuzz\run.ps1 -Seconds 600
param([int]$Seconds = 300)
$ErrorActionPreference = "Stop"

$root = (Resolve-Path "$PSScriptRoot/..").Path
$build = "$root/build/fuzz"

$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath
Import-Module "$vs\Common7\Tools\Microsoft.VisualStudio.DevShell.dll"
Enter-VsDevShell -VsInstallPath $vs -SkipAutomaticLocation -DevCmdArguments "-arch=x64 -no_logo" | Out-Null

New-Item -ItemType Directory -Force "$build/corpus", "$build/artifacts" | Out-Null
cl /nologo /std:c++17 /EHsc /MD /O2 /Zi /utf-8 /fsanitize=address /fsanitize=fuzzer "/I$root" `
    "$PSScriptRoot/fuzz_identification.cpp" "$root/PortIdentification.cpp" `
    "/Fo$build/" "/Fd$build/fuzz.pdb" "/Fe$build/fuzz_identification.exe"
if ($LASTEXITCODE -ne 0) { throw "build failed ($LASTEXITCODE)" }

& "$build/fuzz_identification.exe" "$build/corpus" "-dict=$PSScriptRoot/identification.dict" "-artifact_prefix=$build/artifacts/" `
    "-max_total_time=$Seconds" -max_len=256 -timeout=10 -print_final_stats=1
exit $LASTEXITCODE
