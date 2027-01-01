@echo off
setlocal
pushd "%~dp0.."
if not exist Saved\Tests mkdir Saved\Tests
if not defined VSCMD_VER (
    for /f "usebackq tokens=*" %%V in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%V\VC\Auxiliary\Build\vcvars64.bat"
)
if errorlevel 1 exit /b 1
for %%T in (RenderTests DriveLightTests CanopyTests StreamTests DriveTests CameraTests GarageTests InstrumentTests SoundTests FieldTests SceneryTests CityTests StructureTests StreetTests WaysideTests FrontageTests MarginTests BoundaryTests PavementTests TyreSurfaceTests BreezeTests PaintTests TerrainTests HorizonTests RiverTests BreakerTests CoverTests DiversityTests GroveTests RuralTests) do (
    cl /nologo /EHsc /std:c++20 /utf-8 /W4 /O2 /Fe:Saved\Tests\%%T.exe /Fo:Saved\Tests\%%T.obj Tests\%%T.cpp
    if not errorlevel 0 exit /b 1
    if errorlevel 1 exit /b 1
    Saved\Tests\%%T.exe
    if not errorlevel 0 exit /b 1
    if errorlevel 1 exit /b 1
)
cl /nologo /EHsc /std:c++20 /utf-8 /W4 /MP4 /O2 /Fe:Saved\Tests\RoadTests.exe /Fo:Saved\Tests\ Tests\RoadTests.cpp Source\RivWay\RoadSession.cpp Source\RivWay\Traffic.cpp
if not errorlevel 0 exit /b 1
if errorlevel 1 exit /b 1
Saved\Tests\RoadTests.exe
if not errorlevel 0 exit /b 1
if errorlevel 1 exit /b 1
for %%T in (DispatchTests GroupTests JunctionTests EventTests SaveTests DriftTests ContactTests TrafficMotionTests TrafficFlowTests ConvoyTests SpeedlistTests RoadsideTests PursuitTests GuideTests DuelTests SharedDuelTests WeatherTests ImpactTests ReplayTests) do (
    cl /nologo /EHsc /std:c++20 /utf-8 /W4 /O2 /Fe:Saved\Tests\%%T.exe /Fo:Saved\Tests\%%T.obj Tests\%%T.cpp Saved\Tests\RoadSession.obj Saved\Tests\Traffic.obj
    if errorlevel 1 exit /b 1
    Saved\Tests\%%T.exe
    if not errorlevel 0 exit /b 1
    if errorlevel 1 exit /b 1
)
popd
exit /b 0
