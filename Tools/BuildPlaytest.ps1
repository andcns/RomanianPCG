param(
    [ValidateSet('Development','Shipping')][string]$Configuration='Development',
    [string]$OutputDirectory,
    [string]$EngineRoot='C:\Program Files\Epic Games\UE_5.8'
)
$ErrorActionPreference='Stop'
$repository=Split-Path -Parent $PSScriptRoot
$project=Join-Path $repository 'RomanianPCG\RomanianPCG.uproject'
$automation=Join-Path $EngineRoot 'Engine\Build\BatchFiles\RunUAT.bat'
$compiler=Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat'
if(!(Test-Path -LiteralPath $project) -or !(Test-Path -LiteralPath $automation) -or !(Test-Path -LiteralPath $compiler)) {throw 'Project or UE 5.8 build tools not found'}
if(Get-Process UnrealEditor* -ErrorAction SilentlyContinue) {throw 'Close Unreal Editor before packaging to keep memory available for cooking'}
if(!$OutputDirectory) {
    $stamp=Get-Date -Format 'yyyy-MM-dd-HHmmss'
    $OutputDirectory=Join-Path (Split-Path -Parent $repository) "Builds\RomanianPCG-$stamp"
}
if(Test-Path -LiteralPath $OutputDirectory) {throw 'Choose a new output directory; existing builds are never overwritten'}
$logDirectory=Join-Path $repository 'RomanianPCG\Saved\BuildLogs'
New-Item -ItemType Directory -Path $logDirectory -Force | Out-Null
$buildLog=Join-Path $logDirectory ('Windows-'+(Get-Date -Format 'yyyy-MM-dd-HHmmss')+'.log')
# Build each target explicitly with the same compiler and memory settings;
# fail before cooking if either target does not compile.
foreach($target in @(@{Name='RomanianPCGEditor';Config='Development'},@{Name='RomanianPCG';Config=$Configuration})) {
    & $compiler $target.Name Win64 $target.Config "-Project=$project" -WaitMutex -NoHotReloadFromIDE -NoUBA -MaxParallelActions=2 *>> $buildLog
    if($LASTEXITCODE -ne 0) {Get-Content -LiteralPath $buildLog -Tail 65;throw "Compilation failed. Full log: $buildLog"}
}
& $automation BuildCookRun "-project=$project" -noP4 -platform=Win64 "-clientconfig=$Configuration" -cook -stage -pak -iostore -archive "-archivedirectory=$OutputDirectory" -prereqs -unattended -utf8output *>> $buildLog
if($LASTEXITCODE -ne 0) {Get-Content -LiteralPath $buildLog -Tail 65;throw "Packaging failed. Full log: $buildLog"}
Write-Output "Build ready: $OutputDirectory"
Write-Output "Build log: $buildLog"
