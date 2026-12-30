param([switch]$Preview,[switch]$Capture)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot
Push-Location $root
try {
    $env:TEMP="$root\.cache\tmp"
    $env:TMP=$env:TEMP
    [IO.Directory]::CreateDirectory($env:TEMP) | Out-Null
    $folder='firmware\main\cube'
    $argsList=@('-std=c++17','-Wall','-Wextra','-Werror','-O2','-static','-s','-Wl,--no-insert-timestamp',"-I$folder","$folder\controller.cpp","$folder\screens.cpp","$folder\apps.cpp","$folder\media.cpp")
    if($Preview){
        [IO.Directory]::CreateDirectory("$root\release")|Out-Null
        & g++.exe @argsList tools\preview.cpp -mwindows -lgdi32 -luser32 -o release\CubeOS-Preview-v2.5.0.exe
        if($LASTEXITCODE -ne 0){throw 'Preview build failed'}
        if($Capture){
            [IO.Directory]::CreateDirectory("$root\.cache\frames")|Out-Null
            $job=Start-Process -FilePath "$root\release\CubeOS-Preview-v2.5.0.exe" -WindowStyle Hidden -ArgumentList '--capture','.cache\frames' -Wait -PassThru
            if($job.ExitCode -ne 0){throw 'Capture failed'}
        }
    }else{
        & g++.exe @argsList tests\logic.cpp -o .cache\logic.exe
        if($LASTEXITCODE -ne 0){throw 'Tests failed to build'}
        & .\.cache\logic.exe
        if($LASTEXITCODE -ne 0){throw 'Test failed'}
    }
}finally{Pop-Location}
