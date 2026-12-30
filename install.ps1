# Installs or updates qFlipper Agent on Windows, and connects an AI app to it:
#   & ([scriptblock]::Create((irm https://raw.githubusercontent.com/0xcryptj/qflipper-agent/main/install.ps1))) claude-code
param([string]$Agent)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue' # Downloads are far slower with it in Windows PowerShell
[Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12

$release = if ($env:QFLIPPER_AGENT_RELEASE) { $env:QFLIPPER_AGENT_RELEASE } else { 'https://github.com/0xcryptj/qflipper-agent/releases/latest/download' }
$file = 'qFlipperAgentSetup-64bit.exe'
$folder = Join-Path ([IO.Path]::GetTempPath()) ([Guid]::NewGuid())
New-Item -ItemType Directory $folder | Out-Null

try {
    $setup = Join-Path $folder $file
    "Downloading $file..."
    Invoke-WebRequest -UseBasicParsing "$release/$file" -OutFile $setup
    Invoke-WebRequest -UseBasicParsing "$release/$file.sha256" -OutFile "$setup.sha256"

    # Not Get-FileHash: Windows PowerShell does not find it when PowerShell 7 started it
    $hash = [BitConverter]::ToString([Security.Cryptography.SHA256]::Create().ComputeHash([IO.File]::ReadAllBytes($setup))) -replace '-'
    if ($hash -ne ([IO.File]::ReadAllText("$setup.sha256") -split '\s')[0]) {
        throw 'The download is damaged, try again.'
    }

    'Installing. Windows asks for permission, please answer Yes.'
    $process = Start-Process $setup '/S' -Verb RunAs -Wait -PassThru
    if ($process.ExitCode) { throw "The installer stopped with code $($process.ExitCode)." }

    $key = [Microsoft.Win32.RegistryKey]::OpenBaseKey('LocalMachine', 'Registry64').OpenSubKey('Software\qFlipperAgent')
    $app = Join-Path $key.GetValue('') 'qFlipperAgent.exe'
    "Installed: $app"

    if ($Agent) {
        & $app --connect-agent $Agent | Out-String # The pipe makes PowerShell wait for it
    } else {
        'Open qFlipper Agent and answer Yes for the AI apps that may use your Flipper.'
    }
} finally {
    Remove-Item -Recurse -Force $folder
}
