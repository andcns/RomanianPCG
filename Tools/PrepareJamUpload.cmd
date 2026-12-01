@echo off
setlocal EnableExtensions
rem Prepare a smaller jam upload WITHOUT modifying the tested build or its crash symbols.
if "%~1"=="" goto :usage
if "%~2"=="" goto :usage
set "SRC=%~f1"
set "DST=%~f2"
if not exist "%SRC%\Windows\RomanianPCG.exe" (
  echo ERROR: Source must be a BuildPlaytest archive containing Windows\RomanianPCG.exe.
  exit /b 2
)
if exist "%DST%" (
  echo ERROR: Destination already exists. Choose a new folder to prevent overwrites.
  exit /b 3
)
mkdir "%DST%\Windows"
if errorlevel 1 exit /b 4
robocopy "%SRC%\Windows" "%DST%\Windows" /E /XF *.pdb /R:1 /W:1 /NFL /NDL /NJH /NJS /NP
if errorlevel 8 (
  echo ERROR: Copy failed. The source archive remains unchanged.
  exit /b 5
)
if not exist "%DST%\Windows\RomanianPCG\Content\Paks\RomanianPCG-Windows.ucas" (
  echo ERROR: Expected game container missing from the copied build.
  exit /b 6
)
echo Jam upload copy ready: %DST%\Windows
echo Debug symbols remain in the original source archive for crash investigation.
exit /b 0

:usage
echo Usage: PrepareJamUpload.cmd "D:\RomanianPCG\Builds\BuildArchive" "D:\RomanianPCG\Builds\UploadCopy"
exit /b 1
