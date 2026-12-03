$ErrorActionPreference='Stop'
$project=Split-Path $PSScriptRoot -Parent
Push-Location $project
try {
    & cmd /c tools\build_catalog_reader.cmd
    if($LASTEXITCODE -ne 0){throw 'Save reader build failed'}
    $python=Join-Path $PSScriptRoot 'catalog-builder-env\Scripts\python.exe'
    if(!(Test-Path -LiteralPath $python)){throw 'Create tools/catalog-builder-env and install PyInstaller 6.22.3 before packaging.'}
    & $python tools\test_profile_catalog_builder.py
    if($LASTEXITCODE -ne 0){throw 'Map catalogue importer tests failed'}
    $binary=(Join-Path $PSScriptRoot 'catalog-build\CatalogSiiRead.exe')+';.'
    & $python -m PyInstaller --noconfirm --clean --onefile --name MapCatalogBuilder --distpath tools\catalog-build --workpath tools\catalog-build\freeze --specpath tools\catalog-build --add-binary $binary tools\profile_catalog_builder.py
    if($LASTEXITCODE -ne 0){throw 'Map catalogue helper packaging failed'}
} finally {Pop-Location}
