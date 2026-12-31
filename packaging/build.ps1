# Compila Heliostat y los plugins sueltos, ejecuta las pruebas y crea en dist\:
#   Heliostat-<version>-Windows\      app portable + VST3 + CLAP, listos para copiar (sin instalador)
#   Heliostat-<version>-Windows.zip   lo mismo, comprimido para publicar
#   Heliostat-<version>-Source.zip    el codigo fuente (AGPLv3)
#   powershell -ExecutionPolicy Bypass -File packaging\build.ps1 [-SkipBuild]
# Firma opcional: define RS_SIGN_CMD con el comando de firma de tu certificado, con $f donde va el archivo.
param([switch]$SkipBuild)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
Set-Location $root
function Invoke-Step([string]$name, [scriptblock]$cmd) {
    Write-Host "== $name"
    $global:LASTEXITCODE = 0
    & $cmd
    if ($LASTEXITCODE -ne 0) { throw "$name fallo (codigo $LASTEXITCODE)" }
}

$version = [regex]::Match((Get-Content CMakeLists.txt -Raw), 'project\(RackSuite VERSION ([\d.]+)').Groups[1].Value
if (-not $SkipBuild) {
    Invoke-Step 'Interfaz' { Push-Location ui; try { npm run build } finally { Pop-Location } }
    Invoke-Step 'Configurar' { & scripts\vsenv.bat cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release }
    Invoke-Step 'Compilar' { & scripts\vsenv.bat cmake --build build --target RackSuite_VST3 RackSuite_CLAP RackSuite_Standalone RackSuiteUnits RackSuiteTests }
    Invoke-Step 'Pruebas' { & build\RackSuiteTests_artefacts\Release\RackSuiteTests.exe | Select-Object -Last 3 }
}
Invoke-Step 'Licencias' { node packaging\make-notices.mjs }

# --- carpeta para el usuario. En Windows un .vst3 o .clap es una sola DLL: se entrega el archivo suelto.
$name = "Heliostat-$version-Windows"
$out = Join-Path $root "dist\$name"
if (Test-Path $out) { Remove-Item $out -Recurse -Force }
New-Item -ItemType Directory -Force "$out\VST3", "$out\CLAP" | Out-Null
Copy-Item 'build\RackSuite_artefacts\Release\Standalone\Heliostat.exe' $out
$units = [regex]::Matches((Get-Content cmake\Units.cmake -Raw), '(?m)^\s+"(\w+)\|(\w+)\|') | ForEach-Object { , @("RackSuiteUnit_$($_.Groups[1].Value)", "Heliostat $($_.Groups[2].Value)") }
foreach ($u in @(, @('RackSuite', 'Heliostat')) + $units) {
    $bin = "build\$($u[0])_artefacts\Release"
    Copy-Item "$bin\VST3\$($u[1]).vst3\Contents\x86_64-win\$($u[1]).vst3" "$out\VST3"
    Copy-Item "$bin\CLAP\$($u[1]).clap" "$out\CLAP"
}
Copy-Item LICENSE "$out\LICENSE.txt"
Copy-Item packaging\THIRD-PARTY-NOTICES.txt, packaging\terms\TERMS-en.txt, packaging\terms\TERMS-es.txt, 'packaging\READ ME.txt', packaging\LEEME.txt $out

$bins = @(Get-ChildItem $out -Recurse -Include *.exe, *.vst3, *.clap)
if ($bins.Count -ne 1 + 2 * (1 + $units.Count)) { throw "Faltan binarios: $($bins.Count)" }
foreach ($b in $bins) {
    if ($b.Extension -ne '.clap' -and ($b.VersionInfo.ProductName -ne $b.BaseName -or $b.VersionInfo.ProductVersion -ne $version)) {
        throw "Datos de version incorrectos en $($b.Name): $($b.VersionInfo.ProductName) $($b.VersionInfo.ProductVersion)"
    }
    if ($env:RS_SIGN_CMD) { Invoke-Step "Firmar $($b.Name)" { cmd /c $env:RS_SIGN_CMD.Replace('$f', "`"$($b.FullName)`"") } }
}
$zip = "dist\$name.zip"
Compress-Archive -Path $out -DestinationPath $zip -Force

# --- AGPLv3: cada version se publica junto con su codigo fuente (las dependencias fijadas se bajan con scripts/fetch-deps.sh)
$srcName = "Heliostat-$version-Source"
$stage = Join-Path ([IO.Path]::GetTempPath()) ("rs-src-" + [guid]::NewGuid())
$dst = Join-Path $stage $srcName
New-Item -ItemType Directory -Force $dst | Out-Null
foreach ($i in 'CMakeLists.txt', 'LICENSE', 'README.md', 'README.es.md', '.gitignore', '.gitattributes', 'docs', '.github', 'cmake', 'source', 'shared', 'scripts', 'tests', 'packaging', 'hardware') { Copy-Item $i $dst -Recurse -Force }
New-Item -ItemType Directory -Force "$dst\ui" | Out-Null
Get-ChildItem ui -Force | Where-Object Name -notin 'node_modules', 'dist' | Copy-Item -Destination "$dst\ui" -Recurse -Force
Compress-Archive -Path $dst -DestinationPath "dist\$srcName.zip" -Force
Remove-Item $stage -Recurse -Force

$sha = [BitConverter]::ToString([Security.Cryptography.SHA256]::Create().ComputeHash([IO.File]::ReadAllBytes((Resolve-Path $zip).Path))).Replace('-', '')
if (-not $env:RS_SIGN_CMD) { Write-Warning 'Archivos SIN FIRMAR: Windows puede mostrar un aviso al abrir la app.' }
"{0} plugins + app  |  {1}  ({2:N1} MB)  SHA256 {3}" -f (1 + $units.Count), (Get-Item $zip).FullName, ((Get-Item $zip).Length / 1MB), $sha
